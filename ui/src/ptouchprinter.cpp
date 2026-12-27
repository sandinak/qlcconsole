/*
  Q Light Controller Plus - qlcconsole
  ptouchprinter.cpp

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QLabel>
#include <QLayout>

#include "measurementunits.h"
#include "ptouchprinter.h"

#ifdef Q_OS_MACOS
/* ptouchusb_mac.mm */
PTouch::Link *ptouchUsbLink();
bool ptouchUsbConnected();
/* ptouchbluetooth_mac.mm */
PTouch::Link *ptouchBluetoothLink();
bool ptouchBluetoothPaired();
#endif

namespace
{
const int kHeadBytes = 16;          // 128 dots
const int kStatusBytes = 32;
const int kMarginDots = 14;         // 2 mm, the least it takes: fed before and after a label
const int kMinLines = 31;           // the shortest print

struct TestLink
{
    bool on = false;
    bool connected = false;
    bool paired = false;
    std::function<PTouch::Link *()> make;
};
TestLink &testLink()
{
    static TestLink t;
    return t;
}

QPointer<PTouchJob> s_job;

QString tapeName(int mm)
{
    return PTouch::tr("%1 mm").arg(mm);     // units-ok: the tape's product size, as sold
}
}

/*****************************************************************************
 * The printer
 *****************************************************************************/

bool PTouch::isSupported()
{
    if (testLink().on)
        return testLink().make != nullptr;
#ifdef Q_OS_MACOS
    return true;
#else
    return false;
#endif
}

bool PTouch::isConnected()
{
    if (testLink().on)
        return testLink().connected;
#ifdef Q_OS_MACOS
    return ptouchUsbConnected();
#else
    return false;
#endif
}

bool PTouch::isPaired()
{
    if (testLink().on)
        return testLink().paired;
#ifdef Q_OS_MACOS
    return ptouchBluetoothPaired();
#else
    return false;
#endif
}

std::unique_ptr<PTouch::Link> PTouch::createLink()
{
    if (testLink().on)
        return std::unique_ptr<Link>(testLink().make != nullptr ? testLink().make() : nullptr);
#ifdef Q_OS_MACOS
    return std::unique_ptr<Link>(ptouchUsbConnected() ? ptouchUsbLink() : ptouchBluetoothLink());
#else
    return nullptr;
#endif
}

void PTouch::setLinkForTest(const std::function<Link *()> &make, bool connected, bool paired)
{
    testLink().on = true;
    testLink().make = make;
    testLink().connected = connected;
    testLink().paired = paired;
}

int PTouch::printDots(int tapeMm)
{
    switch (tapeMm)
    {
        case 6: return 32;
        case 9: return 50;
        case 12: return 70;
        case 18: return 112;
        case 24: return 128;
        default: return 0;
    }
}

int PTouch::firstDot(int tapeMm)
{
    return (kHeadBytes * 8 - printDots(tapeMm)) / 2;
}

PTouch::Status PTouch::parseStatus(const QByteArray &bytes)
{
    Status s;
    if (bytes.size() != kStatusBytes || quint8(bytes.at(0)) != 0x80 || bytes.at(1) != 0x20 || bytes.at(2) != 'B')
        return s;
    s.valid = true;
    s.errors = quint8(bytes.at(8)) | (quint8(bytes.at(9)) << 8);
    s.tapeMm = quint8(bytes.at(10));
    s.tapeType = quint8(bytes.at(11));
    s.type = quint8(bytes.at(18));
    return s;
}

