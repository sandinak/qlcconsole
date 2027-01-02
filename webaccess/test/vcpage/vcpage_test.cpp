/*
  Q Light Controller Plus - qlcconsole
  vcpage_test.cpp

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

/* Everything here talks to 127.0.0.1 only. */

#include <QtTest>
#include <QTcpServer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QWebSocket>

#include "vcpage_test.h"

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "webaccess.h"
#include "webaccessbase.h"
#include "webaccesssimpledesk.h"
#include "inputoutputmap.h"
#include "vcclock.h"
#undef private
#undef protected
#include "virtualconsole.h"
#include "vcaudiotriggers.h"
#include "vcbutton.h"
#include "vccuelist.h"
#include "vcframe.h"
#include "vcframepageshortcut.h"
#include "vclabel.h"
#include "vcmatrix.h"
#include "vcmatrixcontrol.h"
#include "vcslider.h"
#include "vcsoloframe.h"
#include "vcxypad.h"
#include "simpledesk.h"
#include "fixturegroup.h"
#include "mastertimer.h"
#include "rgbmatrix.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"

static quint16 freePort()
{
    QTcpServer probe;
    probe.listen(QHostAddress::LocalHost, 0);
    return probe.serverPort();
}

template <class W>
static W *add(VirtualConsole *vc, Doc *doc, quint32 id, const QString &caption, VCFrame *in = nullptr)
{
    W *w = new W(in != nullptr ? in : vc->contents(), doc);
    w->setID(id);
    w->setCaption(caption);
    vc->addWidgetInMap(w);
    return w;
}

static Scene *addScene(Doc *doc, const QString &name)
{
    Scene *s = new Scene(doc);
    s->setName(name);
    doc->addFunction(s);
    return s;
}

void VCPage_Test::initTestCase()
{
    qputenv("HOME", m_home.path().toLocal8Bit());
    qputenv("USERPROFILE", m_home.path().toLocal8Bit());
}

void VCPage_Test::init()
{
    m_doc = new Doc(this);
    m_vc = new VirtualConsole(nullptr, m_doc);
    m_sd = new SimpleDesk(nullptr, m_doc);
    m_web = new WebAccess(m_doc, m_vc, m_sd, freePort(), false, QString());
    for (int i = 0; i < 10 && m_web->listenPort() == 0; ++i)
    {
        delete m_web;           // that port was taken meanwhile: another one
        m_web = new WebAccess(m_doc, m_vc, m_sd, freePort(), false, QString());
    }
    QVERIFY(m_web->listenPort() != 0);

    m_heard.clear();
    m_page = new QWebSocket;
    connect(m_page, &QWebSocket::textMessageReceived, this, [this](const QString &m) { m_heard << m; });
    m_page->open(QUrl(QStringLiteral("ws://127.0.0.1:%1/qlcplusWS").arg(m_web->listenPort())));
    QTRY_VERIFY(!m_web->m_webSocketsList.isEmpty());
    // Up at the page's end too: what it sends before that is dropped
    QTRY_COMPARE(m_page->state(), QAbstractSocket::ConnectedState);
}

void VCPage_Test::cleanup()
{
    m_page->disconnect(this);
    m_page->close();
    QTRY_VERIFY(m_web->m_webSocketsList.isEmpty());
    QTest::qWait(20);
    delete m_page;
    delete m_web;
    delete m_sd;
    delete m_vc;
    delete m_doc;
}

QStringList VCPage_Test::send(const QStringList &commands)
{
    for (const QString &c : commands)
        m_page->sendTextMessage(c);
    // Asked last, so its answer comes after all of theirs
    const QString last = QStringLiteral("QLC+API|getFunctionsNumber");
    m_page->sendTextMessage(last);
    qsizetype answer = -1;
    auto answered = [this, last, &answer]() {
        answer = m_heard.indexOf(QRegularExpression('^' + QRegularExpression::escape(last) + ".*"));
        return answer >= 0;
    };
    if (!QTest::qWaitFor(answered, 5000))
        return QStringList(QStringLiteral("no answer"));
    const QStringList heard = m_heard.mid(0, answer);
    m_heard.remove(0, answer + 1);
    return heard;
}

bool VCPage_Test::outputGoesOn()
{
    if (!m_doc->inputOutputMap()->m_universeMutex.tryLock(1000))
        return false;
    m_doc->inputOutputMap()->m_universeMutex.unlock();
    return true;
}

