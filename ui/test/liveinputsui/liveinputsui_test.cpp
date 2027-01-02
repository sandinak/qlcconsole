/*
  Q Light Controller Plus
  liveinputsui_test.cpp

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

#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QApplication>
#include <QTreeWidget>
#include <QPushButton>
#include <QMessageBox>
#include <QUdpSocket>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QSettings>
#include <QPainter>
#include <QSpinBox>
#include <QDialog>
#include <QLabel>
#include <QTimer>
#include <QMenu>
#include <QtTest>
#include <QDir>
#include <functional>

#include "../../../engine/test/common/stdprelude.h"
#define protected public
#include "monitor.h"
#undef protected

#include "../../../engine/test/common/steppedshow.h"
#include "../../../engine/test/common/oscsay.h"
#include "liveinputsui_test.h"
#include "liveinputlistener.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "showcontrolsyncpage.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "liveinputspanel.h"
#include "showtreeview.h"
#include "liveinputs.h"
#include "showstatus.h"
#include "stagetarget.h"
#include "functionparent.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "scene.h"
#include "truss.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
/** However busy the machine, a datagram on the same computer is there by now. */
const int kSoon = 30000;

int freePort()
{
    QUdpSocket probe;
    probe.bind(QHostAddress(QHostAddress::AnyIPv4), 0, QUdpSocket::DontShareAddress);
    return probe.localPort();
}

/** @a listener on, on a port nothing else has. */
int listen(LiveInputListener &listener)
{
    for (int attempt = 0; attempt < 10; ++attempt)
    {
        listener.setPort(freePort());
        listener.setOn(true);
        if (listener.state() == LiveInputListener::Listening || listener.state() == LiveInputListener::Away)
            return LiveInputListener::port();
    }
    return -1;
}

LiveInputs::Input row(const QString &name, const QString &address)
{
    LiveInputs::Input in;
    in.name = name;
    in.address = address;
    return in;
}

StageTarget *person(Doc *doc, const QString &name, float x = 0.0f)
{
    StageTarget *t = doc->monitorProperties()->addStageTarget();
    t->setName(name);
    t->setKind(StageTarget::Kind::Person);
    t->setPosition(QVector3D(x, 0, 0));
    return t;
}

/** Do @a what in the window that opens next. */
void inTheWindow(const std::function<void(QDialog *)> &what)
{
    QTimer::singleShot(0, qApp, [what]() {
        QDialog *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(d != nullptr);
        what(d);
        if (d->isVisible())
            d->reject();
    });
}

QStringList column(const QTreeWidget *list, int c)
{
    QStringList out;
    for (int i = 0; i < list->topLevelItemCount(); ++i)
        out << list->topLevelItem(i)->text(c);
    return out;
}

QAction *actionIn(QMenu *menu, const QString &text)
{
    for (QAction *a : menu->actions())
    {
        if (a->text() == text)
            return a;
        if (a->menu() != nullptr)
            if (QAction *in = actionIn(a->menu(), text))
                return in;
    }
    return nullptr;
}

const ShowStatus::Entry *footer(QList<ShowStatus::Entry> &all)
{
    all = ShowStatus::instance()->allEntries();
    for (const ShowStatus::Entry &e : std::as_const(all))
        if (e.key == QLatin1String("liveinputs.quiet"))
            return &e;
    return nullptr;
}

QString rowOf(const QStringList &rows, const QString &label)
{
    for (const QString &r : rows)
        if (r.startsWith(label + QLatin1String(" |")))
            return r;
    return QString();
}
}

void LiveInputsUi_Test::init()
{
    QSettings().clear();
    m_doc = new Doc(this);
}

void LiveInputsUi_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
    QList<ShowStatus::Entry> all;
    QVERIFY(footer(all) == nullptr);        // nothing left behind by a show that has gone
}

/****************************************************************************
 * The listener
 ****************************************************************************/

/* A port open to a network is somebody's choice: with nothing set, there is
   none, and none after the show has rows and somebody a mic. */
void LiveInputsUi_Test::offUntilAskedFor()
{
    QVERIFY(!LiveInputListener::isOn());
    QCOMPARE(LiveInputListener::port(), 53200);
    QVERIFY(LiveInputListener::from().isEmpty());
    LiveInputListener listener(m_doc);
    m_doc->liveInputs()->add(row("Mark", "/a"));
    m_doc->liveInputs()->setTargetsOf("Mark", { person(m_doc, "Mark")->id() });
    QCOMPARE(listener.state(), LiveInputListener::Off);
    QCOMPARE(listener.status(), QString("Off"));
    QCOMPARE(listener.findChild<QUdpSocket *>()->state(), QAbstractSocket::UnconnectedState);

    // On, off: the port is let go of.
    const int port = listen(listener);
    QVERIFY(port > 0);
    QUdpSocket other;
    QVERIFY(!other.bind(QHostAddress(QHostAddress::LocalHost), quint16(port), QUdpSocket::DontShareAddress));
    listener.setOn(false);
    QVERIFY(other.bind(QHostAddress(QHostAddress::LocalHost), quint16(port), QUdpSocket::DontShareAddress));
}

