/*
  Q Light Controller Plus - qlcconsole
  showstatus.h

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

#ifndef SHOWSTATUS_H
#define SHOWSTATUS_H

#include <QObject>
#include <QString>
#include <QMap>
#include <QList>
#include <QPair>
#include <QVariant>
#include <functional>

class QWidget;

/**
 * A small registry that lets independent parts of the app declare whether
 * they are currently a reason the show is not ready, without each one
 * having to know about the footer or about each other.
 *
 * The problem this replaces: the footer's readiness label used to read
 * from exactly one source (InputOutputMap::danglingOutputPatches()) with
 * that check's result written straight into a single QString member. That
 * was fine while output patching was the only thing that could make a show
 * not-ready. It stops being fine the moment a second source shows up (PMJ
 * hardware gone missing, a fixture profile that failed to load, ...), since
 * each new source would otherwise need its own hand-wired footer logic,
 * fighting the others over the same one label -- whichever ran its update
 * last would win, silently hiding the others.
 *
 * A source registers a named entry (setStatus) or clears it (clearStatus)
 * whenever its own condition changes. Anything that wants to show overall
 * readiness (today: App's footer) asks for the worst currently-registered
 * entry (worst()) and renders whatever it says, generically -- it does not
 * need to know "output.offnetwork" or any other key exists, so a future
 * source needs no footer changes at all, only a setStatus()/clearStatus()
 * call of its own.
 */
class ShowStatus : public QObject
{
    Q_OBJECT

public:
    enum Severity { Ok, Warning, Error };

    /** Something an entry explains: the same fault seen from another side,
     *  that goes when its cause does, so it is shown under it and never
     *  counted as one more problem. */
    struct Part
    {
        QString key;            //!< the entry it is without its cause: its fixes are that one's
        QString title;          //!< how many, and which: "37 universes: 1 to 36 and 40"
        QStringList items;      //!< each of them, one line
        QVariantList itemData;  //!< as Entry::itemData

        bool operator==(const Part &o) const
        {
            return key == o.key && title == o.title && items == o.items && itemData == o.itemData;
        }
    };

    struct Entry
    {
        QString key;
        Severity severity = Ok;
        QString summary;    //!< short -- one line in the footer chip's tooltip
        QString detail;     //!< a sentence or two of context, may be empty --
                             //!< shown above @a items (or alone, if @a items
                             //!< is empty) in the full-detail dialog
        QStringList items;  //!< optional: one line per individual affected
                             //!< thing (a universe, a device, ...), rendered
                             //!< as an actual list in that dialog rather than
                             //!< everything folded into one paragraph
        QVariantList itemData; //!< optional, parallel to @a items: what each
                                //!< one IS (a fixture id, a file), handed to
                                //!< the entry's action (setAction())
        QStringList itemGroups; //!< optional, parallel to @a items: a heading
                                 //!< each sits under in the detail dialog
                                 //!< ("Local", "Included"); empty = none
        QList<Part> parts;      //!< optional: what this one explains
                                //!< (OutputCauses), each shut under its title
                                //!< in the detail dialog

        bool operator==(const Entry &o) const
        {
            return key == o.key && severity == o.severity && summary == o.summary && detail == o.detail
                   && items == o.items && itemData == o.itemData && itemGroups == o.itemGroups
                   && parts == o.parts;
        }
    };

    /** Fixes a problem: runs on the items the user picked in the detail
     *  dialog (their @a itemData), with @p parent for any dialog it opens. */
    typedef std::function<void(QWidget *parent, const QVariantList &items)> Action;

    static ShowStatus *instance();

    /** Register (or replace) the status entry under @p key. Call again with
     *  the same key to update it -- there is no separate "update". */
    void setStatus(const QString &key, Severity severity, const QString &summary,
                   const QString &detail = QString(), const QStringList &items = QStringList(),
                   const QVariantList &itemData = QVariantList(),
                   const QStringList &itemGroups = QStringList());

    /** The entries whose key @p owned says are the caller's are @p entries
     *  now, no others: what one look at the whole finds, in one changed()
     *  (a cause and what it explains are never both listed on the way).
     *  True when anything changed. */
    bool replace(const std::function<bool(const QString &key)> &owned, const QList<Entry> &entries);

