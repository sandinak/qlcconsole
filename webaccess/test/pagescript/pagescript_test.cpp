/*
  Q Light Controller Plus - qlcconsole
  pagescript_test.cpp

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

#include <QtTest>
#include <QFile>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

#include "pagescript_test.h"
#include "webaccessfocus.h"
#include "webaccessgamepad.h"
#include "webaccessrun.h"
#include "webaccessspotter.h"
#include "webaccesscrew.h"
#include "webaccesscalls.h"
#include "gamepadrole.h"

#include "chaser.h"
#include "doc.h"
#include "inputoutputmap.h"
#include "showcontrol.h"
#include "showoperate.h"
#include "showtreecontroller.h"
#include "teachingsettings.h"

namespace
{
QString jsonText(const QJsonValue &v)
{
    if (v.isArray())
        return QString::fromUtf8(QJsonDocument(v.toArray()).toJson(QJsonDocument::Compact));
    return QString::fromUtf8(QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact));
}

QJsonObject merged(QJsonObject base, const QJsonObject &extra)
{
    for (auto it = extra.begin(); it != extra.end(); ++it)
        base[it.key()] = it.value();
    return base;
}

/** The Run page's state as the console sends it in a show that runs:
 *  remote GO on, no PIN, a list on its first cue. */
QJsonObject liveRun(const QJsonObject &extra = QJsonObject())
{
    return merged(QJsonObject{
        { "api", 1 }, { "remote", true }, { "pin", false }, { "mode", "LIVE" }, { "teaching", false },
        { "blind", false }, { "hasList", true }, { "production", "Tonight" }, { "list", "Act One" },
        { "running", true }, { "paused", false }, { "hasSub", false },
        { "now", QJsonObject{ { "num", "1" }, { "name", "Open" } } },
        { "next", QJsonObject{ { "num", "2" }, { "name", "Verse" } } },
        { "pad", WebAccessRun::padMap() },
        // ShowControl's stop rules as the console sends them (board Q256, Q323)
        { "stopNeedsRemote", false }, { "stopNeedsPin", false }, { "listStopNeedsPin", false },
    }, extra);
}

/** A Design state with a cue in the Show Tree's preview, three layers. */
QJsonObject designRun(const QJsonObject &extra = QJsonObject())
{
    const QJsonArray layers = { QJsonObject{ { "id", 4 }, { "name", "Towers" } },
                                QJsonObject{ { "id", 7 }, { "name", "USTs" } },
                                QJsonObject{ { "id", 9 }, { "name", "Backlight" } } };
    return liveRun(merged(QJsonObject{
        { "mode", "DESIGN" }, { "running", false },
        { "preview", QJsonObject{ { "num", "2" }, { "name", "Verse" }, { "layers", layers }, { "solo", -1 } } },
    }, extra));
}

/** The focus remote's state while a Venue focus runs on the console. */
QJsonObject activeFocus(const QJsonObject &extra = QJsonObject())
{
    return merged(QJsonObject{
        { "api", 1 }, { "remote", true }, { "pin", false }, { "mode", "DESIGN" }, { "teaching", false },
        { "blind", false }, { "coarse", 8.0 }, { "fine", 1.0 }, { "repeatDelay", 400 }, { "repeatInterval", 80 },
        { "labels", QJsonObject{ { "a", "Keep" }, { "b", "Revert" }, { "x", "Zero" }, { "y", "Scope" },
                                 { "lb", "Previous light" }, { "rb", "Next light" },
                                 { "lt", "Previous call" }, { "rt", "Next call" },
                                 { "dpad_up", "Zoom narrower" }, { "dpad_down", "Zoom wider" } } },
        { "active", true }, { "holding", false }, { "venue", "Main" }, { "scope", "fixture" },
        { "target", "DS centre" }, { "unsaved", 0 }, { "checked", 1 }, { "total", 2 },
        { "fixtures", QJsonArray{ QJsonObject{ { "id", 1 }, { "name", "Spot 1" } },
                                  QJsonObject{ { "id", 2 }, { "name", "Spot 2" } } } },
        { "fixture", QJsonObject{ { "id", 1 }, { "name", "Spot 1" }, { "index", 1 }, { "count", 2 },
                                  { "pan", 0.0 }, { "tilt", 0.0 } } },
    }, extra);
}

QStringList nudges(const QStringList &words)
{
    QStringList out;
    for (const QString &w : words)
        if (w.startsWith(QLatin1String("QLC+FOCUS|nudge|")))
            out << w;
    return out;
}
}

/*****************************************************************************
 * The stand-in browser
 *****************************************************************************/

void PageScript_Test::init()
{
    m_errors.clear();
    m_js = new QJSEngine(this);
    QFile stubs(QStringLiteral(":/pagestubs.js"));
    QVERIFY(stubs.open(QIODevice::ReadOnly));
    js(QString::fromUtf8(stubs.readAll()));
    // The standard layout by button index, as the page's own table has it.
    QJsonArray buttons;
    for (GamepadRole::Role r : WebAccessGamepad::standardButtons())
        buttons.append(GamepadRole::key(r));
    js(QStringLiteral("var __BTN=") + jsonText(buttons) + QLatin1Char(';'));
}

void PageScript_Test::cleanup()
{
    delete m_js;
    m_js = nullptr;
    QVERIFY2(m_errors.isEmpty(), qPrintable(m_errors.join(QLatin1Char('\n'))));
}

QJSValue PageScript_Test::js(const QString &code)
{
    const QJSValue v = m_js->evaluate(code);
    if (v.isError())
        m_errors << QStringLiteral("%1 (line %2) in: %3")
                        .arg(v.toString(), v.property(QStringLiteral("lineNumber")).toString(), code.left(160));
    return v;
}

void PageScript_Test::loadPage(const QString &html, int scripts)
{
    // The markup, then every script of the page in order, as a browser would.
    m_js->globalObject().setProperty(QStringLiteral("__html"), html);
    js(QStringLiteral("__loadMarkup(__html)"));
    static const QRegularExpression script(QStringLiteral("<script>(.*?)</script>"),
                                           QRegularExpression::DotMatchesEverythingOption);
    int n = 0;
    for (auto it = script.globalMatch(html); it.hasNext(); ++n)
        js(it.next().captured(1));
    QVERIFY2(n >= scripts, "the page has its own script (and the gamepad's)");
}

void PageScript_Test::hear(const QString &message)
{
    m_js->globalObject().setProperty(QStringLiteral("__msg"), message);
    js(QStringLiteral("__recv(__msg)"));
}

void PageScript_Test::runState(const QJsonObject &state)
{
    hear(QStringLiteral("RUN|state|") + jsonText(state));
}

void PageScript_Test::focusState(const QJsonObject &state)
{
    hear(QStringLiteral("FOCUS|state|") + jsonText(state));
}

QStringList PageScript_Test::sent()
{
    QStringList out = js(QStringLiteral("__take()")).toVariant().toStringList();
    // The Run page's link check, twice a second: only the late GO test looks at it.
    out.removeAll(QStringLiteral("QLC+RUN|beat"));
    return out;
}

QString PageScript_Test::text(const QString &id)
{
    return js(QStringLiteral("document.getElementById('%1').text()").arg(id)).toString();
}

bool PageScript_Test::shown(const QString &id)
{
    return js(QStringLiteral("document.getElementById('%1').style.display").arg(id)).toString() != QLatin1String("none");
}

bool PageScript_Test::enabled(const QString &id)
{
    return !js(QStringLiteral("document.getElementById('%1').disabled").arg(id)).toBool();
}

bool PageScript_Test::click(const QString &id)
{
    return js(QStringLiteral("__click('%1')").arg(id)).toBool();
}

void PageScript_Test::pad(const QJsonObject &down, int ms, const QJsonArray &axes)
{
    js(QStringLiteral("__setPad(%1,%2);__advance(%3)")
           .arg(jsonText(down), axes.isEmpty() ? QStringLiteral("[0,0,0,0]") : jsonText(axes))
           .arg(ms));
}

void PageScript_Test::armPad()
{
    // LB + RB held past the chord's time, then let go: armed, or disarmed.
    const int ms = WebAccessRun::padMap().value(QStringLiteral("lb")).toObject().value(QStringLiteral("hold")).toInt();
    pad(QJsonObject{ { "lb", 1 }, { "rb", 1 } }, ms + 200);
    pad(QJsonObject(), 50);
}

/*****************************************************************************
 * Both pages
 *****************************************************************************/

void PageScript_Test::bothPagesLoadAndSayHello()
{
    loadPage(WebAccessRun::html());
    QCOMPARE(js(QStringLiteral("__ws().url")).toString(), QStringLiteral("ws://console.local:9999/qlcplusWS"));
    js(QStringLiteral("__open()"));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|hello") });
    QVERIFY(text(QStringLiteral("where")).contains(QStringLiteral("Connecting")));
    QCOMPARE(js(QStringLiteral("document.getElementById('dot').className")).toString(), QStringLiteral("on"));
    // Until the console says so, nothing can be pressed.
    QVERIFY(!enabled(QStringLiteral("go")));
    runState(liveRun());
    QCOMPARE(text(QStringLiteral("where")), QStringLiteral("Tonight · Act One"));
    QCOMPARE(text(QStringLiteral("nnum")), QStringLiteral("1"));
    QCOMPARE(text(QStringLiteral("xname")), QStringLiteral("Verse"));
    QVERIFY(enabled(QStringLiteral("go")));

    cleanup();
    init();
    loadPage(WebAccessFocus::html());
    js(QStringLiteral("__open()"));
    // hello, then its first round-trip ping
    const QStringList hello = sent();
    QCOMPARE(hello.value(0), QStringLiteral("QLC+FOCUS|hello"));
    QVERIFY(hello.value(1).startsWith(QStringLiteral("QLC+FOCUS|ping|")));
    focusState(activeFocus());
    QVERIFY(shown(QStringLiteral("main")));
    QVERIFY(!shown(QStringLiteral("off")));
    QCOMPARE(text(QStringLiteral("fname")), QStringLiteral("Spot 1"));
    // A focus that ends: the page says to start one on the console.
    focusState(activeFocus(QJsonObject{ { "active", false } }));
    QVERIFY(shown(QStringLiteral("off")));
    QVERIFY(!shown(QStringLiteral("main")));
}