void VCPage_Test::thePageHasEveryControl()
{
    const QString name = QStringLiteral("<b>Tom & \"Jo\"</b>");
    const QString safe = name.toHtmlEscaped();

    VCFrame *frame = add<VCFrame>(m_vc, m_doc, 10, name);
    frame->setHeaderVisible(true);
    frame->setMultipageMode(true);
    frame->setTotalPagesNumber(2);
    VCSoloFrame *solo = add<VCSoloFrame>(m_vc, m_doc, 11, name);
    solo->setHeaderVisible(true);
    solo->setMultipageMode(true);
    solo->setTotalPagesNumber(2);
    solo->setEnableButtonVisible(true);
    add<VCButton>(m_vc, m_doc, 12, name, frame);
    VCButton *second = add<VCButton>(m_vc, m_doc, 13, "On page two", frame);
    second->setPage(1);
    VCSlider *knob = add<VCSlider>(m_vc, m_doc, 14, name, solo);
    knob->setWidgetStyle(VCSlider::WKnob);
    add<VCLabel>(m_vc, m_doc, 15, name);
    add<VCAudioTriggers>(m_vc, m_doc, 16, name);
    VCCueList *cues = add<VCCueList>(m_vc, m_doc, 17, name);
    cues->setSideFaderMode(VCCueList::Crossfade);
    VCClock *clock = add<VCClock>(m_vc, m_doc, 18, name);
    clock->setClockType(VCClock::Countdown);
    clock->setCountdown(1, 2, 3);
    VCMatrix *matrix = add<VCMatrix>(m_vc, m_doc, 19, name);
    VCMatrixControl text(16);
    text.m_type = VCMatrixControl::Text;
    text.m_resource = name;
    matrix->addCustomControl(text);
    VCMatrixControl turn(17);
    turn.m_type = VCMatrixControl::Color1Knob;
    turn.m_color = Qt::red;
    matrix->addCustomControl(turn);
    add<VCXYPad>(m_vc, m_doc, 20, name);

    const QString html = m_web->getVCHTML();
    QVERIFY(!html.contains(name));
    QVERIFY(html.contains(safe));
    for (const char *part : { "id=\"fr10\"", "id=\"fr11\"", "buttonPress(12)", "buttonPress(13)", "id=\"knob14\"",
                              "id=\"lbl15\"", "atButtonClick(16)", "sendCueCmd(17, 'NEXT')", "id=\"cueC17\"",
                              "controlWatch(18, 'S')", "01:02:03", "id=\"msl19\"", "wcMatrixPushButtonClicked(16)",
                              "id=\"mknob17\"", "framesTotalPages[10] = 2;", "frameDisableStateChange(11)",
                              "not supported" })
        QVERIFY2(html.contains(QLatin1String(part)), part);

    // The second page's button is in the second page
    const int page2 = html.indexOf("id=\"fp10_1\"");
    QVERIFY(page2 > html.indexOf("id=\"fp10_0\""));
    QVERIFY(html.indexOf("buttonPress(13)") > page2);
    QVERIFY(html.indexOf("buttonPress(12)") < page2);

    // As many boxes closed as opened, or the rest of the console is drawn inside one
    QCOMPARE(html.count("<div"), html.count("</div>"));
}

void VCPage_Test::aBackgroundShowsWhateverItsName()
{
    const QDir folder(m_home.filePath("Feb Show (Hysteria)"));
    QVERIFY(QDir().mkpath(folder.path()));
    const QStringList names = { "haze.png", "blue haze.png", "caf\u00e9 #2.jpg", "50% it's.svg", "a & b.bmp" };
    auto make = [&folder](const QString &name) {
        QFile f(folder.filePath(name));
        return f.open(QIODevice::WriteOnly) && f.write("picture " + name.toUtf8()) > 0;
    };
    quint32 id = 10;
    for (const QString &name : names)
    {
        QVERIFY(make(name));
        add<VCLabel>(m_vc, m_doc, id++, "Label")->setBackgroundImage(folder.filePath(name));
    }
    QVERIFY(make("not in the show.png") && make("not in the show.jpg"));

    QNetworkAccessManager net;
    auto get = [this, &net](const QByteArray &path) {
        const QByteArray base = "http://127.0.0.1:" + QByteArray::number(m_web->listenPort());
        std::unique_ptr<QNetworkReply> reply(net.get(QNetworkRequest(QUrl::fromEncoded(base + path))));
        if (!QTest::qWaitFor([&reply]() { return reply->isFinished(); }, 5000))
            return QByteArray("no answer");
        return reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray();
    };

    // As a browser does: the addresses the page itself gives
    const QString html = m_web->getVCHTML();
    const QRegularExpression address("background-image: url\\(([^)]*)\\)");
    QList<QByteArray> asked;
    auto found = address.globalMatch(html);
    while (found.hasNext())
        asked << found.next().captured(1).toLatin1();
    QCOMPARE(asked.size(), names.size());
    QList<QByteArray> served, expected;
    for (const QByteArray &path : std::as_const(asked))
        served << get(path);
    for (const QString &name : names)
        expected << "picture " + name.toUtf8();
    std::sort(served.begin(), served.end());
    std::sort(expected.begin(), expected.end());
    QCOMPARE(served, expected);

    QByteArray other = asked.first();
    other = other.left(other.lastIndexOf('/') + 1);
    QCOMPARE(get(other + "not%20in%20the%20show.png"), QByteArray());
    QCOMPARE(get(other + "not%20in%20the%20show.jpg"), QByteArray());
}

