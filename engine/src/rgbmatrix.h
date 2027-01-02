/*
  Q Light Controller Plus
  rgbmatrix.h

  Copyright (c) Heikki Junnila
                Massimo Callegari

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

#ifndef RGBMATRIX_H
#define RGBMATRIX_H

#include <QElapsedTimer>
#include <QVector>
#include <QColor>
#include <atomic>
#include <QList>
#include <QSize>
#include <QPair>
#include <QMap>
#include <QMutex>
#include <QSharedPointer>
#include <memory>

  #include "rgbscriptv4.h"
#include "function.h"
#include "genericfader.h"

class FixtureGroup;
class FadeChannel;
class QDir;

/** @addtogroup engine_functions Functions
 * @{
 */

class RGBMatrixStep final
{
public:
    RGBMatrixStep();
    ~RGBMatrixStep() { }

public:
    /** Set/Get the current step index */
    void setCurrentStepIndex(int index);
    int currentStepIndex() const;

    /** Calculate the RGB components delta between $startColor and $endColor */
    void calculateColorDelta(QColor startColor, QColor endColor, RGBAlgorithm *algorithm);

    /** Set/Get the final color of the next step to be reproduced */
    void setStepColor(QColor color);
    QColor stepColor() const;

    /** Update the color of the next step to be reproduced, considering the step index,
     *  the start color and the steps count */
    void updateStepColor(int step, QColor startColor, int stepsCount);

    /** Initialize the playback direction and set the initial step index and
      * color based on $startColor and $endColor */
    void initializeDirection(Function::Direction direction, QColor startColor, QColor endColor, int stepsCount, RGBAlgorithm *algorithm);

    /** Check the steps progression based on $order and the internal m_direction.
     *  This method returns true if the RGBMatrix can continue to run, otherwise
     *  false is returned and the caller should stop the RGBMatrix */
    bool checkNextStep(Function::RunOrder order, QColor startColor, QColor endColor, int stepsNumber);

    /** Turn round where it is (a direction edited while it runs). */
    void setDirection(Function::Direction direction) { m_direction = direction; }
    Function::Direction direction() const { return m_direction; }

public:
    /** Matrix RGB data of the current step */
    RGBMap m_map;

private:
    /** The current direction of the steps playback */
    Function::Direction m_direction;
    /** The index of the algorithm step currently being reproduced */
    int m_currentStepIndex;
    /** The RGB color passed to the currently loaded algorithm */
    QColor m_stepColor;
    /** Color delta values of the RGB components between each step */
    int m_crDelta, m_cgDelta, m_cbDelta;
};

class RGBMatrix final : public Function
{
    Q_OBJECT
    Q_DISABLE_COPY(RGBMatrix)

   /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    RGBMatrix(Doc* parent);
    ~RGBMatrix();

    /** @reimp */
    QIcon getIcon() const override;

    /*********************************************************************
     * Contents
     *********************************************************************/
public:
    /** @reimp */
    void setTotalDuration(quint32 msec) override;

    /** @reimp */
    quint32 totalDuration() override;

    /** Set the matrix to control or not the dimmer channel */
    void setDimmerControl(bool dimmerControl);

    /** Get the matrix ability to control the dimmer channel */
    bool dimmerControl() const;

private:
    // LEGACY: replaced by ControlModeDimmer
    bool m_dimmerControl;

    /*********************************************************************
     * Copying
     *********************************************************************/
public:
    /** @reimp */
    virtual Function* createCopy(Doc* doc, bool addToDoc = true) override;

    /** @reimp */
    virtual bool copyFrom(const Function* function) override;

    /************************************************************************
     * Fixture Group
     ************************************************************************/
public:
    /** Get/Set the Fixture Group associated to this RGBMatrix */
    quint32 fixtureGroup() const;
    void setFixtureGroup(quint32 id);

    /** @reimp */
    QList<quint32> components() const override;

private:
    quint32 m_fixtureGroupID;
    FixtureGroup *m_group;