void PageScript_Test::theCrewPageStandsByForItsCue()
{
    loadPage(WebAccessCrew::html(), 1);
    js(QStringLiteral("__open()"));
    QCOMPARE(sent().value(0), QStringLiteral("QLC+CREW|hello"));
    // The PIN not given: the PIN box, nothing else.
    hear(QStringLiteral("CREW|state|") + jsonText(QJsonObject{ { "locked", true } }));
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').className")).toString(), QStringLiteral("show"));
    QVERIFY(!shown(QStringLiteral("main")));
    // Its Unlock sends the crew PIN to the crew page, never the Run page's PIN word.
    js(QStringLiteral("document.getElementById('pin').value='4321'"));
    QVERIFY(click(QStringLiteral("pinok")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+CREW|pin|4321") });
    // Unlocked, on standby for cue 2.
    const QJsonObject standby{ { "known", true }, { "beat", 250 }, { "mode", "LIVE" },
                               { "station", "House" }, { "call", "STANDBY" }, { "text", "House to half" },
                               { "cue", QJsonObject{ { "id", 7 }, { "num", "2" }, { "name", "Verse" } } },
                               { "acked", false },
                               { "upcoming", QJsonArray{ QJsonObject{ { "num", "3" }, { "name", "Chorus" },
                                                                      { "standby", "House to full" } } } } };
    hear(QStringLiteral("CREW|state|") + jsonText(standby));
    QVERIFY(shown(QStringLiteral("main")));
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').className")).toString(), QString());
    QCOMPARE(text(QStringLiteral("who")), QStringLiteral("House"));
    QCOMPARE(text(QStringLiteral("word")), QStringLiteral("STANDBY"));
    QCOMPARE(text(QStringLiteral("text")), QStringLiteral("House to half"));
    QCOMPARE(text(QStringLiteral("cue")), QStringLiteral("cue 2 Verse"));
    QVERIFY(text(QStringLiteral("up")).contains(QStringLiteral("House to full")));
    QVERIFY(enabled(QStringLiteral("ack")));
    QCOMPARE(text(QStringLiteral("ack")), QStringLiteral("Standing by"));
    sent();
    QVERIFY(click(QStringLiteral("ack")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+CREW|ack|7") });
    QJsonObject stood = standby;
    stood["acked"] = true;
    hear(QStringLiteral("CREW|state|") + jsonText(stood));
    QVERIFY(!enabled(QStringLiteral("ack")));
    QCOMPARE(text(QStringLiteral("ack")), QStringLiteral("STANDING BY ✓"));
    // Nothing heard for two seconds: NO LINK, and the button cannot be pressed.
    js(QStringLiteral("__advance(2000)"));
    QCOMPARE(js(QStringLiteral("document.getElementById('nolink').className")).toString(), QStringLiteral("show"));
    QVERIFY(!enabled(QStringLiteral("ack")));
}

void PageScript_Test::theCrewPageSaysAMoveIsDone()
{
    loadPage(WebAccessCrew::html(), 1);
    js(QStringLiteral("__open()"));
    QJsonObject state{ { "known", true }, { "beat", 250 }, { "mode", "LIVE" }, { "station", "Fly rail" },
                       { "call", "" }, { "upcoming", QJsonArray() },
                       { "moves", QJsonArray{ QJsonObject{ { "fixture", 182 }, { "serial", 3 }, { "cue", "1.0.1" },
                                                           { "text", "Main drape: pull open" } } } } };
    hear(QStringLiteral("CREW|state|") + jsonText(state));
    QVERIFY(text(QStringLiteral("moves")).contains(QStringLiteral("Main drape: pull open")));
    QVERIFY(text(QStringLiteral("moves")).contains(QStringLiteral("called in cue 1.0.1")));
    // Moves waiting for their Done never push Standing by off a small screen.
    QVERIFY(WebAccessCrew::html().contains(QLatin1String("#ack{position:sticky;bottom:")));
    sent();
    const QString button = QStringLiteral("document.getElementById('moves').querySelectorAll('button')");
    QCOMPARE(js(button + QStringLiteral(".length")).toInt(), 1);
    js(button + QStringLiteral("[0].onclick()"));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+CREW|done|182|3") });
    // It stays until the console says it is done.
    QCOMPARE(js(button + QStringLiteral(".length")).toInt(), 1);
    js(QStringLiteral("__advance(2000)"));
    QVERIFY(js(button + QStringLiteral("[0].disabled")).toBool());
    state.remove("moves");
    hear(QStringLiteral("CREW|state|") + jsonText(state));
    QCOMPARE(js(button + QStringLiteral(".length")).toInt(), 0);
}

/*****************************************************************************
 * The stage manager's view
 *****************************************************************************/

namespace
{
/** The view on cue 1 with cue 2 next: the fly rail has not answered. */
QJsonObject callsState(const QJsonObject &extra = QJsonObject())
{
    auto row = [](const char *who, const char *say, const char *st, const char *word) {
        return QJsonObject{ { "who", who }, { "say", say }, { "st", st }, { "word", QString::fromUtf8(word) } };
    };
    return merged(QJsonObject{
        { "api", 1 }, { "calls", true }, { "mode", "LIVE" }, { "beat", 250 }, { "age", 65000 }, { "song", "Act One" },
        { "on", QJsonObject{ { "id", 1 }, { "num", "1" }, { "name", "Open" },
                             { "did", QJsonArray{ QJsonObject{ { "who", "House" }, { "say", "House out" }, { "move", 0 } },
                                                  QJsonObject{ { "who", "Fly rail" }, { "say", "Main rag" }, { "move", 1 } } } } } },
        { "next", QJsonObject{ { "id", 2 }, { "num", "2" }, { "name", "Verse" }, { "note", "Wait for <b>quiet</b>" },
                               { "song", "Act One" },
                               { "rows", QJsonArray{ row("House", "House to half", "ok", "Standing by ✓"),
                                                     row("Fly rail", "Border in", "wait", "Not yet") } } } },
        { "wait", "Waiting for Fly rail" },
        { "later", QJsonArray{ QJsonObject{ { "id", 3 }, { "num", "3" }, { "name", "Chorus" }, { "song", "Act One" },
                                            { "auto", "by itself, after 4 s" }, { "line", "Fly rail: Rag out" } },
                               QJsonObject{ { "id", 4 }, { "num", "4" }, { "name", "Bows" }, { "song", "Act Two" },
                                            { "note", "Full company" } } } },
    }, extra);
}
}

void PageScript_Test::theCallsPageShowsWhoStandsByAndWhatComes()
{
    loadPage(WebAccessCalls::html(), 1);
    js(QStringLiteral("__open()"));
    // Who it is first; no show id kept (typed by hand) is no id.
    QCOMPARE(sent(), QStringList({ QStringLiteral("QLC+CREW|hello"), QStringLiteral("QLC+CREW|calls|") }));
    hear(QStringLiteral("CREW|state|") + jsonText(QJsonObject{ { "locked", true } }));
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').className")).toString(), QStringLiteral("show"));
    js(QStringLiteral("document.getElementById('pin').value='4321'"));
    QVERIFY(click(QStringLiteral("pinok")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+CREW|pin|4321") });
    hear(QStringLiteral("CREW|pin|ok"));
    hear(QStringLiteral("CREW|state|") + jsonText(callsState()));
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').className")).toString(), QString());

    auto lines = [this](const char *list) {
        return js(QStringLiteral("document.getElementById('%1').childNodes.map(function(l){return l.childNodes.length"
                                 "?l.childNodes.map(function(c){return c.textContent}).join('|'):l.textContent}).join('\\n')")
                      .arg(QLatin1String(list))).toString().split(QLatin1Char('\n'));
    };
    QCOMPARE(text(QStringLiteral("mode")), QStringLiteral("LIVE"));
    QCOMPARE(text(QStringLiteral("song")), QStringLiteral("Act One"));
    QCOMPARE(text(QStringLiteral("oname")), QStringLiteral("1Open"));
    QCOMPARE(text(QStringLiteral("age")), QStringLiteral("1:05"));     // on for 65 s already when this page came
    QCOMPARE(lines("did"), QStringList({ QStringLiteral("House: House out"), QStringLiteral("Fly rail: Main rag|Moving…") }));
    QCOMPARE(text(QStringLiteral("nname")), QStringLiteral("2Verse"));
    QCOMPARE(text(QStringLiteral("note")), QStringLiteral("Wait for <b>quiet</b>"));     // text, not markup
    QCOMPARE(text(QStringLiteral("wait")), QStringLiteral("Waiting for Fly rail"));
    QCOMPARE(lines("rows"), QStringList({ QStringLiteral("House to half|Standing by ✓|House"),
                                          QStringLiteral("Border in|Not yet|Fly rail") }));
    // Coming: a heading where the song changes, and a cue's note where it has no call.
    QCOMPARE(lines("up"), QStringList({ QStringLiteral("3|Chorus|by itself, after 4 s|Fly rail: Rag out"),
                                        QStringLiteral("Act Two"), QStringLiteral("4|Bows||Full company") }));

    /* A hazard's colours are its spotter's phone's: armed is never the green
       of a station that stands by, and one that can't fire is never red. */
    const QString look = WebAccessCalls::html().section(QStringLiteral("<style>"), 1).section(QStringLiteral("</style>"), 0, 0);
    QVERIFY(look.contains(QStringLiteral(".w.armed{background:#ffd600")));
    QVERIFY(look.contains(QStringLiteral(".w.safe{border-color:#6fd08a")));
    auto hazard = [](const char *say, const char *st, const char *word) {
        return QJsonObject{ { "who", "SL laser, hazard spotter" }, { "say", say }, { "st", st },
                            { "word", QString::fromUtf8(word) } };
    };
    QJsonObject on = callsState().value("on").toObject(), next = callsState().value("next").toObject();
    on["sub"] = QJsonObject{ { "num", "1.1" }, { "name", "Blast" }, { "rows", QJsonArray{ hazard("CO2 jet", "wait", "Not holding") } } };
    next["rows"] = QJsonArray{ hazard("Laser", "armed", "Armed ✓"), hazard("Hazer", "safe", "Locked out") };
    hear(QStringLiteral("CREW|state|") + jsonText(callsState({ { "on", on }, { "next", next } })));
    QCOMPARE(js(QStringLiteral("document.getElementById('rows').childNodes.map(function(l){return l.childNodes[1].className}).join()"))
                 .toString(), QStringLiteral("w armed,w safe"));
    // What Sub GO plays next is on stage's, with who clears what it fires.
    QCOMPARE(text(QStringLiteral("subn")), QStringLiteral("Sub GO next: 1.1 Blast"));
    QCOMPARE(lines("subrows"), QStringList{ QStringLiteral("CO2 jet|Not holding|SL laser, hazard spotter") });
    hear(QStringLiteral("CREW|state|") + jsonText(callsState()));
    QCOMPARE(text(QStringLiteral("subn")), QString());

    // Lights only, by itself, and the end of the list are each said.
    next = callsState().value("next").toObject();
    next.remove("rows");
    hear(QStringLiteral("CREW|state|") + jsonText(callsState({ { "next", next } })));
    QCOMPARE(text(QStringLiteral("nothing")), QStringLiteral("No crew calls. Lights only."));
    next["auto"] = QStringLiteral("by itself, after 4 s");
    hear(QStringLiteral("CREW|state|") + jsonText(callsState({ { "next", next } })));
    QCOMPARE(text(QStringLiteral("nk")), QStringLiteral("Next, by itself, after 4 s"));
    QCOMPARE(text(QStringLiteral("nothing")), QStringLiteral("Nothing to call: it follows on by itself."));
    QJsonObject last = callsState({ { "later", QJsonArray() } });
    last.remove("next");
    hear(QStringLiteral("CREW|state|") + jsonText(last));
    QCOMPARE(text(QStringLiteral("nname")), QStringLiteral("End of the list"));
    QCOMPARE(text(QStringLiteral("wait")), QString());
    hear(QStringLiteral("CREW|state|") + jsonText(QJsonObject{ { "calls", true }, { "mode", "DESIGN" },
                                                               { "none", "This show has no cue list yet." } }));
    QCOMPARE(text(QStringLiteral("nname")), QStringLiteral("No cue list"));
    QCOMPARE(text(QStringLiteral("nothing")), QStringLiteral("This show has no cue list yet."));
}

void PageScript_Test::theCallsPageOnlyLooks()
{
    js(QStringLiteral("sessionStorage.setItem('crewpin','4321')"));
    loadPage(WebAccessCalls::html(), 1);
    js(QStringLiteral("__open()"));
    sent();
    hear(QStringLiteral("CREW|state|") + jsonText(callsState()));
    hear(QStringLiteral("CREW|book|") + jsonText(QJsonObject{ { "cues", QJsonArray{ QJsonObject{ { "id", 1 }, { "num", "1" },
                                                                                                 { "name", "Open" } } } } }));
    auto noLink = [this]() { return js(QStringLiteral("document.getElementById('nolink').className")).toString(); };
    for (int i = 0; i < 12; ++i)
    {
        js(QStringLiteral("__advance(250)"));
        hear(QStringLiteral("CREW|alive"));
    }
    QCOMPARE(noLink(), QString());
    // Every button and every key on it: nothing goes but the heartbeat.
    js(QStringLiteral("document.querySelectorAll('button').forEach(function(b){if(b.id!=='pinok')b.onclick()})"));
    for (const char *key : { " ", "Enter", "ArrowRight", "g" })
        js(QStringLiteral("__key('keydown','%1')").arg(QLatin1String(key)));
    QStringList said = sent();
    QVERIFY(said.removeAll(QStringLiteral("QLC+CREW|beat")) >= 10);
    QCOMPARE(said, QStringList());
    // The console quiet for a second and a half: greyed, NO LINK, and the mode in the past tense.
    js(QStringLiteral("__advance(1800)"));
    QCOMPARE(noLink(), QStringLiteral("show"));
    QCOMPARE(js(QStringLiteral("document.getElementById('main').className")).toString(), QStringLiteral("stale"));
    QCOMPARE(text(QStringLiteral("mode")), QStringLiteral("WAS LIVE"));
    QCOMPARE(text(QStringLiteral("age")), QString());                    // no time counted that nobody vouches for
    QCOMPARE(text(QStringLiteral("nname")), QStringLiteral("2Verse"));   // what was next is still there to read
    js(QStringLiteral("sessionStorage.removeItem('crewpin');sessionStorage.removeItem('callsview')"));
}

void PageScript_Test::theCallsPageFollowsTheScript()
{
    js(QStringLiteral("sessionStorage.setItem('crewpin','4321')"));
    loadPage(WebAccessCalls::html(), 1);
    js(QStringLiteral("__open()"));
    // 60 lines; cue 1 GOes on line 5, cue 2 (standby on 20) on 25, cue 3 on 50. Cue 4 is on no line.
    QJsonArray lines;
    for (int i = 0; i < 60; ++i)
    {
        QJsonArray marks;
        if (i == 5) marks.append(QJsonArray{ 1, 1, "1", "Open" });
        if (i == 20) marks.append(QJsonArray{ 2, 0, "2", "Verse" });
        if (i == 25) marks.append(QJsonArray{ 2, 1, "2", "Verse" });
        if (i == 50) marks.append(QJsonArray{ 3, 1, "3", "Chorus" });
        lines.append(QJsonArray{ i == 0 ? QStringLiteral("# Act <i>One</i>") : QStringLiteral("Line %1").arg(i), i == 0 ? 1 : 0, marks });
    }
    QJsonArray cues;
    for (int id = 1; id <= 4; ++id)
        cues.append(QJsonObject{ { "id", id }, { "num", QString::number(id) }, { "name", QStringLiteral("Cue %1").arg(id) } });
    hear(QStringLiteral("CREW|state|") + jsonText(callsState()));
    hear(QStringLiteral("CREW|book|") + jsonText(QJsonObject{ { "script", QJsonObject{ { "title", "T" }, { "lines", lines } } },
                                                              { "cues", cues } }));
    auto line = [this](int i) {
        return js(QStringLiteral("document.getElementById('pane').childNodes[%1].className").arg(i)).toString();
    };
    auto scroll = [this]() { return qRound(js(QStringLiteral("document.getElementById('pane').scrollTop")).toNumber()); };
    auto on = [&](int id) {
        QJsonObject s = callsState();
        QJsonObject o = s.value("on").toObject(), n = s.value("next").toObject();
        o["id"] = id;
        n["id"] = id + 1;
        s["on"] = o;
        s["next"] = n;
        hear(QStringLiteral("CREW|state|") + jsonText(s));
    };
    QCOMPARE(js(QStringLiteral("document.getElementById('tscript').getAttribute('aria-pressed')")).toString(), QStringLiteral("true"));
    QCOMPARE(line(0), QStringLiteral("ln head past"));
    QCOMPARE(js(QStringLiteral("document.getElementById('pane').childNodes[0].childNodes[1].textContent")).toString(),
             QStringLiteral("Act <i>One</i>"));
    QCOMPARE(line(4), QStringLiteral("ln past"));
    QCOMPARE(line(5), QStringLiteral("ln now"));
    QCOMPARE(line(25), QStringLiteral("ln nx"));
    QCOMPARE(line(30), QStringLiteral("ln"));
    QVERIFY(js(QStringLiteral("document.getElementById('pane').childNodes[20].text()")).toString().contains(QStringLiteral("Standby 2")));
    QVERIFY(js(QStringLiteral("document.getElementById('pane').childNodes[25].text()")).toString().contains(QStringLiteral("GO 2 Verse")));
    QCOMPARE(scroll(), 5 * 40 - 112);
    // Read ahead: it stays put, however often the console speaks, and one tap brings it back.
    js(QStringLiteral("(function(){var p=document.getElementById('pane');p.scrollTop=1600;"
                      "p.__onscroll.forEach(function(f){f({})})})();__advance(200)"));
    QCOMPARE(js(QStringLiteral("document.getElementById('tonow').className")).toString(), QStringLiteral("show"));
    on(1);
    QCOMPARE(scroll(), 1600);
    QVERIFY(click(QStringLiteral("tonow")));
    QCOMPARE(scroll(), 5 * 40 - 112);
    // The next cue moves it on; one no line calls stays at the last line called.
    on(2);
    QCOMPARE(line(25), QStringLiteral("ln now"));
    QCOMPARE(line(20), QStringLiteral("ln past"));
    QCOMPARE(scroll(), 25 * 40 - 112);
    on(4);
    QCOMPARE(line(50), QStringLiteral("ln"));
    QCOMPARE(line(49), QStringLiteral("ln past"));
    QCOMPARE(scroll(), 50 * 40 - 112);
    // All cues: every cue, the one on marked, and the choice kept for this tab.
    QVERIFY(click(QStringLiteral("tlist")));
    QCOMPARE(js(QStringLiteral("document.getElementById('pane').childNodes.length")).toInt(), 4);
    QCOMPARE(line(3), QStringLiteral("rl now"));
    QCOMPARE(js(QStringLiteral("sessionStorage.getItem('callsview')")).toString(), QStringLiteral("list"));
    // No script: said, with where to add one.
    hear(QStringLiteral("CREW|book|") + jsonText(QJsonObject{ { "cues", cues } }));
    QVERIFY(click(QStringLiteral("tscript")));
    QVERIFY(text(QStringLiteral("pane")).contains(QStringLiteral("no calling script")));
    js(QStringLiteral("sessionStorage.removeItem('crewpin');sessionStorage.removeItem('callsview')"));
}

void PageScript_Test::theCallsPageKeepsItsViewWhileThePinIsTried()
{
    js(QStringLiteral("sessionStorage.setItem('crewpin','4321')"));
    loadPage(WebAccessCalls::html(), 1);
    js(QStringLiteral("__open()"));
    hear(QStringLiteral("CREW|pin|ok"));
    hear(QStringLiteral("CREW|state|") + jsonText(callsState()));
    js(QStringLiteral("__advance(2500)"));
    hear(QStringLiteral("CREW|alive"));
    sent();
    auto lock = [this]() { return js(QStringLiteral("document.getElementById('lock').className")).toString(); };
    // Locked in the middle of a show: its PIN is tried, and the calls stay to read, greyed.
    hear(QStringLiteral("CREW|state|") + jsonText(QJsonObject{ { "locked", true } }));
    QVERIFY(sent().contains(QStringLiteral("QLC+CREW|pin|4321")));
    QCOMPARE(lock(), QString());
    QCOMPARE(js(QStringLiteral("document.getElementById('nolink').className")).toString(), QStringLiteral("show"));
    QCOMPARE(text(QStringLiteral("nname")), QStringLiteral("2Verse"));
    // Taken: back as it was. Wrong: the PIN is asked for, and nothing of the show is left behind it.
    hear(QStringLiteral("CREW|pin|ok"));
    hear(QStringLiteral("CREW|state|") + jsonText(callsState()));
    QCOMPARE(js(QStringLiteral("document.getElementById('nolink').className")).toString(), QString());
    hear(QStringLiteral("CREW|state|") + jsonText(QJsonObject{ { "locked", true } }));
    hear(QStringLiteral("CREW|pin|bad"));
    QCOMPARE(lock(), QStringLiteral("show"));
    QVERIFY(text(QStringLiteral("pinerr")).contains(QStringLiteral("Wrong crew PIN")));
    QVERIFY(js(QStringLiteral("!sessionStorage.getItem('crewpin')")).toBool());
}

void PageScript_Test::theyReconnectAndGiveThePinAgain()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(liveRun(QJsonObject{ { "pin", true } }));
    js(QStringLiteral("document.getElementById('pin').value='4321'"));
    QVERIFY(click(QStringLiteral("pinok")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|pin|4321") });
    hear(QStringLiteral("RUN|pin|ok"));

    // The Wi-Fi drops: the page tries again, and gives the PIN it was given.
    js(QStringLiteral("__ws().close()"));
    QCOMPARE(js(QStringLiteral("document.getElementById('dot').className")).toString(), QString());
    js(QStringLiteral("__advance(600)"));
    QCOMPARE(js(QStringLiteral("__sockets.length")).toInt(), 2);
    js(QStringLiteral("__open()"));
    QCOMPARE(sent(), (QStringList{ QStringLiteral("QLC+RUN|hello"), QStringLiteral("QLC+RUN|pin|4321") }));
}

/*****************************************************************************
 * The Run page
 *****************************************************************************/

void PageScript_Test::runButtonsSendTheirWords()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(liveRun());
    QVERIFY(click(QStringLiteral("go")));
    QVERIFY(click(QStringLiteral("back")));
    QVERIFY(click(QStringLiteral("hold")));
    QCOMPARE(sent(), (QStringList{ QStringLiteral("QLC+RUN|go"), QStringLiteral("QLC+RUN|back"),
                                   QStringLiteral("QLC+RUN|pause") }));
    QCOMPARE(js(QStringLiteral("__vibrations.length")).toInt(), 1);

    // Paused: HOLD is RESUME; sub-cues: their row shows.
    runState(liveRun(QJsonObject{ { "paused", true }, { "hasSub", true } }));
    QCOMPARE(text(QStringLiteral("hold")), QStringLiteral("RESUME"));
    QVERIFY(shown(QStringLiteral("subrow")));
    QVERIFY(click(QStringLiteral("hold")));
    QVERIFY(click(QStringLiteral("subgo")));
    QVERIFY(click(QStringLiteral("subback")));
    QCOMPARE(sent(), (QStringList{ QStringLiteral("QLC+RUN|resume"), QStringLiteral("QLC+RUN|subgo"),
                                   QStringLiteral("QLC+RUN|subback") }));

    // Stopped: HOLD has nothing to hold.
    runState(liveRun(QJsonObject{ { "running", false } }));
    QVERIFY(!enabled(QStringLiteral("hold")));
    QCOMPARE(text(QStringLiteral("nnum")), QStringLiteral("Stopped"));
}

void PageScript_Test::stopNeedsASecondTapInTwoSeconds()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(liveRun());
    QVERIFY(click(QStringLiteral("stop")));
    QCOMPARE(sent(), QStringList());
    QCOMPARE(text(QStringLiteral("stop")), QStringLiteral("TAP AGAIN TO STOP"));
    QVERIFY(click(QStringLiteral("stop")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|stop") });

    // Too slow: the first tap is forgotten.
    QVERIFY(click(QStringLiteral("stop")));
    js(QStringLiteral("__advance(2100)"));
    QCOMPARE(text(QStringLiteral("stop")), QStringLiteral("STOP"));
    QVERIFY(click(QStringLiteral("stop")));
    QCOMPARE(sent(), QStringList());
}

void PageScript_Test::nothingIsSentWhileRemoteGoIsOff()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(designRun(QJsonObject{ { "remote", false } }));
    for (const char *id : { "go", "back", "stop", "hold", "blind", "solo", "solonext" })
        QVERIFY2(!enabled(QLatin1String(id)), id);
    QVERIFY(!shown(QStringLiteral("rigrow")));
    QVERIFY(text(QStringLiteral("msg")).contains(QStringLiteral("GO from the phone is off")));
    // Not by the pad either.
    armPad();
    QVERIFY(shown(QStringLiteral("armed")));
    pad(QJsonObject{ { "lt", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "a", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "ls", 1 } });
    pad(QJsonObject());
    pad(QJsonObject{ { "rt", 1 } });
    pad(QJsonObject());
    armPad();
    QCOMPARE(sent(), QStringList());

    // Turned on: the message goes, the buttons work.
    runState(designRun());
    QCOMPARE(text(QStringLiteral("msg")), QString());
    QVERIFY(enabled(QStringLiteral("go")));
}

void PageScript_Test::thePinIsAskedAndKeptForTheSession()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(designRun(QJsonObject{ { "pin", true } }));
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').className")).toString(), QStringLiteral("show"));
    QVERIFY(!enabled(QStringLiteral("go")));
    QVERIFY(!enabled(QStringLiteral("blind")));
    js(QStringLiteral("document.getElementById('pin').value='1111'"));
    QVERIFY(click(QStringLiteral("pinok")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|pin|1111") });
    hear(QStringLiteral("RUN|pin|bad"));
    QCOMPARE(text(QStringLiteral("pinerr")), QStringLiteral("Wrong PIN."));
    QVERIFY(js(QStringLiteral("sessionStorage.getItem('pin')")).isNull());

    // Enter in the box is the same as Unlock.
    js(QStringLiteral("document.getElementById('pin').value='2222'"));
    js(QStringLiteral("document.getElementById('pin').onkeydown({key:'Enter'})"));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|pin|2222") });
    hear(QStringLiteral("RUN|pin|ok"));
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').className")).toString(), QString());
    QCOMPARE(js(QStringLiteral("sessionStorage.getItem('pin')")).toString(), QStringLiteral("2222"));
    QVERIFY(enabled(QStringLiteral("go")));
    QVERIFY(enabled(QStringLiteral("blind")));

    // The console forgot it (restarted): the page asks again.
    hear(QStringLiteral("RUN|ack|go|needpin"));
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').className")).toString(), QStringLiteral("show"));
    hear(QStringLiteral("RUN|pin|locked"));
    QVERIFY(text(QStringLiteral("pinerr")).contains(QStringLiteral("Too many tries")));
}

void PageScript_Test::everyPadWordNeedsTheArmAndItsTrigger()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(designRun());

    // The map is the console's (WebAccessRun::padMap()): every word in it.
    const QJsonObject map = WebAccessRun::padMap();
    for (const char *k : { "a", "b", "x", "y", "lb", "rb", "lt", "rt", "estop", "back", "dpad_left",
                           "dpad_right", "ls" })
        QVERIFY2(map.contains(QLatin1String(k)), k);
    const int armMs = map.value(QStringLiteral("lb")).toObject().value(QStringLiteral("hold")).toInt();
    QVERIFY(armMs > 0);
    const QJsonObject both{ { "lb", 1 }, { "rb", 1 } };

    // The arm is a latch on LB + RB held: one bumper, or a brush of both, is nothing.
    pad(QJsonObject{ { "lb", 1 } }, armMs + 200);
    pad(QJsonObject(), armMs + 200);
    QVERIFY(!shown(QStringLiteral("armed")));
    pad(both, armMs / 4);
    pad(QJsonObject(), armMs + 200);
    QVERIFY(!shown(QStringLiteral("armed")));
    // Both with a trigger held: nothing.
    pad(QJsonObject{ { "lt", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "lb", 1 }, { "rb", 1 } }, armMs + 200);
    pad(QJsonObject(), 50);
    QVERIFY(!shown(QStringLiteral("armed")));
    QVERIFY(sent().isEmpty());
    auto arm = [&](bool on) {
        pad(both, armMs + 200);
        pad(QJsonObject(), 50);
        QCOMPARE(shown(QStringLiteral("armed")), on);
    };

    int checked = 0;
    for (auto it = map.begin(); it != map.end(); ++it)
    {
        const QJsonObject a = it.value().toObject();
        const QString what = a.value(QStringLiteral("do")).toString();
        if (what == QLatin1String("arm") || what == QLatin1String("hold") || what == QLatin1String("alloff")
            || what == QLatin1String("hits"))       // the hit buttons: rtHeldPlaysTheButtonsHitOnThePage()
            continue;
        const QString word = QStringLiteral("QLC+RUN|")
            + (a.contains(QStringLiteral("cmd")) ? a.value(QStringLiteral("cmd")).toString() : what);
        // The safety (LT) for every word.
        const QString guard = a.value(QStringLiteral("guard")).toString();
        QCOMPARE(guard, QStringLiteral("lt"));
        auto fire = [&](const QString &held) {
            QJsonObject base;
            if (!held.isEmpty())
                base.insert(held, 1);
            QJsonObject both = base;
            both.insert(it.key(), 1);
            pad(base);
            pad(both);
            pad(base);
            pad(QJsonObject());
        };
        // Not armed, even with the safety: nothing.
        fire(guard);
        QVERIFY2(sent().isEmpty(), qPrintable(it.key()));
        arm(true);
        if (!guard.isEmpty())
        {
            // Armed, alone: nothing. RT is no safety (it is the hits'): not this word.
            fire(QString());
            QVERIFY2(sent().isEmpty(), qPrintable(it.key()));
            fire(QStringLiteral("rt"));
            QVERIFY2(!sent().contains(word), qPrintable(it.key()));
        }
        // Armed, with the safety held: the word, once
        // -- and still armed after.
        fire(guard);
        QCOMPARE(sent(), QStringList{ word });
        QVERIFY(shown(QStringLiteral("armed")));
        arm(false);
        ++checked;
    }
    QCOMPARE(checked, map.count() - 5);      // not the two bumpers, the safety, the hits' RT, the stop
    QVERIFY(js(QStringLiteral("__vibrations.length")).toInt() >= 1);     // the arm and a GO buzz

    // The four together: ALL OFF, once, armed or not; the arm drops and the page says so.
    arm(true);
    pad(QJsonObject{ { "lb", 1 }, { "rb", 1 }, { "lt", 1 } });
    QVERIFY(sent().isEmpty());
    pad(QJsonObject{ { "lb", 1 }, { "rb", 1 }, { "lt", 1 }, { "rt", 1 } }, armMs + 200);
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|alloff") });
    hear(QStringLiteral("RUN|ack|alloff|ok"));          // shown once the console has done it
    QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("EMERGENCY STOP"));
    pad(QJsonObject(), 50);
    pad(QJsonObject{ { "lt", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "a", 1 } });
    pad(QJsonObject());
    QVERIFY(sent().isEmpty());              // stopped is not armed
    arm(true);
    QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("ARMED: LT + A IS GO"));
    arm(false);

    // The labels in the controller test are the console's.
    pad(QJsonObject{ { "start", 1 } });
    pad(QJsonObject());
    QVERIFY(js(QStringLiteral("document.getElementById('qpadbtns').text()")).toString()
                .contains(map.value(QStringLiteral("ls")).toObject().value(QStringLiteral("label")).toString()));
}

void PageScript_Test::theControllerTestSendsNothing()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(liveRun());
    // Menu opens it (the page's button too).
    pad(QJsonObject{ { "start", 1 } });
    pad(QJsonObject());
    QCOMPARE(js(QStringLiteral("document.getElementById('qpadtest').className")).toString(), QStringLiteral("show"));
    QVERIFY(text(QStringLiteral("qpadid")).contains(QStringLiteral("28de")));
    // Everything lights its box; nothing goes to the console.
    pad(QJsonObject{ { "lb", 1 }, { "a", 1 } }, 100, QJsonArray{ 1, 0, 0, 0 });
    QCOMPARE(js(QStringLiteral("document.getElementById('qpadbtns').querySelectorAll('div')"
                               ".filter(function(d){return d.className==='qpb on'}).length")).toInt(), 2);
    pad(QJsonObject(), 50);
    QCOMPARE(sent(), QStringList());
    // A key the Deck's grips are bound to shows as the last key.
    js(QStringLiteral("__key('keydown','PageDown');__key('keyup','PageDown')"));
    QVERIFY(text(QStringLiteral("qpadkey")).contains(QStringLiteral("PageDown = RT")));
    // Menu again closes it; the page works again.
    pad(QJsonObject{ { "start", 1 } });
    pad(QJsonObject());
    QCOMPARE(js(QStringLiteral("document.getElementById('qpadtest').className")).toString(), QString());
    armPad();
    pad(QJsonObject{ { "lt", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "a", 1 } });
    pad(QJsonObject());
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|go") });
}

/* The pad rules on the page's own pad, the ways a pad on stage breaks
   them (as engine/test/padrunrules does the console's). */
void PageScript_Test::theStopsOwnBumpersDoNotArmThePage()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(liveRun());
    const int armMs = WebAccessRun::padMap().value(QStringLiteral("lb")).toObject().value(QStringLiteral("hold")).toInt();
    for (bool armedFirst : { false, true })
    {
        if (armedFirst)
            armPad();
        pad(QJsonObject{ { "lb", 1 }, { "rb", 1 }, { "lt", 1 }, { "rt", 1 } });
        QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|alloff") });
        hear(QStringLiteral("RUN|ack|alloff|ok"));
        // The triggers let go first, the bumpers still squeezed past the chord's time.
        pad(QJsonObject{ { "lb", 1 }, { "rb", 1 } }, armMs + 200);
        QVERIFY2(text(QStringLiteral("armed")) == QStringLiteral("EMERGENCY STOP"),
                 qPrintable(QString("the stop's own bumpers armed the page: %1").arg(text(QStringLiteral("armed")))));
        pad(QJsonObject(), 50);
    }
    armPad();
    QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("ARMED: LT + A IS GO"));
}

void PageScript_Test::aTriggerInTheChordSpendsItOnThePage()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(liveRun());
    const int armMs = WebAccessRun::padMap().value(QStringLiteral("lb")).toObject().value(QStringLiteral("hold")).toInt();
    pad(QJsonObject{ { "lb", 1 }, { "rb", 1 } }, armMs / 4);
    pad(QJsonObject{ { "lb", 1 }, { "rb", 1 }, { "lt", 1 } });
    pad(QJsonObject{ { "lb", 1 }, { "rb", 1 } }, armMs + 200);
    QVERIFY2(!shown(QStringLiteral("armed")), "armed after a trigger was pulled inside the chord");
    pad(QJsonObject(), 50);
    armPad();
    QVERIFY(shown(QStringLiteral("armed")));
}