void VCPage_Test::aCueListShowsItsTimes()
{
    Chaser *list = new Chaser(m_doc);
    list->setFadeInMode(Chaser::PerStep);
    list->setFadeOutMode(Chaser::PerStep);
    list->setDurationMode(Chaser::PerStep);
    list->addStep(ChaserStep(addScene(m_doc, "Warm")->id(), 1500, Function::infiniteSpeed(), 2500));
    ChaserStep waits(addScene(m_doc, "Waits")->id(), 0, 0, 0);
    waits.duration = Function::infiniteSpeed();
    waits.note = "Wait for <Ann>";
    list->addStep(waits);
    ChaserStep timed(addScene(m_doc, "Timed")->id(), 1000, 0, 3000);
    timed.duration = 7000;
    timed.fadeOut = Function::infiniteSpeed();
    list->addStep(timed);
    m_doc->addFunction(list);
    VCCueList *cues = add<VCCueList>(m_vc, m_doc, 17, "List");
    cues->setChaser(list->id());

    const QString html = m_web->getVCHTML();
    auto row = [&html](int step) {
        const int at = html.indexOf(QString("<tr id=\"17_%1\"").arg(step));
        return at < 0 ? QString() : html.mid(at, html.indexOf("</tr>", at) - at);
    };
    QVERIFY(row(0).contains("Warm") && row(0).contains(Function::speedToString(1500)));
    QVERIFY(row(1).contains("<td>&#8734;</td>"));       // it waits for a GO
    QVERIFY(row(1).contains("Wait for &lt;Ann&gt;"));
    QVERIFY(row(2).contains(Function::speedToString(7000)));
    QCOMPARE(row(2).count("&#8734;"), 1);               // the fade out alone
}

void VCPage_Test::lookingLeavesADisabledFrameOff()
{
    VCFrame *plain = add<VCFrame>(m_vc, m_doc, 10, "One page");
    VCButton *button = add<VCButton>(m_vc, m_doc, 12, "Blinders", plain);
    VCFrame *paged = add<VCFrame>(m_vc, m_doc, 11, "Two pages");
    paged->setHeaderVisible(true);
    paged->setMultipageMode(true);
    paged->setTotalPagesNumber(2);
    VCSlider *slider = add<VCSlider>(m_vc, m_doc, 13, "Haze", paged);
    m_doc->setMode(Doc::Operate);
    plain->setDisableState(true);
    paged->setDisableState(true);
    QVERIFY(!button->isEnabled() && !slider->isEnabled());

    const QString html = m_web->getVCHTML();
    QVERIFY(html.contains("vcbutton-disabled"));
    QVERIFY2(!button->isEnabled(), "opening the page turned a disabled frame's button on");
    QVERIFY(!slider->isEnabled());
    m_doc->setMode(Doc::Design);
}

void VCPage_Test::aReloadedPageHearsEachChangeOnce()
{
    VCFrame *frame = add<VCFrame>(m_vc, m_doc, 10, "Frame");
    frame->setHeaderVisible(true);
    frame->setMultipageMode(true);
    frame->setTotalPagesNumber(3);
    VCButton *button = add<VCButton>(m_vc, m_doc, 12, "Go", frame);
    add<VCSlider>(m_vc, m_doc, 13, "Wash");
    VCSlider *slider = qobject_cast<VCSlider *>(m_vc->widget(13));
    slider->setSliderMode(VCSlider::Level);
    m_doc->setMode(Doc::Operate);
    for (int visit = 0; visit < 4; ++visit)
        m_web->getVCHTML();

    send({});
    button->setState(VCButton::Active);
    frame->slotNextPage();
    slider->setSliderValue(99, false, true);
    m_doc->inputOutputMap()->setGrandMasterValue(100);
    const QStringList heard = send({});
    QCOMPARE(heard.count("12|BUTTON|255"), 1);
    QCOMPARE(heard.count("10|FRAME|1"), 1);
    QCOMPARE(heard.filter("13|SLIDER|99").size(), 1);
    QCOMPARE(heard.filter("GM_VALUE|100").size(), 1);
    m_doc->setMode(Doc::Design);
}