    /************************************************************************
     * Persistence
     ************************************************************************/
public:
    /**
     * Persist this matrix's script state across stop/start.
     *
     * Off (default): every start calls initializeDirection(), which resets the
     * step index — the script runs from its first frame again.
     *
     * On: the step index the matrix had reached is remembered when it stops and
     * restored when it starts again. Because RGBMatrix does not clone its
     * algorithm (m_runAlgorithm == m_algorithm), the RGBScript object — and with
     * it any state the script keeps in its own module scope, e.g. a per-pixel
     * heat/decay buffer — survives too. So a long effect (a trickle down the
     * front cloth) carries on where it left off when a chaser steps from one
     * collection to the next collection that also runs THIS matrix, instead of
     * snapping back to frame 0.
     *
     * Identity is the matrix function itself: a different RGBMatrix is a
     * different effect and always starts clean. This is the exact analogue of
     * QLCPalette::persistent() for Effect looks.
     */
    bool persistent() const { return m_persistent; }
    void setPersistent(bool persist);

    /** Forget the resume point, so the next start runs from the first frame. */
    void resetPersistentState() { m_persistedStepIndex = -1; }

private:
    bool m_persistent = false;
    /** Step index to resume from; -1 = nothing to resume (start from the top). */
    int m_persistedStepIndex = -1;

    /************************************************************************
     * Algorithm
     ************************************************************************/
public:
    /** Set the current RGB Algorithm. RGBMatrix takes ownership of the pointer. */
    void setAlgorithm(RGBAlgorithm* algo);

    /** Get the current RGB Algorithm. */
    RGBAlgorithm* algorithm() const;

    /** The <Algorithm> element, verbatim, of an algorithm this computer
     *  can't load (a script that isn't installed here); empty otherwise.
     *  saveXML() writes it back unchanged, so opening and saving a show
     *  doesn't turn the matrix into something else. */
    QString unknownAlgorithmXML() const;

    /** Get the algorithm protection mutex */
    QRecursiveMutex& algorithmMutex();

    /** Get the number of steps of the current algorithm */
    int stepsCount() const;

    /** Get the preview of the current algorithm at the given step */
    void previewMap(int step, RGBMatrixStep *handler);

    /** A script's next map is computed ahead of its step, on the scripts'
     *  thread, so the tick never waits for the script (Plasma's 96 x 82
     *  map took ~16 ms there, every fifth of a second). A map not ready at
     *  its step: the last one stays until it is (counted, mapsLate()).
     *  Off: every map computed at its step, the tick waiting (tests). */
    static void setMapsAhead(bool on);
    static bool mapsAhead();
    /** Steps whose map was not ready in time, every matrix, since start */
    static quint64 mapsLate();
    /** This matrix's map jobs queued on the scripts' thread, not yet run */
    int mapJobsQueued() const;
    /** How long a frame waits for its matrices' first maps, all together
     *  (3 ms; tests set it long, to compare frames, or 0) */
    static void setFirstMapWaitUs(qint64 us);

private:
    int algorithmStepsCount();
    /** The next step's map, asked of the scripts' thread (m_algorithmMutex held) */
    void askNextMap(const QSize &size);
    /** The map of step @a step in @a rgb, asked of the scripts' thread */
    bool askMap(const QSize &size, uint rgb, int step);
    /** Maps ahead here: on, in a frame of the running timer, a script */
    bool aheadHere() const;
    /** Forget the map asked for; @a wait: until the scripts' thread has let
     *  go of the script, before it is deleted (m_algorithmMutex held) */
    void dropNextMap(bool wait);

    /** The script's map jobs not yet run (dropNextMap(true) waits for them) */
    void waitForMapJobs();
    /** The ready map into the step handler, if it is this matrix's as it is now */
    bool takeReadyMap();
    /** A run's first map: waited for, within the frame's budget; ready? */
    bool firstMapInTime();

    struct MapKey
    {
        QSize size;
        uint rgb = 0;
        int step = -1;
        int generation = -1;
        bool isFor(const QSize &sz, uint colour, int index, int gen) const;
    };
    struct NextMap;
    QSharedPointer<NextMap> m_nextMap;
    MapKey m_shownMapFor;     ///< what the map going out was made for
    std::shared_ptr<std::atomic<int>> m_mapJobs = std::make_shared<std::atomic<int>>(0);
    /** The step began without its map: it goes out as soon as it is ready */
    bool m_waitingForMap = false;
    /** Bumped by every edit that changes what a map would be */
    std::atomic<int> m_mapGeneration { 0 };

private:
    bool m_requestEngineCreation;
    /** Its direction was edited while it runs: the steps turn round on the
     *  next tick, from where they are (item 8: an edit applies at once).
     *  Set on the UI thread, read by write(). */
    std::atomic<bool> m_directionEdited { false };
    Function::Direction m_directionSeen = Function::Forward;
    RGBAlgorithm *m_runAlgorithm;
    RGBAlgorithm *m_algorithm;
    QRecursiveMutex m_algorithmMutex;
    /** See unknownAlgorithmXML(); cleared by setAlgorithm(). */
    QString m_unknownAlgorithmXML;

