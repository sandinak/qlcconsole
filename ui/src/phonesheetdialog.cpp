/*
  Q Light Controller Plus - qlcconsole
  phonesheetdialog.cpp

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

#include <QAbstractTextDocumentLayout>
#include <QDialogButtonBox>
#include <QTextDocument>
#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDateTime>
#include <QLineEdit>
#include <QPainter>
#include <QPrinter>
#include <QLocale>
#include <QLabel>
#include <memory>

#include "phonesheetdialog.h"
#include "measurementunits.h"
#include "phoneqrsheet.h"
#include "showoperate.h"
#include "qrencoder.h"
#include "crewcalls.h"
#include "showwebaccess.h"
#include "doc.h"

namespace
{
std::function<void(PhoneSheetDialog *)> s_runner;

enum Column { NameCol, RoleCol, CuesCol, JobCol };

QString esc(const QString &s)
{
    return s.toHtmlEscaped();
}

/** Black on white, a whole number of pixels a module */
QImage qrImage(const QString &link)
{
    int size = 0;
    const QVector<quint8> m = link.isEmpty() ? QVector<quint8>() : QrEncoder::encode(link, &size);
    if (m.isEmpty())
        return QImage();
    const int px = 12, quiet = 2;
    QImage img((size + 2 * quiet) * px, (size + 2 * quiet) * px, QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
            if (m.at(y * size + x))
                p.fillRect((x + quiet) * px, (y + quiet) * px, px, px, Qt::black);
    return img;
}

QString list(const QStringList &items)
{
    QString h;
    for (const QString &i : items)
        h += QStringLiteral("<li>%1</li>").arg(i);
    return h;
}

const char *kStyle =
    "body { color: #000; font-family: sans-serif; font-size: 14px; }" // colour-ok: ink on paper
    "h2 { font-size: 19px; margin-top: 14px; margin-bottom: 4px; }"
    "p { margin-top: 3px; margin-bottom: 3px; }"
    "li { margin-bottom: 3px; }"
    "th { background: #ddd; text-align: left; font-size: 12px; }" // colour-ok: paper
    "td.song { background: #eee; font-weight: bold; font-size: 12px; }" // colour-ok: paper
    "td.cue { font-size: 13px; }";
}

/****************************************************************************
 * PhoneSheetPrint
 ****************************************************************************/