void PageScript_Test::noHitOnTheWayToTheStopOnThePage()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(liveRun());
    armPad();
    // The triggers first on the way to the stop: LT, then RT, then the bumpers.
    pad(QJsonObject{ { "lt", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "rt", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "rt", 1 }, { "lb", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "rt", 1 }, { "lb", 1 }, { "rb", 1 } });
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|alloff") });
    pad(QJsonObject(), 50);
}

void PageScript_Test::rtHeldPlaysTheButtonsHitOnThePage()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    const QJsonArray hits{ QJsonObject{ { "id", 7 }, { "name", "Red" }, { "armed", true }, { "pad", "a" } },
                           QJsonObject{ { "id", 9 }, { "name", "Blue" }, { "armed", true }, { "pad", "dpad_up" } },
                           QJsonObject{ { "id", 11 }, { "name", "Fifth" }, { "armed", true } } };
    runState(liveRun(QJsonObject{ { "hits", hits } }));
    auto rtAnd = [&](const char *button) {
        pad(QJsonObject{ { "rt", 1 } });
        pad(QJsonObject{ { "rt", 1 }, { button, 1 } });
        pad(QJsonObject{ { "rt", 1 } });
        pad(QJsonObject());
        return sent();
    };
    // Not armed: nothing.
    QCOMPARE(rtAnd("a"), QStringList());
    armPad();
    // RT alone: nothing.
    pad(QJsonObject{ { "rt", 1 } });
    pad(QJsonObject());
    QCOMPARE(sent(), QStringList());
    // Each button its own hit; one with none plays nothing, never another.
    QCOMPARE(rtAnd("a"), QStringList{ QStringLiteral("QLC+RUN|hit|7") });
    QCOMPARE(rtAnd("dpad_up"), QStringList{ QStringLiteral("QLC+RUN|hit|9") });
    QCOMPARE(rtAnd("b"), QStringList());
    // Both triggers: neither the GO nor the hit.
    pad(QJsonObject{ { "lt", 1 }, { "rt", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "rt", 1 }, { "a", 1 } });
    pad(QJsonObject());
    QCOMPARE(sent(), QStringList());
    // LT and A is still GO.
    pad(QJsonObject{ { "lt", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "a", 1 } });
    pad(QJsonObject());
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|go") });
}