    /************************************************************************
     * Color
     ************************************************************************/
public:
    /** The most colours a matrix can have: the pages show the first
     *  RGBAlgorithmColorDisplayCount, a script or a file may name more */
    static constexpr int kMaxColors = 256;

    void setColor(int i, QColor c);
    QColor getColor(int i) const;
    QVector <QColor> getColors() const;

    void updateColorDelta();

    /** Set the colors of the current algorithm */
    void setMapColors(RGBAlgorithm *algorithm);

private:
    QVector<QColor> m_rgbColors;
    RGBMatrixStep *m_stepHandler;

    /************************************************************************
     * Properties
     ************************************************************************/
public:
    /** Set the value of the property with the given name */
    void setProperty(QString propName, QString value);

    /** Retrieve the value of the property with the given name */
    QString property(QString propName);

    /** Every property set on this matrix: name, value. */
    QMap<QString, QString> properties() const { return m_properties; }

private:
    /** A map of the custom properties for this matrix */
    QMap<QString, QString>m_properties;

    /************************************************************************
     * Load & Save
     ************************************************************************/
public:
    /** @reimp */
    bool loadXML(QXmlStreamReader &root) override;

    /** @reimp */
    bool saveXML(QXmlStreamWriter *doc) const override;

    /************************************************************************
     * Running
     ************************************************************************/
public:
    /** @reimp */
    void tap() override;

    /** @reimp */
    void preRun(MasterTimer *timer) override;

    /** @reimp */
    void write(MasterTimer *timer, QList<Universe*> universes) override;

    /** @reimp */
    void postRun(MasterTimer *timer, QList<Universe*> universes) override;

private:
    /** Check what should be done when elapsed() >= duration() */
    void roundCheck();

    /** Check if the engine needs to be re-created */
    void checkEngineCreation();

    GenericFader::ChannelRef getFader(Universe *universe, quint32 fixtureID, quint32 channel);
    void updateFaderValues(FadeChannel *fc, uchar value, uint fadeTime, uint fadeOutTime);

    /** Update FadeChannels when $map has changed since last time */
    void updateMapChannels(const RGBMap& map, const FixtureGroup* grp, QList<Universe *> universes);

public:
    /** Convert color values to fader value */
    static uchar rgbToGrey(uint col);

private:
    /** Reference to a timer counting the time in ms between steps */
    QElapsedTimer m_roundTime;

    /** The number of steps returned by the currently loaded algorithm */
    int m_stepsCount;

    /** The duration of a step based on the current BPM (Beats tempo only) */
    uint m_stepBeatDuration;

    /*********************************************************************
     * Attributes
     *********************************************************************/
public:
    /** @reimp */
    int adjustAttribute(qreal fraction, int attributeId) override;

    /*************************************************************************
     * Blend mode
     *************************************************************************/
public:
    /** @reimp */
    void setBlendMode(Universe::BlendMode mode) override;

    /*************************************************************************
     * Control Mode
     *************************************************************************/
public:
    /** Control modes for the RGB Matrix */
    enum ControlMode
    {
        ControlModeRgb = 0,
        ControlModeWhite,
        ControlModeAmber,
        ControlModeUV,
        ControlModeDimmer,
        ControlModeShutter
    };

    /** Get/Set the control mode associated to this RGBMatrix */
    ControlMode controlMode() const;
    void setControlMode(ControlMode mode);

    /** Return a control mode from a string */
    static ControlMode stringToControlMode(QString mode);

    /** Return a string from a control mode, to be saved into a XML */
    static QString controlModeToString(ControlMode mode);

private:
    ControlMode m_controlMode;
};

/** @} */

#endif
