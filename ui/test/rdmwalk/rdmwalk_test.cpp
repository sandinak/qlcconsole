/*
  Q Light Controller Plus - Test Unit
  rdmwalk_test.cpp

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

#include <QTreeWidgetItemIterator>
#include <QContextMenuEvent>
#include <QHeaderView>
#include <QAbstractSpinBox>
#include <QTemporaryDir>
#include <QApplication>
#include <QToolButton>
#include <QPushButton>
#include <QTreeWidget>
#include <QTabWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QTabBar>
#include <QLabel>
#include <QTimer>
#include <QElapsedTimer>
#include <QDateTime>
#include <QMenu>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QtTest>
#include <QWindow>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#undef protected
#undef private

#include "rdmdevicesdialog.h"
#include "rdmsession.h"
#include "rdmprotocol.h"
#include "iopluginstub.h"
#include "ioplugincache.h"
#include "inputoutputmap.h"
#include "outputpatch.h"
#include "universe.h"
#include "showlevel.h"
#include "fixture.h"
#include "doc.h"

#include "rdmwalk_test.h"

namespace
{

QString plain(QString text)
{
    return text.remove(QLatin1Char('&'));
}

/* The walk's pictures and notes: <tag>-NN-what.png after each step into
   QLC_SHOT_DIR, and <tag>-notes.txt -- each thing the step says, and what
   the screen and the DMX showed. Nothing is saved without QLC_SHOT_DIR. */
struct Walk
{
    App *app;
    QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    int n = 0;
    QStringList notes;
    QString tag;
    QString lastShot;

    Walk(App *a, const QString &prefix) : app(a), tag(prefix)
    {
        if (!dir.isEmpty())
            QDir().mkpath(dir);
    }
    void shot(const QString &what, QWidget *w = nullptr)
    {
        QCoreApplication::processEvents();
        ++n;
        lastShot = QString("%1-%2-%3.png").arg(tag).arg(n, 2, 10, QLatin1Char('0')).arg(what);
        notes << QString("        [shot %1]").arg(lastShot);
        if (dir.isEmpty())
            return;
        QWidget *of = w == nullptr ? static_cast<QWidget *>(app) : w;
        of->grab().save(QDir(dir).filePath(lastShot));
    }
    /** Step @a step: what the step says, and whether the screen agreed. */
    bool see(const QString &step, bool same, const QString &page, const QString &screen, bool expected = true)
    {
        const QString line = QString("%1 %2 | step: %3 | app: %4")
                                 .arg(step, same ? "same  " : "DIFFER", page, screen);
        notes << line;
        qInfo().noquote() << line;
        return same == expected;
    }
    void say(const QString &text)
    {
        notes << QStringLiteral("    ") + text;
        qInfo().noquote() << text;
    }
    ~Walk() { write(); }
    void write()
    {
        if (dir.isEmpty())
            return;
        QFile f(QDir(dir).filePath(tag + "-notes.txt"));
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            f.write((notes.join('\n') + '\n').toUtf8());
    }
};

#define SEE(...) QVERIFY2(walk.see(__VA_ARGS__), qPrintable(walk.notes.last()))
#define NOTE(...) walk.see(__VA_ARGS__)

/* A dialog nobody on the walk was told about: said, pictured, closed. */
struct DialogWatch
{
    QTimer timer;
    QStringList seen;
    bool paused = false;
    bool opening = false;
    Walk *walk;

    explicit DialogWatch(Walk *w) : walk(w)
    {
        timer.setInterval(100);
        QObject::connect(&timer, &QTimer::timeout, [this]() {
            QWidget *m = QApplication::activeModalWidget();
            if (m == nullptr || paused || opening)
                return;
            QStringList text;
            for (QLabel *l : m->findChildren<QLabel *>())
                if (!l->text().isEmpty())
                    text << l->text();
            seen << QString("%1: %2").arg(m->windowTitle(), text.join(" / "));
            walk->shot("unexpected-dialog", m);
            m->close();
        });
        timer.start();
    }
};

/* The pointer, moved onto a point of a widget through the window system,
   as a hand's mouse moves (the bench walk's pointTo). A widget click alone
   never tells Qt where the cursor is, and QMenu reads that place when it
   opens to ignore a click that comes before the pointer has moved: with no
   place ever set, the Linux gate (gcc, x86_64) took the item click for
   "not moved" and closed the menu without running Find RDM Devices…; the
   Macs (clang, arm64) ran it. So the walk moves the pointer before the
   right-click and before the menu item's click. */
void pointTo(QWidget *w, const QPoint &pos)
{
    QWindow *win = w->window()->windowHandle();
    if (win != nullptr)
        QTest::mouseMove(win, win->mapFromGlobal(w->mapToGlobal(pos)));
}

/* A menu opened by a click: pictured, its items said, and the item
   labelled @a want clicked where it is drawn. */
struct MenuDriver
{
    QTimer timer;
    QString want;
    QStringList offered;
    bool clicked = false;
    Walk *walk;
    QString shotName;

    MenuDriver(Walk *w, const QString &item, const QString &picture) : want(item), walk(w), shotName(picture)
    {
        timer.setInterval(30);
        QObject::connect(&timer, &QTimer::timeout, [this]() {
            QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (menu == nullptr || clicked)
                return;
            offered.clear();
            QAction *hit = nullptr;
            for (QAction *a : menu->actions())
            {
                if (a->isSeparator())
                    continue;
                offered << plain(a->text()) + (a->isEnabled() ? QString() : QStringLiteral(" (greyed)"));
                if (plain(a->text()) == want)
                    hit = a;
            }
            walk->shot(shotName, menu);
            clicked = true;
            if (hit == nullptr)
            {
                menu->close();
                return;
            }
            pointTo(menu, menu->actionGeometry(hit).center());
            QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, menu->actionGeometry(hit).center());
        });
        timer.start();
    }
};


/** Every visible line of text in @a w: labels, fields, numbers, buttons, lists. */
QStringList visibleTexts(QWidget *w)
{
    QStringList out;
    for (QWidget *c : w->findChildren<QWidget *>())
    {
        if (!c->isVisible())
            continue;
        QString t;
        if (QLabel *l = qobject_cast<QLabel *>(c))
            t = l->text();
        else if (QLineEdit *e = qobject_cast<QLineEdit *>(c))
        {
            if (qobject_cast<QAbstractSpinBox *>(c->parentWidget()) == nullptr)
                t = "[field] " + e->text();
        }
        else if (QAbstractSpinBox *s = qobject_cast<QAbstractSpinBox *>(c))
            t = "[number] " + s->text();
        else if (QAbstractButton *b = qobject_cast<QAbstractButton *>(c))
            t = "[button] " + plain(b->text()) + (b->isCheckable() && b->isChecked() ? " (on)" : "");
        else if (QComboBox *cb = qobject_cast<QComboBox *>(c))
            t = "[list] " + cb->currentText();
        t.remove(QRegularExpression("<[^>]*>"));
        t = t.simplified();
        if (!t.isEmpty() && t != "[button]" && t != "[field]")
            out << t;
    }
    return out;
}