/* Until a network is picked the port isn't open to one at all: from this
   computer's own address on a network nothing gets in, not even to be
   refused. */
void LiveInputsUi_Test::hearsThisComputerOnly()
{
    LiveInputs *in = m_doc->liveInputs();
    in->add(row("Mark", "/studiolive/line/1"));
    LiveInputListener listener(m_doc);
    const int port = listen(listener);
    QVERIFY(port > 0);
    QCOMPARE(listener.findChild<QUdpSocket *>()->localAddress(), QHostAddress(QHostAddress::LocalHost));
    QVERIFY2(listener.status().contains("this computer only"), qPrintable(listener.status()));

    QUdpSocket mixer;
    mixer.writeDatagram(OscSay::message("/studiolive/line/1", 0.75f, "Mark"), QHostAddress::LocalHost,
                        quint16(port));
    QTRY_VERIFY_WITH_TIMEOUT(in->heard("Mark"), kSoon);
    QCOMPARE(in->level("Mark"), 0.75);
    QCOMPARE(in->state(0).from, QString("127.0.0.1"));
    QCOMPARE(in->state(0).label, QString("Mark"));
    // A row for it: the look once a second counts it.
    QTRY_COMPARE_WITH_TIMEOUT(listener.heardCount(), 1, kSoon);
}

void LiveInputsUi_Test::hearsTheNetworkPicked()
{
    const QList<LiveInputListener::Network> nets = LiveInputListener::networks();
    if (nets.isEmpty())
        QSKIP("this computer is on no network");
    LiveInputs *in = m_doc->liveInputs();
    in->add(row("Mark", "/a"));
    LiveInputListener listener(m_doc);
    listener.setFrom(nets.first().network);
    const int port = listen(listener);
    QVERIFY(port > 0);
    QCOMPARE(listener.state(), LiveInputListener::Listening);
    QVERIFY2(listener.status().contains(nets.first().network), qPrintable(listener.status()));
    // From this computer's address there, and from the computer itself.
    QUdpSocket there;
    QVERIFY(there.bind(QHostAddress(nets.first().address)));
    there.writeDatagram(OscSay::message("/a", 0.5f), QHostAddress(nets.first().address), quint16(port));
    QTRY_COMPARE_WITH_TIMEOUT(in->level("Mark"), 0.5, kSoon);
    QCOMPARE(in->state(0).from, nets.first().address);
    QUdpSocket here;
    here.writeDatagram(OscSay::message("/a", 0.25f), QHostAddress::LocalHost, quint16(port));
    QTRY_COMPARE_WITH_TIMEOUT(in->level("Mark"), 0.25, kSoon);
    QVERIFY(listener.refused().isEmpty());
}

/* The rule every listener follows: only the network that was picked. From
   another one a perfectly good message is not read, and the page says who. */
void LiveInputsUi_Test::aNetworkNotPickedIsNotRead()
{
    const QList<LiveInputListener::Network> nets = LiveInputListener::networks();
    if (nets.isEmpty())
        QSKIP("this computer is on no network");
    LiveInputs *in = m_doc->liveInputs();
    in->add(row("Mark", "/a"));
    LiveInputListener listener(m_doc);
    listener.setFrom("203.0.113.0/24");
    const int port = listen(listener);
    QVERIFY(port > 0);
    QUdpSocket there;
    QVERIFY(there.bind(QHostAddress(nets.first().address)));
    there.writeDatagram(OscSay::message("/a", 0.5f), QHostAddress(nets.first().address), quint16(port));
    there.writeDatagram(OscSay::message("/new", 0.5f), QHostAddress(nets.first().address), quint16(port));
    QTRY_VERIFY_WITH_TIMEOUT(!listener.refused().isEmpty(), kSoon);
    QVERIFY2(listener.refused().contains(nets.first().address), qPrintable(listener.refused()));
    // One from here says the two before it have been through.
    QUdpSocket here;
    here.writeDatagram(OscSay::message("/last", 0.5f), QHostAddress::LocalHost, quint16(port));
    QTRY_COMPARE_WITH_TIMEOUT(in->strays().size(), 1, kSoon);
    QCOMPARE(in->strays().first().address, QString("/last"));
    QVERIFY(!in->heard("Mark"));
    QCOMPARE(in->state(0).agoMs, qint64(-1));
}

void LiveInputsUi_Test::aNetworkThatIsAway()
{
    LiveInputListener listener(m_doc);
    listener.setFrom("203.0.113.7/24");
    QCOMPARE(LiveInputListener::from(), QString("203.0.113.0/24"));
    QVERIFY(listen(listener) > 0);
    QCOMPARE(listener.state(), LiveInputListener::Away);
    QVERIFY2(listener.status().contains("isn't on 203.0.113.0/24"), qPrintable(listener.status()));
    // Not a network: this computer only.
    listener.setFrom("anything");
    QCOMPARE(LiveInputListener::from(), QString());
    QCOMPARE(listener.state(), LiveInputListener::Listening);
}

