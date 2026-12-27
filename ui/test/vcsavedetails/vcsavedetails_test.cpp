/*
  Q Light Controller Plus - Unit test
  vcsavedetails_test.cpp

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


#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QBuffer>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "mastertimer.h"
#include "vcclock.h"
#include "vcframe.h"
#undef protected
#undef private

#include "vcsavedetails_test.h"
#include "virtualconsole.h"
#include "fixture.h"
#include "chaser.h"
#include "scene.h"
#include "efx.h"
#include "rgbmatrix.h"
#include "doc.h"

namespace
{

/** An input with everything a board's control can carry: the range and
 *  parameters of its lamp, and how its encoder counts */
QString input(int channel)
{
    return QStringLiteral("<Input Universe=\"2\" Channel=\"%1\" LowerValue=\"3\" UpperValue=\"99\" "
                          "MonitorValue=\"45\" LowerParams=\"1\" UpperParams=\"2\" MonitorParams=\"4\" "
                          "WorkingMode=\"Encoder\" RelativeEncoding=\"SignedBit\" RelativeInvert=\"True\" "
                          "Sensitivity=\"7\"/>").arg(channel);
}

/** A key and an input under their own tag, as most controls keep them */
QString bound(const char *tag, const char *key, int channel)
{
    return QStringLiteral("<%1><Key>%2</Key>%3</%1>").arg(QLatin1String(tag), QLatin1String(key), input(channel));
}

const QString window = QStringLiteral("<WindowState Visible=\"True\" X=\"10\" Y=\"20\" Width=\"300\" Height=\"250\"/>");
const QString look = QStringLiteral("<Appearance><FrameStyle>Raised</FrameStyle>"
                                    "<ForegroundColor>4294901760</ForegroundColor>"
                                    "<BackgroundColor>4278190335</BackgroundColor>"
                                    "<BackgroundImage>None</BackgroundImage><Font>Default</Font></Appearance>");

/** A file as a list of facts, "Slider/Level@LowLimit=20": what's in it,
 *  whatever order its tags and attributes come in. Repeated tags keep their
 *  order by number. */
QStringList facts(const QString &xml)
{
    QStringList out;
    QStringList path;
    QList<QHash<QString, int>> seen(1);
    QXmlStreamReader r(xml);
    while (!r.atEnd())
    {
        r.readNext();
        if (r.isStartElement())
        {
            const QString name = r.name().toString();
            const int n = seen.last()[name]++;
            path << (n == 0 ? name : QStringLiteral("%1[%2]").arg(name).arg(n));
            seen << QHash<QString, int>();
            const QXmlStreamAttributes attributes = r.attributes();
            for (const QXmlStreamAttribute &a : attributes)
                out << path.join('/') + '@' + a.name().toString() + '=' + a.value().toString();
        }
        else if (r.isCharacters() && !r.isWhitespace())
        {
            out << path.join('/') + '=' + r.text().toString();
        }
        else if (r.isEndElement())
        {
            path.removeLast();
            seen.removeLast();
        }
    }
    if (r.hasError())
        out << QStringLiteral("not XML: ") + r.errorString();
    return out;
}

} // namespace

void VCSaveDetails_Test::init()
{
    m_doc = new Doc(this);
    new VirtualConsole(nullptr, m_doc);

    // What the controls point at: fixtures 0 and 1, functions 0 to 3
    for (int i = 0; i < 2; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setChannels(8);
        f->setAddress(quint32(i * 8));
        QVERIFY(m_doc->addFixture(f, quint32(i)));
    }
    QVERIFY(m_doc->addFunction(new Scene(m_doc), 0));
    QVERIFY(m_doc->addFunction(new Chaser(m_doc), 1));
    QVERIFY(m_doc->addFunction(new RGBMatrix(m_doc), 2));
    QVERIFY(m_doc->addFunction(new EFX(m_doc), 3));
}

void VCSaveDetails_Test::cleanup()
{
    delete VirtualConsole::instance();
    delete m_doc;
    m_doc = nullptr;
}