void PageScript_Test::theArmedHitIsNamedUnderTheBanner()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    const QString red = QString::fromUtf8("Hits \u25b8 hold RT: A H1 Red \u00b7 B H2 Blue");
    const QString redOn = QString::fromUtf8("Hits \u25b8 hold RT: A H1 Red (on) \u00b7 B H2 Blue");
    // Not armed: the console names a hit, the page says nothing of it.
    runState(liveRun(QJsonObject{ { "hit", red } }));
    QVERIFY(!shown(QStringLiteral("padhit")));
    // Armed: the banner as before, and the hit under it.
    armPad();
    QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("ARMED: LT + A IS GO"));
    QVERIFY(shown(QStringLiteral("padhit")));
    QCOMPARE(text(QStringLiteral("padhit")), red);
    // One plays: said.
    runState(liveRun(QJsonObject{ { "hit", redOn } }));
    QCOMPARE(text(QStringLiteral("padhit")), redOn);
    // The cue moved on to one with no hit: nothing, not "none".
    runState(liveRun());
    QVERIFY(!shown(QStringLiteral("padhit")));
    QCOMPARE(text(QStringLiteral("padhit")), QString());
    runState(liveRun(QJsonObject{ { "hit", red } }));
    QVERIFY(shown(QStringLiteral("padhit")));
    // Disarmed: gone; armed again: back.
    armPad();
    QVERIFY(!shown(QStringLiteral("padhit")));
    armPad();
    QCOMPARE(text(QStringLiteral("padhit")), red);
    // The emergency stop: EMERGENCY STOP, no hit under it.
    pad(QJsonObject{ { "lt", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "rt", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "rt", 1 }, { "lb", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "rt", 1 }, { "lb", 1 }, { "rb", 1 } });
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|alloff") });
    hear(QStringLiteral("RUN|ack|alloff|ok"));
    QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("EMERGENCY STOP"));
    QVERIFY(!shown(QStringLiteral("padhit")));
    pad(QJsonObject(), 50);
    // The controller gone: disarmed, and the hit with it.
    armPad();
    QVERIFY(shown(QStringLiteral("padhit")));
    js(QStringLiteral("__noPad();__advance(50)"));
    QVERIFY(!shown(QStringLiteral("armed")));
    QVERIFY(!shown(QStringLiteral("padhit")));
}

void PageScript_Test::theTestOpenedMidChordArmsNothing()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(liveRun());
    const int armMs = WebAccessRun::padMap().value(QStringLiteral("lb")).toObject().value(QStringLiteral("hold")).toInt();
    // LB + RB squeezed, and inside the chord's time Menu opens the test.
    pad(QJsonObject{ { "lb", 1 }, { "rb", 1 } }, armMs / 3);
    pad(QJsonObject{ { "lb", 1 }, { "rb", 1 }, { "start", 1 } });
    QCOMPARE(js(QStringLiteral("document.getElementById('qpadtest').className")).toString(), QStringLiteral("show"));
    pad(QJsonObject{ { "lb", 1 }, { "rb", 1 } }, armMs + 200);
    QVERIFY2(!shown(QStringLiteral("armed")), "the arm flipped while the Controller test was open");
    pad(QJsonObject(), 50);
    pad(QJsonObject{ { "start", 1 } });
    pad(QJsonObject(), 50);
    QCOMPARE(js(QStringLiteral("document.getElementById('qpadtest').className")).toString(), QString());
    QVERIFY2(!shown(QStringLiteral("armed")), "armed after the test closed, with no chord");
    QCOMPARE(sent(), QStringList());
}

void PageScript_Test::aPadGoneMidHoldDisarmsThePage()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(liveRun());
    armPad();
    pad(QJsonObject{ { "lt", 1 } });
    js(QStringLiteral("__noPad();__advance(50)"));
    QVERIFY(!shown(QStringLiteral("armed")));
    // Back, A alone (the safety's release never came): nothing.
    pad(QJsonObject{ { "a", 1 } });
    pad(QJsonObject());
    QCOMPARE(sent(), QStringList());
}

void PageScript_Test::acksSayWhyInPlainWords()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    runState(liveRun());
    const QList<QPair<QString, QString>> cases = {
        { QStringLiteral("RUN|ack|go|refused"), QStringLiteral("GO from the phone is off") },
        { QStringLiteral("RUN|ack|go|nothing"), QStringLiteral("Nothing to play.") },
        { QStringLiteral("RUN|ack|hit|design"), QStringLiteral("Hits fire in Operate") },
        { QStringLiteral("RUN|ack|blind|operate"), QStringLiteral("Blind and Solo are for Design") },
        { QStringLiteral("RUN|ack|solo|operate"), QStringLiteral("Blind and Solo are for Design") },
        { QStringLiteral("RUN|ack|solo|nothing"), QStringLiteral("Solo needs a cue playing in the Show Tree preview") },
    };
    for (const auto &c : cases)
    {
        hear(c.first);
        QVERIFY2(text(QStringLiteral("msg")).contains(c.second), qPrintable(c.first + " -> " + text("msg")));
    }
    hear(QStringLiteral("RUN|ack|go|ok"));
    QCOMPARE(text(QStringLiteral("msg")), QString());
}

void PageScript_Test::teachingShowsWhatItHolds()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    runState(liveRun());
    QVERIFY(!shown(QStringLiteral("teach")));
    QCOMPARE(text(QStringLiteral("held")), QString());

    // A Teaching show with the instructor's defaults: everything held, said.
    runState(liveRun(QJsonObject{ { "teaching", true },
                                  { "held", QJsonObject{ { "output", true }, { "showControl", "Teaching" },
                                                         { "last", "" } } } }));
    QVERIFY(shown(QStringLiteral("teach")));
    QVERIFY(text(QStringLiteral("held")).contains(QStringLiteral("real output held")));
    QVERIFY(text(QStringLiteral("held")).contains(QStringLiteral("show control out held (Teaching)")));
    // A GO's trigger held: the console's own words for it.
    runState(liveRun(QJsonObject{ { "teaching", true },
                                  { "held", QJsonObject{ { "output", true }, { "showControl", "Teaching" },
                                                         { "last", "held: Teaching (cue 2 not sent)" } } } }));
    QVERIFY(text(QStringLiteral("held")).contains(QStringLiteral("cue 2 not sent")));
    // Output let through by the instructor: only the show control line.
    runState(liveRun(QJsonObject{ { "teaching", true },
                                  { "held", QJsonObject{ { "output", false }, { "showControl", "" }, { "last", "" } } } }));
    QCOMPARE(text(QStringLiteral("held")), QStringLiteral("Teaching"));
    // The page itself never changes what Teaching holds: GO stays a GO.
    QVERIFY(click(QStringLiteral("go")));
    QCOMPARE(sent().last(), QStringLiteral("QLC+RUN|go"));
}

void PageScript_Test::blindAndSoloFollowTheState()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    // Operate: the console's Blind is a view of its screens, Solo the tree's:
    // neither is offered.
    runState(liveRun());
    QVERIFY(!shown(QStringLiteral("rigrow")));
    QVERIFY(!shown(QStringLiteral("blindchip")));

    // Design, nothing in the preview: Blind yes, Solo greyed.
    runState(designRun(QJsonObject{ { "preview", QJsonValue() } }));
    QVERIFY(shown(QStringLiteral("rigrow")));
    QVERIFY(enabled(QStringLiteral("blind")));
    QVERIFY(!enabled(QStringLiteral("solo")));
    QVERIFY(!enabled(QStringLiteral("solonext")));
    QVERIFY(js(QStringLiteral("document.getElementById('solo').title")).toString().contains(QStringLiteral("preview")));

    // Blind on, USTs soloed: both lit, the chip in the header, the layer named.
    QJsonObject pv = designRun().value(QStringLiteral("preview")).toObject();
    pv[QStringLiteral("solo")] = 7;
    runState(designRun(QJsonObject{ { "blind", true }, { "preview", pv } }));
    QCOMPARE(js(QStringLiteral("document.getElementById('blind').className")).toString(), QStringLiteral("on"));
    QCOMPARE(text(QStringLiteral("blind")), QStringLiteral("BLIND ON"));
    QVERIFY(shown(QStringLiteral("blindchip")));
    QCOMPARE(js(QStringLiteral("document.getElementById('solo').className")).toString(), QStringLiteral("on"));
    QCOMPARE(text(QStringLiteral("solo")), QStringLiteral("SOLO: USTs"));
    QVERIFY(enabled(QStringLiteral("soloprev")));

    // Solo off: the whole cue again.
    pv[QStringLiteral("solo")] = -1;
    runState(designRun(QJsonObject{ { "preview", pv } }));
    QCOMPARE(text(QStringLiteral("solo")), QStringLiteral("SOLO"));
    QCOMPARE(js(QStringLiteral("document.getElementById('solo').className")).toString(), QString());

    // Blind and Solo need no cue list (a look being built).
    runState(designRun(QJsonObject{ { "hasList", false } }));
    QVERIFY(!enabled(QStringLiteral("go")));
    QVERIFY(enabled(QStringLiteral("blind")));
    QVERIFY(enabled(QStringLiteral("solo")));
}