QString PTouch::problem(const Status &status, int tapeMm)
{
    if (!status.valid)
        return tr("The P-touch sent an answer that makes no sense. Turn it off and on, then print again.");
    // An open cover and a missing cassette read the same on this printer.
    if (status.errors & 0x1000)
        return tr("The P-touch's cover is open. Close it, then print again.");
    if (status.errors & 0x0001)
        return status.tapeMm == 0
                   ? tr("The P-touch has no tape, or its cover is open. Put a cassette in, close the cover, then print again.")
                   : tr("The P-touch still thinks it has no tape. Turn it off and on, then print again.");
    if (status.errors & 0x0004)
        return tr("The P-touch's cutter is jammed. Turn it off, clear the tape from the cutter, then print again.");
    if (status.errors & 0x2000)
        return tr("The P-touch is too hot. Let it cool for a few minutes, then print again.");
    if (status.errors & 0x0040)
        return tr("The P-touch is on a power adapter it can't use. Use a 5 V USB one.");
    if (status.tapeMm != tapeMm)
    {
        if (status.tapeMm == 0)
            return tr("The P-touch has no tape, or its cover is open. Put a cassette in, close the cover, then print again.");
        return tr("The P-touch has %1 tape in it and these labels are for %2. Change the cassette, or choose the other tape here.")
            .arg(tapeName(status.tapeMm), tapeName(tapeMm));
    }
    if (status.errors & 0x0100)
        return tr("The P-touch still says the tape is wrong. Turn it off and on, then print again.");
    // A weak battery alone (0x0008) is no reason: on USB it is charging.
    if ((status.errors & ~0x0008) != 0 || status.type == Error)
        return tr("The P-touch reports an error. Turn it off and on, then print again.");
    return QString();
}

QByteArray PTouch::statusRequest()
{
    return QByteArray(100, '\0') + QByteArray("\x1b\x40", 2) + QByteArray("\x1b\x69\x53", 3);
}

QByteArray PTouch::page(const QImage &label, int tapeMm, int tapeType, bool first, bool last)
{
    const QImage img = label.convertToFormat(QImage::Format_RGB32);
    const int dots = printDots(tapeMm);
    const int lines = qMax(kMinLines, img.width());
    // Centred on the tape: a taller picture (the whole tape's width) loses the margins it can't print.
    const int top = (dots - img.height()) / 2;
    const int start = firstDot(tapeMm);

    QByteArray out;
    auto put = [&out](std::initializer_list<int> bytes) {
        for (int b : bytes)
            out.append(char(b));
    };
    if (first)
    {
        out.append(QByteArray(100, '\0'));                      // forget a job cut short
        put({ 0x1b, 0x40 });                                    // initialize
    }
    put({ 0x1b, 0x69, 0x61, 0x01 });                            // raster mode
    put({ 0x1b, 0x69, 0x7a, 0x86, tapeType, tapeMm, 0,          // the tape (checked by the printer), the lines
          lines & 0xff, (lines >> 8) & 0xff, (lines >> 16) & 0xff, (lines >> 24) & 0xff,
          first ? 0 : 1, 0 });
    put({ 0x1b, 0x69, 0x4d, 0x40 });                            // cut after each label
    put({ 0x1b, 0x69, 0x4b, 0x08 });                            // and feed the last one out
    put({ 0x1b, 0x69, 0x64, kMarginDots, 0 });
    put({ 0x4d, 0x00 });                                        // lines as they are, not packed
    for (int x = 0; x < lines; ++x)
    {
        QByteArray line(kHeadBytes, '\0');
        for (int y = 0; x < img.width() && y < img.height(); ++y)
        {
            const int row = top + y;
            if (row < 0 || row >= dots || qGray(img.pixel(x, y)) >= 128)
                continue;
            const int pin = start + row;
            line[pin / 8] = char(quint8(line.at(pin / 8)) | (0x80 >> (pin % 8)));
        }
        put({ 0x47, kHeadBytes, 0 });
        out.append(line);
    }
    put({ last ? 0x1a : 0x0c });
    return out;
}

