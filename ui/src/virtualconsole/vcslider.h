/*
  Q Light Controller Plus
  vcslider.h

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

#ifndef VCSLIDER_H
#define VCSLIDER_H

#include <QToolButton>

#include "faderpickup.h"
#include <QMutex>
#include <QList>
#include <climits>
#include <atomic>

#include "clickandgoslider.h"
#include "clickandgowidget.h"
#include "knobwidget.h"
#include "dmxsource.h"
#include "vcwidget.h"
#include "vceffectcontrol.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class QHBoxLayout;
class QLabel;

class VCSliderProperties;

/** @addtogroup ui_vc_widgets
 * @{
 */

#define KXMLQLCVCSlider             QStringLiteral("Slider")
#define KXMLQLCVCSliderMode         QStringLiteral("SliderMode")
#define KXMLQLCVCSliderWidgetStyle  QStringLiteral("WidgetStyle")

#define KXMLQLCVCSliderValueDisplayStyle            QStringLiteral("ValueDisplayStyle")
#define KXMLQLCVCSliderValueDisplayStyleExact       QStringLiteral("Exact")
#define KXMLQLCVCSliderValueDisplayStylePercentage  QStringLiteral("Percentage")
#define KXMLQLCVCSliderCatchValues                  QStringLiteral("CatchValues")

#define KXMLQLCVCSliderClickAndGoType QStringLiteral("ClickAndGoType")

#define KXMLQLCVCSliderInvertedAppearance QStringLiteral("InvertedAppearance")

#define KXMLQLCVCSliderBusLowLimit  QStringLiteral("LowLimit")
#define KXMLQLCVCSliderBusHighLimit QStringLiteral("HighLimit")

#define KXMLQLCVCSliderLevel            QStringLiteral("Level")
#define KXMLQLCVCSliderLevelLowLimit    QStringLiteral("LowLimit")
#define KXMLQLCVCSliderLevelHighLimit   QStringLiteral("HighLimit")
#define KXMLQLCVCSliderLevelValue       QStringLiteral("Value")
#define KXMLQLCVCSliderLevelMonitor     QStringLiteral("Monitor")
#define KXMLQLCVCSliderOverrideReset    QStringLiteral("Reset")

#define KXMLQLCVCSliderChannel          QStringLiteral("Channel")
#define KXMLQLCVCSliderChannelFixture   QStringLiteral("Fixture")

#define KXMLQLCVCSliderPlayback         QStringLiteral("Playback")
#define KXMLQLCVCSliderPlaybackFunction QStringLiteral("Function")
#define KXMLQLCVCSliderPlaybackFlash    QStringLiteral("Flash")

#define KXMLQLCVCSliderParameter        QStringLiteral("Parameter")
#define KXMLQLCVCSliderParameterRole    QStringLiteral("Role")
#define KXMLQLCVCSliderParameterByte    QStringLiteral("ControlByte")

#define KXMLQLCVCSliderSpeedMaster        QStringLiteral("SpeedMaster")
#define KXMLQLCVCSliderSpeedMasterIndex   QStringLiteral("Index")
#define KXMLQLCVCSliderSpeedMasterControl QStringLiteral("Control")
#define KXMLQLCVCSliderSpeedMasterMin     QStringLiteral("MinBPM")
#define KXMLQLCVCSliderSpeedMasterMax     QStringLiteral("MaxBPM")
#define KXMLQLCVCSliderGroupMaster        QStringLiteral("GroupMaster")
#define KXMLQLCVCSliderGroupMasterGroup   QStringLiteral("Group")

class VCSlider final : public VCWidget, public DMXSource
{
    Q_OBJECT
    Q_DISABLE_COPY(VCSlider)

    friend class VCSliderProperties;

public:
    static const quint8 sliderInputSourceId;
    static const quint8 overrideResetInputSourceId;
    static const quint8 flashButtonInputSourceId;

    static const QSize defaultSize;

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    /** Normal constructor */
    VCSlider(QWidget *parent, Doc *doc);

    /** Destructor */
    ~VCSlider();

    /*********************************************************************
     * ID
     *********************************************************************/
public:
    /** @reimp */
    void setID(quint32 id) override;

