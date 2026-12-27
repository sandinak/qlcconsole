/*
  Q Light Controller Plus - qlcconsole
  showlevel.h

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

#ifndef SHOWLEVEL_H
#define SHOWLEVEL_H

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

#include "qlcui_export.h"

class QAction;
class QMenu;
class QWidget;

/** @addtogroup ui UI
 * @{
 */

/**
 * The open show's level (board Q249, docs/design/WORKSPACE_LEVELS.md):
 * Student, Standard or Advanced, beside the view in View ▸ Workspace. The
 * view picks the tabs; the level picks how much each one shows.
 *
 * Saved with the show as Level="student" on <Workspace>. Absent is Standard
 * (every show made before levels, and one saved through QLC+ 4), and
 * nothing is written at Standard, so an untouched show's file does not
 * change. A value this build does not know reads as Standard and is
 * written back as it was.
 *
 * In a Teaching show a raise past the saved level is for this session only
 * (the instructor's PIN unlocks it: App::requestLevel()), never saved: the
 * student copy always reopens at its own level.
 *
 * Classic QLC+ is stock QLC+'s surface: levels don't apply there, and the
 * show acts as Advanced (setClassic()).
 *
 * What a level hides is in ONE table, LevelRegistry (levelregistry.cpp):
 * a widget or action declares its key once, where it is made (bind()), and
 * apply() alone decides what shows. A hidden item is hidden, never
 * stopped, and always has a way to the level that shows it: a greyed
 * control says its level, a folded menu item leaves a "More at Standard…"
 * line, a hidden tab is named in the Window menu.
 *
 * One for the process, as ShowFeatures: App resets it with each show; a
 * part of the UI made without an App (a test) sees Standard.
 */
class QLC_UI_EXPORT ShowLevel final : public QObject
{
    Q_OBJECT

public:
    enum Level { Student = 0, Standard = 1, Advanced = 2 };
    /** How a key hides below its level (LevelRegistry's rows). */
    enum Treatment
    {
        Grey,   ///< stays where it is, greyed, its tooltip saying the level
        Fold,   ///< leaves its menu for the menu's one "More at …" line
        Tab     ///< the whole tab goes; the Window menu names it
    };

    static ShowLevel *instance();

    /** The level saved in the show. */
    Level level() const { return m_level; }
    /** The level the show is at now: the saved one, or this session's
     *  pick (a Teaching show's: a PIN unlock up, or any step down). */
    Level chosenLevel() const { return m_session >= 0 ? Level(m_session) : m_level; }
    /** What the window shows: chosenLevel(), or Advanced where levels don't
     *  apply (Classic QLC+). */
    Level effectiveLevel() const { return m_classic ? Advanced : chosenLevel(); }
    /** False in Classic QLC+. */
    bool applies() const { return !m_classic; }

    /** The saved level; clears a session pick. */
    void setLevel(Level level);
    /** A level for this session only, up or down (never saved). */
    void setSessionLevel(Level level);
    bool hasSessionLevel() const { return m_session >= 0; }
    /** A Teaching show's PIN was given: until the show is closed. */
    bool unlocked() const { return m_unlocked; }
    void setUnlocked(bool on) { m_unlocked = on; }
    /** Classic QLC+ is in front (App::setWorkspaceView()). */
    void setClassic(bool classic);
    /** A new or opened show: Standard, no raise, no unlock. */
    void resetForShow();

    /** "student", "standard", "advanced": as saved. */
    static QString key(Level level);
    static Level fromKey(const QString &key, bool *ok = nullptr);
    /** What the menus call @p level. */
    static QString name(Level level);

    /** The <Workspace> attribute: empty at Standard (nothing is written). */
    QString attribute() const;
    /** Read the attribute: empty or unknown is Standard (an unknown one is
     *  kept to write back). */
    void setFromAttribute(const QString &attr);

    /** A show has finished opening: say changed() once, so every view that
     *  lays itself out on it (the Student cue page, the stage pane, ...)
     *  sees the level the show was saved at. Loading sets the level with
     *  changed() blocked, before the show's parts exist. */
    void announceLoaded();