bool PTouch::print(Link *link, const QList<QImage> &labels, int tapeMm, QString *error,
                   const std::function<bool()> &stop, int *done, int replyMs, int printMs)
{
    int out = 0;
    auto fail = [&](const QString &why) {
        if (error != nullptr)
            *error = why;
        if (done != nullptr)
            *done = out;
        if (link != nullptr)
            link->close();
        return false;
    };
    if (done != nullptr)
        *done = 0;
    if (labels.isEmpty())
        return fail(tr("There is nothing to print."));
    if (printDots(tapeMm) == 0)
        return fail(tr("The P-touch does not take that tape."));
    if (link == nullptr)
        return fail(tr("This computer can't print to a P-touch directly."));
    QString why;
    if (!link->open(&why))
        return fail(why);

    const QString gone = tr("The P-touch went away. Check that it is on, and its USB cable, then print again.");
    const QString silent = tr("The P-touch doesn't answer. Turn it off and on, then print again.");
    const QString stopped = tr("Printing was stopped.");
    QByteArray in;
    // One status: 1 got, 0 none in time, -1 gone, -2 stopped.
    auto next = [&](Status *s, int ms) {
        QDeadlineTimer until(ms);
        while (true)
        {
            if (in.size() >= kStatusBytes)
            {
                *s = parseStatus(in.left(kStatusBytes));
                in.remove(0, kStatusBytes);
                return 1;
            }
            if (stop && stop())
                return -2;
            if (!link->isThere())
                return -1;
            if (until.hasExpired())
                return 0;
            in += link->read(kStatusBytes - int(in.size()), int(qBound(qint64(1), until.remainingTime(), qint64(250))));
        }
    };
    auto lost = [&](int got) { return got == -2 ? stopped : got == -1 ? gone : silent; };

    // What is in it, before any tape is used.
    if (!link->write(statusRequest()))
        return fail(link->isThere() ? silent : gone);
    Status status;
    do
    {
        // Something left over from the job before may come first.
        const int got = next(&status, replyMs);
        if (got != 1)
            return fail(lost(got));
    } while (status.valid && status.type != Reply && status.type != Error);
    why = problem(status, tapeMm);
    if (!why.isEmpty())
        return fail(why);
    const int tapeType = status.tapeType;

    for (int i = 0; i < labels.size(); ++i)
    {
        if (stop && stop())
            return fail(stopped);
        if (!link->write(page(labels.at(i), tapeMm, tapeType, i == 0, i == labels.size() - 1)))
            return fail(link->isThere() ? silent : gone);
        // It takes the next page once this one is done.
        do
        {
            const int got = next(&status, printMs);
            if (got != 1)
                return fail(lost(got));
            if (status.valid && status.type == TurnedOff)
                return fail(gone);
            if (!status.valid || status.type == Error || (status.errors & ~0x0008) != 0)
            {
                why = problem(status, tapeMm);
                return fail(why.isEmpty() ? silent : why);
            }
        } while (status.type != Completed);
        ++out;
    }
    if (done != nullptr)
        *done = out;
    link->close();
    return true;
}

/*****************************************************************************
 * The job
 *****************************************************************************/

PTouchJob::PTouchJob(const QList<QImage> &labels, int tapeMm)
    : m_labels(labels)
    , m_tapeMm(tapeMm)
{
    setObjectName(QStringLiteral("PTouchJob"));
}

PTouchJob *PTouchJob::start(const QList<QImage> &labels, int tapeMm,
                            const std::function<void(PTouchJob *)> &listen)
{
    if (isPrinting())
        return nullptr;
    PTouchJob *job = new PTouchJob(labels, tapeMm);
    s_job = job;
    connect(job, &QThread::finished, job, &QObject::deleteLater);
    // Quitting mid-label: the wait ends within a read, the tape in the printer comes out by itself.
    connect(qApp, &QCoreApplication::aboutToQuit, job, [job]() {
        job->requestInterruption();
        job->wait(5000);
    });
    if (listen)
        listen(job);
    job->QThread::start();
    return job;
}

bool PTouchJob::isPrinting()
{
    return !s_job.isNull() && !s_job->isFinished();
}

void PTouchJob::run()
{
    QString error;
    int done = 0;
    const std::unique_ptr<PTouch::Link> link = PTouch::createLink();
    const bool ok = PTouch::print(link.get(), m_labels, m_tapeMm, &error,
                                  [this]() { return isInterruptionRequested(); }, &done);
    if (!ok && done > 0)
        error += QLatin1Char('\n') + tr("%1 of %2 labels came out.").arg(done).arg(m_labels.size());
    m_ok = ok;
    m_message = error;
    emit printed(ok, error);
}

/*****************************************************************************
 * The dialogs' side
 *****************************************************************************/

namespace
{
/** Says @p text on @p status, its window grown to fit the line. */
void say(QLabel *status, const QString &text)
{
    status->setText(text);
    status->show();
    QWidget *w = status->window();
    if (w->layout() != nullptr)
        w->layout()->activate();
    w->resize(w->size().expandedTo(w->sizeHint()));
}
}