    /*********************************************************************
     * Clipboard
     *********************************************************************/
public:
    /** Create a copy of this widget into the given parent */
    VCWidget *createCopy(VCWidget *parent) const override;

protected:
    /** Copy the contents for this widget from another widget */
    bool copyFrom(const VCWidget *widget) override;

    /*********************************************************************
     * GUI
     *********************************************************************/
public:
    void setCaption(const QString& text) override;

    /** @reimp */
    void enableWidgetUI(bool enable) override;

protected:
    /** @reimp */
    void hideEvent(QHideEvent *ev) override;

    /*********************************************************************
     * Properties
     *********************************************************************/
public:
    /** Edit this widget's properties */
    void editProperties() override;

    /*********************************************************************
     * QLC+ Mode
     *********************************************************************/
public slots:
    void slotModeChanged(Doc::Mode mode) override;

    /*********************************************************************
     * Slider Mode
     *********************************************************************/
public:
    enum SliderMode
    {
        Level,
        Playback,
        Submaster,
        Parameter,
        GrandMaster,
        SpeedMaster,    //!< a speed master's rate or tempo (SpeedMasters)
        EffectControl,  //!< an effect's parameter (VCEffectControl)
        GroupMaster     //!< a fixture group's intensity master (GroupMasters)
    };

    /**
     * Programmer mode "role" — the parameter on the currently-selected
     * fixtures that this slider drives. Each role maps to a Group or
     * PrimaryColour value that Fixture::channelNumber() understands;
     * the wire encoding lives in roleToChannelType().
     */
    enum ParameterRole
    {
        RoleDimmer = 0,
        RoleRed,
        RoleGreen,
        RoleBlue,
        RoleWhite,
        RoleCyan,
        RoleMagenta,
        RoleYellow,
        RoleAmber,
        RoleUV,
        RolePan,
        RoleTilt,
        RoleShutter,
        RoleGobo,
        RoleSpeed,
        RoleEffect,
        RoleBeam,
        RoleMaintenance,
        RoleColour,
        RolePrism,
        // Indexed siblings — address the Nth channel of a QLCChannel
        // group on fixtures with multiple channels in that group.
        // E.g., a moving head with both static + rotating gobo
        // wheels, or focus + zoom both classed as Beam.
        RoleGobo2,    // 2nd Gobo channel  (rotating gobo on most movers)
        RoleEffect2,  // 2nd Effect channel (prism rotation, etc.)
        RoleFocus,    // 1st Beam channel (semantic alias)
        RoleZoom      // 2nd Beam channel (zoom on most movers)
    };

    static QString parameterRoleToString(ParameterRole role);
    static ParameterRole stringToParameterRole(const QString& s);
    static int roleToChannelType(ParameterRole role);
    /** 0 for the standard "first channel of group" roles, ≥1 for
        indexed siblings (RoleGobo2 = 1, RoleZoom = 1, etc.). Lets
        writeDMXParameter pick the Nth channel of the role's group. */
    static int roleToGroupIndex(ParameterRole role);

public:
    /**
     * Convert a SliderMode enum to a string that can be saved into
     * an XML file.
     *
     * @param mode The mode to convert
     * @return A string
     */
    static QString sliderModeToString(SliderMode mode);

    /**
     * Convert a string into a SliderMode enum.
     *
     * @param mode The string to convert
     * @return SliderMode
     */
    static SliderMode stringToSliderMode(const QString& mode);

    /**
     * Get the slider's current SliderMode
     */
    SliderMode sliderMode() const;

    /**
     * Change the slider's current SliderMode
     */
    void setSliderMode(SliderMode mode);

protected:
    std::atomic<SliderMode> m_sliderMode { Level };     //!< read each tick (writeDMX())

    /*********************************************************************
     * Parameter mode
     *********************************************************************/
public:
    void setParameterRole(ParameterRole role);
    ParameterRole parameterRole() const;

    /** 0 = MSB (default), 1 = LSB. */
    void setParameterControlByte(int byte);
    int parameterControlByte() const;

protected slots:
    /** Re-assert the current value into the new selection's channels. */
    void slotProgrammerSelectionChanged();