    /** Whether @p key shows at the effective level. A key with no row is
     *  always shown. */
    static bool shown(const QString &key);
    /** The lowest level that shows @p key (Student for a key with no row). */
    static Level levelOf(const QString &key);
    /** "Importing another show or an Eos file: Standard level. View ▸
     *  Workspace ▸ Standard." */
    static QString whyHidden(const QString &key);

    /** @p action follows @p key from now on (put on it now). */
    void bind(QAction *action, const QString &key);
    void bind(QWidget *widget, const QString &key);
    /** A whole page the level greys (a Settings page, Connections'
     *  Universes page; WORKSPACE_LEVELS.md §4): a banner goes at the top of
     *  @p page's box layout, saying the level with its own Switch button,
     *  and every other child of the page is greyed under @p key, so what it
     *  holds can still be read. Call it once the page is built. A page with
     *  no box layout is greyed whole, with no banner. */
    void bindPage(QWidget *page, const QString &key);
    /** The level banner bindPage() put on @p page, or null. */
    static QWidget *banner(const QWidget *page);
    /** @p menu gets the "More at …" line that its folded items leave. */
    void addMoreLine(QMenu *menu);
    /** A bound action with nothing to do in this show (Upgrade This Show…
     *  on a show with nothing to upgrade): out of its menu at every level,
     *  and not on the More line either, until it has something again. */
    void setAvailable(QAction *action, bool available);
    static bool isAvailable(const QAction *action);
    /** Never hidden at any level: Stop All, GO, Back, Blackout, the Grand
     *  Master, Blind, the readiness footer (App says which). bind() refuses
     *  them. */
    void setNeverHidden(const QList<QObject *> &objects);
    bool isNeverHidden(const QObject *object) const;

    /** Put the level on every bound action, widget and More line. */
    void apply();
    /** The keys bound so far (a test checks each has a row). */
    QStringList boundKeys() const;
    /** The More line of @p menu, or null. */
    QAction *moreLine(const QMenu *menu) const;
    /** Say what @p key needs, with the switch: emits switchOffered(). */
    void offer(const QString &key);
    /** The same with @p text as the sentence (a command line's: "`mib` is a
     *  Standard-level command."). */
    void offer(const QString &key, const QString &text);
    /** The More line's list: what the menu has at the level above. */
    void offerMenu(QMenu *menu);

signals:
    /** The level (saved, session or Classic) changed. */
    void changed();
    /** Say @p text in the notice line, with Switch to @p level. */
    void switchOffered(int level, const QString &text);
    /** A page banner's Switch was pressed: raise to @p level (App asks the
     *  PIN in a Teaching show). */
    void switchRequested(int level);

public:
    /** Use instance(); public only for the process-wide holder. */
    explicit ShowLevel(QObject *parent = nullptr);

protected:
    /** A greyed widget stays greyed whatever re-enables it, and keeps the
     *  level's words as its tooltip. */
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /** A hidden or greyed action's shortcut answers in the notice line
     *  (never silent, UX-28). */
    void answerShortcut(QAction *action, bool hidden);
    void applyTo(QAction *action);
    void applyTo(QWidget *widget);
    void applyToBanner(QWidget *banner);
    /** A click on a greyed action (in a menu, or its toolbar button) is
     *  answered like a click on a greyed widget: one filter on the
     *  application, put on with the first greyed action. */
    void watchGreyedActionClicks();
    bool answerGreyedActionClick(QObject *watched, QEvent *event);

    Level m_level = Standard;
    int m_session = -1;
    bool m_unlocked = false;
    bool m_classic = false;
    QString m_unknownAttr;          ///< a newer build's value, written back as read
    QList<QPointer<QAction>> m_actions;
    QList<QPointer<QWidget>> m_widgets;
    QList<QPointer<QMenu>> m_menus;
    QList<QPointer<QObject>> m_neverHidden;
    QList<QPointer<QObject>> m_shortcutAnswers;
    bool m_watchingActionClicks = false;
    const void *m_lastClick = nullptr;   ///< the click answered last (both filters see it)
    quint64 m_lastClickTime = 0;
};

/** @} */

#endif