    /** What the detail dialog offers for entry @p key's items: a button
     *  labelled @p label (and a double-click) that runs @p action on the
     *  selected ones. Set once by whoever can fix the problem; it outlives
     *  the entry coming and going. A key with more after a ':' (one entry
     *  for each interface that is away, "output.device:...") has the fixes
     *  of what comes before it. */
    void setAction(const QString &key, const QString &label, const Action &action);
    /** A further fix for @p key's items, offered beside the first (a
     *  broken file: repair it, or delete it). */
    void addAction(const QString &key, const QString &label, const Action &action);
    /** Take back what addAction() added as @p label. */
    void removeAction(const QString &key, const QString &label);
    /** @p key's action labelled @p label opens no place the level hides (a
     *  how-to): it runs at every level, whatever setActionLevel() says of
     *  the others. */
    void setActionAnyLevel(const QString &key, const QString &label);
    /** The first action's label for @p key, empty when it has none. */
    QString actionLabel(const QString &key) const;
    /** Every action's label for @p key, in order. */
    QStringList actionLabels(const QString &key) const;
    /** @p key's fixes open a place the level can hide (WORKSPACE_LEVELS.md
     *  §2, Show Status and Review): below @p levelKey's level runAction()
     *  says the level in the notice line, with the switch, and opens
     *  nothing. */
    void setActionLevel(const QString &key, const QString &levelKey);
    /** How a level key is read and offered (ShowLevel sets it; ShowStatus
     *  is also built into the fixture editor, which has no levels, and
     *  there every fix runs). */
    typedef std::function<bool(const QString &levelKey)> LevelShown;
    typedef std::function<void(const QString &levelKey)> LevelOffer;
    static void setLevelGate(const LevelShown &shown, const LevelOffer &offer);
    /** The level key of @p key's fixes, empty when they open no hidden place. */
    QString actionLevel(const QString &key) const;
    /** Whether @p key's fixes can run at the level the show is at now. */
    bool actionShown(const QString &key) const;
    /** Run @p key's action number @p index on @p items. False when it has none. */
    bool runAction(const QString &key, QWidget *parent, const QVariantList &items, int index = 0) const;
    /** Remove the entry under @p key: that source is no longer a problem.
     *  A no-op if @p key was not registered. */
    void clearStatus(const QString &key);

    /** The single worst entry currently registered. Severity is Ok and
     *  summary/detail are empty when nothing is registered. */
    Entry worst() const;
    /** Every entry currently registered: the worst first, and of those the
     *  one that explains the most (its parts) */
    QList<Entry> allEntries() const;

    /** How an entry marked Not a Problem in Show Review is known
     *  (ReadyLight sets it: ShowReview::footerAccepted()). None set: no
     *  entry is. */
    typedef std::function<bool(const Entry &entry)> AcceptedTest;
    void setAcceptedTest(const AcceptedTest &test);
    /** Everything @p entry lists was marked Not a Problem: it stays listed,
     *  says so, and counts for nothing. */
    bool isAccepted(const Entry &entry) const;
    /** Whether @p entry is a reason the show is not ready: neither a note
     *  (Ok) nor marked Not a Problem. */
    bool counts(const Entry &entry) const { return entry.severity != Ok && !isAccepted(entry); }
    /** The entries marked Not a Problem, by key. */
    QStringList acceptedKeys() const;
    /** What was marked Not a Problem changed: emits changed(). */
    void acceptedChanged() { emit changed(); }

signals:
    /** Fires whenever any entry is set or cleared with a value different
     *  from what it already held, or is marked Not a Problem or no longer. Connect this instead of polling to keep
     *  a footer/status widget in sync. */
    void changed();

private:
    ShowStatus();
    static QString actionKey(const QString &key) { return key.section(QLatin1Char(':'), 0, 0); }

    QMap<QString, Entry> m_entries;
    QMap<QString, QList<QPair<QString, Action> > > m_actions;
    QMap<QString, QString> m_actionLevels;
    QMap<QString, QStringList> m_anyLevel;      ///< setActionAnyLevel()
    AcceptedTest m_accepted;
};

#endif