    /** Mirror external Grand Master changes onto the slider. */
    void slotGrandMasterValueChanged(uchar value);

protected:
    ParameterRole m_parameterRole;
    int m_parameterControlByte;

    /*********************************************************************
     * Speed master mode: the slider moves a speed master (SpeedMasters,
     * docs/features/effects.md "Speed masters") -- its Rate (0..200 %, the
     * middle as set, as a controller's Rate fader) or its Tempo (a BPM
     * between a low and a high end). It follows the master moved elsewhere.
     *********************************************************************/
public:
    enum SpeedControl { SpeedRate, SpeedTempo };

    /** Speed master @p index (0-based: 0 is master 1). */
    void setSpeedMaster(int index);
    int speedMaster() const { return m_speedMaster; }
    void setSpeedControl(SpeedControl control);
    SpeedControl speedControl() const { return m_speedControl; }
    /** The Tempo range, BPM (1..999, low < high). */
    void setTempoRange(int minBpm, int maxBpm);
    int tempoMin() const { return m_tempoMin; }
    int tempoMax() const { return m_tempoMax; }

    /** The slider position (0..255) for the master as it is now. */
    uchar speedMasterSliderValue() const;
    /** "Rate 100 %", "128 BPM", "follows Main clock". */
    QString speedMasterValueText() const;

protected slots:
    void slotSpeedMasterChanged(int index);

protected:
    void applySpeedMaster(uchar value);
    /** Hold (or let go of) the master as used (SpeedMasters::hold()). */
    void holdSpeedMaster(bool on);
    /** Put the slider and its labels where the master is. */
    void showSpeedMaster();

    int m_speedMaster = 0;
    SpeedControl m_speedControl = SpeedRate;

    /*********************************************************************
     * Group master mode (0.4): the slider is a fixture group's intensity
     * master (FixtureGroup::setMasterLevel(), GroupMasters) and follows it
     * moved elsewhere (the Run tab's strip, another slider).
     *********************************************************************/
public:
    void setGroupMaster(quint32 groupId);
    quint32 groupMasterGroup() const { return m_groupMasterId; }

protected slots:
    void slotGroupMasterLevel(quint32 groupId, uchar level);

protected:
    /** Put the slider and its label where the group's master is. */
    void showGroupMaster();

    quint32 m_groupMasterId = UINT_MAX;

    /*********************************************************************
     * Effect mode: the slider (or knob) controls one parameter of an effect
     * (docs/design/VC_EFFECT_CONTROLS.md) -- a palette, the effect on a
     * group, or the current one -- as a live override, with a Store button.
     *********************************************************************/
public:
    void setEffectControl(const VCEffectControl &control);
    VCEffectControl effectControl() const { return m_effectControl; }
    /** What it reaches now. */
    VCEffectControl::Resolved effectTarget() const { return m_effectTarget; }
    /** Keep the live values in the effect (the Store button). */
    bool storeEffectControl();

protected slots:
    /** What plays changed: find the target again, show it. */
    void slotEffectTrackerChanged();

protected:
    void showEffectControl();
    void applyEffectControl(int value);

    VCEffectControl m_effectControl;
    VCEffectControl::Resolved m_effectTarget;
    QToolButton *m_storeButton = nullptr;
    int m_tempoMin = 60;
    int m_tempoMax = 180;
    bool m_speedMasterHeld = false;

    /*********************************************************************
     * Value display style
     *********************************************************************/
public:
    enum ValueDisplayStyle
    {
        ExactValue,
        PercentageValue
    };

    static QString valueDisplayStyleToString(ValueDisplayStyle style);
    static ValueDisplayStyle stringToValueDisplayStyle(QString style);

    void setValueDisplayStyle(ValueDisplayStyle style);
    ValueDisplayStyle valueDisplayStyle() const;

protected:
    ValueDisplayStyle m_valueDisplayStyle;

    /*********************************************************************
     * Inverted appearance
     *********************************************************************/
public:
    bool invertedAppearance() const;
    void setInvertedAppearance(bool invert);

    /*********************************************************************
     * Value catching feature
     *********************************************************************/
public:
    bool catchValues() const;