QTextDocument *PhoneSheetPrint::document(const PhoneSheetPage &page)
{
    const PhoneSheet &s = page.sheet;
    const bool spotter = s.role == PhoneSheet::Spotter, manager = s.role == PhoneSheet::StageManager;
    QTextDocument *doc = new QTextDocument;
    doc->setDocumentMargin(0);
    doc->setUseDesignMetrics(true);
    doc->setDefaultStyleSheet(QLatin1String(kStyle));
    doc->addResource(QTextDocument::ImageResource, QUrl(QStringLiteral("qr")), qrImage(page.link));
    // The Wi-Fi's own code, when its name is known: joined first, so it is 1.
    const QImage join = qrImage(page.wifi.code());
    const bool wifi = !join.isNull();
    if (wifi)
        doc->addResource(QTextDocument::ImageResource, QUrl(QStringLiteral("wifi")), join);

    // Who, and how their phone gets in.
    QString h = QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr><td valign=\"top\">");
    h += QStringLiteral("<p style=\"font-size:15px\">%1</p>")
             .arg(esc((spotter ? tr("SPOTTER") : manager ? tr("EVERY CALL") : tr("CREW"))
                      + (page.show.isEmpty() ? QString() : QStringLiteral(" · ") + page.show)));
    h += QStringLiteral("<p style=\"font-size:38px; font-weight:bold; margin-bottom:8px\">%1</p>").arg(esc(s.name));
    h += QStringLiteral("<ol>%1</ol>")
             .arg(list({ wifi ? tr("Scan code 1 with your phone's camera and join the Wi-Fi: %1")
                                    .arg(QStringLiteral("<b>%1</b>").arg(esc(page.wifi.name)))
                         : page.wifi.isSet() ? esc(tr("Join the Wi-Fi: %1").arg(page.wifi.name))
                                             : esc(tr("Join the show's Wi-Fi: ______________________")),
                         wifi ? esc(tr("Scan code 2 and open the page."))
                              : esc(tr("Scan the code with your phone's camera and open the page.")),
                         page.pin.isEmpty()
                             ? esc(tr("Type the PIN: ____________"))
                             : tr("Type the PIN: %1")
                                   .arg(QStringLiteral("<span style=\"font-size:28px; font-weight:bold\">&nbsp;%1</span>")
                                            .arg(esc(page.pin))),
                         manager ? esc(tr("Keep the page open. Set Auto-Lock to Never while you call, so the screen "
                                          "stays on."))
                                 : esc(tr("Keep the page open and the phone awake.")) }));
    // Two codes side by side are apart enough that a camera takes one of them.
    const int side = wifi ? 190 : 230;
    if (wifi)
        h += QStringLiteral("</td><td width=\"%1\" align=\"center\" valign=\"top\"><b>%2</b><br/><img src=\"wifi\" "
                            "width=\"%3\" height=\"%3\"/><br/><span style=\"font-size:11px\">%4</span>")
                 .arg(side + 30).arg(esc(tr("1. Join the Wi-Fi"))).arg(side).arg(esc(page.wifi.name));
    h += QStringLiteral("</td><td width=\"%1\" align=\"center\" valign=\"top\">%2<img src=\"qr\" width=\"%3\" "
                        "height=\"%3\"/><br/><span style=\"font-size:11px\">%4</span></td></tr></table>")
             .arg(side + 20)
             .arg(wifi ? QStringLiteral("<b>%1</b><br/>").arg(esc(tr("2. Open your page"))) : QString())
             .arg(side).arg(esc(page.address));

    h += QStringLiteral("<h2>%1</h2>").arg(esc(manager ? tr("What you see") : tr("What you do")));
    if (!s.job.isEmpty())
        h += QStringLiteral("<p style=\"font-size:16px\">%1</p>").arg(esc(s.job));
    if (spotter)
    {
        if (s.hazards.isEmpty())
            h += QStringLiteral("<p>%1</p>").arg(esc(tr("No hazard is yours yet. Ask the board operator.")));
        else
        {
            h += QStringLiteral("<p>%1</p>").arg(esc(tr("You watch these. They stay off until you clear them:")));
            QStringList rows;
            for (const PhoneSheet::Hazard &z : s.hazards)
            {
                QStringList more;
                if (z.clearanceMm > 0.0)
                    more << tr("keep everyone %1 away").arg(MeasurementUnits::formatLength(z.clearanceMm));
                if (!z.others.isEmpty())
                    more << tr("%1 must clear it too").arg(z.others);
                if (!z.notes.isEmpty())
                    more << z.notes;
                rows << QStringLiteral("<b>%1</b>%2").arg(esc(z.name),
                                                          more.isEmpty() ? QString()
                                                                         : esc(QStringLiteral(": ") + more.join(QStringLiteral("; "))));
            }
            h += QStringLiteral("<ul>%1</ul>").arg(list(rows));
            QStringList how;
            // Told apart by name when they are not all worked the same way.
            const bool mixed = int(s.hasRunning()) + int(s.hasMustHold()) + int(s.hasBurst()) > 1;
            auto which = [&s, mixed](const std::function<bool(const PhoneSheet::Hazard &)> &is) {
                QStringList names;
                for (const PhoneSheet::Hazard &z : s.hazards)
                    if (is(z))
                        names << z.name;
                return mixed ? QStringLiteral("<b>%1</b>: ").arg(esc(names.join(QStringLiteral(", ")))) : QString();
            };
            if (s.hasRunning())
                how << which([](const PhoneSheet::Hazard &z) { return !z.burst && !z.mustHold; })
                           + tr("<b>Before the cue</b>, look. If it is clear, tap <b>ARM</b> once: there is nothing to "
                                "hold. Armed after the GO, it misses that cue.");
            if (s.hasMustHold())
                how << which([](const PhoneSheet::Hazard &z) { return z.mustHold; })
                           + tr("<b>Before the cue</b>, look. If it is clear, tap <b>ARM</b>, then press <b>HOLD</b> "
                                "before the GO and keep it pressed. Let go, and it goes off.");
            if (s.hasBurst())
                how << which([](const PhoneSheet::Hazard &z) { return z.burst; })
                           + tr("<b>At STANDBY</b>, look. If it is clear, press <b>HOLD</b> and keep it pressed. Let "
                                "go, and it stops.");
            how << tr("<b>Anything wrong? Tap KILL.</b> Every hazard goes off at once.");
            h += QStringLiteral("<ul>%1</ul>").arg(list(how));
        }
    }
    else if (manager)
        h += QStringLiteral("<ul>%1</ul>")
                 .arg(list({ tr("<b>On stage</b>: the cue that is on, what it called, and curtains still moving."),
                             tr("<b>Next</b>: the cue the next GO plays, its note, and everyone in it. Green is "
                                "standing by. Amber has not answered yet. Dashed has no phone: call them on headset."),
                             tr("<b>Coming up</b>: the cues after it, and who each one calls."),
                             tr("On an iPad, the script or every cue is beside them, and follows along."),
                             tr("It only looks. Nothing on it plays a cue or answers for anybody.") }))
             + QStringLiteral("<p>%1</p>").arg(esc(tr("Have the calling script on paper too, in case the Wi-Fi goes. On "
                                                      "the console: Show Tree ▸ More ▸ Cue Sheet… ▸ Calling Script… ▸ "
                                                      "PDF…")));
    else
        h += QStringLiteral("<ul>%1</ul>")
                 .arg(list({ tr("<b>STANDBY</b> on your phone: get ready, then tap <b>Standing by</b>."),
                             tr("<b>GO</b> on your phone: do it.") }));

    if (!manager)
        h += QStringLiteral("<h2>%1</h2>").arg(esc(spotter ? tr("Cues to watch for") : tr("Your cues")));
    if (manager)
        ;   // everybody's: the calling script has them
    else if (s.cues.isEmpty())
        h += QStringLiteral("<p>%1</p>").arg(esc(spotter ? tr("No cue uses your hazards yet.")
                                                         : tr("No cue has a call for you yet.")));
    else
    {
        // The head repeats on every page the cues run on to.
        h += QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"4\" border=\"1\" "
                            "style=\"border-collapse:collapse; border-color:#888\"><thead><tr>"); // colour-ok: ink on paper
        for (const QString &t : { tr("Cue"), tr("What happens"), tr("Comes"), tr("Get ready after"), tr("Also in this cue") })
            h += QStringLiteral("<th>%1</th>").arg(esc(t));
        h += QStringLiteral("</tr></thead>");
        QString song;
        for (const PhoneSheet::Cue &c : s.cues)
        {
            const QString now = QStringList({ c.list, c.section }).join(QStringLiteral(" · "));
            if (now != song && !(c.list.isEmpty() && c.section.isEmpty()))
                h += QStringLiteral("<tr><td class=\"song\" colspan=\"5\">%1</td></tr>")
                         .arg(esc(c.list.isEmpty() ? c.section : c.section.isEmpty() ? c.list : now));
            song = now;
            auto lines = [](const QStringList &l) {
                QStringList out;
                for (const QString &x : l)
                    out << esc(x);
                return out.join(QStringLiteral("<br/>"));
            };
            h += QStringLiteral("<tr><td class=\"cue\" width=\"24%\"><b>%1</b> %2</td><td class=\"cue\" width=\"26%\"><b>%3</b></td>"
                                "<td class=\"cue\" width=\"12%\">%4</td><td class=\"cue\" width=\"16%\">%5</td>"
                                "<td class=\"cue\" width=\"22%\">%6</td></tr>")
                     .arg(esc(c.number), esc(c.name), lines(c.does), esc(c.comes),
                          c.after.isEmpty() ? esc(tr("the start")) : esc(c.after), lines(c.also));
        }
        h += QStringLiteral("</table>");
    }
    doc->setHtml(h);
    doc->setPageSize(QSizeF(kWidth, kHeight));
    return doc;
}

