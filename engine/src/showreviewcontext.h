/*
  Q Light Controller Plus - qlcconsole
  showreviewcontext.h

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

#ifndef SHOWREVIEWCONTEXT_H
#define SHOWREVIEWCONTEXT_H

#include <QHash>
#include <QSet>
#include <QList>
#include <QString>

#include "showreview.h"
#include "showtreemodel.h"

class Doc;
class Fixture;

/**
 * What the checks of one Show Review run share (docs/design/SHOW_REVIEW.md
 * section 5.1): built once per run, on demand -- each cue list resolved once,
 * the fixtures something uses, group members. Pure reads; never changes the
 * Doc. Internal to the engine's checks.
 */
class ReviewContext
{
public:
    ReviewContext(Doc *doc, const ShowReview::Options &options);

    Doc *doc() const { return m_doc; }
    const ShowReview::Options &options() const { return m_options; }

    /** Every fixture a scene, a group, a palette or a Show Tree layer
     *  reaches -- what "used" means for PAT-03. */
    const QSet<quint32> &usedFixtures();
    /** What the Virtual Console holds, read once a run (not available: the
     *  Doc has no Virtual Console source, and the checks on it stay quiet). */
    const VcIndex &vc();

    /** Whether universe @a u has an output patch (in the Doc, or as the
     *  file says when the Doc's I/O isn't loaded). */
    bool universeHasOutput(quint32 u) const;
    /** Whether universe @a u has an input (a patch or a controller slot). */
    bool universeHasInput(quint32 u) const;
    /** Whether the show patches any output at all. */
    bool anyOutput() const;

    /** Cue list @a list resolved (cached by its id). */
    const QList<ShowTree::ResolvedCue> &resolved(const ShowTree::CueList &list);

    /** How the show's songs run: ShowReview::songFlow(), or worked out from
     *  the show (every plain cue list with songs). */
    const ShowReview::SongGuess &songs();

    /** The fixtures a Show Tree target lights. */
    QList<quint32> targetFixtures(const ShowTree::Target &target) const;

    QString fixtureName(quint32 id) const;
    /** @a ids by kind of fixture, most first: "8 LED Movinghead+Circle, 2
     *  Junman" -- one line for a finding about many lights. */
    QString kindsText(const QList<quint32> &ids) const;
    /** The kind of fixture @a fx is, as a stable key and for people:
     *  "Branson LED Movinghead+Circle" and "LED Movinghead+Circle". */
    static QString kindKey(const Fixture *fx);
    static QString kindName(const Fixture *fx);
    QString functionName(quint32 id) const;
    QString paletteName(quint32 id) const;
    /** "cue 2.5 Chorus (Act 1)" */
    QString cueText(const ShowTree::CueList &list, int index) const;

    /** A finding with its targets sorted. */
    static ReviewFinding make(const QString &check, ReviewFinding::Severity severity,
                              const QString &message, QStringList targets,
                              const QByteArray &fingerprint,
                              const QString &jump = QString(),
                              const QVariantList &jumpData = QVariantList());

private:
    Doc *m_doc;
    ShowReview::Options m_options;
    bool m_vcBuilt = false;
    VcIndex m_vc;
    bool m_usedBuilt = false;
    QSet<quint32> m_used;
    QHash<quint32, QList<ShowTree::ResolvedCue>> m_resolved;
    bool m_songsBuilt = false;
    ShowReview::SongGuess m_songs;
};

namespace ShowReviewChecks
{
    /** What a hit puts on stage per fixture and attribute (not intensity,
     *  which mixes): the winning look's value and name. */
    QHash<QPair<quint32, QString>, QPair<QString, QString>> hitStage(ReviewContext &ctx,
                                                                      const ShowTree::ResolvedCue &rc);
    /** The checks over the patch, fixtures, effects, power, files and names */
    QList<ShowReview::Check> showChecks();
    /** The movement checks: moves in light, in the dark, before the first cue */
    QList<ShowReview::Check> moveChecks();
    /** The no-light zone check: a lit beam's cone crossing a zone, by cue */
    QList<ShowReview::Check> zoneChecks();
    /** The checks over the Show Tree: palettes in cues, tracking, hits */
    QList<ShowReview::Check> treeChecks();
    /** The checks over the Virtual Console (VcIndex): buttons, keys, inputs,
     *  Cue Runners, hits nobody fires, lists nothing can play */
    QList<ShowReview::Check> vcChecks();
    /** The checks over venues and focus: focus calls, swapped fixtures, the
     *  venue file, a practice venue left on */
    QList<ShowReview::Check> venueChecks();
    /** The checks over blocking: a blocking that leaves a target out of
     *  reach (docs/design/BLOCKING.md) */
    QList<ShowReview::Check> blockingChecks();
    /** Effect looks in scenes that can't run, by design: no script chosen,
     *  or the script isn't on this computer (palette id -> why). */
    QHash<quint32, QString> designEffectProblems(Doc *doc);
}

#endif