    /** "Slider: move it to 75% to take over" while the external fader waits
     *  to be picked up; empty otherwise. Shown on the slider's tooltip. */
    QString pickupHint() const;
    void setCatchValues(bool enable);

protected:
    bool m_catchValues;

    /*************************************************************************
     * Class LevelChannel
     *************************************************************************/
public:
    /**
     * This class is used to store one (fixture, channel) pair that is used by
     * VCSlider to control the level of individual fixture channels.
     */
    class LevelChannel
    {
    public:
        /** Construct a new LevelChannel with the given fixture & channel */
        LevelChannel(quint32 fid, quint32 ch);
        /** Copy constructor */
        LevelChannel(const LevelChannel& lc);
        /** Copy operator */
        LevelChannel& operator=(const LevelChannel& lc);
        /** Comparison operator */
        bool operator==(const LevelChannel& lc) const;
        /** Sorting operator */
        bool operator<(const LevelChannel& lc) const;
        /** Save the contents of a LevelChannel instance to an XML document */
        void saveXML(QXmlStreamWriter *doc) const;

    public:
        /** The associated fixture ID */
        quint32 fixture;
        /** The associated channel within the fixture */
        quint32 channel;
    };

    /*********************************************************************
     * Level channels
     *********************************************************************/
public:
    /**
     * Add a channel from a fixture into the slider's list of
     * level channels.
     *
     * @param fixture Fixture ID
     * @param channel A channel from the fixture
     */
    void addLevelChannel(quint32 fixture, quint32 channel);

    /**
     * Remove a fixture & channel from the slider's list of
     * level channels.
     *
     * @param fixture Fixture ID
     * @param channel A channel from the fixture
     */
    void removeLevelChannel(quint32 fixture, quint32 channel);

    /**
     * Clear the list of level channels
     *
     */
    void clearLevelChannels();

    /**
     * Get the list of channels that this slider controls
     *
     */
    QList <VCSlider::LevelChannel> levelChannels();

    /**
     * Set low limit for levels set through the slider
     *
     * @param value Low limit
     */
    void setLevelLowLimit(uchar value);

    /**
     * Get low limit for levels set through the slider
     *
     */
    uchar levelLowLimit() const;

    /**
     * Set high limit for levels set through the slider
     *
     * @param value High limit
     */
    void setLevelHighLimit(uchar value);

    /**
     * Get high limit for levels set through the slider
     */
    uchar levelHighLimit() const;

    /**
     * Enable/disable the channels monitor when in Level mode
     */
    void setChannelsMonitorEnabled(bool enable);

    /**
     * Return the current status of the channels monitor
     */
    bool channelsMonitorEnabled() const;

protected:
    /**
     * Set the level to all channels that have been assigned to
     * the slider.
     *
     * @param value DMX value
     */
    void setLevelValue(uchar value, bool external = false);

    /**
     * Get the current "level" mode value
     */
    uchar levelValue() const;

signals:
    void monitorDMXValueChanged(int value);

protected slots:
    /** Removes all level channels related to removed fixture */
    void slotFixtureRemoved(quint32 fxi_id);

    /** Slot called when the DMX levels of the controlled channels
     *  has changed */
    void slotMonitorDMXValueChanged(int value);

    void slotUniverseWritten(quint32 idx, const QByteArray& universeData);

protected:
    QList <VCSlider::LevelChannel> m_levelChannels;
    uchar m_levelLowLimit;
    uchar m_levelHighLimit;

    /** Show only: the live session it was last really moved in */
    std::atomic<quint32> m_liveEpoch { 0 };
    /** The emergency stop that let go of it (0: none), until it is moved */
    std::atomic<quint32> m_stopSession { 0 };
    /** The stop whose let-go is done (m_levelValueMutex), so it is once */
    quint32 m_stopLetGo = 0;
    QMutex m_levelValueMutex;
    std::atomic<bool> m_levelValueChanged;
    uchar m_levelValue;

    bool m_monitorEnabled;
    uchar m_monitorValue;

    /*********************************************************************
     * Playback
     *********************************************************************/
public:
    /**
     * Set the function used as the slider's playback function (when in
     * playback mode).
     *
     * @param fid The ID of the function
     */
    void setPlaybackFunction(quint32 fid);