void PageScript_Test::blindAndSoloButtonsSendTheirWords()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(designRun());
    QVERIFY(click(QStringLiteral("blind")));
    QVERIFY(click(QStringLiteral("solo")));
    QVERIFY(click(QStringLiteral("solonext")));
    QVERIFY(click(QStringLiteral("soloprev")));
    QCOMPARE(sent(), (QStringList{ QStringLiteral("QLC+RUN|blind|toggle"), QStringLiteral("QLC+RUN|solo|toggle"),
                                   QStringLiteral("QLC+RUN|solo|next"), QStringLiteral("QLC+RUN|solo|prev") }));
    // The D-pad walks the layers (armed, LT held), as the buttons do.
    armPad();
    pad(QJsonObject{ { "lt", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "dpad_right", 1 } });
    pad(QJsonObject{ { "lt", 1 } });
    pad(QJsonObject{ { "lt", 1 }, { "dpad_right", 1 } });
    pad(QJsonObject());
    QCOMPARE(sent(), (QStringList{ QStringLiteral("QLC+RUN|solo|next"), QStringLiteral("QLC+RUN|solo|next") }));
}

void PageScript_Test::theWalkNoteSendsItsWords()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    const QJsonObject walking{ { "walk", QJsonObject{ { "id", 12 }, { "num", "2" }, { "name", "Verse" } } } };
    // Not walking: no note box.
    runState(liveRun());
    QVERIFY(!shown(QStringLiteral("walk")));

    // Walking, but the show has no PIN: the box says to set one, and sends nothing.
    runState(liveRun(walking));
    QVERIFY(shown(QStringLiteral("walk")));
    QCOMPARE(text(QStringLiteral("walkcue")), QStringLiteral("Walking cue 2 Verse"));
    QVERIFY(text(QStringLiteral("notehint")).startsWith(QStringLiteral("Set a show PIN")));
    QVERIFY(!enabled(QStringLiteral("notesend")));
    QVERIFY(!enabled(QStringLiteral("note")));

    // A PIN: asked, given, then the box sends -- with GO from the phone off.
    runState(liveRun(merged(walking, QJsonObject{ { "pin", true }, { "remote", false } })));
    QVERIFY(!enabled(QStringLiteral("notesend")));
    QVERIFY(text(QStringLiteral("notehint")).contains(QStringLiteral("PIN")));
    js(QStringLiteral("document.getElementById('pin').value='4321'"));
    QVERIFY(click(QStringLiteral("pinok")));
    sent();
    hear(QStringLiteral("RUN|pin|ok"));
    QVERIFY(enabled(QStringLiteral("notesend")));
    QVERIFY(!enabled(QStringLiteral("go")));
    QCOMPARE(text(QStringLiteral("notehint")), QString());

    // The note goes as typed, with the cue the page showed.
    js(QStringLiteral("document.getElementById('note').value='  Fronts | too hot '"));
    QVERIFY(click(QStringLiteral("notesend")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|note|12|Fronts | too hot") });
    // One at a time: nothing more until the console answers.
    QVERIFY(!enabled(QStringLiteral("notesend")));
    hear(QStringLiteral("RUN|ack|note|ok"));
    QCOMPARE(js(QStringLiteral("document.getElementById('note').value")).toString(), QString());
    QVERIFY2(text(QStringLiteral("msg")).contains(QStringLiteral("Note kept")), qPrintable(text(QStringLiteral("msg"))));
    QVERIFY(enabled(QStringLiteral("notesend")));

    // An empty box sends nothing.
    QVERIFY(click(QStringLiteral("notesend")));
    QVERIFY(sent().isEmpty());
    // Return sends it too; each answer is said in words, the text kept.
    js(QStringLiteral("document.getElementById('note').value='Backs late'"));
    js(QStringLiteral("document.getElementById('note').onkeydown({key:'Enter'})"));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|note|12|Backs late") });
    hear(QStringLiteral("RUN|ack|note|toosoon"));
    QVERIFY(text(QStringLiteral("msg")).contains(QStringLiteral("one note a second")));
    QCOMPARE(js(QStringLiteral("document.getElementById('note').value")).toString(), QStringLiteral("Backs late"));
    // The walk followed a GO: the page names the cue it is on now.
    runState(liveRun(merged(QJsonObject{ { "walk", QJsonObject{ { "id", 13 }, { "num", "3" }, { "name", "Chorus" } } } },
                            QJsonObject{ { "pin", true }, { "remote", false } })));
    QVERIFY(click(QStringLiteral("notesend")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|note|13|Backs late") });
    hear(QStringLiteral("RUN|ack|note|moved"));
    QVERIFY2(text(QStringLiteral("msg")).contains(QStringLiteral("The walk moved to cue 3: note not kept.")),
             qPrintable(text(QStringLiteral("msg"))));
    hear(QStringLiteral("RUN|ack|note|nopin"));
    QVERIFY(text(QStringLiteral("msg")).contains(QStringLiteral("set a show PIN")));
    hear(QStringLiteral("RUN|ack|note|nothing"));
    QVERIFY(text(QStringLiteral("msg")).contains(QStringLiteral("not walking")));

    // No answer at all: the button comes back, and the page says so.
    QVERIFY(click(QStringLiteral("notesend")));
    sent();
    js(QStringLiteral("__advance(3200)"));
    QVERIFY(enabled(QStringLiteral("notesend")));
    QVERIFY(text(QStringLiteral("msg")).contains(QStringLiteral("not confirmed")));

    // The walk over: the box goes.
    runState(liveRun(QJsonObject{ { "pin", true } }));
    QVERIFY(!shown(QStringLiteral("walk")));
}

void PageScript_Test::theConsolesOwnStateDrawsOnThePage()
{
    /* The real state, as WebAccessRun writes it, on the real page: the two
       sides agree on every name. */
    Doc *doc = new Doc(this);
    {
        ShowTreeController *st = doc->showTree();
        const quint32 prod = st->addProduction(QStringLiteral("Tonight"));
        const quint32 listId = st->addCueList(prod, QStringLiteral("Act One"), ShowTree::ListMode::NonTracking);
        st->addCue(listId, -1, QStringLiteral("Open"));
        st->addCue(listId, 0, QStringLiteral("Verse"));
        Chaser *list = qobject_cast<Chaser *>(doc->function(st->cueList(listId)->chaser));
        QVERIFY(list != nullptr);
        doc->showControl()->setMainCueList(list->id());
        doc->operateSettings()->setRemoteGo(true);
        doc->teachingSettings()->setEnabled(true);

        WebAccessRun run(doc);
        loadPage(WebAccessRun::html());
        js(QStringLiteral("__open()"));
        sent();
        runState(QJsonDocument::fromJson(run.stateJson()).object());
        QCOMPARE(text(QStringLiteral("where")), QStringLiteral("Tonight · Act One"));
        QCOMPARE(text(QStringLiteral("xname")), QStringLiteral("Open"));
        QVERIFY(enabled(QStringLiteral("go")));
        QVERIFY(shown(QStringLiteral("teach")));
        QVERIFY2(text(QStringLiteral("held")).contains(QStringLiteral("real output held")), qPrintable(text("held")));
        QVERIFY(text(QStringLiteral("held")).contains(QStringLiteral("show control out held (Teaching)")));

        // Blind from the page, as the console does it in Design: on the page next.
        QVERIFY(shown(QStringLiteral("rigrow")));
        QVERIFY(click(QStringLiteral("blind")));
        QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|blind|toggle") });
        QCOMPARE(run.blind(QStringLiteral("toggle"), false), WebAccessRun::Done);
        runState(QJsonDocument::fromJson(run.stateJson()).object());
        QVERIFY(shown(QStringLiteral("blindchip")));
        QCOMPARE(text(QStringLiteral("blind")), QStringLiteral("BLIND ON"));
        doc->inputOutputMap()->setOutputInhibited(false);

        // The pad map in the state is the one the page acts on.
        armPad();
        pad(QJsonObject{ { "lt", 1 } });
        pad(QJsonObject{ { "lt", 1 }, { "ls", 1 } });
        pad(QJsonObject());
        QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|blind|toggle") });
    }
    delete doc;
}

/*****************************************************************************
 * The focus remote
 *****************************************************************************/

void PageScript_Test::focusButtonsAndKeysPressTheirRoles()
{
    loadPage(WebAccessFocus::html());
    js(QStringLiteral("__open()"));
    sent();
    focusState(activeFocus());
    // The buttons carry the console's words; one with none is greyed.
    QCOMPARE(js(QStringLiteral("document.getElementById('keep').querySelector('small').textContent")).toString(),
             QStringLiteral("Keep"));
    QVERIFY(js(QStringLiteral("document.querySelectorAll('button[data-role]').filter(function(b){"
                              "return b.getAttribute('data-role')==='ls'})[0].disabled")).toBool());
    QVERIFY(click(QStringLiteral("keep")));
    // The pad: a press, once, however long it is held.
    pad(QJsonObject{ { "rb", 1 } }, 300);
    pad(QJsonObject());
    // The keys a Steam Input layout binds the back grips to.
    js(QStringLiteral("__key('keydown','PageDown');__key('keyup','PageDown');"
                      "__key('keydown','[');__key('keyup','[')"));
    QCOMPARE(sent(), (QStringList{ QStringLiteral("QLC+FOCUS|press|a"), QStringLiteral("QLC+FOCUS|press|rb"),
                                   QStringLiteral("QLC+FOCUS|press|rt"), QStringLiteral("QLC+FOCUS|press|lb") }));
    // A call and a light, by a tap on the list.
    focusState(activeFocus(QJsonObject{ { "calls", QJsonArray{ QJsonObject{ { "name", "Front" }, { "count", 2 }, { "done", 0 } },
                                                               QJsonObject{ { "name", "Backs" }, { "count", 2 }, { "done", 0 } } } },
                                        { "call", 0 } }));
    js(QStringLiteral("document.getElementById('calls').childNodes[1].onclick();"
                      "document.getElementById('fixtures').childNodes[1].onclick()"));
    QCOMPARE(sent(), (QStringList{ QStringLiteral("QLC+FOCUS|call|1"), QStringLiteral("QLC+FOCUS|fixture|2") }));
    // Menu is the controller test, never "leave focus".
    pad(QJsonObject{ { "start", 1 } });
    pad(QJsonObject());
    QCOMPARE(sent(), QStringList());
}

void PageScript_Test::aTriggerPressesPastHalfAndLetsGoUnderAThird()
{
    loadPage(WebAccessFocus::html());
    js(QStringLiteral("__open()"));
    focusState(activeFocus());
    sent();
    for (double v : { 0.6, 0.4, 0.2, 0.4, 0.6, 0.0 })
        pad(QJsonObject{ { "lt", v } }, 40);
    QCOMPARE(sent(), (QStringList{ QStringLiteral("QLC+FOCUS|press|lt"), QStringLiteral("QLC+FOCUS|press|lt") }));
}

void PageScript_Test::aStickSendsMovesAtMost40ASecond()
{
    loadPage(WebAccessFocus::html());
    js(QStringLiteral("__open()"));
    focusState(activeFocus());
    pad(QJsonObject(), 2500);      // the sticks' rest learned
    sent();
    // The left stick full right for a second: about 8 degrees of pan, coarse.
    pad(QJsonObject(), 1000, QJsonArray{ 1, 0, 0, 0 });
    const QStringList moves = nudges(sent());
    QVERIFY2(moves.count() >= 20 && moves.count() <= 41, qPrintable(QString::number(moves.count())));
    double pan = 0.0;
    for (const QString &m : moves)
    {
        pan += m.section(QLatin1Char('|'), 2, 2).toDouble();
        QCOMPARE(m.section(QLatin1Char('|'), 3, 3).toDouble(), 0.0);
    }
    QVERIFY2(pan > 7.5 && pan < 8.2, qPrintable(QString::number(pan)));
    // The right stick, up: fine, and tilt the other way round (up is minus).
    pad(QJsonObject(), 100);
    sent();
    pad(QJsonObject(), 1000, QJsonArray{ 0, 0, 0, -1 });
    double tilt = 0.0;
    for (const QString &m : nudges(sent()))
        tilt += m.section(QLatin1Char('|'), 3, 3).toDouble();
    QVERIFY2(tilt > 0.9 && tilt < 1.05, qPrintable(QString::number(tilt)));
    // Let go: nothing more.
    pad(QJsonObject(), 100);
    sent();
    pad(QJsonObject(), 500);
    QCOMPARE(nudges(sent()), QStringList());
}

void PageScript_Test::aStickInsideTheDeadZoneSendsNothing()
{
    loadPage(WebAccessFocus::html());
    js(QStringLiteral("__open()"));
    focusState(activeFocus());
    pad(QJsonObject(), 2500);
    sent();
    // A handheld's drift: 5% of the travel (the dead zone is 6% of a half).
    pad(QJsonObject(), 1000, QJsonArray{ 0.1, -0.1, 0.11, 0.05 });
    QCOMPARE(nudges(sent()), QStringList());
    // A pad that rests off centre does not walk the light once its first
    // two seconds have learned where it rests.
    cleanup();
    init();
    loadPage(WebAccessFocus::html());
    js(QStringLiteral("__open()"));
    focusState(activeFocus());
    pad(QJsonObject(), 2500, QJsonArray{ 0.25, 0, 0, 0 });
    sent();
    pad(QJsonObject(), 1000, QJsonArray{ 0.25, 0, 0, 0 });
    QCOMPARE(nudges(sent()), QStringList());
}

void PageScript_Test::theDpadRepeatsWhileHeld()
{
    loadPage(WebAccessFocus::html());
    js(QStringLiteral("__open()"));
    focusState(activeFocus());
    sent();
    // One press, then after 400 ms one every 80 ms.
    pad(QJsonObject{ { "dpad_up", 1 } }, 800);
    const QStringList held = sent();
    QVERIFY2(held.count() >= 5 && held.count() <= 8, qPrintable(held.join(QLatin1Char(' '))));
    for (const QString &w : held)
        QCOMPARE(w, QStringLiteral("QLC+FOCUS|press|dpad_up"));
    // Let go: a repeat already due may land with the release, then none.
    pad(QJsonObject(), 20);
    QVERIFY(sent().count() <= 1);
    pad(QJsonObject(), 500);
    QCOMPARE(sent(), QStringList());
}

void PageScript_Test::arrowKeysNudgeAndTypingDoesNot()
{
    loadPage(WebAccessFocus::html());
    js(QStringLiteral("__open()"));
    focusState(activeFocus());
    sent();
    js(QStringLiteral("__key('keydown','ArrowLeft');__key('keydown','ArrowUp',true)"));
    QCOMPARE(sent(), (QStringList{ QStringLiteral("QLC+FOCUS|nudge|-0.100|0.000"),
                                   QStringLiteral("QLC+FOCUS|nudge|0.000|1.000") }));
    // The step button: 0.1, 1, 0.01...
    QVERIFY(click(QStringLiteral("stepbtn")));
    QCOMPARE(text(QStringLiteral("stepbtn")), QStringLiteral("1°"));
    js(QStringLiteral("__key('keydown','ArrowRight')"));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+FOCUS|nudge|1.000|0.000") });
    // Typing the PIN is typing, not a control.
    js(QStringLiteral("__key('keydown','Enter',false,{tagName:'INPUT'})"));
    QCOMPARE(sent(), QStringList());
    // Remote control off: nothing at all.
    focusState(activeFocus(QJsonObject{ { "remote", false } }));
    js(QStringLiteral("__key('keydown','ArrowLeft');__key('keydown','Enter');__key('keyup','Enter')"));
    QCOMPARE(sent(), QStringList());
    QVERIFY(text(QStringLiteral("msg")).contains(QStringLiteral("Remote control is off")));
}

void PageScript_Test::focusShowsBlindAndTeaching()
{
    loadPage(WebAccessFocus::html());
    js(QStringLiteral("__open()"));
    focusState(activeFocus());
    QVERIFY(!shown(QStringLiteral("blindchip")));
    QVERIFY(!shown(QStringLiteral("teach")));
    QCOMPARE(text(QStringLiteral("held")), QString());
    focusState(activeFocus(QJsonObject{ { "blind", true }, { "teaching", true },
                                        { "held", QJsonObject{ { "output", true } } } }));
    QVERIFY(shown(QStringLiteral("blindchip")));
    QVERIFY(shown(QStringLiteral("teach")));
    QVERIFY(text(QStringLiteral("held")).contains(QStringLiteral("rig is muted")));
    QVERIFY(text(QStringLiteral("held")).contains(QStringLiteral("Teaching holds real output")));
}

/* Board Q323: ALL OFF and STOP skip the show's PIN. The page is locked
   (the PIN screen up, GO greyed) and still stops: STOP on the PIN screen
   and on the page, the pad's four together. Before, STOP was greyed and the
   PIN screen had no STOP. */
void PageScript_Test::aLockedPageStillStops()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    runState(liveRun(QJsonObject{ { "pin", true } }));
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').className")).toString(), QStringLiteral("show"));
    QVERIFY(!enabled(QStringLiteral("go")));
    QVERIFY(!enabled(QStringLiteral("back")));
    QVERIFY(enabled(QStringLiteral("stop")));
    QVERIFY(enabled(QStringLiteral("lockstop")));
    QVERIFY(text(QStringLiteral("lockwhy")).contains(QStringLiteral("STOP")));
    // Two taps on the PIN screen's STOP: the list's stop, no PIN sent.
    QVERIFY(click(QStringLiteral("lockstop")));
    QCOMPARE(sent(), QStringList());
    QCOMPARE(text(QStringLiteral("lockstop")), QStringLiteral("TAP AGAIN TO STOP"));
    QVERIFY(click(QStringLiteral("lockstop")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|stop") });
    // The pad's emergency stop goes too, and nothing asks for the PIN.
    pad(QJsonObject{ { "lb", 1 }, { "rb", 1 }, { "lt", 1 }, { "rt", 1 } });
    QVERIFY(sent().contains(QStringLiteral("QLC+RUN|alloff")));
    QCOMPARE(text(QStringLiteral("msg")), QString());
    pad(QJsonObject(), 50);
    // No list: nothing to stop, so STOP is greyed there as here.
    runState(liveRun(QJsonObject{ { "pin", true }, { "hasList", false } }));
    QVERIFY(!enabled(QStringLiteral("lockstop")));
}

void PageScript_Test::noStopIsShownThatWasNotSent()
{
    /* The show's PIN not given yet: the page's pad may not send the
       emergency stop, and the server would refuse it anyway. The page
       turned its banner red and read EMERGENCY STOP all the same
       (eval/0412): the person holding the pad was told the show stopped
       when no ALL OFF went. Now it says the stop was NOT sent, and why:
       "enter the PIN" (board Q256), with remote GO on or off. */
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    sent();
    const QJsonObject four{ { "lb", 1 }, { "rb", 1 }, { "lt", 1 }, { "rt", 1 } };
    // A console from before Q323 still asks the PIN for the stop: the page
    // follows what the console says.
    const QJsonObject older{ { "pin", true }, { "stopNeedsPin", true } };
    const QList<QJsonObject> states = { liveRun(older),
                                        liveRun(merged(older, QJsonObject{ { "remote", false } })) };
    for (const QJsonObject &state : states)
    {
        runState(state);
        pad(four);
        const QStringList words = sent();
        const bool claimsStop = shown(QStringLiteral("armed"))
                                && text(QStringLiteral("armed")) == QStringLiteral("EMERGENCY STOP");
        QVERIFY2(!claimsStop || words.contains(QStringLiteral("QLC+RUN|alloff")),
                 "the page says EMERGENCY STOP and sent no ALL OFF (PIN not given)");
        QVERIFY(!words.contains(QStringLiteral("QLC+RUN|alloff")));
        // Said plainly: not sent, and why; the PIN asked for.
        QVERIFY(shown(QStringLiteral("armed")));
        QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("STOP NOT SENT"));
        QCOMPARE(text(QStringLiteral("msg")), QStringLiteral("Stop not sent: enter the PIN"));
        QVERIFY(shown(QStringLiteral("lock")));
        pad(QJsonObject(), 50);
    }

    /* Remote GO off, no PIN set: the stop goes (Q256), SENDING STOP until
       the console answers, then EMERGENCY STOP -- while GO stays off. */
    runState(liveRun(QJsonObject{ { "remote", false } }));
    QVERIFY(!enabled(QStringLiteral("go")));
    pad(four);
    QVERIFY(sent().contains(QStringLiteral("QLC+RUN|alloff")));
    QCOMPARE(text(QStringLiteral("armed")), QString::fromUtf8("SENDING STOP\u2026"));
    hear(QStringLiteral("RUN|ack|alloff|ok"));
    QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("EMERGENCY STOP"));
    pad(QJsonObject(), 50);

    // Allowed (remote GO on, no PIN): the stop goes; SENDING STOP until the
    // console says it is done, and only then EMERGENCY STOP.
    runState(liveRun());
    pad(four);
    QVERIFY(sent().contains(QStringLiteral("QLC+RUN|alloff")));
    QCOMPARE(text(QStringLiteral("armed")), QString::fromUtf8("SENDING STOP\u2026"));
    hear(QStringLiteral("RUN|ack|alloff|ok"));
    QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("EMERGENCY STOP"));
    pad(QJsonObject(), 50);

    // Refused by the console (its rule said no after all): never red.
    pad(four);
    QVERIFY(sent().contains(QStringLiteral("QLC+RUN|alloff")));
    hear(QStringLiteral("RUN|ack|alloff|refused"));
    QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("STOP NOT SENT"));
    QVERIFY(text(QStringLiteral("msg")).contains(QStringLiteral("GO from the phone is off")));
    pad(QJsonObject(), 50);

    // No answer at all: not confirmed, said so, after a few seconds.
    pad(four);
    QVERIFY(sent().contains(QStringLiteral("QLC+RUN|alloff")));
    pad(four, 3500);
    QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("STOP NOT CONFIRMED"));
    pad(QJsonObject(), 50);

    // The connection drops while it is on its way: not confirmed.
    pad(four);
    QVERIFY(sent().contains(QStringLiteral("QLC+RUN|alloff")));
    js(QStringLiteral("__ws().close()"));
    QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("STOP NOT CONFIRMED"));
    QVERIFY(text(QStringLiteral("msg")).contains(QStringLiteral("connection")));
    pad(QJsonObject(), 50);

    // A stray answer, nothing being sent: nothing shown changes.
    hear(QStringLiteral("RUN|ack|alloff|ok"));
    QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("STOP NOT CONFIRMED"));

    // A closed socket: nothing can go, and the page says so.
    pad(four);
    QCOMPARE(text(QStringLiteral("armed")), QStringLiteral("STOP NOT SENT"));
    QVERIFY(text(QStringLiteral("msg")).contains(QStringLiteral("lost the console")));
    pad(QJsonObject(), 50);
}