void LiveInputsUi_Test::aBusyPortIsTakenLater()
{
    QUdpSocket other;
    QVERIFY(other.bind(QHostAddress(QHostAddress::LocalHost), 0, QUdpSocket::DontShareAddress));
    LiveInputListener listener(m_doc);
    listener.setPort(other.localPort());
    listener.setOn(true);
    QCOMPARE(listener.state(), LiveInputListener::Failed);
    QVERIFY2(listener.status().contains(QString::number(other.localPort())), qPrintable(listener.status()));
    other.close();
    QTRY_COMPARE_WITH_TIMEOUT(listener.state(), LiveInputListener::Listening, kSoon);
}

/* Whatever arrives, and however much: the window goes on working and what is
   kept has an end. */
void LiveInputsUi_Test::aFloodAndGarbage()
{
    LiveInputs *in = m_doc->liveInputs();
    in->add(row("Mark", "/a"));
    LiveInputListener listener(m_doc);
    const int port = listen(listener);
    QVERIFY(port > 0);
    QUdpSocket out;
    const QHostAddress here(QHostAddress::LocalHost);
    QByteArray noise(1400, char(0xff));
    int beats = 0;
    QTimer beat;
    connect(&beat, &QTimer::timeout, this, [&beats]() { ++beats; });
    beat.start(1);
    for (int round = 0; round < 20; ++round)
    {
        for (int i = 0; i < 100; ++i)
        {
            const int n = round * 100 + i;
            out.writeDatagram(OscSay::message("/flood/" + QByteArray::number(n), 0.5f, "Somebody"), here,
                              quint16(port));
            noise[n % noise.size()] = char(n);
            out.writeDatagram(noise, here, quint16(port));
        }
        QTest::qWait(1);
    }
    QVERIFY(beats > 5);
    // The one that matters is heard in the middle of it.
    QTRY_VERIFY_WITH_TIMEOUT((out.writeDatagram(OscSay::message("/a", 1.0f), here, quint16(port)),
                              in->heard("Mark")), kSoon);
    QVERIFY(in->strays().size() <= LiveInputs::mostStrays());
    QVERIFY(in->strays().size() > 0);
    QVERIFY(listener.refused().contains("isn't an OSC message"));
}

/* A show that follows live inputs says when it has none; one that doesn't
   never says a word. */