PTouchUi::Answer PTouchUi::print(QWidget *parent, const QList<QImage> &labels, int tapeMm,
                                 const QString &saveText, QLabel *status, const QString &lead,
                                 const std::function<void(bool, const QString &)> &done)
{
    const QString title = PTouch::tr("Print on the P-touch");
    if (PTouchJob::isPrinting())
    {
        QMessageBox::information(parent, title, PTouch::tr("The P-touch is still printing."));
        return Printing;
    }
    if (labels.isEmpty())
    {
        QMessageBox::information(parent, title, PTouch::tr("There is nothing to print."));
        return Cancelled;
    }
    // USB first: it is the sure one, and asking for Bluetooth makes macOS ask the user.
    while (!PTouch::isConnected() && !PTouch::isPaired())
    {
        QMessageBox box(QMessageBox::Information, title,
                        PTouch::tr("No P-touch CUBE Plus (PT-P710BT) found."), QMessageBox::Cancel, parent);
        box.setObjectName(QStringLiteral("ptouchNotFound"));
        box.setInformativeText(PTouch::tr("Turn it on and connect it with its USB cable, or pair it in System Settings ▸ "
                                          "Bluetooth (and allow qlcconsole in Privacy & Security ▸ Bluetooth). "
                                          "It needs no driver, and it is not in the system's list of printers.\n\n"
                                          "Or save the labels and print them from Brother's P-touch Editor, "
                                          "free on the Mac App Store."));
        QPushButton *again = box.addButton(PTouch::tr("Try Again"), QMessageBox::AcceptRole);
        QPushButton *save = box.addButton(saveText, QMessageBox::ActionRole);
        QPushButton *other = box.addButton(PTouch::tr("Other Printer…"), QMessageBox::ActionRole);
        again->setObjectName(QStringLiteral("ptouchTryAgain"));
        save->setObjectName(QStringLiteral("ptouchSave"));
        other->setObjectName(QStringLiteral("ptouchOther"));
        box.setDefaultButton(again);
        box.exec();
        if (box.clickedButton() == save)
            return SaveInstead;
        if (box.clickedButton() == other)
            return SystemDialog;
        if (box.clickedButton() != again)
            return Cancelled;
    }
    double mm = 0;
    for (const QImage &img : labels)
        mm += img.width() * 25.4 / PTouch::kDpi + 4;            // and the margin at each end
    QMessageBox ask(QMessageBox::Question, title,
                    labels.size() == 1 ? PTouch::tr("Print 1 label on the P-touch?")
                                       : PTouch::tr("Print %1 labels on the P-touch?").arg(labels.size()),
                    QMessageBox::Cancel, parent);
    ask.setObjectName(QStringLiteral("ptouchAsk"));
    ask.setInformativeText((lead.isEmpty() ? QString() : lead + QStringLiteral("\n\n"))
                           + PTouch::tr("Over %1, on %2 tape, about %3 of it, cut after each label. "
                                      "The printer feeds a little blank tape first.")
                               .arg(PTouch::isConnected() ? PTouch::tr("USB") : PTouch::tr("Bluetooth"),
                                    tapeName(tapeMm), MeasurementUnits::formatLength(mm)));
    QPushButton *go = ask.addButton(PTouch::tr("Print"), QMessageBox::AcceptRole);
    go->setObjectName(QStringLiteral("ptouchPrint"));
    ask.setDefaultButton(go);
    ask.exec();
    if (ask.clickedButton() != go)
        return Cancelled;
    if (status != nullptr)
        say(status, PTouch::tr("Printing on the P-touch…"));
    PTouchJob *job = PTouchJob::start(labels, tapeMm, [status, done](PTouchJob *job) {
        // Gone with the dialog: the job goes on without it.
        if (status != nullptr)
            QObject::connect(job, &PTouchJob::printed, status, [status](bool ok, const QString &message) {
                say(status, ok ? PTouch::tr("Printed.") : message);
            });
        if (done)
            QObject::connect(job, &QThread::finished, qApp, [job, done]() {
                job->wait();        // all the way out: another may start now
                done(job->isOk(), job->message());
            });
    });
    if (job == nullptr && status != nullptr)
        say(status, PTouch::tr("The P-touch is still printing."));
    return Printing;
}
