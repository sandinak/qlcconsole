/*
  Q Light Controller Plus - qlcconsole
  webaccessrun.h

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

#ifndef WEBACCESSRUN_H
#define WEBACCESSRUN_H

#include <QByteArray>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

#include "gamepadrole.h"

class Doc;

/**
 * The phone / tablet Run page (docs/features/other-improvements.md, "Run
 * page"): the show's main cue list as a phone sees it -- production and
 * list, the cue on now and the next one, the song section -- and the
 * commands it sends, GO, Back, Stop, Sub GO, Sub Back.
 *
 * It keeps no state of its own: the state is read off ShowControl, the
 * Show Tree and the list's chaser, and every command goes through
 * ShowControl::run() with ShowControl::RouteWeb (docs/design/RUN_COMMANDS.md),
 * never by stepping the chaser. "Allow GO from the phone Run page" (Settings ▸ Crew & Phones) and the
 * show's PIN are checked here as well as in App::runCommand(), so the page
 * is just as safe without the App (a test, the engine alone).
 *
 * The websocket side (WebAccess) tells it how many Run pages are open; the
 * state is polled four times a second only then, and a change is announced
 * by stateChanged() as one JSON text.
 */
class WebAccessRun final : public QObject
{
    Q_OBJECT

public:
    explicit WebAccessRun(Doc *doc, QObject *parent = nullptr);

    /** The page itself: one self-contained HTML text (dark, phone first). */
    static QString html();

    /** The state now, as JSON text:
     *  {list, production, now:{num,name,sub}, next:{...}, subNext, section,
     *   running, paused, hasSub, mode, remote, pin, teaching,
     *   masters:[{id,name,level}] (percent; only when there are some),
     *   grand (percent), blackout, api (1), pad (padMap()), focus (a focus
     *   session runs on the console), status:[{level,text}] (Show Status),
     *   hits:[{id,name,on,armed,pad}] (only when the show has some; pad:
     *   its button with RT held, "a", "dpad_up": only when it has one now),
     *   hit: the pad's hit buttons now, "Hits ▸ hold RT: A H1 Ahhh"
     *   (PadRun::hitText(), the console pad's own words; only with some),
     *   walk:{id,num,name} (the cue the console's pad walks; only while
     *   it walks: the page offers a note on it, sent with that id)}.
     *  The list, the cues and standby are the list the console pad plays
     *  (PadRun::playedList(): the Run tab's pick, else the main one). */
    QByteArray stateJson() const;

    /** The pad's Run role as the page does it, by role key: {"lb":
     *  {"do":"arm","label":..}, "a": {"do":"go",..}, ...} (PadRun::actionFor()). */
    static QJsonObject padMap();

    /** GO from phones is on in Settings ▸ Crew & Phones. */
    bool remoteAllowed() const;
    /** The show has a PIN the page asks for once per session. */
    bool pinRequired() const;

    /** Does @a pin open the page for the session? Wrong tries are counted:
     *  after kMaxTries in a row, none is taken for kLockoutMs (any PIN,
     *  right or wrong), so a PIN can't be walked through from a phone. */
    enum PinResult { PinOk, PinBad, PinLocked };
    PinResult checkPin(const QString &pin);
    /** Too many wrong PINs just now: none is taken, right or wrong */
    bool pinLockedOut() const;

    /** The result of one command from a page. */
    /** NoPin: the show has no PIN, which a note needs; Moved: the walk is
     *  on another cue than the one the page showed; TooSoon: one note a
     *  second per page (WebAccess counts it). */
    enum Result { Done, NothingToDo, Refused, NeedPin, Unknown, WrongMode, NotInDesign,
                  NoPin, Moved, TooSoon };
    /** Carry out @a command ("go", "back", "stop", "subgo", "subback",
     *  "pause", "resume")
     *  through ShowControl::run() with RouteWeb. @a unlocked: this page
     *  gave the PIN (or the show has none). @a list empty: the list the
     *  console pad plays (PadRun::playedList(): the Run tab's pick, else
     *  the main one), so the page's pad and the console's play one list;
     *  a list named (OSC, Companion) is that list. */
    Result command(const QString &command, bool unlocked, const QString &cue = QString(),
                   const QString &list = QString());

    /** Fire hit @a hitId, or let it go when it runs, as a VC button does:
     *  only a hit that is armed at the narrowest armed place, or on one of
     *  the pad's hit buttons now, in Operate (else WrongMode /
     *  NothingToDo). No id: the H1 of the cue that is on. The page's pad
     *  sends the hit of the button pressed. Same rules as a command. */
    Result hit(quint32 hitId, bool unlocked);