/*****************************************************************************
 * The spotter's phone
 *****************************************************************************/

namespace
{
/** The spotter page's state as the console sends it: SL pyro picked, the
 *  CO2 jet on standby. */
QJsonObject spotterState(const QJsonObject &extra = QJsonObject())
{
    return merged(QJsonObject{
        { "api", 1 }, { "mode", "LIVE" }, { "beat", 250 }, { "lease", 1000 }, { "pin", false },
        { "spotters", QJsonArray{ "SL pyro", "SR pyro" } }, { "spotter", "SL pyro" }, { "known", true },
        { "held", false }, { "mine", false }, { "elsewhere", false }, { "release", false },
        { "call", "STANDBY" }, { "say", "Standby CO2 jet — press and hold" },
        { "hazards", QJsonArray{ QJsonObject{ { "id", 3 }, { "name", "CO2 jet" }, { "state", "STANDBY" },
                                              { "cues", QJsonArray{ QJsonObject{ { "num", "12" },
                                                                                 { "name", "Blast" } } } } } } },
    }, extra);
}
}

void PageScript_Test::theCrewPageSaysItIsInPlace()
{
    loadPage(WebAccessCrew::html(), 1);
    js(QStringLiteral("__open()"));
    const QString askClass = QStringLiteral("document.getElementById('ask').className");
    QJsonObject state{ { "known", true }, { "beat", 250 }, { "mode", "LIVE" }, { "station", "House" }, { "call", "" },
                       { "upcoming", QJsonArray() } };
    hear(QStringLiteral("CREW|state|") + jsonText(state));
    QCOMPARE(js(askClass).toString(), QString());
    // Asked.
    const int buzzes = js(QStringLiteral("__vibrations.length")).toInt();
    state["check"] = QJsonObject{ { "round", 3 }, { "in", false } };
    hear(QStringLiteral("CREW|state|") + jsonText(state));
    QCOMPARE(js(askClass).toString(), QStringLiteral("show"));
    QCOMPARE(text(QStringLiteral("askq")), QStringLiteral("House: are you ready?"));
    QCOMPARE(js(QStringLiteral("__vibrations.length")).toInt(), buzzes + 1);
    sent();
    QVERIFY(click(QStringLiteral("asky")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+CREW|place|3") });
    // The console took it: the question goes, the header says so.
    state["check"] = QJsonObject{ { "round", 3 }, { "in", true } };
    hear(QStringLiteral("CREW|state|") + jsonText(state));
    QCOMPARE(js(askClass).toString(), QString());
    // The stylesheet hides it: only a display of its own shows it on a real page.
    QCOMPARE(js(QStringLiteral("document.getElementById('in').style.display")).toString(), QStringLiteral("inline"));
    // Asked again, and a standby comes: the call is what shows, its button is only ever its own.
    state["check"] = QJsonObject{ { "round", 4 }, { "in", false } };
    hear(QStringLiteral("CREW|state|") + jsonText(state));
    QCOMPARE(js(askClass).toString(), QStringLiteral("show"));
    QVERIFY(!shown(QStringLiteral("in")));
    state["call"] = QStringLiteral("STANDBY");
    state["cue"] = QJsonObject{ { "id", 7 }, { "num", "2" }, { "name", "Verse" } };
    hear(QStringLiteral("CREW|state|") + jsonText(state));
    QCOMPARE(js(askClass).toString(), QString());
    sent();
    QVERIFY(click(QStringLiteral("ack")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+CREW|ack|7") });
    // No link: nobody is asked what cannot be answered.
    state["call"] = QString();
    hear(QStringLiteral("CREW|state|") + jsonText(state));
    QCOMPARE(js(askClass).toString(), QStringLiteral("show"));
    js(QStringLiteral("__advance(2000)"));
    QCOMPARE(js(askClass).toString(), QString());
}

void PageScript_Test::theSpotterPageSaysItIsInPlace()
{
    loadPage(WebAccessSpotter::html(), 1);
    js(QStringLiteral("__open()"));
    const QString askClass = QStringLiteral("document.getElementById('ask').className");
    const QJsonObject check{ { "round", 5 }, { "in", false } };
    // Never over a call.
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState(QJsonObject{ { "check", check } })));
    QCOMPARE(js(askClass).toString(), QString());
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState(QJsonObject{ { "check", check }, { "call", "" } })));
    QCOMPARE(js(askClass).toString(), QStringLiteral("show"));
    QCOMPARE(text(QStringLiteral("askq")), QStringLiteral("SL pyro: are you ready?"));
    // A laser's spotter always reads a word: asked under these, never while there is something to do.
    for (const char *still : { "SAFE", "ARMED", "WAITING", "LOCKED OUT" })
    {
        hear(QStringLiteral("SPOT|state|") + jsonText(spotterState(QJsonObject{ { "check", check }, { "call", still } })));
        QVERIFY2(js(askClass).toString() == QLatin1String("show"), still);
    }
    for (const char *busy : { "HOLD", "READY", "ON", "GO", "DRY RUN", "REFUSED", "CUT" })
    {
        hear(QStringLiteral("SPOT|state|") + jsonText(spotterState(QJsonObject{ { "check", check }, { "call", busy } })));
        QVERIFY2(js(askClass).toString().isEmpty(), busy);
    }
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState(QJsonObject{ { "check", check }, { "call", "" } })));
    // Its answer is that alone: no hold, no arm.
    sent();
    QVERIFY(click(QStringLiteral("asky")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+SPOT|place|5") });
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "check", QJsonObject{ { "round", 5 }, { "in", true } } }, { "call", "" } })));
    QCOMPARE(js(askClass).toString(), QString());
    // The stylesheet hides it: only a display of its own shows it on a real page.
    QCOMPARE(js(QStringLiteral("document.getElementById('in').style.display")).toString(), QStringLiteral("inline"));
}