    /**
     * Get the function used as the slider's playback function (when in
     * playback mode).
     *
     * @return The ID of the function
     */
    quint32 playbackFunction() const;

    /**
     * Get the level of the currently selected playback function.
     *
     * @return The current playback function level.
     */
    uchar playbackValue() const;

    /**
     * Set the level of the currently selected playback function.
     *
     * @param level The current playback function's level.
     */
    void setPlaybackValue(uchar value);

    /** @reimp */
    virtual void notifyFunctionStarting(quint32 fid, qreal intensity, bool excludeMonitored) override;

    /** Get/Set the status of the flash button enablement */
    bool playbackFlashEnable() const;
    void setPlaybackFlashEnable(bool enable);

protected:
    void flashPlayback(bool on);

protected slots:
    void slotPlaybackFunctionRunning(quint32 fid);
    void slotPlaybackFunctionStopped(quint32 fid);
    void slotPlaybackFunctionIntensityChanged(int attrIndex, qreal fraction);
    void slotPlaybackFunctionFlashing(quint32 fid, bool flashing);

protected:
    quint32 m_playbackFunction;
    uchar m_playbackValue;
    int m_playbackChangeCounter;
    QMutex m_playbackValueMutex;

    bool m_playbackFlashEnable;
    bool m_playbackIsFlashing;
    uchar m_playbackFlashPreviousValue;

private:
    FunctionParent functionParent() const;

    /*********************************************************************
     * Submaster
     *********************************************************************/
public:
    /**
     * Send submasterValueChanged signal
     */
    void emitSubmasterValue();

signals:
    void submasterValueChanged(qreal value);

    /*********************************************************************
     * DMXSource
     *********************************************************************/
public:
    /** @reimpl */
    void writeDMX(MasterTimer *timer, QList<Universe*> universes) override;

protected:
    /** writeDMX for Level mode */
    void writeDMXLevel(MasterTimer *timer, QList<Universe*> universes);

    /** writeDMX for Playback mode */
    void writeDMXPlayback(MasterTimer *timer, QList<Universe*> universes);

    /** writeDMX for Parameter mode (resolves channels from current
        Doc::programmerSelection, role, and control byte). */
    void writeDMXParameter(MasterTimer *timer, QList<Universe*> universes);

private:
    /** Map used to lookup a GenericFader instance for a Universe ID.
     *  Structurally mutated by writeDMXLevel/writeDMXParameter on the MasterTimer
     *  thread and read/torn-down on the GUI thread (adjustIntensity, reset,
     *  mode change) — guard every access with m_fadersMapMutex. */
    QMap<quint32, QSharedPointer<GenericFader> > m_fadersMap;
    QMutex m_fadersMapMutex;

    /*********************************************************************
     * Top label
     *********************************************************************/
public:
    /**
     * Set the text for the top label
     */
    void setTopLabelText(int value);

    /**
     * Get the text in the top label
     */
    QString topLabelText();

protected:
    QLabel *m_topLabel;

    /*********************************************************************
     * Slider / Knob
     *********************************************************************/
public:
    enum SliderWidgetStyle
    {
        WSlider,
        WKnob
    };

public:
    void setSliderValue(uchar value, bool scale = true, bool external = false);

    void setSliderShadowValue(int value);

    int sliderValue() const;

    void setWidgetStyle(SliderWidgetStyle mode);

    SliderWidgetStyle widgetStyle() const;

    QString widgetStyleToString(SliderWidgetStyle style);

    SliderWidgetStyle stringToWidgetStyle(QString style);

    void updateFeedback() override;

    void updateOverrideFeedback(bool on);

signals:
    void requestSliderUpdate(int value);
    void valueChanged(QString val);

private slots:
    void slotSliderMoved(int value);

protected:
    QHBoxLayout *m_hbox;
    QAbstractSlider *m_slider; //!< either ClickAndGoSlider or KnobWidget
    bool m_externalMovement;
    SliderWidgetStyle m_widgetMode;

    /*********************************************************************
     * Bottom label
     *********************************************************************/
public:
    /**
     * Set the text for the bottom label
     */
    void setBottomLabelText(const QString& text);