void VCPage_Test::buttonsSlidersAndFrames()
{
    Scene *scene = addScene(m_doc, "Wash");
    VCFrame *frame = add<VCFrame>(m_vc, m_doc, 10, "Frame");
    frame->setHeaderVisible(true);
    frame->setMultipageMode(true);
    frame->setTotalPagesNumber(3);
    VCButton *button = add<VCButton>(m_vc, m_doc, 12, "Wash", frame);
    button->setFunction(scene->id());
    VCSlider *slider = add<VCSlider>(m_vc, m_doc, 13, "Level");
    slider->setSliderMode(VCSlider::Level);
    m_doc->setMode(Doc::Operate);
    m_web->getVCHTML();
    send({});

    send({ "12|255", "12|0" });
    m_doc->masterTimer()->timerTick();
    QVERIFY(scene->isRunning());
    QCOMPARE(send({ "QLC+API|getWidgetStatus|12" }).last(), QString("QLC+API|getWidgetStatus|12|255"));
    send({ "12|255", "12|0" });
    m_doc->masterTimer()->timerTick();
    QVERIFY(!scene->isRunning());

    QVERIFY(!send({ "13|77" }).filter("13|SLIDER|77").isEmpty());
    QCOMPARE(slider->sliderValue(), 77);

    QCOMPARE(send({ "10|NEXT_PG" }), QStringList("10|FRAME|1"));
    QCOMPARE(send({ "10|PREV_PG" }), QStringList("10|FRAME|0"));
    QVERIFY(send({ "10|FRAME_DISABLE|0" }).contains("12|BUTTON_DISABLE|1"));
    QVERIFY(frame->isDisabled() && button->isDisabled());
    QVERIFY(send({ "10|FRAME_DISABLE|1" }).contains("12|BUTTON_DISABLE|0"));
    m_doc->setMode(Doc::Design);
}

void VCPage_Test::aCueListFromThePage()
{
    Chaser *list = new Chaser(m_doc);
    list->setDurationMode(Chaser::Common);
    list->setDuration(Function::infiniteSpeed());
    for (const char *name : { "One", "Two", "Three" })
        list->addStep(ChaserStep(addScene(m_doc, name)->id()));
    m_doc->addFunction(list);
    VCCueList *cues = add<VCCueList>(m_vc, m_doc, 17, "List");
    cues->setChaser(list->id());
    cues->setSideFaderMode(VCCueList::Steps);
    m_doc->setMode(Doc::Operate);
    m_web->getVCHTML();
    send({});

    auto tick = [this]() {
        m_doc->masterTimer()->timerTick();
        m_doc->masterTimer()->timerTick();
        QTest::qWait(1);
    };
    send({ "17|PLAY" });
    tick();
    QVERIFY(list->isRunning());
    // Said as it starts: the page's Play turns to Pause
    QVERIFY(!send({}).filter("17|CUE_CHANGE|player_pause.png|0|").isEmpty());
    send({ "17|NEXT" });
    tick();
    QCOMPARE(list->currentStepIndex(), 1);
    QVERIFY(send({}).contains("17|CUE|1"));
    QCOMPARE(send({ "QLC+API|getWidgetStatus|17" }).last(), QString("QLC+API|getWidgetStatus|17|PLAY|1|"));
    send({ "17|PREV" });
    tick();
    QCOMPARE(list->currentStepIndex(), 0);

    send({ "17|CUE_STEP_NOTE|1|Follow Ann" });
    QCOMPARE(list->stepAt(1)->note, QString("Follow Ann"));
    send({ "17|CUE_SHOWPANEL|0" });
    QVERIFY(cues->sideFaderButtonIsChecked());
    QVERIFY(!send({ "17|CUE_SIDECHANGE|10" }).filter("17|CUE_SIDECHANGE|").isEmpty());

    send({ "17|STOP" });
    tick();
    QVERIFY(!list->isRunning());
    QVERIFY(!send({}).filter("17|CUE_CHANGE|player_play.png|0|").isEmpty());

    // A row tapped is where Play starts
    send({ "17|STEP|2", "17|PLAY" });
    tick();
    QVERIFY(list->isRunning());
    QCOMPARE(list->currentStepIndex(), 2);
    send({ "17|STOP" });
    tick();
    m_doc->setMode(Doc::Design);
}