/** A show with no PIN: the page says why nothing holds or arms, and KILL is in reach. */
void PageScript_Test::theSpotterPageOfAShowWithNoPin()
{
    loadPage(WebAccessSpotter::html(), 1);
    js(QStringLiteral("__open()"));
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "nopin", true }, { "pin", true }, { "kill", true }, { "arms", true } })));
    const auto off = [this](const char *id) {
        return js(QStringLiteral("!!document.getElementById('%1').disabled").arg(QLatin1String(id))).toBool();
    };
    QCOMPARE(text(QStringLiteral("hold")), QStringLiteral("NO PIN SET"));
    QCOMPARE(text(QStringLiteral("arm")), QStringLiteral("ARM \u2014 NO PIN SET"));
    QVERIFY(off("hold") && off("arm") && !off("kill"));
    QVERIFY2(text(QStringLiteral("hint")).contains(QStringLiteral("has no PIN, so no phone can hold or arm")),
             qPrintable(text(QStringLiteral("hint"))));
    // Nothing to type: the PIN is the console's to set first.
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').className")).toString(), QString());
}

void PageScript_Test::theSpotterPageHoldsOnlyWhileTouched()
{
    js(QStringLiteral("sessionStorage.setItem('spotter','SL pyro')"));
    loadPage(WebAccessSpotter::html(), 1);
    js(QStringLiteral("__open()"));
    QCOMPARE(sent(), QStringList({ QStringLiteral("QLC+SPOT|hello"), QStringLiteral("QLC+SPOT|pick|SL pyro") }));
    // Nothing to hold until the console says who this is.
    QVERIFY(!enabled(QStringLiteral("hold")));
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState()));
    QCOMPARE(text(QStringLiteral("who")), QStringLiteral("SL pyro"));
    QCOMPARE(text(QStringLiteral("word")), QStringLiteral("STANDBY"));
    QVERIFY(text(QStringLiteral("hz")).contains(QStringLiteral("Next: 12 Blast")));
    QVERIFY(enabled(QStringLiteral("hold")));
    // Dry or Live, said for as long as it is so (a console before it sends neither).
    QCOMPARE(text(QStringLiteral("real")), QString());
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState({ { "real", "FIRES FOR REAL: CO2 jet" } })));
    QCOMPARE(text(QStringLiteral("real")), QStringLiteral("FIRES FOR REAL: CO2 jet"));
    QCOMPARE(js(QStringLiteral("document.getElementById('real').className")).toString(), QStringLiteral("firing show"));
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState({ { "real", "" }, { "dry", "DRY RUN: CO2 jet. Nothing comes out." } })));
    QCOMPARE(js(QStringLiteral("document.getElementById('real').className")).toString(), QStringLiteral("firing"));
    QCOMPARE(text(QStringLiteral("dry")), QStringLiteral("DRY RUN: CO2 jet. Nothing comes out."));
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState()));
    // Not touched: every beat says up.
    js(QStringLiteral("__advance(260)"));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+SPOT|beat|0") });
    // A touch holds; the beats say down while the finger stays.
    QVERIFY(js(QStringLiteral("__fire('hold','pointerdown')")).toBool());
    QCOMPARE(sent(), QStringList({ QStringLiteral("QLC+SPOT|hold|1"), QStringLiteral("QLC+SPOT|beat|1") }));
    QCOMPARE(text(QStringLiteral("hold")), QStringLiteral("HOLDING"));
    js(QStringLiteral("__advance(500)"));
    QCOMPARE(sent(), QStringList({ QStringLiteral("QLC+SPOT|beat|1"), QStringLiteral("QLC+SPOT|beat|1") }));
    /* Nothing called -- too late for the cue that went, or it is over: a hold
       counts for nothing and spoils the next call, so the button says so. */
    for (const char *none : { "", "SAFE" })
    {
        hear(QStringLiteral("SPOT|state|") + jsonText(spotterState({ { "call", none }, { "say", "" }, { "held", true },
                                                                     { "mine", true } })));
        QCOMPARE(text(QStringLiteral("hold")), QStringLiteral("LET GO"));
        QCOMPARE(js(QStringLiteral("document.getElementById('hold').className")).toString(), QStringLiteral("late"));
        QCOMPARE(text(QStringLiteral("hint")),
                 QStringLiteral("Nothing is called now. Let go, and press again at the next call."));
        QVERIFY(enabled(QStringLiteral("hold")));      // still held: only a lift lets go
    }
    // Called and held: HOLDING, as before.
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState({ { "call", "READY" }, { "held", true }, { "mine", true } })));
    QCOMPARE(text(QStringLiteral("hold")), QStringLiteral("HOLDING"));
    QCOMPARE(text(QStringLiteral("hint")), QString());
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState()));
    sent();
    // A second touch event of the same press sends nothing more.
    js(QStringLiteral("__fire('hold','touchstart')"));
    QVERIFY(sent().isEmpty());
    // Lifted: up.
    js(QStringLiteral("__fire('hold','pointerup')"));
    QCOMPARE(sent(), QStringList({ QStringLiteral("QLC+SPOT|hold|0"), QStringLiteral("QLC+SPOT|beat|0") }));
    // The finger sliding off or the touch cancelled lets go too.
    for (const char *type : { "pointerleave", "pointercancel", "touchcancel" })
    {
        js(QStringLiteral("__fire('hold','pointerdown')"));
        sent();
        js(QStringLiteral("__fire('hold','%1')").arg(QLatin1String(type)));
        QVERIFY2(sent().contains(QStringLiteral("QLC+SPOT|hold|0")), type);
    }
    // Hidden (another app, the screen off): let go at once.
    js(QStringLiteral("__fire('hold','pointerdown')"));
    sent();
    js(QStringLiteral("__hide()"));
    QVERIFY(sent().contains(QStringLiteral("QLC+SPOT|hold|0")));
    js(QStringLiteral("document.hidden=false"));
    // The socket lost while holding: not holding, and it says so.
    js(QStringLiteral("__fire('hold','pointerdown')"));
    sent();
    js(QStringLiteral("__ws().close()"));
    QCOMPARE(text(QStringLiteral("hold")), QStringLiteral("NO LINK"));
    QVERIFY(!enabled(QStringLiteral("hold")));
    QCOMPARE(js(QStringLiteral("document.getElementById('nolink').className")).toString(), QStringLiteral("show"));
    QVERIFY(text(QStringLiteral("hint")).contains(QStringLiteral("not holding")));
    // Back: hello and its spotter again, and no hold until touched again.
    js(QStringLiteral("__advance(600)"));
    js(QStringLiteral("__open()"));
    const QStringList again = sent();
    QVERIFY(again.contains(QStringLiteral("QLC+SPOT|hello")));
    QVERIFY(!again.contains(QStringLiteral("QLC+SPOT|hold|1")));
    js(QStringLiteral("__advance(260)"));
    QVERIFY(sent().contains(QStringLiteral("QLC+SPOT|beat|0")));
}

void PageScript_Test::theSpotterPageFollowsTheConsole()
{
    js(QStringLiteral("sessionStorage.setItem('spotter','SL pyro')"));
    loadPage(WebAccessSpotter::html(), 1);
    js(QStringLiteral("__open()"));
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState()));
    js(QStringLiteral("__fire('hold','pointerdown')"));
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "held", true }, { "mine", true }, { "call", "GO" },
                                              { "say", "CO2 jet firing — keep holding; lift to cut it" } })));
    // Every screen says ACTIVE for a hazard that is on, never GO (a button's word).
    QCOMPARE(text(QStringLiteral("word")), QStringLiteral("ACTIVE"));
    sent();
    // The console let go (the lease ran out): the page sends its up, says why.
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "held", false }, { "mine", true }, { "release", true },
                                              { "call", "CUT" } })));
    QVERIFY(sent().contains(QStringLiteral("QLC+SPOT|hold|0")));
    QCOMPARE(text(QStringLiteral("hold")), QStringLiteral("HOLD"));
    QVERIFY(text(QStringLiteral("hint")).contains(QStringLiteral("lift your finger")));
    // A refused press (still to let go) sends its up at once.
    js(QStringLiteral("__fire('hold','pointerdown')"));
    sent();
    hear(QStringLiteral("SPOT|ack|release"));
    QVERIFY(sent().contains(QStringLiteral("QLC+SPOT|hold|0")));
    // Another phone holds this spotter: the button is off, a touch sends nothing.
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState(QJsonObject{ { "elsewhere", true } })));
    QVERIFY(!enabled(QStringLiteral("hold")));
    QCOMPARE(text(QStringLiteral("hold")), QStringLiteral("HELD ELSEWHERE"));
    QVERIFY(text(QStringLiteral("hint")).contains(QStringLiteral("another phone")));
    js(QStringLiteral("__fire('hold','pointerdown')"));
    QVERIFY(!sent().contains(QStringLiteral("QLC+SPOT|hold|1")));
    // Change: back to the list of spotters, the hold let go.
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState()));
    QVERIFY(click(QStringLiteral("change")));
    QVERIFY(sent().contains(QStringLiteral("QLC+SPOT|pick|")));
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState(QJsonObject{ { "known", false }, { "spotter", "" } })));
    QVERIFY(shown(QStringLiteral("pick")));
    QVERIFY(text(QStringLiteral("names")).contains(QStringLiteral("SR pyro")));
    /* The show's phones on: the console keeps the names back, so the page
       asks for the code and never says the show has no spotters. */
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState(QJsonObject{ { "known", false }, { "spotter", "" },
                                                                            { "phones", true }, { "spotters", QJsonArray() } })));
    QCOMPARE(text(QStringLiteral("names")), QString());
    QVERIFY(text(QStringLiteral("scan")).contains(QStringLiteral("Scan your QR code to pair this phone: the console shows "
                                                                 "one for each spotter (Settings ▸ Hazards).")));
    // With them off, none named is what it means.
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState(QJsonObject{ { "known", false }, { "spotter", "" },
                                                                            { "phones", false }, { "spotters", QJsonArray() } })));
    QVERIFY(text(QStringLiteral("names")).contains(QStringLiteral("No spotters in this show yet")));
}

void PageScript_Test::theSpotterPageArmsAndKills()
{
    js(QStringLiteral("sessionStorage.setItem('spotter','SL pyro')"));
    loadPage(WebAccessSpotter::html(), 1);
    js(QStringLiteral("__open()"));
    // Only Burst hazards: no ARM; KILL is always there.
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState(QJsonObject{ { "arms", false } })));
    QVERIFY(!shown(QStringLiteral("arm")));
    QVERIFY(shown(QStringLiteral("kill")));
    QVERIFY(enabled(QStringLiteral("kill")));
    // A Running hazard on their list, shared with the Board operator.
    const QJsonArray hazards{ QJsonObject{ { "id", 4 }, { "name", "Hazer" }, { "kind", "Running" }, { "state", "" },
                                           { "with", QJsonArray{ "Board operator" } }, { "cues", QJsonArray{} } } };
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "arms", true }, { "armed", false }, { "hazards", hazards } })));
    QVERIFY(shown(QStringLiteral("arm")));
    QCOMPARE(text(QStringLiteral("arm")), QStringLiteral("ARM"));
    QVERIFY(text(QStringLiteral("hz")).contains(QStringLiteral("Also needs: Board operator")));
    QVERIFY(text(QStringLiteral("hz")).contains(QStringLiteral("Running (arm)")));
    sent();
    QVERIFY(click(QStringLiteral("arm")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+SPOT|arm|1") });
    // Armed, in words; a tap disarms.
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "arms", true }, { "armed", true }, { "armMine", true },
                                              { "hazards", hazards } })));
    QCOMPARE(text(QStringLiteral("arm")), QStringLiteral("ARMED — TAP TO DISARM"));
    QVERIFY(click(QStringLiteral("arm")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+SPOT|arm|0") });
    // Nothing on their list to hold: the page is marked so, and HOLD is gone; ARM says what it saw.
    QCOMPARE(js(QStringLiteral("document.getElementById('main').className")).toString().simplified(), QString());
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "arms", true }, { "armed", false }, { "holds", false },
                                              { "seen", 7 }, { "hazards", hazards } })));
    QCOMPARE(js(QStringLiteral("document.getElementById('main').className")).toString().simplified(),
             QStringLiteral("nohold"));
    QVERIFY(click(QStringLiteral("arm")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+SPOT|arm|1|7") });
    // Must Hold: HOLD is offered, and asked for in words.
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "arms", true }, { "armed", true }, { "holds", true },
                                              { "call", "HOLD" }, { "hazards", hazards } })));
    QCOMPARE(js(QStringLiteral("document.getElementById('main').className")).toString(), QString());
    QCOMPARE(text(QStringLiteral("word")), QStringLiteral("PRESS HOLD"));
    QCOMPARE(js(QStringLiteral("document.getElementById('hold').className")).toString(), QStringLiteral("standby"));
    QVERIFY(enabled(QStringLiteral("hold")));
    // KILL: one tap, said on the page.
    QVERIFY(click(QStringLiteral("kill")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+SPOT|kill") });
    QVERIFY(text(QStringLiteral("hint")).contains(QStringLiteral("every hazard off")));
    // Armed on another phone: this one only says so.
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "arms", true }, { "armed", true }, { "armElsewhere", true },
                                              { "hazards", hazards } })));
    QVERIFY(!enabled(QStringLiteral("arm")));
    QCOMPARE(text(QStringLiteral("arm")), QStringLiteral("ARMED ELSEWHERE"));
    // Locked (the show's PIN not given): neither ARM nor KILL.
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "arms", true }, { "pin", true }, { "hazards", hazards } })));
    QVERIFY(!enabled(QStringLiteral("arm")));
    QVERIFY(!enabled(QStringLiteral("kill")));
    // No link: neither, said on the button.
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "arms", true }, { "hazards", hazards } })));
    js(QStringLiteral("__ws().close()"));
    QVERIFY(!enabled(QStringLiteral("arm")));
    QVERIFY(!enabled(QStringLiteral("kill")));
    QCOMPARE(text(QStringLiteral("arm")), QStringLiteral("ARM — NO LINK"));
    QVERIFY(!click(QStringLiteral("kill")));
}