/* A wired DMX line with RDM fixtures on it, as rdmsession_test simulates
   it (the USB Pro's branch answers), behind the I/O plugin stub. */
struct SimDevice
{
    QString uid;
    QString manufacturer = "Sim";
    QString model = "Spot";
    QString label;
    QString firmware = "1.0";
    int address = 1;
    int personality = 1;
    QList<QPair<int, QString> > personalities { { 8, "Basic" }, { 16, "Extended" } };
    bool silent = false;        //!< in the table, never answers a GET
    int ackTimers = 0;          //!< answer DEVICE_INFO with ACK_TIMER this many times
    bool identify = false;
    bool muted = false;

    int footprint() const { return personalities.value(personality - 1).first; }
};

/* A line with devices on it. Answers as the plugins do: Art-Net's node
   with its table (and NODE_IP / PORT_ADDRESS), the USB Pro with branch
   answers, both with parsePacket()'s keys. Answers arrive on the next
   turn of the event loop, as a plugin's queued signal would. */
class SimLine
{
public:
    SimLine(bool wired) : wired(wired) {}

    bool wired;
    QString nodeIp = "10.0.0.5";
    quint32 portAddress = 1;
    QList<SimDevice> devices;
    QPointer<RdmSession> session;
    QList<QVariantList> sent;
    QList<bool> flushes;
    int branches = 0;
    bool answersTables = true;

    RdmSession::Sender sender()
    {
        return [this](uchar command, const QVariantList &params, bool flush) -> bool
        {
            sent << (QVariantList() << command << params);
            flushes << flush;
            QVariantMap reply;
            if (answer(command, params, reply) && reply.isEmpty() == false)
            {
                QPointer<RdmSession> s = session;
                const quint32 line = 0, universe = wired ? 3 : portAddress;
                QTimer::singleShot(0, [s, universe, line, reply]() {
                    if (s)
                        s->slotReply(universe, line, reply);
                });
            }
            return true;
        };
    }

    SimDevice *find(const QString &uid)
    {
        for (SimDevice &d : devices)
            if (d.uid.compare(uid, Qt::CaseInsensitive) == 0)
                return &d;
        return nullptr;
    }

    bool answer(uchar command, const QVariantList &params, QVariantMap &reply)
    {
        if (wired == false)
        {
            reply.insert("NODE_IP", nodeIp);
            reply.insert("PORT_ADDRESS", portAddress);
        }

        if (command == DISCOVERY_COMMAND && wired == false)
        {
            if (answersTables == false)
            {
                reply.clear();
                return true;
            }
            int i = 0;
            for (const SimDevice &d : devices)
                reply.insert(QString("UID-%1").arg(i++), d.uid);
            reply.insert("DISCOVERY_COUNT", i);
            return true;
        }

        const QString uid = params.value(0).toString();
        const quint16 pid = quint16(params.value(1).toUInt());

        if (command == DISCOVERY_COMMAND)
        {
            if (pid == PID_DISC_UN_MUTE)
            {
                for (SimDevice &d : devices)
                    d.muted = false;
                reply.clear();      // broadcast: nobody answers
                return true;
            }
            if (pid == PID_DISC_MUTE)
            {
                SimDevice *d = find(uid);
                if (d == nullptr)
                {
                    reply.clear();
                    return true;
                }
                d->muted = true;
                reply.insert("UID_INFO", d->uid);
                reply.insert("PID", PID_DISC_MUTE);
                reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_ACK);
                reply.insert("COMMAND_CLASS", DISCOVERY_COMMAND_RESPONSE);
                return true;
            }
            /* DISC_UNIQUE_BRANCH */
            branches++;
            const quint64 lower = params.value(2).toULongLong();
            const quint64 upper = params.value(3).toULongLong();
            QStringList in;
            for (const SimDevice &d : devices)
            {
                const quint64 u = d.uid.toULongLong(nullptr, 16);
                if (d.muted == false && u >= lower && u <= upper)
                    in << d.uid;
            }
            if (in.isEmpty())
                reply.insert("DISCOVERY_NO_REPLY", 1);
            else if (in.count() > 1)
                reply.insert("DISCOVERY_ERRORS", 1);
            else
            {
                reply.insert("DISCOVERY_COUNT", 1);
                reply.insert("UID-0", in.first());
            }
            return true;
        }

        SimDevice *d = find(uid);
        if (d == nullptr || d->silent)
        {
            reply.clear();
            return true;
        }

        reply.insert("UID_INFO", d->uid);
        reply.insert("PID", pid);
        reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_ACK);

        if (command == SET_COMMAND)
        {
            reply.insert("COMMAND_CLASS", SET_COMMAND_RESPONSE);
            const QVariant value = params.value(3);
            switch (pid)
            {
                case PID_DMX_START_ADDRESS:
                {
                    const int a = value.toInt();
                    if (a < 1 || a + d->footprint() - 1 > 512)
                    {
                        reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_NACK_REASON);
                        reply.insert("NACK_REASON", NR_DATA_OUT_OF_RANGE);
                    }
                    else
                        d->address = a;
                }
                break;
                case PID_DMX_PERSONALITY:
                    d->personality = value.toInt();
                break;
                case PID_DEVICE_LABEL:
                    d->label = QString::fromLatin1(value.toByteArray());
                break;
                case PID_IDENTIFY_DEVICE:
                    d->identify = value.toInt() != 0;
                break;
                default:
                    reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_NACK_REASON);
                    reply.insert("NACK_REASON", NR_UNKNOWN_PID);
                break;
            }
            return true;
        }

        reply.insert("COMMAND_CLASS", GET_COMMAND_RESPONSE);
        switch (pid)
        {
            case PID_DEVICE_INFO:
                if (d->ackTimers > 0)
                {
                    d->ackTimers--;
                    reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_ACK_TIMER);
                    reply.insert("ACK_TIMER_MS", 100);
                    break;
                }
                reply.insert("Device model ID", 0x0102);
                reply.insert("TYPE", "Moving head");
                reply.insert("DMX_CHANNELS", d->footprint());
                reply.insert("PERSONALITY_INDEX", d->personality);
                reply.insert("PERSONALITY_COUNT", int(d->personalities.count()));
                reply.insert("DMX_START_ADDRESS", d->address);
            break;
            case PID_MANUFACTURER_LABEL: reply.insert("MANUFACTURER", d->manufacturer); break;
            case PID_DEVICE_MODEL_DESCRIPTION: reply.insert("MODEL_NAME", d->model); break;
            case PID_DEVICE_LABEL: reply.insert("DEVICE_LABEL", d->label); break;
            case PID_SOFTWARE_VERSION_LABEL: reply.insert("SOFTWARE_VERSION_LABEL", d->firmware); break;
            case PID_DMX_START_ADDRESS: reply.insert("DMX_START_ADDRESS", d->address); break;
            case PID_DMX_PERSONALITY_DESCRIPTION:
            {
                const int idx = params.value(3).toInt();
                if (idx < 1 || idx > d->personalities.count())
                {
                    reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_NACK_REASON);
                    reply.insert("NACK_REASON", NR_DATA_OUT_OF_RANGE);
                    break;
                }
                reply.insert("PERS_INDEX", idx);
                reply.insert("PERS_CHANNELS", d->personalities.at(idx - 1).first);
                reply.insert("PERS_DESC", d->personalities.at(idx - 1).second);
            }
            break;
            case PID_IDENTIFY_DEVICE: reply.insert("IDENTIFY", d->identify); break;
            default:
                reply.insert("RESPONSE_TYPE", RESPONSE_TYPE_NACK_REASON);
                reply.insert("NACK_REASON", NR_UNKNOWN_PID);
            break;
        }
        return true;
    }

    int countSent(uchar command, quint16 pid) const
    {
        int n = 0;
        for (const QVariantList &s : sent)
            if (s.value(0).toUInt() == command && s.value(2).toUInt() == pid)
                n++;
        return n;
    }
};