void LiveInputsUi_Test::theFooterSaysSo()
{
    QList<ShowStatus::Entry> all;
    LiveInputs *in = m_doc->liveInputs();
    LiveInputListener listener(m_doc);
    m_doc->setMode(Doc::Operate);
    QVERIFY(footer(all) == nullptr);
    m_doc->setMode(Doc::Design);
    in->add(row("Mark", "/a"));
    m_doc->setMode(Doc::Operate);
    QVERIFY(footer(all) == nullptr);        // a list nobody uses yet
    m_doc->setMode(Doc::Design);
    in->setTargetsOf("Mark", { person(m_doc, "Mark")->id() });
    QVERIFY(footer(all) == nullptr);        // off while designing is no problem
    m_doc->setMode(Doc::Operate);
    QVERIFY(footer(all) != nullptr);
    QCOMPARE(footer(all)->severity, ShowStatus::Warning);
    QVERIFY2(footer(all)->summary.contains("doesn't listen"), qPrintable(footer(all)->summary));

    // Listening, and nothing comes: said after a few seconds, not at once.
    const int port = listen(listener);
    QVERIFY(port > 0);
    QVERIFY(footer(all) == nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(footer(all) != nullptr, kSoon);
    QVERIFY2(footer(all)->summary.contains("No live input"), qPrintable(footer(all)->summary));
    // And taken back when it does.
    QUdpSocket mixer;
    QTRY_VERIFY_WITH_TIMEOUT((mixer.writeDatagram(OscSay::message("/a", 0.5f), QHostAddress::LocalHost,
                                                  quint16(port)), footer(all) == nullptr), kSoon);
    m_doc->setMode(Doc::Design);
}

/****************************************************************************
 * The page
 ****************************************************************************/

void LiveInputsUi_Test::thePageFollowsTheListener()
{
    LiveInputsPanel page(m_doc);
    QCheckBox *on = page.findChild<QCheckBox *>("liveInputsOn");
    QSpinBox *port = page.findChild<QSpinBox *>("liveInputsPort");
    QComboBox *from = page.findChild<QComboBox *>("liveInputsFrom");
    QLabel *status = page.findChild<QLabel *>("liveInputsStatus"), *where = page.findChild<QLabel *>("liveInputsWhere");
    QVERIFY(on && port && from && status && where);
    QVERIFY(!on->isEnabled());          // no listener yet
    LiveInputListener listener(m_doc);
    page.setListener(&listener);
    QVERIFY(on->isEnabled() && !on->isChecked());
    QCOMPARE(port->value(), 53200);
    QCOMPARE(from->currentText(), QString("This Computer Only"));
    QCOMPARE(page.summary(), QString("Off"));

    QSignalSpy summary(&page, &LiveInputsPanel::summaryChanged);
    port->setValue(freePort());
    on->click();
    QTRY_COMPARE_WITH_TIMEOUT(listener.state(), LiveInputListener::Listening, kSoon);
    QCOMPARE(status->text(), listener.status());
    QVERIFY(where->text().contains(QString::number(port->value())));
    QVERIFY(summary.count() > 0);
    QCOMPARE(page.summary(), QString("Port %1 · nothing in the list").arg(port->value()));
    m_doc->liveInputs()->add(row("Mark", "/a"));
    QCOMPARE(page.summary(), QString("Port %1 · 0 of 1 heard").arg(port->value()));

    // Every network this computer is on, once; picking one is the setting.
    for (const LiveInputListener::Network &n : LiveInputListener::networks())
        QVERIFY(from->findData(n.network) > 0);
    if (from->count() > 1)
    {
        from->setCurrentIndex(1);
        emit from->activated(1);
        QCOMPARE(LiveInputListener::from(), from->itemData(1).toString());
        QVERIFY(!where->text().startsWith("The other app sends to 127"));
    }
    // One that has gone stays picked, and says so.
    listener.setFrom("203.0.113.0/24");
    QCOMPARE(from->currentText(), QString("203.0.113.0/24 (not on this computer now)"));
    QVERIFY(page.summary().endsWith("its network is away"));
    on->click();
    QCOMPARE(listener.state(), LiveInputListener::Off);
}

void LiveInputsUi_Test::theRowOnShowControl()
{
    ShowControlSyncPage page(m_doc);
    LiveInputListener listener(m_doc);
    page.setLiveInputListener(&listener);
    QStringList live;
    for (const QStringList &r : page.summary())
        if (r.at(0) == QLatin1String("live"))
            live = r;
    QCOMPARE(live.value(1), QString("Live inputs"));
    QCOMPARE(live.value(2), QString("Off"));
    QSignalSpy changed(&page, &ShowControlSyncPage::summaryChanged);
    QVERIFY(listen(listener) > 0);
    QTRY_VERIFY(changed.count() > 0);
    QVERIFY(page.liveInputs() != nullptr);
}

/* The mixer calls a channel by who sings into it: the person on the plot
   with that name gets the mic, unless they have one. */
void LiveInputsUi_Test::addingGivesTheMicToThatPerson()
{
    LiveInputs *in = m_doc->liveInputs();
    StageTarget *mark = person(m_doc, "mark "), *ellie = person(m_doc, "Ellie"), *ann = person(m_doc, "Ann");
    in->add(row("Hand-held", "/h"));
    ellie->setMics({ "Hand-held" });
    in->hear("/studiolive/line/10", 0.1, "Ann", "10.0.0.5");
    in->hear("/studiolive/line/2", 0.5, "Mark", "10.0.0.5");
    in->hear("/studiolive/line/3", 0.5, "Ellie", "10.0.0.5");
    in->hear("/studiolive/line/4", 0.5, "", "10.0.0.5");
    LiveInputsPanel page(m_doc);
    page.show();
    QTreeWidget *strays = page.findChild<QTreeWidget *>("liveInputsStrays"),
                *list = page.findChild<QTreeWidget *>("liveInputsList");
    QPushButton *add = page.findChild<QPushButton *>("liveInputsAdd"),
                *all = page.findChild<QPushButton *>("liveInputsAddAll");
    QCOMPARE(column(strays, 0), QStringList({ "Mark", "Ellie", "(no name)", "Ann" }));
    QVERIFY(!add->isEnabled());
    strays->topLevelItem(3)->setSelected(true);
    QVERIFY(add->isEnabled());
    add->click();
    QCOMPARE(in->names(), QStringList({ "Hand-held", "Ann" }));
    QCOMPARE(ann->mics(), QStringList("Ann"));
    QCOMPARE(list->currentItem()->text(0), QString("Ann"));
    QCOMPARE(strays->topLevelItemCount(), 3);
    all->click();
    QCOMPARE(in->names(), QStringList({ "Hand-held", "Ann", "Mark", "Ellie", "Input 4" }));
    QCOMPARE(mark->mics(), QStringList("Mark"));
    QCOMPARE(ellie->mics(), QStringList("Hand-held"));
    QCOMPARE(column(list, 1), QStringList({ "Ellie", "Ann", "mark ", "nobody's yet", "nobody's yet" }));
    QVERIFY(!all->isEnabled());
}

/* A name from the network is letters, never a page: nothing here may guess
   that it is HTML. */
void LiveInputsUi_Test::namesArePlainText()
{
    LiveInputs *in = m_doc->liveInputs();
    const QString nasty = "<b>x</b><img src='file:///etc/passwd'>";
    in->hear("/<i>a</i>", 0.5, nasty, "10.0.0.5");
    LiveInputsPanel page(m_doc);
    page.show();
    page.findChild<QPushButton *>("liveInputsAddAll")->click();
    QCOMPARE(in->count(), 1);
    QTreeWidget *list = page.findChild<QTreeWidget *>("liveInputsList");
    QCOMPARE(list->topLevelItem(0)->text(0), in->names().first());
    for (int c = 0; c < list->columnCount(); ++c)
        QVERIFY2(!Qt::mightBeRichText(list->topLevelItem(0)->toolTip(c))
                     || !list->topLevelItem(0)->toolTip(c).contains("<i"),
                 qPrintable(list->topLevelItem(0)->toolTip(c)));
    for (const QLabel *l : page.findChildren<QLabel *>())
        QVERIFY(l->textFormat() == Qt::PlainText || !l->text().contains('<'));
    inTheWindow([](QDialog *d) {
        for (const QLabel *l : d->findChildren<QLabel *>())
            QVERIFY(l->textFormat() == Qt::PlainText || !l->text().contains('<'));
    });
    page.findChild<QPushButton *>("liveInputsEdit")->click();
}

void LiveInputsUi_Test::editingARow()
{
    LiveInputs *in = m_doc->liveInputs();
    in->add(row("Mark", "/a"));
    in->add(row("Ann", "/b"));
    StageTarget *mark = person(m_doc, "Mark");
    in->setTargetsOf("Mark", { mark->id() });
    in->hear("/a", -20, "", "10.0.0.5");
    LiveInputsPanel page(m_doc);
    page.show();
    QPushButton *edit = page.findChild<QPushButton *>("liveInputsEdit");
    QVERIFY(!edit->isEnabled());
    page.select("mark");
    QVERIFY(edit->isEnabled());
    inTheWindow([](QDialog *d) {
        QLineEdit *name = d->findChild<QLineEdit *>("liveInputName"),
                  *address = d->findChild<QLineEdit *>("liveInputAddress");
        QPushButton *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
        QLabel *why = d->findChild<QLabel *>("liveInputWhy");
        QVERIFY2(d->findChild<QLabel *>("liveInputNow")->text().contains("-20"),
                 qPrintable(d->findChild<QLabel *>("liveInputNow")->text()));
        QVERIFY(ok->isEnabled());
        name->setText("ANN");
        QVERIFY(!ok->isEnabled() && !why->text().isEmpty());
        name->setText("Mark Two");
        address->setText("/b");
        QVERIFY(!ok->isEnabled());
        address->setText("no slash");
        QVERIFY(!ok->isEnabled());
        address->setText("/a");
        QVERIFY(ok->isEnabled() && why->text().isEmpty());
        QDoubleSpinBox *low = d->findChild<QDoubleSpinBox *>("liveInputLow"),
                       *high = d->findChild<QDoubleSpinBox *>("liveInputHigh");
        low->setValue(0);
        high->setValue(0);
        QVERIFY(!ok->isEnabled());
        low->setValue(-60);
        QVERIFY(ok->isEnabled());
        d->findChild<QComboBox *>("liveInputQuiet")->setCurrentIndex(1);
        ok->click();
    });
    edit->click();
    const LiveInputs::Input now = in->inputs().first();
    QCOMPARE(now.name, QString("Mark Two"));
    QCOMPARE(now.low, -60.0);
    QCOMPARE(now.high, 0.0);
    QCOMPARE(now.quiet, LiveInputs::Holds);
    QCOMPARE(mark->mics(), QStringList("Mark Two"));        // who has it follows the name
    QCOMPARE(page.findChild<QTreeWidget *>("liveInputsList")->currentItem()->text(0), QString("Mark Two"));

    // The row went while the window was open: nothing is changed in its place.
    inTheWindow([in](QDialog *d) {
        d->findChild<QLineEdit *>("liveInputName")->setText("Other");
        in->remove(0);
        d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    });
    edit->click();
    QCOMPARE(in->names(), QStringList("Ann"));

    // A new one by hand.
    inTheWindow([](QDialog *d) {
        QPushButton *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
        QVERIFY(!ok->isEnabled());              // no address yet
        d->findChild<QLineEdit *>("liveInputName")->setText("Drums");
        d->findChild<QLineEdit *>("liveInputAddress")->setText("/drums");
        ok->click();
    });
    page.findChild<QPushButton *>("liveInputsNew")->click();
    QCOMPARE(in->names(), QStringList({ "Ann", "Drums" }));
}

void LiveInputsUi_Test::whoseMic()
{
    LiveInputs *in = m_doc->liveInputs();
    in->add(row("Hand-held", "/h"));
    in->add(row("Ann", "/a"));
    StageTarget *zoe = person(m_doc, "Zoe"), *bob = person(m_doc, "Bob & Co");
    StageTarget *drums = m_doc->monitorProperties()->addStageTarget();
    drums->setName("Drums");
    QMenu menu;
    LiveInputsPanel::fillTargetsMenu(&menu, m_doc, "Hand-held");
    // People first, the rest behind them; an & is a letter.
    QCOMPARE(menu.actions().first()->text(), QString("Bob && Co"));
    QVERIFY(menu.actions().last()->menu() != nullptr);
    QVERIFY(!actionIn(&menu, "Drums")->isChecked());
    actionIn(&menu, "Zoe")->trigger();
    actionIn(&menu, "Bob && Co")->trigger();
    actionIn(&menu, "Drums")->trigger();
    QCOMPARE(in->targetsOf("hand-held").size(), 3);
    actionIn(&menu, "Drums")->trigger();
    QCOMPARE(in->targetsOf("Hand-held").size(), 2);
    QVERIFY(drums->mics().isEmpty());
    QCOMPARE(zoe->mics(), QStringList("Hand-held"));

    // The other way round, from a target: a mic no row has any more can go.
    QStringList got;
    QMenu mics;
    LiveInputsPanel::fillMicsMenu(&mics, m_doc, { "Hand-held", "Gone" }, [&got](const QStringList &m) { got = m; });
    QCOMPARE(mics.actions().size(), 3);
    actionIn(&mics, "Gone")->trigger();
    QCOMPARE(got, QStringList("Hand-held"));
    actionIn(&mics, "Ann")->trigger();
    QCOMPARE(got, QStringList({ "Hand-held", "Gone", "Ann" }));
    QCOMPARE(LiveInputsPanel::micsText({}), QString("None"));
    Q_UNUSED(bob)
}

void LiveInputsUi_Test::removingAsksWhenItIsSomebodys()
{
    LiveInputs *in = m_doc->liveInputs();
    in->add(row("Mark", "/a"));
    in->add(row("Ann", "/b"));
    in->add(row("Zoe", "/c"));
    StageTarget *mark = person(m_doc, "Mark");
    in->setTargetsOf("Mark", { mark->id() });
    LiveInputsPanel page(m_doc);
    page.show();
    QPushButton *remove = page.findChild<QPushButton *>("liveInputsRemove");
    page.select("Mark");
    inTheWindow([](QDialog *d) { static_cast<QMessageBox *>(d)->button(QMessageBox::Cancel)->click(); });
    remove->click();
    QCOMPARE(in->count(), 3);
    inTheWindow([](QDialog *d) { static_cast<QMessageBox *>(d)->button(QMessageBox::Yes)->click(); });
    remove->click();
    QCOMPARE(in->names(), QStringList({ "Ann", "Zoe" }));
    QCOMPARE(mark->mics(), QStringList("Mark"));            // put back, it is theirs again
    // Nobody's: no question. The next one is picked.
    QCOMPARE(page.findChild<QTreeWidget *>("liveInputsList")->currentItem()->text(0), QString("Ann"));
    remove->click();
    QCOMPARE(in->names(), QStringList("Zoe"));
    remove->click();
    QVERIFY(!remove->isEnabled());
}

/* See it with no mixer in the room: only while it is held, only in Design. */
void LiveInputsUi_Test::tryIsHeldAndOnlyInDesign()
{
    LiveInputs *in = m_doc->liveInputs();
    in->add(row("Mark", "/a"));
    in->add(row("Ann", "/b"));
    LiveInputsPanel page(m_doc);
    page.show();
    QPushButton *hold = page.findChild<QPushButton *>("liveInputsTry");
    page.select("Mark");
    QVERIFY(hold->isEnabled());
    hold->setDown(true);
    emit hold->pressed();
    QVERIFY(in->heard("Mark"));
    QCOMPARE(in->level("Mark"), LiveInputs::tryLevel());
    hold->setDown(false);
    emit hold->released();
    QVERIFY(!in->heard("Mark"));
    // Another row, Operate, a closed page: each lets go.
    emit hold->pressed();
    page.select("Ann");
    QVERIFY(!in->anyHeard());
    emit hold->pressed();
    QVERIFY(in->heard("Ann"));
    m_doc->setMode(Doc::Operate);
    QVERIFY(!in->anyHeard());
    QVERIFY(!hold->isEnabled());
    emit hold->pressed();
    QVERIFY(!in->anyHeard());
    m_doc->setMode(Doc::Design);
    emit hold->pressed();
    QVERIFY(in->anyHeard());
    page.hide();
    QVERIFY(!in->anyHeard());
}

void LiveInputsUi_Test::aFullList()
{
    LiveInputs *in = m_doc->liveInputs();
    for (int i = 0; i < LiveInputs::mostInputs() - 1; ++i)
        QVERIFY(in->add(row(QString("Row %1").arg(i), QString("/r/%1").arg(i))) >= 0);
    in->hear("/s/1", 0.5, "One", "10.0.0.5");
    in->hear("/s/2", 0.5, "Two", "10.0.0.5");
    LiveInputsPanel page(m_doc);
    page.show();
    QString said;
    inTheWindow([&said](QDialog *d) { said = static_cast<QMessageBox *>(d)->text(); });
    page.findChild<QPushButton *>("liveInputsAddAll")->click();
    QCOMPARE(in->count(), LiveInputs::mostInputs());
    QVERIFY2(said.contains(QString::number(LiveInputs::mostInputs())), qPrintable(said));
    QVERIFY(!page.findChild<QPushButton *>("liveInputsNew")->isEnabled());
}

/****************************************************************************
 * Who uses it
 ****************************************************************************/

/* The whole way, with a made-up mixer: a packet to the port, the row, the
   person whose mic it is, Voices, and the light over them. The other light
   stays at its glow; the mixer goes, and both play as the layer has them. */
void LiveInputsUi_Test::fromTheMixerToTheLight()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    MonitorProperties *mp = m_doc->monitorProperties();
    Truss *pipe = mp->addTruss();
    pipe->setType(Truss::Horizontal);
    pipe->setOrigin(QVector3D(-4.0f, 0.0f, 5.0f));
    pipe->setDirection(QPointF(1.0, 0.0));
    pipe->setLength(8.0f);
    QList<Fixture *> pars;
    QStringList cast{ "Mark", "Ann" };
    for (int i = 0; i < 2; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setChannels(1);
        f->setAddress(quint32(i));
        QVERIFY(m_doc->addFixture(f));
        FixtureRigProps rp;
        rp.trussId = pipe->id();
        rp.trussOffset = i == 0 ? 1.0f : 7.0f;
        rp.mountingType = Truss::TopHung;
        mp->setFixtureRigProps(f->id(), rp);
        mp->setFixturePosition(f->id(), 0, 0, QVector3D());
        pars << f;
        m_doc->liveInputs()->add(row(cast.at(i), "/studiolive/line/" + QString::number(i + 1)));
        m_doc->liveInputs()->setTargetsOf(cast.at(i), { person(m_doc, cast.at(i), i == 0 ? -3.0f : 3.0f)->id() });
    }
    Scene *layer = new Scene(m_doc);
    m_doc->addFunction(layer);
    for (Fixture *f : std::as_const(pars))
        layer->addFixture(f->id());
    QLCPalette *dimmer = new QLCPalette(QLCPalette::Dimmer, m_doc);
    dimmer->setValue(200);
    m_doc->addPalette(dimmer);
    QLCPalette *voices = new QLCPalette(QLCPalette::Effect, m_doc);
    voices->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/voices.js");
    m_doc->addPalette(voices);
    layer->addPalette(dimmer->id());
    layer->addPalette(voices->id());

    LiveInputListener listener(m_doc);
    const int port = listen(listener);
    QVERIFY(port > 0);
    m_doc->setMode(Doc::Operate);
    SteppedShow show(m_doc);
    QUdpSocket mixer;
    /* For @a ms: a packet a frame, as the mixer's app sends, and each read
       before the frame that is to show it. */
    auto play = [&](int ms, float mark, float ann) {
        for (int at = 0; at < ms; at += int(MasterTimer::tick()))
        {
            const quint64 was = m_doc->liveInputs()->stamp();
            mixer.writeDatagram(OscSay::bundle({ OscSay::message("/studiolive/line/1", mark, "Mark"),
                                                 OscSay::message("/studiolive/line/2", ann, "Ann") }),
                                QHostAddress::LocalHost, quint16(port));
            QTRY_VERIFY_WITH_TIMEOUT(m_doc->liveInputs()->stamp() >= was + 2, kSoon);
            show.step();
        }
    };
    auto out = [&](int i) { return int(uchar(m_doc->inputOutputMap()->universe(0)->postGMValues()->at(i))); };
    layer->start(m_doc->masterTimer(), FunctionParent::master());
    play(3000, 0.05f, 0.05f);
    QCOMPARE(out(0), 20);               // Level When Not Singing: 10%
    QCOMPARE(out(1), 20);
    play(1000, 0.9f, 0.3f);
    QVERIFY2(out(0) > 170 && out(0) <= 200, qPrintable(QString::number(out(0))));
    QCOMPARE(out(1), 20);
    play(3000, 0.05f, 0.95f);
    QCOMPARE(out(0), 20);
    QVERIFY(out(1) > 170);
    // The mixer goes: nobody is left in the dark.
    show.step(150);
    QCOMPARE(out(0), 200);
    QCOMPARE(out(1), 200);
    // And is back.
    play(3000, 0.05f, 0.05f);
    QCOMPARE(out(0), 20);
    layer->stop(FunctionParent::master());
    show.step(5);
    QCOMPARE(out(0), 0);
    m_doc->setMode(Doc::Design);
}