void PageScript_Test::theSpotterPageKillsBeforeThePin()
{
    loadPage(WebAccessSpotter::html(), 1);
    js(QStringLiteral("__open()"));
    const QJsonArray hazards{ QJsonObject{ { "id", 4 }, { "name", "Hazer" }, { "kind", "Running" }, { "state", "" },
                                           { "cues", QJsonArray{} } } };
    // Paired, no PIN yet: KILL works, HOLD and ARM are locked and say so.
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "paired", true }, { "spotters", QJsonArray{} }, { "pin", true },
                                              { "kill", true }, { "arms", true }, { "hazards", hazards } })));
    QVERIFY(enabled(QStringLiteral("kill")));
    QVERIFY(!enabled(QStringLiteral("hold")));
    QCOMPARE(text(QStringLiteral("hold")), QStringLiteral("LOCKED"));
    QVERIFY(!enabled(QStringLiteral("arm")));
    QCOMPARE(text(QStringLiteral("arm")), QStringLiteral("ARM — LOCKED"));
    // Armed (on the console) while locked: the DISARM needs no PIN.
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "paired", true }, { "spotters", QJsonArray{} }, { "pin", true },
                                              { "kill", true }, { "arms", true }, { "armed", true },
                                              { "hazards", hazards } })));
    QVERIFY(enabled(QStringLiteral("arm")));
    QCOMPARE(text(QStringLiteral("arm")), QStringLiteral("ARMED — TAP TO DISARM"));
    sent();
    QVERIFY(click(QStringLiteral("arm")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+SPOT|arm|0") });
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "paired", true }, { "spotters", QJsonArray{} }, { "pin", true },
                                              { "kill", true }, { "arms", true }, { "hazards", hazards } })));
    QVERIFY(!enabled(QStringLiteral("arm")));
    // Shown as a block: the stylesheet hides #arm, so an empty style left it hidden on a real page.
    QCOMPARE(js(QStringLiteral("document.getElementById('arm').style.display")).toString(), QStringLiteral("block"));
    // The PIN in the page, not over it (KILL stays in reach), with its one line.
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').className")).toString(), QStringLiteral("inline"));
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').parentNode.id")).toString(),
             QStringLiteral("unlockslot"));
    QCOMPARE(text(QStringLiteral("lockmsg")), QStringLiteral("KILL works now. Type your PIN to hold or arm."));
    sent();
    QVERIFY(click(QStringLiteral("kill")));
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+SPOT|kill") });
    // Unlocked: the PIN row goes.
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "paired", true }, { "pin", false }, { "kill", true } })));
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').className")).toString(), QString());
    QVERIFY(enabled(QStringLiteral("hold")));
    // Not paired and no PIN ("kill" false): the PIN over the page, KILL off, as before.
    hear(QStringLiteral("SPOT|state|")
         + jsonText(spotterState(QJsonObject{ { "pin", true }, { "kill", false } })));
    QCOMPARE(js(QStringLiteral("document.getElementById('lock').className")).toString(), QStringLiteral("show"));
    QVERIFY(js(QStringLiteral("document.getElementById('lock').parentNode===document.body")).toBool());
    QVERIFY(!enabled(QStringLiteral("kill")));
    QVERIFY(!click(QStringLiteral("kill")));
}

/* Mid-show (the failure review, 2026-12-23): Wi-Fi gone without closing the
   socket left the page on NO LINK until somebody reloaded it, and a right PIN
   was forgotten when the console was locked by somebody else's tries. */
void PageScript_Test::aGoAfterAStalledLinkIsNotSent()
{
    loadPage(WebAccessRun::html());
    js(QStringLiteral("__open()"));
    hear(QStringLiteral("RUN|beat|1000"));
    hear(QStringLiteral("RUN|state|{\"remote\":true,\"hasList\":true,\"mode\":\"LIVE\",\"running\":true}"));
    sent();
    auto click = [this](const char *id) { js(QStringLiteral("document.getElementById('%1').onclick()").arg(QLatin1String(id))); };
    // Pressed on a live link: with the console's own clock.
    click("go");
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|at|1000|go") });
    js(QStringLiteral("__advance(500)"));
    hear(QStringLiteral("RUN|beat|1500"));
    click("back");
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|at|1500|back") });
    // Quiet for over two seconds, the socket still open: said, and nothing goes.
    for (int i = 0; i < 5; ++i)
        js(QStringLiteral("__advance(500)"));
    QVERIFY2(text(QStringLiteral("msg")).startsWith(QStringLiteral("NO LINK")), qPrintable(text(QStringLiteral("msg"))));
    QVERIFY(js(QStringLiteral("document.getElementById('go').disabled")).toBool());
    click("go");
    QCOMPARE(sent(), QStringList());
    // STOP is still tried: stopping late does no harm.
    click("stop");
    click("stop");
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|stop") });
    // Back: the words go and GO works.
    hear(QStringLiteral("RUN|beat|4100"));
    QCOMPARE(text(QStringLiteral("msg")), QString());
    click("go");
    QCOMPARE(sent(), QStringList{ QStringLiteral("QLC+RUN|at|4100|go") });
    hear(QStringLiteral("RUN|ack|go|late"));
    QVERIFY(text(QStringLiteral("msg")).startsWith(QStringLiteral("Too late")));
    // Four quiet seconds: a new link is made, by itself.
    js(QStringLiteral("window.__first=__ws()"));
    for (int i = 0; i < 12; ++i)
        js(QStringLiteral("__advance(500)"));
    QVERIFY(!js(QStringLiteral("window.__first===__ws()")).toBool());
}

void PageScript_Test::aDeadLinkIsTriedAgainAndARightPinIsKept_data()
{
    QTest::addColumn<int>("which");
    QTest::newRow("spotter") << 0;
    QTest::newRow("crew") << 1;
    QTest::newRow("calls") << 2;
}

void PageScript_Test::aDeadLinkIsTriedAgainAndARightPinIsKept()
{
    QFETCH(int, which);
    struct Page { QString html, hello, who, pin, pinKey, alive, locked, bad; };
    const Page pages[] = {
        { WebAccessSpotter::html(), "QLC+SPOT|hello", "QLC+SPOT|pair|show|1|tok", "QLC+SPOT|pin|4321", "pin",
          "SPOT|alive", "RUN|pin|locked", "RUN|pin|bad" },
        { WebAccessCrew::html(), "QLC+CREW|hello", "QLC+CREW|pair|show|1|tok", "QLC+CREW|pin|4321", "crewpin",
          "CREW|alive", "CREW|pin|locked", "CREW|pin|bad" },
        { WebAccessCalls::html(), "QLC+CREW|hello", "QLC+CREW|calls|show", "QLC+CREW|pin|4321", "crewpin",
          "CREW|alive", "CREW|pin|locked", "CREW|pin|bad" },
    };
    const Page &p = pages[which];
    js(QStringLiteral("sessionStorage.setItem('pair','show|1|tok');sessionStorage.setItem('crewpair','show|1|tok');"
                      "sessionStorage.setItem('callsshow','show');sessionStorage.setItem('%1','4321')").arg(p.pinKey));
    loadPage(p.html, 1);
    js(QStringLiteral("__open()"));
    auto greeting = [&]() {
        QStringList said = sent();
        said.removeAll(QStringLiteral("QLC+CREW|beat"));
        return said;
    };
    // Who it is before its PIN.
    QCOMPARE(greeting(), QStringList({ p.hello, p.who, p.pin }));
    hear(p.alive);
    // Two and a half quiet seconds: the same link still. Three and more: a new one, by itself.
    js(QStringLiteral("window.__first=__ws();__advance(2400)"));
    QVERIFY(js(QStringLiteral("window.__first===__ws()")).toBool());
    js(QStringLiteral("__advance(1000)"));
    js(QStringLiteral("__advance(1000)"));
    QVERIFY2(!js(QStringLiteral("window.__first===__ws()")).toBool(), qPrintable(p.hello));
    sent();
    js(QStringLiteral("__open()"));
    QCOMPARE(greeting(), QStringList({ p.hello, p.who, p.pin }));
    // Locked by too many tries: the PIN is kept, and sent again half a minute later.
    hear(p.locked);
    const QString kept = QStringLiteral("sessionStorage.getItem('%1')").arg(p.pinKey);
    QCOMPARE(js(kept).toString(), QStringLiteral("4321"));
    for (int i = 0; i < 31; ++i)
    {
        hear(p.alive);
        js(QStringLiteral("__advance(1000)"));
    }
    QVERIFY(sent().contains(p.pin));
    // A wrong one is forgotten.
    hear(p.bad);
    QVERIFY(js(QStringLiteral("!%1").arg(kept)).toBool());
    js(QStringLiteral("sessionStorage.removeItem('pair');sessionStorage.removeItem('crewpair');"
                      "sessionStorage.removeItem('callsshow')"));
}

void PageScript_Test::theSpotterPageSaysNoLinkInWords()
{
    js(QStringLiteral("sessionStorage.setItem('spotter','SL pyro')"));
    loadPage(WebAccessSpotter::html(), 1);
    js(QStringLiteral("__open()"));
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState()));
    auto noLink = [this]() {
        return js(QStringLiteral("document.getElementById('nolink').className")).toString() == QLatin1String("show");
    };
    QVERIFY(!noLink());
    QCOMPARE(text(QStringLiteral("hold")), QStringLiteral("HOLD"));
    // On standby the idle button is outlined in the call's colour.
    QCOMPARE(js(QStringLiteral("document.getElementById('hold').className")).toString(), QStringLiteral("standby"));
    // The console answers each beat: linked while it does.
    for (int i = 0; i < 8; ++i)
    {
        js(QStringLiteral("__advance(250)"));
        hear(QStringLiteral("SPOT|alive"));
    }
    QVERIFY(!noLink());
    // Holding, and the console goes quiet (socket still open): NO LINK, let go.
    js(QStringLiteral("__fire('hold','pointerdown')"));
    sent();
    js(QStringLiteral("__advance(1700)"));
    QVERIFY(noLink());
    QCOMPARE(text(QStringLiteral("nolink")), QStringLiteral("NO LINK — NOT HOLDING"));
    QCOMPARE(text(QStringLiteral("hold")), QStringLiteral("NO LINK"));
    QVERIFY(!enabled(QStringLiteral("hold")));
    QVERIFY(sent().contains(QStringLiteral("QLC+SPOT|hold|0")));
    // Nothing says the console is there: the dot is off, the call and the
    // cues are dimmed as the last known, the mode is what it was.
    QCOMPARE(js(QStringLiteral("document.getElementById('dot').className")).toString(), QString());
    QCOMPARE(js(QStringLiteral("document.getElementById('main').className")).toString(), QStringLiteral("stale"));
    QCOMPARE(text(QStringLiteral("stale")), QStringLiteral("LAST KNOWN (NO LINK)"));
    QCOMPARE(text(QStringLiteral("mode")), QStringLiteral("WAS LIVE"));
    QVERIFY(!js(QStringLiteral("document.getElementById('mode').className")).toString().contains(QStringLiteral("live")));
    // Word again: linked, and holding only after a new touch.
    hear(QStringLiteral("SPOT|alive"));
    js(QStringLiteral("__advance(260)"));
    QVERIFY(!noLink());
    QCOMPARE(text(QStringLiteral("hold")), QStringLiteral("HOLD"));
    QVERIFY(!sent().contains(QStringLiteral("QLC+SPOT|hold|1")));
    QCOMPARE(js(QStringLiteral("document.getElementById('dot').className")).toString(), QStringLiteral("on"));
    QCOMPARE(js(QStringLiteral("document.getElementById('main').className")).toString(), QString());
    QCOMPARE(text(QStringLiteral("mode")), QStringLiteral("LIVE"));
    // Change is refused while holding, and while the hazard fires.
    js(QStringLiteral("__fire('hold','pointerdown')"));
    sent();
    QVERIFY(!enabled(QStringLiteral("change")));
    js(QStringLiteral("document.getElementById('change').onclick()"));
    QVERIFY(!sent().contains(QStringLiteral("QLC+SPOT|pick|")));
    js(QStringLiteral("__fire('hold','pointerup')"));
    hear(QStringLiteral("SPOT|state|") + jsonText(spotterState(QJsonObject{ { "call", "GO" } })));
    QVERIFY(!enabled(QStringLiteral("change")));
}

QTEST_MAIN(PageScript_Test)