void VCSaveDetails_Test::comesBackAsSaved_data()
{
    QTest::addColumn<QString>("control");

    const QString top = window + look;

    QTest::newRow("slider: levels, watched and overridden")
        << "<Slider Caption=\"Wash\" ID=\"5\" Page=\"2\" WidgetStyle=\"Knob\" InvertedAppearance=\"true\" "
           "CatchValues=\"true\">" + top + input(1)
           + "<SliderMode ValueDisplayStyle=\"Percentage\" ClickAndGoType=\"RGB\" Monitor=\"true\">Level</SliderMode>"
           + bound("Reset", "R", 2)
           + "<Level LowLimit=\"20\" HighLimit=\"200\" Value=\"120\"><Channel Fixture=\"0\">3</Channel>"
             "<Channel Fixture=\"1\">5</Channel></Level>"
             "<Playback><Function>0</Function></Playback></Slider>";
    QTest::newRow("slider: playback with a flash key")
        << "<Slider Caption=\"Play\" ID=\"6\" WidgetStyle=\"Slider\" InvertedAppearance=\"false\">" + top + input(3)
           + "<SliderMode ValueDisplayStyle=\"Exact\" ClickAndGoType=\"None\">Playback</SliderMode>"
             "<Playback><Function>0</Function>" + bound("Flash", "F", 4) + "</Playback></Slider>";
    QTest::newRow("slider: tempo")
        << "<Slider Caption=\"Tempo\" ID=\"7\" WidgetStyle=\"Slider\">" + top
           + "<SliderMode ValueDisplayStyle=\"Exact\" ClickAndGoType=\"None\">SpeedMaster</SliderMode>"
             "<SpeedMaster Index=\"3\" Control=\"Tempo\" MinBPM=\"70\" MaxBPM=\"160\"/></Slider>";
    QTest::newRow("frame: pages, their keys and shortcuts")
        << "<Frame Caption=\"Songs\" ID=\"8\">" + look + window
           + "<AllowChildren>True</AllowChildren><AllowResize>False</AllowResize><ShowHeader>True</ShowHeader>"
             "<ShowEnableButton>True</ShowEnableButton><Collapsed>False</Collapsed><Disabled>False</Disabled>"
           + bound("Enable", "E", 5)
           + "<Multipage PagesNum=\"3\" CurrentPage=\"1\"/>" + bound("Next", "N", 6)
           + bound("Previous", "P", 7)
           + "<Shortcut Page=\"0\" Name=\"Opening\">" + input(8) + "<Key>1</Key></Shortcut>"
             "<Shortcut Page=\"1\" Name=\"Act 1\">" + input(9) + "<Key>2</Key></Shortcut>"
             "<Shortcut Page=\"2\" Name=\"Act 2\"/><PagesLoop>True</PagesLoop></Frame>";
    QTest::newRow("frame: turned off")
        << "<Frame Caption=\"Spare\" ID=\"9\">" + look + window
           + "<AllowChildren>False</AllowChildren><AllowResize>True</AllowResize><ShowHeader>False</ShowHeader>"
             "<ShowEnableButton>False</ShowEnableButton><Disabled>True</Disabled></Frame>";
    QTest::newRow("solo frame: mixes, leaves watched functions alone")
        << "<SoloFrame Caption=\"Solo\" ID=\"10\">" + look + window
           + "<Mixing>True</Mixing><ExcludeMonitored>True</ExcludeMonitored></SoloFrame>";
    QTest::newRow("cue list: every key, split Play and Stop, side fader")
        << "<CueList Caption=\"Cues\" ID=\"11\">" + top
           + "<Chaser>1</Chaser><PlaybackLayout>1</PlaybackLayout><NextPrevBehavior>2</NextPrevBehavior>"
           + bound("Next", "N", 10) + bound("Previous", "B", 11) + bound("Playback", "Space", 12)
           + bound("Stop", "S", 13)
           + "<SlidersMode>Crossfade</SlidersMode><CrossLeft>" + input(14) + "</CrossLeft></CueList>";
    QTest::newRow("speed dial: keys, inputs, functions and presets")
        << "<SpeedDial Caption=\"Speed\" ID=\"12\">" + top
           + "<Visibility>63</Visibility><AbsoluteValue Minimum=\"100\" Maximum=\"5000\">" + input(15)
           + "</AbsoluteValue><Tap>" + input(16) + "</Tap><ResetFactorOnDialChange>True</ResetFactorOnDialChange>"
             "<Mult>" + input(17) + "</Mult><Div>" + input(18) + "</Div><MultDivReset>" + input(19)
           + "</MultDivReset><Apply>" + input(20) + "</Apply><Time>1500</Time><Key>T</Key>"
             "<MultKey>M</MultKey><DivKey>D</DivKey><MultDivResetKey>R</MultDivResetKey>"
             "<ApplyKey>A</ApplyKey><Function FadeIn=\"0\" FadeOut=\"6\" Duration=\"8\">1</Function>"
             "<Preset ID=\"20\"><Name>Slow</Name><Value>4000</Value>" + input(21)
           + "<Key>3</Key></Preset></SpeedDial>";
    QTest::newRow("speed dial: a speed master's")
        << "<SpeedDial Caption=\"Master\" ID=\"21\">" + top + "<SpeedMaster Index=\"2\"/></SpeedDial>";
    QTest::newRow("clock: countdown with a schedule")
        << "<Clock Type=\"Countdown\" Hours=\"1\" Minutes=\"2\" Seconds=\"3\" Caption=\"Interval\" ID=\"13\">" + window
           + "<Schedule Function=\"0\" Time=\"19:25:00\"/><Schedule Function=\"1\" Time=\"19:30:00\"/>"
           + bound("PlayPause", "P", 22) + bound("Reset", "R", 23) + "</Clock>";
    QTest::newRow("XY pad: fixtures, window, fine inputs and presets")
        << "<XYPad Caption=\"Spots\" ID=\"14\" InvertedAppearance=\"1\">" + top
           + "<Fixture ID=\"0\" Head=\"0\"><Axis ID=\"X\" LowLimit=\"0.1\" HighLimit=\"0.9\" Reverse=\"True\"/>"
             "<Axis ID=\"Y\" LowLimit=\"0.2\" HighLimit=\"0.8\" Reverse=\"True\"/></Fixture>"
             "<Window hMin=\"20\" hMax=\"200\" vMin=\"30\" vMax=\"210\"/>"
             "<Pan Position=\"100\">" + input(24) + "</Pan><Tilt Position=\"120\">" + input(25) + "</Tilt>"
             "<PanFine>" + input(26) + "</PanFine><TiltFine>" + input(27) + "</TiltFine><Width>" + input(28)
           + "</Width><Height>" + input(29) + "</Height>"
             "<Preset ID=\"16\"><Type>EFX</Type><Name>Circle</Name><FuncID>3</FuncID>" + input(30)
           + "<Key>4</Key></Preset>"
             "<Preset ID=\"17\"><Type>Position</Type><Name>Centre</Name><X>127</X><Y>64</Y></Preset>"
             "<Preset ID=\"18\"><Type>FixtureGroup</Type><Name>Left</Name><Fixture ID=\"0\" Head=\"0\"/></Preset>"
             "</XYPad>";
    QTest::newRow("button: flash")
        << "<Button Caption=\"Hit\" ID=\"15\" Icon=\"\">" + top
           + "<Function ID=\"0\"/><Action Override=\"1\" ForceLTP=\"1\">Flash</Action><Key>H</Key>"
             "<Intensity Adjust=\"True\">65</Intensity>" + input(31) + "</Button>";
    QTest::newRow("button: stop all with a fade")
        << "<Button Caption=\"Stop\" ID=\"16\">" + top + "<Action FadeOut=\"2500\">StopAll</Action></Button>";
    QTest::newRow("button: picks fixtures")
        << "<Button Caption=\"Front\" ID=\"17\">" + top
           + "<Action SelectionMode=\"Add\" SelectionFixtures=\"0,1\" SelectionGroups=\"4\">SelectFixtures</Action>"
             "</Button>";
    QTest::newRow("matrix: own controls")
        << "<Matrix Caption=\"Cyc\" ID=\"18\">" + top
           + "<Function ID=\"2\" InstantApply=\"true\"/><Visibility>3</Visibility>" + input(32)
           + "<Control ID=\"1\"><Type>Color2</Type><Color>#ff8000</Color>" + input(33) + "<Key>5</Key></Control>"
             "<Control ID=\"2\"><Type>Animation</Type><Resource>Stripes</Resource>"
             "<Property Name=\"orientation\">Vertical</Property></Control></Matrix>";
    QTest::newRow("cue runner")
        << "<CueRunner Caption=\"Run\" ID=\"19\" Follow=\"1\" Size=\"Compact\" Upcoming=\"4\" Timecode=\"0\" "
           "BackStop=\"0\" SubGo=\"0\" ButtonHeight=\"90\" GoShare=\"60\">" + top
           + bound("Go", "G", 34) + bound("SubGo", "U", 35) + bound("Back", "B", 36)
           + bound("Pause", "P", 37) + bound("Stop", "S", 38) + bound("LoadNext", "L", 39)
           + "</CueRunner>";
    QTest::newRow("show control")
        << "<ShowControl Function=\"0\" CueInfo=\"0\" Caption=\"Finale\" ID=\"22\" Page=\"1\">" + top
           + "<Play>" + input(41) + "</Play><Stop>" + input(42) + "</Stop><Follow>" + input(43)
           + "</Follow><Suspend>" + input(44) + "</Suspend></ShowControl>";
    QTest::newRow("audio triggers")
        << "<AudioTriggers BarsNumber=\"5\" Caption=\"Beat\" ID=\"20\">" + top + "<Key>A</Key>" + input(40)
           + "<VolumeBar Name=\"Volume\" Type=\"2\" MinThreshold=\"51\" MaxThreshold=\"204\" Divisor=\"2\" "
             "Index=\"1000\" FunctionID=\"0\"/>"
             "<SpectrumBar Name=\"Bass\" Type=\"1\" MinThreshold=\"26\" MaxThreshold=\"230\" Divisor=\"3\" "
             "Index=\"1\"><DMXChannels>0,3,1,5</DMXChannels></SpectrumBar></AudioTriggers>";
}