int PhoneSheetPrint::pageCount(const PhoneSheetPage &page)
{
    const std::unique_ptr<QTextDocument> doc(document(page));
    return qMax(1, doc->pageCount());
}

void PhoneSheetPrint::paint(QPainter *painter, const QRect &area, const PhoneSheetPage &page, int index)
{
    const std::unique_ptr<QTextDocument> doc(document(page));
    const int pages = qMax(1, doc->pageCount());
    painter->save();
    painter->fillRect(area, Qt::white);
    painter->translate(area.topLeft());
    const qreal scale = qMin(area.width() / qreal(kWidth), area.height() / qreal(kHeight + kFooter));
    painter->scale(scale, scale);

    painter->save();
    painter->setClipRect(QRectF(0, 0, kWidth, kHeight));
    painter->translate(0, -index * qreal(kHeight));
    QAbstractTextDocumentLayout::PaintContext ctx;
    ctx.palette.setColor(QPalette::Text, Qt::black);
    ctx.clip = QRectF(0, index * qreal(kHeight), kWidth, kHeight);
    doc->documentLayout()->draw(painter, ctx);
    painter->restore();

    QFont small = painter->font();
    small.setPixelSize(11);
    painter->setFont(small);
    painter->setPen(Qt::black);
    const QRect foot(0, kHeight + 4, kWidth, kFooter - 4);
    painter->drawLine(foot.topLeft(), foot.topRight());
    // A line each: side by side, a long name ran into the words at the right.
    const bool manager = page.sheet.role == PhoneSheet::StageManager;
    const QString made = QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat);
    painter->drawText(foot, Qt::AlignLeft | Qt::AlignTop,
                      (manager ? tr("%1, page %2 of %3. Made %4.") : tr("%1, page %2 of %3. Made %4: cues change, so check the date."))
                          .arg(page.sheet.name).arg(index + 1).arg(pages).arg(made));
    // The stage manager's code is no secret of its own: only another PIN stops a lost one.
    painter->drawText(foot, Qt::AlignLeft | Qt::AlignBottom,
                      manager ? tr("Lost it? Tell the board operator: the crew PIN must change.")
                              : tr("Lost it? Tell the board operator: it needs a New QR."));
    painter->restore();
}

