/*
  Q Light Controller Plus
  tips.h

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

#ifndef TIPS_H
#define TIPS_H

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <functional>

#include "showlevel.h"
#include "qlcui_export.h"

class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * Tips (docs/design/TIPS.md, UX-85): one-line suggestions of a better way
 * to do what the person just did, shown once, in Design only, in the
 * footer's tip chip (TipChip).
 *
 * Every tip is a row of ONE table (rows()): its id, its sentence, the
 * levels it is for, and its Help topic. A feature never shows a tip
 * itself: it calls trigger(id) where the thing happens, and trigger()
 * alone decides, in this order (whyNot() says which check held it):
 *
 *  1. tips are on (this computer's View ▸ Tips / Settings ▸ Appearance ▸
 *     Tips, or a Teaching show's Tips for students), the tip is not
 *     turned off and not seen;
 *  2. the show is in Design: not Operate, no cue list running, no
 *     rehearsal;
 *  3. the show's level is one the tip is for;
 *  4. no tip shown in the last gapMs() (10 min), and the show has been
 *     open quietMs() (2 min);
 *  5. no dialog is open and no notice is up (the App's busy hook);
 *  6. not headless (offscreen / minimal), unless a test allows it.
 *
 * A held tip is dropped, not queued: its trigger fires again later.
 *
 * What is kept, on this computer (never in a show): tips/enabled,
 * tips/seen/<id>, tips/off/<id>. In a Teaching show "seen" is kept per
 * show file (tips/seenIn/<file key>/<id>), so a shared lab computer gives
 * each class's show its tips fresh. showAgain() clears them all, and the
 * "Never" answers of the one-time offers (offerKeys()).
 *
 * One for the process, as ShowLevel. GUI thread.
 */
class QLC_UI_EXPORT Tips final : public QObject
{
    Q_OBJECT

public:
    /** One tip. */
    struct Tip
    {
        QString id;          //!< stable: it names the tip's settings
        QString text;        //!< one sentence, at most maxLength() characters
        QList<ShowLevel::Level> levels;
        QString helpTopic;   //!< a page of the Help (and #anchor) Show Me opens by default
    };

    static Tips *instance();

    /** Every tip, in the order All Tips… lists them. */
    static QList<Tip> rows();
    /** The tip @p id, or one with an empty id. */
    static Tip row(const QString &id);
    /** The longest a tip's sentence may be. */
    static constexpr int maxLength() { return 90; }

    /* The tip ids, for the trigger sites. */
    static QString gamepadAims();
    static QString buildIntro();
    static QString undoDelete();
    static QString f1Help();
    static QString cueRightClick();
    static QString tabWindow();

    /*********************************************************************
     * This computer's choices
     *********************************************************************/
    /** Tips are on (this computer's switch; on unless turned off). */
    static bool enabled();
    void setEnabled(bool on);
    /** The tip will not show again (Don't Show This Tip, All Tips…). */
    static bool isOff(const QString &id);
    void setOff(const QString &id, bool off);
    /** The tip has been seen (Got It, or shown 10 s), in this show where
     *  seen is kept per show (a Teaching show). */
    bool isSeen(const QString &id) const;
    void setSeen(const QString &id);
    /** Show Tips Again: every tip seen or turned off comes back, and the
     *  offers answered "Never" ask again. Returns how many entries it
     *  cleared. */
    int showAgain();
    /** The settings Show Tips Again clears besides the tips' own: each a
     *  group (every key under it) or a single key. */
    static QStringList offerKeys();

    /*********************************************************************
     * The show
     *********************************************************************/
    /** The open show (App sets it as it makes the Doc). */
    void setDoc(Doc *doc);
    Doc *doc() const;
    /** A show was opened or started: the quiet start begins, and a
     *  Teaching show's seen list is found by @p fileName. */
    void showOpened(const QString &fileName = QString());
    /** A Teaching show with Tips for students: tips show even where this
     *  computer has them off. */
    bool forcedOn() const;
    /** Tips show in this show now (enabled() or forcedOn()). */
    bool active() const;

    /*********************************************************************
     * Showing one
     *********************************************************************/
    /** Something happened that tip @p id is about: show it, when every
     *  check passes (above). True when it is shown. */
    bool trigger(const QString &id);
    /** Why trigger(@p id) would not show it now, or empty when it would:
     *  "off", "seen", "tip off", "operate", "running", "rehearsal", "level",
     *  "gap", "quiet start", "busy", "headless", "unknown", "showing". */
    QString whyNot(const QString &id) const;
    /** May the tip on screen stay (still in Design, nothing running)? */
    bool mayStay() const;
    /** The tip on screen, or empty. */
    QString current() const { return m_current; }
    /** The chip put it away (Got It, ⋯, its time ran out, Operate). */
    void hidden(const QString &id);

    /** What Show Me does for @p id: set by the part of the UI that owns
     *  the thing (App); none set opens the tip's Help topic. */
    void setShowMe(const QString &id, const std::function<void()> &action);
    void showMe(const QString &id);

    /** App's busy check: true while a dialog or a notice is up. */
    void setBusyCheck(const std::function<bool()> &busy) { m_busy = busy; }

    /** The time between two tips, and the quiet start after a show opens. */
    static constexpr int gapMs() { return 10 * 60 * 1000; }
    static constexpr int quietMs() { return 2 * 60 * 1000; }

    /*********************************************************************
     * Tests
     *********************************************************************/
    /** A test may show tips headless, and may skip the gap and quiet start
     *  (both are measured from the real clock otherwise). */
    void setTestMode(bool allowHeadless, bool skipTiming);
    /** Forget the clock: no tip shown yet, the show opened long ago. */
    void resetTiming();

signals:
    /** Show tip @p id now (TipChip). */
    void tipShown(const QString &id);
    /** Put the tip on screen away (Operate, a run, a rehearsal). */
    void tipWithdrawn();
    /** enabled() or forcedOn() changed: View ▸ Tips follows. */
    void activeChanged(bool active);

private:
    Tips();
    QString seenKey(const QString &id) const;
    bool teachingShow() const;

    QPointer<Doc> m_doc;
    QString m_fileKey;
    QString m_current;
    QElapsedTimer m_lastShown;
    QElapsedTimer m_opened;
    bool m_allowHeadless = false;
    bool m_skipTiming = false;
    bool m_lastActive = true;    //!< active() when last said (activeChanged)
    std::function<bool()> m_busy;
    QHash<QString, std::function<void()>> m_showMe;
};

/** @} */

#endif