/** What the control was, less what the saved file still says */
static QStringList lostFrom(const QString &file, const QString &saved)
{
    const QStringList now = facts(saved);
    QStringList lost = facts(file);
    lost.removeIf([&now](const QString &fact) { return now.contains(fact); });
    if (!lost.isEmpty())
        qWarning().noquote() << "saved as:" << saved;
    return lost;
}

/** A page with @control on it, as opened from a show */
static bool open(VCFrame &page, const QString &control)
{
    QBuffer buffer;   // the loaders read from a device only
    buffer.setData(QStringLiteral("<Frame>%1</Frame>").arg(control).toUtf8());
    buffer.open(QIODevice::ReadOnly);
    QXmlStreamReader in(&buffer);
    if (!in.readNextStartElement() || !page.loadXML(in))
        return false;
    page.window()->show();   // a hidden control saves as hidden
    page.postLoad();
    return true;
}

void VCSaveDetails_Test::comesBackAsSaved()
{
    QFETCH(QString, control);

    QWidget parent;
    VCFrame page(&parent, m_doc);
    QVERIFY(open(page, control));
    const QList<VCWidget *> controls = page.findChildren<VCWidget *>(Qt::FindDirectChildrenOnly);
    QCOMPARE(controls.count(), 1);

    QString saved;
    QXmlStreamWriter out(&saved);
    controls.first()->saveXML(&out);

    const QStringList lost = lostFrom(control, saved);
    QVERIFY2(lost.isEmpty(), qPrintable("not in the saved file: " + lost.join("; ")));
}