bool PhoneSheetPrint::print(const QList<PhoneSheetPage> &pages, QWidget *parent, QString *why)
{
    QPrinter printer(QPrinter::HighResolution);
    if (!PhoneQrSheet::askPrinter(&printer, parent, tr("Phone sheets"), tr("Print Sheets")))
        return false;
    QPainter painter(&printer);
    if (!painter.isActive())
    {
        if (why != nullptr)
            *why = tr("Could not print: the printer did not start.");
        return false;
    }
    bool first = true;
    for (const PhoneSheetPage &p : pages)
        for (int i = 0, n = pageCount(p); i < n; ++i)
        {
            if (!first)
                printer.newPage();
            first = false;
            // The painter's origin is the printable area's corner.
            paint(&painter, QRect(QPoint(0, 0), printer.pageRect(QPrinter::DevicePixel).toRect().size()), p, i);
        }
    return true;
}

/****************************************************************************
 * PhoneSheetDialog
 ****************************************************************************/

void PhoneSheetDialog::setRunner(const std::function<void(PhoneSheetDialog *)> &runner)
{
    s_runner = runner;
}

void PhoneSheetDialog::run(PhoneSheetDialog *dialog)
{
    if (s_runner)
        s_runner(dialog);
    else
        dialog->exec();
}

