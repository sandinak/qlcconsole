/*
  Q Light Controller Plus
  chaserstep.h

  Copyright (C) 2004 Heikki Junnila
                2015 Massimo Callegari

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

#ifndef CHASERSTEP_H
#define CHASERSTEP_H

#include <QVariant>
#include "scenevalue.h"
#include "function.h"

class QXmlStreamReader;

/** @addtogroup engine_functions Functions
 * @{
 */

/**
 * A ChaserStep encapsulates a function ID with fade in, fade out and duration
 * speeds (in milliseconds). Thus, each step can optionally use step-specific
 * speeds if the user so wishes.
 */
class ChaserStep final
{
public:
    /** How a chase step's own steps -- its sub-cues -- advance
     *  (docs/design/SUBCUES_DESIGN.md). Only meaningful when the step's function is a
     *  chase (or a sequence); ignored otherwise. */
    enum SubCueMode
    {
        Auto = 0,   //! The inner chase runs on its own timing (as ever)
        SubGo,      //! The inner chase holds each step until a Sub GO
        /** As SubGo, but an inner step with a finite hold goes on to the
         *  next by itself once it has run (auto-follow sub-cues, the Show
         *  Tree's "auto 0.5s"); an infinite hold waits for Sub GO. Saved as
         *  SubCues="SubGoFollow" (an older build reads it as Auto). */
        SubGoFollow
    };

    static QString subCueModeToString(SubCueMode mode);
    static SubCueMode stringToSubCueMode(const QString &str);

    /************************************************************************
     * Initialization
     ***********************************************************************/
public:
    /** Construct a new ChaserStep with the given attributes */
    ChaserStep(quint32 aFid = Function::invalidId(),
               uint aFadeIn = 0, uint aHold = 0, uint aFadeOut = 0);

    /** Copy constructor */
    ChaserStep(const ChaserStep& cs);

    ChaserStep& operator=(const ChaserStep& step);

    /** Comparison operator (only function IDs are compared) */
    bool operator==(const ChaserStep& cs) const;

    /** Return the actual function pointer for $fid from $doc */
    Function* resolveFunction(const Doc* doc) const;

    int setValue(SceneValue value, int index = -1, bool *created = NULL);

    int unSetValue(SceneValue value, int index = -1);

    /************************************************************************
     * QVariant operations
     ***********************************************************************/
public:
#if 1
    /** Construct a new ChaserStep from the given QVariant */
    static ChaserStep fromVariant(const QVariant& var);

    /** Construct a QVariant from a ChaserStep */
    QVariant toVariant() const;
#endif
    /************************************************************************
     * Load & Save
     ***********************************************************************/
public:
    /** Load ChaserStep contents from $root and return step index in $stepNumber.
      * $doc is used to check fixture existence. If NULL the check is skipped */
    bool loadXML(QXmlStreamReader &root, int& stepNumber, Doc *doc);

    /** Save ChaserStep contents to $doc, with $stepNumber */
    bool saveXML(QXmlStreamWriter *doc, int stepNumber, bool isSequence) const;

public:
    quint32 fid;                 //! The function ID
    uint fadeIn;                 //! Fade in speed
    uint hold;                   //! Hold time
    uint fadeOut;                //! Fade out speed
    uint duration;               //! Duration
    QList <SceneValue> values;   //! specific DMX values for this step (chaser in sequence mode)
    QString note;
    /** What the step's function runs on (a SpeedMasters::Assignment):
     *  Inherit (-1, the default) takes the chaser's. */
    int speedMaster = -1;
    /** The step's cue number for show control ("12.5"; docs/design/SHOW_CONTROL_DESIGN.md).
     *  Empty: it answers to its position (Chaser::stepCue()). */
    QString cueNumber;
    /** Skipped: GO, Next, Back and auto-follow pass over it; a jump straight
     *  to it still plays it. Kept so it can be put back (rehearsals). */
    bool skip = false;
    /** Fast (Q328): no double-GO guard after it -- the next GO is never
     *  held (ShowControl::run(), rule 1). Mirrors a Show Tree cue's Fast;
     *  saved as Fast="1", which an older build ignores. */
    bool fast = false;
    /** Link and Loop (a Show Tree cue's, docs/design/CUE_LINK_LOOP.md): the
     *  function of the step played after this one, in place of the next in
     *  the list; invalid: the next, as ever. By function, not index, so it
     *  holds when steps are added, taken away or moved. */
    quint32 linkTo = Function::invalidId();
    /** What @a linkTo is. LinkAlways: a link, taken every time. 2 or more:
     *  a loop from there to here that plays that many times in all, then
     *  goes on. LinkUntilGo: a loop that goes round by itself until a GO,
     *  which leaves it for the step after this one. A loop never goes
     *  forward. Saved as LinkTo= and LinkTimes=, which an older build
     *  ignores (the list plays straight through). */
    static constexpr int LinkAlways = 0;
    static constexpr int LinkUntilGo = -1;
    int linkTimes = LinkAlways;
    /** How the step's sub-cues advance: saved as SubCues="SubGo", nothing
     *  for Auto, so older shows read and write unchanged. */
    SubCueMode subCues = Auto;
    /** The curve its fades follow (FadeShape::Shape), handed to its
     *  function as it starts. Saved as Curve="Smooth" only when set, which an older build
     *  ignores. */
    int fadeShape = 0;
};

/** @} */

#endif