void VCSaveDetails_Test::aCopyIsTheSame_data()
{
    comesBackAsSaved_data();
}

void VCSaveDetails_Test::aCopyIsTheSame()
{
    QFETCH(QString, control);

    QWidget parent;
    VCFrame page(&parent, m_doc);
    QVERIFY(open(page, control));
    const QList<VCWidget *> controls = page.findChildren<VCWidget *>(Qt::FindDirectChildrenOnly);
    QCOMPARE(controls.count(), 1);

    // As Paste does: a copy of its own, with an ID of its own
    VCWidget *copy = controls.first()->createCopy(&page);
    QVERIFY(copy != nullptr);
    copy->setID(controls.first()->id());
    copy->show();

    QString saved;
    QXmlStreamWriter out(&saved);
    copy->saveXML(&out);

    QStringList lost = lostFrom(control, saved);
    // Where it stood, not how it's set: a pasted frame is on, and a fader
    // that watches its channels goes to where they are
    lost.removeAll(QStringLiteral("Frame/Disabled=True"));
    lost.removeAll(QStringLiteral("Slider/Level@Value=120"));
    QVERIFY2(lost.isEmpty(), qPrintable("not in the copy: " + lost.join("; ")));
}

/* A clock's schedules had no order, whatever their times, and only the next
   in the list was looked at, on one exact second: with 19:30 listed first,
   19:25 never started. */