PhoneSheetDialog::PhoneSheetDialog(Doc *doc, const QList<PhoneSheetPage> &pages, const QString &pin, QWidget *parent)
    : QDialog(parent)
    , m_doc(doc)
    , m_pages(pages)
{
    setObjectName(QStringLiteral("phoneSheetDialog"));
    setWindowTitle(tr("Print Sheets"));
    setProperty("helpTopic", QStringLiteral("show-control.md#a-sheet-for-each-phone-user"));
    resize(760, 440);
    QVBoxLayout *root = new QVBoxLayout(this);
    QLabel *intro = new QLabel(tr("A page each: their QR code and PIN, what they do, and the cues to watch for. "
                                  "Type what they do in your own words; it is kept with the show."), this);
    intro->setWordWrap(true);
    root->addWidget(intro);

    m_table = new QTableWidget(int(pages.size()), 4, this);
    m_table->setObjectName(QStringLiteral("phoneSheetTable"));
    m_table->setAccessibleName(tr("Who gets a sheet"));
    m_table->setHorizontalHeaderLabels({ tr("Name"), tr("Phone"), tr("Cues"), tr("What they do") });
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(JobCol, QHeaderView::Stretch);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    // In Operate the show is not changed: the words are to read.
    const bool readOnly = doc->mode() == Doc::Operate;
    for (int r = 0; r < pages.size(); ++r)
    {
        const PhoneSheet &s = pages.at(r).sheet;
        QTableWidgetItem *name = new QTableWidgetItem(s.name);
        name->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        name->setCheckState(Qt::Checked);
        m_table->setItem(r, NameCol, name);
        const bool manager = s.role == PhoneSheet::StageManager;
        QTableWidgetItem *role = new QTableWidgetItem(s.role == PhoneSheet::Spotter ? tr("Spotter")
                                                      : manager                     ? tr("Every call")
                                                                                    : tr("Crew"));
        role->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_table->setItem(r, RoleCol, role);
        QTableWidgetItem *cues = new QTableWidgetItem(manager            ? tr("all")
                                                      : s.cues.isEmpty() ? tr("none yet")
                                                                         : QString::number(s.cues.size()));
        cues->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_table->setItem(r, CuesCol, cues);
        if (manager)
        {
            // The same page for everyone who calls: there are no words of theirs to keep.
            QTableWidgetItem *job = new QTableWidgetItem(tr("Calls the show"));
            job->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            m_table->setItem(r, JobCol, job);
            continue;
        }
        QLineEdit *job = new QLineEdit(s.job, m_table);
        job->setMaxLength(300);
        job->setReadOnly(readOnly);
        job->setAccessibleName(tr("What %1 does").arg(s.name));
        job->setPlaceholderText(s.role == PhoneSheet::Spotter ? tr("Watch the front truss from stage left…")
                                                              : tr("Pull the main drape from stage right…"));
        m_table->setCellWidget(r, JobCol, job);
    }
    root->addWidget(m_table, 1);
    connect(m_table, &QTableWidget::itemChanged, this, &PhoneSheetDialog::refresh);

    QHBoxLayout *pinRow = new QHBoxLayout;
    QLabel *pinLabel = new QLabel(tr("Crew PIN:"), this);
    m_pin = new QLineEdit(this);
    m_pin->setObjectName(QStringLiteral("phoneSheetPin"));
    m_pin->setMaxLength(8);
    m_pin->setMaximumWidth(110);
    m_pin->setToolTip(tr("Printed on every sheet. Leave it empty for a line to write it on."));
    pinLabel->setBuddy(m_pin);
    m_setPin = new QPushButton(tr("Set Crew PIN…"), this);
    m_setPin->setObjectName(QStringLiteral("phoneSheetSetPin"));
    m_setPin->setAutoDefault(false);
    m_pinNote = new QLabel(this);
    m_pinNote->setObjectName(QStringLiteral("phoneSheetPinNote"));
    m_pinNote->setWordWrap(true);
    pinRow->addWidget(pinLabel);
    pinRow->addWidget(m_pin);
    pinRow->addWidget(m_setPin);
    pinRow->addWidget(m_pinNote, 1);
    root->addLayout(pinRow);
    connect(m_pin, &QLineEdit::textChanged, this, &PhoneSheetDialog::refresh);
    connect(m_setPin, &QPushButton::clicked, this, [this]() {
        const QString set = m_pinSetter ? m_pinSetter() : QString();
        if (!set.isEmpty())
            m_pin->setText(set);
        refresh();
    });

    m_wifi = PhoneWifi::on(PhoneWifi::networkOf(doc->webAccess()));
    m_wifiNote = new QLabel(this);
    m_wifiNote->setObjectName(QStringLiteral("phoneSheetWifi"));
    m_wifiNote->setWordWrap(true);
    const QString problem = PhoneWifi::passwordProblem(m_wifi.password);
    m_wifiNote->setText(!m_wifi.isSet()
        ? tr("No Wi-Fi name yet, so each sheet has a line to write it on. With its name and password in Settings ▸ "
             "Network, each sheet has a code that joins it.")
        : problem.isEmpty() ? tr("Wi-Fi: %1. A code that joins it is on every sheet.").arg(m_wifi.name)
                            : tr("Wi-Fi: %1. %2 Put it right in Settings ▸ Network.").arg(m_wifi.name, problem));
    root->addWidget(m_wifiNote);

    const QString address = pages.isEmpty() ? QString() : QUrl(pages.first().address).authority();
    QLabel *where = new QLabel(tr("The codes open this computer, at %1. Print on the computer that runs the show, "
                                  "while it is on that network, and print again if the address changes. "
                                  "A lost sheet has a code and the PIN on it: press New QR for that person (the stage manager's: "
                                  "change the crew PIN).").arg(address), this);
    where->setObjectName(QStringLiteral("phoneSheetWhere"));
    where->setWordWrap(true);
    root->addWidget(where);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_codes = buttons->addButton(tr("QR Codes Only…"), QDialogButtonBox::ActionRole);
    m_codes->setObjectName(QStringLiteral("phoneSheetCodes"));
    m_codes->setToolTip(tr("Every phone's QR code on one sheet, to cut up. No PIN is on it."));
    m_codes->setAutoDefault(false);
    m_print = buttons->addButton(tr("Print…"), QDialogButtonBox::ActionRole);
    m_print->setObjectName(QStringLiteral("phoneSheetPrint"));
    m_print->setDefault(true);
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_codes, &QPushButton::clicked, this, [this]() {
        m_choice = Codes;
        accept();
    });
    connect(m_print, &QPushButton::clicked, this, [this]() {
        m_choice = Sheets;
        accept();
    });
    const CrewCalls *crew = doc->crewCalls();
    if (crew != nullptr && crew->checkPin(pin))
        m_pin->setText(pin);
    refresh();
}