/* Lighting Studio ▸ Edit Target: their mic, once there is one to give. */
void LiveInputsUi_Test::theTargetsOwnWindow()
{
    StageTarget *mark = person(m_doc, "Mark");
    QWidget parent;
    Monitor *mon = new Monitor(&parent, m_doc);
    inTheWindow([](QDialog *d) {
        QVERIFY(!d->findChild<QPushButton *>("targetMics")->isVisibleTo(d));
    });
    mon->slotEditTarget(mark->id());
    m_doc->liveInputs()->add(row("Mark", "/a"));
    m_doc->liveInputs()->add(row("Hand-held", "/h"));
    inTheWindow([](QDialog *d) {
        QPushButton *mics = d->findChild<QPushButton *>("targetMics");
        QVERIFY(mics->isVisibleTo(d));
        QCOMPARE(mics->text(), QString("None"));
        for (const char *name : { "Mark", "Hand-held" })
        {
            emit mics->menu()->aboutToShow();
            actionIn(mics->menu(), name)->trigger();
        }
        QCOMPARE(mics->text(), QString("Mark, Hand-held"));
        d->accept();
    });
    mon->slotEditTarget(mark->id());
    QCOMPARE(mark->mics(), QStringList({ "Mark", "Hand-held" }));
    // Cancel changes nothing.
    inTheWindow([](QDialog *d) {
        QPushButton *mics = d->findChild<QPushButton *>("targetMics");
        emit mics->menu()->aboutToShow();
        actionIn(mics->menu(), "Mark")->trigger();
        QCOMPARE(mics->text(), QString("Hand-held"));
        d->reject();
    });
    mon->slotEditTarget(mark->id());
    QCOMPARE(mark->mics().size(), 2);
    delete mon;
}