    /**
     * Get the text in the top label
     */
    QString bottomLabelText();

protected:
    QLabel *m_bottomLabel;

    /*********************************************************************
     * Click & Go Button
     *********************************************************************/
public:

    /**
     * Set the Click & Go type. Fundamental to decide
     * the popup behaviour
     */
    void setClickAndGoType(ClickAndGoWidget::ClickAndGo type);

    /**
     * Returns the Click & Go type
     */
    ClickAndGoWidget::ClickAndGo clickAndGoType() const;

    /**
     * Create or update the Click And Go widget (if applicable)
     */
    void setupClickAndGoWidget();

    /**
     * Returns the Click & Go widget. Used by
     * configuration dialog to setup the widget
     */
    ClickAndGoWidget* getClickAndGoWidget();

protected:
    void setClickAndGoWidgetFromLevel(uchar level);

private slots:
    void slotClickAndGoLevelChanged(uchar level);
    void slotClickAndGoColorChanged(QRgb color);
    void slotClickAndGoLevelAndPresetChanged(uchar level, QImage img);

protected:
    /** A Click & Go pick moved it by hand: it is live again after ALL OFF */
    void markPickedByHand();

    ClickAndGoWidget::ClickAndGo m_cngType;
    QHBoxLayout *m_cngBox;
    QToolButton *m_cngButton;
    QMenu *m_menu;
    ClickAndGoWidget *m_cngWidget;
    QColor m_cngRGBvalue;

    /*********************************************************************
     * Override reset button
     *********************************************************************/
public:
    /** Set the keyboard key combination to reset a level override */
    void setOverrideResetKeySequence(const QKeySequence& keySequence);

    /** Get the keyboard key combination to reset a level override */
    QKeySequence overrideResetKeySequence() const;

private slots:
    void slotResetButtonClicked();

protected slots:
    /** @reimp */
    void slotKeyPressed(const QKeySequence& keySequence) override;
    /** @reimp */
    void slotKeyReleased(const QKeySequence& keySequence) override;

protected:
    QToolButton *m_resetButton;
    bool m_isOverriding;

private:
    QKeySequence m_overrideResetKeySequence;

    /*********************************************************************
     * Flash button
     *********************************************************************/
public:
    /** Get/set the keyboard key combination to flash the playback */
    QKeySequence playbackFlashKeySequence() const;
    void setPlaybackFlashKeySequence(const QKeySequence& keySequence);

protected:
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

protected:
    class FlashButton : public QToolButton
    {
    public:
        FlashButton(QWidget *parent)
            : QToolButton(parent) {}
    protected:
        void mousePressEvent(QMouseEvent *e) override;
        void mouseReleaseEvent(QMouseEvent *e) override;
    };
    FlashButton *m_flashButton;

private:
    QKeySequence m_playbackFlashKeySequence;

    /*********************************************************************
     * External input
     *********************************************************************/
public:
    /** Phase R: the slider forgets where @p universe's fader was (the
     *  replugged one picks up), and a flash held from it goes off. */
    void inputDeviceLost(quint32 universe) override;

protected slots:
    /** Called when an external input device produces input data */
    void slotInputValueChanged(quint32 universe, quint32 channel, uchar value) override;

protected:
    FaderPickup m_pickup;
    void updatePickupHint();
    /** Catch values is on, and the fader waits: not Relative, and not a
     *  master unless its type declares it Absolute (FaderPickup) */
    bool picksUp() const;
    /** Grand Master, Submaster or Group master: lowering it is the safe way */
    bool isMasterMode() const;
    /** An input value as the slider reads it (flipped when inverted) */
    int pickupValue(uchar input) const;
    /** The slider's value on the input's 0..255 scale */
    int pickupCurrent() const;

    /*********************************************************************
     * Intensity
     *********************************************************************/
public:
    /** @reimp */
    void adjustIntensity(qreal val) override;

    /*********************************************************************
     * Load & Save
     *********************************************************************/
public:
    bool loadXML(QXmlStreamReader &root) override;
    bool loadXMLLevel(QXmlStreamReader &level_root);
    bool loadXMLPlayback(QXmlStreamReader &pb_root);

    bool saveXML(QXmlStreamWriter *doc) override;
};

/** @} */

#endif