    /** Blackout "on", "off" or "toggle". Same rules as a command. */
    Result blackout(const QString &what, bool unlocked);

    /** Grand Master to @a percent (0..100). Same rules as a command. */
    Result setGrand(int percent, bool unlocked);
    /** Move the Grand Master by @a delta percent, clamped to 0..100 (a dial
     *  turn: relative, so a burst of turns adds up). */
    Result nudgeGrand(int delta, bool unlocked);
    /** Move group master @a groupId by @a delta percent, clamped to 0..100. */
    Result nudgeMaster(quint32 groupId, int delta, bool unlocked);

    /** Put the cue @a direction (+1 next, -1 previous) of the standby cue
     *  on standby (a LOAD through ShowControl::run(), no GO): a dial that
     *  walks the cue list (the one the console pad plays). Same rules as a
     *  command. */
    Result standby(int direction, bool unlocked);

    /** Move group master @a groupId to @a percent (0..100), under the same
     *  rules as a command (remote GO on, the PIN given). A group without a
     *  master is NothingToDo. */
    Result setMaster(quint32 groupId, int percent, bool unlocked);

    /** Blind from the remote (Q229): "on", "off" or "toggle". The console's
     *  Blind in Design -- the rig muted, the screens live
     *  (InputOutputMap::setOutputInhibited(), what App::slotControlBlind()
     *  does in Design, so its button and footer follow). In Operate the
     *  console's Blind is a view of its own screens and never a mute: there
     *  it is NotInDesign. Same rules as a command. A Teaching show's flags
     *  apply as they do to the console's Blind (a GO in Blind is held when
     *  the instructor holds show control in Blind); none locks it. */
    Result blind(const QString &what, bool unlocked);

    /** Solo from the remote (Q229): only one layer of the cue the Show Tree
     *  previews plays, as the Show Tree page's Solo and the pad walk's do
     *  (ShowTreeController::setPreviewSolo()). @a what: "off", "toggle"
     *  (the first layer, or off), "next" / "prev" (wrapping; from none, the
     *  first / last) or a layer id. Design only, as the preview
     *  (NotInDesign); no cue previewing is NothingToDo. Same rules as a
     *  command. */
    Result solo(const QString &what, bool unlocked);

    /** A note on the cue the console's pad is walking (Walk the show,
     *  board Q192): the text typed on the page, or said into the phone
     *  keyboard's microphone, about cue @a cueId (the one the page
     *  showed). PadRun::addWalkNote() keeps it as an open note on the cue
     *  by "Phone" (one Show Tree step), cut to PadRun::walkNoteMax(), and
     *  says it on the pad. A note changes no output, so remote GO is not
     *  asked; the show's PIN is: none set, NoPin; not given, NeedPin. Not
     *  walking, or no text: NothingToDo; the walk on another cue: Moved. */
    Result walkNote(quint32 cueId, const QString &text, bool unlocked);
    /** One note a second from a page (WebAccess counts it per connection). */
    static const int kNoteGapMs = 1000;
    /** A GO from the page older than this when it arrives is not played */
    static constexpr int kLateMs = 2000;

    /** A layer Solo can pick: the previewed cue's top layers, as it bakes
     *  them (its own and the ones carried in). */
    struct SoloLayer
    {
        quint32 id;
        QString name;
    };
    /** The previewed cue's layers (empty: not Design, nothing previewing). */
    QList<SoloLayer> soloLayers() const;

    /** How many Run pages are open: the state is watched while there are some. */
    void setClients(int count);

    static const int kMaxTries = 5;
    static const int kLockoutMs = 30000;

signals:
    /** The state changed: its JSON text. */
    void stateChanged(const QByteArray &json);

private slots:
    void poll();

private:
    /** Remote GO on, then the PIN: Done, Refused or NeedPin. */
    Result gate(bool unlocked) const;
    /** The pad's button that fires hit @a hitId now (RT held), or None. */
    GamepadRole::Role padHitRole(quint32 hitId) const;

private:
    Doc *m_doc;
    QTimer m_timer;
    QByteArray m_last;
    int m_clients = 0;
    int m_failures = 0;
    QElapsedTimer m_lockout;
    bool m_locked = false;
    /** The last GO's show control out that a Teaching show held (cleared
     *  by the next one sent, or a change of the flags). */
    QString m_lastHeld;
};

#endif