SimDevice dev(const QString &uid, int address, const QString &label = QString())
{
    SimDevice d;
    d.uid = uid;
    d.address = address;
    d.label = label;
    return d;
}

QStringList tableRows(QTreeWidget *t)
{
    QStringList rows;
    for (int i = 0; t != nullptr && i < t->topLevelItemCount(); i++)
    {
        QStringList cells;
        for (int c = 1; c < t->columnCount(); c++)
            cells << t->topLevelItem(i)->text(c);
        rows << cells.join(" | ");
    }
    return rows;
}

QTreeWidgetItem *rowOf(QTreeWidget *t, const QString &uid)
{
    for (int i = 0; t != nullptr && i < t->topLevelItemCount(); i++)
        if (t->topLevelItem(i)->data(0, Qt::UserRole + 1).toString() == uid)
            return t->topLevelItem(i);
    return nullptr;
}

void clickRow(QTreeWidget *t, QTreeWidgetItem *item, int column = 1)
{
    t->scrollToItem(item);
    QCoreApplication::processEvents();
    QRect r = t->visualItemRect(item);
    r.setLeft(t->header()->sectionViewportPosition(column) + 4);
    r.setWidth(4);
    QTest::mouseClick(t->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
    QCoreApplication::processEvents();
}

RdmDevicesDialog *rdmWindow()
{
    for (QWidget *w : QApplication::topLevelWidgets())
        if (RdmDevicesDialog *d = qobject_cast<RdmDevicesDialog *>(w))
            if (d->isVisible())
                return d;
    return nullptr;
}

bool clickTabNamed(QTabWidget *tabs, const QString &name)
{
    for (int i = 0; i < tabs->count(); i++)
    {
        if (plain(tabs->tabText(i)) != name && tabs->tabBar()->tabData(i).toString() != name)
            continue;
        QTest::mouseClick(tabs->tabBar(), Qt::LeftButton, Qt::NoModifier, tabs->tabBar()->tabRect(i).center());
        QCoreApplication::processEvents();
        return tabs->currentIndex() == i;
    }
    return false;
}

/* Right-click a row of the Connections list and pick @a item from its menu */
QStringList rightClick(Walk &walk, QTreeWidget *tree, QTreeWidgetItem *row, const QString &item,
                       const QString &picture)
{
    clickRow(tree, row);
    QRect r = tree->visualItemRect(row);
    r.setLeft(tree->header()->sectionViewportPosition(1) + 4);
    r.setWidth(4);
    pointTo(tree->viewport(), r.center());
    MenuDriver menu(&walk, item, picture);
    QContextMenuEvent ev(QContextMenuEvent::Mouse, r.center(), tree->viewport()->mapToGlobal(r.center()));
    QApplication::sendEvent(tree->viewport(), &ev);
    QCoreApplication::processEvents();
    return menu.offered;
}

const int kColAddress = 3;
const int kColShow = 8;
const int kColStatus = 9;

} // namespace

/*********************************************************************
 * The walk
 *********************************************************************/

void RdmWalk_Test::initTestCase()
{
    m_app = new App();
    m_app->init();
    m_app->resize(1440, 900);
    m_app->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_app));
    m_app->activateWindow();
    m_app->raise();
}

void RdmWalk_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
}