/* The layer's page: who has a mic, whom it is for, and what it does not run on. */
void LiveInputsUi_Test::whatVoicesSaysInALayer()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    Fixture *par = new Fixture(m_doc);
    par->setName("Par");
    par->setChannels(1);
    QVERIFY(m_doc->addFixture(par));
    QLCPalette *fx = new QLCPalette(QLCPalette::Effect, m_doc);
    fx->setName("Voices");
    fx->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/voices.js");
    QVERIFY(m_doc->addPalette(fx));
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 cue = st->addCue(list, -1, "Duet");
    Target t;
    t.fixtures << par->id();
    const quint32 layer = st->addLayer(cue, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(cue, layer, { fx->id() }));
    QVERIFY(view.selectNode(layer, cue));
    QVERIFY2(rowOf(view.attributeRows(), "Singers").contains("Nobody has a mic yet"),
             qPrintable(view.attributeRows().join('\n')));
    QVERIFY(rowOf(view.attributeRows(), "Only for").contains("Anybody who sings"));
    QVERIFY(rowOf(view.attributeRows(), "Runs on").contains("not on the plot"));

    LiveInputs *in = m_doc->liveInputs();
    for (const char *name : { "Mark", "Ann" })
    {
        in->add(row(name, QString("/") + name));
        in->setTargetsOf(name, { person(m_doc, name)->id() });
    }
    person(m_doc, "Zoe");
    QVERIFY(view.selectNode(cue));
    QVERIFY(view.selectNode(layer, cue));
    QVERIFY2(rowOf(view.attributeRows(), "Singers").contains("Ann, Mark"),
             qPrintable(rowOf(view.attributeRows(), "Singers")));
}