void VCSaveDetails_Test::aClockStartsEverythingOnTime()
{
    QWidget parent;
    VCClock clock(&parent, m_doc);
    auto at = [&clock](quint32 function, const char *time) {
        VCClockSchedule sch;
        sch.setFunction(function);
        QDateTime dt;
        dt.setTime(QTime::fromString(QLatin1String(time), QStringLiteral("HH:mm:ss")));
        sch.setTime(dt);
        clock.addSchedule(sch);
    };
    at(0, "19:30:00");
    at(1, "19:25:00");
    at(2, "00:00:00");
    at(3, "19:30:00");

    QList<quint32> order;
    for (const VCClockSchedule &sch : clock.schedules())
        order << sch.function();
    QCOMPARE(order, QList<quint32>({2, 1, 0, 3}));

    auto day = [](int d, const char *time) {
        return QDateTime(QDate(2027, 2, d), QTime::fromString(QLatin1String(time), QStringLiteral("HH:mm:ss.zzz")));
    };
    // What was started between two ticks
    auto started = [this, &clock](const QDateTime &from, const QDateTime &to) {
        clock.runSchedules(from, to);
        QList<quint32> ids;
        for (quint32 id = 0; id < 4; ++id)
        {
            if (m_doc->masterTimer()->m_startQueue.contains(m_doc->function(id)))
                ids << id;
        }
        m_doc->masterTimer()->m_startQueue.clear();
        return ids;
    };

    QCOMPARE(started(day(3, "19:24:58.500"), day(3, "19:24:59.500")), QList<quint32>());
    QCOMPARE(started(day(3, "19:24:59.500"), day(3, "19:25:00.500")), QList<quint32>({1}));
    QCOMPARE(started(day(3, "19:25:00.500"), day(3, "19:25:01.500")), QList<quint32>());
    // Two at one time, on a tick that comes two seconds late
    QCOMPARE(started(day(3, "19:29:59.900"), day(3, "19:30:02.100")), QList<quint32>({0, 3}));
    // Midnight
    QCOMPARE(started(day(3, "23:59:59.400"), day(4, "00:00:00.400")), QList<quint32>({2}));
    // Asleep for an hour: what was due then isn't started late. The clock
    // put back: nothing twice.
    QCOMPARE(started(day(3, "19:00:00.000"), day(3, "20:00:00.000")), QList<quint32>());
    QCOMPARE(started(day(3, "19:30:01.000"), day(3, "19:29:59.000")), QList<quint32>());
}

QTEST_MAIN(VCSaveDetails_Test)