void PhoneSheetDialog::setPinSetter(const std::function<QString()> &setter)
{
    m_pinSetter = setter;
    refresh();
}

void PhoneSheetDialog::refresh()
{
    const CrewCalls *crew = m_doc->crewCalls();
    const ShowOperate *op = m_doc->operateSettings();
    const bool has = crew != nullptr && crew->hasPin();
    const QString pin = m_pin->text();
    bool ok = true;
    QString note;
    if (!has)
        note = tr("No crew PIN yet. The phones need one: the show's PIN also works GO and opens Design.");
    else if (pin.isEmpty())
        note = tr("Type it to print it, or leave it empty for a line to write it on.");
    else if (!crew->checkPin(pin))
    {
        ok = false;
        note = tr("That is not the crew PIN.");
    }
    else if (op != nullptr && op->checkPin(pin))
    {
        ok = false;
        note = tr("That is the show's PIN too, which works GO and opens Design. Set another crew PIN first.");
    }
    m_pinNote->setText(note);
    m_pin->setEnabled(has);
    m_setPin->setVisible(!has && m_pinSetter);
    bool any = false;
    for (int r = 0; r < m_table->rowCount(); ++r)
        any = any || (m_table->item(r, NameCol) != nullptr && m_table->item(r, NameCol)->checkState() == Qt::Checked);
    if (m_print != nullptr)
        m_print->setEnabled(ok && any);
}

QList<PhoneSheetPage> PhoneSheetDialog::chosen() const
{
    QList<PhoneSheetPage> out;
    for (int r = 0; r < m_pages.size(); ++r)
    {
        if (m_table->item(r, NameCol)->checkState() != Qt::Checked)
            continue;
        PhoneSheetPage p = m_pages.at(r);
        if (const QLineEdit *job = qobject_cast<QLineEdit *>(m_table->cellWidget(r, JobCol)))
            p.sheet.job = job->text().simplified();
        p.pin = m_pin->text();
        p.wifi = m_wifi;
        out << p;
    }
    return out;
}

QHash<QString, QString> PhoneSheetDialog::changedJobs() const
{
    QHash<QString, QString> out;
    for (int r = 0; r < m_pages.size(); ++r)
    {
        const PhoneSheet &s = m_pages.at(r).sheet;
        const QLineEdit *job = qobject_cast<QLineEdit *>(m_table->cellWidget(r, JobCol));
        const QString now = job != nullptr ? job->text().simplified() : s.job;
        if (now != s.job)
            out.insert(PhoneSheet::key(s.role, s.id), now);
    }
    return out;
}