void LiveInputsUi_Test::shots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    LiveInputListener listener(m_doc);
    ShowControlSyncPage page(m_doc);
    page.setLiveInputListener(&listener);
    page.resize(900, 900);
    page.show();
    page.showSection("live");
    QTest::qWait(50);
    QVERIFY(page.grab().save(dir + "/live-inputs-empty.png"));
    const int port = listen(listener);
    QVERIFY(port > 0);
    const QStringList cast{ "Elphaba", "Glinda", "Fiyero", "Nessa", "Boq", "Dr. Dillamond" };
    for (const QString &c : cast)
        person(m_doc, c);
    QUdpSocket mixer;
    auto say = [&]() {
        QList<QByteArray> all;
        const float at[] = { 0.82f, 0.64f, 0.12f, 0.0f, 0.08f, 0.31f, 0.55f, 0.0f };
        const QStringList names = cast + QStringList{ "Hand-held", "Piano" };
        for (int i = 0; i < names.size(); ++i)
            all << OscSay::message("/studiolive/line/" + QByteArray::number(i + 1), at[i], names.at(i).toUtf8());
        mixer.writeDatagram(OscSay::bundle(all), QHostAddress::LocalHost, quint16(port));
    };
    QTreeWidget *strays = page.findChild<QTreeWidget *>("liveInputsStrays");
    QTRY_VERIFY_WITH_TIMEOUT((say(), strays->topLevelItemCount() == 8), kSoon);
    QVERIFY(page.grab().save(dir + "/live-inputs-heard.png"));
    for (int i = 0; i < 6; ++i)
        strays->topLevelItem(i)->setSelected(true);
    page.findChild<QPushButton *>("liveInputsAdd")->click();
    for (int i = 0; i < 12; ++i)
    {
        say();
        QTest::qWait(100);
    }
    QVERIFY(page.grab().save(dir + "/live-inputs-list.png"));
    page.liveInputs()->select("Glinda");
    inTheWindow([dir](QDialog *d) {
        d->grab().save(dir + "/live-input-edit.png");
        d->reject();
    });
    page.findChild<QPushButton *>("liveInputsEdit")->click();
    QWidget parent;
    Monitor *mon = new Monitor(&parent, m_doc);
    inTheWindow([dir](QDialog *d) {
        d->grab().save(dir + "/target-mic.png");
        d->reject();
    });
    mon->slotEditTarget(m_doc->monitorProperties()->stageTargets().first()->id());
    delete mon;
}

QTEST_MAIN(LiveInputsUi_Test)
