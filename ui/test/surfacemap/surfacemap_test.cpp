/*
  Q Light Controller Plus - Unit test
  surfacemap_test.cpp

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
#include <QApplication>
#include <QScrollArea>
#include <QScrollBar>
#include <QPushButton>
#include <QToolButton>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QSettings>
#include <QLabel>
#include <QDir>
#include <QFileInfo>
#include <QStatusBar>
#include <QCheckBox>
#include <QToolTip>
#include <QPainter>
#include <QPaintEvent>
#include <QRadioButton>
#include <QPointer>
#include <QMessageBox>
#include <QTimer>
#include <QMutex>
#include <QtTest>
#include <QThread>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#undef protected
#undef private
#include "iopluginstub.h"

#include "surfacemap_test.h"
#include "simmididevice.h"
#include "surfacescenarios.h"
#include "controlsurfacespanel.h"
#include "desksetuppanel.h"
#include "surfacechips.h"
#include "newboarddialog.h"
#include "controlsurfaceboards.h"
#include "../common/shotdark.h"
#include <QStyle>
#include <QStyleFactory>
#include <QListWidget>
#include <QTableWidget>
#include <QComboBox>
#include "addboarddialog.h"
#include "focuscontrolmap.h"
#include "padpairinghelp.h"
#include "gamepadrole.h"
#include "controlmappanel.h"
#include "surfacekeyline.h"
#include "apputil.h"
#include "controlsurfaceswindow.h"
#include "surfacemap.h"
#include "ptouchprinter.h"
#include "track.h"
#include "show.h"
#include "boardtransport.h"
#include "deskrecord.h"
#include "collection.h"
#include "controlmap.h"
#include "hitbuttons.h"
#include "mastertimer.h"
#include "qlcpalette.h"
#include "controllearndialog.h"
#include "outputrulekeeper.h"
#include "spotterstatus.h"
#include "virtualconsole.h"
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"
#include "blackoutkeyguard.h"
#include "surfacepages.h"
#include "showoperate.h"
#include "inputoutputmap.h"
#include "surfacelayout.h"
#include "surfacesetup.h"
#include "surfaceautopatch.h"
#include "surfaceboardlog.h"
#include "inputdevicenotices.h"
#include "showstatus.h"
#include "universe.h"
#include "boardlogdialog.h"
#include "footerbar.h"
#include "groupmasterstrip.h"
#include "groupmasters.h"
#include <QSlider>
#include <QMainWindow>
#include "connectionstree.h"
#include "connectioneditor.h"
#include "inputpatch.h"
#include "outputpatch.h"
#include <QTreeWidget>
#include "patchundo.h"
#include <QVBoxLayout>
#include <QPlainTextEdit>
#include <QClipboard>
#include <QMenu>
#include <QTableWidget>
#include <QHeaderView>
#include <QLineEdit>
#include <QCollator>
#include <QImage>
#include <QFile>
#include <cmath>
#include <memory>
#include <thread>
#include <QContextMenuEvent>
#include "surfacekeylabels.h"
#include "measurementunits.h"
#include "ioplugincache.h"
#include "qlcioplugin.h"
#include "qlcfile.h"
#include "scene.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "showtreecontroller.h"
#include "showcontrol.h"
#include "programmercontroller.h"
#include "speedmasters.h"
#include "effectscriptrunner.h"
#include "universe.h"
#include "chaser.h"
#include <QBuffer>
#include <QXmlStreamWriter>
#include <QXmlStreamReader>
#include "doc.h"
#include <QTemporaryDir>
#include <QRegularExpression>

namespace
{
const QString kApc = QStringLiteral("Akai APC40 mkII");
const QString kPmj = QStringLiteral("PMJ Black 1");
const QString kMaize = QStringLiteral("MaizeDMX Playback Controller");
const quint32 kPlay = 128 + 91, kRecord = 128 + 93, kStopAll = 128 + 81, kMasterFader = 14;
const quint32 kClip11 = 128 + 32;   // the top left pad
const quint32 kClip12 = 128 + 33;
const quint32 kFader1 = 7;

QString profile(const QString &file)
{
    return QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/") + file;
}

void settle()
{
    for (int i = 0; i < 3; ++i)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
}

/* A mixer board's strips given the show's first groups as group masters,
   as a person gives them (its map, or SEL + V-Pot): a strip is never a
   group's by itself (2026-12-07). Returns how many. */
int giveStrips(Doc *doc, quint32 universe)
{
    BoardTransport *bt = doc->controlMap()->transport();
    const QList<quint32> groups = bt->groupIds();
    int n = 0;
    for (int i = 0; i < 8 && i < groups.size(); ++i)
        n += bt->assignStripGroup(universe, i, groups.at(i)) ? 1 : 0;
    return n;
}

int g_pinAsked = 0;
bool g_pinAnswer = false;
bool pinAsker(QWidget *, const QString &)
{
    ++g_pinAsked;
    return g_pinAnswer;
}

/* P1-M fader @p strip (0-7)'s profile channel: pitch bend on MIDI channel strip + 1. */
quint32 faderChannels(int strip)
{
    return (quint32(strip) << 12) | 513u;
}

const SurfaceLayout::Control &ctl(const SurfaceLayout &l, quint32 ch)
{
    return l.controls().at(l.indexOf(ch));
}

Scene *scene(Doc *doc, const QString &name)
{
    Scene *s = new Scene(doc);
    s->setName(name);
    doc->addFunction(s);
    return s;
}
}

void SurfaceMap_Test::initTestCase()
{
    // This computer's desk is kept in the settings: the test's own.
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void SurfaceMap_Test::init()
{
    QSettings().remove(DeskRecord::settingsGroup());
    m_doc = new Doc(this);
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY2(!m_doc->ioPluginCache()->plugins().isEmpty(), "no I/O plugin stub");
    m_stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0));
    m_stub->m_feedback.clear();
    m_stub->m_feedbackParams.clear();
    m_stub->m_feedbackLines.clear();
    m_stub->m_lineNames.clear();
}

void SurfaceMap_Test::cleanup()
{
    if (m_stub != nullptr)
    {
        m_stub->m_lineNames.clear();
        m_stub->m_linesAreHardware = false;
        m_stub->m_networkDmx = true;
    }
    delete m_doc;
    m_doc = nullptr;
    m_stub = nullptr;
    QSettings().remove(DeskRecord::settingsGroup());
}

void SurfaceMap_Test::aPressLightsItsOwnControl()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY2(mv != nullptr, "no map of the APC40");
    QVERIFY(!mv->isHighlighted(kClip11));

    QVERIFY(apc.press(QStringLiteral("#%1").arg(kClip11)));
    settle();
    QVERIFY2(mv->isHighlighted(kClip11), "the pad pressed is not lit on the map");
    QVERIFY2(!mv->isHighlighted(kClip12), "a pad not pressed is lit");
    QVERIFY(apc.release(QStringLiteral("#%1").arg(kClip11)));

    // A fader: lit, with its value (MIDI 64 of 127 is about half).
    QVERIFY(apc.set(QStringLiteral("#%1").arg(kFader1), 64));
    settle();
    QVERIFY(mv->isHighlighted(kFader1));
    QVERIFY2(qAbs(mv->value(kFader1) - 128) <= 2, qPrintable(QString::number(mv->value(kFader1))));
    // A device knob answers on the selected track's channel too: the same knob.
    QVERIFY(apc.set(QStringLiteral("#%1").arg((8 << 12) | 16), 100));
    settle();
    QVERIFY(mv->isHighlighted(16));
    // It fades.
    QTRY_VERIFY_WITH_TIMEOUT(!mv->isHighlighted(kClip11), 3000);
}

/* The iCON P1-M's map says its mode (Cues / Timeline) and strips in its
   header, as the footer chip does; each strip control is labelled with its
   job in the mode it is in, the other mode's in the tooltip; and the board
   fits beside Connections' list at 1024 px without a sideways scroll. */
void SurfaceMap_Test::theP1mMapSaysItsModeAndItsJobs()
{
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 0, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    for (const char *name : { "Front", "Back" })
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QString::fromLatin1(name));
        m_doc->addFixtureGroup(g);
    }
    ControlMap *cm = m_doc->controlMap();
    QVERIFY(cm->seedBoardJobs(0).isEmpty());        // the set-up gives its strips no group
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    const quint32 fader1 = 513, mute1 = 128 + 16, sel1 = 128 + 24, play = 128 + 94, track = 128 + 50;   // FLIP: the mode key
    // No strip is a group master until a person gives it one: the header says how.
    QVERIFY2(maps.titleText(0).contains(QStringLiteral("No group masters assigned: pick a strip")),
             qPrintable(maps.titleText(0)));
    QCOMPARE(giveStrips(m_doc, 0), 2);
    settle();
    QVERIFY2(maps.titleText(0).contains(QStringLiteral("Cues")) && !maps.titleText(0).contains(QStringLiteral("No group")),
             qPrintable(maps.titleText(0)));
    QCOMPARE(mv->jobText(fader1), QStringLiteral("Level: Front"));
    // Bench XT5 / XT6: MUTE takes the group to black, SOLO flashes it.
    const quint32 solo1 = 128 + 8;
    QCOMPARE(mv->jobText(mute1), QStringLiteral("Mute"));
    QVERIFY2(mv->toolTipFor(mute1).contains(QStringLiteral("Mute Front (black)")), qPrintable(mv->toolTipFor(mute1)));
    QCOMPARE(mv->jobText(solo1), QStringLiteral("Flash"));
    QVERIFY2(mv->toolTipFor(solo1).contains(QStringLiteral("Flash Front")), qPrintable(mv->toolTipFor(solo1)));
    QCOMPARE(mv->jobText(sel1), QStringLiteral("Select"));
    QVERIFY(mv->toolTipFor(sel1).contains(QStringLiteral("Select Front")));
    QCOMPARE(mv->jobText(track), QStringLiteral("Timeline"));
    QVERIFY2(mv->toolTipFor(track).contains(QStringLiteral("To the Timeline")), qPrintable(mv->toolTipFor(track)));
    QVERIFY2(mv->toolTipFor(fader1).contains(QStringLiteral("In the Timeline: Track 1 level")),
             qPrintable(mv->toolTipFor(fader1)));
    // The table says the same.
    bool rowSays = false;
    for (const SurfaceMapView::Row &r : mv->rows())
        rowSays = rowSays || (r.channel == solo1 && r.job == QStringLiteral("Flash"));
    QVERIFY(rowSays);

    // In the Timeline the strips are tracks, live, header and labels.
    Show *show = new Show(m_doc);
    QVERIFY(m_doc->addFunction(show));
    Track *t = new Track(Function::invalidId(), show);
    t->setName(QStringLiteral("Drums"));
    QVERIFY(show->addTrack(t));
    BoardTransport::TimelineHandler h;
    h.show = [show]() { return show; };
    cm->transport()->setTimeline(h);
    QVERIFY(cm->transport()->setMode(0, BoardTransport::Timeline));
    settle();
    QVERIFY2(maps.titleText(0).contains(QStringLiteral("Timeline · 1-8")), qPrintable(maps.titleText(0)));
    QCOMPARE(mv->jobText(fader1), QStringLiteral("Track 1"));
    QVERIFY2(mv->toolTipFor(fader1).contains(QStringLiteral("In the Timeline: Track 1 level")), qPrintable(mv->toolTipFor(fader1)));
    QCOMPARE(mv->jobText(mute1), QStringLiteral("Mute 1"));
    QVERIFY(mv->toolTipFor(mute1).contains(QStringLiteral("Mute track 1")));
    QCOMPARE(mv->jobText(sel1), QStringLiteral("Sel 1"));
    QCOMPARE(mv->jobText(play), QStringLiteral("Play"));
    QVERIFY(mv->toolTipFor(play).contains(QStringLiteral("Play the Timeline")));
    QCOMPARE(mv->jobText(track), QStringLiteral("Cues"));
    QVERIFY2(mv->toolTipFor(sel1).contains(QStringLiteral("In Cues: Select Front")), qPrintable(mv->toolTipFor(sel1)));
    cm->transport()->clearTimeline();
    settle();
    QVERIFY(maps.titleText(0).contains(QStringLiteral("Cues")));

    // It fits beside Connections' list in a 1024 px window, as the other boards do.
    QVERIFY2(mv->minimumSizeHint().width() <= 1024 - 240 - 40,
             qPrintable(QString::number(mv->minimumSizeHint().width())));
}

/* The X-Touch true to scale (0.7, his ask 2026-12-23: "more realistic layouts
   in the boards page"): the distances he measured on the board hold on the
   drawing, its rows are the board's, and a small key's name is under it, in
   the gap the board prints it in, never cut, and picks its key. */
void SurfaceMap_Test::theXTouchIsDrawnToScale()
{
    SimMidiDevice xt(m_doc, m_stub, QStringLiteral("X-Touch INT"), 0, QStringLiteral("Behringer X-Touch"),
                     profile("Behringer-X-Touch.qxi"));
    QVERIFY2(xt.plug(), qPrintable(xt.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    const SurfaceLayout &lay = mv->layout();
    auto mm = [&lay](quint32 ch) {
        const QPointF c = lay.controls().at(lay.indexOf(ch)).rect.center();
        return QPointF(c.x() * lay.unitMm(), c.y() * lay.unitMm());
    };
    auto across = [&mm](quint32 a, quint32 b) { return mm(b).x() - mm(a).x(); };
    // Its level meters: eight, of 8 LEDs each.
    int meters = 0;
    for (const SurfaceLayout::Printed &p : lay.printed())
        if (p.kind == QLatin1String("meter"))
        {
            ++meters;
            QCOMPARE(p.segments, 8);
        }
    QCOMPARE(meters, 8);
    auto near1 = [](double a, double b) { return qAbs(a - b) < 0.5; };
    // Measured on the board, centre to centre.
    QVERIFY(near1(across(182, 189), 110));      // F1 to F8
    QVERIFY(near1(across(190, 197), 110));      // MIDI to USER
    QVERIFY(near1(across(198, 209), 110));      // SHIFT to UNDO
    QVERIFY(near1(across(212, 218), 110));      // MARKER to SOLO
    QVERIFY(near1(across(168, 173), 80));       // TRACK to INST
    QVERIFY(near1(across(152, 158), 183));      // SELECT 1 to SELECT 7
    QVERIFY(near1(lay.controls().at(lay.indexOf(198)).rect.width() * lay.unitMm(), 9));
    // The gaps between rows, key edge to key edge: about 5, 15 and 10 mm.
    auto gap = [&lay](quint32 upper, quint32 lower) {
        return (lay.controls().at(lay.indexOf(lower)).rect.top()
                - lay.controls().at(lay.indexOf(upper)).rect.bottom()) * lay.unitMm();
    };
    QVERIFY2(qAbs(gap(198, 200) - 5) < 1.5, qPrintable(QString::number(gap(198, 200))));
    QVERIFY2(qAbs(gap(200, 212) - 15) < 1.5, qPrintable(QString::number(gap(200, 212))));
    QVERIFY2(qAbs(gap(212, 219) - 10) < 1.5, qPrintable(QString::number(gap(212, 219))));
    // The rows as the board has them, left to right.
    const QList<QList<quint32>> rows = {
        { 168, 170, 172, 169, 171, 173 },               // TRACK PAN EQ SEND PLUG-IN INST
        { 179, 190, 191, 192, 193, 194, 195, 196, 197 },// GLOBAL VIEW, MIDI to USER
        { 182, 183, 184, 185, 186, 187, 188, 189 },
        { 198, 199, 202, 203, 204, 208, 209 },          // SHIFT OPTION READ WRITE TRIM SAVE UNDO
        { 200, 201, 205, 206, 207, 210, 211 },          // CONTROL ALT TOUCH LATCH GROUP CANCEL ENTER
        { 212, 213, 214, 215, 216, 217, 218 },
        { 219, 220, 221, 222, 223 },
        { 174, 175 },
        { 176, 177 } };
    double above = 0;
    for (const QList<quint32> &row : rows)
    {
        for (int i = 1; i < row.size(); ++i)
        {
            QVERIFY(near1(mm(row.at(i)).y(), mm(row.first()).y()));
            QVERIFY(across(row.at(i - 1), row.at(i)) > 0);
        }
        QVERIFY(mm(row.first()).y() > above);
        above = mm(row.first()).y();
    }

    for (const int width : { 744, 860, 1000, 1200, 1500 })
    {
        mv->resize(width, mv->heightForWidth(width));
        mv->grab();
        for (const SurfaceLayout::Control &c : lay.controls())
        {
            if (c.band.isNull())
                continue;
            const QString where = QStringLiteral("%1 at %2 px").arg(c.face).arg(width);
            QVERIFY2(!mv->paintedLabel(c.channel).isEmpty(), qPrintable(where));
            QVERIFY2(!mv->elidedLabels().contains(c.channel), qPrintable(where));
        }
        // A click on the name under a key picks that key.
        const QRect key = mv->cellRect(215);
        QTest::mouseClick(mv, Qt::LeftButton, Qt::NoModifier, QPoint(key.center().x(), key.bottom() + key.height() / 3));
        QCOMPARE(mv->selected(), qint64(215));
    }
}

/* The P1-M's map as pixels (SURFACE_DEFAULTS.md section 2.1, F1): eight
   faders and no ninth; a meter above each strip's keys; the 4 x 4 screen's
   sixteen panels, the five layer keys, the automation row and the one row of
   transport drawn right of the strips, each as something other than the
   board's bare background; the strip keys in order beside their fader. */
void SurfaceMap_Test::theP1mIsDrawnAsTheRealBoard()
{
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 0, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    const SurfaceLayout &lay = mv->layout();
    int faders = 0;
    for (const SurfaceLayout::Control &c : lay.controls())
        faders += c.isFader();
    QCOMPARE(faders, 8);
    QCOMPARE(lay.indexOf(33281), lay.indexOf(29185));       // the master is fader 8, not a ninth

    QFile f(QStringLiteral(":/surfacelayouts/iCON-P1-M.layout.json"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QJsonObject rootJson = QJsonDocument::fromJson(f.readAll()).object();
    const QJsonArray printed = rootJson.value("printed").toArray();
    QSet<int> panelChannels;        // the controls drawn as screen panels ("shape": "panel")
    for (const QJsonValue &v : rootJson.value("controls").toArray())
        if (v.toObject().value("shape").toString() == QLatin1String("panel"))
            panelChannels << v.toObject().value("ch").toInt();
    QVERIFY2(printed.size() >= 8 + 5 + 6 + 3, "the board's printed parts are not drawn");

    for (const int width : { 744, 1100, 1500 })
    {
        mv->resize(width, mv->heightForWidth(width));
        const QImage img = mv->grab().toImage();
        const QColor board(0x26, 0x28, 0x2b);
        // Where the grid is on the widget: from fader 1 and fader 8's own rects.
        const QRect r1 = mv->cellRect(513), r8 = mv->cellRect(29185);
        const double s = double(r8.left() - r1.left())
                         / (lay.controls().at(lay.indexOf(29185)).rect.left() - lay.controls().at(lay.indexOf(513)).rect.left());
        const QPointF o(r1.left() - lay.controls().at(lay.indexOf(513)).rect.left() * s,
                        r1.top() - lay.controls().at(lay.indexOf(513)).rect.top() * s);
        auto at = [&](const QJsonObject &p) {
            return QPoint(int(o.x() + (p.value("x").toDouble() + p.value("w").toDouble() / 2) * s),
                          int(o.y() + (p.value("y").toDouble() + p.value("h").toDouble() / 2) * s));
        };
        auto drawn = [&](const QPoint &pt) {
            return img.rect().contains(pt) && QColor(img.pixel(pt)) != board;
        };
        QMap<QString, int> seen;
        for (const QJsonValue &v : printed)
        {
            const QJsonObject p = v.toObject();
            const QString kind = p.value("kind").toString();
            if (kind == QLatin1String("meter"))
            {
                // Twelve segments: the 12 bands of the meter are each lit with a colour, a gap between.
                const double h = p.value("h").toDouble() * s;
                const QPoint c = at(p);
                int bands = 0;
                bool inBand = false;
                for (int y = int(c.y() - h / 2) + 3; y < int(c.y() + h / 2) - 1; ++y)
                {
                    const bool on = QColor(img.pixel(c.x(), y)) != board;
                    bands += on && !inBand;
                    inBand = on;
                }
                QCOMPARE(bands, 12);
            }
            else
            {
                // A key, layer key or panel is a lit cap: not the bare board, in its place.
                QVERIFY2(drawn(at(p)), qPrintable(kind + QStringLiteral(" ") + p.value("face").toString()));
            }
            ++seen[kind];
        }
        QCOMPARE(seen.value("meter"), 8);
        QCOMPARE(seen.value("layer"), 5);
        // F1-F8 and the green page's Green 1-4 and 14-16 (the Spotters page, H5) are cells, below; Green 13 is printed.
        QCOMPARE(seen.value("panel"), 1);
        // Each cell is drawn: the strips' keys, the panels, the transport row.
        int panels = 0;
        for (const SurfaceLayout::Control &c : lay.controls())
        {
            const QRect cr = mv->cellRect(c.channel);
            QVERIFY2(drawn(cr.center()), qPrintable(c.face));
            panels += panelChannels.contains(int(c.channel));
        }
        QCOMPARE(panels + seen.value("panel"), 16);
        // The strip keys are 10 mm: their names are under them, whole.
        for (quint32 ch = 128; ch < 160; ++ch)
        {
            const QString where = QStringLiteral("%1 at %2 px").arg(ch).arg(width);
            QVERIFY2(!lay.controls().at(lay.indexOf(ch)).band.isNull(), qPrintable(where));
            QVERIFY2(!mv->paintedLabel(ch).isEmpty() && !mv->elidedLabels().contains(ch), qPrintable(where));
        }
        // The strip keys: REC above SOLO above MUTE above SEL, right of their fader.
        for (int i = 0; i < 8; ++i)
        {
            const QRect fd = mv->cellRect(faderChannels(i));
            quint32 last = 0;
            for (quint32 base : { 128u, 136u, 144u, 152u })
            {
                const QRect k = mv->cellRect(base + quint32(i));
                QVERIFY(k.left() >= fd.right() - 1);
                QVERIFY(k.top() > int(last));
                last = quint32(k.top());
                QVERIFY(k.center().y() > fd.top() && k.center().y() < fd.bottom());
            }
        }
        // The transport is one row, in the manual's order, below the automation row.
        const QList<quint32> row = { 219, 220, 214, 221, 222, 223 };
        for (int i = 1; i < row.size(); ++i)
        {
            QCOMPARE(mv->cellRect(row.at(i)).top(), mv->cellRect(row.first()).top());
            QVERIFY(mv->cellRect(row.at(i)).left() > mv->cellRect(row.at(i - 1)).left());
        }
        for (const QJsonValue &v : printed)
            if (v.toObject().value("face").toString() == QLatin1String("Latch"))
                QVERIFY(at(v.toObject()).y() < mv->cellRect(219).top());
        // Everything of the right-hand section is right of fader 8's strip.
        QVERIFY(mv->cellRect(222).left() > r8.right());
        QVERIFY(mv->cellRect(60).left() > r8.right());
        QVERIFY(mv->cellRect(182).left() > r8.right());
    }
}

/* UX-36 on the P1-M: every word drawn on its controls is whole -- no
   ellipsis, no word wider than its control -- at the map's width in a
   1024, 1440 and 1920 px window, in Cues (its jobs as the set-up gives
   them) and in the Timeline. */
/* The APC mini mk2 prints a second job under each scene and track key (the
   Shift one): the map draws it small under the key at the three window sizes,
   whole or as its short word, and says nothing of it on a board that prints
   none. */
void SurfaceMap_Test::theMiniPrintsItsSecondJobsUnderItsKeys()
{
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), 0, QStringLiteral("Akai APC Mini mk2"),
                       profile("Akai-APCMini-mk2.qxi"));
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    for (const int window : { 1024, 1440, 1920 })
    {
        const int w = window - 240 - 60;
        mv->resize(w, mv->heightForWidth(w));
        mv->grab();
        /* The Scene and Track keys are 7 x 7 mm (bench M5): the word under one is whole, else its short word. */
        auto isWordOf = [&](quint32 ch, const QString &whole) {
            const QString shown = mv->paintedSub(ch);
            QVERIFY2(shown == whole || shown == SurfaceMapView::shortWord(whole), qPrintable(whole + " drawn as " + shown));
        };
        isWordOf(247, QStringLiteral("Stop All Clips"));
        isWordOf(240, QStringLiteral("Clip Stop"));
        isWordOf(228, QStringLiteral("Volume"));
        isWordOf(235, QStringLiteral("\u25b6"));
        QVERIFY(mv->paintedSub(128).isEmpty());        // a pad prints nothing under it
    }
}

/* Hazard workflow H4 (board Q413 A): Spotter Status ▸ N is a job on a pad's
   menu, and "Put the Spotters on This Board" lays one pad per spotter, in
   Operate too (with the PIN), says which, refuses with no room, and Undo
   takes it back. A press on a status pad never holds a hazard. */
void SurfaceMap_Test::putTheSpottersFromTheMap()
{
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), 0, QStringLiteral("Akai APC Mini mk2"),
                       profile("Akai-APCMini-mk2.qxi"));
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    ControlMap *cm = m_doc->controlMap();
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    // The button is on the board's own row.
    QPushButton *put = maps.findChild<QPushButton *>(QStringLiteral("surfaceMapOptSpotters0"));
    QVERIFY(put != nullptr);
    QVERIFY(put->text().contains(QStringLiteral("Spotters")));
    // No spotters: the pad's menu says so and the button refuses, saying where to add them.
    QString text;
    QVERIFY(!maps.putSpotters(0, &text));
    QVERIFY2(text.contains(QStringLiteral("no spotters")), qPrintable(text));
    const quint32 pad = 128 + 56;
    QStringList noList;
    for (const SurfaceMaps::Job &j : maps.jobsFor(0, pad))
        if (j.key.startsWith(QLatin1String("spotter")))
            noList << j.key + (j.enabled ? QStringLiteral("+") : QStringLiteral("-"));
    QCOMPARE(noList, QStringList({ QStringLiteral("spotter-") }));
    for (const QString &n : { QStringLiteral("SL pyro"), QStringLiteral("SR pyro"), QStringLiteral("LSO") })
        QVERIFY(k->addSpotter(n) != OutputRuleKeeper::kNoSpotter);
    // Jobs name a spotter by their stable id, never their place in the list.
    auto sid = [k](int i) { return k->spotterPeople().at(i).id; };
    // The job menu: Spotter Status (lamp only) ▸ 1. SL pyro ...
    QStringList keys, texts;
    for (const SurfaceMaps::Job &j : maps.jobsFor(0, pad))
        if (j.key.startsWith(QLatin1String("spotter:")))
        {
            keys << j.key;
            texts << j.text;
            QCOMPARE(j.group, QStringLiteral("Spotter Status (lamp only)"));
        }
    QCOMPARE(keys, QStringList({ QStringLiteral("spotter:%1").arg(sid(0)), QStringLiteral("spotter:%1").arg(sid(1)),
                                 QStringLiteral("spotter:%1").arg(sid(2)) }));
    QCOMPARE(texts.first(), QStringLiteral("1. SL pyro"));
    // One of them from the menu: the pad is that spotter's, and says so on the map.
    QVERIFY(maps.applyJob(0, pad, QStringLiteral("spotter:%1").arg(sid(1))));
    QVERIFY(cm->binding(ControlMap::spotterStatus(sid(1))) != nullptr);
    QCOMPARE(cm->binding(ControlMap::spotterStatus(sid(1)))->channel, pad);
    QCOMPARE(mv->jobText(pad), QStringLiteral("Spotter status: SR pyro"));
    QVERIFY(maps.undoLast());
    QVERIFY(cm->binding(ControlMap::spotterStatus(sid(1))) == nullptr);
    // Not offered on a one-colour key or the Shift key: refused with the reason (safety review B2, N1).
    QString why;
    for (quint32 other : { quint32(235), quint32(250) })
    {
        bool offered = false, hint = false;
        for (const SurfaceMaps::Job &j : maps.jobsFor(0, other))
        {
            offered = offered || j.key.startsWith(QLatin1String("spotter:"));
            hint = hint || (j.key == QLatin1String("spotter") && !j.enabled);
        }
        QVERIFY2(!offered && hint, qPrintable(QString::number(other)));
        QVERIFY(!maps.applyJob(0, other, QStringLiteral("spotter:%1").arg(sid(0)), &why));
        QVERIFY2(why.contains(QStringLiteral("colour pad")) || why.contains(QStringLiteral("Shift")), qPrintable(why));
        QVERIFY(cm->binding(ControlMap::spotterStatus(sid(0))) == nullptr);
    }
    // The button: three spotters, top row first, one Undo takes them all.
    QVERIFY2(maps.putSpotters(0, &text), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("Put 3 spotter")), qPrintable(text));
    for (int i = 0; i < 3; ++i)
        QVERIFY(cm->binding(ControlMap::spotterStatus(sid(i))) != nullptr);
    QCOMPARE(cm->freeStatusPads(0).size(), 61);
    // Top row, left to right: the board's first three pads in reading order (not channel order).
    const SurfaceLayout layout = SurfaceLayout::forProfile(QStringLiteral("Akai APC Mini mk2"));
    QVERIFY(layout.isValid());
    const SurfaceLayout::Control &first = layout.controls().at(layout.indexOf(cm->binding(ControlMap::spotterStatus(sid(0)))->channel));
    const SurfaceLayout::Control &third = layout.controls().at(layout.indexOf(cm->binding(ControlMap::spotterStatus(sid(2)))->channel));
    QVERIFY(qAbs(first.rect.y() - third.rect.y()) < 0.05);
    QVERIFY(first.rect.x() < third.rect.x());
    for (const SurfaceLayout::Control &c : layout.controls())
        if (c.kind == SurfaceLayout::Pad)
            QVERIFY2(c.rect.y() >= first.rect.y() - 0.05, qPrintable(c.face));
    // A press on one of them: the footer's words, and no hazard held.
    const quint32 p0 = cm->binding(ControlMap::spotterStatus(sid(0)))->channel;
    // The pad's tooltip names the spotter and the state, live.
    maps.refresh();
    QVERIFY2(mv->toolTipFor(p0).contains(QStringLiteral("Spotter status: SL pyro — NO PHONE")),
             qPrintable(mv->toolTipFor(p0)));
    k->setSpotterPhones({ k->spotterPeople().first().id });
    maps.refresh();
    QVERIFY2(mv->toolTipFor(p0).contains(QStringLiteral("Spotter status: SL pyro — SAFE")),
             qPrintable(mv->toolTipFor(p0)));
    k->setSpotterPhones({});
    maps.refresh();
    QSignalSpy fired(cm, &ControlMap::fired);
    QVERIFY(mini.noteOn(1, int(p0) - 128, 127));
    QVERIFY(mini.noteOff(1, int(p0) - 128));
    settle();
    QVERIFY(fired.count() >= 1);
    QCOMPARE(fired.last().at(0).toString(), QStringLiteral("SL pyro: NO PHONE"));
    QVERIFY(!k->hazardHeld());
    QVERIFY(!k->hazardsArmed());
    QVERIFY(maps.undoLast());
    for (int i = 0; i < 3; ++i)
        QVERIFY(cm->binding(ControlMap::spotterStatus(sid(i))) == nullptr);
    // In Operate with a PIN the change asks for it, and works once given.
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("1234")));
    m_doc->setMode(Doc::Operate);
    SurfaceMaps::setPinAsker(&pinAsker);
    g_pinAsked = 0;
    g_pinAnswer = false;
    QVERIFY(!maps.putSpotters(0, &text));
    QCOMPARE(g_pinAsked, 1);
    QVERIFY(cm->binding(ControlMap::spotterStatus(sid(0))) == nullptr);
    g_pinAnswer = true;
    QVERIFY2(maps.putSpotters(0, &text), qPrintable(text));
    QCOMPARE(cm->bindings().size(), 3);
    SurfaceMaps::setPinAsker(nullptr);
    m_doc->setMode(Doc::Design);
    // The pictures, for the review: the board's map with the spotters on it, at three window sizes.
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    for (const int window : { 1024, 1440, 1920 })
    {
        const int w = window - 240 - 60;
        mv->resize(w, mv->heightForWidth(w));
        settle();
        const QImage img = mv->grab().toImage();
        QVERIFY(!img.isNull());
        if (!shots.isEmpty())
        {
            QDir().mkpath(shots);
            img.save(shots + QStringLiteral("/spotter-status-apc-mini-%1.png").arg(window));
        }
    }
    if (!shots.isEmpty())
    {
        maps.resize(1440, 900);
        maps.grab().save(shots + QStringLiteral("/spotter-status-boards-map-1440.png"));
    }
    // No room: every other pad taken, a fourth spotter is refused and nothing is half placed.
    for (quint32 ch : cm->freeStatusPads(0))
        cm->setBinding({ 0, ch, ControlMap::cue(0x2000 + ch), ControlMap::Toggle });
    QVERIFY(k->addSpotter(QStringLiteral("Haze")) != OutputRuleKeeper::kNoSpotter);
    const int full = cm->bindings().size();
    QVERIFY(!maps.putSpotters(0, &text));
    QVERIFY2(text.contains(QStringLiteral("No room")), qPrintable(text));
    QCOMPARE(cm->bindings().size(), full);
}

/* Bench M6 (2026-11-30): on the APC64 Velocity, Probability, Mutate, Save and
   Save To are printed under the scene-launch keys, one column right of the
   pads (Stop All on the last, two blanks); none of them is along the top. */
void SurfaceMap_Test::theApc64PrintsItsColumnOfSecondJobs()
{
    SimMidiDevice apc64(m_doc, m_stub, QStringLiteral("APC64 DAW"), 0, QStringLiteral("Akai APC64"), profile("Akai-APC64.qxi"));
    QVERIFY2(apc64.plug(), qPrintable(apc64.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    const QList<QPair<quint32, QString>> column = { { 240, "Velocity" }, { 241, "Probability" }, { 242, "Mutate" },
                                                    { 244, "Save" }, { 245, "Save To" } };
    for (const int window : { 1024, 1440, 1920 })
    {
        const int w = window - 240 - 60;
        mv->resize(w, mv->heightForWidth(w));
        mv->grab();
        for (const auto &e : column)
        {
            const QString shown = mv->paintedSub(e.first);
            QVERIFY2(shown == e.second || shown == SurfaceMapView::shortWord(e.second),
                     qPrintable(QStringLiteral("%1 at %2 px: \"%3\"").arg(e.second).arg(window).arg(shown)));
            if (window >= 1440)
                QCOMPARE(shown, e.second);
        }
        QVERIFY(mv->paintedSub(243).isEmpty());        // the blanks
        QVERIFY(mv->paintedSub(246).isEmpty());
        // The column is right of the pads, below the mode keys along the top.
        QVERIFY(mv->cellRect(240).left() > mv->cellRect(24767).right());
        QVERIFY(mv->cellRect(247).top() > mv->cellRect(241).top());
        // Stop All's words are whole inside its key.
        QVERIFY2(!mv->paintedLabel(247).isEmpty(), "Stop All");
    }
}

/* UX-36 on every other board: a key's word is whole, or its short word, or
   not there -- never "Cli..." or "Rec ..." -- at the three window sizes. */
void SurfaceMap_Test::noBoardPaintsAStubWithAStop()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice apc64(m_doc, m_stub, QStringLiteral("APC64 DAW"), 1, QStringLiteral("Akai APC64"), profile("Akai-APC64.qxi"));
    QVERIFY2(apc64.plug(), qPrintable(apc64.lastError()));
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), 2, QStringLiteral("Akai APC Mini mk2"),
                       profile("Akai-APCMini-mk2.qxi"));
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    SimMidiDevice fp2(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 3, QStringLiteral("PreSonus FaderPort 2"),
                      profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(fp2.plug(), qPrintable(fp2.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    for (quint32 u = 0; u < 4; ++u)
    {
        SurfaceMapView *mv = maps.view(u);
        QVERIFY(mv != nullptr);
        for (const int window : { 1024, 1440, 1920 })
        {
            const int w = window - 240 - 60;
            mv->resize(w, mv->heightForWidth(w));
            mv->grab();
            for (const SurfaceLayout::Control &c : mv->layout().controls())
            {
                const QString shown = mv->paintedLabel(c.channel);
                QVERIFY2(!shown.contains(QStringLiteral("\u2026")) && !shown.contains(QStringLiteral("..."))
                             && !shown.endsWith(QLatin1Char('.')) && !shown.endsWith(QLatin1Char(':')),
                         qPrintable(QStringLiteral("%1 at %2 px: \"%3\"").arg(c.face).arg(window).arg(shown)));
                // A key, pad or fader with a name paints something (its short word or number at worst).
                const bool writable = c.kind == SurfaceLayout::Button || c.kind == SurfaceLayout::Pad || c.isFader();
                if (writable && c.shape != SurfaceLayout::Round && !c.face.isEmpty())
                    QVERIFY2(!shown.isEmpty(), qPrintable(QStringLiteral("%1 at %2 px paints nothing").arg(c.face).arg(window)));
                // Words printed beside a tiny key (the APC mini's 7 mm Scene and Track keys) never reach another control.
                const QRectF beside = mv->spilledRect(c.channel);
                if (!beside.isEmpty())
                    for (const SurfaceLayout::Control &o : mv->layout().controls())
                        if (o.channel != c.channel)
                            QVERIFY2(!beside.intersects(QRectF(mv->cellRect(o.channel))),
                                     qPrintable(QStringLiteral("%1 at %2 px: \"%3\" reaches %4").arg(c.face).arg(window).arg(shown, o.face)));
                // Never a word cut mid-way ("Gree", "Whit"): a strict prefix of a word is its table entry or it is not painted.
                const QString intended = mv->jobText(c.channel) + QLatin1Char(' ') + c.face;
                for (const QString &word : intended.split(QRegularExpression(QStringLiteral("[ :]+")), Qt::SkipEmptyParts))
                    if (!shown.isEmpty() && word.size() > shown.size() && word.startsWith(shown) && shown.size() >= 2)
                        QVERIFY2(SurfaceMapView::shortWord(word) == shown || SurfaceMapView::shortFace(c.face) == shown
                                     || SurfaceMapView::shortFace(intended) == shown,
                                 qPrintable(QStringLiteral("%1 at %2 px: \"%3\" is \"%4\" cut").arg(c.face).arg(window).arg(shown, word)));
            }
        }
    }
}

void SurfaceMap_Test::theP1mLabelsAreNeverCut()
{
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 0, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    for (const char *name : { "Front", "Back", "Sides", "Cyc", "Floor", "Truss", "Booms", "Spots" })
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QString::fromLatin1(name));
        m_doc->addFixtureGroup(g);
    }
    ControlMap *cm = m_doc->controlMap();
    QCOMPARE(giveStrips(m_doc, 0), 8);
    Show *show = new Show(m_doc);
    QVERIFY(m_doc->addFunction(show));
    for (const char *name : { "Drums", "Vocals", "Keys" })
    {
        Track *t = new Track(Function::invalidId(), show);
        t->setName(QString::fromLatin1(name));
        QVERIFY(show->addTrack(t));
    }
    BoardTransport::TimelineHandler h;
    h.show = [show]() { return show; };
    cm->transport()->setTimeline(h);
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    for (const BoardTransport::Mode mode : { BoardTransport::Cues, BoardTransport::Timeline })
    {
        QVERIFY(cm->transport()->setMode(0, mode));
        settle();
        for (const int window : { 1024, 1440, 1920 })
        {
            // The page beside Connections' list (about 240 px), less its margins and scroll bar.
            const int w = window - 240 - 60;
            mv->resize(w, mv->heightForWidth(w));
            mv->grab();     // painted as shown
            QStringList cut;
            for (quint32 ch : mv->elidedLabels())
                cut << QStringLiteral("%1 (\"%2\")").arg(mv->layout().controls().at(mv->layout().indexOf(ch)).face,
                                                         mv->paintedLabel(ch));
            QVERIFY2(cut.isEmpty(), qPrintable(QStringLiteral("%1 at %2 px: %3").arg(mode == BoardTransport::Cues
                                                                                          ? QStringLiteral("Cues")
                                                                                          : QStringLiteral("Timeline"))
                                                   .arg(window).arg(cut.join(QStringLiteral(", ")))));
            // The words are the brief ones (not the long job), on the keys that have one.
            QVERIFY(!mv->paintedLabel(128 + 16).isEmpty());
            // The strip's job is on the drawing at every size: the group's name on its fader's band,
            // and a bound key shows its job (abbreviated if it must be), never the printed legend.
            if (mode == BoardTransport::Cues)
            {
                const QStringList names = { "Front", "Back", "Sides", "Cyc", "Floor", "Truss", "Booms", "Spots" };
                for (int i = 0; i < 8; ++i)
                    QCOMPARE(mv->paintedLabel(faderChannels(i)), names.at(i));
                for (int i = 0; i < 8; ++i)
                    for (const QString &legend : { QStringLiteral("M"), QStringLiteral("□") })
                        QVERIFY2(mv->paintedLabel(144 + quint32(i)) != legend && mv->paintedLabel(152 + quint32(i)) != legend,
                                 "a key with a job shows its printed legend");
                // Bench XT5 / XT6: MUTE mutes (black), SOLO flashes.
                QVERIFY2(mv->paintedLabel(144).startsWith(QStringLiteral("Mu")), qPrintable(mv->paintedLabel(144)));
                QVERIFY2(mv->paintedLabel(136).startsWith(QStringLiteral("Fl")), qPrintable(mv->paintedLabel(136)));
                QVERIFY(mv->paintedLabel(152).startsWith(QStringLiteral("Sel")));
            }
            // UX-16: no two keys of one strip read the same (Flash and Select, not "Front" twice).
            for (quint32 strip = 0; strip < 8; ++strip)
            {
                QStringList seen;
                for (quint32 base : { 128u, 136u, 144u, 152u })     // REC, SOLO, MUTE, SEL
                {
                    const QString w = mv->paintedLabel(base + strip);
                    QVERIFY2(!w.isEmpty() && !seen.contains(w, Qt::CaseInsensitive),
                             qPrintable(QStringLiteral("strip %1 reads \"%2\" twice").arg(strip + 1).arg(w)));
                    seen << w;
                }
            }
        }
    }
    QCOMPARE(mv->paintedLabel(128 + 54), QStringLiteral("Sub GO"));     // F1 (Timeline: still the show's)
    cm->transport()->clearTimeline();
}

void SurfaceMap_Test::eachJobIsInItsGroup()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    ControlMap *cm = m_doc->controlMap();
    Scene *warm = scene(m_doc, QStringLiteral("Warm"));
    Scene *stab = scene(m_doc, QStringLiteral("Stab"));
    cm->setBinding({ 0, kClip11, ControlMap::function(warm->id()), ControlMap::Toggle });
    // Armed only in a cue that is not live now.
    cm->setBinding({ 0, kClip12, ControlMap::function(stab->id()), ControlMap::Toggle,
                     ControlMap::Place(ControlMap::CuePlace, 4242) });
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);

    // This computer's desk: the APC's defaults, seeded.
    QCOMPARE(mv->group(kPlay), SurfaceMapView::Desk);
    QCOMPARE(mv->role(kPlay), QStringLiteral("go"));
    QCOMPARE(mv->jobText(kPlay), QStringLiteral("GO"));
    QCOMPARE(mv->role(kRecord), QStringLiteral("back"));
    QCOMPARE(mv->role(kStopAll), QStringLiteral("stop"));
    QCOMPARE(mv->role(kMasterFader), QStringLiteral("gm"));
    QCOMPARE(mv->group(kMasterFader), SurfaceMapView::Desk);

    // The show's.
    QCOMPARE(mv->group(kClip11), SurfaceMapView::Show);
    QVERIFY2(mv->jobText(kClip11).contains(QStringLiteral("Warm")), qPrintable(mv->jobText(kClip11)));
    QVERIFY(!mv->isDim(kClip11));
    QCOMPARE(mv->group(kClip12), SurfaceMapView::Show);
    QVERIFY2(mv->isDim(kClip12), "a hit armed only in another cue is not dimmer");
    QVERIFY2(mv->toolTipFor(kClip12).contains(cm->placeName(ControlMap::Place(ControlMap::CuePlace, 4242)).toHtmlEscaped()),
             qPrintable(mv->toolTipFor(kClip12)));

    // Free.
    QCOMPARE(mv->group(128 + 34), SurfaceMapView::Free);
    QVERIFY(mv->jobText(128 + 34).isEmpty());

    // A trigger moved: the map follows.
    cm->removeBinding(ControlMap::function(warm->id()));
    settle();
    QCOMPARE(mv->group(kClip11), SurfaceMapView::Free);
}

void SurfaceMap_Test::theFixedJobsAreSaidAndALackingOneIsSetUp()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    ControlSurfacesPanel hub(m_doc);
    SurfaceMaps *maps = hub.surfaceMaps();
    QVERIFY(maps != nullptr);
    settle();
    const QString line = maps->roleLine(0);
    QVERIFY2(line.contains(QStringLiteral("GO is PLAY")) && line.contains(QStringLiteral("Back is RECORD"))
                 && line.contains(QStringLiteral("STOP is STOP ALL CLIPS")) && line.contains(QStringLiteral("GM is MASTER")),
             qPrintable(line));
    QVERIFY(maps->findChild<QPushButton *>(QStringLiteral("surfaceMapSetUp0_stop")) == nullptr);

    // STOP cleared: the map says it lacks one, and Set Up STOP… starts the desk's Learn.
    DeskRecord *desk = m_doc->deskRecord();
    QVERIFY(desk->clear(DeskRecord::Stop));
    settle();
    QPushButton *setUp = maps->findChild<QPushButton *>(QStringLiteral("surfaceMapSetUp0_stop"));
    QVERIFY2(setUp != nullptr, "no Set Up STOP… for a board with no STOP");
    QCOMPARE(setUp->text(), QStringLiteral("Set Up STOP…"));
    QSignalSpy asked(maps, &SurfaceMaps::deskLearnRequested);
    setUp->click();
    QCOMPARE(asked.count(), 1);
    QCOMPARE(asked.first().first().toInt(), int(DeskRecord::Stop));
    QVERIFY2(desk->isLearning() && desk->learningRole() == DeskRecord::Stop, "Set Up STOP… did not start the desk's Learn");
    desk->cancelLearn();
}

void SurfaceMap_Test::thePmjsOwnJobsAreTheBoards()
{
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 0, kPmj, profile("PMJ-Black-1.qxi"));
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    QCOMPARE(mv->group(32896), SurfaceMapView::Board);
    QCOMPARE(mv->role(32896), QStringLiteral("go"));
    QCOMPARE(mv->role(32907), QStringLiteral("back"));
    QCOMPARE(mv->role(32768), QStringLiteral("gm"));
    QCOMPARE(mv->jobText(32769), QStringLiteral("Level 1"));
    QCOMPARE(mv->jobText(32918), QStringLiteral("Blackout"));
    // The PMJ's own seeds nothing: its overlay does them.
    QVERIFY(!m_doc->deskRecord()->anySet());
    const QString line = maps.roleLine(0);
    QVERIFY2(line.contains(QStringLiteral("GO is Go")) && line.contains(QStringLiteral("GM is Master")), qPrintable(line));
    QVERIFY(maps.findChild<QPushButton *>(QStringLiteral("surfaceMapSetUp0_stop")) != nullptr);
}

void SurfaceMap_Test::aLampShowsWhatWasSent()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    // Through the one place every light goes out (InputOutputMap::sendFeedBack()).
    QVERIFY(m_doc->inputOutputMap()->sendFeedBack(0, kClip11, 42, QVariant()));
    settle();
    QCOMPARE(mv->lamp(kClip11), 42);
    QCOMPARE(apc.lamp(kClip11), 21);    // the board got velocity 21: the same light
    uchar sent = 0;
    QVERIFY(m_doc->inputOutputMap()->lastFeedback(0, kClip11, &sent));
    QCOMPARE(int(sent), 42);
    // A map built later reads what was sent before.
    SurfaceMaps later(m_doc);
    QCOMPARE(later.view(0)->lamp(kClip11), 42);
    QCOMPARE(later.view(0)->lamp(kClip12), -1);
}

void SurfaceMap_Test::aBoardWithNoLayoutFallsBackToTheRows()
{
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC MINI"), 0, QStringLiteral("Akai APC Mini"),
                       profile("Akai-APCMini.qxi"));
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    ControlSurfacesPanel hub(m_doc);
    settle();
    SurfaceMaps *maps = hub.surfaceMaps();
    QVERIFY(maps->views().isEmpty());
    QCOMPARE(maps->fallbackLines().size(), 1);
    QVERIFY2(maps->fallbackLines().first().contains(QStringLiteral("no drawing")), qPrintable(maps->fallbackLines().first()));
    QVERIFY(SurfaceMaps::surfaceUniverses(m_doc).isEmpty());
    // The rows are all still there.
    QVERIFY(!hub.status(QStringLiteral("map")).isEmpty());
    QVERIFY(hub.setUpButton(QStringLiteral("map")) != nullptr);
    SurfaceChips chips(m_doc);
    QVERIFY(chips.universes().isEmpty());
    QVERIFY(chips.isHidden());
}

/* Two FaderPorts: one port name, no device id (MIDI). One unplugged that
   holds only its automatic set-up: the footer keeps the other's name and
   lists no ghost (board Q399). It is not taken for an old record of the
   live one either, and its universe is not moved onto the other's line.
   Used by the show, it is listed as missing: red. */
void SurfaceMap_Test::twoBoardsOfOneNameOneUnpluggedIsGrey()
{
    const QString fp2 = QStringLiteral("PreSonus FP2");
    SimMidiDevice one(m_doc, m_stub, fp2, 0, QStringLiteral("PreSonus FaderPort 2"), profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(one.plug(), qPrintable(one.lastError()));
    SimMidiDevice two(m_doc, m_stub, fp2, 1, QStringLiteral("PreSonus FaderPort 2"), QString(), 1);
    QVERIFY2(two.plug(), qPrintable(two.lastError()));
    QCOMPARE(two.line(), 1);
    DeskRecord *desk = m_doc->deskRecord();
    desk->rebind();
    settle();
    SurfaceChips chips(m_doc);
    chips.show();
    settle();
    QCOMPARE(chips.universes(), QList<quint32>({ 0, 1 }));
    QCOMPARE(chips.chip()->text(), QStringLiteral("2 Surfaces"));
    QCOMPARE(chips.state(), SurfaceChips::Normal);

    QVERIFY(two.unplug());
    settle();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY2(iom->inputPatch(1) == nullptr || iom->inputPatch(1)->plugin() == nullptr,
             "the unplugged FaderPort's universe was moved onto the other's line");
    // Default only: no ghost, and no alarm.
    QCOMPARE(m_doc->surfaceSetup()->autoPatch()->boardState(1), SurfaceAutoPatch::BoardUnpluggedDefaultOnly);
    QCOMPARE(chips.universes(), QList<quint32>({ 0 }));
    QCOMPARE(chips.chip()->text(), QStringLiteral("FaderPort"));
    QCOMPARE(chips.state(), SurfaceChips::Normal);

    // Back: two live boards again.
    QVERIFY(two.replug());
    settle();
    QCOMPARE(chips.universes(), QList<quint32>({ 0, 1 }));
    QCOMPARE(chips.chip()->text(), QStringLiteral("2 Surfaces"));
}

/* One board patched to two universes on purpose: unplugged and back, it
   reopens on both (not held off as if the other were its twin). */
void SurfaceMap_Test::theXTouchsExtPortIsNotASecondBoard()
{
    m_stub->m_hasFeedback = true;
    auto stubBack = qScopeGuard([this]() { m_stub->m_hasFeedback = false; });
    const QString xtProfile = QStringLiteral("Behringer X-Touch");
    SimMidiDevice xint(m_doc, m_stub, QStringLiteral("X-Touch INT"), 3, xtProfile, profile("Behringer-X-Touch.qxi"));
    SimMidiDevice xext(m_doc, m_stub, QStringLiteral("X-Touch EXT"), 6, xtProfile, profile("Behringer-X-Touch.qxi"));
    QVERIFY2(xint.plug(), qPrintable(xint.lastError()));
    QVERIFY2(xext.plug(), qPrintable(xext.lastError()));
    settle();
    // The show's patch as it is: EXT still has the profile it was given.
    QCOMPARE(m_doc->inputOutputMap()->inputPatch(6)->profileName(), xtProfile);
    QCOMPARE(SurfaceMaps::surfaceUniverses(m_doc), QList<quint32>() << 3);
    QStringList listed;
    for (const ControlSurfaceBoards::Board &b : ControlSurfaceBoards::boardsOf(m_doc))
        if (b.current == xtProfile)
            listed << b.device;
    QCOMPARE(listed, QStringList() << QStringLiteral("X-Touch INT"));
}

void SurfaceMap_Test::oneBoardOnTwoUniversesComesBackOnBoth()
{
    const QString fp2 = QStringLiteral("PreSonus FP2");
    SimMidiDevice one(m_doc, m_stub, fp2, 0, QStringLiteral("PreSonus FaderPort 2"), profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(one.plug(), qPrintable(one.lastError()));
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 2)
        QVERIFY(iom->addUniverse());
    QVERIFY(iom->setInputPatch(1, m_stub->name(), fp2, quint32(one.line())));
    settle();
    QVERIFY(iom->inputPatch(1) != nullptr && iom->inputPatch(1)->plugin() != nullptr);

    QVERIFY(one.unplug());
    settle();
    QVERIFY(iom->inputPatch(0) == nullptr || iom->inputPatch(0)->plugin() == nullptr);
    QVERIFY(iom->inputPatch(1) == nullptr || iom->inputPatch(1)->plugin() == nullptr);

    QVERIFY(one.replug());
    settle();
    for (quint32 u : { 0u, 1u })
    {
        InputPatch *ip = iom->inputPatch(u);
        QVERIFY2(ip != nullptr && ip->plugin() != nullptr && int(ip->input()) == one.line(),
                 qPrintable(QStringLiteral("universe %1 did not come back on the board").arg(u + 1)));
    }
}

/* The one chip and its arrow keep the footer's line height. */
void SurfaceMap_Test::theUnpluggedChipKeepsTheFootersHeight()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SurfaceChips chips(m_doc);
    chips.show();
    settle();
    chips.setChipHeight(23);
    QCOMPARE(chips.chip()->maximumHeight(), 23);
    QCOMPARE(chips.chip()->minimumHeight(), 23);
    QCOMPARE(chips.menuButton()->maximumHeight(), 23);
    // It survives a rebuild (a board came or went).
    chips.rebuild();
    QCOMPARE(chips.chip()->maximumHeight(), 23);
}

void SurfaceMap_Test::theFooterChipOpensItsMap()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 1, kMaize,
                        profile("MaizeDMX-Playback-Controller.qxi"));
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    SurfaceChips chips(m_doc);
    settle();
    QCOMPARE(chips.universes(), QList<quint32>({ 0, 1 }));
    // One chip for both; each board's page is in the hover.
    QCOMPARE(chips.chip()->text(), QStringLiteral("2 Surfaces"));
    QVERIFY2(chips.hoverText().contains(QStringLiteral("APC40")) && chips.hoverText().contains(QStringLiteral("Move")),
             qPrintable(chips.hoverText()));
    QVERIFY2(chips.hoverText().contains(QStringLiteral("MaizeDMX")) && chips.hoverText().contains(QStringLiteral("Colour")),
             qPrintable(chips.hoverText()));
    QSignalSpy asked(&chips, &SurfaceChips::mapRequested);
    chips.chip()->click();
    QCOMPARE(asked.count(), 1);
    QCOMPARE(asked.first().first().toUInt(), UINT_MAX);     // two boards: the list, not one map
    // The menu's Map opens that board's.
    QMenu *menu = chips.boardMenu(1);
    QVERIFY(menu != nullptr);
    asked.clear();
    menu->actions().first()->trigger();
    QCOMPARE(asked.count(), 1);
    QCOMPARE(asked.first().first().toUInt(), 1u);
    delete menu;

    // Its map, scrolled to in the page.
    QScrollArea scroll;
    ControlSurfacesPanel *hub = new ControlSurfacesPanel(m_doc);
    scroll.setWidget(hub);
    scroll.setWidgetResizable(true);
    scroll.resize(900, 500);
    scroll.show();
    settle();
    SurfaceMaps *maps = hub->surfaceMaps();
    QVERIFY(maps->view(1) != nullptr);
    maps->showMap(1);
    settle();
    QVERIFY2(scroll.verticalScrollBar()->value() > 0, "the page did not scroll to the map");
}

void SurfaceMap_Test::theFaderPort2IsDrawn()
{
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"),
                     profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY2(mv != nullptr, "no map of the FaderPort 2");
    const quint32 kFader = 513, kKnob = 16, kPlayKey = 128 + 94, kRew = 128 + 91, kStopKey = 128 + 93;
    QCOMPARE(mv->layout().controls().size(), 22);     // the knob and its push are one control
    QVERIFY(mv->layout().controls().at(mv->layout().indexOf(kFader)).isFader());
    QVERIFY(mv->layout().controls().at(mv->layout().indexOf(kKnob)).turns());
    QCOMPARE(mv->layout().roleOn(kPlayKey), QStringLiteral("go"));
    QCOMPARE(mv->layout().roleOn(kRew), QStringLiteral("back"));
    QCOMPARE(mv->layout().roleOn(kStopKey), QStringLiteral("stop"));
    QCOMPARE(mv->layout().roleOn(kFader), QStringLiteral("gm"));
    QVERIFY(!mv->isHighlighted(kPlayKey));
    QVERIFY(fp.press(QStringLiteral("Play")));
    settle();
    QVERIFY2(mv->isHighlighted(kPlayKey), "Play is not lit on the map");
    QVERIFY(!mv->isHighlighted(kStopKey));
    QVERIFY(fp.release(QStringLiteral("Play")));
}

/* Bench 9 (build 5414): "the Shift chip in the view NEVER CHANGES" while
   Shift was held for Shift+Stop. A press only flashed for under a second:
   a key held stays lit on the map until it is let go, and the drawing
   says so (its pixels), not only a flag. */
void SurfaceMap_Test::aHeldKeyStaysLitUntilLetGo()
{
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"),
                     profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    SurfaceMaps maps(m_doc);
    maps.resize(900, 700);
    maps.show();
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY2(mv != nullptr, "no map of the FaderPort 2");
    const quint32 kShift = 128 + 0x46;
    QCOMPARE(mv->layout().shiftChannel(), kShift);
    const QImage idle = mv->grab().toImage();
    QVERIFY(fp.raw(QByteArray::fromHex("90467f")));
    settle();
    QVERIFY2(mv->isHighlighted(kShift), "Shift pressed is not lit on the map");
    QTest::qWait(1500);         // longer than a press's flash
    settle();
    QVERIFY2(mv->isHighlighted(kShift), "Shift still held went dark on the map");
    const QImage held = mv->grab().toImage();
    QVERIFY2(held != idle, "the map is drawn the same with Shift held as with nothing pressed");
    QVERIFY(fp.raw(QByteArray::fromHex("904600")));
    settle();
    QTRY_VERIFY_WITH_TIMEOUT(!mv->isHighlighted(kShift), 3000);
    QTest::qWait(200);
    QCOMPARE(mv->grab().toImage(), idle);
}

/* The stub plugin is one instance per process: an App's cache takes it over,
   so the test's own Doc lets go of it first (cleanup() copes with none). */
void SurfaceMap_Test::dropDoc()
{
    delete m_doc;
    m_doc = nullptr;
    m_stub = nullptr;
}

namespace
{
IOPluginStub *stubOf(Doc *doc)
{
    for (QLCIOPlugin *p : doc->ioPluginCache()->plugins())
        if (IOPluginStub *s = dynamic_cast<IOPluginStub *>(p))
            return s;
    return nullptr;
}
}

void SurfaceMap_Test::theFaderPortChipIsInTheFooterAtSmallSizes()
{
    dropDoc();
    App app;
    app.init();
    Doc *doc = app.doc();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    IOPluginStub *stub = stubOf(doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub");
    stub->m_lineNames.clear();
    SimMidiDevice fp(doc, stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"),
                     profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    doc->setMode(Doc::Operate);     // a show running
    for (const QSize &size : { QSize(1024, 640), QSize(1440, 900) })
    {
        app.resize(size);
        app.show();
        settle();
        QTest::qWait(200);
        settle();
        SurfaceChips *chips = app.m_statusSurfaceChips;
        QVERIFY(chips != nullptr);
        QVERIFY2(chips->isVisibleTo(app.statusBar()), qPrintable(QStringLiteral("no chip at %1").arg(size.width())));
        QToolButton *chip = chips->chip();
        QVERIFY(chip != nullptr);
        QCOMPARE(chip->text(), QStringLiteral("FaderPort"));
        const QRect where(chip->mapTo(app.statusBar(), QPoint(0, 0)), chip->size());
        QVERIFY2(chip->width() > 20 && app.statusBar()->rect().contains(where),
                 qPrintable(QStringLiteral("chip squeezed or clipped at %1: %2 wide")
                                .arg(size.width()).arg(chip->width())));
    }
}

void SurfaceMap_Test::aBareStopSaysShiftStopInTheFooter()
{
    dropDoc();
    App app;
    app.init();
    Doc *doc = app.doc();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    IOPluginStub *stub = stubOf(doc);
    QVERIFY(stub != nullptr);
    stub->m_lineNames.clear();
    SimMidiDevice fp(doc, stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"),
                     profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    app.show();
    settle();
    QVERIFY(doc->deskRecord()->isLive(DeskRecord::Stop));
    QSignalSpy fired(doc->deskRecord(), &DeskRecord::fired);
    doc->setMode(Doc::Operate);     // Q397 A: in Design with nothing running a bare STOP says nothing
    QVERIFY(fp.press(QStringLiteral("Stop")));
    QVERIFY(fp.release(QStringLiteral("Stop")));
    settle();
    QCOMPARE(fired.count(), 0);
    QCOMPARE(app.statusBar()->currentMessage(), QStringLiteral("FaderPort: Shift+Stop stops."));
    QVERIFY(fp.press(QStringLiteral("Shift")));
    QVERIFY(fp.press(QStringLiteral("Stop")));
    QVERIFY(fp.release(QStringLiteral("Stop")));
    QVERIFY(fp.release(QStringLiteral("Shift")));
    settle();
    QCOMPARE(fired.count(), 1);
}

void SurfaceMap_Test::aBareStopKeySaysHowItStopsOnTheMiniAndTheP1m()
{
    struct Row { QString port, profileName, file, bare, chordFirst, chordSecond, words; };
    const QList<Row> rows = {
        { QStringLiteral("APC mini mk2 Control"), QStringLiteral("Akai APC Mini mk2"), QStringLiteral("Akai-APCMini-mk2.qxi"),
          QStringLiteral("#247"), QStringLiteral("#250"), QStringLiteral("#247"),
          QStringLiteral("APC mini: Shift + Scene 8 stops.") },
        { QStringLiteral("iCON P1-M Port 1"), QStringLiteral("iCON P1-M"), QStringLiteral("iCON-P1-M.qxi"),
          QStringLiteral("Stop"), QStringLiteral("Stop"), QStringLiteral("Record"),
          QStringLiteral("P1-M: STOP + RECORD stops.") } };
    for (const Row &row : rows)
    {
        dropDoc();
        App app;
        app.init();
        Doc *doc = app.doc();
        QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
        dir.setFilter(QDir::Files);
        dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
        doc->ioPluginCache()->load(dir);
        IOPluginStub *stub = stubOf(doc);
        QVERIFY(stub != nullptr);
        stub->m_lineNames.clear();
        SimMidiDevice board(doc, stub, row.port, 0, row.profileName, profile(row.file));
        QVERIFY2(board.plug(), qPrintable(board.lastError()));
        app.show();
        settle();
        QVERIFY(doc->deskRecord()->isLive(DeskRecord::Stop));
        QSignalSpy fired(doc->deskRecord(), &DeskRecord::fired);
        doc->setMode(Doc::Operate);     // Q397 A: in Design with nothing running a bare STOP says nothing
        QVERIFY(board.press(row.bare));
        QVERIFY(board.release(row.bare));
        settle();
        QCOMPARE(fired.count(), 0);
        QCOMPARE(app.statusBar()->currentMessage(), row.words);
        if (row.chordFirst == QLatin1String("#250"))
        {
            // The mini's Shift is only a Shift: a bare one never stops, fires or says anything.
            QVERIFY(board.press(row.chordFirst));
            QVERIFY(board.release(row.chordFirst));
            settle();
            QCOMPARE(fired.count(), 0);
            QCOMPARE(app.statusBar()->currentMessage(), row.words);     // still the Scene 8 answer
        }
        QVERIFY(board.press(row.chordFirst));
        QVERIFY(board.press(row.chordSecond));
        QVERIFY(board.release(row.chordSecond));
        QVERIFY(board.release(row.chordFirst));
        settle();
        QCOMPARE(fired.count(), 1);
        // Bench 9.11: the P1-M's release is one PLAY (its SHIFT is a screen panel), said at the stop.
        if (row.chordSecond == QLatin1String("Record"))
            QCOMPARE(app.statusBar()->currentMessage(), QStringLiteral("P1-M: stopped. PLAY releases the stop."));
    }
}

/* The review's reason: with the board set up as this computer's desk the STOP
   sits on Scene 8 (mini) or Launch 8 (APC64) behind Shift, and the key must
   READ as STOP -- the word, in the stop colour, with its Shift words whole --
   at the three window sizes, never "Scene 8" or "Stop All Clips" alone. */
void SurfaceMap_Test::theBoundStopReadsAsStopOnTheMiniAndTheApc64()
{
    struct Row { QString port, profileName, file, name; quint32 stopKey; };
    const QList<Row> rows = {
        { QStringLiteral("APC mini mk2 Control"), QStringLiteral("Akai APC Mini mk2"), QStringLiteral("Akai-APCMini-mk2.qxi"),
          QStringLiteral("apcmini-mk2"), 247 },
        { QStringLiteral("APC64 DAW"), QStringLiteral("Akai APC64"), QStringLiteral("Akai-APC64.qxi"), QStringLiteral("apc64"), 247 },
        // Board Q391: the APC40 mkII's STOP ALL CLIPS is Shift + STOP ALL CLIPS too.
        { QStringLiteral("APC40 mkII"), kApc, QStringLiteral("Akai-APC40-mkII.qxi"), QStringLiteral("apc40-mkii"), kStopAll } };
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    for (const Row &row : rows)
    {
        dropDoc();
        App app;
        app.init();
        Doc *doc = app.doc();
        QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
        dir.setFilter(QDir::Files);
        dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
        doc->ioPluginCache()->load(dir);
        IOPluginStub *stub = stubOf(doc);
        QVERIFY(stub != nullptr);
        stub->m_lineNames.clear();
        SimMidiDevice board(doc, stub, row.port, 0, row.profileName, profile(row.file));
        QVERIFY2(board.plug(), qPrintable(board.lastError()));
        app.show();
        settle();
        QVERIFY(doc->deskRecord()->isLive(DeskRecord::Stop));
        SurfaceMaps maps(doc);
        settle();
        SurfaceMapView *mv = maps.view(0);
        QVERIFY(mv != nullptr);
        const quint32 stopKey = row.stopKey;
        QCOMPARE(mv->role(stopKey), QStringLiteral("stop"));
        QVERIFY2(mv->toolTipFor(stopKey).contains(QStringLiteral("Held with Shift it stops everything")),
                 qPrintable(mv->toolTipFor(stopKey)));
        for (const int window : { 1024, 1440, 1920 })
        {
            const int w = window - 240 - 60;
            mv->resize(w, mv->heightForWidth(w));
            const QImage img = mv->grab().toImage();
            const QString painted = mv->paintedLabel(stopKey);
            const QString where = QStringLiteral("%1 at %2 px: \"%3\"").arg(row.name).arg(window).arg(painted);
            QVERIFY2(painted.contains(QStringLiteral("STOP")), qPrintable(where));
            QVERIFY2(painted.contains(QStringLiteral("Shift")), qPrintable(where));     // the guard words, whole
            QVERIFY2(!mv->elidedLabels().contains(stopKey), qPrintable(where));       // not cut, not under 8 px
            // Words that stand over a small key's edges (the APC40's at 1024) never reach another control.
            const QRectF spilled = mv->spilledRect(stopKey);
            if (row.name == QLatin1String("apc40-mkii") && window == 1024)
                QVERIFY2(!spilled.isEmpty(), qPrintable(where + QStringLiteral(": its words fit on the key, no spill to check")));
            if (!spilled.isEmpty())
                for (const SurfaceLayout::Control &o : mv->layout().controls())
                    if (o.channel != stopKey)
                        QVERIFY2(!spilled.intersects(QRectF(mv->cellRect(o.channel))),
                                 qPrintable(where + QStringLiteral(": its words reach %1").arg(o.face)));
            // The key is the stop colour (read where the words are not: the APC40's key is small).
            const QRect r = mv->cellRect(stopKey);
            QColor px;
            for (const QPoint &at : { QPoint(r.left() + 8, r.top() + 6), QPoint(r.left() + 5, r.center().y()),
                                      QPoint(r.right() - 5, r.center().y()) })
            {
                px = img.pixelColor(at);
                if (qAbs(px.red() - 0xd3) < 12 && qAbs(px.green() - 0x2f) < 12 && qAbs(px.blue() - 0x2f) < 12)
                    break;
            }
            QVERIFY2(qAbs(px.red() - 0xd3) < 12 && qAbs(px.green() - 0x2f) < 12 && qAbs(px.blue() - 0x2f) < 12,
                     qPrintable(where + QStringLiteral(" colour ") + px.name()));
            if (!shots.isEmpty())
            {
                QDir().mkpath(shots);
                QVERIFY(mv->grab().save(QStringLiteral("%1/after-boundstop-%2-%3x%4.png")
                                            .arg(shots, row.name).arg(window).arg(window == 1024 ? 640 : window == 1440 ? 900 : 1080)));
            }
        }
    }
}

void SurfaceMap_Test::theMaizeStopKeySaysItsChord()
{
    dropDoc();
    App app;
    app.init();
    Doc *doc = app.doc();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    IOPluginStub *stub = stubOf(doc);
    QVERIFY(stub != nullptr);
    stub->m_lineNames.clear();
    SimMidiDevice maize(doc, stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, kMaize,
                        profile("MaizeDMX-Playback-Controller.qxi"));
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    app.show();
    settle();
    QVERIFY(doc->deskRecord()->isLive(DeskRecord::Stop));
    SurfaceMaps maps(doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    const quint32 x10 = 157;
    QCOMPARE(mv->role(x10), QStringLiteral("stop"));
    // The chord on the key itself (UX review), as the APC40's Shift+ / STOP: the map's job and the printed label.
    QCOMPARE(mv->jobText(x10), QStringLiteral("X9+STOP"));
    bool printed = false;
    for (const SurfaceKeyLabels::Page &pg : SurfaceKeyLabels::pages(mv))
        for (const SurfaceKeyLabels::Key &key : pg.keys)
            if (key.channel == x10)
            {
                QCOMPARE(key.text, QStringLiteral("X9+STOP"));
                printed = true;
            }
    QVERIFY2(printed, "X10 has no printed label");
    const QString tip = mv->toolTipFor(x10);
    QVERIFY2(tip.contains(QStringLiteral("X10 + X9 stops everything")) && tip.contains(QStringLiteral("Alone it does nothing")),
             qPrintable(tip));
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    for (const int window : { 1024, 1440, 1920 })
    {
        const int w = window - 240 - 60;
        mv->resize(w, mv->heightForWidth(w));
        const QImage img = mv->grab().toImage();
        const QString where = QStringLiteral("maizedmx at %1 px: \"%2\"").arg(window).arg(mv->paintedLabel(x10));
        QVERIFY2(mv->paintedLabel(x10).contains(QStringLiteral("STOP")) && mv->paintedLabel(x10).contains(QStringLiteral("X9")),
                 qPrintable(where));
        QVERIFY2(!mv->elidedLabels().contains(x10), qPrintable(where));
        const QRect r = mv->cellRect(x10);
        const QColor px = img.pixelColor(r.left() + 8, r.top() + 6);
        QVERIFY2(qAbs(px.red() - 0xd3) < 12 && qAbs(px.green() - 0x2f) < 12 && qAbs(px.blue() - 0x2f) < 12,
                 qPrintable(where + QStringLiteral(" colour ") + px.name()));
        if (!shots.isEmpty())
        {
            QDir().mkpath(shots);
            QVERIFY(mv->grab().save(QStringLiteral("%1/after-boundstop-maizedmx-%2x%3.png")
                                        .arg(shots).arg(window).arg(window == 1024 ? 640 : window == 1440 ? 900 : 1080)));
        }
    }
}

void SurfaceMap_Test::aFooterClickNeverGoesLive()
{
    dropDoc();
    App app;
    app.init();
    Doc *doc = app.doc();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    IOPluginStub *stub = stubOf(doc);
    QVERIFY(stub != nullptr);
    stub->m_lineNames.clear();
    SimMidiDevice fp(doc, stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"),
                     profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    app.resize(1440, 900);
    app.show();
    settle();
    QCOMPARE(doc->mode(), Doc::Design);
    // (The footer has no Design/Operate chip: nothing there to click into Operate.)
    // A board's chip does not take the show live either (it opens a map).
    QVERIFY(app.m_statusSurfaceChips->chip() != nullptr);
    app.m_statusSurfaceChips->chip()->click();
    settle();
    QCOMPARE(doc->mode(), Doc::Design);
}

void SurfaceMap_Test::aSurfaceChipReadsAsABoard()
{
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"),
                     profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    SurfaceChips chips(m_doc);
    settle();
    QToolButton *chip = chips.chip();
    QVERIFY(chip != nullptr);
    QVERIFY2(!chip->icon().isNull(), "no controller glyph on the chip");
    QCOMPARE(chip->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);
    QCOMPARE(chip->text(), QStringLiteral("FaderPort"));
    QVERIFY(chip->toolTip().contains("Click for the map"));
}

void SurfaceMap_Test::aChipOpensOnlyItsBoard()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 1, QStringLiteral("PreSonus FaderPort 2"),
                     profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    SurfaceMaps maps(m_doc);
    maps.show();
    settle();
    // Connections lists every board.
    QVERIFY(maps.isBoardShown(0) && maps.isBoardShown(1));
    maps.showOnly(1);
    settle();
    QVERIFY2(!maps.isBoardShown(0), "another board's map is stacked above");
    QVERIFY(maps.isBoardShown(1));
    QPushButton *all = maps.findChild<QPushButton *>(QStringLiteral("surfaceMapAllBoards1"));
    QVERIFY(all != nullptr && !all->isHidden());
    all->click();
    QVERIFY(maps.isBoardShown(0) && maps.isBoardShown(1));
    // Leaving the page ends it.
    maps.showOnly(0);
    QVERIFY(!maps.isBoardShown(1));
    maps.hide();
    settle();
    QVERIFY(maps.isBoardShown(0) && maps.isBoardShown(1));
}

void SurfaceMap_Test::theFaderPortMapSaysTheShiftCombosAndHasItsOptions()
{
    SimMidiDevice fp(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"),
                     profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(fp.plug(), qPrintable(fp.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    const quint32 kStopKey = 221, kPlayKey = 222, kShiftKey = 198;
    QCOMPARE(mv->jobText(kStopKey), QStringLiteral("Shift+STOP"));
    QVERIFY(mv->toolTipFor(kStopKey).contains("Shift"));
    QCOMPARE(mv->jobText(kPlayKey), QStringLiteral("GO"));
    QVERIFY2(mv->toolTipFor(kPlayKey).contains("After a stop, Shift+PLAY releases it"), qPrintable(mv->toolTipFor(kPlayKey)));
    QCOMPARE(mv->jobText(kShiftKey), QStringLiteral("Shift"));
    // Every control has its words: a job, or free.
    for (const SurfaceLayout::Control &c : mv->layout().controls())
        QVERIFY2(!mv->toolTipFor(c.channel).isEmpty(), qPrintable(c.face));

    // The options, in the map's header.
    QCheckBox *stop = maps.findChild<QCheckBox *>(QStringLiteral("surfaceMapShiftStop0"));
    QCheckBox *rel = maps.findChild<QCheckBox *>(QStringLiteral("surfaceMapShiftRelease0"));
    QPushButton *setUp = maps.findChild<QPushButton *>(QStringLiteral("surfaceMapOptSetUp0"));
    QVERIFY(stop != nullptr && rel != nullptr && setUp != nullptr);
    QCOMPARE(stop->text(), QStringLiteral("Stop needs Shift"));
    QCOMPARE(rel->text(), QStringLiteral("Releasing a stop needs Shift"));
    QVERIFY(stop->isChecked() && rel->isChecked());
    // Every board has a lamp test and its Board Log (2026-11-27; the PMJ alone had one).
    QVERIFY(maps.findChild<QPushButton *>(QStringLiteral("surfaceMapOptLampTest0")) != nullptr);
    QVERIFY(maps.findChild<QPushButton *>(QStringLiteral("surfaceMapOptBoardLog0")) != nullptr);
    QSignalSpy setUpAsked(&maps, &SurfaceMaps::controllerSetupRequested);
    setUp->click();
    QCOMPARE(setUpAsked.count(), 1);
    // Board Q392: read here, set in Connections ▸ Devices (one place); the map follows.
    QVERIFY2(!stop->isEnabled(), "the map's Stop needs Shift is a second place to set it");
    QVERIFY(stop->toolTip().contains(QStringLiteral("Connections ▸ Devices")));
    m_doc->controlMap()->setShiftGuardStop(QStringLiteral("PreSonus FaderPort 2"), ControlMap::GuardOff);
    settle();
    QVERIFY(!stop->isChecked());
    QVERIFY(!m_doc->deskRecord()->shiftGuardsStop(0));
    QCOMPARE(mv->jobText(kStopKey), QStringLiteral("STOP"));
    // A board with no Shift key has no such boxes (the APC).
}

/* Board Q392: "Stop needs Shift" is set per board in Connections ▸
   Devices, on that board's universe: off on the APC64 leaves the APC40
   guarded; a two-key board shows its chord, not a box to untick; a board
   with no Shift key shows nothing. */
void SurfaceMap_Test::stopNeedsShiftIsEachBoardsOwnInConnections()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice apc64(m_doc, m_stub, QStringLiteral("APC64 DAW"), 1, QStringLiteral("Akai APC64"), profile("Akai-APC64.qxi"));
    QVERIFY2(apc64.plug(), qPrintable(apc64.lastError()));
    SimMidiDevice pmj(m_doc, m_stub, QStringLiteral("OpenDeck | PMJ_BLACK_1"), 2, QStringLiteral("PMJ Black 1"),
                      profile("PMJ-Black-1.qxi"));
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    DeskRecord *desk = m_doc->deskRecord();
    QVERIFY(desk->shiftGuardsStop(0) && desk->shiftGuardsStop(1));

    QWidget host;
    QVBoxLayout *lay = new QVBoxLayout(&host);
    ConnectionEditor *pane = ConnectionEditor::createPane(m_doc, &host);
    lay->addWidget(pane);
    host.resize(520, 900);
    host.show();
    QCheckBox *box = pane->findChild<QCheckBox *>(QStringLiteral("connStopNeedsShift"));
    QVERIFY(box != nullptr);

    // The APC64's universe: its own box, on by default; off there, the APC40 still guarded.
    pane->setUniverse(1);
    settle();
    QVERIFY(box->isVisible() && box->isEnabled());
    QCOMPARE(box->text(), QStringLiteral("Stop needs Shift"));
    QVERIFY(box->isChecked());
    box->click();
    settle();
    QVERIFY(!box->isChecked());
    QVERIFY2(!desk->shiftGuardsStop(1), "the APC64's STOP still needs Shift");
    QVERIFY2(desk->shiftGuardsStop(0), "turning the APC64's off took the APC40's too");
    QCOMPARE(m_doc->controlMap()->shiftGuardStopSetting(QStringLiteral("Akai APC64")), int(ControlMap::GuardOff));
    QCOMPARE(m_doc->controlMap()->shiftGuardStopSetting(kApc), int(ControlMap::GuardAuto));
    if (!qEnvironmentVariableIsEmpty("QLC_SHOT_DIR"))
    {
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        QDir().mkpath(dir);
        host.grab().save(dir + QStringLiteral("/stop-needs-shift-apc64-off.png"));
    }

    // The APC40's universe: its box says its own, on.
    pane->setUniverse(0);
    settle();
    QVERIFY(box->isVisible() && box->isChecked());

    // The PMJ: two keys, always; nothing to take off.
    pane->setUniverse(2);
    settle();
    QVERIFY(box->isVisible());
    QVERIFY(!box->isEnabled() && box->isChecked());
    QVERIFY2(box->text().contains(QStringLiteral("Seq + O")), qPrintable(box->text()));
    if (!qEnvironmentVariableIsEmpty("QLC_SHOT_DIR"))
        host.grab().save(qEnvironmentVariable("QLC_SHOT_DIR") + QStringLiteral("/stop-needs-shift-pmj-chord.png"));

    // A universe with no board: no box.
    pane->setUniverse(3);
    settle();
    QVERIFY(!box->isVisible());
}

/* Board Q392: going into Operate, the board whose own default guards its
   STOP but whose setting is off says so in the footer, by name and where
   to turn it on, and its chip blinks; a guarded board says nothing. Operate
   is not held up. */
void SurfaceMap_Test::operateWarnsOfAStopThatIsOneKey()
{
    dropDoc();
    App app;
    app.init();
    Doc *doc = app.doc();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    IOPluginStub *stub = stubOf(doc);
    QVERIFY(stub != nullptr);
    stub->m_lineNames.clear();
    SimMidiDevice apc(doc, stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice apc64(doc, stub, QStringLiteral("APC64 DAW"), 1, QStringLiteral("Akai APC64"), profile("Akai-APC64.qxi"));
    QVERIFY2(apc64.plug(), qPrintable(apc64.lastError()));
    app.resize(1440, 900);
    app.show();
    settle();
    SurfaceChips *chips = app.m_statusSurfaceChips;
    QVERIFY(chips != nullptr);
    const QString warn = QStringLiteral("APC64: STOP is one key. Connections ▸ Devices ▸ APC64 ▸ Stop needs Shift");

    // Every board guarded: Operate says nothing of a stop.
    doc->setMode(Doc::Operate);
    settle();
    QVERIFY(doc->mode() == Doc::Operate);
    QVERIFY2(!app.statusBar()->currentMessage().contains(QStringLiteral("STOP is one key")),
             qPrintable(app.statusBar()->currentMessage()));
    QVERIFY(!chips->warnsStop(0) && !chips->warnsStop(1));
    doc->setMode(Doc::Design);
    settle();

    // The APC64's off: it, and only it.
    doc->controlMap()->setShiftGuardStop(QStringLiteral("Akai APC64"), ControlMap::GuardOff);
    doc->setMode(Doc::Operate);
    settle();
    QVERIFY2(doc->mode() == Doc::Operate, "the warning held Operate up");
    QVERIFY2(app.statusBar()->currentMessage().contains(warn), qPrintable(app.statusBar()->currentMessage()));
    QVERIFY2(!app.statusBar()->currentMessage().contains(QStringLiteral("APC40")),
             qPrintable(app.statusBar()->currentMessage()));
    QVERIFY(chips->warnsStop(1));
    QVERIFY(!chips->warnsStop(0));
    QToolButton *chip64 = chips->chip();
    QVERIFY(chip64 != nullptr && chip64->isVisible());
    // The one chip: red with the sign (never colour alone), and its hover says why.
    QCOMPARE(chips->state(), SurfaceChips::Missing);
    QVERIFY2(chip64->text().startsWith(SurfaceChips::warningGlyph()), qPrintable(chip64->text()));
    QVERIFY2(chips->hoverText().contains(QStringLiteral("STOP is one key")), qPrintable(chips->hoverText()));
    if (!qEnvironmentVariableIsEmpty("QLC_SHOT_DIR"))
    {
        const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
        QDir().mkpath(shots);
        app.statusBar()->grab().save(shots + QStringLiteral("/operate-warns-apc64-stop-footer.png"));
        app.grab().save(shots + QStringLiteral("/operate-warns-apc64-stop-1440x900.png"));
    }
    // It blinks, then goes: the chip is its own again.
    QTRY_VERIFY_WITH_TIMEOUT(!chips->warnsStop(1), SurfaceChips::kStopWarnMs + 3000);
    QTRY_COMPARE_WITH_TIMEOUT(chips->state(), SurfaceChips::Normal, 2000);
    QVERIFY(!chips->chip()->text().startsWith(SurfaceChips::warningGlyph()));
    doc->setMode(Doc::Design);
    settle();
}

void SurfaceMap_Test::theMaizeLedsAreLightsNotKnobs()
{
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, kMaize,
                        profile("MaizeDMX-Playback-Controller.qxi"));
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    const quint32 kLed1 = 173, kX7 = 171, kX9 = 172;
    const SurfaceLayout::Control &led = mv->layout().controls().at(mv->layout().indexOf(kLed1));
    QCOMPARE(led.kind, SurfaceLayout::Indicator);
    QVERIFY(!led.turns());
    QVERIFY2(mv->toolTipFor(kLed1).contains(QStringLiteral("A light on the board: not a knob or a button.")),
             qPrintable(mv->toolTipFor(kLed1)));
    // The page keys say their page; the one on is the Colour page.
    QVERIFY2(mv->toolTipFor(kX9).contains(QStringLiteral("Move")), qPrintable(mv->toolTipFor(kX9)));
    QVERIFY2(mv->toolTipFor(kX7).contains(QStringLiteral("Colour")), qPrintable(mv->toolTipFor(kX7)));
    // Lit as last sent.
    QVERIFY(m_doc->inputOutputMap()->sendFeedBack(0, kLed1, 255, QVariant()));
    settle();
    QVERIFY(mv->lamp(kLed1) > 0);
}

void SurfaceMap_Test::theApcMiniMk2IsDrawnAndAnOlderCopyIsSaid()
{
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), 0, QStringLiteral("Akai APC Mini mk2"),
                       profile("Akai-APCMini-mk2.qxi"));
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    SurfaceChips chips(m_doc);
    ControlSurfacesPanel hub(m_doc);
    settle();
    QCOMPARE(chips.universes(), QList<quint32>({ 0 }));
    QCOMPARE(chips.chip()->text(), QStringLiteral("APC mini"));
    QVERIFY2(chips.hoverText().contains(QStringLiteral("Colour")), qPrintable(chips.hoverText()));
    SurfaceMapView *mv = hub.surfaceMaps()->view(0);
    QVERIFY(mv != nullptr);
    QCOMPARE(mv->layout().roleOn(240), QStringLiteral("go"));
    QCOMPARE(mv->layout().roleOn(56), QStringLiteral("gm"));
    QVERIFY2(!hub.status(QStringLiteral("setup")).contains(QStringLiteral("older")), "no older copy yet");

    // A copy of the APC40 mkII profile without its track-channel knobs, in the user's folder.
    QFile built(profile("Akai-APC40-mkII.qxi"));
    QVERIFY(built.open(QIODevice::ReadOnly));
    QString text = QString::fromUtf8(built.readAll());
    text.remove(QRegularExpression(QStringLiteral("<Channel Number=\"4117\">.*?</Channel>\\r?\\n"),
                                   QRegularExpression::DotMatchesEverythingOption));
    QTemporaryDir user;
    QVERIFY(user.isValid());
    QFile out(user.filePath(QStringLiteral("Akai-APC40-mkII.qxi")));
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(text.toUtf8());
    out.close();
    QDir ud(user.path());
    ud.setFilter(QDir::Files);
    ud.setNameFilters(QStringList() << QStringLiteral("*.qxi"));
    QDir sd(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles"));
    sd.setFilter(QDir::Files);
    sd.setNameFilters(QStringList() << QStringLiteral("*.qxi"));
    m_doc->inputOutputMap()->loadProfiles(ud);
    m_doc->inputOutputMap()->loadProfiles(sd);
    // A board the show doesn't have is nobody's business here ...
    hub.refresh();
    QVERIFY(!hub.status(QStringLiteral("setup")).contains(QStringLiteral("APC40")));
    // ... patched, it is said.
    const quint32 u = m_doc->inputOutputMap()->universesCount() - 1;
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(u, m_stub->name(), QString(), 0, QStringLiteral("Akai APC40 mkII")));
    hub.refresh();
    const QString say = hub.status(QStringLiteral("setup"));
    QVERIFY2(say.contains(QStringLiteral("Your copy of the Akai APC40 mkII profile"))
                 && say.contains(QStringLiteral("older than the one built in")), qPrintable(say));
}

void SurfaceMap_Test::eachBoardIsDrawnLikeTheRealOne()
{
    // The PMJ Black 1: Master, Go and Back are on the left, under a 3 x 4 grid of keys.
    const SurfaceLayout pmj = SurfaceLayout::forProfile(kPmj);
    QVERIFY(pmj.isValid());
    const quint32 gm = 32768, go = 32896, back = 32907, strip1 = 32769;
    QVERIFY(ctl(pmj, gm).rect.right() <= ctl(pmj, strip1).rect.left());
    QVERIFY(ctl(pmj, go).rect.right() <= ctl(pmj, strip1).rect.left());
    QVERIFY(ctl(pmj, back).rect.right() <= ctl(pmj, strip1).rect.left());
    // GO is the bottom-left key, Back the one over it (bench, build 5368).
    QVERIFY(ctl(pmj, back).rect.bottom() <= ctl(pmj, go).rect.top());
    const QList<quint32> grid = { 32946, 32947, 32948, 32949, 32931, 32944, 32945, 32919, 32920, 32918, 32932, 32933 };
    QSet<int> xs, ys;
    double gridBottom = 0;
    for (quint32 ch : grid)
    {
        xs << qRound(ctl(pmj, ch).rect.x() * 100);
        ys << qRound(ctl(pmj, ch).rect.y() * 100);
        gridBottom = qMax(gridBottom, ctl(pmj, ch).rect.bottom());
        QVERIFY2(ctl(pmj, ch).rect.right() <= ctl(pmj, strip1).rect.left(), "a grid key right of the strips");
    }
    // The key block reads as the photographed board, row by row, left to right:
    //   Groups Looks Macros / Favs Seq Effects / Fix Cont < > / O Pre Page Next Page
    const QList<QList<quint32>> photo = { { 32947, 32948, 32949 }, { 32944, 32945, 32946 },
                                          { 32931, 32932, 32933 }, { 32918, 32919, 32920 } };
    for (int r = 0; r < photo.size(); ++r)
    {
        for (int c = 0; c < 3; ++c)
        {
            const quint32 ch = photo[r][c];
            if (c > 0)
            {
                QVERIFY2(ctl(pmj, ch).rect.left() > ctl(pmj, photo[r][c - 1]).rect.left(),
                         qPrintable(QStringLiteral("key %1 is right of key %2").arg(ch).arg(photo[r][c - 1])));
                QCOMPARE(qRound(ctl(pmj, ch).rect.top() * 100), qRound(ctl(pmj, photo[r][0]).rect.top() * 100));
            }
            if (r > 0)
                QVERIFY2(ctl(pmj, ch).rect.top() > ctl(pmj, photo[r - 1][c]).rect.top(),
                         qPrintable(QStringLiteral("key %1 is under key %2").arg(ch).arg(photo[r - 1][c])));
        }
    }
    QCOMPARE(ctl(pmj, 32945).face, QStringLiteral("Seq"));
    QCOMPARE(ctl(pmj, 32944).face, QStringLiteral("Favs"));
    QCOMPARE(ctl(pmj, 32932).face, QStringLiteral("<"));
    QCOMPARE(ctl(pmj, 32933).face, QStringLiteral(">"));
    QCOMPARE(xs.size(), 3);
    QCOMPARE(ys.size(), 4);
    QVERIFY(ctl(pmj, gm).rect.top() >= gridBottom);
    QVERIFY(ctl(pmj, go).rect.top() >= gridBottom);
    // Ten faders of one length, four round encoders above them, the two rows of keys under them.
    for (int i = 0; i < 10; ++i)
    {
        const SurfaceLayout::Control &f = ctl(pmj, quint32(32769 + i));
        QVERIFY(f.isFader());
        QCOMPARE(f.rect.height(), ctl(pmj, strip1).rect.height());
        QVERIFY(ctl(pmj, quint32(32921 + i)).rect.bottom() <= f.rect.top());         // Load above
        QVERIFY(ctl(pmj, quint32(32908 + i)).rect.top() >= f.rect.bottom());         // Up below
        QVERIFY(ctl(pmj, quint32(32897 + i)).rect.top() >= ctl(pmj, quint32(32908 + i)).rect.bottom());
    }
    for (quint32 ch = 32779; ch <= 32782; ++ch)
    {
        QCOMPARE(ctl(pmj, ch).shape, SurfaceLayout::Round);
        QVERIFY(ctl(pmj, ch).turns());
        QVERIFY(ctl(pmj, ch).rect.bottom() <= ctl(pmj, 32921).rect.top());
    }
    QCOMPARE(ctl(pmj, back).rect.top(), ctl(pmj, 32908).rect.top());        // on the rows of the keys: Back on Up,
    QCOMPARE(ctl(pmj, go).rect.top(), ctl(pmj, 32897).rect.top());          // GO on Down

    // The FaderPort 2: one long fader; its knob is round and hears its push too; Play the biggest cap.
    const SurfaceLayout fp = SurfaceLayout::forProfile(QStringLiteral("PreSonus FaderPort 2"));
    QVERIFY(ctl(fp, 513).rect.height() > ctl(fp, 513).rect.width() * 5);
    QCOMPARE(ctl(fp, 16).shape, SurfaceLayout::Round);
    QCOMPARE(fp.indexOf(160), fp.indexOf(16));
    QCOMPARE(ctl(fp, 222).shape, SurfaceLayout::Round);
    QVERIFY(ctl(fp, 222).rect.width() > ctl(fp, 221).rect.width());
    QVERIFY(ctl(fp, 513).rect.right() < ctl(fp, 144).rect.left());         // the fader on the left

    // The APC40 mkII: the clip grid 8 x 5 of wide pads, eight track and eight device knobs.
    const SurfaceLayout apc = SurfaceLayout::forProfile(kApc);
    QSet<int> cols, rows;
    for (quint32 ch = 128; ch <= 167; ++ch)
    {
        const SurfaceLayout::Control &c = ctl(apc, ch);
        QCOMPARE(c.kind, SurfaceLayout::Pad);
        QVERIFY2(c.rect.width() > c.rect.height() * 2, "a clip pad is wide");
        cols << qRound(c.rect.x() * 100);
        rows << qRound(c.rect.y() * 100);
    }
    QCOMPARE(cols.size(), 8);
    QCOMPARE(rows.size(), 5);
    int knobs = 0;
    for (const SurfaceLayout::Control &c : apc.controls())
        if (c.turns())
        {
            ++knobs;
            QCOMPARE(c.shape, SurfaceLayout::Round);
            QCOMPARE(c.rect.width(), c.rect.height());
        }
    QCOMPARE(knobs, 18);        // 8 track, 8 device, tempo, cue level
    QVERIFY(ctl(apc, 7).rect.height() > ctl(apc, 7).rect.width() * 2.5);
    QVERIFY(ctl(apc, 15).kind == SurfaceLayout::CrossFader);

    // The APC64: 8 x 8 square pads, the touch strips 1-4 left and 5-8 right of them.
    const SurfaceLayout a64 = SurfaceLayout::forProfile(QStringLiteral("Akai APC64"));
    int pads = 0;
    double padLeft = 1e9, padRight = 0;
    for (const SurfaceLayout::Control &c : a64.controls())
        if (c.kind == SurfaceLayout::Pad)
        {
            ++pads;
            QVERIFY(qAbs(c.rect.width() - c.rect.height()) < 0.12);
            padLeft = qMin(padLeft, c.rect.left());
            padRight = qMax(padRight, c.rect.right());
        }
    QCOMPARE(pads, 64);
    for (quint32 ch : { 513u, 4609u, 8705u, 12801u })
        QVERIFY(ctl(a64, ch).rect.right() <= padLeft);
    for (quint32 ch : { 16897u, 20993u, 25089u, 29185u })
        QVERIFY(ctl(a64, ch).rect.left() >= padRight);
    QCOMPARE(ctl(a64, 90).shape, SurfaceLayout::Round);

    // A few printed groups on each, outlined by the app.
    for (const SurfaceLayout &l : { pmj, fp, apc, a64 })
        QVERIFY(l.sections().size() >= 2);

    /* The LPD8s: Pads 1-4 along the bottom, 5-8 above them, left to right;
       K1-K4 on top and K5-K8 below, round, right of every pad. */
    for (const QString &name : { QStringLiteral("Akai LPD8"), QStringLiteral("Akai LPD8 mk2") })
    {
        const SurfaceLayout lpd = SurfaceLayout::forProfile(name);
        QVERIFY2(lpd.isValid(), qPrintable(name));
        const quint32 pad1 = name.endsWith(QLatin1String("mk2")) ? ((9u << 12) | 164u) : 164u;
        const quint32 k1 = name.endsWith(QLatin1String("mk2")) ? 70u : 0u;
        qreal padRight = 0;
        for (quint32 i = 0; i < 8; ++i)
        {
            const QRectF p = ctl(lpd, pad1 + i).rect;
            QCOMPARE(ctl(lpd, pad1 + i).kind, SurfaceLayout::Pad);
            padRight = qMax(padRight, p.right());
            if (i % 4 != 0)
                QVERIFY(ctl(lpd, pad1 + i - 1).rect.right() <= p.left());
            if (i < 4)
                QVERIFY(ctl(lpd, pad1 + i + 4).rect.bottom() <= p.top());     // Pad 5 above Pad 1
        }
        for (quint32 i = 0; i < 8; ++i)
        {
            const SurfaceLayout::Control k = ctl(lpd, k1 + i);
            QCOMPARE(k.kind, SurfaceLayout::Knob);
            QCOMPARE(k.shape, SurfaceLayout::Round);
            QVERIFY(k.rect.left() >= padRight);
            if (i < 4)
                QVERIFY(k.rect.bottom() <= ctl(lpd, k1 + i + 4).rect.top());   // K1 above K5
        }
        // Shift is Pad 1, guarding the stop on Pad 8, said in pad words.
        QCOMPARE(lpd.shiftChannel(), pad1);
        QCOMPARE(lpd.roleChannel(QStringLiteral("stop")), pad1 + 7);
        QCOMPARE(lpd.guardedStopWords(), QStringLiteral("Pad 1 + Pad 8"));
        QVERIFY(lpd.sections().size() >= 2);
    }
}

void SurfaceMap_Test::theControlTableAndTheDrawingSelectEachOther()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, quint32(kClip11), ControlMap::function(scene(m_doc, QStringLiteral("Warm wash"))->id()), ControlMap::Toggle });
    SurfaceMaps maps(m_doc);
    maps.resize(1200, 900);
    maps.show();
    settle();
    SurfaceMapView *mv = maps.view(0);
    SurfaceControlTable *t = maps.table(0);
    QVERIFY(mv != nullptr && t != nullptr);
    QCOMPARE(SurfaceControlTable::columns(),
             QStringList({ QStringLiteral("Control"), QStringLiteral("Page"), QStringLiteral("Job"),
                           QStringLiteral("Lamp"), QStringLiteral("Picks up"), QStringLiteral("Kept") }));
    QCOMPARE(t->table()->columnCount(), 6);
    QCOMPARE(t->table()->rowCount(), int(mv->layout().controls().size()));
    // A row says the control, its job and where a fader picks up.
    const int row = t->rowOfChannel(kClip11);
    QVERIFY(row >= 0);
    QCOMPARE(t->text(row, 0), QStringLiteral("Clip 1-1"));
    QVERIFY2(t->text(row, 2).contains(QStringLiteral("Warm wash")), qPrintable(t->text(row, 2)));
    QCOMPARE(t->text(t->rowOfChannel(kMasterFader), 4), QStringLiteral("Yes"));   // the Grand Master picks up
    QCOMPARE(t->text(t->rowOfChannel(kClip12), 2), QStringLiteral("Free"));

    // Filter: only what matches, anywhere in the row.
    const int all = t->visibleRows();
    t->filterBox()->setText(QStringLiteral("Warm"));
    settle();
    QCOMPARE(t->visibleRows(), 1);
    t->filterBox()->setText(QStringLiteral("clip 1-"));
    QCOMPARE(t->visibleRows(), 8);
    t->filterBox()->clear();
    QCOMPARE(t->visibleRows(), all);

    // Sort by the Control column, numbers as numbers ("Clip 1-2" before "Clip 1-10").
    t->table()->sortByColumn(0, Qt::DescendingOrder);
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);     // as the table's own sort
    for (int r = 1; r < t->table()->rowCount(); ++r)
        QVERIFY2(collator.compare(t->text(r - 1, 0), t->text(r, 0)) >= 0, qPrintable(t->text(r, 0)));
    t->table()->sortByColumn(2, Qt::AscendingOrder);
    QVERIFY(t->table()->horizontalHeader()->sortIndicatorSection() == 2);

    // A row selected is the control selected on the drawing, and back.
    QSignalSpy sel(mv, &SurfaceMapView::selectionChanged);
    t->table()->selectRow(t->rowOfChannel(kClip12));
    settle();
    QCOMPARE(mv->selected(), qint64(kClip12));
    QCOMPARE(sel.count(), 1);
    QTest::mouseClick(mv, Qt::LeftButton, Qt::NoModifier, mv->cellRect(kClip11).center());
    settle();
    QCOMPARE(mv->selected(), qint64(kClip11));
    QCOMPARE(t->table()->selectedItems().first()->data(Qt::UserRole).toUInt(), kClip11);
    QCOMPARE(t->text(t->table()->currentRow(), 0), QStringLiteral("Clip 1-1"));
    // Still selected after the jobs are read again (a sorted table is rebuilt).
    mv->refresh();
    settle();
    QCOMPARE(t->table()->selectedItems().first()->data(Qt::UserRole).toUInt(), kClip11);
    while (QWidget *pop = QApplication::activePopupWidget())
        pop->close();
}

void SurfaceMap_Test::aClickGivesAControlAJob()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    QVERIFY(desk->isLive(DeskRecord::Go));
    const quint32 tap = 227, nudge = 228, knob1 = 48, fader2 = 4103;

    auto keys = [&maps](quint32 ch) {
        QStringList k;
        for (const SurfaceMaps::Job &j : maps.jobsFor(0, ch))
            k << j.key;
        return k;
    };
    // By kind: a key has the desk's jobs and the pages; a fader the Grand Master; a knob the page's.
    const QStringList keyJobs = keys(tap);
    for (const char *k : { "go", "back", "stop", "page-prev", "page-next", "page:0", "other", "none" })
        QVERIFY2(keyJobs.contains(QLatin1String(k)), k);
    QVERIFY(!keyJobs.contains(QStringLiteral("gm")));
    // A fader: the Grand Master first, then the fader jobs (Q355), never a key's.
    const QStringList faderJobs = keys(fader2);
    QCOMPARE(faderJobs.first(), QStringLiteral("gm"));
    QVERIFY(faderJobs.contains(QStringLiteral("size")));
    QVERIFY(!faderJobs.contains(QStringLiteral("go")));
    QCOMPARE(faderJobs.mid(faderJobs.size() - 2), QStringList({ QStringLiteral("other"), QStringLiteral("none") }));
    // A knob: the Grand Master (Q368: a slider or a knob), else the page's.
    QCOMPARE(keys(knob1), QStringList({ QStringLiteral("gm"), QStringLiteral("other"), QStringLiteral("none") }));
    // The jobs now are ticked: PLAY is GO.
    bool playIsGo = false;
    for (const SurfaceMaps::Job &j : maps.jobsFor(0, kPlay))
        playIsGo = playIsGo || (j.key == QLatin1String("go") && j.checked);
    QVERIFY(playIsGo);
    QMenu *menu = maps.jobMenu(0, tap);
    QVERIFY(menu != nullptr);
    QStringList texts;
    for (QAction *a : menu->actions())
        texts << a->text();
    QVERIFY2(texts.contains(QStringLiteral("GO")), qPrintable(texts.join('|')));
    QVERIFY(texts.contains(QStringLiteral("Other… (Assign to Control)")));
    QVERIFY(texts.contains(QStringLiteral("No job")));
    delete menu;

    // GO moves to Tap Tempo, PLAY lets go of it; Undo puts it back.
    QVERIFY(maps.applyJob(0, tap, QStringLiteral("go")));
    QCOMPARE(desk->binding(DeskRecord::Go).channel, tap);
    QCOMPARE(maps.view(0)->role(tap), QStringLiteral("go"));
    QCOMPARE(maps.view(0)->jobText(tap), QStringLiteral("GO"));
    QVERIFY(maps.view(0)->role(kPlay).isEmpty());
    QVERIFY(!maps.undoText().isEmpty());
    QVERIFY(maps.undoLast());
    QCOMPARE(desk->binding(DeskRecord::Go).channel, kPlay);
    QVERIFY(maps.undoText().isEmpty());

    // The Grand Master takes a fader, not a key.
    QString why;
    QVERIFY(!maps.applyJob(0, tap, QStringLiteral("gm"), &why));
    QVERIFY2(!why.isEmpty(), "no reason given");
    QVERIFY(maps.applyJob(0, fader2, QStringLiteral("gm")));
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, fader2);
    QVERIFY(maps.undoLast());
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, kMasterFader);

    // No job: what the control had is gone; Undo gives it back.
    QVERIFY(maps.applyJob(0, kPlay, QStringLiteral("none")));
    QVERIFY(!desk->binding(DeskRecord::Go).isSet());
    QVERIFY(maps.view(0)->role(kPlay).isEmpty());
    QVERIFY(maps.undoLast());
    QCOMPARE(desk->binding(DeskRecord::Go).channel, kPlay);

    // A desk control is not a page key until it is let go.
    QVERIFY(!maps.applyJob(0, kPlay, QStringLiteral("page-next"), &why));
    QVERIFY2(why.contains(QStringLiteral("No job")), qPrintable(why));
    QVERIFY(pages->keyJob(0, kPlay).isEmpty());

    // In Operate, with a PIN, a job asks for it; a wrong one changes nothing.
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("1234")));
    m_doc->setMode(Doc::Operate);
    SurfaceMaps::setPinAsker(&pinAsker);
    g_pinAsked = 0;
    g_pinAnswer = false;
    QVERIFY(!maps.applyJob(0, tap, QStringLiteral("go"), &why));
    QCOMPARE(g_pinAsked, 1);
    QCOMPARE(desk->binding(DeskRecord::Go).channel, kPlay);
    g_pinAnswer = true;
    QVERIFY(maps.applyJob(0, tap, QStringLiteral("go")));
    QCOMPARE(g_pinAsked, 2);
    QCOMPARE(desk->binding(DeskRecord::Go).channel, tap);
    QVERIFY(desk->isLocked());      // one PIN, one change
    // In Design the show's PIN is not asked.
    m_doc->setMode(Doc::Design);
    g_pinAsked = 0;
    QVERIFY(maps.applyJob(0, nudge, QStringLiteral("back")));
    QCOMPARE(g_pinAsked, 0);
    SurfaceMaps::setPinAsker(nullptr);
    while (QWidget *pop = QApplication::activePopupWidget())
        pop->close();
}

void SurfaceMap_Test::pagesHaveKeysTheMapChooses()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SurfaceMaps maps(m_doc);
    SurfaceChips chips(m_doc);
    chips.show();
    settle();
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    const quint32 tap = 227, nudge = 228;
    const int count = int(pages->pageSet(0).pages().size());
    QVERIFY(count >= 2);
    QCOMPARE(pages->page(0), 0);

    // Page ▶ and ◀ on two keys the board's set did not use.
    QVERIFY(maps.applyJob(0, tap, QStringLiteral("page-next")));
    QVERIFY(maps.applyJob(0, nudge, QStringLiteral("page-prev")));
    QCOMPARE(pages->stepKey(0, 1), tap);
    QCOMPARE(pages->stepKey(0, -1), nudge);
    QCOMPARE(maps.view(0)->jobText(tap), QStringLiteral("Next page"));
    QCOMPARE(maps.view(0)->jobText(nudge), QStringLiteral("Previous page"));
    QCOMPARE(maps.view(0)->group(tap), SurfaceMapView::Page);
    // Lit while there is a page that way.
    uchar sent = 0;
    QVERIFY(m_doc->inputOutputMap()->lastFeedback(0, tap, &sent));
    QVERIFY(sent > 0);
    // They step the pages, round.
    QVERIFY(apc.tap(QStringLiteral("#%1").arg(tap)));
    settle();
    QCOMPARE(pages->page(0), 1);
    QVERIFY(apc.tap(QStringLiteral("#%1").arg(nudge)));
    settle();
    QCOMPARE(pages->page(0), 0);
    QVERIFY(apc.tap(QStringLiteral("#%1").arg(nudge)));
    settle();
    QCOMPARE(pages->page(0), count - 1);

    // A key of its own for a page.
    QVERIFY(maps.applyJob(0, 229, QStringLiteral("page:0")));
    QCOMPARE(pages->pageKey(0, 0), 229u);
    QVERIFY(apc.tap(QStringLiteral("#229")));
    settle();
    QCOMPARE(pages->page(0), 0);
    // A key has one job: Next page moved off Tap Tempo onto it.
    QVERIFY(maps.applyJob(0, 229, QStringLiteral("page-next")));
    QCOMPARE(pages->pageKey(0, 0), 0xFFFFFFFFu);
    QCOMPARE(pages->stepKey(0, 1), 229u);
    QVERIFY(maps.applyJob(0, 229, QStringLiteral("none")));
    QCOMPARE(pages->stepKey(0, 1), 0xFFFFFFFFu);
    QVERIFY(maps.undoLast());
    QCOMPARE(pages->stepKey(0, 1), 229u);

    // Kept for this computer: another read of the boards finds the same keys.
    pages->rescan();
    QCOMPARE(pages->stepKey(0, -1), nudge);

    // The chip says the page, in Operate too, and its page name picks one.
    QVERIFY2(chips.hoverText().contains(pages->pageName(0)), qPrintable(chips.hoverText()));
    m_doc->setMode(Doc::Operate);
    settle();
    QVERIFY(chips.hoverText().contains(pages->pageName(0)));
    m_doc->setMode(Doc::Design);
    settle();
    // A page change lights the chip for a moment, and the text is the new page (no lamps, no screen needed).
    pages->setPage(0, 1);
    settle();
    QVERIFY(chips.isFlashing(0));
    QVERIFY(chips.hoverText().contains(pages->pageName(0)));
    QVERIFY(chips.chip()->styleSheet().contains(QStringLiteral("5b4a9e")));
    QTRY_VERIFY_WITH_TIMEOUT(!chips.isFlashing(0), 2500);
    QMenu *menu = chips.pageMenu(0);
    QVERIFY(menu != nullptr);
    QCOMPARE(menu->actions().size(), count);
    menu->actions().last()->trigger();
    QCOMPARE(pages->page(0), count - 1);
    delete menu;
    // The page menu is in the board's submenu (Page), the chip's click opens the map.
    QMenu *board = chips.boardMenu(0);
    QVERIFY(board != nullptr);
    QAction *pageAction = nullptr;
    for (QAction *a : board->actions())
        if (a->menu() != nullptr && a->menu()->objectName() == QLatin1String("chipMenuPage"))
            pageAction = a;
    QVERIFY(pageAction != nullptr);
    QCOMPARE(int(pageAction->menu()->actions().size()), count);
    delete board;
    QSignalSpy asked(&chips, &SurfaceChips::mapRequested);
    chips.chip()->click();
    QCOMPARE(asked.count(), 1);
}

namespace
{
/* A show for the board jobs (Q355): a dimmer in group "Front", the Run tab's
   list with three songs (Opener 0.0.x, Song 1.0.x, Encore 2.0.1). */
struct JobShow
{
    Fixture *dimmer = nullptr;
    FixtureGroup *front = nullptr;
    quint32 list = 0xFFFFFFFF;
    QList<quint32> cues;
};

JobShow jobShow(Doc *doc)
{
    JobShow s;
    s.dimmer = new Fixture(doc);
    s.dimmer->setName(QStringLiteral("Dim"));
    s.dimmer->setAddress(0);
    s.dimmer->setUniverse(0);
    s.dimmer->setChannels(1);
    doc->addFixture(s.dimmer);
    s.front = new FixtureGroup(doc);
    s.front->setName(QStringLiteral("Front"));
    doc->addFixtureGroup(s.front);
    s.front->assignFixture(s.dimmer->id());
    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("Show"));
    s.list = st->addCueList(prod, QStringLiteral("Main"));
    st->setNumbering(prod, ShowTree::Numbering::ShowPartIteration);
    s.cues << st->addSection(s.list, QStringLiteral("Opener"));    // 0.0.1
    st->renameNode(s.cues.last(), QStringLiteral("House"));
    s.cues << st->addCue(s.list, 0, QStringLiteral("Walk-in"));    // 0.0.2
    s.cues << st->addSection(s.list, QStringLiteral("Song"));      // 1.0.1
    st->renameNode(s.cues.last(), QStringLiteral("Intro"));
    s.cues << st->addCue(s.list, 2, QStringLiteral("Verse"));      // 1.0.2
    s.cues << st->addSection(s.list, QStringLiteral("Encore"));    // 2.0.1
    doc->controlMap()->setRunTabList(s.list);
    return s;
}

/* What the dimmer at @p address of universe 0 puts out, after a frame. */
int outAt(Doc *doc, int address)
{
    QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
    for (Universe *u : ua)
        u->processFaders();
    const QByteArray out = *ua.at(0)->postGMValues();
    doc->inputOutputMap()->releaseUniverses(false);
    return int(uchar(out.at(address)));
}

bool saidContains(const QSignalSpy &spy, const QString &text)
{
    for (const QList<QVariant> &args : spy)
        if (args.at(0).toString().contains(text))
            return true;
    return false;
}
}

void SurfaceMap_Test::aBoardsMetersAreDrawnLitAsItsLayersPutOut()
{
    m_stub->m_hasFeedback = true;
    auto stubBack = qScopeGuard([this]() { m_stub->m_hasFeedback = false; });
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 0, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    settle();
    const JobShow show = jobShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    BoardTransport *bt = m_doc->controlMap()->transport();
    ShowTree::Target front;
    front.groups << show.front->id();
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer);
    full->setValue(255);
    m_doc->addPalette(full);
    QLCPalette *half = new QLCPalette(QLCPalette::Dimmer);
    half->setValue(128);
    m_doc->addPalette(half);
    const quint32 cue = show.cues.at(1);
    const quint32 layer = st->addLayer(cue, front);
    QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(full->id())));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    const SurfaceLayout &lay = mv->layout();
    QVERIFY(lay.strips().mcuMeters);
    QList<SurfaceLayout::Printed> meters;
    for (const SurfaceLayout::Printed &p : lay.printed())
        if (p.kind == QLatin1String("meter"))
            meters << p;
    QCOMPARE(meters.size(), 8);
    std::sort(meters.begin(), meters.end(), [](const SurfaceLayout::Printed &a, const SurfaceLayout::Printed &b) {
        return a.rect.left() < b.rect.left();
    });
    QCOMPARE(meters.first().segments, 12);
    // What the dimmer puts out after a few frames (the cue's preview running).
    auto frames = [this]() {
        for (int i = 0; i < 4; ++i)
        {
            m_doc->masterTimer()->timerTick();
            settle();
        }
        return outAt(m_doc, 0);
    };

    // Cues: no meters, none drawn lit.
    QVERIFY(!bt->showsMeters(0));
    QCOMPARE(mv->meterLit(0), 0);

    // Show Tree, the cue picked: strip 1 is its layer at Full, the rest have nothing.
    QVERIFY(bt->setMode(0, BoardTransport::ShowTree));
    st->pickCue(cue);
    settle();
    bt->refreshAll();
    QCOMPARE(frames(), 255);
    bt->meterTick();
    settle();
    QCOMPARE(bt->meterLevels(0).value(0), 255);
    QCOMPARE(mv->meterLit(0), 11);              // all but the red one
    QCOMPARE(mv->meterLit(1), 0);
    // The motor faders drawn where they were sent: strip 1 at its layer's level, strip 2 parked.
    bt->refreshAll();       // picked up at what the stage puts out (LayerRides::level())
    settle();
    QCOMPARE(mv->valueText(513), QStringLiteral("100 %"));
    QCOMPARE(mv->valueText(4609), QStringLiteral("0 %"));
    QCOMPARE(SurfaceMapView::litSegments(255, 8), 7);   // the X-Touch's 4 green + 3 orange
    QCOMPARE(SurfaceMapView::litSegments(2, 12), 1);    // any light on: the first
    QCOMPARE(SurfaceMapView::litSegments(1, 12), 0);    // ... but one that reads 0 % is dark

    // As pixels: strip 1's bottom LED lit green, its red one not; strip 2's dark.
    const int width = 1100;
    mv->resize(width, mv->heightForWidth(width));
    auto ledAt = [&](const QImage &img, int strip, int k) {
        const QRect r1 = mv->cellRect(513), r8 = mv->cellRect(29185);
        const double s = double(r8.left() - r1.left())
                         / (lay.controls().at(lay.indexOf(29185)).rect.left() - lay.controls().at(lay.indexOf(513)).rect.left());
        const QPointF o(r1.left() - lay.controls().at(lay.indexOf(513)).rect.left() * s,
                        r1.top() - lay.controls().at(lay.indexOf(513)).rect.top() * s);
        const QRectF g = meters.at(strip).rect;
        const QRectF r = QRectF(o.x() + g.left() * s, o.y() + g.top() * s, g.width() * s, g.height() * s).adjusted(2, 2, -2, -2);
        const double seg = r.height() / meters.at(strip).segments;
        return QColor(img.pixel(QPoint(int(r.center().x()), int(r.bottom() - (k + 0.5) * seg))));
    };
    QImage img = mv->grab().toImage();
    QCOMPARE(ledAt(img, 0, 0), QColor(0x3d, 0xdc, 0x6a));
    QCOMPARE(ledAt(img, 0, 10), QColor(0xff, 0x9f, 0x1c));
    QCOMPARE(ledAt(img, 0, 11), QColor(0x6a, 0x2a, 0x2a));
    QCOMPARE(ledAt(img, 1, 0), QColor(0x2a, 0x5a, 0x3a));
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
        img.save(shots + QStringLiteral("/board-meters-p1m.png"));

    // The layer at half: the meter follows the output.
    QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(half->id())));
    st->pickCue(cue);
    settle();
    QCOMPARE(frames(), 128);
    bt->meterTick();
    settle();
    QCOMPARE(mv->meterLit(0), SurfaceMapView::litSegments(128, 12));
    QVERIFY(mv->meterLit(0) > 0 && mv->meterLit(0) < 11);
    // Its motor at half too: the value sent, not the key-light rule's (that drew 35 %).
    bt->refreshAll();
    settle();
    QCOMPARE(mv->valueText(513), QStringLiteral("50 %"));

    /* Drawn to scale, a cap at the end of its travel stands half its length past the fader's place:
       all of it is painted again when the motor moves, or a slice of the old cap stays. */
    struct Painted : public QObject
    {
        QRegion region;
        bool eventFilter(QObject *, QEvent *e) override
        {
            if (e->type() == QEvent::Paint)
                region += static_cast<QPaintEvent *>(e)->region();
            return false;
        }
    } painted;
    maps.resize(1200, 1000);
    maps.show();
    settle();
    QVERIFY(mv->isVisible());
    mv->installEventFilter(&painted);
    mv->noteMotor(0, 513, 0);
    settle();
    mv->removeEventFilter(&painted);
    const QRect travel = mv->cellRect(513);
    const double pxPerMm = double(travel.height()) / (lay.controls().at(lay.indexOf(513)).rect.height() * lay.unitMm());
    const int halfCap = int(lay.faderCapMm().height() / 2 * pxPerMm);
    QVERIFY(halfCap > 8);
    QVERIFY(painted.region.contains(QPoint(travel.center().x(), travel.bottom() + halfCap)));
    QVERIFY(painted.region.contains(QPoint(travel.center().x(), travel.top() - halfCap)));

    // Back to Cues: every meter dark.
    QVERIFY(bt->setMode(0, BoardTransport::Cues));
    settle();
    QVERIFY(!bt->showsMeters(0));
    QCOMPARE(mv->meterLit(0), 0);
    img = mv->grab().toImage();
    QCOMPARE(ledAt(img, 0, 0), QColor(0x2a, 0x5a, 0x3a));
}

/* Bench R1.1-R1.4 (build 6432, dink): the X-Touch as his show has it -- its
   INT port and its EXT port each a board, the strips given groups on the
   Boards tab (fader 1 a group made after fader 2's) -- in the whole app.
   MUTE and F1 are said in the footer the operator reads (not only by a
   signal), a held MUTE shows on the Run tab's group masters even with the
   rig dark, and those masters are laid out as the board's strips: fader 1
   leftmost. */
void SurfaceMap_Test::anXTouchsMuteAndSubGoSpeakInTheFooterAsOnDink()
{
    dropDoc();
    App app;
    app.init();
    Doc *doc = app.doc();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    IOPluginStub *stub = stubOf(doc);
    QVERIFY(stub != nullptr);
    stub->m_lineNames.clear();
    stub->m_hasFeedback = true;
    auto stubBack = qScopeGuard([stub]() { stub->m_hasFeedback = false; });

    // His groups: USt-W-ALL (made first) on fader 2, AT-Spots (made later) on fader 1.
    JobShow show = jobShow(doc);
    FixtureGroup *wash = show.front;
    wash->setName(QStringLiteral("USt-W-ALL"));
    Fixture *spot = new Fixture(doc);
    spot->setName(QStringLiteral("Spot"));
    spot->setAddress(1);
    spot->setUniverse(0);
    spot->setChannels(1);
    doc->addFixture(spot);
    FixtureGroup *spots = new FixtureGroup(doc);
    spots->setName(QStringLiteral("AT-Spots"));
    QVERIFY(doc->addFixtureGroup(spots));
    spots->assignFixture(spot->id());
    QVERIFY(spots->id() > wash->id());
    wash->setMaster(true);
    spots->setMaster(true);

    // The two ports as CoreMIDI lists them on dink, on his show's universes 4 and 7.
    const QString xtProfile = QStringLiteral("Behringer X-Touch");
    SimMidiDevice xint(doc, stub, QStringLiteral("X-Touch INT"), 3, xtProfile, profile("Behringer-X-Touch.qxi"));
    SimMidiDevice xext(doc, stub, QStringLiteral("X-Touch EXT"), 6, xtProfile, profile("Behringer-X-Touch.qxi"));
    QVERIFY2(xint.plug(), qPrintable(xint.lastError()));
    QVERIFY2(xext.plug(), qPrintable(xext.lastError()));
    // Found by the set-up as on his start: "the show's patch has it".
    SurfaceAutoPatch *ap = doc->surfaceSetup()->autoPatch();
    ap->setDelay(0);
    ap->setEnabled(true, true);
    settle();
    ControlMap *cm = doc->controlMap();
    DeskRecord *desk = doc->deskRecord();
    // F1 is Sub GO on this computer (the X-Touch's own default).
    if (cm->deskJobOn(3, 182) == nullptr)
    {
        desk->setUnlocked(true);
        QVERIFY(desk->setJob(3, 182, ControlMap::consoleJobKey(ControlMap::job(ControlMap::SubGoTarget))));
        desk->relock();
    }
    QTRY_VERIFY(cm->deskJobOn(3, 182) != nullptr);
    // The strips as the Boards tab's job menu gives them (his show: StartOnly).
    ControlMap::Binding f1(3, 513, ControlMap::job(ControlMap::GroupLevelTarget, spots->id()));
    f1.mode = ControlMap::StartOnly;
    cm->setBinding(f1);
    ControlMap::Binding f2(3, 4609, ControlMap::job(ControlMap::GroupLevelTarget, wash->id()));
    f2.mode = ControlMap::StartOnly;
    cm->setBinding(f2);
    BoardTransport *bt = cm->transport();
    QCOMPARE(bt->chipText(3), QStringLiteral("X-Touch: Cues"));

    app.show();
    app.resize(1440, 900);
    // The Run tab's group masters.
    GroupMasterStrip strip(doc);
    settle();
    FooterBar *footer = qobject_cast<FooterBar *>(app.statusBar());
    QVERIFY(footer != nullptr);
    auto footerSays = [footer]() {
        QLabel *l = footer->messageLabel();
        return l != nullptr && l->isVisible() ? l->text() : QString();
    };
    auto stripOrder = [&strip]() {
        QStringList out;
        for (int i = 0; i < strip.layout()->count(); ++i)
            if (QWidget *w = strip.layout()->itemAt(i)->widget())
                out << w->objectName();
        return out;
    };
    auto levelOf = [&strip](quint32 id) {
        QWidget *col = strip.findChild<QWidget *>(QStringLiteral("groupMaster%1").arg(id));
        QLabel *l = col != nullptr ? col->findChild<QLabel *>() : nullptr;
        return l != nullptr ? l->text() : QString();
    };

    // R1.2's second half: fader 1 on the board is the leftmost master on the Run tab.
    QCOMPARE(stripOrder(), QStringList({ QStringLiteral("groupMaster%1").arg(spots->id()),
                                         QStringLiteral("groupMaster%1").arg(wash->id()) }));

    // R1.1: strip 2's master at a quarter; SOLO 2 held (MUTE's job until bench XT6) flashes it at full, and says so.
    wash->setMasterLevel(64);
    settle();
    QCOMPARE(levelOf(wash->id()), QStringLiteral("25%"));
    // Where the app last put each motor fader (0..255 as sent).
    QHash<quint32, int> motor;
    auto motors = [&xint, &motor]() {
        for (const SimMidiDevice::Out &o : xint.takeOutput())
            motor.insert(o.channel, o.value);
    };
    auto runFader = [&strip](quint32 id) {
        QWidget *col = strip.findChild<QWidget *>(QStringLiteral("groupMaster%1").arg(id));
        QSlider *f = col != nullptr ? col->findChild<QSlider *>() : nullptr;
        return f != nullptr ? f->value() : -1;
    };
    motors();
    QVERIFY(xint.press(QStringLiteral("Solo 2")));
    settle();
    QVERIFY(cm->isFlashing(wash->id()));
    QVERIFY2(footerSays().contains(QStringLiteral("SOLO 2 flashes USt-W-ALL at full")), qPrintable(footerSays()));
    QCOMPARE(levelOf(wash->id()), QStringLiteral("FLASH"));
    // The flash shows on both faders, the master's own level untouched (his 2026-12-11 retest).
    motors();
    QCOMPARE(motor.value(4609, -1), 255);
    QCOMPARE(runFader(wash->id()), 255);
    QCOMPARE(int(wash->masterLevel()), 64);
    // The motor's travel to the top, sent back by the board with no hand on it: no move of the master.
    QVERIFY(xint.raw(QByteArray::fromHex("E17F7F")));
    settle();
    QCOMPARE(int(wash->masterLevel()), 64);
    const QString log = doc->surfaceSetup()->boardLog()->text(3);
    QVERIFY2(log.contains(QStringLiteral("SOLO 2: USt-W-ALL flashed at full")), qPrintable(log.right(600)));
    // R1.2: SOLO 1 as well; each let go goes back to its own master.
    QVERIFY(xint.press(QStringLiteral("Solo 1")));
    settle();
    QVERIFY(cm->isFlashing(spots->id()) && cm->isFlashing(wash->id()));
    QVERIFY(xint.release(QStringLiteral("Solo 2")));
    settle();
    QVERIFY(!cm->isFlashing(wash->id()));
    QVERIFY(cm->isFlashing(spots->id()));
    QCOMPARE(levelOf(wash->id()), QStringLiteral("25%"));
    // Let go: both faders back at the master's level, which never moved.
    motors();
    QCOMPARE(motor.value(4609, -1), 64);
    QCOMPARE(runFader(wash->id()), 64);
    QCOMPARE(int(wash->masterLevel()), 64);
    QCOMPARE(motor.value(513, -1), 255);        // strip 1 still held
    QVERIFY(xint.release(QStringLiteral("Solo 1")));
    settle();
    QVERIFY(!cm->isFlashing(spots->id()));
    motors();
    QCOMPARE(motor.value(513, -1), 255);        // AT-Spots' master is at full: back to it
    QCOMPARE(int(spots->masterLevel()), 255);

    /* Bench XT5: MUTE 2 takes the group to black, and again brings it back.
       The Run tab says MUTED on its fader; the motor and the master stay
       where they are (a mixer's mute: the fader keeps its place). */
    motors();
    motor.clear();
    QVERIFY(xint.press(QStringLiteral("Mute 2")));
    QVERIFY(xint.release(QStringLiteral("Mute 2")));
    settle();
    QVERIFY(doc->groupMasters()->isMuted(wash->id()));
    QVERIFY(!cm->isFlashing(wash->id()));
    QCOMPARE(levelOf(wash->id()), QStringLiteral("MUTED"));
    QVERIFY2(footerSays().contains(QStringLiteral("MUTE 2: USt-W-ALL is dark")), qPrintable(footerSays()));
    motors();
    QCOMPARE(motor.value(4609, -1), -1);         // no motor sent: the fader stays put
    QCOMPARE(int(wash->masterLevel()), 64);
    QVERIFY(xint.press(QStringLiteral("Mute 2")));
    QVERIFY(xint.release(QStringLiteral("Mute 2")));
    settle();
    QVERIFY(!doc->groupMasters()->isMuted(wash->id()));
    QCOMPARE(levelOf(wash->id()), QStringLiteral("25%"));

    // R1.3: F1 (Sub GO) with the Run tab's list not playing: never silent.
    QTest::qWait(1100);         // one line a second per key (ControlMap::say())
    QVERIFY(xint.press(QStringLiteral("F1")));
    settle();
    QVERIFY(xint.release(QStringLiteral("F1")));
    settle();
    // A press that did nothing: in amber, where it stays (FooterBar::showProblem()).
    const QString why = footer->problemLabel()->text();
    QVERIFY2(footer->problemLabel()->isVisible() && why.contains(QStringLiteral("Sub GO: ")), qPrintable(why));
    QVERIFY2(why.contains(QStringLiteral("isn't playing")), qPrintable(why));
    QVERIFY2(doc->surfaceSetup()->boardLog()->text(3).contains(QStringLiteral("Footer: Sub GO: ")),
             qPrintable(doc->surfaceSetup()->boardLog()->text(3).right(600)));

    // A strip given another group moves the Run tab's masters with it.
    QVERIFY(bt->assignStripGroup(3, 0, wash->id()));
    QVERIFY(bt->assignStripGroup(3, 1, spots->id()));
    settle();
    QCOMPARE(stripOrder(), QStringList({ QStringLiteral("groupMaster%1").arg(wash->id()),
                                         QStringLiteral("groupMaster%1").arg(spots->id()) }));
    doc->resetModified();
}

/* Shots for review (QLC_SHOT_DIR): the Run tab's group masters with his
   X-Touch's strips (fader 1 a group made after fader 2's), idle and with
   SOLO 2 held (the flash, bench XT6), at the three window sizes. */
void SurfaceMap_Test::theRunTabsGroupMastersShots()
{
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (shots.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    shotUseDarkTheme();
    dropDoc();
    App app;
    app.init();
    Doc *doc = app.doc();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    IOPluginStub *stub = stubOf(doc);
    QVERIFY(stub != nullptr);
    stub->m_lineNames.clear();
    JobShow show = jobShow(doc);
    FixtureGroup *wash = show.front;
    wash->setName(QStringLiteral("USt-W-ALL"));
    Fixture *spot = new Fixture(doc);
    spot->setName(QStringLiteral("Spot"));
    spot->setAddress(1);
    spot->setUniverse(0);
    spot->setChannels(1);
    doc->addFixture(spot);
    FixtureGroup *spots = new FixtureGroup(doc);
    spots->setName(QStringLiteral("AT-Spots"));
    QVERIFY(doc->addFixtureGroup(spots));
    spots->assignFixture(spot->id());
    wash->setMaster(true);
    spots->setMaster(true);
    SimMidiDevice xint(doc, stub, QStringLiteral("X-Touch INT"), 3, QStringLiteral("Behringer X-Touch"),
                       profile("Behringer-X-Touch.qxi"));
    QVERIFY2(xint.plug(), qPrintable(xint.lastError()));
    ControlMap *cm = doc->controlMap();
    cm->setBinding(ControlMap::Binding(3, 513, ControlMap::job(ControlMap::GroupLevelTarget, spots->id()),
                                       ControlMap::StartOnly));
    cm->setBinding(ControlMap::Binding(3, 4609, ControlMap::job(ControlMap::GroupLevelTarget, wash->id()),
                                       ControlMap::StartOnly));
    wash->setMasterLevel(64);
    app.show();
    settle();
    QWidget *run = app.findChild<QWidget *>(QStringLiteral("runTab"));
    QVERIFY(run != nullptr);
    app.switchToTabContaining(run);
    settle();
    GroupMasterStrip *strip = run->findChild<GroupMasterStrip *>(QStringLiteral("groupMasterStrip"));
    QVERIFY(strip != nullptr);
    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (const QSize &sz : sizes)
    {
        app.resize(sz);
        settle();
        QTest::qWait(150);
        settle();
        const QString tag = QStringLiteral("%1x%2").arg(sz.width()).arg(sz.height());
        QVERIFY(app.grab().save(shots + QStringLiteral("/runtab-group-masters-%1.png").arg(tag)));
        if (strip->isVisible() && !strip->size().isEmpty())
            QVERIFY(strip->grab().save(shots + QStringLiteral("/runtab-group-masters-strip-%1.png").arg(tag)));
        QVERIFY(xint.press(QStringLiteral("Solo 2")));
        settle();
        QTest::qWait(100);
        settle();
        QVERIFY(app.grab().save(shots + QStringLiteral("/runtab-group-masters-mute2-held-%1.png").arg(tag)));
        if (strip->isVisible() && !strip->size().isEmpty())
            QVERIFY(strip->grab().save(shots + QStringLiteral("/runtab-group-masters-strip-mute2-held-%1.png").arg(tag)));
        QVERIFY(xint.release(QStringLiteral("Solo 2")));
        settle();
    }
    doc->resetModified();
}

void SurfaceMap_Test::theBoardJobsAreInThePicker()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    const JobShow show = jobShow(m_doc);
    SurfaceMaps maps(m_doc);
    settle();
    auto job = [&maps](quint32 ch, const QString &key) {
        for (const SurfaceMaps::Job &j : maps.jobsFor(0, ch))
            if (j.key == key)
                return j;
        return SurfaceMaps::Job();
    };
    // A key: every button job, the N ones in their submenus; a fader its three.
    for (const QString &k : { QStringLiteral("subgo"), QStringLiteral("song-next"), QStringLiteral("song-prev"),
                              QStringLiteral("blind"), QStringLiteral("store"), QStringLiteral("blackout"),
                              QStringLiteral("clear"), QStringLiteral("fadestop:5"), QStringLiteral("tap:0"),
                              QStringLiteral("flash:%1").arg(show.front->id()),
                              QStringLiteral("cue:%1").arg(show.cues.at(2)) })
        QVERIFY2(!job(kClip11, k).key.isEmpty(), qPrintable(k));
    QCOMPARE(job(kClip11, QStringLiteral("flash:%1").arg(show.front->id())).group, QStringLiteral("Flash a Group"));
    QCOMPARE(job(kClip11, QStringLiteral("flash:%1").arg(show.front->id())).text, QStringLiteral("Front"));
    QVERIFY2(job(kClip11, QStringLiteral("cue:%1").arg(show.cues.at(2))).text.startsWith(QStringLiteral("Cue 1.0.1")),
             qPrintable(job(kClip11, QStringLiteral("cue:%1").arg(show.cues.at(2))).text));
    // The APC40's Shift is a Shift: the guarded ones are offered, and say so.
    QVERIFY(job(kClip11, QStringLiteral("clear")).enabled);
    QCOMPARE(job(kClip11, QStringLiteral("clear")).text, QStringLiteral("Clear the Selection (Shift+)"));
    // Blackout follows the Blackout key guard, not Shift (Q369): its hold is named.
    QVERIFY(job(kClip11, QStringLiteral("blackout")).enabled);
    QCOMPARE(job(kClip11, QStringLiteral("blackout")).text, QStringLiteral("Blackout (Hold 1 s in Operate)"));
    QVERIFY(!job(226, QStringLiteral("blackout")).enabled);      // never on the Shift key itself
    for (const QString &k : { QStringLiteral("level:%1").arg(show.front->id()), QStringLiteral("speed:0"),
                              QStringLiteral("size") })
        QVERIFY2(!job(4103, k).key.isEmpty(), qPrintable(k));
    QVERIFY(job(4103, QStringLiteral("blackout")).key.isEmpty());
    QVERIFY(job(kClip11, QStringLiteral("size")).key.isEmpty());

    // The menu: the N jobs are submenus; one given is ticked, and its submenu names it.
    QVERIFY(maps.applyJob(0, kClip11, QStringLiteral("flash:%1").arg(show.front->id())));
    QVERIFY(job(kClip11, QStringLiteral("flash:%1").arg(show.front->id())).checked);
    QCOMPARE(maps.view(0)->jobText(kClip11), QStringLiteral("Flash: Front"));
    std::unique_ptr<QMenu> menu(maps.jobMenu(0, kClip11));
    QVERIFY(menu != nullptr);
    QStringList texts;
    for (QAction *a : menu->actions())
        texts << a->text();
    QVERIFY2(texts.contains(QStringLiteral("Flash a Group: Front")), qPrintable(texts.join('|')));
    QVERIFY(texts.contains(QStringLiteral("Sub GO")));
    QVERIFY(texts.contains(QStringLiteral("Blackout (Hold 1 s in Operate)")));

    // A fader job takes a fader, a key job a key: refused with why.
    QString why;
    QVERIFY(!maps.applyJob(0, kClip12, QStringLiteral("size"), &why));
    QVERIFY2(why.contains(QStringLiteral("fader")), qPrintable(why));
    QVERIFY(!maps.applyJob(0, 4103, QStringLiteral("blackout"), &why));
    // Shift itself is no Shift+ job's key, nor Blackout's.
    QVERIFY(!maps.applyJob(0, 226, QStringLiteral("clear"), &why));
    QVERIFY2(why.contains(QStringLiteral("Shift")), qPrintable(why));
    QVERIFY(!maps.applyJob(0, 226, QStringLiteral("blackout"), &why));
    QVERIFY2(why.contains(QStringLiteral("Shift")), qPrintable(why));

    // One job per control: a key's desk role goes, and Undo brings it back.
    DeskRecord *desk = m_doc->deskRecord();
    QCOMPARE(desk->binding(DeskRecord::Go).channel, kPlay);
    QVERIFY(maps.applyJob(0, kPlay, QStringLiteral("subgo")));
    QVERIFY(!desk->binding(DeskRecord::Go).isSet());
    // Sub GO is a console job (Q431): this computer's, not the show's.
    QString kept;
    QVERIFY(desk->isDeskJobControl(0, kPlay, &kept));
    QCOMPARE(kept, QStringLiteral("subGo"));
    QVERIFY(m_doc->controlMap()->binding(ControlMap::job(ControlMap::SubGoTarget)) == nullptr);
    QVERIFY(maps.undoLast());
    QCOMPARE(desk->binding(DeskRecord::Go).channel, kPlay);
    QVERIFY(!desk->isDeskJobControl(0, kPlay));
    // A job moved to another control: Undo puts it back where it was.
    QVERIFY(maps.applyJob(0, kClip12, QStringLiteral("flash:%1").arg(show.front->id())));
    QCOMPARE(m_doc->controlMap()->binding(ControlMap::job(ControlMap::FlashGroupTarget, show.front->id()))->channel,
             kClip12);
    QVERIFY(maps.undoLast());
    QCOMPARE(m_doc->controlMap()->binding(ControlMap::job(ControlMap::FlashGroupTarget, show.front->id()))->channel,
             kClip11);
}

/* ctlmap-3 A4 (safety review 1): the map offered every show job on the
   APC40 mkII's Shift and the P1-M's stop-chord keys, and gave them there.
   Greyed with why, and refused by the same rule as Assign to Control…. */
void SurfaceMap_Test::showJobsAreGreyAndRefusedOnShiftAndChordKeys()
{
    const JobShow show = jobShow(m_doc);
    const QStringList showJobs = { QStringLiteral("subgo"), QStringLiteral("song-next"), QStringLiteral("blind"),
                                   QStringLiteral("tap:0"), QStringLiteral("flash:%1").arg(show.front->id()),
                                   QStringLiteral("cue:%1").arg(show.cues.at(2)) };
    {
        SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
        QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
        SurfaceMaps maps(m_doc);
        settle();
        QHash<QString, SurfaceMaps::Job> on226;
        for (const SurfaceMaps::Job &j : maps.jobsFor(0, 226))
            on226.insert(j.key, j);
        for (const QString &k : showJobs)
        {
            QVERIFY2(on226.contains(k), qPrintable(k));
            QVERIFY2(!on226.value(k).enabled, qPrintable(k + " is offered on the Shift key"));
            QString why;
            QVERIFY2(!maps.applyJob(0, 226, k, &why), qPrintable(k + " was given to the Shift key"));
            QVERIFY2(why.contains(QStringLiteral("Shift")), qPrintable(why));
        }
        QVERIFY(on226.contains(QStringLiteral("boardkey")));
        QVERIFY(m_doc->controlMap()->bindingsOn(0, 226).isEmpty());
        // Another key still takes them.
        QVERIFY(maps.applyJob(0, kClip11, QStringLiteral("subgo")));
        m_doc->controlMap()->removeAll();
    }
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 0, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    for (const SurfaceMaps::Job &j : maps.jobsFor(0, 223))        // RECORD, half of STOP + RECORD
        if (showJobs.contains(j.key))
            QVERIFY2(!j.enabled, qPrintable(j.key + " is offered on the stop chord's RECORD"));
    QString why;
    QVERIFY(!maps.applyJob(0, 223, QStringLiteral("blind"), &why));
    QVERIFY2(why.contains(QStringLiteral("stop")), qPrintable(why));
}

void SurfaceMap_Test::aBoardWithNoShiftHasNoShiftJobs()
{
    // (The APC mini mk2 has a Shift now, Q374: the MaizeDMX is a board without one.)
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, kMaize,
                       profile("MaizeDMX-Playback-Controller.qxi"));
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    QCOMPARE(m_doc->controlMap()->shiftChannelOf(0), 0xFFFFFFFFu);
    // Its first pad.
    quint32 pad = 0xFFFFFFFF;
    for (const SurfaceLayout::Control &c : mv->layout().controls())
        if ((c.kind == SurfaceLayout::Pad || c.kind == SurfaceLayout::Button) && pad == 0xFFFFFFFF
            && !m_doc->deskRecord()->isDeskControl(0, c.channel))
            pad = c.channel;
    QVERIFY(pad != 0xFFFFFFFF);
    bool listed = false;
    for (const SurfaceMaps::Job &j : maps.jobsFor(0, pad))
        if (j.key == QLatin1String("clear") || j.key.startsWith(QLatin1String("fadestop")))
        {
            listed = true;
            QVERIFY2(!j.enabled, qPrintable(j.key));
            QVERIFY2(j.text.contains(QStringLiteral("Shift")) || j.group.contains(QStringLiteral("Shift")), qPrintable(j.text));
        }
    QVERIFY(listed);
    QString why;
    QVERIFY(!maps.applyJob(0, pad, QStringLiteral("clear"), &why));
    QVERIFY2(why.contains(QStringLiteral("two controls")), qPrintable(why));
    QVERIFY(m_doc->controlMap()->binding(ControlMap::job(ControlMap::ClearSelectionTarget)) == nullptr);
    // One loaded from a show anyway: dark, and a press is refused, saying why.
    ControlMap *cm = m_doc->controlMap();
    m_doc->programmer()->setProgrammerSelection({});
    cm->setBinding({ 0, pad, ControlMap::job(ControlMap::ClearSelectionTarget), ControlMap::StartOnly });
    settle();
    QCOMPARE(cm->lamp(cm->bindingsOn(0, pad).first()), ControlMap::LampOff);
    QSignalSpy blocked(cm, &ControlMap::blocked);
    m_doc->setMode(Doc::Operate);       // in Design the board's page may have the pad
    settle();
    QVERIFY(mini.tap(QStringLiteral("#%1").arg(pad)));
    settle();
    QVERIFY2(saidContains(blocked, QStringLiteral("no Shift key")), "the refusal was not said");

    /* Blackout needs no Shift (Q369): a board without one has it, held for
       the hold in Operate as on every board. */
    cm->removeAll();
    m_doc->setMode(Doc::Design);
    settle();
    bool offered = false;
    for (const SurfaceMaps::Job &j : maps.jobsFor(0, pad))
        if (j.key == QLatin1String("blackout"))
        {
            offered = true;
            QVERIFY2(j.enabled, qPrintable(j.text));
            QCOMPARE(j.text, QStringLiteral("Blackout (Hold 1 s in Operate)"));
        }
    QVERIFY2(offered, "a board with no Shift has no Blackout to give");
    QVERIFY2(maps.applyJob(0, pad, QStringLiteral("blackout"), &why), qPrintable(why));
    BlackoutKeyGuard *guard = cm->blackoutGuard();
    guard->setHoldMs(60000);    // longer than a tap takes on a busy machine
    m_doc->setMode(Doc::Operate);
    settle();
    QVERIFY(mini.tap(QStringLiteral("#%1").arg(pad)));
    settle();
    QVERIFY2(!guard->isArming(), "a tap left the Blackout key arming");
    QVERIFY2(!m_doc->inputOutputMap()->blackout(), "a tap of a no-Shift board's Blackout key blacked out a show in Operate");
    guard->setHoldMs(150);
    QVERIFY(mini.press(QStringLiteral("#%1").arg(pad)));
    QTRY_VERIFY(m_doc->inputOutputMap()->blackout());
    QVERIFY(mini.release(QStringLiteral("#%1").arg(pad)));
    settle();
    m_doc->inputOutputMap()->setBlackout(false);
}

void SurfaceMap_Test::theGrandMasterIsNeverOnAButton()
{
    // The shipped defaults: every profile's Grand Master role and every layout's "gm" is continuous.
    QStringList bad;
    const QDir profiles(QFileInfo(profile(QStringLiteral("Akai-APC40-mkII.qxi"))).absolutePath());
    for (const QString &f : profiles.entryList({ QStringLiteral("*.qxi") }, QDir::Files))
    {
        std::unique_ptr<QLCInputProfile> p(QLCInputProfile::loader(profiles.filePath(f)));
        if (p == nullptr)
            continue;
        const QMap<quint32, QLCInputChannel *> chans = p->channels();
        for (auto it = chans.constBegin(); it != chans.constEnd(); ++it)
            if (it.value()->role() == QLatin1String("GrandMaster")
                && it.value()->type() != QLCInputChannel::Slider && it.value()->type() != QLCInputChannel::Knob)
                bad << QStringLiteral("%1: the Grand Master on %2, not a slider or knob").arg(f, it.value()->name());
    }
    int layouts = 0;
    for (const QString &file : SurfaceLayout::builtInFiles())
    {
        const SurfaceLayout l = SurfaceLayout::fromFile(file);
        if (!l.isValid())
            continue;
        ++layouts;
        for (const SurfaceLayout::Role &r : l.roles())
        {
            if (r.role != QLatin1String("gm"))
                continue;
            const int i = l.indexOf(r.channel);
            if (i < 0 || (!l.controls().at(i).isFader() && l.controls().at(i).kind != SurfaceLayout::Knob))
                bad << QStringLiteral("%1: the Grand Master on channel %2, not a fader or knob").arg(file).arg(r.channel);
        }
    }
    QVERIFY(layouts >= 8);
    QVERIFY2(bad.isEmpty(), qPrintable(bad.join(QStringLiteral("; "))));

    // The picker: a fader and a knob have it, a key never.
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice lpd8(m_doc, m_stub, QStringLiteral("LPD8"), 1, QStringLiteral("Akai LPD8"), profile("Akai-LPD8.qxi"));
    QVERIFY2(lpd8.plug(), qPrintable(lpd8.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    auto offers = [&maps](quint32 u, quint32 ch) {
        for (const SurfaceMaps::Job &j : maps.jobsFor(u, ch))
            if (j.key == QLatin1String("gm"))
                return true;
        return false;
    };
    QStringList keys;
    int encoders = 0;
    for (quint32 u : { 0u, 1u })
        for (const SurfaceLayout::Control &c : maps.view(u)->layout().controls())
        {
            const bool key = c.kind == SurfaceLayout::Button || c.kind == SurfaceLayout::Pad;
            if (c.kind == SurfaceLayout::Encoder)
                ++encoders;
            if ((key || c.kind == SurfaceLayout::Encoder) && offers(u, c.channel))
                keys << c.face;
        }
    QVERIFY(encoders > 0);
    QVERIFY2(keys.isEmpty(), qPrintable(QStringLiteral("the Grand Master offered on keys or encoders: ")
                                        + keys.join(QStringLiteral(", "))));
    // An endless encoder (the APC40's Cue level) is refused, and says what it is.
    {
        QString encWhy;
        QVERIFY(!maps.applyJob(0, 47, QStringLiteral("gm"), &encWhy));
        QVERIFY2(encWhy.contains(QStringLiteral("endless encoder")), qPrintable(encWhy));
        QVERIFY(!m_doc->deskRecord()->assignRole(DeskRecord::GrandMaster, 0, 47, &encWhy));
        QVERIFY2(encWhy.contains(QStringLiteral("endless encoder")), qPrintable(encWhy));
    }
    QVERIFY(offers(0, 4103));                       // an APC40 track fader
    /* The LPD8's K1 is a knob (its Grand Master by default, but the APC40
       seeded first holds it here): offered, given, and ticked. */
    const int k1 = maps.view(1)->layout().indexOf(0);
    QVERIFY(k1 >= 0 && maps.view(1)->layout().controls().at(k1).turns());
    QVERIFY(offers(1, 0));
    QString givenWhy;
    QVERIFY2(maps.applyJob(1, 0, QStringLiteral("gm"), &givenWhy), qPrintable(givenWhy));
    bool ticked = false;
    for (const SurfaceMaps::Job &j : maps.jobsFor(1, 0))
        if (j.key == QLatin1String("gm"))
            ticked = j.checked;
    QVERIFY2(ticked, "the LPD8's K1 does not show its Grand Master");
    // Given on a key anyway: refused, saying why; this computer's Grand Master is not moved.
    DeskRecord *desk = m_doc->deskRecord();
    const DeskRecord::Binding gmWas = desk->binding(DeskRecord::GrandMaster);
    QString why;
    QVERIFY(!maps.applyJob(0, kClip11, QStringLiteral("gm"), &why));
    QVERIFY2(why.contains(QStringLiteral("button")), qPrintable(why));
    QVERIFY(desk->binding(DeskRecord::GrandMaster) == gmWas);
    QVERIFY(!desk->assignRole(DeskRecord::GrandMaster, 0, kClip11, &why));

    // One kept on a button (an earlier build, a learn with no profile): dropped, said in the Board Log.
    QSignalSpy refused(desk, &DeskRecord::refused);
    DeskRecord::Binding onKey;
    onKey.identity = desk->identityOfUniverse(0);
    onKey.plugin = gmWas.plugin;
    onKey.device = QStringLiteral("APC40 mkII");
    onKey.channel = kClip11;
    onKey.control = QStringLiteral("Clip 1-1");
    onKey.on = true;
    desk->setBinding(DeskRecord::GrandMaster, onKey);
    settle();
    QVERIFY2(!(desk->binding(DeskRecord::GrandMaster).isSet() && desk->binding(DeskRecord::GrandMaster).channel == kClip11),
             "a Grand Master on a button was kept");
    QVERIFY(!desk->isLive(DeskRecord::GrandMaster) || desk->binding(DeskRecord::GrandMaster).channel != kClip11);
    const QString log = m_doc->surfaceSetup()->boardLog()->text(0);
    QVERIFY2(log.contains(QStringLiteral("Grand Master on")) && log.contains(QStringLiteral("dropped"))
                 && log.contains(QStringLiteral("button")), qPrintable(log.right(600)));
    QVERIFY(saidContains(refused, QStringLiteral("dropped")));
}

void SurfaceMap_Test::aGrandMasterOnAButtonByTheProfileAloneIsKept()
{
    /* A box with no drawing whose profile calls channel 5 a button: the
       profile alone (it may be a user's copy, or set a moment wrong) never
       erases this computer's Grand Master -- unused there, said, and kept. */
    QTemporaryDir tmp;
    const QString path = tmp.filePath(QStringLiteral("GM-Test-Box.qxi"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE InputProfile>\n"
            "<InputProfile xmlns=\"http://www.qlcplus.org/InputProfile\">\n"
            " <Manufacturer>Test</Manufacturer>\n <Model>GM Box</Model>\n <Type>MIDI</Type>\n"
            " <Channel Number=\"5\">\n  <Name>Key 6</Name>\n  <Type>Button</Type>\n </Channel>\n"
            " <Channel Number=\"6\">\n  <Name>Fader 7</Name>\n  <Type>Slider</Type>\n </Channel>\n"
            "</InputProfile>\n");
    f.close();
    SimMidiDevice box(m_doc, m_stub, QStringLiteral("GM Box"), 0, QStringLiteral("Test GM Box"), path);
    QVERIFY2(box.plug(), qPrintable(box.lastError()));
    settle();
    DeskRecord *desk = m_doc->deskRecord();
    QSignalSpy refused(desk, &DeskRecord::refused);
    DeskRecord::Binding onKey;
    onKey.identity = desk->identityOfUniverse(0);
    QVERIFY(!onKey.identity.isEmpty());
    onKey.plugin = m_stub->name();
    onKey.device = QStringLiteral("GM Box");
    onKey.channel = 5;
    onKey.control = QStringLiteral("Key 6");
    onKey.on = true;
    desk->setBinding(DeskRecord::GrandMaster, onKey);
    settle();
    QVERIFY2(desk->binding(DeskRecord::GrandMaster).isSet() && desk->binding(DeskRecord::GrandMaster).channel == 5u,
             "the profile alone erased this computer's Grand Master");
    QVERIFY2(!desk->isLive(DeskRecord::GrandMaster), "a Grand Master on a button is live");
    QVERIFY(saidContains(refused, QStringLiteral("not used")));
    const QString log = m_doc->surfaceSetup()->boardLog()->text(0);
    QVERIFY2(log.contains(QStringLiteral("Grand Master on")) && log.contains(QStringLiteral("not used")),
             qPrintable(log.right(600)));
    // Said once, not on every rebind.
    const int said = refused.count();
    desk->rebind();
    desk->rebind();
    QCOMPARE(refused.count(), said);
}

void SurfaceMap_Test::aBlackoutOnAFaderIsDroppedAtLoad()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    ControlMap *cm = m_doc->controlMap();
    // As an older build or a hand-edited show saved it: Blackout on track fader 1, and on a pad.
    cm->setBinding({ 0, 4103, ControlMap::job(ControlMap::BlackoutTarget), ControlMap::Toggle });
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    w.writeStartDocument();
    QVERIFY(cm->saveXML(&w));
    w.writeEndDocument();
    buffer.close();
    cm->reset();
    QSignalSpy blocked(cm, &ControlMap::blocked);
    QXmlStreamReader r(buffer.data());
    r.readNextStartElement();
    QVERIFY(cm->loadXML(r));
    QVERIFY2(cm->binding(ControlMap::job(ControlMap::BlackoutTarget)) == nullptr, "Blackout on a fader loaded");
    const QString log = m_doc->surfaceSetup()->boardLog()->text(0);
    QVERIFY2(log.contains(QStringLiteral("Blackout on")) && log.contains(QStringLiteral("dropped")),
             qPrintable(log.right(600)));
    QVERIFY(saidContains(blocked, QStringLiteral("fader or knob")));
    // On a pad it loads.
    cm->setBinding({ 0, kClip11, ControlMap::job(ControlMap::BlackoutTarget), ControlMap::Toggle });
    QBuffer again;
    again.open(QIODevice::WriteOnly);
    QXmlStreamWriter w2(&again);
    w2.writeStartDocument();
    QVERIFY(cm->saveXML(&w2));
    w2.writeEndDocument();
    again.close();
    cm->reset();
    QXmlStreamReader r2(again.data());
    r2.readNextStartElement();
    QVERIFY(cm->loadXML(r2));
    QVERIFY(cm->binding(ControlMap::job(ControlMap::BlackoutTarget)) != nullptr);
}

void SurfaceMap_Test::aShowsGrandMasterOnAButtonIsDropped()
{
    dropDoc();
    App app;
    app.init();
    Doc *doc = app.doc();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    IOPluginStub *stub = stubOf(doc);
    QVERIFY2(stub != nullptr, "no I/O plugin stub");
    stub->m_lineNames.clear();
    SimMidiDevice apc(doc, stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    app.resize(1440, 900);
    app.show();
    settle();
    VirtualConsole *vc = VirtualConsole::instance();
    QVERIFY(vc != nullptr);
    /* What it says is read where the operator reads it, the Board Log and
       the footer (a VirtualConsole signal is not reachable from a test on
       Windows: the ui library exports no meta-object; dllsignals_test). */
    auto drops = [doc]() {
        return doc->surfaceSetup()->boardLog()->text(0).count(QStringLiteral("The show's Grand Master on"));
    };
    // As a show saved it: the Grand Master's input on a clip pad. Loaded (postLoad()), it goes.
    vc->restoreGrandMasterInput(0, kClip11);
    doc->resetModified();
    vc->postLoad();
    QCOMPARE(vc->properties().grandMasterInputUniverse(), InputOutputMap::invalidUniverse());
    QCOMPARE(drops(), 1);
    QVERIFY(doc->isModified());
    const QString log = doc->surfaceSetup()->boardLog()->text(0);
    QVERIFY2(log.contains(QStringLiteral("The show's Grand Master on")) && log.contains(QStringLiteral("dropped")),
             qPrintable(log.right(600)));
    QVERIFY2(app.statusBar()->currentMessage().contains(QStringLiteral("dropped")),
             qPrintable(app.statusBar()->currentMessage()));
    // On a fader it stays.
    vc->restoreGrandMasterInput(0, 4103);
    vc->postLoad();
    QCOMPARE(vc->properties().grandMasterInputUniverse(), 0u);
    QCOMPARE(vc->properties().grandMasterInputChannel(), 4103u);
    QCOMPARE(drops(), 1);
    vc->clearGrandMasterInput();
    doc->resetModified();
}

void SurfaceMap_Test::aBlackoutTapHeardLateIsStillATap()
{
    /* A tap on a guarded Blackout key, with the app slow to hear the
       let-go: the release is read from the board but still waits in the
       input patch when the hold's timer runs out. It must count as let go
       (not a hold): nothing blacks out. Forced here by running the timer's
       end before the input is delivered -- by hand, with a hold too long to
       end by itself: 50 ms was over on a slow Mac before the key was seen to
       arm (kronk, 2026-12-24). */
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    ControlMap *cm = m_doc->controlMap();
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 kBlackout = kClip11;
    const QString key = QStringLiteral("#%1").arg(kBlackout);
    QString why;
    QVERIFY2(maps.applyJob(0, kBlackout, QStringLiteral("blackout"), &why), qPrintable(why));
    settle();
    BlackoutKeyGuard *guard = cm->blackoutGuard();
    guard->setHoldMs(60000);
    const auto back = qScopeGuard([this, guard]() {
        guard->setHoldMs(BlackoutKeyGuard::kHoldMs);
        m_doc->setMode(Doc::Design);
    });
    QSignalSpy guardSaid(guard, &BlackoutKeyGuard::said);
    m_doc->setMode(Doc::Operate);
    settle();
    QVERIFY(!iom->blackout());
    QVERIFY(apc.press(key));
    apc.settle();
    QVERIFY(guard->isArming());
    // Read from the board, waiting in the input patch for the app's next frame.
    QVERIFY(apc.arrive(SimMidiDevice::bytesFor(kBlackout, 0)));
    QVERIFY(guard->isArming());
    QVERIFY(QMetaObject::invokeMethod(guard, "slotHeld", Qt::DirectConnection));
    QVERIFY2(!iom->blackout(), "a tap heard late made a blackout");
    QVERIFY(!guard->isArming());
    QVERIFY2(saidContains(guardSaid, QStringLiteral("let go too soon")), "the tap was not said as one");
    settle();
    QVERIFY(!iom->blackout());
    // A real hold still works.
    guard->setHoldMs(50);
    QVERIFY(apc.press(key));
    QTRY_VERIFY2(iom->blackout(), "held in Operate, no blackout");
    QVERIFY(apc.release(key));
    settle();
    QVERIFY(apc.press(key));
    QTRY_VERIFY(!iom->blackout());
    QVERIFY(apc.release(key));
    settle();
}

void SurfaceMap_Test::everyBoardJobFiresFromTheBoard()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    const JobShow show = jobShow(m_doc);
    SurfaceMaps maps(m_doc);
    settle();
    ControlMap *cm = m_doc->controlMap();
    ShowControl *sc = m_doc->showControl();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QSignalSpy blocked(cm, &ControlMap::blocked);
    QSignalSpy fired(cm, &ControlMap::fired);
    QSignalSpy handled(sc, &ShowControl::commandHandled);
    auto key = [](quint32 ch) { return QStringLiteral("#%1").arg(ch); };
    const QString shift = key(226);
    auto shiftTap = [&](quint32 ch) {
        QVERIFY(apc.press(shift));
        settle();
        QVERIFY(apc.tap(key(ch)));
        settle();
        QVERIFY(apc.release(shift));
        settle();
    };
    // The keys in a row of the clip grid (none is a desk or page key).
    const quint32 kBlackout = kClip11, kFade = kClip11 + 1, kClear = kClip11 + 2, kBlind = kClip11 + 3,
                  kFlash = kClip11 + 4, kNext = kClip11 + 5, kPrev = kClip11 + 6, kSubGo = kClip11 + 7,
                  kStore = 128 + 24, kTap = 128 + 25, kJump = 128 + 26;
    const QList<QPair<quint32, QString>> jobs = {
        { kBlackout, QStringLiteral("blackout") }, { kFade, QStringLiteral("fadestop:3") },
        { kClear, QStringLiteral("clear") }, { kBlind, QStringLiteral("blind") },
        { kFlash, QStringLiteral("flash:%1").arg(show.front->id()) }, { kNext, QStringLiteral("song-next") },
        { kPrev, QStringLiteral("song-prev") }, { kSubGo, QStringLiteral("subgo") },
        { kStore, QStringLiteral("store") }, { kTap, QStringLiteral("tap:0") },
        { kJump, QStringLiteral("cue:%1").arg(show.cues.at(4)) } };
    for (const auto &j : jobs)
    {
        QString why;
        QVERIFY2(maps.applyJob(0, j.first, j.second, &why), qPrintable(j.second + QStringLiteral(": ") + why));
    }
    settle();
    QCOMPARE(maps.view(0)->jobText(kBlackout), QStringLiteral("Blackout"));

    /* Blackout (Q369): in Design one press goes on, the next off; in
       Operate (the default guard) it is held for the hold, and a tap does
       nothing and says so. */
    QCOMPARE(m_doc->mode(), Doc::Design);
    QCOMPARE(cm->controlLamp(0, kBlackout), ControlMap::LampStandby);
    QVERIFY(apc.tap(key(kBlackout)));
    settle();
    QVERIFY2(iom->blackout(), "one press in Design made no blackout");
    QTRY_COMPARE(cm->controlLamp(0, kBlackout), ControlMap::LampRunning);
    QVERIFY(apc.tap(key(kBlackout)));
    settle();
    QVERIFY(!iom->blackout());
    BlackoutKeyGuard *guard = cm->blackoutGuard();
    /* Well past the tap's 40 ms: on a loaded machine the test's own wait
       ran past a 150 ms hold, so its "tap" was a hold (val, Intel, 12-24). */
    guard->setHoldMs(600);
    QSignalSpy guardSaid(guard, &BlackoutKeyGuard::said);
    m_doc->setMode(Doc::Operate);
    settle();
    QVERIFY(apc.tap(key(kBlackout)));
    QTest::qWait(700);
    QVERIFY2(!iom->blackout(), "a single press in Operate made a blackout");
    QVERIFY2(saidContains(guardSaid, QStringLiteral("let go too soon")), "the refusal was not said");
    QVERIFY(apc.press(key(kBlackout)));
    QTRY_VERIFY2(iom->blackout(), "held in Operate, no blackout");
    QVERIFY(apc.release(key(kBlackout)));
    settle();
    QVERIFY(iom->blackout());
    QVERIFY(apc.press(key(kBlackout)));
    QTRY_VERIFY(!iom->blackout());
    QVERIFY(apc.release(key(kBlackout)));
    settle();
    m_doc->setMode(Doc::Design);
    guard->setHoldMs(BlackoutKeyGuard::kHoldMs);
    settle();

    // Clear the selection: alone nothing, with Shift the selection goes.
    m_doc->programmer()->setProgrammerSelection({ show.dimmer->id() });
    settle();
    // The lamp rule: alone it does nothing, so it is dark; lit on the Shift layer.
    QCOMPARE(cm->controlLamp(0, kClear), ControlMap::LampOff);
    QVERIFY(apc.press(shift));
    settle();
    QTRY_COMPARE(cm->controlLamp(0, kClear), ControlMap::LampStandby);
    QVERIFY(apc.release(shift));
    settle();
    QTRY_COMPARE(cm->controlLamp(0, kClear), ControlMap::LampOff);
    QVERIFY(apc.tap(key(kClear)));
    settle();
    QCOMPARE(m_doc->programmer()->programmerSelection().size(), 1);
    shiftTap(kClear);
    QVERIFY(m_doc->programmer()->programmerSelection().isEmpty());
    QTRY_COMPARE(cm->controlLamp(0, kClear), ControlMap::LampOff);

    // Fade and stop: alone nothing; with Shift, the toolbar's Fade and stop.
    fired.clear();
    QVERIFY(apc.tap(key(kFade)));
    settle();
    QVERIFY(!saidContains(fired, QStringLiteral("Fade and stop")));
    shiftTap(kFade);
    QVERIFY2(saidContains(fired, QStringLiteral("over 3 s")), "Shift+key did not fade and stop");

    // Blind: one press, on; again, off (no Shift: it never darkens a live show).
    QVERIFY(apc.tap(key(kBlind)));
    settle();
    QVERIFY(cm->blindIsOn());
    QTRY_COMPARE(cm->controlLamp(0, kBlind), ControlMap::LampRunning);
    QVERIFY(apc.tap(key(kBlind)));
    settle();
    QVERIFY(!cm->blindIsOn());

    // Flash a group: its dimmer at full while held, back when let go.
    QCOMPARE(outAt(m_doc, 0), 0);
    QVERIFY(apc.press(key(kFlash)));
    settle();
    QVERIFY(cm->isFlashing(show.front->id()));
    QCOMPARE(outAt(m_doc, 0), 255);
    QTRY_COMPARE(cm->controlLamp(0, kFlash), ControlMap::LampRunning);
    QVERIFY(apc.release(key(kFlash)));
    settle();
    QVERIFY(!cm->isFlashing(show.front->id()));
    QCOMPARE(outAt(m_doc, 0), 0);

    // Next and Previous song: the song's first cue on standby, never played.
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(m_doc->showTree()->cueList(show.list)->chaser));
    QVERIFY(chaser != nullptr);
    QCOMPARE(chaser->stepsCount(), 5);
    QCOMPARE(sc->standbyStep(chaser), 0);
    QVERIFY(apc.tap(key(kNext)));
    settle();
    QCOMPARE(sc->standbyStep(chaser), 2);
    QVERIFY(!chaser->isRunning());
    QVERIFY(apc.tap(key(kNext)));
    settle();
    QCOMPARE(sc->standbyStep(chaser), 4);
    QTRY_COMPARE(cm->controlLamp(0, kNext), ControlMap::LampOff);     // the last song: none after it
    QVERIFY(apc.tap(key(kPrev)));
    settle();
    QCOMPARE(sc->standbyStep(chaser), 2);

    // Sub GO: the one run path (here it says the list isn't playing).
    handled.clear();
    QVERIFY(apc.tap(key(kSubGo)));
    settle();
    QVERIFY2(saidContains(handled, QStringLiteral("SUB GO")), "Sub GO did not reach ShowControl");

    // Jump to cue: GO that cue.
    handled.clear();
    QVERIFY(apc.tap(key(kJump)));
    settle();
    QVERIFY2(saidContains(handled, QStringLiteral("GO")), "the jump did not reach ShowControl");

    // Edit Live's Store: Edit Live is off here, and it says so.
    blocked.clear();
    QVERIFY(apc.tap(key(kStore)));
    settle();
    QVERIFY2(saidContains(blocked, QStringLiteral("Edit Live")), "Store did not reach Edit Live");
    QCOMPARE(cm->controlLamp(0, kStore), ControlMap::LampOff);

    /* Tap: three taps a quarter second apart are 240 BPM. The master's
       clock is stepped a quarter second between taps, each tap waited for:
       timed by the wall clock, a slow CI runner stretched the gaps (159.6
       BPM seen). */
    SpeedMasters *sm = m_doc->speedMasters();
    QVERIFY(qAbs(sm->bpm(0) - 120.0) < 1.0);
    qint64 tapNs = 0;
    sm->setClock([&tapNs]() { return tapNs; });
    auto realClock = qScopeGuard([sm]() { sm->setClock({}); });
    QSignalSpy tapped(sm, &SpeedMasters::changed);
    for (int i = 0; i < 3; ++i)
    {
        const int before = int(tapped.count());
        QVERIFY(apc.tap(key(kTap), 20));
        settle();
        QTRY_VERIFY(tapped.count() > before);
        tapNs += 250000000;
    }
    QVERIFY2(qAbs(sm->bpm(0) - 240.0) < 0.01, qPrintable(QString::number(sm->bpm(0))));
    sm->setClock({});
    realClock.dismiss();

    // The faders, in Operate (in Design the Build page has them).
    m_doc->setMode(Doc::Operate);
    settle();
    const quint32 kLevel = 4103, kSpeed = 8199, kSize = 12295;
    QVERIFY(maps.applyJob(0, kLevel, QStringLiteral("level:%1").arg(show.front->id())));
    QVERIFY(maps.applyJob(0, kSpeed, QStringLiteral("speed:0")));
    QVERIFY(maps.applyJob(0, kSize, QStringLiteral("size")));
    QVERIFY(show.front->hasMaster());
    // A group's level: picked up at the group's (full), then it follows.
    QVERIFY(apc.set(key(kLevel), 127));
    settle();
    QVERIFY(apc.set(key(kLevel), 64));
    settle();
    QVERIFY2(qAbs(int(show.front->masterLevel()) - 128) <= 2, qPrintable(QString::number(show.front->masterLevel())));
    QVERIFY(apc.set(key(kLevel), 0));
    settle();
    QCOMPARE(int(show.front->masterLevel()), 0);
    // The effects' speed: picked up at the middle (as set), the top twice it.
    QVERIFY(apc.set(key(kSpeed), 64));
    settle();
    QVERIFY(apc.set(key(kSpeed), 127));
    settle();
    QVERIFY2(sm->rate(0) > 1.9, qPrintable(QString::number(sm->rate(0))));
    // The effects' size: picked up at the top (as made), half way is half.
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    QVERIFY(runner != nullptr);
    QVERIFY(apc.set(key(kSize), 127));
    settle();
    QVERIFY(apc.set(key(kSize), 64));
    settle();
    QVERIFY2(qAbs(runner->sizeMaster() - 0.5f) < 0.02f, qPrintable(QString::number(runner->sizeMaster())));
    // The rate moved elsewhere (the screen): the fader at the top waits to be
    // picked up, and says where to move it.
    sm->setRate(0, 1.0);
    blocked.clear();
    QVERIFY(apc.set(key(kSpeed), 120));
    settle();
    QVERIFY2(qAbs(sm->rate(0) - 1.0) < 0.01, "the speed jumped to a fader that was somewhere else");
    QVERIFY2(saidContains(blocked, QStringLiteral("50%")), "the pick-up was not said");
}

void SurfaceMap_Test::aFlashLeavesMachineryAlone()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    const JobShow show = jobShow(m_doc);
    // In the group beside the dimmer: a kabuki drop, the house lights' relay,
    // a curtain and a flame (each a one-channel dimmer, as often patched).
    const QList<Fixture::Behaviour> kinds = { Fixture::OneShotBehaviour, Fixture::SwitchBehaviour,
                                              Fixture::MachineryBehaviour, Fixture::HazardBurstBehaviour };
    for (int i = 0; i < kinds.size(); ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QStringLiteral("Thing %1").arg(i));
        f->setAddress(quint32(i + 1));
        f->setUniverse(0);
        f->setChannels(1);
        m_doc->addFixture(f);
        f->setBehaviourSetting(kinds.at(i));
        show.front->assignFixture(f->id());
    }
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kClip11, ControlMap::job(ControlMap::FlashGroupTarget, show.front->id()),
                     ControlMap::Momentary });
    m_doc->setMode(Doc::Operate);
    settle();
    QVERIFY(apc.press(QStringLiteral("#%1").arg(kClip11)));
    settle();
    QVERIFY(cm->isFlashing(show.front->id()));
    QCOMPARE(outAt(m_doc, 0), 255);         // the light flashes
    for (int i = 0; i < kinds.size(); ++i)
        QVERIFY2(outAt(m_doc, i + 1) == 0, qPrintable(QStringLiteral("a Flash drove behaviour %1").arg(int(kinds.at(i)))));
    QVERIFY(apc.release(QStringLiteral("#%1").arg(kClip11)));
    settle();
}

void SurfaceMap_Test::theEmergencyStopEndsAFlash()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    const JobShow show = jobShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kClip11, ControlMap::job(ControlMap::FlashGroupTarget, show.front->id()),
                     ControlMap::Momentary });
    m_doc->setMode(Doc::Operate);
    settle();
    const QString flash = QStringLiteral("#%1").arg(kClip11);
    QVERIFY(apc.press(flash));
    settle();
    QCOMPARE(outAt(m_doc, 0), 255);
    // ALL OFF while the key is still held: everything is off, the Flash too.
    QVERIFY(m_doc->showControl()->allOff(ShowControl::RouteOther));
    settle();
    QCoreApplication::processEvents();
    QVERIFY2(!cm->isFlashing(show.front->id()), "the Flash outlived the emergency stop");
    QCOMPARE(outAt(m_doc, 0), 0);
    // Its release lets go of nothing; a new press flashes again.
    QVERIFY(apc.release(flash));
    settle();
    QCOMPARE(outAt(m_doc, 0), 0);
    QVERIFY(apc.press(flash));
    settle();
    QCOMPARE(outAt(m_doc, 0), 255);
    QVERIFY(apc.release(flash));
    settle();
}

void SurfaceMap_Test::aShiftHeldAcrossAReplugIsNoShift()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    ControlMap *cm = m_doc->controlMap();
    cm->setDumpWindowMs(0);         // no dump to wait out: every press after the replug counts
    // A Shift+ job (Blackout is the Blackout key guard's since Q369).
    const JobShow show = jobShow(m_doc);
    m_doc->programmer()->setProgrammerSelection({ show.dimmer->id() });
    cm->setBinding({ 0, kClip11, ControlMap::job(ControlMap::ClearSelectionTarget), ControlMap::StartOnly });
    settle();
    const QString shift = QStringLiteral("#226");
    QVERIFY(apc.press(shift));
    settle();
    QVERIFY(cm->isShiftHeld(0));
    // The cable pulled with Shift down: its release never comes.
    QVERIFY(apc.unplug());
    settle();
    QVERIFY(apc.replug());
    settle();
    QVERIFY2(!cm->isShiftHeld(0), "a Shift held as the board went away is still held");
    QVERIFY(apc.tap(QStringLiteral("#%1").arg(kClip11)));
    settle();
    QVERIFY2(!m_doc->programmer()->programmerSelection().isEmpty(), "one press cleared the selection after a replug");
}

void SurfaceMap_Test::aBlackoutJobInTheReplugDumpDoesNothing()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, kClip11, ControlMap::job(ControlMap::BlackoutTarget), ControlMap::Toggle });
    settle();
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QString pad = QStringLiteral("#%1").arg(kClip11);
    // Design (one press) and Operate (held): the dump's "held" is neither.
    for (Doc::Mode mode : { Doc::Design, Doc::Operate })
    {
        m_doc->setMode(mode);
        settle();
        QVERIFY2(SurfaceScenarios::unplugReplug(&apc, { { pad, 127 } }), qPrintable(apc.lastError()));
        settle();
        QTest::qWait(1500);
        settle();
        QVERIFY2(!iom->blackout(), "a Blackout key held in the replug dump made a blackout");
        QVERIFY(!cm->blackoutGuard()->isArming());
        QVERIFY(apc.release(pad));
        settle();
    }
    // A release, then a fresh press: that counts (Operate: held).
    cm->blackoutGuard()->setHoldMs(150);
    QTest::qWait(600);              // the dump window over
    QVERIFY(apc.press(pad));
    QTRY_VERIFY2(iom->blackout(), "a fresh press after the replug made no blackout");
    QVERIFY(apc.release(pad));
    settle();
    iom->setBlackout(false);
}

void SurfaceMap_Test::aGuardedJobOnTheShiftKeyNeverFires()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    ControlMap *cm = m_doc->controlMap();
    // As a show file or a Learn could give it: Blackout on the Shift key.
    cm->setBinding({ 0, 226, ControlMap::job(ControlMap::BlackoutTarget), ControlMap::Toggle });
    m_doc->setMode(Doc::Operate);
    settle();
    QVERIFY(apc.tap(QStringLiteral("#226")));
    settle();
    QVERIFY2(!m_doc->inputOutputMap()->blackout(), "the Shift key alone made a blackout");
    QCOMPARE(cm->lamp(cm->bindingsOn(0, 226).first()), ControlMap::LampOff);
}

void SurfaceMap_Test::aGroupLevelFaderPicksUpFirst()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    const JobShow show = jobShow(m_doc);
    ControlMap *cm = m_doc->controlMap();
    cm->setDumpWindowMs(0);
    // A master used once, then turned off: its old level is not the group's now.
    show.front->setMaster(true);
    show.front->setMasterLevel(40);
    show.front->setMaster(false);
    m_doc->setMode(Doc::Operate);
    settle();
    const quint32 kLevel = 4103;
    cm->setBinding({ 0, kLevel, ControlMap::job(ControlMap::GroupLevelTarget, show.front->id()),
                     ControlMap::StartOnly });
    settle();
    QVERIFY(show.front->hasMaster());
    QVERIFY2(show.front->masterLevel() == 255, "giving the job moved the group");
    const QString fader = QStringLiteral("#%1").arg(kLevel);
    // A fader parked at the bottom, brushed: the group stays at full.
    QVERIFY(apc.set(fader, 1));
    settle();
    QVERIFY2(show.front->masterLevel() == 255, qPrintable(QString::number(show.front->masterLevel())));
    // Brought up to the group, it is picked up and follows, both ways.
    QVERIFY(apc.set(fader, 127));
    settle();
    QVERIFY(apc.set(fader, 64));
    settle();
    QVERIFY2(qAbs(int(show.front->masterLevel()) - 128) <= 2, qPrintable(QString::number(show.front->masterLevel())));
    // The board goes away and comes back with the fader elsewhere: it waits again.
    cm->setDumpWindowMs(500);
    QVERIFY(apc.unplug());
    settle();
    QVERIFY(apc.replug({ { fader, 0 } }));
    settle();
    QVERIFY2(qAbs(int(show.front->masterLevel()) - 128) <= 2, "a replug's dump moved the group");
}

void SurfaceMap_Test::effectSizeComesBackWhenItsFaderGoes()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    ControlMap *cm = m_doc->controlMap();
    m_doc->setMode(Doc::Operate);
    settle();
    const quint32 kSize = 12295;
    const ControlMap::Binding b{ 0, kSize, ControlMap::job(ControlMap::EffectSizeTarget), ControlMap::StartOnly };
    cm->setBinding(b);
    settle();
    const QString fader = QStringLiteral("#%1").arg(kSize);
    QVERIFY(apc.set(fader, 127));
    settle();
    QVERIFY(apc.set(fader, 32));
    settle();
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    QVERIFY(runner != nullptr);
    QVERIFY(runner->sizeMaster() < 0.5f);
    // The fader given no job: nothing left to bring the effects back.
    QVERIFY(cm->removeBinding(b.target));
    settle();
    QVERIFY2(qFuzzyCompare(runner->sizeMaster(), 1.0f), qPrintable(QString::number(runner->sizeMaster())));
}

void SurfaceMap_Test::theBoardJobsRoundTripThroughTheShowFile()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    const JobShow show = jobShow(m_doc);
    SurfaceMaps maps(m_doc);
    settle();
    const quint32 g = show.front->id();
    /* As an older show keeps them (board jobs in its file, from before the
       console jobs were this computer's, Q431): every type still reads and
       writes as it was. */
    using CM = ControlMap;
    const QList<QPair<quint32, CM::Target>> jobs = {
        { kClip11, CM::job(CM::BlackoutTarget) }, { kClip11 + 1, CM::job(CM::FadeStopTarget, 10) },
        { kClip11 + 2, CM::job(CM::ClearSelectionTarget) }, { kClip11 + 3, CM::job(CM::BlindTarget) },
        { kClip11 + 4, CM::job(CM::FlashGroupTarget, g) }, { kClip11 + 5, CM::job(CM::NextSongTarget) },
        { kClip11 + 6, CM::job(CM::PreviousSongTarget) }, { kClip11 + 7, CM::job(CM::SubGoTarget) },
        { 128 + 24, CM::job(CM::EditLiveStoreTarget) }, { 128 + 25, CM::job(CM::TapTarget, 1) },
        { 128 + 26, CM::cue(show.cues.at(2)) },
        { 4103, CM::job(CM::GroupLevelTarget, g) }, { 8199, CM::job(CM::EffectSpeedTarget, 2) },
        { 12295, CM::job(CM::EffectSizeTarget) } };
    ControlMap *cm = m_doc->controlMap();
    for (const auto &j : jobs)
        cm->setBinding(CM::Binding(0, j.first, j.second, CM::modesFor(j.second.type).first()));
    const QList<ControlMap::Binding> before = cm->bindings();
    QCOMPARE(before.size(), jobs.size());

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    w.writeStartDocument();
    QVERIFY(cm->saveXML(&w));
    w.writeEndDocument();
    buffer.close();
    // Every type by its own name in the file.
    for (const char *t : { "Blackout", "FadeStop", "ClearSelection", "Blind", "FlashGroup", "NextSong",
                           "PreviousSong", "SubGo", "EditLiveStore", "Tap", "GroupLevel", "EffectSpeed", "EffectSize" })
        QVERIFY2(buffer.data().contains(QByteArray("Target=\"") + t + "\""), t);

    cm->reset();
    QVERIFY(cm->bindings().isEmpty());
    QXmlStreamReader r(buffer.data());
    r.readNextStartElement();
    QVERIFY(cm->loadXML(r));
    QCOMPARE(cm->bindings(), before);
    settle();
    // And they are the board's jobs again.
    QCOMPARE(maps.view(0)->jobText(kClip11), QStringLiteral("Blackout"));
    QVERIFY(maps.view(0)->jobText(kClip11 + 2).startsWith(QStringLiteral("Shift+")));
    QCOMPARE(cm->targetName(ControlMap::job(ControlMap::FadeStopTarget, 10)), QStringLiteral("Fade and stop (10 s)"));
}

void SurfaceMap_Test::jobPickerShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    const QString prefix = qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"));
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    const JobShow show = jobShow(m_doc);
    FixtureGroup *back = new FixtureGroup(m_doc);
    back->setName(QStringLiteral("Back"));
    m_doc->addFixtureGroup(back);
    settle();
    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (const QSize &size : sizes)
    {
        QScrollArea scroll;
        scroll.setWidgetResizable(true);
        ControlSurfacesPanel *hub = new ControlSurfacesPanel(m_doc);
        scroll.setWidget(hub);
        scroll.resize(size.width() - 240, size.height() - 120);
        scroll.show();
        settle();
        SurfaceMaps *maps = hub->surfaceMaps();
        if (size == sizes.first())
        {
            QVERIFY(maps->applyJob(0, kClip11, QStringLiteral("blackout")));
            QVERIFY(maps->applyJob(0, kClip11 + 1, QStringLiteral("flash:%1").arg(show.front->id())));
            QVERIFY(maps->applyJob(0, kClip11 + 2, QStringLiteral("song-next")));
            QVERIFY(maps->applyJob(0, kClip11 + 3, QStringLiteral("fadestop:5")));
            QVERIFY(maps->applyJob(0, 24583, QStringLiteral("level:%1").arg(show.front->id())));
        }
        maps->showMap(0);
        settle();
        const QString tag = QStringLiteral("%1x%2").arg(size.width()).arg(size.height());
        QVERIFY(scroll.grab().save(QStringLiteral("%1/%2-jobs-map-%3.png").arg(dir, prefix, tag)));
        // A key's picker, then its Flash a group submenu, then a fader's.
        std::unique_ptr<QMenu> menu(maps->jobMenu(0, kClip11 + 1));
        QVERIFY(menu != nullptr);
        menu->popup(scroll.mapToGlobal(QPoint(40, 40)));
        settle();
        QVERIFY(menu->grab().save(QStringLiteral("%1/%2-jobs-picker-key-%3.png").arg(dir, prefix, tag)));
        for (QAction *a : menu->actions())
            if (a->menu() != nullptr && a->text().startsWith(QStringLiteral("Flash a Group")))
            {
                a->menu()->popup(scroll.mapToGlobal(QPoint(300, 80)));
                settle();
                QVERIFY(a->menu()->grab().save(QStringLiteral("%1/%2-jobs-picker-flash-%3.png").arg(dir, prefix, tag)));
                a->menu()->close();
            }
        menu->close();
        std::unique_ptr<QMenu> fader(maps->jobMenu(0, 24583));
        QVERIFY(fader != nullptr);
        fader->popup(scroll.mapToGlobal(QPoint(40, 40)));
        settle();
        QVERIFY(fader->grab().save(QStringLiteral("%1/%2-jobs-picker-fader-%3.png").arg(dir, prefix, tag)));
        fader->close();
        while (QWidget *pop = QApplication::activePopupWidget())
            pop->close();
    }
}

void SurfaceMap_Test::aBoardsNameShowsItsRatings()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
        QDir().mkpath(dir);
    const QString prefix = qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"));
    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (const QSize &size : sizes)
    {
        QScrollArea scroll;
        scroll.setWidgetResizable(true);
        ControlSurfacesPanel *hub = new ControlSurfacesPanel(m_doc);
        scroll.setWidget(hub);
        scroll.resize(size.width() - 240, size.height() - 120);
        scroll.show();
        settle();
        SurfaceMaps *maps = hub->surfaceMaps();
        maps->showMap(0);
        settle();
        QLabel *title = maps->findChild<QLabel *>(QStringLiteral("surfaceMapTitle0"));
        QVERIFY(title != nullptr);
        // A visible pointer to them, next to the name.
        QVERIFY2(title->text().contains(QStringLiteral(">Ratings</a>")), qPrintable(title->text()));
        const QString tip = title->toolTip();
        QVERIFY2(tip.contains(QStringLiteral("APC40 mkII")), qPrintable(tip));
        QVERIFY2(tip.contains(QStringLiteral("Cue list")) && tip.contains(QStringLiteral("40 RGB pads")), qPrintable(tip));
        QVERIFY(tip.contains(QStringLiteral("Not for")) && tip.contains(QStringLiteral("Timeline")));
        if (dir.isEmpty())
            continue;
        const QString tag = QStringLiteral("%1x%2").arg(size.width()).arg(size.height());
        QVERIFY(scroll.grab().save(QStringLiteral("%1/%2-ratings-map-%3.png").arg(dir, prefix, tag)));
        // The tooltip, drawn as the tool tip draws it.
        QLabel pop(tip, nullptr, Qt::ToolTip);
        pop.setTextFormat(Qt::RichText);
        pop.setMargin(4);
        pop.setFrameShape(QFrame::Box);
        pop.adjustSize();
        pop.show();
        settle();
        QVERIFY(pop.grab().save(QStringLiteral("%1/%2-ratings-tooltip-%3.png").arg(dir, prefix, tag)));
        pop.close();
    }
}

void SurfaceMap_Test::keyLabelsAtTheRealKeySizes()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    const SurfaceLayout &layout = mv->layout();
    QVERIFY(layout.unitMm() > 0);
    const QList<SurfaceKeyLabels::Page> pages = SurfaceKeyLabels::pages(mv);
    QCOMPARE(pages.size(), int(m_doc->controlMap()->surfacePages()->pageSet(0).pages().size()));
    QVERIFY(!pages.isEmpty());
    // Only keys and pads, at the size measured off the board, else the drawing's in millimetres.
    int keys = 0;
    for (const SurfaceLayout::Control &c : layout.controls())
        if (c.kind == SurfaceLayout::Button || c.kind == SurfaceLayout::Pad)
            ++keys;
    QCOMPARE(pages.first().keys.size(), keys);
    for (const SurfaceKeyLabels::Key &k : pages.first().keys)
    {
        const SurfaceLayout::Control &c = ctl(layout, k.channel);
        if (layout.keySizeIndex(c) < 0)     // a key the layout has no measured size for
            QCOMPARE(k.mm.width(), c.rect.width() * layout.unitMm());
        QVERIFY(k.mm.width() > 5 && k.mm.height() > 5);
    }
    // A page says its own jobs: the page key of Beam is on the Beam page.
    const PageSet set = m_doc->controlMap()->surfacePages()->pageSet(0);
    for (int p = 0; p < pages.size(); ++p)
        for (const SurfaceKeyLabels::Key &k : pages.at(p).keys)
            if (set.labels(p).contains(k.channel))
                QCOMPARE(k.text, set.labels(p).value(k.channel));
    // The desk's PLAY says GO on every page.
    for (const SurfaceKeyLabels::Page &pg : pages)
        for (const SurfaceKeyLabels::Key &k : pg.keys)
            if (k.channel == kPlay)
                QCOMPARE(k.text, QStringLiteral("GO"));

    // The sheet is a PDF.
    QTemporaryDir out;
    const QString pdf = out.filePath(QStringLiteral("sheet.pdf"));
    QString error;
    QVERIFY2(SurfaceKeyLabels::writeSheet(pdf, QStringLiteral("APC40 mkII"), pages, &error), qPrintable(error));
    QFile f(pdf);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray head = f.read(8);
    QVERIFY2(head.startsWith("%PDF"), head.constData());
    QVERIFY(f.size() > 2000);
    f.close();

    // Tape: 180 dpi, the tape's printable width high, the key's length long.
    const SurfaceKeyLabels::Key key = pages.first().keys.first();
    for (int mm : SurfaceKeyLabels::tapeWidths())
    {
        const QImage img = SurfaceKeyLabels::tapeLabel(key, mm);
        QCOMPARE(img.height(), int(SurfaceKeyLabels::printableMm(mm) * 180 / 25.4));
        QVERIFY(img.width() >= int(key.mm.width() * 180 / 25.4) - 1);
    }
    QCOMPARE(SurfaceKeyLabels::printableMm(12), 9.0);
    QCOMPARE(SurfaceKeyLabels::printableMm(18), 12.0);
    QCOMPARE(SurfaceKeyLabels::printableMm(24), 18.0);

    // The dialog: the sheet or each tape, the page, the sizes in the units chosen.
    SurfaceKeyLabelsDialog dlg(mv);
    QCOMPARE(dlg.tapeMm(), 0);
    QCOMPARE(dlg.keys().size(), keys * int(pages.size()));
    MeasurementUnits::setPreferredLength(MeasurementUnits::Millimetres);
    QVERIFY2(dlg.sizeLine().contains(QStringLiteral("mm")), qPrintable(dlg.sizeLine()));
    dlg.setTapeMm(12);
    MeasurementUnits::setPreferredLength(MeasurementUnits::Feet);
    dlg.setTapeMm(24);
    dlg.setTapeMm(12);
    QVERIFY2(!dlg.sizeLine().contains(QStringLiteral("mm")), qPrintable(dlg.sizeLine()));   // feet and inches, as Settings says
    QVERIFY(dlg.sizeLine().contains(QStringLiteral("dpi")));
    QStringList made;
    QVERIFY2(dlg.savePngs(out.filePath(QStringLiteral("png")), &made, &error), qPrintable(error));
    QCOMPARE(made.size(), dlg.keys().size());
    QVERIFY(QImage(made.first()).height() == int(SurfaceKeyLabels::printableMm(12) * 180 / 25.4));
    const QString tapePdf = out.filePath(QStringLiteral("tape.pdf"));
    QVERIFY2(dlg.savePdf(tapePdf, &error), qPrintable(error));
    QVERIFY(QFile(tapePdf).size() > 2000);
    MeasurementUnits::setPreferredLength(MeasurementUnits::Feet);
}

void SurfaceMap_Test::theKeyLabelsDialogOffersTheBoardsLabels()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice pmj(m_doc, m_stub, QStringLiteral("PMJ Black 1"), 1, kPmj, profile("PMJ-Black-1.qxi"));
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    QTemporaryDir out;
    QString error;
    auto mediaBox = [&](const QString &path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            return 0.0;
        const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("/MediaBox\\s*\\[\\s*0\\s+0\\s+([0-9.]+)")).match(
            QString::fromLatin1(f.readAll()));
        return m.captured(1).toDouble();
    };
    // Frosted pads: on top, or clear ink; the PDF is on the paper chosen.
    {
        SurfaceKeyLabelsDialog dlg(maps.view(0));
        QCOMPARE(dlg.covers(), QList<SurfaceKeyLabels::Cover>({ SurfaceKeyLabels::OnTop, SurfaceKeyLabels::ClearInk }));
        QCOMPARE(dlg.options().cover, SurfaceKeyLabels::OnTop);
        QVERIFY(dlg.options().strips && dlg.options().card);
        QVERIFY(!dlg.stockLine().isEmpty());
        dlg.setPaper(SurfaceKeyLabels::Letter);
        QVERIFY2(dlg.savePdf(out.filePath(QStringLiteral("l.pdf")), &error), qPrintable(error));
        QVERIFY(qAbs(mediaBox(out.filePath(QStringLiteral("l.pdf"))) - 612) < 1.5);
        dlg.setPaper(SurfaceKeyLabels::A4);
        dlg.setCover(SurfaceKeyLabels::ClearInk);
        QCOMPARE(dlg.options().cover, SurfaceKeyLabels::ClearInk);
        QVERIFY2(dlg.savePdf(out.filePath(QStringLiteral("a.pdf")), &error), qPrintable(error));
        QVERIFY(qAbs(mediaBox(out.filePath(QStringLiteral("a.pdf"))) - 595.3) < 1.5);
        // No length in a unit of its own: feet and inches, as Settings says.
        MeasurementUnits::setPreferredLength(MeasurementUnits::Feet);
        QVERIFY2(!dlg.sizeLine().contains(QStringLiteral("mm")) && !dlg.stockLine().contains(QStringLiteral("mm")),
                 qPrintable(dlg.sizeLine()));
    }
    // Caps: clear ink first, and a full cover too.
    {
        SurfaceKeyLabelsDialog dlg(maps.view(1));
        QVERIFY(dlg.covers().contains(SurfaceKeyLabels::FullCover));
        QCOMPARE(dlg.options().cover, SurfaceKeyLabels::ClearInk);
        dlg.setCover(SurfaceKeyLabels::FullCover);
        QVERIFY2(dlg.savePdf(out.filePath(QStringLiteral("c.pdf")), &error), qPrintable(error));
    }
}

void SurfaceMap_Test::keyLabelsDialogShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    const QString prefix = qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"));
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice pmj(m_doc, m_stub, QStringLiteral("PMJ Black 1"), 1, kPmj, profile("PMJ-Black-1.qxi"));
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    const QStringList boards = { QStringLiteral("apc40"), QStringLiteral("pmj") };
    for (int b = 0; b < boards.size(); ++b)
    {
        SurfaceMapView *mv = maps.view(b);
        QVERIFY2(mv != nullptr, qPrintable(boards.at(b)));
        for (const QSize &size : sizes)
        {
            SurfaceKeyLabelsDialog dlg(mv);
            // The dialog as its window gives it: never taller than the screen it is on.
            dlg.resize(dlg.sizeHint().boundedTo(QSize(size.width() - 200, size.height() - 160)));
            dlg.show();
            settle();
            QVERIFY(dlg.grab().save(QStringLiteral("%1/%2-keylabels-%3-%4x%5.png")
                                        .arg(dir, prefix, boards.at(b)).arg(size.width()).arg(size.height())));
            dlg.setTapeMm(12);
            settle();
            QVERIFY(dlg.grab().save(QStringLiteral("%1/%2-keylabels-%3-tape-%4x%5.png")
                                        .arg(dir, prefix, boards.at(b)).arg(size.width()).arg(size.height())));
        }
    }
}

void SurfaceMap_Test::theMapScrollsRatherThanClips()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    const QSize min = mv->minimumSizeHint();
    QVERIFY(min.width() >= int(mv->layout().size().width() * SurfaceMapView::kMinCell));
    // At its smallest every control is inside the widget.
    mv->resize(min.width(), mv->heightForWidth(min.width()));
    for (const SurfaceLayout::Control &c : mv->layout().controls())
        QVERIFY2(mv->rect().contains(mv->cellRect(c.channel)), qPrintable(c.face));
    // A narrow page scrolls sideways: the map is never squeezed below it.
    QScrollArea scroll;
    scroll.setWidgetResizable(true);
    scroll.setWidget(&maps);
    scroll.resize(400, 400);
    scroll.show();
    settle();
    QVERIFY(mv->width() >= min.width());
    QVERIFY(scroll.horizontalScrollBar()->maximum() > 0);
    scroll.takeWidget();
}

namespace
{
QAction *menuAction(QMenu *menu, const QString &name)
{
    for (QAction *a : menu->findChildren<QAction *>())
        if (a->objectName() == name)
            return a;
    for (QAction *a : menu->actions())
        if (a->objectName() == name)
            return a;
    return nullptr;
}
}

void SurfaceMap_Test::aDawRunningTurnsTheChipYellow()
{
    m_stub->m_hasFeedback = true;
    auto restore = qScopeGuard([this]() { m_stub->m_hasFeedback = false; });
    SurfaceSetup *ss = m_doc->surfaceSetup();
    QStringList processes{ QStringLiteral("Finder"), QStringLiteral("Dock") };
    ss->setProcessLister([&processes]() { return processes; });
    ss->setDawCheckMs(30);
    // No board a DAW grabs: no process list is read at all.
    const int before = ss->dawChecks();
    ss->checkDaws();
    QCOMPARE(ss->dawChecks(), before);

    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 0, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    QCOMPARE(SurfaceSetup::dawProtocolOf(QStringLiteral("iCON P1-M")), QStringLiteral("Mackie Control"));
    QCOMPARE(SurfaceSetup::dawProtocolOf(QStringLiteral("Behringer X-Touch Extender")), QStringLiteral("Mackie Control"));
    QCOMPARE(SurfaceSetup::dawProtocolOf(QStringLiteral("Behringer BCF2000 in Mackie Control Mode")),
             QStringLiteral("Mackie Control"));
    // The X-Touch Mini and Compact in their standard mode: plain notes and CCs, no DAW grabs them.
    QVERIFY(SurfaceSetup::dawProtocolOf(QStringLiteral("Behringer X-Touch Compact")).isEmpty());
    QVERIFY(SurfaceSetup::dawProtocolOf(QStringLiteral("Behringer X-Touch Mini")).isEmpty());
    QVERIFY(SurfaceSetup::dawProtocolOf(QStringLiteral("Akai APC40 mkII")).isEmpty());
    QWidget host;
    host.resize(1024, 40);
    QVBoxLayout *lay = new QVBoxLayout(&host);
    SurfaceChips *chips = new SurfaceChips(m_doc, &host);
    lay->addWidget(chips, 0, Qt::AlignRight);
    settle();
    QToolButton *chip = chips->chip();
    QVERIFY(chip != nullptr);
    const QString text = chip->text();
    QVERIFY(ss->dawWarning(0).isEmpty());
    QVERIFY(!chip->property("dawWarning").toBool());

    // Logic Pro starts: found within the check's few seconds (here 30 ms).
    processes << QStringLiteral("Logic Pro X");
    QTRY_VERIFY_WITH_TIMEOUT(!ss->dawWarning(0).isEmpty(), 2000);
    QCOMPARE(ss->dawWarning(0),
             QStringLiteral("P1-M: Logic Pro is running and may also drive this board. Quit it, or remove the "
                            "board in Logic Pro's Control Surfaces Setup."));
    settle();
    chip = chips->chip();
    QCOMPARE(chips->state(), SurfaceChips::Conflict);
    QCOMPARE(chip->property("surfaceState").toString(), QStringLiteral("conflict"));
    // Yellow, the sign ahead and the app's name after the same words: never colour alone.
    QCOMPARE(chip->text(), SurfaceChips::warningGlyph() + QStringLiteral(" ") + text + QStringLiteral(" · Logic Pro"));
    // A second one: counted, so the chip stays short.
    processes << QStringLiteral("MainStage");
    QTRY_COMPARE_WITH_TIMEOUT(chips->sharedWithText(), QStringLiteral(" · Logic Pro +1"), 2000);
    processes.removeLast();
    QTRY_COMPARE_WITH_TIMEOUT(chips->sharedWithText(), QStringLiteral(" · Logic Pro"), 2000);
    chip = chips->chip();
    QVERIFY2(chip->styleSheet().contains(QStringLiteral("#f2c230")), qPrintable(chip->styleSheet()));
    QVERIFY2(chip->toolTip().contains(ss->dawWarning(0)), qPrintable(chip->toolTip()));
    QVERIFY2(ss->boardLog()->text(0).contains(QStringLiteral("Logic Pro is running")),
             qPrintable(ss->boardLog()->text(0)));
    // Windows' names and the others are known too.
    QCOMPARE(SurfaceSetup::dawsIn({ QStringLiteral("Ableton Live 12 Suite.exe"), QStringLiteral("REAPER.exe"),
                                    QStringLiteral("Cubase14.exe"), QStringLiteral("Live") }).size(), 3);
    QVERIFY(SurfaceSetup::dawsIn({ QStringLiteral("LiveSync"), QStringLiteral("logicd") }).isEmpty());
    // A DAW's helpers are not the DAW (dink, 2026-12-03: Logic closed, its
    // Finder thumbnail extension still running, the FaderPort said Logic).
    QVERIFY(SurfaceSetup::dawsIn({ QStringLiteral("LogicProThumbnailExtension"),
                                   QStringLiteral("Logic Pro Crash Reporter"),
                                   QStringLiteral("Ableton Live 12 Suite Helper"),
                                   QStringLiteral("Pro Tools Agent"), QStringLiteral("Cubase14 Updater.exe") }).isEmpty());
    QCOMPARE(SurfaceSetup::dawsIn({ QStringLiteral("LogicProThumbnailExtension"), QStringLiteral("Logic Pro") }).size(), 1);
    QCOMPARE(SurfaceSetup::dawsIn({ QStringLiteral("Logic Pro X") }).size(), 1);

    if (!qEnvironmentVariableIsEmpty("QLC_SHOT_DIR"))
    {
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        QDir().mkpath(dir);
        const QPalette light = host.palette();
        QPalette dark = light;
        dark.setColor(QPalette::Window, QColor(0x2b, 0x2b, 0x2b));
        dark.setColor(QPalette::WindowText, QColor(0xe6, 0xe6, 0xe6));
        dark.setColor(QPalette::Button, QColor(0x3a, 0x3a, 0x3a));
        dark.setColor(QPalette::ButtonText, QColor(0xe6, 0xe6, 0xe6));
        for (int w : { 1024, 1440, 1920 })
            for (bool isDark : { false, true })
            {
                host.setPalette(isDark ? dark : light);
                host.setAutoFillBackground(true);
                host.resize(w, 40);
                host.show();
                settle();
                chips->rebuild();
                settle();
                host.grab().save(QStringLiteral("%1/daw-chip-%2-%3.png").arg(dir).arg(isDark ? "dark" : "light").arg(w));
            }
        host.setPalette(light);
    }

    // Logic quits: the chip is as it was, said in the log.
    processes.removeLast();
    QTRY_VERIFY_WITH_TIMEOUT(ss->dawWarning(0).isEmpty(), 2000);
    settle();
    QCOMPARE(chips->state(), SurfaceChips::Normal);
    QCOMPARE(chips->chip()->text(), text);
    QVERIFY(ss->boardLog()->text(0).contains(QStringLiteral("No DAW that may drive this board is running now.")));
    ss->setProcessLister(nullptr);
}

void SurfaceMap_Test::everyP1mKeyLightsOnItsMap()
{
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 0, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    QVERIFY2(maps.heardLine(0).startsWith(QStringLiteral("Press or move a control")), qPrintable(maps.heardLine(0)));
    int keys = 0, panels = 0;
    for (const SurfaceLayout::Control &c : mv->layout().controls())
    {
        if (c.isFader() || c.turns() || c.kind == SurfaceLayout::Indicator)
            continue;
        QVERIFY2(p1m.tap(QStringLiteral("#%1").arg(c.channel)), qPrintable(p1m.lastError()));
        settle();
        QVERIFY2(mv->isHighlighted(c.channel),
                 qPrintable(QStringLiteral("%1 (channel %2) pressed, not lit on the map").arg(c.face).arg(c.channel)));
        ++keys;
        panels += c.shape == SurfaceLayout::Panel ? 1 : 0;
    }
    QVERIFY2(keys > 40 && panels >= 8, qPrintable(QStringLiteral("%1 keys, %2 panels").arg(keys).arg(panels)));
    QVERIFY2(maps.heardLine(0).startsWith(QStringLiteral("Press or move a control")), qPrintable(maps.heardLine(0)));
    // A note the drawing has no control for (another layer of iMap): named, not silent.
    QVERIFY(p1m.noteOn(1, 120, 127));
    settle();
    QVERIFY2(maps.heardLine(0).startsWith(QStringLiteral("Heard from the board, not on its map:")),
             qPrintable(maps.heardLine(0)));
    // The next press the map knows: the line is the hint again.
    QVERIFY(p1m.tap(QStringLiteral("Play")));
    settle();
    QVERIFY2(maps.heardLine(0).startsWith(QStringLiteral("Press or move a control")), qPrintable(maps.heardLine(0)));
}

void SurfaceMap_Test::sendToBoardAgainPutsTheP1mRight()
{
    m_stub->m_hasFeedback = true;
    auto restore = qScopeGuard([this]() { m_stub->m_hasFeedback = false; });
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 0, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(QStringLiteral("Front"));
    m_doc->addFixtureGroup(g);
    QCOMPARE(giveStrips(m_doc, 0), 1);
    DeskRecord *desk = m_doc->deskRecord();
    const quint32 master = (8u << 12) | 513u;
    desk->rebind();
    QTRY_VERIFY(desk->isLive(DeskRecord::GrandMaster));
    QCOMPARE(desk->binding(DeskRecord::GrandMaster).channel, master);
    m_doc->inputOutputMap()->setGrandMasterValue(180);
    SurfaceChips chips(m_doc);
    settle();
    std::unique_ptr<QMenu> menu(chips.boardMenu(0));
    QAction *again = menuAction(menu.get(), "chipMenuSendAgain");
    QVERIFY(again != nullptr);
    QCOMPARE(again->text(), QStringLiteral("Send to Board Again"));
    // No init on the P1-M, but there is still something to send: enabled.
    QVERIFY(again->isEnabled());
    QVERIFY2(again->toolTip().contains(QStringLiteral("every lamp and motor fader"))
                 && again->toolTip().contains(QStringLiteral("the Grand Master's motor"))
                 && !again->toolTip().contains(QStringLiteral("init")),
             qPrintable(again->toolTip()));
    settle();
    m_stub->m_feedback.clear();
    again->trigger();
    settle();
    QVERIFY2(m_stub->m_feedback.contains(qMakePair(master, uchar(180))), "the Grand Master's motor was not sent again");
    // Fader 1, Front's level, is sent its level again (a lamp sent with force).
    bool fader1 = false;
    for (const auto &f : std::as_const(m_stub->m_feedback))
        fader1 = fader1 || f.first == 513u;
    QVERIFY2(fader1, "the board's motor faders were not sent again");
    QVERIFY2(m_doc->surfaceSetup()->boardLog()->text(0).contains(
                 QStringLiteral("Sent to the board again (asked from its chip): every lamp and motor fader, "
                                "the Grand Master's motor")),
             qPrintable(m_doc->surfaceSetup()->boardLog()->text(0)));
}

void SurfaceMap_Test::theChipMenuDoesWhatTheBoardNeeds()
{
    m_stub->m_hasFeedback = true;
    m_stub->m_acceptShowControl = true;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SurfaceChips chips(m_doc);
    settle();
    QToolButton *mark = chips.menuButton();
    QVERIFY(mark != nullptr);
    QCOMPARE(mark->text(), QStringLiteral("▾"));
    // One board: its name; a click on it opens its map.
    QCOMPARE(chips.chip()->text(), QStringLiteral("APC40"));
    QSignalSpy map(&chips, &SurfaceChips::mapRequested);
    chips.chip()->click();
    QCOMPARE(map.count(), 1);
    QCOMPARE(map.first().first().toUInt(), 0u);

    std::unique_ptr<QMenu> menu(chips.boardMenu(0));
    QVERIFY(menu != nullptr);
    QStringList titles;
    for (QAction *a : menu->actions())
        if (!a->isSeparator())
            titles << a->text();
    QCOMPARE(titles.mid(0, 6), QStringList({ "Map", "Send to Board Again", "Profile", "Feedback", "Lamp Test",
                                             QString::fromUtf8("Board Log…") }));
    QVERIFY2(titles.contains(QStringLiteral("Page")), qPrintable(titles.join('|')));
    QVERIFY2(titles.contains(QStringLiteral("Stop Needs Shift")), qPrintable(titles.join('|')));
    QVERIFY2(!titles.contains(QStringLiteral("Remove from This Show")), "a plugged-in board cannot be removed");
    // Send to Board Again: its Ableton mode, out of its port, and its lamps.
    QAction *again0 = menuAction(menu.get(), "chipMenuSendAgain");
    QVERIFY2(again0->isEnabled() && again0->toolTip().contains(QStringLiteral("init (Ableton mode)"))
                 && again0->toolTip().contains(QStringLiteral("every lamp")),
             qPrintable(again0->toolTip()));
    m_stub->m_showControlSent.clear();
    again0->trigger();
    QCOMPARE(m_stub->m_showControlSent.size(), 1);
    QCOMPARE(QString::fromLatin1(m_stub->m_showControlSent.first().second.toHex(' ')),
             QString("f0 47 7f 29 60 00 04 41 09 00 05 f7"));
    // Profile ▸: the one in use ticked.
    QMenu *prof = menu->findChild<QMenu *>("chipMenuProfile");
    QVERIFY(prof != nullptr);
    QAction *ticked = nullptr;
    for (QAction *a : prof->actions())
        if (a->isChecked())
            ticked = a;
    QVERIFY(ticked != nullptr);
    QCOMPARE(ticked->text(), kApc);
    // Feedback ▸: paired to its own port; None lets it go, Pair pairs it again.
    QMenu *fb = menu->findChild<QMenu *>("chipMenuFeedback");
    QVERIFY(fb != nullptr);
    QCOMPARE(fb->actions().first()->text(), QStringLiteral("Paired to APC40 mkII"));
    menuAction(menu.get(), "chipMenuFeedbackNone")->trigger();
    QVERIFY(m_doc->inputOutputMap()->feedbackPatch(0) == nullptr
            || !m_doc->inputOutputMap()->feedbackPatch(0)->isPatched());
    std::unique_ptr<QMenu> again(chips.boardMenu(0));
    QAction *lamp = menuAction(again.get(), "chipMenuLampTest");
    QVERIFY(lamp != nullptr && !lamp->isEnabled());         // no feedback line: no lamps to test
    QVERIFY2(lamp->toolTip().contains("Pair first"), qPrintable(lamp->toolTip()));
    m_stub->m_showControlSent.clear();
    menuAction(again.get(), "chipMenuPair")->trigger();
    QCOMPARE(m_doc->inputOutputMap()->feedbackPatch(0)->outputName(), QStringLiteral("APC40 mkII"));
    QVERIFY(!m_stub->m_showControlSent.isEmpty());          // its init again, now it has its line
    // Board Log… and Lamp Test ask for their windows.
    QSignalSpy log(&chips, &SurfaceChips::boardLogRequested);
    QSignalSpy test(&chips, &SurfaceChips::lampTestRequested);
    QSignalSpy deskSetUp(&chips, &SurfaceChips::controlSurfacesRequested);
    std::unique_ptr<QMenu> third(chips.boardMenu(0));
    menuAction(third.get(), "chipMenuBoardLog")->trigger();
    menuAction(third.get(), "chipMenuLampTest")->trigger();
    QCOMPARE(log.count(), 1);
    QCOMPARE(test.count(), 1);
    // The arrow opens the whole menu: each board a submenu, then Control Surfaces….
    // (A right-click has it too, with Hide: the footer's, AppViews_Test.)
    QToolButton *arrow = chips.findChild<QToolButton *>(QStringLiteral("footerSurfacesMenuButton"));
    QVERIFY(arrow != nullptr);
    arrow->click();
    QVERIFY(chips.lastMenu() != nullptr);
    QCOMPARE(chips.lastMenu()->objectName(), QStringLiteral("footerSurfacesMenu"));
    QAction *desk = menuAction(chips.lastMenu(), "chipMenuControlSurfaces");
    QVERIFY(desk != nullptr);
    QCOMPARE(desk->text(), QString::fromUtf8("Control Surfaces…"));
    desk->trigger();
    QCOMPARE(deskSetUp.count(), 1);
    chips.lastMenu()->close();
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

/* Board Q399: the one chip says the board's name -- "MaizeDMX", never its
   port's "USB2.0-MIDI Port 1" -- and "N Surfaces" for two or more. With
   nothing wrong its hover lists the boards and their modes. */
void SurfaceMap_Test::theOneChipNamesTheBoardNotItsPort()
{
    SurfaceChips chips(m_doc);
    QVERIFY(chips.chip() == nullptr);
    QVERIFY(chips.isHidden());
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 0, kMaize,
                        profile("MaizeDMX-Playback-Controller.qxi"));
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    QVERIFY(chips.chip() != nullptr);
    QCOMPARE(chips.chip()->text(), QStringLiteral("MaizeDMX"));
    QVERIFY2(!chips.chip()->text().contains(QStringLiteral("USB")), qPrintable(chips.chip()->text()));
    QCOMPARE(chips.state(), SurfaceChips::Normal);
    QVERIFY(!chips.chip()->text().contains(SurfaceChips::warningGlyph()));
    QVERIFY(chips.chip()->styleSheet().contains(QStringLiteral("background")) == false);
    // Nothing wrong: the boards and their modes.
    QVERIFY2(chips.hoverText().contains(QStringLiteral("MaizeDMX (universe 1)")) && chips.hoverText().contains(QStringLiteral("Colour")),
             qPrintable(chips.hoverText()));
    QCOMPARE(chips.chip()->toolTip(), chips.hoverText());
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 1, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    QCOMPARE(chips.chip()->text(), QStringLiteral("2 Surfaces"));
    QVERIFY(chips.hoverText().contains(QStringLiteral("APC40 (universe 2)")));
    QVERIFY(chips.hoverText().contains(QStringLiteral("MaizeDMX (universe 1)")));
}

/* RED (with the sign) when a board configured for this computer is missing:
   unplugged and used by the show. One that holds only its automatic set-up
   stands there grey, Not Connected, with no warning. */
void SurfaceMap_Test::aMissingBoardTheShowUsesTurnsTheChipRed()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SurfaceChips chips(m_doc);
    chips.show();
    settle();
    QVERIFY(apc.unplug());
    settle();
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    // Default only: said quietly, no sign and nothing red.
    QCOMPARE(ap->boardState(0), SurfaceAutoPatch::BoardUnpluggedDefaultOnly);
    QCOMPARE(chips.universes(), QList<quint32>({ 0 }));
    QVERIFY(chips.isQuiet());
    QCOMPARE(chips.state(), SurfaceChips::Normal);
    QVERIFY(chips.chip() != nullptr && chips.chip()->isVisibleTo(&chips));
    QCOMPARE(chips.chip()->text(), QStringLiteral("APC40 (Not Connected)"));
    QVERIFY2(!chips.chip()->styleSheet().contains(QStringLiteral("#b3261e")), qPrintable(chips.chip()->styleSheet()));
    QVERIFY2(chips.hoverText().contains(QStringLiteral("not connected")), qPrintable(chips.hoverText()));
    // The show gives it a job: used, so missing.
    m_doc->controlMap()->setBinding(ControlMap::Binding(0, 100, ControlMap::job(ControlMap::BlackoutTarget),
                                                       ControlMap::StartOnly));
    settle();
    QCOMPARE(ap->boardState(0), SurfaceAutoPatch::BoardUnpluggedUsed);
    QCOMPARE(chips.universes(), QList<quint32>({ 0 }));
    QVERIFY(!chips.isQuiet());
    QCOMPARE(chips.state(), SurfaceChips::Missing);
    QToolButton *chip = chips.chip();
    QVERIFY(chip != nullptr && chip->isVisibleTo(&chips));
    QCOMPARE(chip->text(), SurfaceChips::warningGlyph() + QStringLiteral(" APC40"));      // never colour alone
    QVERIFY2(chip->styleSheet().contains(QStringLiteral("#b3261e")), qPrintable(chip->styleSheet()));
    QVERIFY2(chips.hoverText().startsWith(QStringLiteral("APC40: not connected")), qPrintable(chips.hoverText()));
    // Pixels: the chip is red, not the footer's own colour.
    const QImage red = chip->grab().toImage();
    int redPixels = 0;
    for (int y = 0; y < red.height(); ++y)
        for (int x = 0; x < red.width(); ++x)
            redPixels += qRed(red.pixel(x, y)) > 150 && qGreen(red.pixel(x, y)) < 70 ? 1 : 0;
    QVERIFY2(redPixels > red.width() * red.height() / 3, qPrintable(QString::number(redPixels)));
    // Back: normal again.
    QVERIFY(apc.replug());
    settle();
    QCOMPARE(chips.state(), SurfaceChips::Normal);
    QCOMPARE(chips.chip()->text(), QStringLiteral("APC40"));
}

/* The owner's X-Touch, 2026-12-25: Control surfaces ticked in View ▸ Footer
   and nothing in the footer. A board of another desk's (never on this
   computer), used by the show or not, is named there without a warning;
   one said not used on this computer is not listed. */
void SurfaceMap_Test::anotherDesksBoardIsNamedQuietly()
{
    const QString port = QStringLiteral("APC40 mkII");
    SimMidiDevice apc(m_doc, m_stub, port, 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    m_doc->controlMap()->setBinding(ControlMap::Binding(0, 100, ControlMap::job(ControlMap::BlackoutTarget),
                                                       ControlMap::StartOnly));
    QVERIFY(apc.unplug());
    settle();
    auto cleanup = qScopeGuard([port]() { SurfaceAutoPatch::setNotUsedHere(port, false); });
    QSettings().remove(QStringLiteral("surfaces/seen/") + port);
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    QCOMPARE(ap->boardState(0), SurfaceAutoPatch::BoardElsewhere);
    SurfaceChips chips(m_doc);
    chips.show();
    settle();
    QCOMPARE(chips.universes(), QList<quint32>({ 0 }));
    QVERIFY(chips.isQuiet());
    QCOMPARE(chips.state(), SurfaceChips::Normal);
    QVERIFY(chips.chip() != nullptr && chips.chip()->isVisibleTo(&chips));
    QCOMPARE(chips.chip()->text(), QStringLiteral("APC40 (Not Connected)"));

    // Had here once, then said not used here: gone from the footer.
    QSettings().setValue(QStringLiteral("surfaces/seen/") + port, true);
    QVERIFY(!ap->setNotUsed(0, true).isEmpty());
    settle();
    QCOMPARE(ap->boardState(0), SurfaceAutoPatch::BoardElsewhere);
    QVERIFY(chips.universes().isEmpty());
    QVERIFY(chips.isHidden());
}

/* The menu: every board a submenu -- Map, Send to Board Again, Profile,
   Feedback, Lamp Test, Board Log…, its stop guard (Stop Needs Shift, or its
   chord's words), Remove from This Show (unplugged only) -- then Control Surfaces…. */
void SurfaceMap_Test::theChipMenuListsEveryBoardAsASubmenu()
{
    m_stub->m_hasFeedback = true;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 1, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    SurfaceChips chips(m_doc);
    settle();
    std::unique_ptr<QMenu> menu(chips.menu());
    QVERIFY(menu != nullptr);
    QList<QMenu *> subs;
    for (QAction *a : menu->actions())
        if (a->menu() != nullptr)
            subs << a->menu();
    QCOMPARE(int(subs.size()), 2);
    QVERIFY2(subs.at(0)->title().contains(QStringLiteral("APC40")) && subs.at(1)->title().contains(QStringLiteral("P1-M")),
             qPrintable(subs.at(0)->title() + "|" + subs.at(1)->title()));
    auto titles = [](QMenu *m) {
        QStringList out;
        for (QAction *a : m->actions())
            if (!a->isSeparator())
                out << a->text();
        return out;
    };
    for (QMenu *sub : subs)
    {
        const QStringList t = titles(sub);
        for (const char *want : { "Map", "Send to Board Again", "Profile", "Feedback", "Lamp Test" })
            QVERIFY2(t.contains(QString::fromLatin1(want)), qPrintable(sub->title() + ": " + t.join('|')));
        QVERIFY2(t.contains(QString::fromUtf8("Board Log…")), qPrintable(t.join('|')));
        QVERIFY(!t.contains(QStringLiteral("Remove from This Show")));      // plugged in
    }
    // The stop guard: Shift's on the APC40, the chord's words on the P1-M.
    QStringList apcT = titles(subs.at(0));
    QVERIFY2(apcT.contains(QStringLiteral("Stop Needs Shift")), qPrintable(apcT.join('|')));
    QAction *guard = subs.at(0)->findChild<QAction *>(QStringLiteral("chipMenuStopGuard"));
    QVERIFY(guard != nullptr && guard->isCheckable() && guard->isEnabled());
    const bool was = guard->isChecked();
    guard->trigger();
    QCOMPARE(m_doc->controlMap()->shiftGuardStopSetting(QStringLiteral("Akai APC40 mkII")),
             was ? int(ControlMap::GuardOff) : int(ControlMap::GuardOn));
    QStringList p1T = titles(subs.at(1));
    QAction *chord = subs.at(1)->findChild<QAction *>(QStringLiteral("chipMenuStopGuard"));
    QVERIFY2(chord != nullptr && chord->text().startsWith(QStringLiteral("Stop Needs ")) && !chord->isEnabled(),
             qPrintable(p1T.join('|')));
    QVERIFY2(chord->text() != QStringLiteral("Stop Needs Shift"), qPrintable(chord->text()));
    // The menu's last entry.
    QVERIFY(!menu->actions().isEmpty());
    QCOMPARE(menu->actions().last()->text(), QString::fromUtf8("Control Surfaces…"));
    QSignalSpy desk(&chips, &SurfaceChips::controlSurfacesRequested);
    menu->actions().last()->trigger();
    QCOMPARE(desk.count(), 1);

    // An unplugged board the show uses: its submenu has Remove from This Show, and it does.
    subs.clear();
    menu.reset();
    QVERIFY(p1m.unplug());
    m_doc->controlMap()->setBinding(ControlMap::Binding(1, 100, ControlMap::job(ControlMap::BlackoutTarget),
                                                       ControlMap::StartOnly));
    settle();
    QVERIFY(chips.universes().contains(1u));
    QMenu *gone = chips.boardMenu(1);
    QVERIFY(gone != nullptr);
    QAction *remove = gone->findChild<QAction *>(QStringLiteral("chipMenuRemove"));
    QVERIFY(remove != nullptr);
    QCOMPARE(remove->text(), QStringLiteral("Remove from This Show"));
    // Nothing that needs the hardware is offered for it.
    QVERIFY(gone->findChild<QAction *>(QStringLiteral("chipMenuSendAgain")) == nullptr);
    remove->trigger();
    delete gone;
    settle();
    QVERIFY(m_doc->surfaceSetup()->autoPatch()->canUndoRemove(1));
    QVERIFY(!chips.universes().contains(1u));
    m_stub->m_hasFeedback = false;
}

/* Control ▸ Control Surfaces…: every board this computer has found, one row each
   -- its layout (the default marked), its status in words, Set Up and Never for
   This Board -- and Remove under the list, for the one picked. */
void SurfaceMap_Test::theBoardsTabListsEveryBoardFound()
{
    m_stub->m_hasFeedback = true;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 1, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    settle();
    ControlSurfaceBoards boards(m_doc);
    QCOMPARE(boards.rowCount(), 2);
    QVERIFY2(boards.nameLabel(0)->text().contains(QStringLiteral("APC40")), qPrintable(boards.nameLabel(0)->text()));
    QCOMPARE(boards.statusLabel(0)->text(), QStringLiteral("Connected"));
    QVERIFY(boards.board(0).plugged);
    QVERIFY(boards.layoutBox(0)->count() >= 1);
    QCOMPARE(boards.layoutBox(0)->currentData().toString(), boards.board(0).current);
    bool marked = false;
    for (int i = 0; i < boards.layoutBox(0)->count(); ++i)
        marked = marked || boards.layoutBox(0)->itemText(i).endsWith(QStringLiteral("(Default)"));
    QVERIFY2(marked, "no layout is marked (Default)");
    QVERIFY(boards.setUpButton(0)->isEnabled());
    boards.setCurrentRow(0);
    QVERIFY(boards.removeButton()->isEnabled());             // plugged in or not: a board of the show comes out
    QCOMPARE(boards.neverButton(0)->text(), QStringLiteral("Never for This Board"));

    // An unplugged board stays listed, said calmly in words (nothing is wrong), and Remove takes it out.
    QVERIFY(p1m.unplug());
    m_doc->controlMap()->setBinding(ControlMap::Binding(1, 100, ControlMap::job(ControlMap::BlackoutTarget),
                                                       ControlMap::StartOnly));
    settle();
    QTRY_COMPARE(boards.rowCount(), 2);
    QTRY_VERIFY(!boards.board(1).plugged);
    QCOMPARE(boards.statusLabel(1)->text(), QStringLiteral("Not plugged in here"));
    QCOMPARE(boards.board(1).section, ControlSurfaceBoards::NotHere);
    QVERIFY(!boards.setUpButton(1)->isEnabled());
    boards.setCurrentRow(1);
    QVERIFY(boards.removeButton()->isEnabled());
    boards.removeButton()->click();
    QVERIFY(m_doc->surfaceSetup()->autoPatch()->canUndoRemove(1));
    // Out of the show; the console keys it got here are still this computer's, so it is listed for them.
    QTRY_COMPARE(boards.board(1).section, ControlSurfaceBoards::KeptHere);
    QCOMPARE(boards.rowCount(), 2);
    QVERIFY(boards.forgetBoard(boards.board(1).identity));
    QTRY_COMPARE(boards.rowCount(), 1);
    // Undo, under the list, puts it back and picks it.
    QVERIFY(boards.undoRemoveButton()->isVisibleTo(&boards));
    QVERIFY2(boards.didLine()->text().contains(QStringLiteral("P1-M")), qPrintable(boards.didLine()->text()));
    boards.undoRemoveButton()->click();
    QTRY_COMPARE(boards.rowCount(), 2);
    QCOMPARE(boards.board(boards.currentRow()).universe, 1u);
    QVERIFY(!boards.undoRemoveButton()->isVisibleTo(&boards));
    m_stub->m_hasFeedback = false;
}

/* The Boards tab with each kind of row at once: a board connected and set up,
   one unplugged (warning sign, Remove on) and one connected but not set up.
   Each says its status in words and has the right buttons; shot at three
   sizes for review (QLC_SHOT_DIR). */
void SurfaceMap_Test::theBoardsTabRendersEachKindOfRow()
{
    m_stub->m_hasFeedback = true;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 1, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    QVERIFY(p1m.unplug());
    m_doc->controlMap()->setBinding(ControlMap::Binding(1, 100, ControlMap::job(ControlMap::BlackoutTarget),
                                                       ControlMap::StartOnly));
    // A known board plugged in that no universe has: patched (no feedback line, so its port is not
    // taken as an output), then let go; its line stays.
    m_stub->m_hasFeedback = false;
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2"), 2, QStringLiteral("Akai APC Mini mk2"),
                       profile("Akai-APCMini-mk2.qxi"));
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    m_doc->inputOutputMap()->setOutputPatch(2, KOutputNone, QString(), 0, true);     // its feedback line too
    m_doc->inputOutputMap()->setInputPatch(2, KInputNone, QString(), QLCIOPlugin::invalidLine());
    emit m_stub->configurationChanged();
    settle();
    QVERIFY2(!ControlSurfacesPanel::freeDevices(m_doc).isEmpty(), "the third board is not a free device");

    ControlSurfaceBoards boards(m_doc);
    QCOMPARE(boards.rowCount(), 3);
    // In the list's order: Connected, Not Configured; Plugged In; In This Show, Not Plugged In.
    // Connected, not configured: its layout, Set Up and Never, and nothing to remove.
    QVERIFY(boards.nameLabel(0)->text().contains(QStringLiteral("mini"), Qt::CaseInsensitive));
    QCOMPARE(boards.statusLabel(0)->text(), QStringLiteral("Connected, Not Configured"));
    QCOMPARE(boards.board(0).universe, UINT_MAX);
    QCOMPARE(boards.board(0).section, ControlSurfaceBoards::NotSetUp);
    QCOMPARE(boards.neverButton(0)->text(), QStringLiteral("Never for This Board"));
    boards.setCurrentRow(0);
    QVERIFY(boards.setUpButton(0)->isEnabled() && !boards.removeButton()->isEnabled());
    // Plugged in and set up.
    QVERIFY(boards.nameLabel(1)->text().contains(QStringLiteral("APC40")));
    QCOMPARE(boards.statusLabel(1)->text(), QStringLiteral("Connected"));
    QCOMPARE(boards.board(1).section, ControlSurfaceBoards::PluggedIn);
    boards.setCurrentRow(1);
    QVERIFY(boards.setUpButton(1)->isEnabled() && boards.removeButton()->isEnabled());
    // Unplugged.
    QVERIFY(boards.nameLabel(2)->text().contains(QStringLiteral("P1-M")));
    QCOMPARE(boards.statusLabel(2)->text(), QStringLiteral("Not plugged in here"));
    QCOMPARE(boards.board(2).section, ControlSurfaceBoards::NotHere);
    boards.setCurrentRow(2);
    QVERIFY(!boards.setUpButton(2)->isEnabled() && boards.removeButton()->isEnabled());
    for (int i = 0; i < 3; ++i)
        QVERIFY(boards.layoutBox(i)->count() >= 1);

    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
    {
        QDir().mkpath(dir);
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
            QVERIFY(w != nullptr);
            w->resize(qMin(sz.width() - 100, 1100), qMin(sz.height() - 110, 760));
            QCoreApplication::processEvents();
            QTest::qWait(100);
            QVERIFY(w->grab().save(QStringLiteral("%1/boards-rows-%2x%3.png").arg(dir).arg(sz.width()).arg(sz.height())));
            // The one not set up, the one plugged in, the one not here (drawn too).
            for (int row : { 0, 1, 2 })
            {
                w->boards()->setCurrentRow(row);
                QCoreApplication::processEvents();
                // The tree and the page agree on the board picked.
                QCOMPARE(w->boards()->currentRow(), row);
                QCOMPARE(w->boards()->tree()->selectedItems(), QList<QTreeWidgetItem *>({ w->boards()->itemOf(row) }));
                QVERIFY(w->grab().save(QStringLiteral("%1/boards-row%2-%3x%4.png").arg(dir).arg(row).arg(sz.width()).arg(sz.height())));
            }
            w->close();
        }
    }
    m_stub->m_hasFeedback = false;
}

/* A MIDI device no profile claims (an X-Touch before it had a Match: the
   board log said "Control Surfaces ▸ Boards, Set Up" and Boards listed
   nothing) is a Boards row: Connected, Not Configured, Set Up asks which
   profile, and the pick patches it. */
void SurfaceMap_Test::theBoardsTabListsAnUnknownDeviceAndSetsItUp()
{
    m_stub->m_hasFeedback = false;
    SimMidiDevice dev(m_doc, m_stub, QStringLiteral("Mystery Pad 9"), 2, QStringLiteral("Akai APC Mini mk2"),
                      profile("Akai-APCMini-mk2.qxi"));
    QVERIFY2(dev.plug(), qPrintable(dev.lastError()));
    m_doc->inputOutputMap()->setOutputPatch(2, KOutputNone, QString(), 0, true);
    m_doc->inputOutputMap()->setInputPatch(2, KInputNone, QString(), QLCIOPlugin::invalidLine());
    emit m_stub->configurationChanged();
    settle();
    QVERIFY(m_doc->inputOutputMap()->profileForDevice(QStringLiteral("Mystery Pad 9")).isEmpty());
    // A network session is listed too, with its own wording (never set up by itself).
    SimMidiDevice rtp(m_doc, m_stub, QStringLiteral("Network RTP Session 1"), 3, QStringLiteral("Akai APC Mini mk2"),
                      profile("Akai-APCMini-mk2.qxi"));
    QVERIFY2(rtp.plug(), qPrintable(rtp.lastError()));
    m_doc->inputOutputMap()->setOutputPatch(3, KOutputNone, QString(), 0, true);
    m_doc->inputOutputMap()->setInputPatch(3, KInputNone, QString(), QLCIOPlugin::invalidLine());
    emit m_stub->configurationChanged();
    settle();
    ControlSurfaceBoards boards(m_doc);
    QCOMPARE(boards.rowCount(), 2);
    QCOMPARE(boards.board(1).device, QStringLiteral("Network RTP Session 1"));
    QCOMPARE(boards.statusLabel(1)->text(), QStringLiteral("Connected, Never Set Up by Itself"));
    QVERIFY(boards.board(1).unknown);
    QVERIFY(boards.board(0).unknown);
    QVERIFY(boards.nameLabel(0)->text().contains(QStringLiteral("Mystery Pad 9")));
    QCOMPARE(boards.statusLabel(0)->text(), QStringLiteral("Connected, Not Configured"));
    QVERIFY(boards.layoutBox(0)->count() > 1);
    QVERIFY2(!boards.setUpButton(0)->isEnabled(), "Set Up waits for a profile to be picked");
    QCOMPARE(boards.neverButton(0)->text(), QStringLiteral("Never for This Board"));
    const int at = boards.layoutBox(0)->findData(QStringLiteral("Akai APC Mini mk2"));
    QVERIFY(at >= 0);
    boards.layoutBox(0)->setCurrentIndex(at);
    QVERIFY(boards.setUpButton(0)->isEnabled());
    boards.setUpButton(0)->click();
    settle();
    QTRY_COMPARE(boards.rowCount(), 2);
    // Set up, it is under Plugged In, after the one still not configured.
    QCOMPARE(boards.board(0).section, ControlSurfaceBoards::NotSetUp);
    QCOMPARE(boards.board(1).device, QStringLiteral("Mystery Pad 9"));
    QCOMPARE(boards.board(1).section, ControlSurfaceBoards::PluggedIn);
    QVERIFY(boards.board(1).universe != UINT_MAX);
    QCOMPARE(boards.board(1).current, QStringLiteral("Akai APC Mini mk2"));
    InputOutputMap::setConfirmedProfile(QStringLiteral("Mystery Pad 9"), QString());
}

/* Pick a board on the left of the Boards tab: the right side is what the footer
   chip's click shows -- that board's map alone, no other board's -- under its
   layout, Set Up, Remove and Never buttons. */
void SurfaceMap_Test::theBoardsTabPicksABoardAndShowsItsMap()
{
    m_stub->m_hasFeedback = true;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 1, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    settle();
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    QVERIFY(w != nullptr);
    ControlSurfaceBoards *boards = w->boards();
    QCOMPARE(boards->rowCount(), 2);
    QVERIFY(boards->rowText(0).contains(QStringLiteral("APC40")));
    QCOMPARE(boards->itemOf(0)->text(1), QString());                       // a word beside it only when something is wrong
    SurfaceMaps *maps = w->panel()->surfaceMaps();
    QVERIFY(maps->parentWidget() != nullptr && boards->isAncestorOf(maps));            // the map is the board's Keys tab
    // The first board is picked; its map alone is shown, with no "All Boards" button.
    QCOMPARE(boards->currentRow(), 0);
    QCOMPARE(maps->onlyUniverse(), boards->board(0).universe);
    QVERIFY(maps->isBoardShown(boards->board(0).universe));
    QVERIFY(!maps->isBoardShown(boards->board(1).universe));
    QVERIFY(!maps->findChild<QPushButton *>(QStringLiteral("surfaceMapAllBoards%1").arg(boards->board(0).universe))->isVisibleTo(maps));
    // Its Options tab has its layout, Set Up and Never, and no other board's.
    QCOMPARE(w->boardTabs()->tabText(0), QStringLiteral("Keys"));
    QCOMPARE(w->boardTabs()->tabText(1), QStringLiteral("Key List"));
    QCOMPARE(w->boardTabs()->tabText(2), QStringLiteral("Options"));
    QVERIFY(boards->optionsPage()->isAncestorOf(boards->layoutBox(0)));
    QVERIFY(boards->layoutBox(0)->isVisibleTo(boards->optionsPage()));
    QVERIFY(!boards->layoutBox(1)->isVisibleTo(boards->optionsPage()));
    boards->setCurrentRow(1);
    QCOMPARE(maps->onlyUniverse(), boards->board(1).universe);
    QVERIFY(maps->isBoardShown(boards->board(1).universe));
    QVERIFY(!maps->isBoardShown(boards->board(0).universe));
    QVERIFY(boards->layoutBox(1)->isVisibleTo(boards->optionsPage()));
    // A line of the tree picks its board: the tree, the page and the map agree.
    QCOMPARE(boards->tree()->selectedItems(), QList<QTreeWidgetItem *>({ boards->itemOf(1) }));
    boards->tree()->setCurrentItem(boards->itemOf(0));
    QCOMPARE(boards->currentRow(), 0);
    QCOMPARE(boards->tree()->selectedItems(), QList<QTreeWidgetItem *>({ boards->itemOf(0) }));
    QCOMPARE(maps->onlyUniverse(), boards->board(0).universe);
    QVERIFY(boards->layoutBox(0)->isVisibleTo(boards->optionsPage()));
    // A section's title is not a board: picking it picks its first board.
    boards->tree()->setCurrentItem(boards->sectionItem(ControlSurfaceBoards::PluggedIn));
    QCOMPARE(boards->tree()->currentItem(), boards->itemOf(0));
    boards->setCurrentRow(1);
    QCOMPARE(maps->onlyUniverse(), boards->board(1).universe);
    // The footer chip's board button, the "Set up <board>?" window and Show Review all use openBoard().
    QCOMPARE(ControlSurfacesWindow::openBoard(m_doc, nullptr, boards->board(0).universe), w);
    QCOMPARE(boards->currentRow(), 0);
    // The board's own lines are in the window: Lamp Test…, Board Log… and Controller Setup….
    QVERIFY(boards->findChild<QPushButton *>(QStringLiteral("surfaceMapOptBoardLog%1").arg(boards->board(0).universe)) != nullptr);
    QCOMPARE(boards->findChild<QPushButton *>(QStringLiteral("surfaceMapOptSetUp%1").arg(boards->board(0).universe))->text(),
             QString::fromUtf8("Controller Setup…"));
    w->close();
    QCoreApplication::processEvents();
    m_stub->m_hasFeedback = false;
}

/* The Boards tab opened with no board, then an APC plugged in: the board is
   listed and its map, jobs and Lamp Test are there at once (the pane under
   its buttons stayed hidden after the empty list until the window was
   opened again). */
void SurfaceMap_Test::theBoardsTabShowsTheFirstBoardPluggedIn()
{
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    QVERIFY(w != nullptr);
    ControlSurfaceBoards *boards = w->boards();
    QCOMPARE(boards->rowCount(), 0);
    QVERIFY(boards->emptyLine()->isVisibleTo(boards));
    QWidget *detail = w->findChild<QWidget *>(QStringLiteral("controlSurfaceBoardsDetail"));
    QVERIFY(detail != nullptr);
    QVERIFY(!detail->isVisibleTo(boards));

    m_stub->m_hasFeedback = true;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    QTRY_COMPARE(boards->rowCount(), 1);
    QCOMPARE(boards->currentRow(), 0);
    QVERIFY(!boards->emptyLine()->isVisibleTo(boards));
    QVERIFY(detail->isVisibleTo(boards));
    QVERIFY(w->panel()->mapPage()->isVisibleTo(boards));
    QVERIFY(w->panel()->surfaceMaps()->isBoardShown(boards->board(0).universe));
    w->close();
    QCoreApplication::processEvents();
    m_stub->m_hasFeedback = false;
}

namespace
{
/* A show from another computer: its APC40 (patched there with that
   computer's own copy of the profile, so no layout here) on universe 3, a
   trigger on it, and the board not here. */
void anApcTheShowHas(Doc *doc, const QString &plugin)
{
    Universe::OfflinePatch op;
    op.tag = Universe::InputPatchTag;
    op.plugin = plugin;
    op.uid = QStringLiteral("APC40 mkII");
    op.line = 0;
    op.profile = QStringLiteral("APC40 mkII (my own)");
    doc->inputOutputMap()->universe(2)->addOfflinePatch(op);
    emit doc->inputOutputMap()->offlinePatchesChanged();
    doc->controlMap()->setBinding(ControlMap::Binding(2, 48, ControlMap::job(ControlMap::BlackoutTarget),
                                                     ControlMap::StartOnly));
}

int rowOfUniverse(ControlSurfaceBoards *boards, quint32 universe)
{
    for (int i = 0; i < boards->rowCount(); ++i)
        if (!boards->board(i).pad && boards->board(i).universe == universe)
            return i;
    return -1;
}
}

/* His bench (build 5765): "the show file has mapped surfaces ... I don't see
   their configuration in the control surfaces .. I'd have expected a list
   somewhere with what is configured and how it's patched". A board the show
   has and this computer does not is a row of This show's boards, not
   plugged in here, said calmly; its page has how it is patched (one line),
   the show's jobs and this computer's, what the show maps on it and its one
   Patch It…. */
void SurfaceMap_Test::theBoardsTabListsEveryBoardTheShowHas()
{
    anApcTheShowHas(m_doc, QStringLiteral("MIDI"));
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    QVERIFY(w != nullptr);
    auto closeIt = qScopeGuard([w]() {
        w->close();
        QCoreApplication::processEvents();
    });
    ControlSurfaceBoards *boards = w->boards();
    const int row = rowOfUniverse(boards, 2);
    QVERIFY2(row >= 0, "the show's APC40 is not listed");
    QCOMPARE(boards->board(row).device, QStringLiteral("APC40 mkII"));
    QVERIFY(!boards->board(row).plugged);
    // Said calmly: not plugged in here, no warning sign (nothing is wrong), in its own section.
    QCOMPARE(boards->statusLabel(row)->text(), QStringLiteral("Not plugged in here"));
    QCOMPARE(boards->board(row).section, ControlSurfaceBoards::NotHere);
    QVERIFY(!boards->rowText(row).contains(QString::fromUtf8("\u26A0")));
    QCOMPARE(boards->itemOf(row)->text(1), QString());          // its section says it
    QTreeWidgetItem *section = boards->sectionItem(ControlSurfaceBoards::NotHere);
    QVERIFY(section != nullptr);
    QVERIFY2(section->text(0).startsWith(QStringLiteral("In This Show, Not Plugged In")), qPrintable(section->text(0)));
    QCOMPARE(boards->itemOf(row)->parent(), section);

    // Its page: its patch in one line, the show's jobs and this computer's, what the show maps on it.
    QCOMPARE(boards->patchLabel(row)->text(), QString::fromUtf8("<b>Patch:</b> MIDI · APC40 mkII · universe 3"));
    QVERIFY2(boards->jobsLabel(row)->text().contains(QStringLiteral("1 trigger")), qPrintable(boards->jobsLabel(row)->text()));

    // Which boards belong here is this computer's to say: on its Options, once it has had the board.
    SurfaceAutoPatch::markSeenHere(QStringLiteral("APC40 mkII"));
    boards->refresh();
    QVERIFY(boards->notUsedButton(row) != nullptr);
    QVERIFY(w->boardTabs()->widget(2)->isAncestorOf(boards->notUsedButton(row)));
    boards->notUsedButton(row)->click();
    settle();
    QCOMPARE(boards->notUsedButton(row)->text(), QStringLiteral("Used on This Computer"));
    QVERIFY2(boards->statusLabel(row)->text().contains(QStringLiteral("not used on this computer"), Qt::CaseInsensitive),
             qPrintable(boards->statusLabel(row)->text()));
    boards->notUsedButton(row)->click();
    settle();
    QVERIFY(!SurfaceAutoPatch::notUsedHere(QStringLiteral("APC40 mkII")));

    // Picked, its page is shown; Patch It… (its only one) goes to Connections, on universe 3's input.
    boards->setCurrentRow(row);
    QCOMPARE(boards->currentRow(), row);
    // What the show maps on it is its Key List.
    QCOMPARE(w->keyList()->visibleRows(), 1);
    w->boardTabs()->setCurrentIndex(2);
    QSignalSpy patch(boards, &ControlSurfaceBoards::patchRequested);
    QVERIFY(boards->patchButton(row) != nullptr && boards->patchButton(row)->isVisibleTo(boards));
    int patchIts = 0;
    for (QPushButton *b : boards->findChildren<QPushButton *>())
        patchIts += b->isVisibleTo(boards) && b->text() == QString::fromUtf8("Patch It…") ? 1 : 0;
    QCOMPARE(patchIts, 1);
    boards->patchButton(row)->click();
    QCOMPARE(patch.count(), 1);
    QCOMPARE(patch.first().first().toUInt(), 2u);

    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
    {
        QDir().mkpath(dir);
        for (const QSize &sz : { QSize(1280, 800), QSize(1470, 956) })
        {
            w->resize(qMin(sz.width() - 100, 1100), qMin(sz.height() - 110, 760));
            QCoreApplication::processEvents();
            QTest::qWait(100);
            QVERIFY(w->grab().save(QStringLiteral("%1/boards-configured-%2x%3.png").arg(dir).arg(sz.width()).arg(sz.height())));
        }
    }
}

/* His iCON, 2026-12-23: Show Review said it had console keys and no page
   showed it, because it was neither plugged in nor in the show. Its row is
   there with its keys in words, Show Review's double-click opens it, and
   Forget This Board takes the keys off. */
void SurfaceMap_Test::aBoardKeptForItsConsoleKeysHasItsPage()
{
    m_doc->inputOutputMap()->loadProfiles(QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles")));
    DeskRecord *desk = m_doc->deskRecord();
    const QString icon = QStringLiteral("midi:iCON P1-M V1.08"), ext = QStringLiteral("midi:X-Touch EXT");
    QList<DeskRecord::Job> jobs;
    auto keep = [&jobs](const QString &id, const QString &device, quint32 channel, const QString &key, const QString &job) {
        DeskRecord::Job j;
        j.identity = id;
        j.device = device;
        j.plugin = QStringLiteral("MIDI");
        j.channel = channel;
        j.control = key;
        j.job = job;
        jobs << j;
    };
    keep(icon, QStringLiteral("iCON P1-M V1.08"), 300, QStringLiteral("F1"), QStringLiteral("blackout"));
    keep(icon, QStringLiteral("iCON P1-M V1.08"), 301, QStringLiteral("F2"), QStringLiteral("blind"));
    keep(ext, QStringLiteral("X-Touch EXT"), 300, QStringLiteral("F1"), QStringLiteral("blackout"));
    QVERIFY(desk->setJobs(jobs));

    QVERIFY(ControlSurfacesWindow::openBoardOf(m_doc, nullptr, icon));
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    auto closeIt = qScopeGuard([w]() {
        w->close();
        QCoreApplication::processEvents();
    });
    ControlSurfaceBoards *boards = w->boards();
    const int row = boards->currentRow();
    QVERIFY(row >= 0);
    QCOMPARE(boards->board(row).identity, icon);
    QCOMPARE(boards->board(row).section, ControlSurfaceBoards::KeptHere);
    QCOMPARE(boards->statusLabel(row)->text(), QStringLiteral("Not Plugged In, Not in This Show"));
    QVERIFY(boards->consoleKeysLabel(row) != nullptr);
    QVERIFY2(boards->consoleKeysLabel(row)->text().contains(QStringLiteral("F1: Blackout")),
             qPrintable(boards->consoleKeysLabel(row)->text()));
    QVERIFY(boards->consoleKeysLabel(row)->text().contains(QStringLiteral("F2: ")));
    // The X-Touch's MIDI sockets are no board: not listed, whatever is kept on them.
    for (int i = 0; i < boards->rowCount(); ++i)
        QVERIFY(boards->board(i).identity != ext);
    QVERIFY(!ControlSurfacesWindow::openBoardOf(m_doc, nullptr, ext));

    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
    {
        QDir().mkpath(dir);
        w->resize(980, 520);
        QTest::qWait(100);
        QVERIFY(w->grab().save(QStringLiteral("%1/boards-kept.png").arg(dir)));
    }
    // Forgotten: its keys leave this computer, its row goes; nobody else's keys do.
    QVERIFY(boards->selectIdentity(icon));
    QVERIFY(boards->forgetButton(boards->currentRow()) != nullptr);
    QVERIFY(boards->forgetBoard(icon));
    QVERIFY(desk->jobsOf(icon).isEmpty());
    QCOMPARE(desk->jobsOf(ext).size(), 1);
    QVERIFY(!boards->selectIdentity(icon));
}

namespace
{
/* His show on a computer without its boards (evoms, 2026-12-07): universe 2
   (no profile) and universe 4 (the MaizeDMX's) kept on one port, a trigger on
   universe 2. */
void aSharedPortTheShowHas(Doc *doc)
{
    for (quint32 u : { 1u, 3u })
    {
        Universe::OfflinePatch op;
        op.tag = Universe::InputPatchTag;
        op.plugin = QStringLiteral("MIDI");
        op.uid = QStringLiteral("USB2.0-MIDI Port 1");
        op.line = 0;
        op.profile = u == 3 ? QStringLiteral("MaizeDMX Playback Controller") : QString();
        doc->inputOutputMap()->universe(u)->addOfflinePatch(op);
    }
    emit doc->inputOutputMap()->offlinePatchesChanged();
    doc->controlMap()->setBinding(ControlMap::Binding(1, 32898, ControlMap::job(ControlMap::BlindTarget),
                                                     ControlMap::StartOnly));
}

bool hasKeptInput(Doc *doc, quint32 universe)
{
    for (const Universe::OfflinePatch &op : doc->inputOutputMap()->universe(universe)->offlinePatches())
        if (op.tag == Universe::InputPatchTag)
            return true;
    return false;
}
}

/* His bench, 2026-12-07: "on the boards list .. the format shows the same
   board twice .. can we make it more tree style with a workspace to the
   right". One tree, by section (Connected, Not Configured / Plugged In / In
   This Show, Not Plugged In); each board once in it; no table of the same
   boards; a board not here said calmly (no warning sign); the one fault, a
   port two universes share, with one. Shot at three sizes and narrow. */
void SurfaceMap_Test::theBoardsTabListsEachBoardOnceBySection()
{
    m_stub->m_hasFeedback = true;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    m_stub->m_hasFeedback = false;
    anApcTheShowHas(m_doc, QStringLiteral("MIDI"));
    aSharedPortTheShowHas(m_doc);
    settle();
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    QVERIFY(w != nullptr);
    auto closeIt = qScopeGuard([w]() {
        w->close();
        QCoreApplication::processEvents();
    });
    ControlSurfaceBoards *boards = w->boards();
    // No table of the same boards over the list (the old What's configured).
    QWidget *detail = boards->findChild<QWidget *>(QStringLiteral("controlSurfaceBoardsDetail"));
    QVERIFY(detail != nullptr);
    for (QTableWidget *t : boards->findChildren<QTableWidget *>())
        if (t->objectName() != QLatin1String("controlMapTable"))        // what keys do: Key List, Control Map, the keyboard
            QVERIFY2(detail->isAncestorOf(t), qPrintable(t->objectName()));
    QVERIFY(boards->findChild<QWidget *>(QStringLiteral("controlSurfaceOverview")) == nullptr);
    // Three boards: the APC plugged in, the show's APC not here, the port of universes 2 and 4 once.
    QCOMPARE(boards->rowCount(), 3);
    QStringList devices;
    for (int i = 0; i < boards->rowCount(); ++i)
        devices << boards->board(i).device + QLatin1Char('@') + boards->board(i).plugin;
    QCOMPARE(devices.removeDuplicates(), qsizetype(0));
    int usb = 0;
    for (int i = 0; i < boards->rowCount(); ++i)
        usb += boards->board(i).device == QStringLiteral("USB2.0-MIDI Port 1") ? 1 : 0;
    QCOMPARE(usb, 1);
    // Each board is one line of the tree, under its section; nothing else lists it.
    QTreeWidget *tree = boards->tree();
    QCOMPARE(tree->objectName(), QStringLiteral("controlSurfaceBoardList"));
    QCOMPARE(tree->accessibleName(), QStringLiteral("Boards"));
    QSet<int> rows;
    int boardLines = 0;
    for (QTreeWidgetItemIterator it(tree); *it != nullptr; ++it)
    {
        const int row = (*it)->data(0, Qt::UserRole + 1).toInt();
        if (row == -2 || row == -3)
            continue;                                           // All Surfaces, Computer Keyboard
        if ((*it)->parent() == nullptr)
        {
            QCOMPARE(row, -1);                                  // a section's title
            QVERIFY(!((*it)->flags() & Qt::ItemIsSelectable));
            continue;
        }
        if ((*it)->parent()->parent() != nullptr)
            continue;                                           // another port of a board, under it
        ++boardLines;
        QVERIFY2(!rows.contains(row), qPrintable((*it)->text(0)));
        rows << row;
        QCOMPARE(boards->itemOf(row), *it);
    }
    // Then a line for each kind of game controller with none here.
    QCOMPARE(boards->listedCount(), boards->rowCount() + 3);
    QCOMPARE(boardLines, boards->listedCount());
    // The sections, in order, each with its boards.
    QTreeWidgetItem *in = boards->sectionItem(ControlSurfaceBoards::PluggedIn);
    QTreeWidgetItem *away = boards->sectionItem(ControlSurfaceBoards::NotHere);
    QVERIFY(in != nullptr && away != nullptr);
    QVERIFY(boards->sectionItem(ControlSurfaceBoards::NotSetUp) == nullptr);   // nothing in it: not shown
    QCOMPARE(tree->topLevelItem(0)->text(0), QStringLiteral("All Surfaces"));
    QCOMPARE(tree->indexOfTopLevelItem(in), 1);
    QCOMPARE(tree->indexOfTopLevelItem(away), 2);
    QCOMPARE(tree->topLevelItem(tree->topLevelItemCount() - 1)->text(0), QStringLiteral("Computer Keyboard"));
    QCOMPARE(in->text(0), QStringLiteral("Plugged In (1)"));
    QCOMPARE(away->text(0), QStringLiteral("In This Show, Not Plugged In (2)"));
    QCOMPARE(boards->itemOf(0)->parent(), in);
    QCOMPARE(boards->itemOf(0)->text(1), QString());
    // Not here, said calmly: no warning sign on the APC not plugged in; one on the shared port.
    const int apcAway = rowOfUniverse(boards, 2);
    const int shared = rowOfUniverse(boards, 3);
    QVERIFY(apcAway >= 0 && shared >= 0);
    QCOMPARE(boards->itemOf(apcAway)->parent(), away);
    QCOMPARE(boards->itemOf(apcAway)->text(1), QString());
    QVERIFY(boards->itemOf(shared)->text(1).startsWith(QString::fromUtf8("⚠")));
    // Narrow columns: the tree's lines never wrap; the patch is the workspace's, in one line.
    QVERIFY(!tree->wordWrap());
    QVERIFY(!boards->itemOf(0)->text(1).contains(QStringLiteral("universe")));
    // The workspace beside the tree (or under it when the window is narrow).
    QWidget *workspace = boards->findChild<QWidget *>(QStringLiteral("controlSurfaceBoardWorkspace"));
    QVERIFY(workspace != nullptr);
    w->resize(960, 680);
    QCoreApplication::processEvents();
    QVERIFY2(workspace->mapTo(boards, QPoint(0, 0)).x() >= tree->mapTo(boards, QPoint(tree->width(), 0)).x(),
             "the workspace is not beside the tree");

    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
    {
        QDir().mkpath(dir);
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            w->resize(qMin(sz.width() - 100, 1100), qMin(sz.height() - 110, 760));
            for (int row : { 0, apcAway, shared })
            {
                boards->setCurrentRow(row);
                QCoreApplication::processEvents();
                QTest::qWait(60);
                QVERIFY(w->grab().save(QStringLiteral("%1/boards-tree-row%2-%3x%4.png")
                                           .arg(dir).arg(row).arg(sz.width()).arg(sz.height())));
            }
        }
        // Narrow: the workspace under the tree.
        w->resize(560, 600);
        boards->setCurrentRow(shared);
        QCoreApplication::processEvents();
        QTest::qWait(60);
        QVERIFY(w->grab().save(QStringLiteral("%1/boards-tree-narrow-560x600.png").arg(dir)));
        // Dark, as the lead reviews them; the style and palette put back after.
        const QPalette palette = qApp->palette();
        const QString style = qApp->style()->name();
        auto restore = qScopeGuard([palette, style]() {
            qApp->setStyle(QStyleFactory::create(style));
            qApp->setPalette(palette);
        });
        shotUseDarkTheme();
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            w->resize(qMin(sz.width() - 100, 1100), qMin(sz.height() - 110, 760));
            for (int row : { apcAway, shared })
            {
                boards->setCurrentRow(row);
                QCoreApplication::processEvents();
                QTest::qWait(60);
                QVERIFY(w->grab().save(QStringLiteral("%1/boards-tree-dark-row%2-%3x%4.png")
                                           .arg(dir).arg(row).arg(sz.width()).arg(sz.height())));
            }
        }
    }
}

/* His show on evoms (2026-12-07): universe 2 (no profile) and universe 79
   (the MaizeDMX's) both on USB2.0-MIDI Port 1 were two boards, the port's
   name a "mystery board" of its own. One row: the MaizeDMX's, with the
   warning in words and Unpatch Universe 2; Undo puts it back. */
void SurfaceMap_Test::theBoardsTabFoldsTwoUniversesOnOnePort()
{
    aSharedPortTheShowHas(m_doc);
    ControlSurfaceBoards boards(m_doc);
    QCOMPARE(boards.rowCount(), 1);
    const ControlSurfaceBoards::Board b = boards.board(0);
    QCOMPARE(b.universe, 3u);                                   // the one with a profile is the board
    QCOMPARE(b.current, QStringLiteral("MaizeDMX Playback Controller"));
    QCOMPARE(b.shared, QList<quint32>({ 1u }));
    QCOMPARE(b.section, ControlSurfaceBoards::NotHere);
    QCOMPARE(boards.selectUniverse(1), true);                   // universe 2's own entry points land on it
    QCOMPARE(boards.currentRow(), 0);
    QLabel *warn = boards.sharedLabel(0);
    QVERIFY(warn != nullptr);
    QVERIFY2(warn->text().startsWith(QString::fromUtf8("⚠ Universe 2 and universe 4 both listen to USB2.0-MIDI Port 1")),
             qPrintable(warn->text()));
    QVERIFY(boards.rowText(0).contains(QStringLiteral("Port shared")));
    QCOMPARE(boards.unpatchButtons(0).size(), 1);
    QPushButton *fix = boards.unpatchButtons(0).first();
    QCOMPARE(fix->text(), QStringLiteral("Unpatch Universe 2"));
    QVERIFY2(fix->toolTip().contains(QStringLiteral("1 trigger")), qPrintable(fix->toolTip()));
    QVERIFY(boards.undoUnpatchButton(0) == nullptr);

    fix->click();
    QVERIFY(!hasKeptInput(m_doc, 1));
    QVERIFY(hasKeptInput(m_doc, 3));
    QCOMPARE(boards.rowCount(), 1);
    QVERIFY(boards.board(0).shared.isEmpty());
    QVERIFY(boards.sharedLabel(0) == nullptr);
    QVERIFY(!boards.rowText(0).contains(QString::fromUtf8("⚠")));
    QVERIFY(m_doc->isModified());
    // Its trigger stays in the Control Map.
    QCOMPARE(ControlSurfaceBoards::mappedOf(m_doc, 1).size(), 1);
    // Undo, on the board's page.
    QPushButton *undo = boards.undoUnpatchButton(0);
    QVERIFY(undo != nullptr);
    undo->click();
    QVERIFY(hasKeptInput(m_doc, 1));
    QCOMPARE(boards.rowCount(), 1);
    QCOMPARE(boards.board(0).shared, QList<quint32>({ 1u }));
    QVERIFY(boards.undoUnpatchButton(0) == nullptr);
}

/* Plugged in: two universes on the APC's one port. Unpatch takes universe
   2's live patch off (Edit ▸ Undo has the step too); Undo puts it back. */
void SurfaceMap_Test::theBoardsTabUnpatchesASharedLivePort()
{
    m_stub->m_hasFeedback = false;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 line = iom->inputPatch(0)->input();
    QVERIFY(iom->setInputPatch(1, m_stub->name(), QString(), line));
    settle();
    ControlSurfaceBoards boards(m_doc);
    int apcRows = 0;
    for (int i = 0; i < boards.rowCount(); ++i)
        apcRows += boards.board(i).device == QStringLiteral("APC40 mkII") ? 1 : 0;
    QCOMPARE(apcRows, 1);
    const int row = rowOfUniverse(&boards, 0);
    QVERIFY(row >= 0);
    QCOMPARE(boards.board(row).shared, QList<quint32>({ 1u }));
    QCOMPARE(boards.board(row).section, ControlSurfaceBoards::PluggedIn);
    QVERIFY(boards.sharedLabel(row) != nullptr);
    QCOMPARE(boards.unpatchButtons(row).first()->text(), QStringLiteral("Unpatch Universe 2"));
    boards.unpatchButtons(row).first()->click();
    QVERIFY(iom->inputPatch(1) == nullptr || iom->inputPatch(1)->plugin() == nullptr);
    QVERIFY(iom->inputPatch(0) != nullptr && iom->inputPatch(0)->plugin() != nullptr);
    QVERIFY(iom->patchUndo()->canUndo());
    const int after = rowOfUniverse(&boards, 0);
    QVERIFY(boards.sharedLabel(after) == nullptr);
    QVERIFY(boards.undoUnpatchButton(after) != nullptr);
    boards.undoUnpatchButton(after)->click();
    QVERIFY(iom->inputPatch(1) != nullptr && iom->inputPatch(1)->plugin() != nullptr);
    QCOMPARE(iom->inputPatch(1)->input(), line);
    QCOMPARE(boards.board(rowOfUniverse(&boards, 0)).shared, QList<quint32>({ 1u }));
}

/* The footer's "not connected" line (the readiness entry input.devices)
   says which board; its Show in Control Surfaces… opens the window on that
   board's row. The footer chip's click does the same for a board missing. */
void SurfaceMap_Test::theNotConnectedWarningOpensItsBoard()
{
    m_stub->m_linesAreHardware = true;      // a device's input, as MIDI is
    anApcTheShowHas(m_doc, m_stub->name());
    InputDeviceNotices notices(m_doc);
    notices.settleNow();
    ShowStatus *status = ShowStatus::instance();
    auto clearIt = qScopeGuard([status]() { status->clearStatus(QStringLiteral("input.devices")); });
    ShowStatus::Entry entry;
    for (const ShowStatus::Entry &e : status->allEntries())
        if (e.key == QLatin1String("input.devices"))
            entry = e;
    QVERIFY2(entry.summary.contains(QStringLiteral("APC40 mkII")), qPrintable(entry.summary));
    QCOMPARE(entry.itemData, QVariantList{ QVariant(2u) });
    QCOMPARE(status->actionLabel(QStringLiteral("input.devices")), QString::fromUtf8("Show in Control Surfaces…"));
    QVERIFY(status->runAction(QStringLiteral("input.devices"), nullptr, entry.itemData));
    ControlSurfacesWindow *w = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (ControlSurfacesWindow *c = qobject_cast<ControlSurfacesWindow *>(top))
            if (c->isVisible())
                w = c;
    QVERIFY(w != nullptr);
    auto closeIt = qScopeGuard([w]() {
        w->close();
        QCoreApplication::processEvents();
    });
    QCOMPARE(w->currentTab(), ControlSurfacesWindow::BoardsTab);
    QVERIFY(w->boards()->currentRow() >= 0);
    QCOMPARE(w->boards()->board(w->boards()->currentRow()).universe, 2u);
    QCOMPARE(w->boards()->board(w->boards()->currentRow()).device, QStringLiteral("APC40 mkII"));
}

/* What does what is Control ▸ Control Surfaces…'s: its Triggers and Jobs and Board Options
   tabs hold the rows. Connections ▸ Devices ▸ Control surfaces keeps a line and a button to
   the window and the two device rows (a pad or other device plugged in and not set up). */
void SurfaceMap_Test::boardSetUpLivesInTheWindowAndConnectionsPointsToIt()
{
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    QVERIFY(w != nullptr);
    // All Surfaces: what is not one board's.
    w->showTab(ControlSurfacesWindow::DeskRolesTab);
    QCOMPARE(w->boards()->place(), ControlSurfaceBoards::AllSurfaces);
    QTabWidget *tabs = w->tabs();
    QVERIFY(tabs->isVisible() && !w->boardTabs()->isVisible());
    QStringList names;
    for (int i = 0; i < tabs->count(); ++i)
        names << tabs->tabText(i);
    QCOMPARE(names, QStringList() << "GO, STOP and Hazards" << "Control Map" << "Options");
    ControlSurfacesPanel *rows = w->panel();
    w->showTab(ControlSurfacesWindow::OptionsTab);
    QWidget *options = tabs->widget(2);
    // Its rows are the ones a board's page and the list do not have.
    for (const char *here : { "surfaceCollisionsWhat", "surfaceCompanionWhat" })
        QVERIFY2(options->isAncestorOf(w->findChild<QLabel *>(QString::fromLatin1(here))), here);
    for (const char *elsewhere : { "surfaceMapWhat", "surfaceEmergencyStopWhat", "surfaceEncoderBankWhat", "surfaceFeedbackWhat",
                                   "surfaceDeviceSetupWhat", "surfacePadsWhat", "surfaceDevicesWhat" })
        QVERIFY2(!w->findChild<QLabel *>(QString::fromLatin1(elsewhere))->isVisibleTo(options), elsewhere);
    // The old window's places still open: each is a tab of All Surfaces.
    for (const ControlSurfacesWindow::Tab tab : { ControlSurfacesWindow::ControlMapTab, ControlSurfacesWindow::OptionsTab,
                                                  ControlSurfacesWindow::DeskRolesTab })
    {
        w->showTab(tab);
        QCOMPARE(w->currentTab(), tab);
    }
    QVERIFY(rows->setUpButton(QStringLiteral("estop")) != nullptr);
    w->close();
    QCoreApplication::processEvents();

    // Connections: a line and a button, the two device rows, and none of the rest.
    ControlSurfacesPanel pointer(m_doc, nullptr, ControlSurfacesPanel::Pointer);
    pointer.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pointer));
    QLabel *line = pointer.findChild<QLabel *>(QStringLiteral("surfacesPurpose"));
    QVERIFY(line != nullptr && line->isVisible());
    QVERIFY2(line->text().contains(QString::fromUtf8("Control ▸ Control Surfaces…")), qPrintable(line->text()));
    QPushButton *go = pointer.findChild<QPushButton *>(QStringLiteral("surfacesControlSurfaces"));
    QVERIFY(go != nullptr && go->isVisible());
    QCOMPARE(go->text(), QString::fromUtf8("Control Surfaces…"));
    // Game pads and Other connected devices are Board Options' (one place each): Connections lists the devices in its tree.
    for (const char *gone : { "surfacePadsWhat", "surfaceDevicesWhat" })
        QVERIFY2(!pointer.findChild<QLabel *>(QString::fromLatin1(gone))->isVisible(), gone);
    for (const char *moved : { "surfaceMapWhat", "surfaceEmergencyStopWhat", "surfaceEncoderBankWhat", "surfaceFeedbackWhat",
                               "surfaceDeviceSetupWhat", "surfaceCollisionsWhat" })
        QVERIFY2(!pointer.findChild<QLabel *>(QString::fromLatin1(moved))->isVisible(), moved);
    QVERIFY(pointer.findChild<SurfaceMaps *>() == nullptr);
    // The line names the board picked in Connections.
    m_stub->m_hasFeedback = true;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    pointer.setBoard(ControlSurfaceBoards::boardsOf(m_doc).first().universe);
    QVERIFY2(line->text().contains(QStringLiteral("APC40")), qPrintable(line->text()));
    QVERIFY(line->text().contains(QString::fromUtf8("Set up what")));
    pointer.setBoard(UINT_MAX);
    QVERIFY(!line->text().contains(QStringLiteral("APC40")));
    m_stub->m_hasFeedback = false;
}

void SurfaceMap_Test::everyEntryPointOpensTheOneWindow()
{
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    QVERIFY(w != nullptr);
    // A Learn… or Set Up… asked from inside the window (a map's own) raises it, never a second.
    QCOMPARE(ControlSurfacesWindow::open(m_doc, w->panel(), ControlSurfacesWindow::DeskRolesTab), w);
    QCOMPARE(w->currentTab(), ControlSurfacesWindow::DeskRolesTab);
    int windows = 0;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (qobject_cast<ControlSurfacesWindow *>(top) != nullptr && top->isVisible())
            ++windows;
    QCOMPARE(windows, 1);
    // Connections' button opens it (the hub's old Set Up… buttons are gone from that page).
    w->close();
    QCoreApplication::processEvents();
    ControlSurfacesPanel pointer(m_doc, nullptr, ControlSurfacesPanel::Pointer);
    pointer.show();
    pointer.findChild<QPushButton *>(QStringLiteral("surfacesControlSurfaces"))->click();
    ControlSurfacesWindow *again = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (ControlSurfacesWindow *c = qobject_cast<ControlSurfacesWindow *>(top))
            if (c->isVisible())
                again = c;
    QVERIFY(again != nullptr);
    // The chip's map click is the same window, on the Boards tab.
    // (Same parent as the button's: a window belongs to the window it was opened from.)
    QCOMPARE(ControlSurfacesWindow::openBoard(m_doc, &pointer, UINT_MAX), again);
    // With no board yet that is All Surfaces.
    QCOMPARE(again->boards()->place(), ControlSurfaceBoards::AllSurfaces);
    again->close();
    QCoreApplication::processEvents();
}

void SurfaceMap_Test::aBoardIsAddedWithoutOneHere()
{
    m_doc->inputOutputMap()->loadProfiles(QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles")));
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    QVERIFY(w != nullptr);
    auto closeIt = qScopeGuard([w]() {
        w->close();
        QCoreApplication::processEvents();
    });
    ControlSurfaceBoards *boards = w->boards();
    QCOMPARE(boards->rowCount(), 0);
    QVERIFY(boards->addButton()->isVisible() && boards->addButton()->isEnabled());
    QVERIFY(!boards->removeButton()->isEnabled());
    // Every type this app draws can be picked, by its name.
    {
        AddBoardDialog dlg(m_doc);
        QStringList names;
        for (int i = 0; i < dlg.list()->count(); ++i)
            names << dlg.list()->item(i)->data(Qt::UserRole).toString();
        QCOMPARE(names, m_doc->surfaceSetup()->autoPatch()->boardTypes());
        QVERIFY2(names.contains(kApc) && names.contains(QStringLiteral("Behringer X-Touch")), qPrintable(names.join(", ")));
        QVERIFY(dlg.pickedType().isEmpty());
        QVERIFY(!dlg.findChild<QPushButton *>(QStringLiteral("addBoardAdd"))->isEnabled());
        dlg.list()->setCurrentRow(names.indexOf(kApc));
        QCOMPARE(dlg.pickedType(), kApc);
        QVERIFY(dlg.findChild<QPushButton *>(QStringLiteral("addBoardAdd"))->isEnabled());
        // A search that hides it unpicks it.
        dlg.findChild<QLineEdit *>(QStringLiteral("addBoardSearch"))->setText(QStringLiteral("x-touch"));
        QVERIFY(dlg.pickedType().isEmpty());
    }

    QVERIFY2(boards->addBoardOfType(kApc), qPrintable(boards->didLine()->text()));
    settle();
    QCOMPARE(boards->rowCount(), 1);
    QCOMPARE(boards->currentRow(), 0);
    const quint32 u = boards->board(0).universe;
    QCOMPARE(boards->board(0).section, ControlSurfaceBoards::NotHere);
    QVERIFY(m_doc->isModified());
    // Drawn, with its type's own jobs on it, though it was never here.
    SurfaceMaps *maps = w->panel()->surfaceMaps();
    SurfaceMapView *view = maps->view(u);
    QVERIFY(view != nullptr && view->isVisible());
    QVERIFY(w->keyLine()->isVisible());
    const quint32 pad = kClip11;

    // Click a key, give it a job, and the line under the drawing says both.
    Scene *warm = new Scene(m_doc);
    warm->setName(QStringLiteral("Warm wash"));
    QVERIFY(m_doc->addFunction(warm));
    QTest::mouseClick(view, Qt::LeftButton, Qt::NoModifier, view->cellRect(pad).center());
    QCOMPARE(view->selected(), qint64(pad));
    QVERIFY2(w->keyLine()->text().contains(QStringLiteral("does nothing yet")), qPrintable(w->keyLine()->text()));
    QVERIFY(w->keyLine()->changeButton()->isEnabled() && !w->keyLine()->clearButton()->isEnabled());
    QString why;
    QVERIFY2(maps->applyJob(u, pad, QStringLiteral("blackout"), &why), qPrintable(why));
    settle();
    view = maps->view(u);
    QCOMPARE(view->selected(), qint64(pad));                 // the key stays picked while the drawing is made again
    QVERIFY2(w->keyLine()->text().contains(QStringLiteral("Blackout")), qPrintable(w->keyLine()->text()));
    QCOMPARE(w->keyLine()->keptLabel()->text(), QStringLiteral("This computer"));
    QVERIFY(w->keyLine()->clearButton()->isEnabled() && w->keyLine()->undoButton()->isVisible());
    w->keyLine()->clearButton()->click();
    settle();
    QVERIFY2(w->keyLine()->text().contains(QStringLiteral("does nothing yet")), qPrintable(w->keyLine()->text()));
    w->keyLine()->undoButton()->click();
    settle();
    QVERIFY2(w->keyLine()->text().contains(QStringLiteral("Blackout")), qPrintable(w->keyLine()->text()));

    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
    {
        QDir().mkpath(dir);
        w->resize(1100, 760);
        QCoreApplication::processEvents();
        QTest::qWait(60);
        QVERIFY(w->grab().save(dir + QStringLiteral("/added-board-key.png")));
    }

    // A second of the type is another board.
    QVERIFY(boards->addBoardOfType(kApc));
    settle();
    QCOMPARE(boards->rowCount(), 2);
    QVERIFY(boards->board(0).device != boards->board(1).device);

    // Never in Operate, and Remove has Undo.
    QVERIFY(boards->selectUniverse(u));
    boards->removeButton()->click();
    settle();
    // Out of the show; this computer still has its Blackout key, so it is listed for that.
    QVERIFY(!boards->selectUniverse(u));
    QCOMPARE(boards->rowCount(), 2);
    QCOMPARE(boards->board(1).section, ControlSurfaceBoards::KeptHere);
    QCOMPARE(boards->board(1).consoleKeys.size(), 1);
    boards->undoRemoveButton()->click();
    settle();
    QCOMPARE(boards->rowCount(), 2);
    QVERIFY(boards->selectUniverse(u));
    m_doc->setMode(Doc::Operate);
    settle();
    QVERIFY(!boards->addButton()->isEnabled() && !boards->removeButton()->isEnabled());
    QVERIFY(!boards->addBoardOfType(kApc));
    QCOMPARE(boards->rowCount(), 2);
    m_doc->setMode(Doc::Design);
}

void SurfaceMap_Test::jobsGivenToABoardNotHereWorkWhenItComes()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    iom->loadProfiles(QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles")));
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    Universe::OfflinePatch op;
    op.tag = Universe::InputPatchTag;
    op.plugin = m_stub->name();
    op.uid = QStringLiteral("APC40 mkII");
    op.line = 0;
    op.profile = kApc;
    iom->universe(2)->addOfflinePatch(op);
    emit iom->offlinePatchesChanged();

    ControlSurfacesWindow *w = ControlSurfacesWindow::openBoard(m_doc, nullptr, 2);
    QVERIFY(w != nullptr);
    auto closeIt = qScopeGuard([w]() {
        w->close();
        QCoreApplication::processEvents();
    });
    settle();
    SurfaceMaps *maps = w->panel()->surfaceMaps();
    QVERIFY(maps->view(2) != nullptr);
    DeskRecord *desk = m_doc->deskRecord();
    // Its type's GO is on it already, and one key of ours beside it.
    QString why;
    QVERIFY2(maps->applyJob(2, kClip11, QStringLiteral("blind"), &why), qPrintable(why));
    settle();
    const QString go = maps->view(2)->jobText(desk->isSet(DeskRecord::Go) ? desk->binding(DeskRecord::Go).channel : kClip11);
    QVERIFY(!go.isEmpty());
    const QString blind = maps->view(2)->jobText(kClip11);
    QVERIFY2(blind.contains(QStringLiteral("Blind")), qPrintable(blind));
    // Nothing on it fires while it is away.
    QVERIFY(!iom->isInputHere(2));

    // Plugged in: the same universe, the same jobs, nothing asked or seeded over them.
    m_stub->m_lineNames = QStringList() << QStringLiteral("APC40 mkII");
    emit m_stub->configurationChanged();
    iom->retryOfflinePatches();
    settle();
    QVERIFY(iom->isInputHere(2));
    QCOMPARE(iom->boardProfileName(2), kApc);
    QTRY_VERIFY(maps->view(2) != nullptr);
    QCOMPARE(maps->view(2)->jobText(kClip11), blind);
    QCOMPARE(w->boards()->board(w->boards()->currentRow()).universe, 2u);
    QCOMPARE(w->boards()->board(w->boards()->currentRow()).section, ControlSurfaceBoards::PluggedIn);
    m_stub->m_linesAreHardware = false;
    m_stub->m_networkDmx = true;
}

void SurfaceMap_Test::aPluggedInBoardIsRemovedAndUndone()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    m_stub->m_hasFeedback = false;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    m_doc->controlMap()->setBinding(ControlMap::Binding(0, 48, ControlMap::job(ControlMap::BlackoutTarget),
                                                       ControlMap::StartOnly));
    ControlSurfaceBoards boards(m_doc);
    QCOMPARE(boards.board(0).section, ControlSurfaceBoards::PluggedIn);
    boards.setCurrentRow(0);
    // The right-click has the same as the buttons under the list.
    QScopedPointer<QMenu> menu(boards.rowMenu(0));
    QStringList acts;
    for (const QAction *a : menu->actions())
        if (!a->isSeparator())
            acts << a->text();
    QCOMPARE(acts, QStringList({ QStringLiteral("Remove"), QStringLiteral("Never for This Board"), QStringLiteral("Add…"),
                                 QStringLiteral("Rescan") }));

    m_doc->setMode(Doc::Operate);
    settle();
    QVERIFY(!m_doc->surfaceSetup()->autoPatch()->takeOut(0));
    QVERIFY(iom->isInputHere(0));
    m_doc->setMode(Doc::Design);
    settle();

    boards.setCurrentRow(0);
    boards.removeButton()->click();
    settle();
    QVERIFY(!iom->isInputHere(0));
    QVERIFY(!iom->keptInput(0));
    // What the show itself fires from it stays, and that is said.
    QCOMPARE(m_doc->controlMap()->bindingsOn(0, 48).size(), 1);
    QVERIFY2(boards.didLine()->text().contains(QStringLiteral("1 trigger")), qPrintable(boards.didLine()->text()));
    // Still plugged in, so it is offered, and this computer does not set it up again by itself.
    for (int i = 0; i < boards.rowCount(); ++i)
        QVERIFY(boards.board(i).section != ControlSurfaceBoards::PluggedIn);
    QVERIFY(SurfaceAutoPatch::isDeclined(QStringLiteral("APC40 mkII")));
    boards.undoRemoveButton()->click();
    settle();
    QVERIFY(iom->isInputHere(0));
    QCOMPARE(iom->boardProfileName(0), kApc);
    QCOMPARE(m_doc->controlMap()->bindingsOn(0, 48).size(), 1);
    QVERIFY(!SurfaceAutoPatch::isDeclined(QStringLiteral("APC40 mkII")));
    QCOMPARE(boards.board(boards.currentRow()).section, ControlSurfaceBoards::PluggedIn);
}

void SurfaceMap_Test::theKeyListIsOneBoardsAndFlagsWhatWasDeleted()
{
    m_stub->m_hasFeedback = true;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    settle();
    Scene *warm = new Scene(m_doc);
    warm->setName(QStringLiteral("Warm wash"));
    QVERIFY(m_doc->addFunction(warm));
    Scene *gone = new Scene(m_doc);
    gone->setName(QStringLiteral("Old look"));
    QVERIFY(m_doc->addFunction(gone));
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding(ControlMap::Binding(0, kClip11, ControlMap::function(warm->id()), ControlMap::Toggle));
    cm->setBinding(ControlMap::Binding(0, kClip12, ControlMap::function(gone->id()), ControlMap::Toggle));
    Scene *other = new Scene(m_doc);
    other->setName(QStringLiteral("Warm wash, far"));
    QVERIFY(m_doc->addFunction(other));
    cm->setBinding(ControlMap::Binding(3, 7, ControlMap::function(other->id()), ControlMap::Toggle));       // another board's
    ControlSurfacesWindow *w = ControlSurfacesWindow::openBoard(m_doc, nullptr, 0);
    auto closeIt = qScopeGuard([w, this]() {
        w->close();
        QCoreApplication::processEvents();
        m_stub->m_hasFeedback = false;
    });
    settle();
    ControlMapPanel *list = w->keyList();
    w->boardTabs()->setCurrentIndex(1);
    QCOMPARE(list->board(), 0u);
    QVERIFY(!list->deletedLine()->isVisible());
    const int all = list->visibleRows();
    QVERIFY(all > 2);                                       // its other keys with a job too (GO, Back...)
    list->searchBox()->setText(QStringLiteral("warm"));
    QCOMPARE(list->visibleRows(), 1);                       // not the other board's
    list->searchBox()->clear();
    QCOMPARE(list->visibleRows(), all);

    // The scene goes: said on the list and, with the key picked, on the line.
    QVERIFY(m_doc->deleteFunction(gone->id()));
    settle();
    // (The show may drop the trigger with the scene; then there is nothing to flag.)
    if (cm->bindingsOn(0, kClip12).isEmpty())
        cm->setBinding(ControlMap::Binding(0, kClip12, ControlMap::function(987654), ControlMap::Toggle));
    settle();
    QVERIFY(list->deletedLine()->isVisible());
    QVERIFY(list->removeDeletedButton()->isVisible());
    w->panel()->surfaceMaps()->view(0)->setSelected(kClip12);
    QVERIFY2(w->keyLine()->text().contains(QStringLiteral("was deleted")), qPrintable(w->keyLine()->text()));
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
    {
        QDir().mkpath(dir);
        w->resize(1100, 760);
        QCoreApplication::processEvents();
        QTest::qWait(60);
        QVERIFY(w->grab().save(dir + QStringLiteral("/key-list-deleted.png")));
        w->boardTabs()->setCurrentIndex(0);
        QCoreApplication::processEvents();
        QVERIFY(w->grab().save(dir + QStringLiteral("/key-line-deleted.png")));
        w->boardTabs()->setCurrentIndex(2);
        QCoreApplication::processEvents();
        QVERIFY(w->grab().save(dir + QStringLiteral("/board-options.png")));
        w->boardTabs()->setCurrentIndex(1);
    }
    // The key picked on the drawing (or pressed on the board) is the row picked here.
    QCOMPARE(list->table()->selectionModel()->selectedRows().size(), 1);
    QCOMPARE(list->table()->selectionModel()->selectedRows().first().data().toString(), w->panel()->surfaceMaps()->view(0)->keyName(kClip12));
    list->removeDeletedButton()->click();
    settle();
    QVERIFY(cm->bindingsOn(0, kClip12).isEmpty());
    QCOMPARE(cm->bindingsOn(0, kClip11).size(), 1);
    QCOMPARE(cm->bindingsOn(3, 7).size(), 1);
    QVERIFY(!list->deletedLine()->isVisible());
}

/* The Options tab counts what the drawing shows, under the owner that keeps
   it, and follows a change; eight keys that print the same are told apart. */
void SurfaceMap_Test::theOptionsCountTheJobsOnTheDrawing()
{
    m_doc->inputOutputMap()->loadProfiles(QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles")));
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    QVERIFY(w != nullptr);
    auto closeIt = qScopeGuard([w]() {
        w->close();
        QCoreApplication::processEvents();
    });
    ControlSurfaceBoards *boards = w->boards();
    QVERIFY2(boards->addBoardOfType(QStringLiteral("Behringer X-Touch")), qPrintable(boards->didLine()->text()));
    settle();
    const int row = boards->currentRow();
    const quint32 u = boards->board(row).universe;
    QVERIFY2(boards->jobsLabel(row)->text().contains(QStringLiteral("4 hit buttons")), qPrintable(boards->jobsLabel(row)->text()));
    QVERIFY(!boards->jobsLabel(row)->text().contains(QStringLiteral("trigger")));
    QVERIFY2(boards->computerJobsLabel(row)->text().contains(QStringLiteral("first plugged in")),
             qPrintable(boards->computerJobsLabel(row)->text()));
    QVERIFY(w->boardTabs()->widget(2)->isAncestorOf(boards->computerJobsLabel(row)));

    // Its second SELECT key, given a scene that is then gone: counted at once, and a sign on the key.
    SurfaceMapView *view = w->panel()->surfaceMaps()->view(u);
    QVERIFY(view != nullptr);
    QList<quint32> sel, rec;
    for (const SurfaceLayout::Control &c : view->layout().controls())
    {
        if (c.face == QLatin1String("SEL"))
            sel << c.channel;
        if (c.face == QLatin1String("REC"))
            rec << c.channel;
    }
    QCOMPARE(sel.size(), 8);
    QCOMPARE(view->keyName(sel.at(1)), QStringLiteral("SEL 2"));
    QCOMPARE(rec.size(), 9);                                // the eight strips' and the transport's own
    QStringList names;
    for (quint32 c : rec)
        names << view->keyName(c);
    QCOMPARE(names.count(QStringLiteral("REC")), 1);
    QCOMPARE(names.count(QStringLiteral("REC 8")), 1);
    m_doc->controlMap()->setBinding(ControlMap::Binding(u, rec.at(0), ControlMap::function(987654), ControlMap::Toggle));
    settle();
    QVERIFY2(boards->jobsLabel(row)->text().contains(QStringLiteral("1 trigger")), qPrintable(boards->jobsLabel(row)->text()));
    view = w->panel()->surfaceMaps()->view(u);
    view->setSelected(rec.at(0));
    QVERIFY2(w->keyLine()->text().startsWith(view->keyName(rec.at(0))), qPrintable(w->keyLine()->text()));
    QVERIFY(w->keyLine()->text().contains(QStringLiteral("was deleted")));

    // Clicked on the drawing, then the Key List opened: the same key, not the first trigger's.
    view->setFocus();
    view->setSelected(sel.at(1));
    w->boardTabs()->setCurrentIndex(1);
    settle();
    QCOMPARE(view->selected(), qint64(sel.at(1)));
    QCOMPARE(w->keyList()->table()->selectionModel()->selectedRows().size(), 1);
    QCOMPARE(w->keyList()->table()->selectionModel()->selectedRows().first().data().toString(), QStringLiteral("SEL 2"));
    QVERIFY(w->keyLine()->text().startsWith(QStringLiteral("SEL 2")));
    // No button looks like the one Return presses: it presses none here.
    for (QPushButton *b : w->findChildren<QPushButton *>())
        QVERIFY2(b->window() != w || !b->isDefault(), qPrintable(b->text()));
}

void SurfaceMap_Test::theComputerKeyboardHasItsOwnPage()
{
    Scene *warm = new Scene(m_doc);
    warm->setName(QStringLiteral("Warm wash"));
    QVERIFY(m_doc->addFunction(warm));
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding(ControlMap::Binding(ControlMap::KeyboardUniverse, ControlMap::keyChannel(Qt::Key_F7, Qt::NoModifier),
                                       ControlMap::function(warm->id()), ControlMap::Toggle));
    Scene *cold = new Scene(m_doc);
    cold->setName(QStringLiteral("Cold wash"));
    QVERIFY(m_doc->addFunction(cold));
    cm->setBinding(ControlMap::Binding(3, 7, ControlMap::function(cold->id()), ControlMap::Toggle));
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    QVERIFY(w != nullptr);
    auto closeIt = qScopeGuard([w]() {
        w->close();
        QCoreApplication::processEvents();
    });
    QTreeWidget *tree = w->boards()->tree();
    tree->setCurrentItem(tree->topLevelItem(tree->topLevelItemCount() - 1));
    QCOMPARE(w->boards()->place(), ControlSurfaceBoards::ComputerKeyboard);
    QVERIFY(w->keyboardList()->isVisible());
    QVERIFY(!w->tabs()->isVisible() && !w->boardTabs()->isVisible());
    QCOMPARE(w->keyboardList()->visibleRows(), 1);
    QVERIFY(!w->boards()->removeButton()->isEnabled());
    // All Surfaces has every trigger, this one and the board's.
    tree->setCurrentItem(tree->topLevelItem(0));
    QCOMPARE(w->boards()->place(), ControlSurfaceBoards::AllSurfaces);
    QVERIFY(w->tabs()->isVisible() && !w->keyboardList()->isVisible());
    w->showTab(ControlSurfacesWindow::ControlMapTab);
    QCOMPARE(w->controlMap()->table()->rowCount(), 2);
}

void SurfaceMap_Test::theWindowShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    QDir().mkpath(dir);
    if (!AppUtil::hasAppStyle())
        AppUtil::installAppStyle();         // its tabs are centred, as App has them
    m_doc->inputOutputMap()->loadProfiles(QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles")));
    // One plugged in and set up, one plugged in that the show does not use, two of the show's not here.
    m_stub->m_hasFeedback = true;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    m_stub->m_hasFeedback = false;
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2"), 2, QStringLiteral("Akai APC Mini mk2"),
                       profile("Akai-APCMini-mk2.qxi"));
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    m_doc->inputOutputMap()->setOutputPatch(2, KOutputNone, QString(), 0, true);
    m_doc->inputOutputMap()->setInputPatch(2, KInputNone, QString(), QLCIOPlugin::invalidLine());
    emit m_stub->configurationChanged();
    settle();
    Scene *warm = new Scene(m_doc);
    warm->setName(QStringLiteral("Warm wash"));
    QVERIFY(m_doc->addFunction(warm));
    Scene *cold = new Scene(m_doc);
    cold->setName(QStringLiteral("Cold wash"));
    QVERIFY(m_doc->addFunction(cold));
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding(ControlMap::Binding(0, kClip11, ControlMap::function(warm->id()), ControlMap::Toggle));
    cm->setBinding(ControlMap::Binding(ControlMap::KeyboardUniverse, ControlMap::keyChannel(Qt::Key_F7, Qt::NoModifier),
                                       ControlMap::function(cold->id()), ControlMap::Toggle));
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    QVERIFY(w != nullptr);
    auto closeIt = qScopeGuard([w]() {
        w->close();
        QCoreApplication::processEvents();
    });
    ControlSurfaceBoards *boards = w->boards();
    QVERIFY(boards->addBoardOfType(QStringLiteral("MaizeDMX Playback Controller")));
    QVERIFY(boards->addBoardOfType(QStringLiteral("Behringer X-Touch")));
    settle();
    const quint32 xt = boards->board(boards->currentRow()).universe;
    cm->setBinding(ControlMap::Binding(xt, 128 + 60, ControlMap::function(987654), ControlMap::Toggle));
    settle();
    auto shoot = [w, dir](const QString &name) {
        QCoreApplication::processEvents();
        QTest::qWait(60);
        return w->grab().save(QStringLiteral("%1/window-%2.png").arg(dir, name));
    };
    for (const QSize &sz : { QSize(1100, 760), QSize(924, 530) })
    {
        w->resize(sz);
        const QString at = QStringLiteral("-%1x%2").arg(sz.width()).arg(sz.height());
        QVERIFY(boards->selectUniverse(xt));
        SurfaceMapView *view = w->panel()->surfaceMaps()->view(xt);
        QVERIFY(view != nullptr);
        for (const SurfaceMapView::Row &r : view->rows())
            if (r.job.contains(QStringLiteral("H1")))
                view->setSelected(r.channel);
        const QStringList tabs = { QStringLiteral("keys"), QStringLiteral("key-list"), QStringLiteral("options") };
        for (int t = 0; t < tabs.size(); ++t)
        {
            w->boardTabs()->setCurrentIndex(t);
            QVERIFY(shoot(tabs.at(t) + at));
        }
        w->boardTabs()->setCurrentIndex(0);
        boards->setCurrentRow(0);
        QVERIFY(shoot(QStringLiteral("not-configured") + at));
        QVERIFY(boards->selectUniverse(0));
        QVERIFY(shoot(QStringLiteral("plugged-in") + at));
        boards->pickPlace(ControlSurfaceBoards::ComputerKeyboard);
        QVERIFY(shoot(QStringLiteral("keyboard") + at));
        const QList<QPair<ControlSurfacesWindow::Tab, QString>> all = {
            { ControlSurfacesWindow::DeskRolesTab, QStringLiteral("all-roles") },
            { ControlSurfacesWindow::ControlMapTab, QStringLiteral("all-map") },
            { ControlSurfacesWindow::OptionsTab, QStringLiteral("all-options") } };
        for (const auto &a : all)
        {
            w->showTab(a.first);
            QVERIFY(shoot(a.second + at));
        }
        AddBoardDialog dlg(m_doc, w);
        dlg.show();
        QCoreApplication::processEvents();
        QVERIFY(dlg.grab().save(QStringLiteral("%1/window-add%2.png").arg(dir, at)));
    }
}

/* The owner's nit 2026-12-25 (the X-Touch's keys "you can't read it doesn't look like they're
   used"): on every drawn board, plugged in or not, narrow or wide, a key with a job is a solid cap
   that stands out from the board, one without is hollow. Read off the pixels: the colour most of
   the key is, against the board's. */
void SurfaceMap_Test::aKeyWithAJobStandsOutFromOneWithout()
{
    m_doc->inputOutputMap()->loadProfiles(QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles")));
    auto lum = [](const QColor &c) {
        auto lin = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
    };
    auto contrast = [&lum](const QColor &a, const QColor &b) {
        const double x = lum(a), y = lum(b);
        return (qMax(x, y) + 0.05) / (qMin(x, y) + 0.05);
    };
    const QColor boardColour(0x26, 0x28, 0x2b);
    int boardsSeen = 0;
    for (const QString &type : { QStringLiteral("Behringer X-Touch"), QStringLiteral("iCON P1-M"), QStringLiteral("Akai APC40 mkII"),
                                 QStringLiteral("MaizeDMX Playback Controller"), QStringLiteral("KORG nanoKONTROL2") })
    {
        ControlSurfaceBoards boards(m_doc);
        QVERIFY2(boards.addBoardOfType(type), qPrintable(type));    // not plugged in: drawn all the same
        settle();
        const quint32 universe = boards.board(boards.currentRow()).universe;
        SurfaceMaps maps(m_doc);
        settle();
        SurfaceMapView *mv = maps.view(universe);
        QVERIFY2(mv != nullptr, qPrintable(type));
        // The desk's own keys in their own colours and words, as with the board here.
        for (const SurfaceLayout::Role &r : mv->layout().roles())
            if (r.seed && r.role == QLatin1String("go"))
                QCOMPARE(mv->role(r.channel), QStringLiteral("go"));
            else if (r.seed && r.role == QLatin1String("stop"))
                QVERIFY2(mv->jobText(r.channel).endsWith(QStringLiteral("STOP")), qPrintable(type + mv->jobText(r.channel)));
        for (const int width : { mv->minimumSizeHint().width(), 1300 })
        {
            mv->setFixedSize(width, mv->heightForWidth(width));     // its layout leaves it so
            const QImage img = mv->grab().toImage();
            const double dpr = img.devicePixelRatio();
            int used = 0, unused = 0;
            for (const SurfaceLayout::Control &c : mv->layout().controls())
            {
                if (c.isFader() || c.turns() || c.kind == SurfaceLayout::Indicator || c.shape == SurfaceLayout::Panel)
                    continue;
                QHash<QRgb, int> counts;
                const QRect in = mv->cellRect(c.channel).adjusted(4, 4, -4, -4);
                for (int y = in.top(); y <= in.bottom(); ++y)
                    for (int x = in.left(); x <= in.right(); ++x)
                        ++counts[img.pixel(int((x + 0.5) * dpr), int((y + 0.5) * dpr))];
                if (counts.isEmpty())
                    continue;
                QRgb most = counts.constBegin().key();
                for (auto it = counts.constBegin(); it != counts.constEnd(); ++it)
                    if (it.value() > counts.value(most))
                        most = it.key();
                const double seen = contrast(QColor(most), boardColour);
                const QString where = QStringLiteral("%1 at %2 px: %3 (%4) is %5, %6 to 1 on the board")
                                          .arg(type).arg(width).arg(c.face, mv->jobText(c.channel), QColor(most).name()).arg(seen);
                if (mv->group(c.channel) == SurfaceMapView::Free)
                {
                    ++unused;
                    QVERIFY2(seen < 1.3, qPrintable(where));
                }
                else if (!mv->isDim(c.channel))
                {
                    ++used;
                    QVERIFY2(seen >= 2.0, qPrintable(where));
                }
            }
            QVERIFY2(used > 0 && unused > 0, qPrintable(QStringLiteral("%1: %2 used, %3 not").arg(type).arg(used).arg(unused)));
        }
        ++boardsSeen;
    }
    QCOMPARE(boardsSeen, 5);
}

/* The owner's nit 2026-12-25 ("doesn't show the controller unless connected? I see nothing dual
   sense and ps4"): with no pad here each kind is listed, drawn with what its buttons do, and has
   the steps that connect it. */
void SurfaceMap_Test::gameControllersAreDrawnWithNoneHere()
{
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    QVERIFY(w != nullptr);
    auto closeIt = qScopeGuard([w]() {
        w->close();
        QCoreApplication::processEvents();
    });
    ControlSurfaceBoards *boards = w->boards();
    QCOMPARE(boards->rowCount(), 0);            // none is here, and none is counted
    QCOMPARE(boards->listedCount(), 3);
    QTreeWidgetItem *section = boards->sectionItem(ControlSurfaceBoards::Controllers);
    QVERIFY(section != nullptr);
    QCOMPARE(section->text(0), QStringLiteral("Game Controllers"));
    QStringList names;
    for (int i = 0; i < section->childCount(); ++i)
        names << section->child(i)->text(0);
    QCOMPARE(names, QStringList({ QStringLiteral("DualSense (PS5)"), QStringLiteral("DualShock 4 (PS4)"), QStringLiteral("Xbox") }));

    const QStringList faces = { QStringLiteral("Cross"), QStringLiteral("Cross"), QStringLiteral("A") };
    for (int row = 0; row < 3; ++row)
    {
        boards->setCurrentRow(row);
        QCOMPARE(boards->currentRow(), row);
        QCOMPARE(boards->board(row).state, QStringLiteral("Not connected"));
        FocusControlMap *map = boards->padPicture(row);
        QVERIFY(map != nullptr && map->isVisibleTo(w));
        QCOMPARE(map->family(), row == 0 ? PadNames::DualSense : row == 1 ? PadNames::DualShock4 : PadNames::Xbox);
        QCOMPARE(map->roleNote(GamepadRole::A), QStringLiteral("GO or hit H1"));
        QCOMPARE(map->roleNote(GamepadRole::RightTrigger), QStringLiteral("Hold for hits"));
        QVERIFY2(boards->hitsLabel(row)->text().contains(faces.at(row)), qPrintable(boards->hitsLabel(row)->text()));
        QVERIFY(boards->testButton(row) == nullptr);        // nothing to test
        QPushButton *how = boards->connectButton(row);
        QVERIFY(how != nullptr && how->isVisibleTo(w));
        QCOMPARE(how->text(), QString::fromUtf8("How to Connect…"));
    }
    // How to Connect… is that kind's steps, and says no such pad is here.
    boards->setCurrentRow(1);
    boards->connectButton(1)->click();
    PadPairingHelp *help = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (help == nullptr)
            help = qobject_cast<PadPairingHelp *>(top);
    QVERIFY(help != nullptr && help->isVisible());
    QVERIFY2(help->windowTitle().contains(QStringLiteral("DualShock 4")), qPrintable(help->windowTitle()));
    help->close();

    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        QDir().mkpath(shots);
        for (const QSize &sz : { QSize(1100, 760), QSize(924, 530) })
        {
            w->resize(sz);
            for (int row = 0; row < 3; ++row)
            {
                boards->setCurrentRow(row);
                QTest::qWait(60);
                QVERIFY(w->grab().save(QStringLiteral("%1/pad-%2-%3x%4.png").arg(shots).arg(row).arg(sz.width()).arg(sz.height())));
            }
        }
    }
}

/* "Set up APC40 on this computer?" -- the layouts that fit with the default
   preselected; Set Up, Not Now, Never for This Board. */
void SurfaceMap_Test::theNewBoardWindowHasThreeAnswers()
{
    m_doc->inputOutputMap()->loadProfiles(QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles")));
    SurfaceAutoPatch *ap = m_doc->surfaceSetup()->autoPatch();
    const QString port = QStringLiteral("APC40 mkII");
    QSettings().remove(QStringLiteral("surfaces/seen/") + port);
    QSettings().remove(QStringLiteral("surfaces/lastUniverse/") + port);
    SurfaceAutoPatch::setDeclined(port, false);
    const QStringList layouts = ap->layoutsFor(port);
    QVERIFY(!layouts.isEmpty());
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_lineNames = QStringList() << port;
    QWidget host;
    auto open = [&]() {
        NewBoardDialog *d = NewBoardDialog::ask(m_doc, &host, m_stub->name(), port, layouts.first(), layouts);
        return QPointer<NewBoardDialog>(d);
    };

    QPointer<NewBoardDialog> d = open();
    QVERIFY(d != nullptr);
    QVERIFY(d->isVisible());
    QCOMPARE(d->windowTitle(), QStringLiteral("Set up APC40 on this computer?"));
    QCOMPARE(d->pickedLayout(), layouts.first());           // the default preselected
    QVERIFY2(d->findChild<QPushButton *>(QStringLiteral("newBoardSetUp")) != nullptr
                 && d->findChild<QPushButton *>(QStringLiteral("newBoardNotNow")) != nullptr
                 && d->findChild<QPushButton *>(QStringLiteral("newBoardNever")) != nullptr,
             "a button is missing");
    QCOMPARE(d->findChild<QPushButton *>(QStringLiteral("newBoardNever"))->text(), QStringLiteral("Never for This Board"));
    // It leads to Control ▸ Control Surfaces….
    QPushButton *all = d->findChild<QPushButton *>(QStringLiteral("newBoardControlSurfaces"));
    QVERIFY(all != nullptr);
    QCOMPARE(all->text(), QString::fromUtf8("Control Surfaces…"));
    all->click();
    ControlSurfacesWindow *csw = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (ControlSurfacesWindow *c = qobject_cast<ControlSurfacesWindow *>(top))
            if (c->isVisible())
                csw = c;
    QVERIFY(csw != nullptr);
    csw->close();
    QCOMPARE(int(d->findChildren<QRadioButton *>().size()), int(layouts.size()));
    // A second ask for the same board raises this one.
    QCOMPARE(open().data(), d.data());

    // Not Now: gone, nothing set up, nothing remembered.
    d->findChild<QPushButton *>(QStringLiteral("newBoardNotNow"))->click();
    QCOMPARE(d->answer(), NewBoardDialog::NotNow);
    QTRY_VERIFY(d.isNull());
    QVERIFY(!SurfaceAutoPatch::seenHere(port) && !SurfaceAutoPatch::isDeclined(port));
    QVERIFY(ap->boardsIn(SurfaceAutoPatch::BoardPresent).isEmpty());

    // Never for This Board: remembered on this computer.
    d = open();
    QVERIFY(d != nullptr);
    d->findChild<QPushButton *>(QStringLiteral("newBoardNever"))->click();
    QTRY_VERIFY(d.isNull());
    QVERIFY(SurfaceAutoPatch::isDeclined(port));
    QVERIFY(ap->boardsIn(SurfaceAutoPatch::BoardPresent).isEmpty());
    // Control ▸ Control Surfaces… still lists it, said in words, and lets it be set up by itself again.
    {
        ControlSurfaceBoards boards(m_doc);
        QCOMPARE(boards.rowCount(), 1);
        QCOMPARE(boards.board(0).universe, UINT_MAX);
        QVERIFY(boards.board(0).declined);
        QVERIFY2(boards.statusLabel(0)->text().contains(QStringLiteral("Never Set Up")), qPrintable(boards.statusLabel(0)->text()));
        QCOMPARE(boards.neverButton(0)->text(), QStringLiteral("Allow Set-Up by Itself"));
        boards.neverButton(0)->click();
        QVERIFY(!SurfaceAutoPatch::isDeclined(port));
        QCOMPARE(boards.neverButton(0)->text(), QStringLiteral("Never for This Board"));
        boards.neverButton(0)->click();
        QVERIFY(SurfaceAutoPatch::isDeclined(port));
    }
    SurfaceAutoPatch::setDeclined(port, false);

    // Set Up: patched with the layout picked.
    d = open();
    QVERIFY(d != nullptr);
    d->findChild<QPushButton *>(QStringLiteral("newBoardSetUp"))->click();
    QTRY_VERIFY(d.isNull());
    QCOMPARE(ap->boardsIn(SurfaceAutoPatch::BoardPresent).size(), 1);
    const quint32 u = ap->boardsIn(SurfaceAutoPatch::BoardPresent).first();
    QCOMPARE(m_doc->inputOutputMap()->inputPatch(u)->profileName(), layouts.first());
    QVERIFY(SurfaceAutoPatch::seenHere(port));
    QSettings().remove(QStringLiteral("surfaces/seen/") + port);
    QSettings().remove(QStringLiteral("surfaces/lastUniverse/") + port);
    m_stub->m_lineNames.clear();
}

/* For review (QLC_SHOT_DIR): the one chip fine, yellow (a control with two
   jobs) and red (a used board unplugged); each with its hover; the whole menu
   open with a board's submenu beside it (and Remove from This Show on the
   unplugged one); and the new-board window. At the three sizes. */
void SurfaceMap_Test::theChipStatesMenuTooltipAndWindowAreShot()
{
    if (qEnvironmentVariableIsEmpty("QLC_SHOT_DIR"))
        QSKIP("QLC_SHOT_DIR is not set");
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    QDir().mkpath(dir);
    m_stub->m_hasFeedback = true;
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 1, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    m_doc->deskRecord()->rebind();
    QWidget host;
    host.setAutoFillBackground(true);
    QVBoxLayout *lay = new QVBoxLayout(&host);
    lay->setContentsMargins(0, 0, 16, 0);
    SurfaceChips *chips = new SurfaceChips(m_doc, &host);
    chips->setChipHeight(23);
    lay->addWidget(chips, 0, Qt::AlignRight | Qt::AlignTop);
    settle();

    auto save = [&](const QPixmap &pm, const QString &name, int w) {
        QVERIFY2(pm.save(QStringLiteral("%1/%2-%3.png").arg(dir, name).arg(w)), qPrintable(name));
    };
    // The footer's tooltip, drawn: the chip's text in the tip's own widget (offscreen shows it too).
    auto tip = [&](int w) -> QPixmap {
        QToolTip::showText(chips->chip()->mapToGlobal(QPoint(0, chips->chip()->height())), chips->chip()->toolTip(),
                           chips->chip());
        settle();
        QTest::qWait(50);
        QPixmap pm;
        for (QWidget *tw : QApplication::topLevelWidgets())
            if (tw->isVisible() && QLatin1String(tw->metaObject()->className()) == QLatin1String("QTipLabel"))
                pm = tw->grab();
        QToolTip::hideText();
        Q_UNUSED(w)
        return pm;
    };
    // The chip with its tooltip under it, one picture.
    auto chipAndTip = [&](int w) -> QPixmap {
        const QPixmap chipPm = host.grab();
        const QPixmap tipPm = tip(w);
        QPixmap out(chipPm.width(), chipPm.height() + tipPm.height() + 8);
        out.fill(host.palette().color(QPalette::Window));
        QPainter p(&out);
        p.drawPixmap(0, 0, chipPm);
        p.drawPixmap(qMax(0, chipPm.width() - tipPm.width() - 16), chipPm.height() + 8, tipPm);
        return out;
    };
    // The whole menu with each board's submenu beside it (a submenu opens to the side).
    auto menuPicture = [&]() -> QPixmap {
        std::unique_ptr<QMenu> menu(chips->menu());
        QList<QPixmap> parts;
        parts << menu->grab();
        for (QAction *a : menu->actions())
            if (a->menu() != nullptr)
            {
                a->menu()->setTitle(a->menu()->title());
                parts << a->menu()->grab();
            }
        int w = 0, h = 0;
        for (const QPixmap &pm : parts)
        {
            w += pm.width() + 12;
            h = qMax(h, pm.height());
        }
        QPixmap out(w, h);
        out.fill(Qt::white);
        QPainter p(&out);
        int x = 0;
        for (const QPixmap &pm : parts)
        {
            p.drawPixmap(x, 0, pm);
            x += pm.width() + 12;
        }
        return out;
    };

    for (int w : { 1024, 1440, 1920 })
    {
        host.resize(w, 40);
        host.show();
        settle();
        chips->rebuild();
        settle();
        // 1. Fine: the boards and their modes.
        QCOMPARE(chips->state(), SurfaceChips::Normal);
        save(chipAndTip(w), QStringLiteral("q399-fine-chip-and-hover"), w);
        save(menuPicture(), QStringLiteral("q399-menu-fine"), w);
    }

    // 2. Yellow: a trigger on the control this computer's GO is on (two jobs).
    DeskRecord *desk = m_doc->deskRecord();
    const quint32 goChannel = desk->binding(DeskRecord::Go).channel;
    const quint32 goUniverse = desk->universeOf(DeskRecord::Go);
    m_doc->controlMap()->setBinding(ControlMap::Binding(goUniverse, goChannel, ControlMap::job(ControlMap::BlackoutTarget),
                                                       ControlMap::StartOnly));
    settle();
    chips->rebuild();
    QCOMPARE(chips->state(), SurfaceChips::Conflict);
    for (int w : { 1024, 1440, 1920 })
    {
        host.resize(w, 40);
        settle();
        save(chipAndTip(w), QStringLiteral("q399-yellow-two-jobs-chip-and-hover"), w);
    }
    m_doc->controlMap()->removeBinding(ControlMap::job(ControlMap::BlackoutTarget));

    // 3. Red: the P1-M unplugged and used by the show.
    QVERIFY(p1m.unplug());
    m_doc->controlMap()->setBinding(ControlMap::Binding(1, 100, ControlMap::job(ControlMap::BlindTarget),
                                                       ControlMap::StartOnly));
    settle();
    chips->rebuild();
    QCOMPARE(chips->state(), SurfaceChips::Missing);
    for (int w : { 1024, 1440, 1920 })
    {
        host.resize(w, 40);
        settle();
        save(chipAndTip(w), QStringLiteral("q399-red-missing-chip-and-hover"), w);
        save(menuPicture(), QStringLiteral("q399-menu-with-unplugged-remove"), w);
    }

    // 4. The new-board window.
    m_doc->inputOutputMap()->loadProfiles(QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles")));
    const QString port = QStringLiteral("APC40 mkII");
    const QStringList layouts = m_doc->surfaceSetup()->autoPatch()->layoutsFor(port);
    QVERIFY(!layouts.isEmpty());
    QWidget top;
    NewBoardDialog *d = NewBoardDialog::ask(m_doc, &top, m_stub->name(), port, layouts.first(), layouts);
    QVERIFY(d != nullptr);
    for (int w : { 1024, 1440, 1920 })
    {
        d->resize(d->sizeHint().expandedTo(QSize(420, 0)));
        settle();
        QTest::qWait(50);
        save(d->grab(), QStringLiteral("q399-new-board-window"), w);
    }
    d->close();
    m_stub->m_hasFeedback = false;
}

void SurfaceMap_Test::aMovedFaderKeepsItsName()
{
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), 0, QStringLiteral("Akai APC Mini mk2"),
                       profile("Akai-APCMini-mk2.qxi"));
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    ControlSurfacesPanel hub(m_doc);
    settle();
    SurfaceMapView *mv = hub.surfaceMaps()->view(0);
    QVERIFY(mv != nullptr);
    // A fader with no desk role: its words on the map (its page job, else its name).
    quint32 fader = 0xFFFFFFFF;
    for (const SurfaceLayout::Control &c : mv->layout().controls())
        if (c.isFader() && mv->role(c.channel).isEmpty())
        {
            fader = c.channel;
            break;
        }
    QVERIFY(fader != 0xFFFFFFFF);
    const QString before = mv->drawnWords(fader);
    QVERIFY(!before.isEmpty());
    mv->noteInput(0, fader, 128);
    settle();
    QCOMPARE(mv->drawnWords(fader), before);         // not "50 %"
    QCOMPARE(mv->valueText(fader), QStringLiteral("50 %"));
}

void SurfaceMap_Test::everyPluggedInDeviceIsUnderControlSurfaces()
{
    m_doc->inputOutputMap()->loadProfiles(QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/")));
    InputOutputMap::setNotSurface(QStringLiteral("Mystery Keys"), false);
    SurfaceAutoPatch::setDeclined(QStringLiteral("APC64 DAW (APC64)"), false);
    m_stub->m_linesAreHardware = true;
    m_stub->m_networkDmx = false;
    m_stub->m_hasFeedback = true;
    m_stub->m_lineNames = QStringList({ "APC64 DAW (APC64)", "APC64 Notes (APC64)", "APC64 MIDI (APC64)",
                                        "APC64 Custom (APC64)", "Mystery Keys" });
    emit m_stub->configurationChanged();
    ConnectionsTree tree(m_doc);
    tree.setShowControlPanel(new QWidget(&tree));
    tree.setShowControlRows({ { "surfaces", "Control surfaces", "" } });
    tree.refresh();
    QTreeWidget *tw = tree.findChild<QTreeWidget *>();
    QVERIFY(tw != nullptr);
    auto surfaces = [tw]() -> QTreeWidgetItem * {
        QTreeWidgetItemIterator it(tw);
        for (; *it != nullptr; ++it)
            if ((*it)->data(0, Qt::UserRole + 2).toString() == QLatin1String("surfaces")
                && (*it)->data(0, Qt::UserRole + 1).toInt() == 10)
                return *it;
        return nullptr;
    };
    auto names = [](QTreeWidgetItem *row) {
        QStringList out;
        for (int i = 0; i < row->childCount(); ++i)
            out << row->child(i)->text(0);
        return out;
    };
    // Before any patch: the APC64 once (its other ports under it), the unknown box.
    QTreeWidgetItem *row = surfaces();
    QVERIFY(row != nullptr);
    QCOMPARE(names(row), QStringList({ "APC64 DAW (APC64): Akai APC64, not set up", "Mystery Keys: not set up" }));
    QTreeWidgetItem *apc = row->child(0);
    QCOMPARE(names(apc), QStringList({ "APC64 Notes (APC64)", "APC64 MIDI (APC64)", "APC64 Custom (APC64)" }));
    QCOMPARE(apc->child(0)->text(1), QStringLiteral("part of Akai APC64 (not used by qlcconsole)"));
    // The hub does not nag about the other ports.
    ControlSurfacesPanel hub(m_doc);
    QCOMPARE(hub.status("devices"), QStringLiteral("APC64 DAW (APC64): not set up\nMystery Keys: not set up"));

    // "Not a Control Surface": gone, on this computer.
    std::unique_ptr<QMenu> mystery(tree.surfaceDeviceMenu(row->child(1)));
    QVERIFY(mystery != nullptr);
    menuAction(mystery.get(), "surfaceDeviceNot")->trigger();
    tree.refresh();
    row = surfaces();
    QCOMPARE(names(row), QStringList({ "APC64 DAW (APC64): Akai APC64, not set up" }));
    QVERIFY(InputOutputMap::isNotSurface(QStringLiteral("Mystery Keys")));

    // One click on the APC64: "Use as Akai APC64" patches it.
    std::unique_ptr<QMenu> use(tree.surfaceDeviceMenu(row->child(0)));
    QAction *useApc = menuAction(use.get(), "surfaceDeviceUse");
    QVERIFY(useApc != nullptr);
    QCOMPARE(useApc->text(), QStringLiteral("Use as Akai APC64"));
    useApc->trigger();
    tree.refresh();
    row = surfaces();
    QCOMPARE(row->childCount(), 1);
    QCOMPARE(row->child(0)->data(0, Qt::UserRole + 1).toInt(), 12);
    QVERIFY2(row->child(0)->text(1).contains("Akai APC64") && row->child(0)->text(1).contains("feedback yes")
             && row->child(0)->text(1).contains("init: Its display"), qPrintable(row->child(0)->text(1)));
    QCOMPARE(row->child(0)->childCount(), 3);

    // Unplugged: greyed, "not connected".
    m_stub->m_lineNames = QStringList() << QStringLiteral("(no device)");
    emit m_stub->configurationChanged();
    settle();
    tree.refresh();
    row = surfaces();
    QTreeWidgetItem *gone = nullptr;
    for (int i = 0; i < row->childCount(); ++i)
        if (row->child(i)->text(0).contains("APC64 DAW (APC64)"))
            gone = row->child(i);
    QVERIFY2(gone != nullptr, qPrintable(names(row).join(" | ")));
    QVERIFY2(gone->text(1).contains("not connected"), qPrintable(gone->text(1)));
    QCOMPARE(gone->foreground(0).color(), AppUtil::quietTextColor(tw->palette()));
    InputOutputMap::setNotSurface(QStringLiteral("Mystery Keys"), false);
    m_stub->m_hasFeedback = false;
}

void SurfaceMap_Test::theBoardLogDialogCopiesTheLog()
{
    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    m_doc->surfaceSetup()->boardLog()->note(0, QStringLiteral("hello from the bench"));
    BoardLogDialog d(m_doc, 0);
    d.show();
    settle();
    QCOMPARE(d.windowTitle(), QStringLiteral("Board Log: Akai APC40 mkII"));
    QPlainTextEdit *text = d.findChild<QPlainTextEdit *>("boardLogText");
    QVERIFY(text != nullptr);
    QVERIFY(text->toPlainText().contains("hello from the bench"));
    QVERIFY(text->toPlainText().contains("Input: APC40 mkII"));
    d.findChild<QPushButton *>("boardLogCopy")->click();
    // The header's time is made when the text is built: the copy and the check
    // below can fall either side of a second, so compare after the first line.
    const auto afterHeader = [](const QString &t) { return t.section(QLatin1Char('\n'), 1); };
    QVERIFY(QApplication::clipboard()->text().startsWith(QStringLiteral("Board log, universe 1, ")));
    QCOMPARE(afterHeader(QApplication::clipboard()->text()), afterHeader(d.logText()));
    // No feedback line: the lamp test says why.
    m_doc->inputOutputMap()->setOutputPatch(0, KOutputNone, QString(), 0, true);
    d.findChild<QPushButton *>("boardLogLampTest")->click();
    QVERIFY2(d.findChild<QLabel *>("boardLogStep")->text().contains("no feedback line"),
             qPrintable(d.findChild<QLabel *>("boardLogStep")->text()));
}

void SurfaceMap_Test::shots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    const QString prefix = qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"));

    SimMidiDevice apc(m_doc, m_stub, QStringLiteral("APC40 mkII"), 0, kApc, profile("Akai-APC40-mkII.qxi"));
    QVERIFY2(apc.plug(), qPrintable(apc.lastError()));
    SimMidiDevice pmj(m_doc, m_stub, kPmj, 1, kPmj, profile("PMJ-Black-1.qxi"));
    QVERIFY2(pmj.plug(), qPrintable(pmj.lastError()));
    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 2, kMaize,
                        profile("MaizeDMX-Playback-Controller.qxi"));
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    SimMidiDevice apc64(m_doc, m_stub, QStringLiteral("APC64 DAW"), 3, QStringLiteral("Akai APC64"),
                        profile("Akai-APC64.qxi"));
    QVERIFY2(apc64.plug(), qPrintable(apc64.lastError()));
    SimMidiDevice fp2(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 4, QStringLiteral("PreSonus FaderPort 2"),
                      profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(fp2.plug(), qPrintable(fp2.lastError()));
    SimMidiDevice lpd8(m_doc, m_stub, QStringLiteral("LPD8 mk2"), 6, QStringLiteral("Akai LPD8 mk2"),
                       profile("Akai-LPD8-mk2.qxi"));
    QVERIFY2(lpd8.plug(), qPrintable(lpd8.lastError()));
    SimMidiDevice p1m(m_doc, m_stub, QStringLiteral("iCON P1-M Port 1"), 7, QStringLiteral("iCON P1-M"),
                      profile("iCON-P1-M.qxi"));
    QVERIFY2(p1m.plug(), qPrintable(p1m.lastError()));
    // The P1-M with its strips given the groups (as a person gives them).
    for (const char *name : { "Front", "Back", "Sides", "Cyc" })
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QString::fromLatin1(name));
        m_doc->addFixtureGroup(g);
    }
    giveStrips(m_doc, 7);
    // A Timeline of three tracks for its Timeline mode.
    Show *p1mShow = new Show(m_doc);
    QVERIFY(m_doc->addFunction(p1mShow));
    for (const char *name : { "Drums", "Vocals", "Keys" })
    {
        Track *t = new Track(Function::invalidId(), p1mShow);
        t->setName(QString::fromLatin1(name));
        QVERIFY(p1mShow->addTrack(t));
    }
    BoardTransport::TimelineHandler p1mTimeline;
    p1mTimeline.show = [p1mShow]() { return p1mShow; };
    m_doc->controlMap()->transport()->setTimeline(p1mTimeline);
    settle();
    // A show with a few triggers, one only in a cue; a lit pad; a fader moved.
    ControlMap *cm = m_doc->controlMap();
    const char *names[] = { "Warm wash", "Cool wash", "Truss chase", "Blackout fade" };
    for (int i = 0; i < 4; ++i)
        cm->setBinding({ 0, quint32(kClip11 + i), ControlMap::function(scene(m_doc, names[i])->id()), ControlMap::Toggle });
    cm->setBinding({ 0, quint32(128 + 24), ControlMap::function(scene(m_doc, QStringLiteral("Stab"))->id()),
                     ControlMap::Toggle, ControlMap::Place(ControlMap::CuePlace, 4242) });
    cm->setBinding({ 2, quint32(128 + 0), ControlMap::function(scene(m_doc, QStringLiteral("Front"))->id()), ControlMap::Toggle });
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (int i = 0; i < 4; ++i)
        iom->sendFeedBack(0, quint32(kClip11 + i), uchar(2 * (5 + 16 * i)), QVariant());
    iom->sendFeedBack(1, 32896, 254, QVariant());

    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    SimMidiDevice mini(m_doc, m_stub, QStringLiteral("APC mini mk2 Control"), 5, QStringLiteral("Akai APC Mini mk2"),
                       profile("Akai-APCMini-mk2.qxi"));
    QVERIFY2(mini.plug(), qPrintable(mini.lastError()));
    settle();
    const QList<QPair<quint32, QString>> boards = { { 5, QStringLiteral("apcmini-mk2") }, { 0, QStringLiteral("apc40") }, { 1, QStringLiteral("pmj") },
                                                    { 2, QStringLiteral("maizedmx") }, { 3, QStringLiteral("apc64") }, { 4, QStringLiteral("faderport2") },
                                                    { 6, QStringLiteral("lpd8-mk2") }, { 7, QStringLiteral("icon-p1m") } };
    for (const QSize &size : sizes)
    {
        QScrollArea scroll;
        scroll.setWidgetResizable(true);
        ControlSurfacesPanel *hub = new ControlSurfacesPanel(m_doc);
        scroll.setWidget(hub);
        // The page sits beside Connections' list: about 240 px of the window.
        scroll.resize(size.width() - 240, size.height() - 120);
        scroll.show();
        settle();
        for (const auto &b : boards)
        {
            /* The P1-M alone, as its footer chip shows it: another board's
               wider drawing (the LPD8s') would scroll the page sideways. */
            if (b.first == 7)
                hub->surfaceMaps()->showOnly(b.first);
            else
                hub->surfaceMaps()->showMap(b.first);
            if (b.first == 0)
            {
                apc.set(QStringLiteral("#%1").arg(kFader1 | (2 << 12)), 90);
                apc.press(QStringLiteral("#%1").arg(kClip11 + 1));
            }
            if (b.first == 1)
                pmj.set(QStringLiteral("Ch 3"), 100);
            if (b.first == 2)
                maize.press(QStringLiteral("X3"));
            if (b.first == 3)
                apc64.set(QStringLiteral("Touch strip 2"), 70);
            if (b.first == 4)
                fp2.set(QStringLiteral("Fader"), 80);
            if (b.first == 6)
                lpd8.set(QStringLiteral("Knob K1"), 100);
            settle();
            const QString file = QStringLiteral("%1/%2-surfacemap-%3-%4x%5.png")
                                     .arg(dir, prefix, b.second).arg(size.width()).arg(size.height());
            QVERIFY(scroll.grab().save(file));
            // The whole drawing, whatever the window shows of it.
            if (SurfaceMapView *whole = hub->surfaceMaps()->view(b.first))
                QVERIFY(whole->grab().save(QStringLiteral("%1/%2-board-%3-%4x%5.png")
                                               .arg(dir, prefix, b.second).arg(size.width()).arg(size.height())));
            // The PMJ's keys read what is printed on them; the job is the small caption.
            if (b.first == 1)
                if (SurfaceMapView *whole = hub->surfaceMaps()->view(b.first))
                {
                    whole->grab();
                    QCOMPARE(whole->paintedLabel(32945), QStringLiteral("Seq"));
                    QCOMPARE(whole->paintedSub(32945), QStringLiteral("Blind"));
                    QCOMPARE(whole->paintedLabel(32918), QStringLiteral("O"));
                    QCOMPARE(whole->paintedSub(32918), QStringLiteral("Blackout"));
                    QCOMPARE(whole->paintedLabel(32949), QStringLiteral("Macros"));
                    QVERIFY2(whole->paintedSub(32949).contains(QStringLiteral("coming")), qPrintable(whole->paintedSub(32949)));
                }
            // And the table above it.
            if (SurfaceControlTable *t = hub->surfaceMaps()->table(b.first))
                QVERIFY(t->grab().save(QStringLiteral("%1/%2-table-%3-%4x%5.png")
                                           .arg(dir, prefix, b.second).arg(size.width()).arg(size.height())));
            apc.release(QStringLiteral("#%1").arg(kClip11 + 1));
            maize.release(QStringLiteral("X3"));
        }
        // The P1-M in its Timeline mode: the header and the strips say the tracks.
        BoardTransport *bt = m_doc->controlMap()->transport();
        QVERIFY(bt->setMode(7, BoardTransport::Timeline));
        hub->surfaceMaps()->showOnly(7);
        settle();
        QVERIFY(scroll.grab().save(QStringLiteral("%1/%2-surfacemap-icon-p1m-timeline-%3x%4.png")
                                       .arg(dir, prefix).arg(size.width()).arg(size.height())));
        if (SurfaceMapView *whole = hub->surfaceMaps()->view(7))
            QVERIFY(whole->grab().save(QStringLiteral("%1/%2-board-icon-p1m-timeline-%3x%4.png")
                                           .arg(dir, prefix).arg(size.width()).arg(size.height())));
        QVERIFY(bt->setMode(7, BoardTransport::Cues));
        hub->surfaceMaps()->showAll();
        settle();
    }
    m_doc->controlMap()->transport()->clearTimeline();
}

void SurfaceMap_Test::boardShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    m_doc->inputOutputMap()->loadProfiles(QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/")));
    m_stub->m_hasFeedback = true;
    m_stub->m_acceptShowControl = true;
    SimMidiDevice fp2(m_doc, m_stub, QStringLiteral("PreSonus FP2"), 0, QStringLiteral("PreSonus FaderPort 2"),
                      profile("PreSonus-FaderPort-2.qxi"));
    QVERIFY2(fp2.plug(), qPrintable(fp2.lastError()));
    // What a fader move and a Shift+Stop look like in the log.
    fp2.raw(QByteArray::fromHex("90687f"));
    for (int v = 0x30; v < 0x48; v += 4)
        fp2.raw(QByteArray::fromHex(QByteArray("e000") + QByteArray::number(v, 16)));
    fp2.raw(QByteArray::fromHex("906800"));
    fp2.raw(QByteArray::fromHex("90467f"));
    fp2.raw(QByteArray::fromHex("905d7f"));
    fp2.raw(QByteArray::fromHex("905d00"));
    fp2.raw(QByteArray::fromHex("904600"));
    m_doc->inputOutputMap()->sendFeedBack(0, 513, 140, QVariant());
    // Plugged in, not set up: the APC64's ports and a keyboard.
    m_stub->m_lineNames << QStringLiteral("APC64 DAW (APC64)") << QStringLiteral("APC64 Notes (APC64)")
                        << QStringLiteral("APC64 MIDI (APC64)") << QStringLiteral("APC64 Custom (APC64)")
                        << QStringLiteral("Launchkey MK4 49 MIDI Out") << QStringLiteral("USB2.0-MIDI Port 1");
    emit m_stub->configurationChanged();
    settle();
    for (const QSize &size : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        const QString tag = QStringLiteral("%1x%2").arg(size.width()).arg(size.height());
        {
            BoardLogDialog d(m_doc, 0);
            d.resize(qMin(size.width() - 100, 820 + (size.width() - 1024) / 3), qMin(size.height() - 100, 520));
            d.show();
            QVERIFY(QTest::qWaitForWindowExposed(&d));
            settle();
            QVERIFY(d.grab().save(dir + QStringLiteral("/board-log-%1.png").arg(tag)));
        }
        {
            ConnectionsTree tree(m_doc);
            tree.setShowControlPanel(new QWidget(&tree));
            tree.setShowControlRows({ { "surfaces", "Control surfaces", "" } });
            tree.resize(size);
            tree.show();
            QVERIFY(QTest::qWaitForWindowExposed(&tree));
            tree.refresh();
            if (QTreeWidget *tw = tree.findChild<QTreeWidget *>())
                tw->expandAll();
            settle();
            QVERIFY(tree.grab().save(dir + QStringLiteral("/control-surfaces-devices-%1.png").arg(tag)));
        }
        {
            QMainWindow mw;
            FooterBar *bar = new FooterBar(&mw);
            mw.setStatusBar(bar);
            mw.setCentralWidget(new QWidget(&mw));
            bar->addWidget(new QLabel(QStringLiteral("Show Status: ready"), bar));
            SurfaceChips *chips = new SurfaceChips(m_doc, bar);
            bar->addPermanentWidget(chips);
            bar->addPermanentWidget(new QLabel(QStringLiteral("DESIGN"), bar));
            mw.resize(size);
            mw.show();
            QVERIFY(QTest::qWaitForWindowExposed(&mw));
            bar->showMessage(QStringLiteral("Design mode. The footer does not go live: use Control ▸ Operate (⌘F12)."));
            bar->showMessage(QStringLiteral("FaderPort: Shift+Stop stops."));
            settle();
            QVERIFY(bar->grab().save(dir + QStringLiteral("/footer-one-message-%1.png").arg(tag)));
            std::unique_ptr<QMenu> menu(chips->boardMenu(0));
            QVERIFY(menu != nullptr);
            menu->popup(chips->mapToGlobal(QPoint(0, 0)));
            settle();
            QVERIFY(menu->grab().save(dir + QStringLiteral("/board-menu-%1.png").arg(tag)));
            menu->close();
        }
    }
    m_stub->m_hasFeedback = false;
    m_stub->m_acceptShowControl = false;
}

namespace
{
/* A PT-P710BT with @a tape in it: what it is sent, by the tape each page is for. */
struct TapePrinter
{
    QMutex lock;            // its link runs on the print's thread
    int tape = 9;
    QList<int> printed;
};

class TapeLink final : public PTouch::Link
{
public:
    explicit TapeLink(TapePrinter *p) : m_p(p) {}
    bool open(QString *) override { return true; }
    bool write(const QByteArray &bytes) override
    {
        QMutexLocker l(&m_p->lock);
        if (bytes == PTouch::statusRequest())
        {
            m_out += status(PTouch::Reply);
            return true;
        }
        const qsizetype at = bytes.indexOf(QByteArray::fromHex("1b697a"));     // the page's media: its tape is byte 5
        m_p->printed << int(bytes.at(at + 5));
        m_out += status(PTouch::Completed);
        return true;
    }
    QByteArray read(int max, int) override
    {
        const QByteArray b = m_out.left(max);
        m_out.remove(0, b.size());
        return b;
    }
    bool isThere() override { return true; }
    void close() override {}

private:
    QByteArray status(int type) const
    {
        QByteArray b = QByteArray::fromHex("802042307630") + QByteArray(26, '\0');
        b[10] = char(m_p->tape);
        b[11] = char(1);
        b[18] = char(type);
        return b;
    }
    TapePrinter *m_p;
    QByteArray m_out;
};
}

void SurfaceMap_Test::aBoardPulledAsItsKeyLabelsAreOpen()
{
    SimMidiDevice nano(m_doc, m_stub, QStringLiteral("nanoKONTROL2 SLIDER/KNOB"), 0,
                       QStringLiteral("KORG nanoKONTROL2"), profile("KORG-nanoKONTROL2.qxi"));
    QVERIFY2(nano.plug(), qPrintable(nano.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    QPointer<SurfaceMapView> drawing = maps.view(0);
    QVERIFY(!drawing.isNull());
    QPushButton *labels = maps.findChild<QPushButton *>(QStringLiteral("surfaceKeyLabels0"));
    QVERIFY(labels != nullptr);

    /* The window lives in the button's own call: taken down with the drawing,
       it was freed twice. */
    bool open = false, stayed = false;
    QTimer::singleShot(0, this, [&]() {
        QPointer<QWidget> dlg = QApplication::activeModalWidget();
        open = !dlg.isNull();
        QVERIFY(nano.unplug());
        QTest::qWait(300);
        stayed = !dlg.isNull() && !drawing.isNull();
        if (stayed)
            dlg->close();
    });
    labels->click();
    QVERIFY(open);
    QVERIFY(stayed);
    // Shut: drawn again, as the board is now.
    QTRY_VERIFY_WITH_TIMEOUT(drawing.isNull(), 2000);
}

void SurfaceMap_Test::thePTouchPrintsStripsATapeAtATime()
{
    const QString nk = QStringLiteral("KORG nanoKONTROL2");
    auto forget = [nk]() {
        QSettings().remove(LabelStripOffer::settingKey(nk));
        QSettings().remove(LabelStripOffer::wordsKey(nk));
        PTouch::setLinkForTest(nullptr, false);
    };
    forget();
    auto back = qScopeGuard(forget);
    TapePrinter printer;
    PTouch::setLinkForTest([&printer]() { return new TapeLink(&printer); }, true);

    SimMidiDevice nano(m_doc, m_stub, QStringLiteral("nanoKONTROL2 SLIDER/KNOB"), 0, nk, profile("KORG-nanoKONTROL2.qxi"));
    QVERIFY2(nano.plug(), qPrintable(nano.lastError()));
    settle();
    QWidget parent;
    LabelStripOffer *o = LabelStripOffer::offer(m_doc, 0, nk, &parent);
    QVERIFY(o != nullptr);
    o->print();
    SurfaceKeyLabelsDialog *dlg = parent.findChild<SurfaceKeyLabelsDialog *>();
    QVERIFY(dlg != nullptr);
    dlg->show();
    // S 1 to S 8 takes 9 mm tape, the two others 6 mm.
    QCOMPARE(int(dlg->strips().size()), 3);

    /* Each box: 9 mm is in; its Load 6 mm is not heeded, so the printer says
       so and the 6 mm is asked for again; then it is in. */
    QStringList asked;
    QTimer hand;
    hand.setInterval(20);
    connect(&hand, &QTimer::timeout, &hand, [&]() {
        QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (box == nullptr || box->property("answered").toBool())
            return;
        box->setProperty("answered", true);
        asked << box->informativeText();
        if (asked.size() == 3)
        {
            QMutexLocker l(&printer.lock);
            printer.tape = 6;
        }
        QAbstractButton *print = box->findChild<QAbstractButton *>(QStringLiteral("ptouchPrint"));
        if (print != nullptr && asked.size() < 4)
            print->click();
        else
            box->reject();
    });
    hand.start();
    QTest::mouseClick(dlg->findChild<QPushButton *>(QStringLiteral("keyLabelPrint")), Qt::LeftButton);
    auto printed = [&printer]() {
        QMutexLocker l(&printer.lock);
        return printer.printed;
    };
    QTRY_COMPARE(printed(), QList<int>({ 9, 6, 6 }));
    QTRY_VERIFY(!PTouchJob::isPrinting());
    settle();
    hand.stop();
    QVERIFY2(asked.size() == 3, qPrintable(asked.join(QLatin1Char('|'))));
    QVERIFY2(asked.at(0).startsWith(QStringLiteral("Load 9 mm TZe tape in the printer for S 1 to S 8.")), qPrintable(asked.at(0)));
    QVERIFY2(asked.at(1).startsWith(QStringLiteral("Printed.\nLoad 6 mm")), qPrintable(asked.at(1)));
    QVERIFY2(asked.at(2).contains(QStringLiteral("has 9 mm tape in it")) && asked.at(2).contains(QStringLiteral("Load 6 mm")),
             qPrintable(asked.at(2)));
    QCOMPARE(dlg->findChild<QLabel *>(QStringLiteral("keyLabelPrintStatus"))->text(), QStringLiteral("Printed."));
    // What came out is kept: every row, so nothing to offer again.
    QCOMPARE(int(QSettings().value(LabelStripOffer::wordsKey(nk)).toMap().size()), 3);
    QVERIFY(LabelStripOffer::offer(m_doc, 0, nk, &parent) == nullptr);
    delete dlg;
}

void SurfaceMap_Test::theNanoKontrol2AndTheMaizeDmxPrintTheirStrips()
{
    const QString nk = QStringLiteral("KORG nanoKONTROL2");
    auto forget = [nk]() {
        for (const QString &p : { nk, kMaize })
        {
            QSettings().remove(LabelStripOffer::settingKey(p));
            QSettings().remove(LabelStripOffer::wordsKey(p));
        }
    };
    forget();
    auto settingsBack = qScopeGuard(forget);
    SimMidiDevice nano(m_doc, m_stub, QStringLiteral("nanoKONTROL2 SLIDER/KNOB"), 0, nk, profile("KORG-nanoKONTROL2.qxi"));
    QVERIFY2(nano.plug(), qPrintable(nano.lastError()));
    settle();
    // The words are the show's hit buttons.
    auto words = [](const QList<SurfaceKeyLabels::Strip> &strips, const QString &name) {
        QStringList says;
        for (const SurfaceKeyLabels::Strip &st : strips)
            for (const SurfaceKeyLabels::Key &k : st.keys)
                if (st.name == name)
                    says << SurfaceKeyLabels::stripText(k);
        return says;
    };
    auto numbered = [](const QString &word, int n) {
        QStringList l;
        for (int i = 1; i <= n; ++i)
            l << word.arg(i);
        return l;
    };
    QWidget parent;
    QPointer<LabelStripOffer> o = LabelStripOffer::offer(m_doc, 0, nk, &parent);
    QVERIFY2(!o.isNull(), "no offer for the nanoKONTROL2");
    o->print();
    SurfaceKeyLabelsDialog *dlg = parent.findChild<SurfaceKeyLabelsDialog *>();
    QVERIFY(dlg != nullptr);
    QTRY_VERIFY(o.isNull());
    QStringList names;
    for (const SurfaceKeyLabels::Strip &st : dlg->strips())
        names << st.name;
    names.sort();
    QCOMPARE(names, QStringList({ QStringLiteral("R 1 to R 8"), QStringLiteral("REW to REC"), QStringLiteral("S 1 to S 8") }));
    QCOMPARE(words(dlg->strips(), QStringLiteral("S 1 to S 8")), numbered(QStringLiteral("H%1"), 8));
    QCOMPARE(words(dlg->strips(), QStringLiteral("R 1 to R 8")), numbered(QStringLiteral("Show %1"), 8));
    const QString stock = dlg->stockLine();
    QVERIFY2(stock.contains(QStringLiteral("above their keys: S 1 to S 8")), qPrintable(stock));
    QVERIFY2(stock.contains(QStringLiteral("below their keys: R 1 to R 8")), qPrintable(stock));
    QVERIFY2(stock.contains(QStringLiteral("9 mm")) && stock.contains(QStringLiteral("6 mm")), qPrintable(stock));
    QVERIFY2(!dlg->sizeLine().contains(QStringLiteral("not measured")), qPrintable(dlg->sizeLine()));
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
    {
        dlg->resize(640, 380);
        dlg->show();
        settle();
        QVERIFY(dlg->grab().save(dir + QStringLiteral("/nanokontrol2-print-key-labels.png")));
        SurfaceMaps maps(m_doc);
        maps.resize(1180, 640);
        maps.show();
        settle();
        QVERIFY(maps.view(0)->grab().save(dir + QStringLiteral("/nanokontrol2-map.png")));
    }
    if (!dir.isEmpty())
    {
        QString error;
        QCOMPARE(int(SurfaceKeyLabels::writeStripPngs(dir, dlg->strips(), 12, &error).size()), 3);
    }
    // One label a key: the 16 hit buttons, GO and Back, not the 35 keys.
    dlg->setRowStrips(false);
    QCOMPARE(int(dlg->keys().size()), 18);
    dlg->setTapeMm(0);
    QCOMPARE(int(dlg->keys().size()), 35);      // a sheet still has every key
    delete dlg;

    SimMidiDevice maize(m_doc, m_stub, QStringLiteral("USB2.0-MIDI Port 1"), 1, kMaize,
                        profile("MaizeDMX-Playback-Controller.qxi"));
    QVERIFY2(maize.plug(), qPrintable(maize.lastError()));
    settle();
    QVERIFY(LabelStripOffer::offer(m_doc, 1, kMaize, &parent) == nullptr);
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(1);
    QVERIFY(mv != nullptr);
    SurfaceKeyLabelsDialog md(mv);
    md.setTapeMm(12);
    md.setRowStrips(true);
    QCOMPARE(int(md.strips().size()), 2);
    QCOMPARE(md.strips().first().name, QStringLiteral("1 to 10"));
    QCOMPARE(words(md.strips(), QStringLiteral("1 to 10")), numbered(QStringLiteral("H%1"), 10));
    QCOMPARE(words(md.strips(), md.strips().last().name), numbered(QStringLiteral("Show %1"), 10));
    QVERIFY2(md.sizeLine().contains(QStringLiteral("not measured")), qPrintable(md.sizeLine()));
    if (!dir.isEmpty())
    {
        QString error;
        QCOMPARE(int(SurfaceKeyLabels::writeStripPngs(dir, md.strips(), 12, &error).size()), 2);
    }
}

void SurfaceMap_Test::theXTouchOffersItsLabelStripsOnce()
{
    const QString xt = QStringLiteral("Behringer X-Touch");
    QSettings().remove(LabelStripOffer::settingKey(xt));
    QSettings().remove(LabelStripOffer::wordsKey(xt));
    auto settingsBack = qScopeGuard([xt]() {
        QSettings().remove(LabelStripOffer::settingKey(xt));
        QSettings().remove(LabelStripOffer::wordsKey(xt));
    });
    m_stub->m_hasFeedback = true;
    auto stubBack = qScopeGuard([this]() { m_stub->m_hasFeedback = false; });
    SimMidiDevice board(m_doc, m_stub, QStringLiteral("X-Touch INT"), 0, xt, profile("Behringer-X-Touch.qxi"));
    QVERIFY2(board.plug(), qPrintable(board.lastError()));
    settle();
    QWidget parent;
    QVERIFY(LabelStripOffer::due(xt));
    QPointer<LabelStripOffer> o = LabelStripOffer::offer(m_doc, 0, xt, &parent);
    QVERIFY2(!o.isNull(), "no offer for the X-Touch");
    QVERIFY(o->isVisible());
    QVERIFY(!o->isModal());
    const QList<SurfaceKeyLabels::Strip> strips = o->strips();
    QStringList names;
    for (const SurfaceKeyLabels::Strip &st : strips)
        names << st.name;
    // MARKER to SOLO too: REPLACE is this computer's Shift+Update.
    QCOMPARE(names, QStringList({ QStringLiteral("F1 to F8"), QStringLiteral("MIDI to USER"), QStringLiteral("MARKER to SOLO") }));
    // What the map gives the keys: F1's job, MIDI picking the Cues mode.
    QVERIFY(SurfaceKeyLabels::needsLabel(strips.at(0).keys.first()));
    QCOMPARE(strips.at(1).keys.first().face, QStringLiteral("MIDI"));
    QCOMPARE(SurfaceKeyLabels::stripText(strips.at(1).keys.first()), o->view()->jobTextNoPage(190));
    // The hit keys, from the show's hit buttons.
    auto hitWords = [](const SurfaceMapView *view) {
        QStringList words;
        for (quint32 ch = 212; ch <= 215; ++ch)
            words << view->briefTextNoPage(ch);
        return words;
    };
    QCOMPARE(hitWords(o->view()), QStringList({ "H1", "H2", "H3", "H4" }));
    QStringList marker;
    for (const SurfaceKeyLabels::Key &k : strips.at(2).keys)
        marker << SurfaceKeyLabels::stripText(k);
    for (const char *word : { "H1", "H2", "H3", "H4" })
        QVERIFY2(marker.contains(QLatin1String(word)), qPrintable(marker.join(QLatin1Char(','))));
    {
        HitButtons *hits = m_doc->hitButtons();
        auto back = qScopeGuard([hits]() { hits->reset(); settle(); });
        HitButtons::Changes changes;
        changes.insert({ xt, 215 }, HitButtons::showHit(1));
        hits->setChanges(changes, QStringList());
        settle();
        const_cast<SurfaceMapView *>(o->view())->refresh();     // as the board's map does on a change
        QCOMPARE(hitWords(o->view()).last(), QStringLiteral("Show 1"));
    }
    QVERIFY(o->findChild<QLabel *>(QStringLiteral("labelStripOfferText"))->text().contains(QStringLiteral("F1 to F8")));
    // One window a board.
    QCOMPARE(LabelStripOffer::offer(m_doc, 0, xt, &parent), o.data());

    // Not Now: asked again the next time.
    o->notNow();
    QCOMPARE(o->answer(), LabelStripOffer::NotNow);
    QTRY_VERIFY(o.isNull());
    QVERIFY(LabelStripOffer::due(xt));
    o = LabelStripOffer::offer(m_doc, 0, xt, &parent);
    QVERIFY(!o.isNull());
    // Don't Ask Again: never again on this computer.
    o->never();
    QTRY_VERIFY(o.isNull());
    QVERIFY(!LabelStripOffer::due(xt));
    QVERIFY(LabelStripOffer::offer(m_doc, 0, xt, &parent) == nullptr);

    // Print Label Strips…: Print Key Labels on its strips, 12 mm tape; not asked again.
    QSettings().remove(LabelStripOffer::settingKey(xt));
    o = LabelStripOffer::offer(m_doc, 0, xt, &parent);
    QVERIFY(!o.isNull());
    o->print();
    QVERIFY(!LabelStripOffer::due(xt));
    SurfaceKeyLabelsDialog *dlg = parent.findChild<SurfaceKeyLabelsDialog *>();
    QVERIFY(dlg != nullptr);
    QTRY_VERIFY(o.isNull());     // the dialog keeps the board's map it reads
    QVERIFY(dlg->rowStrips());
    QCOMPARE(dlg->tapeMm(), 12);
    QCOMPARE(dlg->strips().size(), 3);
    QVERIFY(dlg->stockLine().contains(QStringLiteral("F1 to F8")));
    QVERIFY(!dlg->sizeLine().isEmpty());
    // One label a key, as before.
    dlg->setRowStrips(false);
    QVERIFY(!dlg->rowStrips());
    dlg->setRowStrips(true);

    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
    {
        QStringList made;
        QString error;
        QVERIFY2(dlg->savePngs(dir + QStringLiteral("/xtouch-strips"), &made, &error), qPrintable(error));
        QVERIFY2(dlg->savePdf(dir + QStringLiteral("/xtouch-strips/xtouch-strips-tape12.pdf"), &error), qPrintable(error));
        dlg->setTapeMm(24);
        QVERIFY2(dlg->savePngs(dir + QStringLiteral("/xtouch-strips"), &made, &error), qPrintable(error));
        dlg->setTapeMm(12);
        dlg->resize(640, 360);
        dlg->show();
        settle();
        QVERIFY(dlg->grab().save(dir + QStringLiteral("/xtouch-strips/print-key-labels-strips.png")));
    }
    delete dlg;
}

/* The owner, 2026-12-23: "does our labeling system handle that case?" -- a
   key given another job after its strip was printed (the hazard keys on
   LATCH, TOUCH, GROUP). What a printed strip said is kept; when a key's job
   differs (or a row needs a strip it never had), the board offers new
   strips for those rows only, naming the keys. A row that names a narrower
   tape (9 mm) prints on it, after the 12 mm rows, and the print step says
   which tape to load. The map says why each key's light is on. */
void SurfaceMap_Test::theXTouchOffersNewStripsWhenAKeysJobChanges()
{
    const QString xt = QStringLiteral("Behringer X-Touch");
    auto clear = [xt]() {
        QSettings().remove(LabelStripOffer::settingKey(xt));
        QSettings().remove(LabelStripOffer::wordsKey(xt));
    };
    clear();
    auto settingsBack = qScopeGuard(clear);
    m_stub->m_hasFeedback = true;
    auto stubBack = qScopeGuard([this]() { m_stub->m_hasFeedback = false; });
    SimMidiDevice board(m_doc, m_stub, QStringLiteral("X-Touch INT"), 0, xt, profile("Behringer-X-Touch.qxi"));
    QVERIFY2(board.plug(), qPrintable(board.lastError()));
    settle();
    QWidget parent;
    const QString mode = LabelStripOffer::modeOf(m_doc, 0);

    // Printed: what the strips said kept; offered again only when a key changes.
    QPointer<LabelStripOffer> o = LabelStripOffer::offer(m_doc, 0, xt, &parent);
    QVERIFY(!o.isNull());
    const QList<SurfaceKeyLabels::Strip> printed = o->strips();
    QVERIFY(o->changedKeys().isEmpty());
    o->close();
    QTRY_VERIFY(o.isNull());
    LabelStripOffer::notePrinted(xt, mode, printed);
    QVERIFY(!LabelStripOffer::due(xt));
    QVERIFY(LabelStripOffer::offer(m_doc, 0, xt, &parent) == nullptr);
    QVERIFY(LabelStripOffer::changes(xt, mode, printed).isEmpty());

    // F1's job was another when it was printed: that key named, its row offered.
    QVariantMap kept = QSettings().value(LabelStripOffer::wordsKey(xt)).toMap();
    QVariantMap row = kept.value(QStringLiteral("F1 to F8")).toMap();
    QStringList words = row.value(QStringLiteral("words")).toStringList();
    QVERIFY(!words.isEmpty());
    const QString f1 = words.first().section(QLatin1Char('='), 0, 0);
    words[0] = f1 + QStringLiteral("=Old job");
    row.insert(QStringLiteral("words"), words);
    kept.insert(QStringLiteral("F1 to F8"), row);
    QSettings().setValue(LabelStripOffer::wordsKey(xt), kept);
    QStringList rows;
    const QStringList changed = LabelStripOffer::changes(xt, mode, printed, &rows);
    QCOMPARE(rows, QStringList({ QStringLiteral("F1 to F8") }));
    QCOMPARE(changed.size(), 1);
    QVERIFY2(changed.first().startsWith(f1 + QStringLiteral(": ")) && changed.first().endsWith(QStringLiteral("was Old job")),
             qPrintable(changed.first()));
    // Read in another of the board's modes: not compared (its keys say other things there).
    QVERIFY(LabelStripOffer::changes(xt, mode + QStringLiteral("9"), printed).isEmpty());

    o = LabelStripOffer::offer(m_doc, 0, xt, &parent);
    QVERIFY2(!o.isNull(), "no reprint offer");
    QCOMPARE(o->changedRows(), rows);
    QVERIFY(o->findChild<QLabel *>(QStringLiteral("labelStripOfferText"))->text().contains(QStringLiteral("was Old job")));
    o->print();
    SurfaceKeyLabelsDialog *dlg = parent.findChild<SurfaceKeyLabelsDialog *>();
    QVERIFY(dlg != nullptr);
    QTRY_VERIFY(o.isNull());
    // Only the changed row.
    QCOMPARE(dlg->strips().size(), 1);
    QCOMPARE(dlg->strips().first().name, QStringLiteral("F1 to F8"));
    // Saved: kept as printed, nothing to offer.
    const QString tmp = QDir::temp().absoluteFilePath(QStringLiteral("qlc-strips-%1").arg(QCoreApplication::applicationPid()));
    QString error;
    QVERIFY2(dlg->savePngs(tmp, nullptr, &error), qPrintable(error));
    QDir(tmp).removeRecursively();
    QVERIFY(LabelStripOffer::changes(xt, mode, dlg->strips()).isEmpty());
    delete dlg;

    // A hazard key learned on LATCH: its row needs a strip now, offered.
    DeskRecord *desk = m_doc->deskRecord();
    QVERIFY(desk->learn(DeskRecord::HazardArm));
    QVERIFY(board.noteOn(1, 78, 127));
    QVERIFY(board.noteOn(1, 78, 0));
    settle();
    QVERIFY(desk->isLive(DeskRecord::HazardArm));
    o = LabelStripOffer::offer(m_doc, 0, xt, &parent);
    QVERIFY2(!o.isNull(), "no offer for the hazard key's row");
    QVERIFY2(o->changedRows().contains(QStringLiteral("CONTROL to ENTER")), qPrintable(o->changedRows().join(QLatin1Char('|'))));
    // The map says why LATCH's light is its job's, and MARKER's is kept off.
    QVERIFY2(!o->view()->toolTipFor(206).contains(QStringLiteral("kept off")), qPrintable(o->view()->toolTipFor(206)));
    QVERIFY2(o->view()->toolTipFor(212).contains(QStringLiteral("Another program lit it")),
             qPrintable(o->view()->toolTipFor(212)));
    o->never();
    QTRY_VERIFY(o.isNull());
    QVERIFY(LabelStripOffer::offer(m_doc, 0, xt, &parent) == nullptr);   // Don't Ask Again: no reprint either
    desk->clear(DeskRecord::HazardArm);

    // Tape a row: a narrow row's 9 mm (7 mm printed), after the 12 mm rows, said.
    // (SAVE and ENTER are not one row on the board, owner 12-23: no such strip.)
    const SurfaceLayout xtLayout = SurfaceLayout::forProfile(xt);
    for (const SurfaceLayout::LabelStrip &ls : xtLayout.labelStrips())
    {
        QVERIFY(ls.name != QLatin1String("SAVE to ENTER"));
        if (ls.name == QLatin1String("MARKER to SOLO"))
            QCOMPARE(ls.tapeMm, 9);        // the 10 mm gap over the transport keys
    }
    QCOMPARE(SurfaceKeyLabels::printableMm(9), 7.0);
    QVERIFY(SurfaceKeyLabels::tapeWidths().contains(9));
    SurfaceKeyLabels::Strip a, b, c;
    a.name = QStringLiteral("F1 to F8");
    b.name = QStringLiteral("Narrow row");
    b.tapeMm = 9;
    c.name = QStringLiteral("MIDI to USER");
    for (SurfaceKeyLabels::Strip *st : { &a, &b, &c })
    {
        st->pitchMm = 15.71;
        st->lengthMm = 4 * 15.71;
        SurfaceKeyLabels::Key k;
        k.face = QStringLiteral("SAVE");
        k.text = QStringLiteral("Store");
        st->keys << k;
        st->centresMm << 7.85;
    }
    const auto groups = SurfaceKeyLabels::byTape({ a, b, c }, 12);
    QCOMPARE(groups.size(), 2);
    QCOMPARE(groups.at(0).first, 12);
    QCOMPARE(groups.at(0).second.size(), 2);
    QCOMPARE(groups.at(1).first, 9);
    QCOMPARE(SurfaceKeyLabels::loadLine({ a, b, c }, 12),
             QStringLiteral("Load 12 mm tape: F1 to F8, MIDI to USER. Then 9 mm: Narrow row."));
    // The 9 mm strip is 7 mm high at the tape's 180 dpi; the 12 mm one 9 mm.
    QCOMPARE(SurfaceKeyLabels::stripLabel(b, 12).height(), int(7.0 * SurfaceKeyLabels::kTapeDpi / 25.4));
    QCOMPARE(SurfaceKeyLabels::stripLabel(a, 12).height(), int(9.0 * SurfaceKeyLabels::kTapeDpi / 25.4));
    QStringList made = SurfaceKeyLabels::writeStripPngs(tmp, { a, b }, 12);
    QCOMPARE(made.size(), 2);
    QVERIFY(made.at(1).endsWith(QStringLiteral("-tape9.png")));
    const QString pdf = tmp + QStringLiteral("/mixed.pdf");
    QVERIFY(SurfaceKeyLabels::writeStripPdf(pdf, { a, b }, 12));
    QVERIFY(QFileInfo(pdf).size() > 0);
    QDir(tmp).removeRecursively();
}

void SurfaceMap_Test::siteBoardShots_data()
{
    QTest::addColumn<QString>("port");
    QTest::addColumn<QString>("profileName");
    QTest::addColumn<QString>("file");
    QTest::addColumn<QString>("out");
    QTest::newRow("x-touch") << QStringLiteral("X-Touch INT") << QStringLiteral("Behringer X-Touch")
                             << QStringLiteral("Behringer-X-Touch.qxi") << QStringLiteral("x-touch");
    QTest::newRow("x-touch one") << QStringLiteral("X-TOUCH ONE") << QStringLiteral("Behringer X-Touch One")
                                 << QStringLiteral("Behringer-X-Touch-One.qxi") << QStringLiteral("x-touch-one");
    QTest::newRow("apc40") << QStringLiteral("APC40 mkII") << kApc << QStringLiteral("Akai-APC40-mkII.qxi")
                           << QStringLiteral("apc40-mkii");
    QTest::newRow("apc64") << QStringLiteral("APC64 DAW") << QStringLiteral("Akai APC64")
                           << QStringLiteral("Akai-APC64.qxi") << QStringLiteral("apc64");
    QTest::newRow("apc mini") << QStringLiteral("APC mini mk2 Control") << QStringLiteral("Akai APC Mini mk2")
                              << QStringLiteral("Akai-APCMini-mk2.qxi") << QStringLiteral("apc-mini-mk2");
    QTest::newRow("lpd8 mk2") << QStringLiteral("LPD8 mk2") << QStringLiteral("Akai LPD8 mk2")
                              << QStringLiteral("Akai-LPD8-mk2.qxi") << QStringLiteral("lpd8-mk2");
    QTest::newRow("pmj") << kPmj << kPmj << QStringLiteral("PMJ-Black-1.qxi") << QStringLiteral("pmj-black-1");
    QTest::newRow("maizedmx") << QStringLiteral("USB2.0-MIDI Port 1") << kMaize
                              << QStringLiteral("MaizeDMX-Playback-Controller.qxi") << QStringLiteral("maizedmx");
    QTest::newRow("faderport 2") << QStringLiteral("PreSonus FP2") << QStringLiteral("PreSonus FaderPort 2")
                                 << QStringLiteral("PreSonus-FaderPort-2.qxi") << QStringLiteral("faderport-2");
    QTest::newRow("p1-m") << QStringLiteral("iCON P1-M Port 1") << QStringLiteral("iCON P1-M")
                          << QStringLiteral("iCON-P1-M.qxi") << QStringLiteral("icon-p1-m");
}

void SurfaceMap_Test::siteBoardShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    QFETCH(QString, port);
    QFETCH(QString, profileName);
    QFETCH(QString, file);
    QFETCH(QString, out);
    m_stub->m_hasFeedback = true;
    // A show with four groups, so a board with strips has them to name.
    for (const char *name : { "Front", "Back", "Sides", "Cyc" })
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QString::fromLatin1(name));
        m_doc->addFixtureGroup(g);
    }
    SimMidiDevice board(m_doc, m_stub, port, 0, profileName, profile(file));
    QVERIFY2(board.plug(), qPrintable(board.lastError()));
    giveStrips(m_doc, 0);
    QScrollArea scroll;
    scroll.setWidgetResizable(true);
    ControlSurfacesPanel *hub = new ControlSurfacesPanel(m_doc);
    scroll.setWidget(hub);
    scroll.resize(1440 - 240, 900 - 120);
    scroll.show();
    settle();
    hub->surfaceMaps()->showOnly(0);
    settle();
    SurfaceMapView *whole = hub->surfaceMaps()->view(0);
    QVERIFY2(whole != nullptr, "no map of the board");
    QVERIFY(whole->grab().save(QStringLiteral("%1/site-board-%2.png").arg(dir, out)));
    m_stub->m_hasFeedback = false;
}

/* Assign to Control… with a board's key (the X-Touch's DROP, 2026-12-23): it
   is pressed, assigned, kept, and fires the hit in Design, in every mode of
   the board, for an unnamed hit too. */
namespace
{
    /** Ticks of the show, the UI taking its events between them. */
    void runTicks(Doc *doc, int n = 4)
    {
        for (int i = 0; i < n; ++i)
        {
            settle();
            // Off the main thread, as the show's: an effect that ends takes
            // the universes, which a tick here would still hold.
            std::thread tick([doc]() { doc->masterTimer()->timerTick(); });
            tick.join();
        }
        settle();
    }
}

void SurfaceMap_Test::aHitAssignedToTheXTouchsDropFiresInDesign()
{
    /* Dink, 2026-12-23: a hit assigned to the X-Touch's DROP; the window said
       "Free" until OK, and the key then showed nothing on stage: the hit
       played under the cue in preview, which covered it. */
    m_stub->m_hasFeedback = true;
    auto stubBack = qScopeGuard([this]() { m_stub->m_hasFeedback = false; });
    SimMidiDevice xint(m_doc, m_stub, QStringLiteral("X-Touch INT"), 3, QStringLiteral("Behringer X-Touch"),
                       profile("Behringer-X-Touch.qxi"));
    QVERIFY2(xint.plug(), qPrintable(xint.lastError()));
    settle();
    // DROP is the cue's H4; a hit put on it by
    // hand is what it fires where that hit is.
    const JobShow show = jobShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = show.cues.at(0);
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cue, QString());
    ShowTree::Target front;
    front.groups << show.front->id();
    auto lookAt = [&](quint32 in, int level) {
        QLCPalette *p = new QLCPalette(QLCPalette::Dimmer);
        p->setValue(level);
        m_doc->addPalette(p);
        st->setLayerLook(in, st->addLayer(in, front), st->lookForPalette(p->id()));
    };
    lookAt(hit, 255);
    lookAt(cue, 64);
    ControlMap *cm = m_doc->controlMap();
    const ControlMap::Target target = ControlMap::hit(hit);
    // An unnamed hit has something to be called by.
    const QString name = cm->targetName(target);
    QVERIFY2(name.contains(QLatin1Char('1')), qPrintable(name));
    {
        ControlLearnDialog d(m_doc, target);
        d.show();
        QPushButton *ok = d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
        QVERIFY(!ok->isEnabled());
        QVERIFY2(d.rowOf(3, 215)->text(1).contains("H4"), qPrintable(d.rowOf(3, 215)->text(1)));
        // The board's own in its edit modes: said on a key that is free now.
        QVERIFY2(d.rowOf(3, 209)->text(1).startsWith("Free · the board's "), qPrintable(d.rowOf(3, 209)->text(1)));
        QVERIFY(d.rowOf(3, 209)->text(1).contains("Show Tree and Build"));
        QVERIFY(xint.press(QStringLiteral("Drop")));
        settle();
        QVERIFY(xint.release(QStringLiteral("Drop")));
        settle();
        QCOMPARE(d.channel(), quint32(215));
        QVERIFY(cm->binding(target) == nullptr);        // nothing is kept before OK
        // The row and the button say so the moment it is pressed.
        QCOMPARE(d.rowOf(3, 215)->text(1), name + QStringLiteral(" (not saved until you press Assign Drop)"));
        QCOMPARE(ok->text(), QStringLiteral("Assign Drop"));
        QVERIFY(ok->isEnabled());
        d.setMode(ControlMap::Momentary);
        d.accept();
    }
    QVERIFY(cm->binding(target) != nullptr);
    QCOMPARE(cm->binding(target)->channel, quint32(215));
    {
        ControlLearnDialog d(m_doc, target);
        QCOMPARE(d.rowOf(3, 215)->text(1), name + QStringLiteral(" (this one)"));
    }
    settle();
    st->pickCue(cue);
    cm->setSelectedTargets({ ControlMap::cue(cue) });
    runTicks(m_doc);
    QCOMPARE(outAt(m_doc, 0), 64);
    const Function *f = m_doc->function(st->lookFunction(hit));
    QVERIFY(f != nullptr);
    BoardTransport *bt = cm->transport();
    for (BoardTransport::Mode m : { BoardTransport::Cues, BoardTransport::ShowTree, BoardTransport::Build })
    {
        QVERIFY(bt->mode(3) == m || bt->setMode(3, m));
        settle();
        QCOMPARE(int(cm->controlLamp(3, 215)), int(ControlMap::LampStandby));
        QVERIFY(xint.press(QStringLiteral("Drop")));
        runTicks(m_doc);
        QVERIFY(f->isRunning());
        QVERIFY(f->startedOnlyByPreview());     // no machinery, no hazard
        QCOMPARE(outAt(m_doc, 0), 255);
        QCOMPARE(st->firedHits(), QList<quint32>() << hit);
        QCOMPARE(int(cm->controlLamp(3, 215)), int(ControlMap::LampRunning));
        QVERIFY(xint.release(QStringLiteral("Drop")));
        // However short the press, it is seen; then it ends by itself.
        QTRY_VERIFY((runTicks(m_doc, 1), !f->isRunning()));
        QVERIFY(st->firedHits().isEmpty());
        QCOMPARE(outAt(m_doc, 0), 64);
        QCOMPARE(int(cm->controlLamp(3, 215)), int(ControlMap::LampStandby));
    }
    // A tap whose press and release arrive before the show's next tick.
    QVERIFY(xint.press(QStringLiteral("Drop")));
    QVERIFY(xint.release(QStringLiteral("Drop")));
    QTRY_VERIFY((runTicks(m_doc, 1), !f->isRunning()));
    QCOMPARE(outAt(m_doc, 0), 64);
    // The hit itself picked: not on until it is fired, and off again after.
    st->pickCue(hit);
    cm->setSelectedTargets({ target });
    runTicks(m_doc);
    QCOMPARE(outAt(m_doc, 0), 64);
    const quint32 look = qobject_cast<const Collection *>(f)->functions().first();
    QSignalSpy again(m_doc->masterTimer(), SIGNAL(functionStarted(quint32)));
    auto starts = [&]() {
        int n = 0;
        for (const QList<QVariant> &a : again)
            n += a.first().toUInt() == look ? 1 : 0;
        return n;
    };
    QVERIFY(xint.press(QStringLiteral("Drop")));
    QTRY_VERIFY((runTicks(m_doc, 1), starts() == 1 && f->isRunning()));
    runTicks(m_doc);
    QCOMPARE(outAt(m_doc, 0), 255);
    QVERIFY(xint.release(QStringLiteral("Drop")));
    QTRY_VERIFY((runTicks(m_doc, 1), !f->isRunning()));
    QCOMPARE(outAt(m_doc, 0), 64);
    // A tap on it never leaves it held on.
    QVERIFY(xint.press(QStringLiteral("Drop")));
    QVERIFY(xint.release(QStringLiteral("Drop")));
    QTRY_VERIFY((runTicks(m_doc, 1), starts() == 2));
    QTRY_VERIFY((runTicks(m_doc, 1), !f->isRunning()));
    // Left on (a Toggle), it goes with the cue it was fired over.
    cm->setMode(target, ControlMap::Toggle);
    st->pickCue(cue);
    cm->setSelectedTargets({ ControlMap::cue(cue) });
    runTicks(m_doc);
    QVERIFY(xint.press(QStringLiteral("Drop")));
    QVERIFY(xint.release(QStringLiteral("Drop")));
    runTicks(m_doc);
    QVERIFY(f->isRunning());
    st->pickCue(show.cues.at(1));
    runTicks(m_doc);
    QVERIFY(!f->isRunning());
    QVERIFY(st->firedHits().isEmpty());
    const Scene *s = qobject_cast<const Scene *>(m_doc->function(look));
    QVERIFY(s != nullptr && !s->editOverride());
    // With the cue run by GO the hit fires for real, as before.
    st->pickCue(cue);
    ShowControl::Request r;
    r.command = ShowControl::Go;
    r.chaser = st->cueList(show.list)->chaser;
    QVERIFY(m_doc->showControl()->run(r, ShowControl::RouteKey));
    runTicks(m_doc, 8);
    QCOMPARE(st->previewState(), ShowTreeController::PreviewState::Held);
    cm->setSelectedTargets({ ControlMap::cue(cue) });
    QVERIFY(xint.press(QStringLiteral("Drop")));
    QVERIFY(xint.release(QStringLiteral("Drop")));
    runTicks(m_doc, 6);
    QVERIFY(f->isRunning());
    QVERIFY(!f->startedOnlyByPreview());
    QCOMPARE(outAt(m_doc, 0), 255);
}

void SurfaceMap_Test::aHitKeyIsChangedOnTheDrawing()
{
    SimMidiDevice xint(m_doc, m_stub, QStringLiteral("X-Touch INT"), 0, QStringLiteral("Behringer X-Touch"),
                       profile("Behringer-X-Touch.qxi"));
    QVERIFY2(xint.plug(), qPrintable(xint.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    HitButtons *hits = m_doc->hitButtons();
    ControlMap *cm = m_doc->controlMap();
    const quint32 marker = 212, drop = 215, f8 = 189;
    const QString board = QStringLiteral("Behringer X-Touch");
    auto ticked = [&maps](quint32 ch) {
        for (const SurfaceMaps::Job &j : maps.jobsFor(0, ch))
            if (j.checked)
                return j.key;
        return QString();
    };
    auto offered = [&maps](quint32 ch, const char *key) {
        for (const SurfaceMaps::Job &j : maps.jobsFor(0, ch))
            if (j.key == QLatin1String(key))
                return j.enabled;
        return false;
    };
    // Out of the box: on the drawing with GO and STOP, and nothing to put back.
    QCOMPARE(maps.view(0)->jobText(marker), HitButtons::jobText(HitButtons::cueHit(1)));
    QCOMPARE(maps.view(0)->briefTextNoPage(drop), QStringLiteral("H4"));
    QCOMPARE(ticked(marker), QStringLiteral("hit:1"));
    QVERIFY(offered(marker, "none"));
    QVERIFY(!offered(marker, "hits-default"));

    // H1 on F8: MARKER lets go of it, and the press is H1's.
    QVERIFY(maps.applyJob(0, f8, QStringLiteral("hit:1")));
    QCOMPARE(hits->job(board, f8), HitButtons::cueHit(1));
    QCOMPARE(hits->job(board, marker), int(HitButtons::Nothing));
    QVERIFY(cm->hitKeyOn(0, f8) != nullptr);
    QVERIFY(cm->hitKeyOn(0, marker) == nullptr);
    QCOMPARE(maps.view(0)->briefTextNoPage(f8), QStringLiteral("H1"));
    QCOMPARE(ticked(f8), QStringLiteral("hit:1"));
    QVERIFY(ticked(marker).isEmpty());
    QVERIFY(offered(marker, "hits-default"));
    QVERIFY(maps.undoLast());
    QVERIFY(hits->isDefault(board));
    QCOMPARE(ticked(marker), QStringLiteral("hit:1"));

    // No job on a hit key: no hit there, and all of them back at once.
    QVERIFY(maps.applyJob(0, drop, QStringLiteral("none")));
    QVERIFY(cm->hitKeyOn(0, drop) == nullptr);
    QVERIFY(maps.applyJob(0, marker, QStringLiteral("hit:102")));       // Show hit 2
    QCOMPARE(maps.view(0)->briefTextNoPage(marker), QStringLiteral("Show 2"));
    QVERIFY(maps.applyJob(0, f8, QStringLiteral("hits-default")));
    QVERIFY(hits->isDefault(board));
    QVERIFY(cm->hitKeyOn(0, drop) != nullptr);

    // Never on a fader, the Shift or STOP's key, nor on a board that is played live.
    QString why;
    QVERIFY(!maps.applyJob(0, 198, QStringLiteral("hit:1"), &why));
    QVERIFY2(!why.isEmpty(), "no reason given");
    DeskRecord *desk = m_doc->deskRecord();
    QVERIFY(maps.applyJob(0, f8, QStringLiteral("stop"), &why) || !why.isEmpty());
    const DeskRecord::Binding stop = desk->binding(DeskRecord::Stop);
    QVERIFY(stop.isSet());
    QVERIFY(!maps.applyJob(0, stop.channel, QStringLiteral("hit:1"), &why));
    QCOMPARE(desk->binding(DeskRecord::Stop).channel, stop.channel);
    QVERIFY(hits->isDefault(board));
    hits->setBusking(board, true);
    QVERIFY(!maps.applyJob(0, marker, QStringLiteral("hit:3"), &why));
    QVERIFY2(why.contains(QStringLiteral("Busking")), qPrintable(why));
    hits->reset();
}

void SurfaceMap_Test::defaultLayoutShots_data()
{
    // One at a time: a second board leaves GO, STOP and the Grand Master to the first.
    QTest::addColumn<QString>("port");
    QTest::addColumn<QString>("type");
    QTest::newRow("x-touch") << QStringLiteral("X-Touch INT") << QStringLiteral("Behringer X-Touch");
    QTest::newRow("maizedmx") << QStringLiteral("USB2.0-MIDI") << QStringLiteral("MaizeDMX Playback Controller");
    QTest::newRow("pmj") << QStringLiteral("OpenDeck") << QStringLiteral("PMJ Black 1");
}

void SurfaceMap_Test::defaultLayoutShots()
{
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (shots.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    QFETCH(QString, port);
    QFETCH(QString, type);
    QDir().mkpath(shots);
    SimMidiDevice board(m_doc, m_stub, port, 0, type,
                        profile(qPrintable(QString(type).replace(QLatin1Char(' '), QLatin1Char('-')) + QStringLiteral(".qxi"))));
    QVERIFY2(board.plug(), qPrintable(board.lastError()));
    SurfaceMaps maps(m_doc);
    settle();
    SurfaceMapView *mv = maps.view(0);
    QVERIFY(mv != nullptr);
    mv->resize(1200, mv->heightForWidth(1200));
    QVERIFY(mv->grab().save(QStringLiteral("%1/default-%2.png").arg(shots, QLatin1String(QTest::currentDataTag()))));
}

void SurfaceMap_Test::theXTouchsHitKeysFireTheCuesHitsByNumber()
{
    m_stub->m_hasFeedback = true;
    auto stubBack = qScopeGuard([this]() { m_stub->m_hasFeedback = false; });
    SimMidiDevice xint(m_doc, m_stub, QStringLiteral("X-Touch INT"), 3, QStringLiteral("Behringer X-Touch"),
                       profile("Behringer-X-Touch.qxi"));
    QVERIFY2(xint.plug(), qPrintable(xint.lastError()));
    settle();
    ControlMap *cm = m_doc->controlMap();
    // Marker, Nudge, Cycle, Drop: H1 to H4, the show's, no job of this Mac's.
    for (quint32 key : { 212u, 213u, 214u, 215u })
        QVERIFY(cm->deskJobOn(3, key) == nullptr);
    const JobShow show = jobShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    ShowTree::Target front;
    front.groups << show.front->id();
    auto lookAt = [&](quint32 in, int level) {
        QLCPalette *p = new QLCPalette(QLCPalette::Dimmer);
        p->setValue(level);
        m_doc->addPalette(p);
        st->setLayerLook(in, st->addLayer(in, front), st->lookForPalette(p->id()));
    };
    auto lamp = [&](const char *key) {
        return int(cm->controlLamp(3, 212 + QStringList({ "Marker", "Nudge", "Cycle", "Drop" }).indexOf(key)));
    };
    auto held = [&](const char *key) {
        if (!xint.press(QString::fromUtf8(key)))
            return -1;
        runTicks(m_doc);
        const int out = outAt(m_doc, 0);
        const int lit = lamp(key);
        xint.release(QString::fromUtf8(key));
        for (int i = 0; i < 40; ++i)        // past the shortest a tap shows
        {
            QTest::qWait(10);
            runTicks(m_doc, 1);
        }
        return lit == int(ControlMap::LampRunning) ? out : -2;
    };
    const quint32 cue = show.cues.at(0);
    const quint32 other = show.cues.at(1);
    lookAt(cue, 64);
    lookAt(other, 32);
    // No hits: dark, and a press fires nothing.
    st->pickCue(cue);
    cm->setSelectedTargets({ ControlMap::cue(cue) });
    runTicks(m_doc);
    QCOMPARE(lamp("Marker"), int(ControlMap::LampOff));
    QCOMPARE(held("Marker"), -2);
    QCOMPARE(outAt(m_doc, 0), 64);
    const quint32 one = st->addHit(ShowTree::HitScope::Cue, cue, QStringLiteral("One"));
    lookAt(one, 200);
    lookAt(st->addHit(ShowTree::HitScope::Cue, cue, QStringLiteral("Two")), 250);
    lookAt(st->addHit(ShowTree::HitScope::Cue, other, QStringLiteral("Three")), 150);
    settle();
    st->pickCue(cue);
    cm->setSelectedTargets({ ControlMap::cue(cue) });
    runTicks(m_doc);
    // Two hits: two keys lit, each its own hit however often it is pressed.
    QCOMPARE(lamp("Marker"), int(ControlMap::LampStandby));
    QCOMPARE(lamp("Nudge"), int(ControlMap::LampStandby));
    QCOMPARE(lamp("Cycle"), int(ControlMap::LampOff));
    QCOMPARE(lamp("Drop"), int(ControlMap::LampOff));
    QCOMPARE(held("Marker"), 200);
    QCOMPARE(outAt(m_doc, 0), 64);          // let go: the cue is back
    QCOMPARE(held("Marker"), 200);
    QCOMPARE(held("Nudge"), 250);
    QCOMPARE(held("Drop"), -2);             // no H4: nothing, never another hit
    // Another cue: its own H1, and no H2.
    st->pickCue(other);
    cm->setSelectedTargets({ ControlMap::cue(other) });
    runTicks(m_doc);
    QCOMPARE(held("Marker"), 150);
    QCOMPARE(lamp("Nudge"), int(ControlMap::LampOff));
    st->pickCue(cue);
    cm->setSelectedTargets({ ControlMap::cue(cue) });
    // The board on the Timeline: those keys are the Timeline's.
    Show *timelineShow = new Show(m_doc);
    QVERIFY(m_doc->addFunction(timelineShow));
    BoardTransport::TimelineHandler timeline;
    timeline.show = [timelineShow]() { return timelineShow; };
    cm->transport()->setTimeline(timeline);
    auto noTimeline = qScopeGuard([cm]() { cm->transport()->setTimeline(BoardTransport::TimelineHandler()); });
    QVERIFY(cm->transport()->setMode(3, BoardTransport::Timeline));
    QVERIFY(xint.press(QStringLiteral("Marker")));
    runTicks(m_doc);
    QVERIFY(!st->isHitOn(one));
    QCOMPARE(outAt(m_doc, 0), 64);
    QVERIFY(xint.release(QStringLiteral("Marker")));
    QVERIFY(cm->transport()->setMode(3, BoardTransport::Cues));
    st->pickCue(cue);
    cm->setSelectedTargets({ ControlMap::cue(cue) });
    runTicks(m_doc);
    QCOMPARE(held("Marker"), 200);
    // H1 deleted: H2 stays where it was.
    QVERIFY(st->removeCue(one));
    runTicks(m_doc);
    QCOMPARE(lamp("Marker"), int(ControlMap::LampOff));
    QCOMPARE(held("Nudge"), 250);
    // A quick tap shows for a moment, then the cue is back.
    QVERIFY(xint.press(QStringLiteral("Nudge")));
    QVERIFY(xint.release(QStringLiteral("Nudge")));
    runTicks(m_doc);
    QCOMPARE(outAt(m_doc, 0), 250);
    QTRY_VERIFY((runTicks(m_doc, 1), outAt(m_doc, 0) == 64));
}

void SurfaceMap_Test::aTappedHitThatRunsOncePlaysToItsEnd()
{
    const JobShow show = jobShow(m_doc);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    ShowTree::Target front;
    front.groups << show.front->id();
    const quint32 cue = show.cues.at(0);
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, cue, QStringLiteral("Flash"));
    QLCPalette *p = new QLCPalette(QLCPalette::Effect);
    p->setScriptPath(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("effectscripts/dimmer-phaser.js"));
    p->setEffectParamValue(QStringLiteral("__runs"), 1);
    p->setEffectParamValue(QStringLiteral("__durationMs"), 700);
    m_doc->addPalette(p);
    st->setLayerLook(hit, st->addLayer(hit, front), st->lookForPalette(p->id()));
    const ControlMap::Target target = ControlMap::hit(hit);
    cm->setBinding(ControlMap::Binding(3, 60, target, ControlMap::Momentary));
    settle();
    st->pickCue(cue);
    cm->setSelectedTargets({ ControlMap::cue(cue) });
    runTicks(m_doc);
    const Function *f = m_doc->function(st->lookFunction(hit));
    QVERIFY(f != nullptr);
    QVERIFY(st->hitPlaysToEnd(hit));
    // The look the hit plays may be its own copy.
    const Scene *look = qobject_cast<const Scene *>(m_doc->function(qobject_cast<const Collection *>(f)->functions().first()));
    QVERIFY(look != nullptr && look->palettes().size() == 1);
    p = m_doc->palette(look->palettes().first());
    QVERIFY(p != nullptr);
    auto tap = [&](int ticks) {
        cm->handleInput(3, 60, 255);
        runTicks(m_doc, ticks);
        cm->handleInput(3, 60, 0);
        runTicks(m_doc);
    };
    for (int ticks : { 0, 2 })      // let go of before the show's next tick, and after
    {
        QElapsedTimer t;
        t.start();
        tap(ticks);
        QVERIFY(f->isRunning());
        QTRY_VERIFY((runTicks(m_doc, 1), !f->isRunning()));
        QVERIFY2(t.elapsed() >= 600, qPrintable(QString::number(t.elapsed())));
        QVERIFY(st->firedHits().isEmpty());
    }
    // Tapped while the show's clock stands still for longer than a tap: it
    // plays when the clock goes on. It was let go of before it had begun.
    cm->handleInput(3, 60, 255);
    cm->handleInput(3, 60, 0);
    QTest::qWait(400);
    runTicks(m_doc);
    QVERIFY(f->isRunning());
    QTRY_VERIFY((runTicks(m_doc, 1), !f->isRunning()));
    QVERIFY(st->firedHits().isEmpty());
    // Held past its end: let go of, it is over at once, and the next tap plays it again.
    cm->handleInput(3, 60, 255);
    for (int i = 0; i < 100; ++i)
    {
        QTest::qWait(10);
        runTicks(m_doc, 1);
    }
    cm->handleInput(3, 60, 0);
    QTRY_VERIFY_WITH_TIMEOUT((runTicks(m_doc, 1), !f->isRunning()), 400);
    tap(2);
    QVERIFY(f->isRunning());
    QTRY_VERIFY((runTicks(m_doc, 1), !f->isRunning()));
    // An effect that loops: a tap plays one cycle of it, then it is over.
    p->setEffectParamValue(QStringLiteral("__runs"), 0);
    QVERIFY(!st->hitPlaysToEnd(hit));
    tap(2);
    QTRY_VERIFY((runTicks(m_doc, 1), !f->isRunning()));
    // A hazard: letting go always stops it.
    p->setEffectParamValue(QStringLiteral("__runs"), 1);
    QVERIFY(st->hitPlaysToEnd(hit));
    for (Fixture::Behaviour b : { Fixture::HazardBurstBehaviour, Fixture::HazardRunningBehaviour,
                                  Fixture::MachineryBehaviour })
    {
        show.dimmer->setBehaviourSetting(b);
        QVERIFY(!st->hitPlaysToEnd(hit));
        tap(2);
        QVERIFY(!f->isRunning());
        QVERIFY(st->pressHit(hit));
        runTicks(m_doc);
        st->releaseHit(hit);
        runTicks(m_doc);
        QVERIFY(!f->isRunning());
    }
}

QTEST_MAIN(SurfaceMap_Test)