void RdmWalk_Test::findAndSetUpOnAWiredLine()
{
    if (!qEnvironmentVariableIsEmpty("RDMWALK_REAL_PLUGIN"))
        QSKIP("RDMWALK_REAL_PLUGIN is set: the real interface is walked instead");
    Walk walk(m_app, "rdm");
    DialogWatch dialogs(&walk);
    m_app->clearDocument();
    Doc *doc = m_app->doc();

    /* The interface: the plugin stub as a wired USB line that can do RDM
       (its name is the stub's, not "DMX USB Pro"), and three RDM fixtures
       on its DMX line. Nothing leaves this computer. */
    IOPluginStub *stub = static_cast<IOPluginStub *>(doc->ioPluginCache()->plugin(QStringLiteral("I/O Plugin Stub")));
    QVERIFY2(stub != nullptr, "no I/O plugin stub");
    stub->m_networkDmx = false;     // a wired line, not a network node
    stub->m_lineNames = { QStringLiteral("USB Pro (simulated)") };
    SimLine line(true);
    line.devices << dev("7A7000000001", 1, "SL Spot") << dev("7A7000000002", 5)
                 << dev("7A7000000003", 101);
    stub->m_onRdm = [&line, stub](quint32 u, quint32 l, uchar command, const QVariantList &params) -> bool
    {
        line.sent << (QVariantList() << command << params);
        QVariantMap reply;
        if (line.answer(command, params, reply) && reply.isEmpty() == false)
            QTimer::singleShot(0, stub, [stub, u, l, reply]() { stub->emitRdm(u, l, reply); });
        return true;
    };
    struct Unhook
    {
        IOPluginStub *s;
        ~Unhook() { s->m_onRdm = nullptr; s->m_lineNames.clear(); s->m_networkDmx = true; }
    } unhook { stub };

    InputOutputMap *iom = doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, QStringLiteral("I/O Plugin Stub"), QString(), 0));
    Fixture *spot = new Fixture(doc);
    spot->setName(QStringLiteral("SL Spot"));
    spot->setUniverse(0);
    spot->setAddress(0);
    spot->setChannels(8);
    QVERIFY(doc->addFixture(spot));
    NOTE("setup", true, "an interface that can do RDM, patched to Universe 1; one fixture, SL Spot, patched at U1 1",
         QString("Universe 1 to \"%1\" line 0; the show level is %2")
             .arg(stub->name(), ShowLevel::name(ShowLevel::instance()->level())));
    if (!ShowLevel::shown(QStringLiteral("connections.edit")))
    {
        ShowLevel::instance()->setLevel(ShowLevel::Standard);
        NOTE("setup", true, "(Connections can be changed only at Standard or above)", "the level set to Standard");
    }

    // 1: Connections, Universe 1 right-clicked.
    QVERIFY(clickTabNamed(m_app->m_tab, QStringLiteral("Connections")));
    QTest::qWait(500);
    QTreeWidget *tree = m_app->findChild<QTreeWidget *>(QStringLiteral("connectionsTree"));
    QVERIFY(tree != nullptr && tree->isVisible());
    /* The list as it is now (the patch was made in code, as opening a
       saved show would) */
    for (QObject *o = tree; o != nullptr; o = o->parent())
        if (QByteArray(o->metaObject()->className()) == "ConnectionsTree")
        {
            QMetaObject::invokeMethod(o, "refresh");
            break;
        }
    QTest::qWait(300);
    tree->expandAll();
    QCoreApplication::processEvents();
    {
        OutputPatch *op = iom->universe(0)->outputPatch(0);
        NOTE("setup", op != nullptr, "(Universe 1's output)",
             op != nullptr ? QString("%1, %2").arg(op->pluginName(), op->outputName()) : QString("none"));
    }
    QTreeWidgetItem *u1 = nullptr;
    QStringList rows;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
    {
        rows << QString("%1 | %2").arg((*it)->text(0), (*it)->text(1));
        if (u1 == nullptr && (*it)->text(0).contains(QLatin1String("Universe 1")))
            u1 = *it;
    }
    NOTE("1", u1 != nullptr, "the Connections tab: the row of Universe 1", rows.join("  //  "));
    QVERIFY(u1 != nullptr);
    walk.shot("connections");
    const QStringList offered = rightClick(walk, tree, u1, QStringLiteral("Find RDM Devices…"), "universe-1-menu");
    SEE("1", offered.contains(QStringLiteral("Find RDM Devices…")),
        "right-click Universe 1: Find RDM Devices… is on the menu", offered.join(", "));
    RdmDevicesDialog *dlg = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT((dlg = rdmWindow()) != nullptr, 3000);
    QTest::qWait(200);
    QTreeWidget *table = dlg->findChild<QTreeWidget *>(QStringLiteral("rdmTable"));
    QTreeWidget *ports = dlg->findChild<QTreeWidget *>(QStringLiteral("rdmPortTree"));
    QLabel *status = dlg->findChild<QLabel *>(QStringLiteral("rdmStatus"));
    QLabel *note = dlg->findChild<QLabel *>(QStringLiteral("rdmNote"));
    QPushButton *find = dlg->findChild<QPushButton *>(QStringLiteral("rdmFind"));
    QVERIFY(table && ports && status && note && find);
    SEE("1", dlg->windowTitle() == "RDM Devices" && table->topLevelItemCount() == 0,
        "the RDM Devices window opens, the list empty until Find Devices",
        QString("title \"%1\"; where: %2; note: %3; rows %4")
            .arg(dlg->windowTitle(), ports->topLevelItem(0)->text(0), note->text())
            .arg(table->topLevelItemCount()));
    walk.shot("window-opened", dlg);

    // 2: Find Devices.
    QVERIFY(find->isEnabled());
    QTest::mouseClick(find, Qt::LeftButton);
    const QString searching = status->text();
    const bool greyed = !find->isEnabled();
    walk.shot("searching", dlg);
    NOTE("2", searching.startsWith("Finding"), "click Find Devices: it says it is finding them",
         QString("status \"%1\"; Find Devices %2").arg(searching, greyed ? "greyed" : "still clickable"));
    QTRY_VERIFY_WITH_TIMEOUT(dlg->session(0)->busy() == false && !status->text().startsWith("Finding"), 30000);
    QTest::qWait(100);
    SEE("2", table->topLevelItemCount() == 3,
        "three devices listed, with what each says about itself",
        QString("status \"%1\"; rows: %2").arg(status->text(), tableRows(table).join("  //  ")));
    QTreeWidgetItem *a = rowOf(table, "7A7000000001");
    QTreeWidgetItem *b = rowOf(table, "7A7000000002");
    QTreeWidgetItem *c = rowOf(table, "7A7000000003");
    QVERIFY(a && b && c);
    SEE("2", a->text(kColShow) == "SL Spot?" && c->text(kColShow) == "not patched",
        "In the Show: the unit at 1 reads \"SL Spot?\" (the fixture at its address), the unit at 101 \"not patched\"",
        QString("%1; %2").arg(a->text(kColShow), c->text(kColShow)));
    SEE("2", a->text(kColStatus).contains("overlaps") && b->text(kColStatus).contains("overlaps"),
        "Status: the units at 1 (1-8) and 5 (5-12) say they overlap",
        QString("%1; %2").arg(a->text(kColStatus), b->text(kColStatus)));
    walk.shot("found", dlg);

    // 3: the unit at 101 clicked; Identify on and off.
    clickRow(table, c);
    QLabel *title = dlg->findChild<QLabel *>(QStringLiteral("rdmDetailTitle"));
    QSpinBox *address = dlg->findChild<QSpinBox *>(QStringLiteral("rdmAddress"));
    QPushButton *identify = dlg->findChild<QPushButton *>(QStringLiteral("rdmIdentify"));
    QPushButton *apply = dlg->findChild<QPushButton *>(QStringLiteral("rdmApply"));
    QVERIFY(title && address && identify && apply);
    SEE("3", address->value() == 101 && apply->isEnabled(),
        "click the unit at 101: its label, address and mode show below the list",
        visibleTexts(dlg->findChild<QWidget *>(QStringLiteral("rdmDetail"))).join(" | "));
    walk.shot("selected", dlg);
    QTest::mouseClick(identify, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(line.devices.at(2).identify, 5000);
    SEE("3", line.devices.at(2).identify, "click Identify: the unit is told to show itself",
        QString("Identify %1; the unit's identify %2").arg(identify->isChecked() ? "on" : "off", "on"));
    walk.shot("identify-on", dlg);
    QTest::mouseClick(identify, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(!line.devices.at(2).identify, 5000);
    NOTE("3", true, "click Identify again: it stops", "the unit's identify off");

    // 4: its address to 201, Send to Device.
    address->setFocus();
    address->selectAll();
    QTest::keyClicks(address, "201");
    QTest::keyClick(address, Qt::Key_Tab);
    QCOMPARE(address->value(), 201);
    QTest::mouseClick(apply, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(line.devices.at(2).address == 201, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(dlg->session(0)->busy() == false, 5000);
    QTest::qWait(100);
    c = rowOf(table, "7A7000000003");
    SEE("4", c->text(kColAddress).startsWith("201"),
        "type 201 in Address, click Send to Device: the unit moves, and the list reads it back",
        QString("the unit's address %1; the row's Address \"%2\"").arg(line.devices.at(2).address).arg(c->text(kColAddress)));
    walk.shot("sent-201", dlg);

    // 5: the unit at 1 is the show's SL Spot.
    a = rowOf(table, "7A7000000001");
    clickRow(table, a);
    QPushButton *remember = dlg->findChild<QPushButton *>(QStringLiteral("rdmRemember"));
    QVERIFY(remember != nullptr);
    SEE("5", remember->isEnabled(), "click the unit at 1: This Is the Fixture at This Address can be clicked",
        remember->isEnabled() ? "enabled" : "greyed");
    QTest::mouseClick(remember, Qt::LeftButton);
    QTest::qWait(100);
    a = rowOf(table, "7A7000000001");
    SEE("5", spot->rdmUid() == "7A7000000001" && a->text(kColShow) == "SL Spot",
        "click it: the show remembers this unit for SL Spot; In the Show reads SL Spot (no ?)",
        QString("SL Spot's unit \"%1\"; In the Show \"%2\"").arg(spot->rdmUid(), a->text(kColShow)));
    walk.shot("remembered", dlg);
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath("rdm.qxw");
        QCOMPARE(m_app->saveXML(path), QFile::NoError);
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray xml = f.readAll();
        const QRegularExpressionMatch m = QRegularExpression("<RdmUid>([^<]*)</RdmUid>").match(QString::fromUtf8(xml));
        SEE("5", m.hasMatch() && Fixture::normalizedRdmUid(m.captured(1)) == "7A7000000001",
            "the saved show keeps it (RdmUid)",
            m.hasMatch() ? QString("RdmUid %1 saved with SL Spot").arg(m.captured(1)) : QString("no RdmUid in the file"));
    }

    // 6: nothing on the line.
    dlg->close();
    QTest::qWait(300);
    line.devices.clear();
    rightClick(walk, tree, u1, QStringLiteral("Find RDM Devices…"), "universe-1-menu-again");
    QTRY_VERIFY_WITH_TIMEOUT((dlg = rdmWindow()) != nullptr, 3000);
    status = dlg->findChild<QLabel *>(QStringLiteral("rdmStatus"));
    table = dlg->findChild<QTreeWidget *>(QStringLiteral("rdmTable"));
    QTest::mouseClick(dlg->findChild<QPushButton *>(QStringLiteral("rdmFind")), Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(dlg->session(0)->busy() == false && !status->text().startsWith("Finding"), 30000);
    SEE("6", table->topLevelItemCount() == 0 && status->text() == "No devices answered.",
        "nothing on the line (or nothing that answers RDM): Find Devices says so",
        QString("status \"%1\"; rows %2").arg(status->text()).arg(table->topLevelItemCount()));
    walk.shot("nothing-found", dlg);

    // 7: an interface that won't send RDM (an Open DMX, or the Pro unplugged).
    stub->m_onRdm = [](quint32, quint32, uchar, const QVariantList &) -> bool { return false; };
    QTest::mouseClick(dlg->findChild<QPushButton *>(QStringLiteral("rdmFind")), Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(dlg->session(0)->busy() == false && !status->text().startsWith("Finding"), 30000);
    SEE("7", status->text().startsWith("Couldn't send"),
        "an interface that can't send RDM: Find Devices says so at once",
        QString("status \"%1\"").arg(status->text()));
    walk.shot("cannot-send", dlg);
    dlg->close();

    NOTE("0", dialogs.seen.isEmpty(), "(no dialog the steps do not mention)", dialogs.seen.join(" | "));
    walk.write();
    iom->setOutputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
    m_app->clearDocument();
}

/* Opt-in (RDMWALK_REAL_PLUGIN=<the built libdmxusb>): the same window on a
   real Enttec USB Pro and whatever RDM fixtures are on its line. It only
   reads them and turns Identify on for a few seconds, then off: nothing is
   written to a fixture (no Send to Device). The show is this test's own. */
void RdmWalk_Test::realProFindAndIdentify()
{
    if (qEnvironmentVariableIsEmpty("RDMWALK_REAL_PLUGIN"))
        QSKIP("set RDMWALK_REAL_PLUGIN to walk a real USB Pro");
    if (!qEnvironmentVariableIsEmpty("RDMWALK_ARTNET_NODE"))
        QSKIP("RDMWALK_ARTNET_NODE is set: the Art-Net node is walked instead");
    const int identifyMs = qEnvironmentVariableIntValue("RDMWALK_IDENTIFY_MS") > 0
        ? qEnvironmentVariableIntValue("RDMWALK_IDENTIFY_MS") : 8000;
    Walk walk(m_app, "rdmreal");
    DialogWatch dialogs(&walk);
    m_app->clearDocument();
    Doc *doc = m_app->doc();
    InputOutputMap *iom = doc->inputOutputMap();

    QLCIOPlugin *usb = nullptr;
    for (QLCIOPlugin *pl : doc->ioPluginCache()->plugins())
        if (pl->name().contains(QLatin1String("DMX USB")))
            usb = pl;
    QVERIFY2(usb != nullptr, "the DMX USB plugin did not load");
    const QStringList outs = usb->outputs();
    int lineNo = -1;
    for (int i = 0; i < outs.size(); i++)
        if (lineNo < 0 && outs.at(i).contains(QLatin1String("Pro"), Qt::CaseInsensitive))
            lineNo = i;
    NOTE("setup", lineNo >= 0, "the interface: a USB Pro among the DMX USB outputs",
         QString("outputs: %1; caps 0x%2").arg(outs.join(" | ")).arg(usb->capabilities(), 0, 16));
    QVERIFY(lineNo >= 0);
    QVERIFY(iom->setOutputPatch(0, usb->name(), QString(), lineNo));
    if (!ShowLevel::shown(QStringLiteral("connections.edit")))
        ShowLevel::instance()->setLevel(ShowLevel::Standard);

    QVERIFY(clickTabNamed(m_app->m_tab, QStringLiteral("Connections")));
    QTest::qWait(500);
    QTreeWidget *tree = m_app->findChild<QTreeWidget *>(QStringLiteral("connectionsTree"));
    QVERIFY(tree != nullptr && tree->isVisible());
    for (QObject *o = tree; o != nullptr; o = o->parent())
        if (QByteArray(o->metaObject()->className()) == "ConnectionsTree")
        {
            QMetaObject::invokeMethod(o, "refresh");
            break;
        }
    QTest::qWait(300);
    tree->expandAll();
    QCoreApplication::processEvents();
    QTreeWidgetItem *u1 = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if (u1 == nullptr && (*it)->text(0).contains(QLatin1String("Universe 1")))
            u1 = *it;
    QVERIFY(u1 != nullptr);
    walk.shot("connections");
    const QStringList offered = rightClick(walk, tree, u1, QStringLiteral("Find RDM Devices…"), "universe-1-menu");
    SEE("1", offered.contains(QStringLiteral("Find RDM Devices…")),
        "right-click Universe 1 (patched to the real Pro): Find RDM Devices… is on the menu", offered.join(", "));
    RdmDevicesDialog *dlg = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT((dlg = rdmWindow()) != nullptr, 3000);
    QTest::qWait(200);
    QTreeWidget *table = dlg->findChild<QTreeWidget *>(QStringLiteral("rdmTable"));
    QTreeWidget *ports = dlg->findChild<QTreeWidget *>(QStringLiteral("rdmPortTree"));
    QLabel *status = dlg->findChild<QLabel *>(QStringLiteral("rdmStatus"));
    QLabel *note = dlg->findChild<QLabel *>(QStringLiteral("rdmNote"));
    QPushButton *find = dlg->findChild<QPushButton *>(QStringLiteral("rdmFind"));
    QVERIFY(table && ports && status && note && find);
    NOTE("1", true, "the RDM Devices window",
         QString("where: %1; note: %2").arg(ports->topLevelItem(0) ? ports->topLevelItem(0)->text(0) : QString("-"), note->text()));
    walk.shot("window-opened", dlg);

    QElapsedTimer t;
    t.start();
    QTest::mouseClick(find, Qt::LeftButton);
    walk.shot("searching", dlg);
    QTRY_VERIFY_WITH_TIMEOUT(dlg->session(0)->busy() == false && !status->text().startsWith("Finding"), 120000);
    QTest::qWait(300);
    SEE("2", table->topLevelItemCount() > 0, "click Find Devices: the fixtures on the line are listed",
        QString("%1 ms; status \"%2\"; rows: %3").arg(t.elapsed()).arg(status->text(), tableRows(table).join("  //  ")));
    walk.shot("found", dlg);
    if (table->topLevelItemCount() == 0)
    {
        NOTE("0", dialogs.seen.isEmpty(), "(dialogs)", dialogs.seen.join(" | "));
        walk.write();
        iom->setOutputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
        return;
    }

    /* Rows are rebuilt as replies come in (Identify included): keep the
       unit's UID and its address, never the row */
    clickRow(table, table->topLevelItem(0));
    QTest::qWait(300);
    const QString uid = table->topLevelItem(0)->text(7);
    QPushButton *identify = dlg->findChild<QPushButton *>(QStringLiteral("rdmIdentify"));
    QSpinBox *address = dlg->findChild<QSpinBox *>(QStringLiteral("rdmAddress"));
    QVERIFY(identify && address);
    const int at = address->value();
    NOTE("3", true, "click the first device: its details",
         visibleTexts(dlg->findChild<QWidget *>(QStringLiteral("rdmDetail"))).join(" | "));
    walk.shot("selected", dlg);
    if (qEnvironmentVariableIsEmpty("RDMWALK_NO_IDENTIFY"))
    {
        walk.say(QString("IDENTIFY ON at %1").arg(QDateTime::currentDateTimeUtc().toString(Qt::ISODate)));
        QTest::mouseClick(identify, Qt::LeftButton);
        QTest::qWait(identifyMs);
        SEE("3", identify->isChecked(), "click Identify: it stays on, with no error",
            QString("Identify %1; status \"%2\"").arg(identify->isChecked() ? "on" : "off", status->text()));
        walk.shot("identify-on", dlg);
        QTest::mouseClick(identify, Qt::LeftButton);
        QTest::qWait(500);
        QPushButton *allOff = dlg->findChild<QPushButton *>(QStringLiteral("rdmAllOff"));
        if (allOff && allOff->isEnabled())
            QTest::mouseClick(allOff, Qt::LeftButton);
        QTest::qWait(500);
        walk.say(QString("IDENTIFY OFF at %1").arg(QDateTime::currentDateTimeUtc().toString(Qt::ISODate)));
        NOTE("3", !identify->isChecked(), "click Identify again: off", QString("status \"%1\"").arg(status->text()));
    }

    /* What the unit says about itself, from a fresh read (Read Again) */
    auto rowFor = [table, &uid]() -> QTreeWidgetItem * {
        for (int i = 0; i < table->topLevelItemCount(); i++)
            if (table->topLevelItem(i)->text(7) == uid)
                return table->topLevelItem(i);
        return nullptr;
    };
    QPushButton *refresh = dlg->findChild<QPushButton *>(QStringLiteral("rdmRefresh"));
    QPushButton *apply = dlg->findChild<QPushButton *>(QStringLiteral("rdmApply"));
    QLineEdit *labelEdit = dlg->findChild<QLineEdit *>(QStringLiteral("rdmLabel"));
    QComboBox *mode = dlg->findChild<QComboBox *>(QStringLiteral("rdmMode"));
    QVERIFY(refresh && apply && labelEdit && mode);
    auto readBack = [&](const QString &what) -> QString {
        QTreeWidgetItem *r = rowFor();
        if (r == nullptr)
            return QString("no row");
        clickRow(table, r);
        QTest::qWait(200);
        QTest::mouseClick(refresh, Qt::LeftButton);
        QTest::qWait(300);
        for (int w = 0; w < 300 && dlg->session(0)->busy(); w++)
            QTest::qWait(100);
        QTest::qWait(300);
        r = rowFor();
        const QString line = r == nullptr ? QString("no row")
            : QString("Address \"%1\", Slots \"%2\", Mode \"%3\", Label \"%4\"; detail: address %5, mode \"%6\", label \"%7\"")
                  .arg(r->text(kColAddress), r->text(4), r->text(5), r->text(2))
                  .arg(address->value()).arg(mode->currentText(), labelEdit->text());
        walk.say(QString("READ %1 at %2: %3").arg(what, QDateTime::currentDateTimeUtc().toString(Qt::ISODate), line));
        return line;
    };
    const QString before = readBack("before");
    const QString beforeLabel = labelEdit->text();
    const int beforeMode = mode->currentIndex();
    NOTE("4", true, "before any write, the unit's settings", before);

    if (!qEnvironmentVariableIsEmpty("RDMWALK_WRITE_ADDRESS"))
    {
        auto sendAddress = [&](int to) {
            clickRow(table, rowFor());
            QTest::qWait(200);
            address->setFocus();
            address->selectAll();
            QTest::keyClicks(address, QString::number(to));
            QTest::keyClick(address, Qt::Key_Tab);
            QCOMPARE(address->value(), to);
            QCOMPARE(labelEdit->text(), beforeLabel);
            QCOMPARE(mode->currentIndex(), beforeMode);
            walk.say(QString("SEND address %1 at %2").arg(to).arg(QDateTime::currentDateTimeUtc().toString(Qt::ISODate)));
            QTest::mouseClick(apply, Qt::LeftButton);
            QTest::qWait(300);
            QTRY_VERIFY_WITH_TIMEOUT(dlg->session(0)->busy() == false, 30000);
            QTest::qWait(300);
        };
        sendAddress(201);
        const QString moved = readBack("after 201");
        SEE("4", rowFor() && rowFor()->text(kColAddress).startsWith("201"),
            "type 201 in Address, Send to Device: the unit reads back 201 (201-208)", moved);
        walk.shot("sent-201", dlg);
        sendAddress(at > 0 ? at : 1);
        const QString back = readBack("after back");
        SEE("4", rowFor() && rowFor()->text(kColAddress).startsWith(QString::number(at > 0 ? at : 1) + "-"),
            "and back: the unit reads back its first address", back);
    }

    // 5 (the test's own show only): a fixture at the unit's address, remembered.
    Fixture *fx = new Fixture(doc);
    fx->setName(QStringLiteral("Bench Fixture"));
    fx->setUniverse(0);
    fx->setAddress(at > 0 ? at - 1 : 0);
    fx->setChannels(8);
    QVERIFY(doc->addFixture(fx));
    QTest::mouseClick(find, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(dlg->session(0)->busy() == false && !status->text().startsWith("Finding"), 120000);
    QTest::qWait(300);
    QTreeWidgetItem *row = nullptr;
    for (int i = 0; i < table->topLevelItemCount(); i++)
        if (table->topLevelItem(i)->text(7) == uid)
            row = table->topLevelItem(i);
    QVERIFY(row != nullptr);
    clickRow(table, row);
    QPushButton *remember = dlg->findChild<QPushButton *>(QStringLiteral("rdmRemember"));
    QVERIFY(remember != nullptr);
    const bool could = remember->isEnabled();
    if (could)
        QTest::mouseClick(remember, Qt::LeftButton);
    QTest::qWait(200);
    for (int i = 0; i < table->topLevelItemCount(); i++)
        if (table->topLevelItem(i)->text(7) == uid)
            row = table->topLevelItem(i);
    SEE("5", could && !fx->rdmUid().isEmpty(),
        "a fixture at its address in this test's show; This Is the Fixture at This Address: the show keeps the unit",
        QString("before: In the Show was set; after: In the Show \"%1\"; the fixture's unit \"%2\"")
            .arg(row->text(kColShow), fx->rdmUid()));
    walk.shot("remembered", dlg);

    const QString after = readBack("at the end");
    SEE("end", after == before, "at the end, the unit reads as it did before", QString("before: %1 // after: %2").arg(before, after));
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath("rdmreal.qxw");
        QCOMPARE(m_app->saveXML(path), QFile::NoError);
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QRegularExpressionMatch m = QRegularExpression("<RdmUid>([^<]*)</RdmUid>").match(QString::fromUtf8(f.readAll()));
        SEE("5", m.hasMatch() && Fixture::normalizedRdmUid(m.captured(1)) == Fixture::normalizedRdmUid(uid),
            "the test's saved show keeps the unit (RdmUid)", m.hasMatch() ? m.captured(1) : QString("none"));
    }
    NOTE("0", dialogs.seen.isEmpty(), "(no dialog the steps do not mention)", dialogs.seen.join(" | "));
    dlg->close();
    walk.write();
    iom->setOutputPatch(0, QString(), QString(), QLCIOPlugin::invalidLine());
    m_app->clearDocument();
}

/* Opt-in (RDMWALK_ARTNET_NODE=<the node's IPv4>, RDMWALK_REAL_PLUGIN=<the
   built libartnet>): the window on a real Art-Net node's port that passes
   RDM (an OLA node with a USB Pro). Everything goes to that node alone, by
   unicast: one ArtPoll to find it (probeTarget()), then RDM to its port
   (RDMWALK_ARTNET_PORT, the Port-Address, default 2). No universe is
   patched, so no DMX is sent and nothing is broadcast. It reads, and turns
   Identify on for a few seconds (unless RDMWALK_NO_IDENTIFY), then off.
   Nothing is written to a fixture. */
void RdmWalk_Test::realArtNetNodeFindAndIdentify()
{
    const QString node = qEnvironmentVariable("RDMWALK_ARTNET_NODE");
    if (node.isEmpty())
        QSKIP("set RDMWALK_ARTNET_NODE (and RDMWALK_REAL_PLUGIN to the Art-Net plugin) to walk a real node");
    const quint32 portAddr = qEnvironmentVariableIsEmpty("RDMWALK_ARTNET_PORT")
        ? 2 : quint32(qEnvironmentVariableIntValue("RDMWALK_ARTNET_PORT"));
    const int identifyMs = qEnvironmentVariableIntValue("RDMWALK_IDENTIFY_MS") > 0
        ? qEnvironmentVariableIntValue("RDMWALK_IDENTIFY_MS") : 8000;
    Walk walk(m_app, "rdmartnet");
    DialogWatch dialogs(&walk);
    m_app->clearDocument();
    Doc *doc = m_app->doc();

    QLCIOPlugin *art = nullptr;
    for (QLCIOPlugin *pl : doc->ioPluginCache()->plugins())
        if (pl->name().contains(QLatin1String("ArtNet"), Qt::CaseInsensitive)
                || pl->name().contains(QLatin1String("Art-Net"), Qt::CaseInsensitive))
            art = pl;
    QVERIFY2(art != nullptr, "the Art-Net plugin did not load");
    NOTE("setup", true, "the Art-Net lines", art->outputs().join(" | "));
    if (!ShowLevel::shown(QStringLiteral("connections.edit")))
        ShowLevel::instance()->setLevel(ShowLevel::Standard);

    /* Listen on the line that reaches the node: an input patch (inert: it
       neither polls nor sends DMX), so the unicast ArtPoll below has a
       controller to hear its reply */
    const QStringList ins = art->inputs();
    int lineNo = -1;
    const QString subnet = node.section('.', 0, 2) + '.';
    for (int i = 0; i < ins.size(); i++)
        if (lineNo < 0 && ins.at(i).contains(subnet))
            lineNo = i;
    NOTE("setup", lineNo >= 0, QString("an Art-Net line on %1x").arg(subnet), ins.join(" | "));
    QVERIFY(lineNo >= 0);
    InputOutputMap *iom = doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(3, art->name(), QString(), quint32(lineNo)));
    struct Unlisten { InputOutputMap *m; ~Unlisten() { m->setInputPatch(3, QString(), QString(), QLCIOPlugin::invalidLine()); } } unlisten { iom };

    // The node, asked by address (one unicast ArtPoll)
    QElapsedTimer t;
    t.start();
    bool seen = false;
    QString ports;
    while (!seen && t.elapsed() < 20000)
    {
        art->probeTarget(node);
        for (int w = 0; w < 30 && !seen; w++)
        {
            QTest::qWait(100);
            for (const QLCIOPlugin::Device &d : art->discoveredDevices())
                if (d.address == node)
                {
                    seen = true;
                    QStringList pl;
                    for (int i = 0; i < d.portUniverses.count(); i++)
                        pl << QString("%1 (Port-Address %2)").arg(d.portLabels.value(i)).arg(d.portUniverses.at(i));
                    ports = QString("\"%1\", RDM %2; ports: %3").arg(d.name, d.rdmCapable ? "yes" : "no", pl.join(", "));
                }
        }
    }
    SEE("setup", seen, "the node answers its ArtPoll", seen ? ports : QString("no reply from %1 in 20 s").arg(node));
    QVERIFY(seen);

    QVERIFY(clickTabNamed(m_app->m_tab, QStringLiteral("Connections")));
    QTest::qWait(500);
    QTreeWidget *tree = m_app->findChild<QTreeWidget *>(QStringLiteral("connectionsTree"));
    QVERIFY(tree != nullptr && tree->isVisible());
    for (QObject *o = tree; o != nullptr; o = o->parent())
        if (QByteArray(o->metaObject()->className()) == "ConnectionsTree")
        {
            QMetaObject::invokeMethod(o, "refresh");
            break;
        }
    QTest::qWait(500);
    tree->expandAll();
    QCoreApplication::processEvents();
    QTreeWidgetItem *nodeRow = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if (nodeRow == nullptr && (*it)->data(0, Qt::UserRole + 6).toString() == node
                && (*it)->parent() != nullptr && (*it)->parent()->data(0, Qt::UserRole + 6).toString() != node)
            nodeRow = *it;
    NOTE("1", nodeRow != nullptr, "the Connections tab: the node's row",
         nodeRow ? QString("%1 | %2").arg(nodeRow->text(0), nodeRow->text(1)) : QString("none"));
    QVERIFY(nodeRow != nullptr);
    walk.shot("connections");
    const QStringList offered = rightClick(walk, tree, nodeRow, QStringLiteral("Find RDM Devices…"), "node-menu");
    SEE("1", offered.contains(QStringLiteral("Find RDM Devices…")),
        "right-click the node: Find RDM Devices… is on the menu", offered.join(", "));
    RdmDevicesDialog *dlg = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT((dlg = rdmWindow()) != nullptr, 3000);
    QTest::qWait(200);
    int pick = -1;
    QStringList seenPorts;
    for (int i = 0; i < dlg->portCount(); i++)
    {
        seenPorts << QString("%1 Port-Address %2").arg(i).arg(dlg->session(i)->port().port);
        if (pick < 0 && dlg->session(i)->port().port == portAddr)
            pick = i;
    }
    NOTE("1", pick >= 0, QString("the window: the node's ports (Port-Address %1 wanted)").arg(portAddr), seenPorts.join(", "));
    QVERIFY(pick >= 0);
    dlg->selectPort(pick);
    QTest::qWait(200);
    QTreeWidget *table = dlg->findChild<QTreeWidget *>(QStringLiteral("rdmTable"));
    QLabel *status = dlg->findChild<QLabel *>(QStringLiteral("rdmStatus"));
    QPushButton *find = dlg->findChild<QPushButton *>(QStringLiteral("rdmFind"));
    QVERIFY(table && status && find);
    walk.shot("window-opened", dlg);

    t.restart();
    QTest::mouseClick(find, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(dlg->session(pick)->busy() == false && !status->text().startsWith("Finding"), 120000);
    QTest::qWait(300);
    SEE("2", table->topLevelItemCount() > 0, "click Find Devices: the fixtures on the node's line are listed",
        QString("%1 ms; status \"%2\"; rows: %3").arg(t.elapsed()).arg(status->text(), tableRows(table).join("  //  ")));
    walk.shot("found", dlg);
    if (table->topLevelItemCount() > 0 && qEnvironmentVariableIsEmpty("RDMWALK_NO_IDENTIFY"))
    {
        clickRow(table, table->topLevelItem(0));
        QTest::qWait(300);
        QPushButton *identify = dlg->findChild<QPushButton *>(QStringLiteral("rdmIdentify"));
        QVERIFY(identify);
        walk.say(QString("IDENTIFY ON at %1").arg(QDateTime::currentDateTimeUtc().toString(Qt::ISODate)));
        QTest::mouseClick(identify, Qt::LeftButton);
        QTest::qWait(identifyMs);
        SEE("3", identify->isChecked(), "click Identify: it stays on, with no error",
            QString("Identify %1; status \"%2\"").arg(identify->isChecked() ? "on" : "off", status->text()));
        walk.shot("identify-on", dlg);
        QTest::mouseClick(identify, Qt::LeftButton);
        QTest::qWait(500);
        QPushButton *allOff = dlg->findChild<QPushButton *>(QStringLiteral("rdmAllOff"));
        if (allOff && allOff->isEnabled())
            QTest::mouseClick(allOff, Qt::LeftButton);
        QTest::qWait(800);
        walk.say(QString("IDENTIFY OFF at %1").arg(QDateTime::currentDateTimeUtc().toString(Qt::ISODate)));
    }
    NOTE("0", dialogs.seen.isEmpty(), "(no dialog the steps do not mention)", dialogs.seen.join(" | "));
    dlg->close();
    QTest::qWait(500);
    walk.write();
    m_app->clearDocument();
}

int main(int argc, char **argv)
{
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    if (qEnvironmentVariableIsEmpty("QTEST_FUNCTION_TIMEOUT"))
        qputenv("QTEST_FUNCTION_TIMEOUT", "240000");
    /* The only I/O plugin: the stub, as an RDM interface. Nothing is sent. */
    QTemporaryDir plugins;
    const QString plugin = qEnvironmentVariableIsEmpty("RDMWALK_REAL_PLUGIN")
        ? QStringLiteral(RDMWALK_STUB) : qEnvironmentVariable("RDMWALK_REAL_PLUGIN");
    // A link on Windows is a .lnk, which no plugin loader opens: copy it there.
#ifdef Q_OS_WIN
    QFile::copy(plugin, QDir(plugins.path()).filePath(QFileInfo(plugin).fileName()));
#else
    QFile::link(plugin, QDir(plugins.path()).filePath(QFileInfo(plugin).fileName()));
#endif
    qputenv("QLC_IOPLUGIN_DIR", plugins.path().toLocal8Bit());
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    RdmWalk_Test test;
    return QTest::qExec(&test, argc, argv);
}
