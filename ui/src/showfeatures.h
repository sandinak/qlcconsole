/*
  Q Light Controller Plus - qlcconsole
  showfeatures.h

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

#ifndef SHOWFEATURES_H
#define SHOWFEATURES_H

#include <QObject>
#include <QSet>
#include <QString>

class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * The open show's features, each on or off (board Q293): View ▸ Workspace ▸
 * Custom…, saved with the show beside its tab choice (Q262).
 *
 * A feature that is off is HIDDEN, never stopped: its menu items, footer
 * chip and pages go away, the show keeps its data, and switching it back
 * on brings everything back as it was. What a live control does is never
 * hidden or held by a switch -- the emergency stop above all.
 *
 * A show starts with every feature on but Blocking, which waits until it is
 * asked for (owner, 2026-12-27) -- unless the show already uses it
 * (startsOff()). The show file names only what differs from that: the
 * features turned off, and Blocking turned on before it is used. So an older
 * show (and a feature added later) opens with all it uses on.
 *
 * One for the process: App resets it with each show; a part of the UI made
 * without an App (a test) sees every feature on.
 */
class ShowFeatures final : public QObject
{
    Q_OBJECT

public:
    enum Feature
    {
        Venues = 0,         ///< the venue chip, View ▸ Venue…, Focus ▸ Venues, Focus Report
        Power,              ///< the footer power chip, the Power pane and overlay
        GrandMaster,        ///< the footer's Grand Master
        SpeedMasters,       ///< the footer's speed masters
        EngineLoad,         ///< the footer's engine load
        Review,             ///< Show Review: its chip, its marks, its live re-check
        ControlSurfaces,    ///< the Control Map's triggers, encoder bank, Assign to Control…, Pad Run's button
        FocusCalls,         ///< Venue Focus, Edit Focus Calls, a venue focus cue
        Blocking,           ///< the cue page's Blocking row, the plot's Blocking ▾, the Library's Blocking folder
        FeatureCount
    };

    static ShowFeatures *instance();
    /** Whether @p f is on for the open show. */
    static bool isOn(Feature f);

    bool on(Feature f) const;
    void setOn(Feature f, bool on);
    /** Every feature on. */
    void reset();
    /** What @p doc's show starts without: Blocking, until the show uses it.
     *  Null or a new show: Blocking. */
    static QSet<int> startsOff(Doc *doc);
    /** Back to what @p doc's show starts with (a new show, Restore Defaults). */
    void restoreDefaults(Doc *doc);
    /** Every switch is where the show started it. */
    bool isDefault() const { return m_off == m_startsOff; }
    /** Whether the open show started with @p f on: its switch's default. */
    bool startedOn(Feature f) const { return !m_startsOff.contains(int(f)); }
    QSet<int> offSet() const { return m_off; }
    void setOffSet(const QSet<int> &off);

    /** The show file's word for each, language independent. */
    static QString key(Feature f);
    static QString label(Feature f);
    /** What switching it off hides, in a sentence. */
    static QString description(Feature f);

    /** The show file's FeaturesOff: the features turned off, "Venues|Power",
     *  less those @p doc's show starts without. Empty: nothing to write. */
    QString offAttribute(Doc *doc) const;
    /** ...and FeaturesOn: those it starts without, turned on. */
    QString onAttribute(Doc *doc) const;
    /** As a show file names them; unknown keys are dropped. Every feature
     *  not named is on until loaded() has seen what the show uses. */
    void setFromAttributes(const QString &off, const QString &on);
    /** The show's parts are read: what it starts without goes off, unless
     *  the file said on. */
    void loaded(Doc *doc);

signals:
    /** A feature was switched (or the show changed them). */
    void changed();

public:
    /** Use instance(); public only for the process-wide holder. */
    explicit ShowFeatures(QObject *parent = nullptr);

private:
    static QSet<int> fromAttribute(const QString &attr);
    static QString toAttribute(const QSet<int> &features);
    void start(const QSet<int> &without, const QSet<int> &off);

    QSet<int> m_off;
    QSet<int> m_startsOff;      //!< what the open show started without
    QSet<int> m_saidOn;         //!< FeaturesOn, until loaded()
};

/** @} */

#endif