void VCPage_Test::aCueListWithNoChaserIsNoCrash()
{
    VCCueList *cues = add<VCCueList>(m_vc, m_doc, 17, "Empty");
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_web->getVCHTML().contains("id=\"cueTable17\""));
    send({ "17|PLAY", "17|NEXT", "17|STOP", "17|STEP|5", "17|CUE_STEP_NOTE|5|x" });
    emit cues->playbackStatusChanged();
    QVERIFY(!send({}).filter("17|CUE_CHANGE|player_play.png").isEmpty());
    m_doc->setMode(Doc::Design);
}

void VCPage_Test::aClockAndAMatrixFromThePage()
{
    VCClock *clock = add<VCClock>(m_vc, m_doc, 18, "Left");
    clock->setClockType(VCClock::Countdown);
    clock->setCountdown(0, 0, 30);
    FixtureGroup *group = new FixtureGroup(m_doc);
    group->setSize(QSize(4, 4));
    m_doc->addFixtureGroup(group);
    RGBMatrix *fill = new RGBMatrix(m_doc);
    fill->setFixtureGroup(group->id());
    m_doc->addFunction(fill);
    VCMatrix *matrix = add<VCMatrix>(m_vc, m_doc, 19, "Wall");
    matrix->setFunction(fill->id());
    VCMatrixControl green(16);
    green.m_type = VCMatrixControl::Color1;
    green.m_color = Qt::green;
    matrix->addCustomControl(green);
    VCMatrixControl knob(17);
    knob.m_type = VCMatrixControl::Color2Knob;
    knob.m_color = Qt::red;
    matrix->addCustomControl(knob);
    m_doc->setMode(Doc::Operate);
    m_web->getVCHTML();
    send({});

    clock->m_currentTime = 12;
    send({ "18|S" });
    QVERIFY(!clock->m_isPaused);
    QVERIFY(send({ "18|S", "18|R" }).contains("18|CLOCK|30"));
    QVERIFY(clock->m_isPaused);

    send({ QString("19|MATRIX_COLOR_CHANGE|COLOR_1|%1").arg(0x0000FF) });
    QCOMPARE(fill->getColor(0).name(), QString("#0000ff"));
    send({ "19|MATRIX_PUSHBUTTON|16" });
    QCOMPARE(fill->getColor(0).name(), QString("#00ff00"));
    QVERIFY(send({ "19|MATRIX_KNOB|17|200" }).contains("19|MATRIX_KNOB|17|200"));
    // A knob pressed as if it were a button: nothing, and no crash
    send({ "19|MATRIX_PUSHBUTTON|17", "19|MATRIX_PUSHBUTTON|99", "19|MATRIX_KNOB|16|5" });
    send({ "19|MATRIX_SLIDER_CHANGE|128" });
    QCOMPARE(send({ "QLC+API|getWidgetStatus|19" }).last(), QString("QLC+API|getWidgetStatus|19|128"));
    m_doc->masterTimer()->timerTick();
    QVERIFY(fill->isRunning());
    QCOMPARE(send({ "QLC+API|getWidgetSubIdList|19" }).last().section('|', 2, 2), QString("16"));
    fill->stop(FunctionParent::master());
    send({ "19|MATRIX_SLIDER_CHANGE|0" });
    m_doc->masterTimer()->timerTick();
    m_doc->setMode(Doc::Design);
}

void VCPage_Test::askingAboutWidgetsAndFunctions()
{
    Scene *first = addScene(m_doc, "Preset");
    QCOMPARE(first->id(), quint32(0));
    VCButton *button = add<VCButton>(m_vc, m_doc, 12, "Go");
    button->setFunction(first->id());
    add<VCButton>(m_vc, m_doc, 13, "Nothing");
    m_doc->setMode(Doc::Operate);

    auto ask = [this](const QString &q) {
        const QStringList a = send({ "QLC+API|" + q });
        return a.isEmpty() ? QString() : a.last().mid(int(qstrlen("QLC+API|")));
    };
    QCOMPARE(ask("getFunctionsList"), QString("getFunctionsList|0|Preset"));
    QCOMPARE(ask("getFunctionType|0"), QString("getFunctionType|Scene"));
    QCOMPARE(ask("getWidgetsNumber"), QString("getWidgetsNumber|2"));
    QCOMPARE(ask("getWidgetType|12"), QString("getWidgetType|12|Button"));
    // The first function of a show is number 0
    QCOMPARE(ask("getWidgetFunction|12"), QString("getWidgetFunction|12|0|Scene|Preset"));
    QCOMPARE(ask("getWidgetFunction|13"), QString("getWidgetFunction|13|0|Undefined|"));
    QCOMPARE(ask("getWidgetFunction|99"), QString("getWidgetFunction|99|0|Undefined|"));

    send({ "QLC+API|setFunctionStatus|0|1" });
    m_doc->masterTimer()->timerTick();
    QCOMPARE(ask("getFunctionStatus|0"), QString("getFunctionStatus|Running"));
    send({ "QLC+API|setFunctionStatus|0|0" });
    m_doc->masterTimer()->timerTick();
    QCOMPARE(ask("getFunctionStatus|0"), QString("getFunctionStatus|Stopped"));
    m_doc->setMode(Doc::Design);
}

void VCPage_Test::aChannelThatIsNotThereNeverStopsTheOutput()
{
    const uint universes = m_doc->inputOutputMap()->universesCount();
    QCOMPARE(int(m_sd->getAbsoluteChannelValue(universes * 512)), 0);
    QVERIFY2(outputGoesOn(), "the universes stayed locked: no more DMX");
    QCOMPARE(int(m_sd->getAbsoluteChannelValue(UINT_MAX)), 0);
    QVERIFY(outputGoesOn());
    QCOMPARE(int(m_sd->getAbsoluteChannelValue(universes * 512 - 1)), 0);
    QVERIFY(outputGoesOn());
}

void VCPage_Test::theDeskPageShowsItsOwnChannels()
{
    const uint universes = m_doc->inputOutputMap()->universesCount();
    m_sd->setAbsoluteChannelValue(511, 40);
    m_sd->setAbsoluteChannelValue(512, 50);
    auto channels = [this](const QString &args) {
        const QStringList a = send({ "QLC+API|getChannelsValues|" + args });
        return a.isEmpty() ? QString("no answer") : a.last().section('|', 2);
    };
    // number, value, type, whether the desk has it
    QCOMPARE(channels("1|512|1"), QString("512|40||1"));
    // The last page asks past the end when a page isn't a divisor of 512
    QCOMPARE(channels("1|511|30"), QString("511|0||0|512|40||1"));
    QCOMPARE(channels("2|1|1"), QString("1|50||1"));
    QCOMPARE(channels(QString("%1|511|30").arg(universes)), QString("511|0||0|512|0||0"));
    // No such universe, a start before the first, more than there are
    QCOMPARE(channels(QString("%1|1|1").arg(universes + 5)), QString("1|0||0"));
    QCOMPARE(channels("1|-5|1").section('|', 0, 0), QString("1"));
    QCOMPARE(channels("1|1|2000000000").count('|'), 512 * 4 - 1);
    QCOMPARE(channels("1|1|-3"), QString());
    QVERIFY(outputGoesOn());

    const QString html = WebAccessSimpleDesk::getHTML(m_doc, m_sd);
    QVERIFY(html.contains("var currentUniverse = 1;"));
    QCOMPARE(html.count("<option "), int(universes));
}

void VCPage_Test::aChannelResetRedrawsItsOwnPage()
{
    const int perPage = m_sd->getSlidersNumber();
    m_sd->setAbsoluteChannelValue(512 + 100, 77);
    // The console is on universe 1, page 1; the browser on universe 2
    const QString drawn = send({ "QLC+API|sdResetChannel|613" }).last();
    QVERIFY(!m_sd->isChannelOverridden(612));
    QCOMPARE(drawn.section('|', 2, 2).toInt(), 100 / perPage * perPage + 1);
    QVERIFY(drawn.contains("|101|0|"));

    m_sd->setAbsoluteChannelValue(512, 9);
    m_sd->setAbsoluteChannelValue(5, 9);
    QVERIFY(send({ "QLC+API|sdResetUniverse|2" }).last().startsWith("QLC+API|getChannelsValues|1|0|"));
    QVERIFY(!m_sd->isChannelOverridden(512));
    QVERIFY(m_sd->isChannelOverridden(5));
}

QTEST_MAIN(VCPage_Test)
