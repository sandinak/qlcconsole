/*
  Q Light Controller Plus
  vcslider.cpp

  Copyright (c) Heikki Junnila
                Stefan Krumm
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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QWidgetAction>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPaintEvent>
#include <QSettings>
#include <QPainter>
#include <QString>
#include <QSlider>
#include <QTimer>
#include <QDebug>
#include <QLabel>
#include <math.h>
#include <QMenu>
#include <QSize>
#include <QPen>
#include <utility>

#include "vcsliderproperties.h"
#include "capturemanager.h"
#include "vcpropertieseditor.h"
#include "genericfader.h"
#include "fadechannel.h"
#include "mastertimer.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "qlcfixturemode.h"
#include "qlcmacros.h"
#include "universe.h"
#include "speedmasters.h"
#include "groupmasters.h"
#include "outputrulekeeper.h"
#include "fixturerest.h"
#include "fixturegroup.h"
#include "vcslider.h"
#include "apputil.h"
#include "doc.h"

/** Number of DMXSource cycles to wait to consider a
 *  playback value change stable */
#define PLAYBACK_CHANGE_THRESHOLD   5  // roughly this is 100ms

/** (the rule itself is FaderPickup::Threshold)
 *  +/- value range to catch the slider for external
 *  controllers with no feedback support */

const quint8 VCSlider::sliderInputSourceId = 0;
const quint8 VCSlider::overrideResetInputSourceId = 1;
const quint8 VCSlider::flashButtonInputSourceId = 2;

const QSize VCSlider::defaultSize(QSize(60, 200));

const QString submasterStyleSheet =
    SLIDER_SS_COMMON

    "QSlider::handle:vertical { "
    "background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #4c4c4c, stop:0.45 #2c2c2c, stop:0.50 #000, stop:0.55 #111111, stop:1 #131313);"
    "border: 1px solid #5c5c5c;"
    "border-radius: 4px; margin: 0 -4px; height: 20px; }"

    "QSlider::handle:vertical:hover {"
    "background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #6c6c6c, stop:0.45 #4c4c4c, stop:0.50 #ffff00, stop:0.55 #313131, stop:1 #333333);"
    "border: 1px solid #000; }"

    "QSlider::add-page:vertical { background: QLinearGradient( x1: 0, y1: 0, x2: 1, y2: 0, stop: 0 #77DD73, stop: 1 #A5EC98 );"
    "border: 1px solid #5288A7; margin: 0 9px; }";

/*****************************************************************************
 * Initialization
 *****************************************************************************/

VCSlider::VCSlider(QWidget *parent, Doc *doc)
    : VCWidget(parent, doc)
    , m_parameterRole(RoleDimmer)
    , m_parameterControlByte(QLCChannel::MSB)
    , m_valueDisplayStyle(ExactValue)
    , m_catchValues(false)
    , m_levelLowLimit(0)
    , m_levelHighLimit(UCHAR_MAX)
    , m_levelValueChanged(false)
    , m_levelValue(0)
    , m_monitorEnabled(false)
    , m_monitorValue(0)
    , m_playbackFunction(Function::invalidId())
    , m_playbackValue(0)
    , m_playbackChangeCounter(0)
    , m_playbackFlashEnable(false)
    , m_playbackIsFlashing(false)
    , m_externalMovement(false)
    , m_widgetMode(WSlider)
    , m_cngType(ClickAndGoWidget::None)
    , m_isOverriding(false)
{
    /* Set the class name "VCSlider" as the object name as well */
    setObjectName(VCSlider::staticMetaObject.className());

    m_hbox = NULL;
    m_topLabel = NULL;
    m_slider = NULL;
    m_bottomLabel = NULL;

    setType(VCWidget::SliderWidget);
    setCaption(QString());
    setFrameStyle(KVCFrameStyleSunken);

    /* Main VBox */
    new QVBoxLayout(this);

    /* Top label */
    m_topLabel = new QLabel(this);
    m_topLabel->setAlignment(Qt::AlignHCenter);

    layout()->addWidget(m_topLabel);

    /* Slider's HBox |stretch|slider|stretch| */
    m_hbox = new QHBoxLayout();

    /* Put stretchable space before the slider (to its left side) */
    m_hbox->addStretch();

    /* The slider */
    m_slider = new ClickAndGoSlider(this);

    m_hbox->addWidget(m_slider);
    m_slider->setRange(0, 255);
    m_slider->setPageStep(1);
    m_slider->setInvertedAppearance(false);
    m_slider->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    m_slider->setMinimumWidth(32);
    m_slider->setMaximumWidth(80);
    m_slider->setStyleSheet(CNG_DEFAULT_STYLE);

    connect(m_slider, SIGNAL(valueChanged(int)),
            this, SLOT(slotSliderMoved(int)));
    connect(this, SIGNAL(requestSliderUpdate(int)),
            m_slider, SLOT(setValue(int)));

    /* Put stretchable space after the slider (to its right side) */
    m_hbox->addStretch();

    layout()->addItem(m_hbox);

    /* Click & Go button */
    m_cngButton = new QToolButton(this);
    m_cngButton->setFixedSize(48, 48);
    m_cngButton->setIconSize(QSize(42, 42));
    m_menu = new QMenu(this);
    QWidgetAction* action = new QWidgetAction(this);
    m_cngWidget = new ClickAndGoWidget();
    action->setDefaultWidget(m_cngWidget);
    m_menu->addAction(action);
    m_cngButton->setMenu(m_menu);
    m_cngButton->setPopupMode(QToolButton::InstantPopup);
    layout()->addWidget(m_cngButton);
    layout()->setAlignment(m_cngButton, Qt::AlignHCenter);
    m_cngButton->hide();

    connect(m_cngWidget, SIGNAL(levelChanged(uchar)),
            this, SLOT(slotClickAndGoLevelChanged(uchar)));
    connect(m_cngWidget, SIGNAL(colorChanged(QRgb)),
            this, SLOT(slotClickAndGoColorChanged(QRgb)));
    connect(m_cngWidget, SIGNAL(levelAndPresetChanged(uchar,QImage)),
            this, SLOT(slotClickAndGoLevelAndPresetChanged(uchar, QImage)));
    connect(this, SIGNAL(monitorDMXValueChanged(int)),
            this, SLOT(slotMonitorDMXValueChanged(int)));
    /* The emergency stop (ALL OFF, Stop All): a Level slider left up is let
       go of, on every channel, until it is really moved again -- a level
       held with nothing running is what Stop All is for. Only marked here,
       on the thread the stop came on; the tick drops the faders. */
    if (OutputRuleKeeper *rules = m_doc->outputRuleKeeper())
        connect(rules, &OutputRuleKeeper::emergencyStopStruck, this, [this](quint32 session) {
            if (m_sliderMode == Level && m_liveEpoch.load(std::memory_order_relaxed) < session)
                m_stopSession.store(session, std::memory_order_relaxed);
        }, Qt::DirectConnection);

    m_resetButton = NULL;
    m_flashButton = NULL;

    /* Bottom label */
    m_bottomLabel = new QLabel(this);
    layout()->addWidget(m_bottomLabel);
    m_bottomLabel->setAlignment(Qt::AlignCenter);
    m_bottomLabel->setWordWrap(true);
    m_bottomLabel->hide();

    setMinimumSize(20, 20);
    QSettings settings;
    QVariant var = settings.value(SETTINGS_SLIDER_SIZE);
    if (var.isValid() == true)
        resize(var.toSize());
    else
        resize(VCSlider::defaultSize);

    /* Initialize to playback mode by default */
    setInvertedAppearance(false);
    /* Any valid mode before the first setSliderMode(): it compares the old
       mode with the new one, and SliderMode(-1) is outside the enum (UBSan). */
    m_sliderMode = Level;
    setSliderMode(Playback);

    /* Update the slider according to current mode */
    slotModeChanged(m_doc->mode());
    setLiveEdit(m_liveEdit);

    /* Listen to fixture removals so that LevelChannels can be removed when
       they no longer point to an existing fixture->channel */
    connect(m_doc, SIGNAL(fixtureRemoved(quint32)),
            this, SLOT(slotFixtureRemoved(quint32)));
}

VCSlider::~VCSlider()
{
    holdSpeedMaster(false);

    /* When application exits these are already NULL and unregistration
       is no longer necessary. But a normal deletion of a VCSlider in
       design mode must unregister the slider. */
    m_doc->masterTimer()->unregisterDMXSource(this);

    // request to delete all the active faders (unregisterDMXSource above already
    // serialised against the in-flight tick; lock for consistency)
    QMutexLocker fLocker(&m_fadersMapMutex);
    foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
    {
        if (!fader.isNull())
            fader->requestDelete();
    }
    m_fadersMap.clear();
}

void VCSlider::setID(quint32 id)
{
    VCWidget::setID(id);

    if (caption().isEmpty())
        setCaption(tr("Slider %1").arg(id));
}

/*****************************************************************************
 * Clipboard
 *****************************************************************************/

VCWidget* VCSlider::createCopy(VCWidget* parent) const
{
    Q_ASSERT(parent != NULL);

    VCSlider* slider = new VCSlider(parent, m_doc);
    if (slider->copyFrom(this) == false)
    {
        delete slider;
        slider = NULL;
    }

    return slider;
}

bool VCSlider::copyFrom(const VCWidget* widget)
{
    const VCSlider* slider = qobject_cast<const VCSlider*> (widget);
    if (slider == NULL)
        return false;

    /* Copy widget style */
    setWidgetStyle(slider->widgetStyle());

    /* Copy level stuff */
    setLevelLowLimit(slider->levelLowLimit());
    setLevelHighLimit(slider->levelHighLimit());
    m_levelChannels = slider->m_levelChannels;

    /* Copy playback stuff */
    m_playbackFunction = slider->m_playbackFunction;

    /* Copy slider appearance */
    setValueDisplayStyle(slider->valueDisplayStyle());
    setInvertedAppearance(slider->invertedAppearance());

    /* Copy fader pick-up (Q299) */
    setCatchValues(slider->catchValues());

    /* Copy Click & Go feature */
    setClickAndGoType(slider->clickAndGoType());

    /* Copy effect control */
    m_effectControl = slider->effectControl();

    /* Copy the group master's group */
    m_groupMasterId = slider->groupMasterGroup();

    /* Copy speed master stuff */
    setSpeedMaster(slider->speedMaster());
    setSpeedControl(slider->speedControl());
    setTempoRange(slider->tempoMin(), slider->tempoMax());

    /* Copy mode & current value */
    setSliderMode(slider->sliderMode());
    setSliderValue(slider->sliderValue());

    /* Copy monitor mode */
    setChannelsMonitorEnabled(slider->channelsMonitorEnabled());

    /* Copy flash enabling */
    setPlaybackFlashEnable(slider->playbackFlashEnable());

    /* Copy the keys */
    setOverrideResetKeySequence(slider->m_overrideResetKeySequence);
    setPlaybackFlashKeySequence(slider->m_playbackFlashKeySequence);

    /* Copy common stuff */
    return VCWidget::copyFrom(widget);
}

/*****************************************************************************
 * GUI
 *****************************************************************************/

void VCSlider::setCaption(const QString& text)
{
    VCWidget::setCaption(text);

    if (m_bottomLabel != NULL)
    {
        if (m_sliderMode == EffectControl)
            showEffectControl();
        else
            setBottomLabelText(text);
    }
}

void VCSlider::enableWidgetUI(bool enable)
{
    m_topLabel->setEnabled(enable);
    if (m_slider)
        m_slider->setEnabled(enable);
    m_bottomLabel->setEnabled(enable);
    m_cngButton->setEnabled(enable);
    if (m_resetButton)
        m_resetButton->setEnabled(enable);
    if (m_flashButton)
        m_flashButton->setEnabled(enable);
    if (m_storeButton)
        m_storeButton->setEnabled(enable);
    if (enable == false)
    {
        m_pickup.reset();
    }
}

void VCSlider::hideEvent(QHideEvent *)
{
    m_pickup.reset();
}

QString VCSlider::pickupHint() const
{
    const int cur = pickupCurrent();
    if (!picksUp() || !m_pickup.waiting(cur))
        return QString();
    // Where on the fader's travel: an inverted slider's fader is upside down
    return FaderPickup::hintText(caption().isEmpty() ? tr("Slider") : caption(),
                                 int(pickupValue(uchar(cur)) * 100.0 / UCHAR_MAX + 0.5));
}

void VCSlider::updatePickupHint()
{
    if (m_slider == nullptr)
        return;
    // The slider's own tooltip: the widget's tooltip says what it drives
    m_slider->setToolTip(pickupHint());
}

/*****************************************************************************
 * Properties
 *****************************************************************************/

void VCSlider::editProperties()
{
    VCSliderProperties prop(this, m_doc);
    if (prop.exec() == QDialog::Accepted)
    {
        m_doc->setModified();
        if (m_cngType == ClickAndGoWidget::None)
            m_cngButton->hide();
        else
            m_cngButton->show();
    }
}

/*****************************************************************************
 * QLC Mode
 *****************************************************************************/

void VCSlider::slotModeChanged(Doc::Mode mode)
{
    const bool needsDMXSource = (m_sliderMode == Level
                                 || m_sliderMode == Playback
                                 || m_sliderMode == Parameter);

    if (mode == Doc::Operate)
    {
        enableWidgetUI(true);
        if (needsDMXSource)
        {
            m_doc->masterTimer()->registerDMXSource(this);
            if (m_sliderMode == Level)
                m_levelValueChanged = true;
        }
    }
    else
    {
        flashPlayback(false);       // held into Design: its release does nothing there
        enableWidgetUI(false);
        if (needsDMXSource)
        {
            m_doc->masterTimer()->unregisterDMXSource(this);
            // request to delete all the active faders (unregisterDMXSource above
            // already serialised against the in-flight tick; lock for consistency)
            QMutexLocker fLocker(&m_fadersMapMutex);
            foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
            {
                if (!fader.isNull())
                    fader->requestDelete();
            }
            m_fadersMap.clear();
        }
    }

    VCWidget::slotModeChanged(mode);
}

/*****************************************************************************
 * Value display style
 *****************************************************************************/

QString VCSlider::valueDisplayStyleToString(VCSlider::ValueDisplayStyle style)
{
    switch (style)
    {
    case ExactValue:
        return KXMLQLCVCSliderValueDisplayStyleExact;
    case PercentageValue:
        return KXMLQLCVCSliderValueDisplayStylePercentage;
    default:
        return QString("Unknown");
    };
}

VCSlider::ValueDisplayStyle VCSlider::stringToValueDisplayStyle(QString style)
{
    if (style == KXMLQLCVCSliderValueDisplayStyleExact)
        return ExactValue;
    else if (style == KXMLQLCVCSliderValueDisplayStylePercentage)
        return PercentageValue;
    else
        return ExactValue;
}

void VCSlider::setValueDisplayStyle(VCSlider::ValueDisplayStyle style)
{
    m_valueDisplayStyle = style;
    if (m_slider)
        setTopLabelText(m_slider->value());
}

VCSlider::ValueDisplayStyle VCSlider::valueDisplayStyle() const
{
    return m_valueDisplayStyle;
}

/*****************************************************************************
 * Inverted appearance
 *****************************************************************************/

bool VCSlider::invertedAppearance() const
{
    if (m_slider)
        return m_slider->invertedAppearance();

    return false;
}

void VCSlider::setInvertedAppearance(bool invert)
{
    if (m_slider)
    {
        m_slider->setInvertedAppearance(invert);
        m_slider->setInvertedControls(invert);
    }
}

/*********************************************************************
 * Value catching feature
 *********************************************************************/

bool VCSlider::catchValues() const
{
    return m_catchValues;
}

void VCSlider::setCatchValues(bool enable)
{
    if (enable == m_catchValues)
        return;

    m_catchValues = enable;
}

bool VCSlider::isMasterMode() const
{
    return m_sliderMode == GrandMaster || m_sliderMode == Submaster || m_sliderMode == GroupMaster;
}

bool VCSlider::picksUp() const
{
    /* A master never waits (Q313): the Grand Master, a submaster and a group
       master follow their fader at once, both ways -- unless the fader's
       surface type declares it a plain (Absolute) fader: then a raise waits
       and a pull-down still never does (FaderPickup). A fader declared
       Relative never waits. The fact is the input's (slotInputValueChanged). */
    if (!catchValues() || m_pickup.fact() == FaderFact::Relative)
        return false;
    return !isMasterMode() || m_pickup.fact() == FaderFact::Absolute;
}

int VCSlider::pickupValue(uchar input) const
{
    // An inverted slider reads its fader upside down
    return invertedAppearance() ? UCHAR_MAX - input : input;
}

int VCSlider::pickupCurrent() const
{
    // The slider's value on the input's 0..255 scale: a level slider with
    // limits spans only part of it (the input is scaled to its range)
    if (m_slider == nullptr)
        return 0;
    const int lo = m_slider->minimum(), hi = m_slider->maximum();
    if (hi <= lo)
        return 0;
    return qBound(0, qRound(SCALE(double(m_slider->value()), double(lo), double(hi),
                                  0.0, double(UCHAR_MAX))), int(UCHAR_MAX));
}

/*****************************************************************************
 * Slider Mode
 *****************************************************************************/

QString VCSlider::sliderModeToString(SliderMode mode)
{
    switch (mode)
    {
        case Level: return QString("Level"); break;
        case Playback: return QString("Playback"); break;
        case Submaster: return QString("Submaster"); break;
        case Parameter: return QString("Parameter"); break;
        case GrandMaster: return QString("GrandMaster"); break;
        case SpeedMaster: return QString("SpeedMaster"); break;
        case EffectControl: return QString("Effect"); break;
        case GroupMaster: return QString("GroupMaster"); break;
        default: return QString("Unknown"); break;
    }
}

VCSlider::SliderMode VCSlider::stringToSliderMode(const QString& mode)
{
    if (mode == QString("Level"))
        return Level;
    else if (mode == QString("Playback"))
       return Playback;
    else if (mode == QString("Parameter"))
        return Parameter;
    else if (mode == QString("GrandMaster"))
        return GrandMaster;
    else if (mode == QString("SpeedMaster"))
        return SpeedMaster;
    else if (mode == QString("Effect"))
        return EffectControl;
    else if (mode == QString("GroupMaster"))
        return GroupMaster;
    else //if (mode == QString("Submaster"))
        return Submaster;
}

QString VCSlider::parameterRoleToString(ParameterRole role)
{
    switch (role)
    {
    case RoleDimmer:      return QStringLiteral("Dimmer");
    case RoleRed:         return QStringLiteral("Red");
    case RoleGreen:       return QStringLiteral("Green");
    case RoleBlue:        return QStringLiteral("Blue");
    case RoleWhite:       return QStringLiteral("White");
    case RoleCyan:        return QStringLiteral("Cyan");
    case RoleMagenta:     return QStringLiteral("Magenta");
    case RoleYellow:      return QStringLiteral("Yellow");
    case RoleAmber:       return QStringLiteral("Amber");
    case RoleUV:          return QStringLiteral("UV");
    case RolePan:         return QStringLiteral("Pan");
    case RoleTilt:        return QStringLiteral("Tilt");
    case RoleShutter:     return QStringLiteral("Shutter");
    case RoleGobo:        return QStringLiteral("Gobo");
    case RoleSpeed:       return QStringLiteral("Speed");
    case RoleEffect:      return QStringLiteral("Effect");
    case RoleBeam:        return QStringLiteral("Beam");
    case RoleMaintenance: return QStringLiteral("Maintenance");
    case RoleColour:      return QStringLiteral("Color");
    case RolePrism:       return QStringLiteral("Prism");
    case RoleGobo2:       return QStringLiteral("Gobo2");
    case RoleEffect2:     return QStringLiteral("Effect2");
    case RoleFocus:       return QStringLiteral("Focus");
    case RoleZoom:        return QStringLiteral("Zoom");
    }
    return QStringLiteral("Dimmer");
}

VCSlider::ParameterRole VCSlider::stringToParameterRole(const QString& s)
{
    if (s == QStringLiteral("Red"))         return RoleRed;
    if (s == QStringLiteral("Green"))       return RoleGreen;
    if (s == QStringLiteral("Blue"))        return RoleBlue;
    if (s == QStringLiteral("White"))       return RoleWhite;
    if (s == QStringLiteral("Cyan"))        return RoleCyan;
    if (s == QStringLiteral("Magenta"))     return RoleMagenta;
    if (s == QStringLiteral("Yellow"))      return RoleYellow;
    if (s == QStringLiteral("Amber"))       return RoleAmber;
    if (s == QStringLiteral("UV"))          return RoleUV;
    if (s == QStringLiteral("Pan"))         return RolePan;
    if (s == QStringLiteral("Tilt"))        return RoleTilt;
    if (s == QStringLiteral("Shutter"))     return RoleShutter;
    if (s == QStringLiteral("Gobo"))        return RoleGobo;
    if (s == QStringLiteral("Speed"))       return RoleSpeed;
    if (s == QStringLiteral("Effect"))      return RoleEffect;
    if (s == QStringLiteral("Beam"))        return RoleBeam;
    if (s == QStringLiteral("Maintenance")) return RoleMaintenance;
    if (s == QStringLiteral("Color"))       return RoleColour;
    if (s == QStringLiteral("Colour"))      return RoleColour;
    if (s == QStringLiteral("Prism"))       return RolePrism;
    if (s == QStringLiteral("Gobo2"))       return RoleGobo2;
    if (s == QStringLiteral("Effect2"))     return RoleEffect2;
    if (s == QStringLiteral("Focus"))       return RoleFocus;
    if (s == QStringLiteral("Zoom"))        return RoleZoom;
    return RoleDimmer;
}

int VCSlider::roleToChannelType(ParameterRole role)
{
    switch (role)
    {
    case RoleDimmer:      return QLCChannel::Intensity;
    case RoleRed:         return QLCChannel::Red;
    case RoleGreen:       return QLCChannel::Green;
    case RoleBlue:        return QLCChannel::Blue;
    case RoleWhite:       return QLCChannel::White;
    case RoleCyan:        return QLCChannel::Cyan;
    case RoleMagenta:     return QLCChannel::Magenta;
    case RoleYellow:      return QLCChannel::Yellow;
    case RoleAmber:       return QLCChannel::Amber;
    case RoleUV:          return QLCChannel::UV;
    case RolePan:         return QLCChannel::Pan;
    case RoleTilt:        return QLCChannel::Tilt;
    case RoleShutter:     return QLCChannel::Shutter;
    case RoleGobo:        return QLCChannel::Gobo;
    case RoleSpeed:       return QLCChannel::Speed;
    case RoleEffect:      return QLCChannel::Effect;
    case RoleBeam:        return QLCChannel::Beam;
    case RoleMaintenance: return QLCChannel::Maintenance;
    case RoleColour:      return QLCChannel::Colour;
    case RolePrism:       return QLCChannel::Prism;
    // Indexed roles — same group as their non-indexed counterpart.
    // The "which Nth occurrence" detail lives in roleToGroupIndex().
    case RoleGobo2:       return QLCChannel::Gobo;
    case RoleEffect2:     return QLCChannel::Effect;
    case RoleFocus:       return QLCChannel::Beam;
    case RoleZoom:        return QLCChannel::Beam;
    }
    return QLCChannel::Intensity;
}

int VCSlider::roleToGroupIndex(ParameterRole role)
{
    switch (role)
    {
    case RoleGobo2:    return 1; // 2nd Gobo
    case RoleEffect2:  return 1; // 2nd Effect
    case RoleZoom:     return 1; // 2nd Beam
    default:           return 0; // first occurrence (existing semantics)
    }
}

void VCSlider::setParameterRole(VCSlider::ParameterRole role)
{
    if (m_parameterRole == role) return;
    m_parameterRole = role;
    if (m_doc != NULL) m_doc->setModified();
    if (m_sliderMode == Parameter)
    {
        QMutexLocker locker(&m_levelValueMutex);
        m_levelValueChanged = true;
    }
}

VCSlider::ParameterRole VCSlider::parameterRole() const
{
    return m_parameterRole;
}

void VCSlider::setParameterControlByte(int byte)
{
    int b = (byte == QLCChannel::LSB) ? QLCChannel::LSB : QLCChannel::MSB;
    if (m_parameterControlByte == b) return;
    m_parameterControlByte = b;
    if (m_doc != NULL) m_doc->setModified();
    if (m_sliderMode == Parameter)
    {
        QMutexLocker locker(&m_levelValueMutex);
        m_levelValueChanged = true;
    }
}

int VCSlider::parameterControlByte() const
{
    return m_parameterControlByte;
}

void VCSlider::slotProgrammerSelectionChanged()
{
    // No-op by design: switching the programmer selection must NOT
    // auto-assert this slider's last value onto the new fixtures, or
    // moving from a "Reds at 200" group to an unrelated group would
    // stomp the latter to red. The user is in pickup mode — values
    // only apply when they actually move the slider/knob.
    Q_UNUSED(this);
}

void VCSlider::slotGrandMasterValueChanged(uchar value)
{
    if (m_sliderMode != GrandMaster || m_slider == NULL)
        return;
    m_slider->blockSignals(true);
    m_slider->setValue(value);
    m_slider->blockSignals(false);
    setTopLabelText(value);
}

VCSlider::SliderMode VCSlider::sliderMode() const
{
    return m_sliderMode;
}

void VCSlider::setSliderMode(SliderMode mode)
{
    Q_ASSERT(mode >= Level && mode <= GroupMaster);

    // Manage Doc::programmerSelectionChanged subscription on transitions
    // into and out of Parameter mode.
    if (m_sliderMode == Parameter && mode != Parameter)
        disconnect(m_doc, SIGNAL(programmerSelectionChanged()),
                   this, SLOT(slotProgrammerSelectionChanged()));
    else if (m_sliderMode != Parameter && mode == Parameter)
        connect(m_doc, SIGNAL(programmerSelectionChanged()),
                this, SLOT(slotProgrammerSelectionChanged()));

    // Mirror the global Grand Master value while in GrandMaster mode.
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (m_sliderMode == GrandMaster && mode != GrandMaster && iom != NULL)
        disconnect(iom, SIGNAL(grandMasterValueChanged(uchar)),
                   this, SLOT(slotGrandMasterValueChanged(uchar)));
    else if (m_sliderMode != GrandMaster && mode == GrandMaster && iom != NULL)
        connect(iom, SIGNAL(grandMasterValueChanged(uchar)),
                this, SLOT(slotGrandMasterValueChanged(uchar)));

    // A speed master slider follows its master moved elsewhere.
    SpeedMasters *sm = m_doc->speedMasters();
    if (m_sliderMode == SpeedMaster && mode != SpeedMaster)
    {
        disconnect(sm, &SpeedMasters::changed, this, &VCSlider::slotSpeedMasterChanged);
        holdSpeedMaster(false);
    }
    else if (m_sliderMode != SpeedMaster && mode == SpeedMaster)
        connect(sm, &SpeedMasters::changed, this, &VCSlider::slotSpeedMasterChanged);

    // A group master slider follows its master moved elsewhere.
    GroupMasters *gm = m_doc->groupMasters();
    if (m_sliderMode == GroupMaster && mode != GroupMaster)
        disconnect(gm, &GroupMasters::levelChanged, this, &VCSlider::slotGroupMasterLevel);
    else if (m_sliderMode != GroupMaster && mode == GroupMaster)
        connect(gm, &GroupMasters::levelChanged, this, &VCSlider::slotGroupMasterLevel);

    // An effect slider follows what plays (start, stop, selection).
    if (m_sliderMode == EffectControl && mode != EffectControl)
    {
        disconnect(VCEffectTracker::instance(m_doc), &VCEffectTracker::changed,
                   this, &VCSlider::slotEffectTrackerChanged);
        delete m_storeButton;
        m_storeButton = nullptr;
        m_effectTarget = VCEffectControl::Resolved();
        setToolTip(QString());
        setBottomLabelText(caption());
    }
    else if (m_sliderMode != EffectControl && mode == EffectControl)
        connect(VCEffectTracker::instance(m_doc), &VCEffectTracker::changed,
                this, &VCSlider::slotEffectTrackerChanged);

    m_sliderMode = mode;
    m_pickup.reset();           // a different control: a fresh wait

    if (mode == Level)
    {
        /* Set the slider range */
        if (m_slider)
        {
            m_slider->setRange(levelLowLimit(), levelHighLimit());
            m_slider->setValue(levelValue());
            if (m_widgetMode == WSlider)
                m_slider->setStyleSheet(CNG_DEFAULT_STYLE);
        }

        m_bottomLabel->show();
        if (m_cngType != ClickAndGoWidget::None)
        {
            setClickAndGoType(m_cngType);
            setupClickAndGoWidget();
            m_cngButton->show();
            if (m_slider)
                setClickAndGoWidgetFromLevel(m_slider->value());
        }

        if (m_doc->mode() == Doc::Operate)
            m_doc->masterTimer()->registerDMXSource(this);
    }
    else if (mode == Playback)
    {
        m_bottomLabel->show();
        m_cngButton->hide();
        m_monitorEnabled = false;

        uchar level = playbackValue();
        if (m_slider)
        {
            m_slider->setRange(0, UCHAR_MAX);
            m_slider->setValue(level);
            if (m_widgetMode == WSlider)
                m_slider->setStyleSheet(CNG_DEFAULT_STYLE);
        }
        slotSliderMoved(level);

        if (m_doc->mode() == Doc::Operate)
            m_doc->masterTimer()->registerDMXSource(this);
        setPlaybackFunction(this->m_playbackFunction);
    }
    else if (mode == Submaster)
    {
        m_monitorEnabled = false;
        setPlaybackFunction(Function::invalidId());

        if (m_slider)
        {
            m_slider->setRange(0, UCHAR_MAX);
            m_slider->setValue(levelValue());
            if (m_widgetMode == WSlider)
                m_slider->setStyleSheet(submasterStyleSheet);
        }
        if (m_doc->mode() == Doc::Operate)
            m_doc->masterTimer()->unregisterDMXSource(this);
    }
    else if (mode == Parameter)
    {
        m_monitorEnabled = false;
        m_cngType = ClickAndGoWidget::None;
        if (m_cngButton)
            m_cngButton->hide();
        if (m_slider)
        {
            m_slider->setRange(0, UCHAR_MAX);
            m_slider->setValue(levelValue());
            if (m_widgetMode == WSlider)
                m_slider->setStyleSheet(CNG_DEFAULT_STYLE);
        }
        m_bottomLabel->show();

        if (m_doc->mode() == Doc::Operate)
            m_doc->masterTimer()->registerDMXSource(this);
    }
    else if (mode == GrandMaster)
    {
        m_monitorEnabled = false;
        m_cngType = ClickAndGoWidget::None;
        if (m_cngButton)
            m_cngButton->hide();
        if (m_slider)
        {
            m_slider->setRange(0, UCHAR_MAX);
            m_slider->blockSignals(true);
            m_slider->setValue(iom != NULL ? iom->grandMasterValue() : UCHAR_MAX);
            m_slider->blockSignals(false);
            if (m_widgetMode == WSlider)
                m_slider->setStyleSheet(CNG_DEFAULT_STYLE);
        }
        m_bottomLabel->show();
        // GrandMaster writes go through InputOutputMap directly, so no
        // DMXSource registration needed.
    }
    else if (mode == GroupMaster)
    {
        m_monitorEnabled = false;
        m_cngType = ClickAndGoWidget::None;
        if (m_cngButton)
            m_cngButton->hide();
        if (m_slider)
        {
            m_slider->setRange(0, UCHAR_MAX);
            if (m_widgetMode == WSlider)
                m_slider->setStyleSheet(submasterStyleSheet);
        }
        m_bottomLabel->show();
        showGroupMaster();
        // Not a DMX source: it sets the group's level when moved.
        m_doc->masterTimer()->unregisterDMXSource(this);
    }
    else if (mode == SpeedMaster)
    {
        m_monitorEnabled = false;
        m_cngType = ClickAndGoWidget::None;
        if (m_cngButton)
            m_cngButton->hide();
        if (m_slider)
        {
            m_slider->setRange(0, UCHAR_MAX);
            if (m_widgetMode == WSlider)
                m_slider->setStyleSheet(CNG_DEFAULT_STYLE);
        }
        m_bottomLabel->show();
        holdSpeedMaster(true);
        showSpeedMaster();
        // Not a DMX source: it sets the master when moved, nothing per tick.
        m_doc->masterTimer()->unregisterDMXSource(this);
    }
    else if (mode == EffectControl)
    {
        m_monitorEnabled = false;
        m_cngType = ClickAndGoWidget::None;
        if (m_cngButton)
            m_cngButton->hide();
        if (m_slider)
        {
            m_slider->setRange(0, UCHAR_MAX);
            if (m_widgetMode == WSlider)
                m_slider->setStyleSheet(CNG_DEFAULT_STYLE);
        }
        m_bottomLabel->show();
        if (m_storeButton == nullptr)
        {
            m_storeButton = new QToolButton(this);
            m_storeButton->setObjectName(QStringLiteral("vcSliderStore"));
            m_storeButton->setText(tr("Store"));
            m_storeButton->setToolTip(tr("Keep the value in the effect (its palette): otherwise it "
                                         "goes when the effect stops"));
            m_storeButton->setStyle(AppUtil::saneStyle());
            layout()->addWidget(m_storeButton);
            layout()->setAlignment(m_storeButton, Qt::AlignHCenter);
            connect(m_storeButton, &QToolButton::clicked, this, [this]() { storeEffectControl(); });
            m_storeButton->setEnabled(m_doc->mode() == Doc::Operate);
            m_storeButton->show();
        }
        showEffectControl();
        // Not a DMX source: it sets the effect when moved, nothing per tick.
        m_doc->masterTimer()->unregisterDMXSource(this);
    }
}

/*****************************************************************************
 * Effect control
 *****************************************************************************/

void VCSlider::setEffectControl(const VCEffectControl &control)
{
    m_effectControl = control;
    if (m_sliderMode == EffectControl)
        showEffectControl();
}

void VCSlider::slotEffectTrackerChanged()
{
    if (m_sliderMode == EffectControl)
        showEffectControl();
}

void VCSlider::showEffectControl()
{
    m_effectTarget = m_effectControl.resolve(m_doc);
    const VCEffectControl::Role role = m_effectControl.role;
    if (m_slider != NULL && m_slider->isSliderDown() == false)
    {
        m_slider->blockSignals(true);
        m_slider->setValue(VCEffectControl::sliderValue(m_doc, m_effectTarget, role));
        m_slider->blockSignals(false);
    }
    m_topLabel->setText(VCEffectControl::valueText(m_doc, m_effectTarget, role));
    emit valueChanged(m_topLabel->text());

    const QString target = m_effectTarget.kind == VCEffectControl::Resolved::None
                           ? tr("no effect") : m_effectTarget.name;
    const QString what = tr("%1 · %2").arg(target, VCEffectControl::roleName(role));
    setBottomLabelText(caption().isEmpty() ? what : tr("%1\n%2").arg(caption(), what));
    setToolTip(what);
    if (m_storeButton != nullptr)
        m_storeButton->setVisible(m_effectTarget.kind != VCEffectControl::Resolved::None);
}

void VCSlider::applyEffectControl(int value)
{
    if (VCEffectControl::apply(m_doc, m_effectTarget, m_effectControl.role, value))
        m_topLabel->setText(VCEffectControl::valueText(m_doc, m_effectTarget, m_effectControl.role));
}

bool VCSlider::storeEffectControl()
{
    if (m_sliderMode != EffectControl)
        return false;
    return VCEffectControl::store(m_doc, m_effectTarget);
}

/*****************************************************************************
 * Speed master
 *****************************************************************************/

void VCSlider::setGroupMaster(quint32 groupId)
{
    m_groupMasterId = groupId;
    if (m_sliderMode == GroupMaster)
        showGroupMaster();
}

void VCSlider::showGroupMaster()
{
    const FixtureGroup *grp = m_doc->fixtureGroup(m_groupMasterId);
    if (m_slider)
    {
        const QSignalBlocker block(m_slider);
        m_slider->setValue(grp != nullptr ? grp->masterLevel() : UCHAR_MAX);
    }
    if (m_slider)
        setTopLabelText(m_slider->value());
    setToolTip(grp != nullptr ? tr("Group master: %1").arg(grp->name())
                              : tr("Group master: no group (Properties chooses one)"));
}

void VCSlider::slotGroupMasterLevel(quint32 groupId, uchar)
{
    if (m_sliderMode == GroupMaster && groupId == m_groupMasterId && m_slider != nullptr
        && !m_slider->isSliderDown())
        showGroupMaster();
}

void VCSlider::setSpeedMaster(int index)
{
    index = qBound(0, index, SpeedMasters::MaxCount - 1);
    if (index == m_speedMaster)
        return;
    const bool held = m_speedMasterHeld;
    holdSpeedMaster(false);
    m_speedMaster = index;
    if (held)
        holdSpeedMaster(true);
    if (m_sliderMode == SpeedMaster)
        showSpeedMaster();
}

void VCSlider::setSpeedControl(SpeedControl control)
{
    m_speedControl = control;
    if (m_sliderMode == SpeedMaster)
        showSpeedMaster();
}

void VCSlider::setTempoRange(int minBpm, int maxBpm)
{
    minBpm = qBound(1, minBpm, 998);
    maxBpm = qBound(minBpm + 1, maxBpm, 999);
    m_tempoMin = minBpm;
    m_tempoMax = maxBpm;
    if (m_sliderMode == SpeedMaster)
        showSpeedMaster();
}

void VCSlider::holdSpeedMaster(bool on)
{
    if (on == m_speedMasterHeld)
        return;
    m_speedMasterHeld = on;
    m_doc->speedMasters()->hold(m_speedMaster, on);
}

uchar VCSlider::speedMasterSliderValue() const
{
    const SpeedMasters *sm = m_doc->speedMasters();
    if (m_speedControl == SpeedRate)
        return uchar(qBound(0.0, qRound(sm->rate(m_speedMaster) * 127.5) * 1.0, 255.0));
    const double bpm = sm->setBpm(m_speedMaster);
    return uchar(qBound(0.0, qRound(SCALE(bpm, double(m_tempoMin), double(m_tempoMax), 0.0, 255.0)) * 1.0, 255.0));
}

QString VCSlider::speedMasterValueText() const
{
    const SpeedMasters *sm = m_doc->speedMasters();
    if (sm->mode(m_speedMaster) == SpeedMasters::Follow)
        return tr("n/a");
    if (sm->isPaused(m_speedMaster))
        return tr("paused");
    if (m_speedControl == SpeedRate)
        return tr("%1 %").arg(qRound(sm->rate(m_speedMaster) * 100));
    return tr("%1 BPM").arg(sm->setBpm(m_speedMaster), 0, 'f', sm->setBpm(m_speedMaster) < 100 ? 1 : 0);
}

void VCSlider::applySpeedMaster(uchar value)
{
    SpeedMasters *sm = m_doc->speedMasters();
    // A following master runs on what it follows: nothing to set.
    if (sm->mode(m_speedMaster) == SpeedMasters::Follow)
        return;
    if (m_speedControl == SpeedRate)
    {
        // The middle is 100 %: snap there, as a controller's Rate fader.
        double rate = value / 127.5;
        if (qAbs(rate - 1.0) < 0.02)
            rate = 1.0;
        if (!qFuzzyCompare(rate, sm->rate(m_speedMaster)))
            sm->setRate(m_speedMaster, rate);
    }
    else
    {
        const double bpm = qRound((SCALE(double(value), 0.0, 255.0, double(m_tempoMin), double(m_tempoMax))) * 10) / 10.0;
        if (!qFuzzyCompare(bpm, sm->setBpm(m_speedMaster)))
            sm->setBpm(m_speedMaster, bpm);
    }
}

void VCSlider::showSpeedMaster()
{
    if (m_slider == NULL)
        return;
    const SpeedMasters *sm = m_doc->speedMasters();
    if (m_slider->isSliderDown() == false)
    {
        m_slider->blockSignals(true);
        m_slider->setValue(speedMasterSliderValue());
        m_slider->blockSignals(false);
    }
    m_topLabel->setText(speedMasterValueText());
    emit valueChanged(m_topLabel->text());
    setToolTip(tr("%1 — %2").arg(sm->assignmentName(SpeedMasters::Master1 + m_speedMaster),
                                 m_speedControl == SpeedRate ? tr("rate") : tr("tempo")));
}

void VCSlider::slotSpeedMasterChanged(int index)
{
    if (m_sliderMode == SpeedMaster && index == m_speedMaster)
        showSpeedMaster();
}

/*****************************************************************************
 * Level
 *****************************************************************************/

void VCSlider::addLevelChannel(quint32 fixture, quint32 channel)
{
    LevelChannel lch(fixture, channel);

    if (m_levelChannels.contains(lch) == false)
    {
        m_levelChannels.append(lch);
        std::sort(m_levelChannels.begin(), m_levelChannels.end());
    }
}

void VCSlider::removeLevelChannel(quint32 fixture, quint32 channel)
{
    LevelChannel lch(fixture, channel);
    m_levelChannels.removeAll(lch);
}

void VCSlider::clearLevelChannels()
{
    m_levelChannels.clear();
}

QList <VCSlider::LevelChannel> VCSlider::levelChannels()
{
    return m_levelChannels;
}

void VCSlider::setLevelLowLimit(uchar value)
{
    m_levelLowLimit = value;
    m_pickup.reset();
    if (m_cngWidget != NULL)
        m_cngWidget->setLevelLowLimit(value);
}

uchar VCSlider::levelLowLimit() const
{
    return m_levelLowLimit;
}

void VCSlider::setLevelHighLimit(uchar value)
{
    m_levelHighLimit = value;
    m_pickup.reset();
    if (m_cngWidget != NULL)
        m_cngWidget->setLevelHighLimit(value);
}

uchar VCSlider::levelHighLimit() const
{
    return m_levelHighLimit;
}

void VCSlider::setChannelsMonitorEnabled(bool enable)
{
    m_monitorEnabled = enable;

    if (m_resetButton != NULL)
    {
        disconnect(m_resetButton, SIGNAL(clicked(bool)),
                this, SLOT(slotResetButtonClicked()));
        delete m_resetButton;
        m_resetButton = NULL;
    }

    if (enable)
    {
        m_resetButton = new QToolButton(this);
        m_resetButton->setFixedSize(32, 32);
        m_resetButton->setIconSize(QSize(32, 32));
        m_resetButton->setStyle(AppUtil::saneStyle());
        m_resetButton->setIcon(QIcon(":/fileclose.png"));
        m_resetButton->setToolTip(tr("Reset channels override"));
        layout()->addWidget(m_resetButton);
        layout()->setAlignment(m_resetButton, Qt::AlignHCenter);

        connect(m_resetButton, SIGNAL(clicked(bool)),
                this, SLOT(slotResetButtonClicked()));
        m_resetButton->show();
        setSliderShadowValue(m_monitorValue);
    }
    else
    {
        setSliderShadowValue(-1);
    }
}

bool VCSlider::channelsMonitorEnabled() const
{
    return m_monitorEnabled;
}

void VCSlider::setLevelValue(uchar value, bool external)
{
    QMutexLocker locker(&m_levelValueMutex);
    const uchar was = m_levelValue;
    m_levelValue = CLAMP(value, levelLowLimit(), levelHighLimit());
    if (m_monitorEnabled == true)
        m_monitorValue = m_levelValue;
    if (m_slider->isSliderDown() || external)
    {
        m_levelValueChanged = true;
        /* Show only (S3): really moved -- a new value, by a hand on it or
           its input -- it is the show from now on. The same value again (a
           motor fader's echo, a surface re-syncing its page) stamps
           nothing; nor a rebuild or a trip to Design (no move at all). */
        if (m_levelValue != was)
            m_liveEpoch.store(GenericFader::stampEpoch(), std::memory_order_relaxed);
    }
}

uchar VCSlider::levelValue() const
{
    return m_levelValue;
}

void VCSlider::slotFixtureRemoved(quint32 fxi_id)
{
    QMutableListIterator <LevelChannel> it(m_levelChannels);
    while (it.hasNext() == true)
    {
        it.next();
        if (it.value().fixture == fxi_id)
            it.remove();
    }
}

void VCSlider::slotMonitorDMXValueChanged(int value)
{
    if (value == sliderValue())
        return;

    m_monitorValue = value;

    if (m_isOverriding == false)
    {
        {
            QMutexLocker locker(&m_levelValueMutex);
            m_levelValue = m_monitorValue;
        }

        if (m_slider)
            m_slider->blockSignals(true);
        setSliderValue(value, false);
        setTopLabelText(sliderValue());
        if (m_slider)
            m_slider->blockSignals(false);
    }
    setSliderShadowValue(value);
    updateFeedback();
}

void VCSlider::slotUniverseWritten(quint32 idx, const QByteArray &universeData)
{
    if (m_levelValueChanged)
        return;

    bool mixedDMXlevels = false;
    int monitorSliderValue = -1;
    QListIterator <LevelChannel> it(m_levelChannels);

    while (it.hasNext() == true)
    {
        LevelChannel lch(it.next());
        Fixture* fxi = m_doc->fixture(lch.fixture);
        if (fxi == NULL || !fxi->isPatched() || fxi->universe() != idx)
            continue;

        if (lch.channel >= fxi->channels() ||
            fxi->address() + lch.channel >= (quint32)universeData.length())
            continue;

        quint32 dmx_ch = fxi->address() + lch.channel;
        uchar chValue = universeData.at(dmx_ch);
        if (monitorSliderValue == -1)
        {
            monitorSliderValue = chValue;
            //qDebug() << "Monitor DMX value:" << monitorSliderValue << "level value:" << m_levelValue;
        }
        else
        {
            if (chValue != (uchar)monitorSliderValue)
            {
                mixedDMXlevels = true;
                // no need to proceed further as mixed values cannot
                // be represented by one single slider
                break;
            }
        }
    }

    // check if all the DMX channels controlled by this slider
    // have the same value. If so, move the widget slider or knob
    // to the detected position
    if (mixedDMXlevels == false &&
        monitorSliderValue != m_monitorValue)
    {
        emit monitorDMXValueChanged(monitorSliderValue);

        if (m_isOverriding == false)
        {
            // return here. At the next call of this method,
            // the monitor level will kick in
            return;
        }
    }
}

/*********************************************************************
 * Click & Go
 *********************************************************************/

void VCSlider::setClickAndGoType(ClickAndGoWidget::ClickAndGo type)
{
    m_cngType = type;
}

ClickAndGoWidget::ClickAndGo VCSlider::clickAndGoType() const
{
    return m_cngType;
}

void VCSlider::setupClickAndGoWidget()
{
    if (m_cngWidget != NULL)
    {
        qDebug() << Q_FUNC_INFO << "Level channel: " << m_levelChannels.size() << "type: " << m_cngType;
        if (m_cngType == ClickAndGoWidget::Preset && m_levelChannels.size() > 0)
        {
            LevelChannel lChan = m_levelChannels.first();
            Fixture *fxi = m_doc->fixture(lChan.fixture);
            if (fxi != NULL)
            {
                const QLCChannel *chan = fxi->channel(lChan.channel);
                m_cngWidget->setType(m_cngType, chan);
                m_cngWidget->setLevelLowLimit(this->levelLowLimit());
                m_cngWidget->setLevelHighLimit(this->levelHighLimit());
            }
        }
        else
            m_cngWidget->setType(m_cngType, NULL);
    }
}

ClickAndGoWidget *VCSlider::getClickAndGoWidget()
{
    return m_cngWidget;
}

void VCSlider::setClickAndGoWidgetFromLevel(uchar level)
{
    if (m_cngType == ClickAndGoWidget::None || m_cngWidget == NULL)
        return;

    if (m_cngType == ClickAndGoWidget::RGB || m_cngType == ClickAndGoWidget::CMY)
    {
        QPixmap px(42, 42);
        float f = 0;
        if (m_slider)
            f = SCALE(float(level), float(m_slider->minimum()),
                      float(m_slider->maximum()), float(0), float(200));

        if ((uchar)f == 0)
        {
            px.fill(Qt::black);
        }
        else
        {
            QColor modColor = m_cngRGBvalue.lighter((uchar)f);
            px.fill(modColor);
        }
        m_cngButton->setIcon(px);
    }
    else
        m_cngButton->setIcon(QPixmap::fromImage(m_cngWidget->getImageFromValue(level)));
}

void VCSlider::markPickedByHand()
{
    /* A Click & Go pick is a hand on the slider, like a drag: stamped after
       the new value is in, so a stopped slider (ALL OFF) comes back with the
       pick, never with the level it held before the stop. */
    QMutexLocker locker(&m_levelValueMutex);
    m_liveEpoch.store(GenericFader::stampEpoch(), std::memory_order_relaxed);
    m_levelValueChanged = true;
}

void VCSlider::slotClickAndGoLevelChanged(uchar level)
{
    setSliderValue(level, false, false);
    markPickedByHand();
    updateFeedback();

    QColor col = m_cngWidget->getColorAt(level);
    QPixmap px(42, 42);
    px.fill(col);
    m_cngButton->setIcon(px);
    m_levelValueChanged = true;
}

void VCSlider::slotClickAndGoColorChanged(QRgb color)
{
    QColor col(color);
    m_cngRGBvalue = col;
    QPixmap px(42, 42);
    px.fill(col);
    m_cngButton->setIcon(px);

    // place the slider half way to reach white@255 and black@0
    setSliderValue(128);
    markPickedByHand();
    updateFeedback();

    // let's force a value change to cover all the HTP/LTP cases
    m_levelValueChanged = true;
}

void VCSlider::slotClickAndGoLevelAndPresetChanged(uchar level, QImage img)
{
    setSliderValue(level, false, false);
    markPickedByHand();
    updateFeedback();

    QPixmap px = QPixmap::fromImage(img);
    m_cngButton->setIcon(px);
    m_levelValueChanged = true;
}

/*********************************************************************
 * Override reset button
 *********************************************************************/

void VCSlider::setOverrideResetKeySequence(const QKeySequence &keySequence)
{
    m_overrideResetKeySequence = QKeySequence(keySequence);
}

QKeySequence VCSlider::overrideResetKeySequence() const
{
    return m_overrideResetKeySequence;
}

void VCSlider::slotResetButtonClicked()
{
    m_isOverriding = false;
    if (m_resetButton != nullptr)
        m_resetButton->setStyleSheet(QString("QToolButton{ background: %1; }")
                                     .arg(m_slider->palette().window().color().name()));

    // request to delete all the active fader channels. Snapshot under the lock:
    // the MasterTimer thread may be inserting into m_fadersMap concurrently.
    QList<QSharedPointer<GenericFader> > faders;
    {
        QMutexLocker fLocker(&m_fadersMapMutex);
        faders = m_fadersMap.values();
    }
    foreach (QSharedPointer<GenericFader> fader, faders)
    {
        if (!fader.isNull())
            fader->removeAll();
    }
    updateOverrideFeedback(false);

    emit monitorDMXValueChanged(m_monitorValue);
}

void VCSlider::slotKeyPressed(const QKeySequence &keySequence)
{
    if (isEnabled() == false)
        return;

    if (m_overrideResetKeySequence == keySequence)
        slotResetButtonClicked();
    else if (m_playbackFlashKeySequence == keySequence)
        flashPlayback(true);
}

void VCSlider::slotKeyReleased(const QKeySequence &keySequence)
{
    if (m_playbackFlashKeySequence == keySequence && m_playbackIsFlashing)
        flashPlayback(false);
}

/*********************************************************************
 * Flash button
 *********************************************************************/

QKeySequence VCSlider::playbackFlashKeySequence() const
{
    return m_playbackFlashKeySequence;
}

void VCSlider::setPlaybackFlashKeySequence(const QKeySequence &keySequence)
{
    m_playbackFlashKeySequence = QKeySequence(keySequence);
}

void VCSlider::mousePressEvent(QMouseEvent *e)
{
    VCWidget::mousePressEvent(e);

    if (mode() != Doc::Design && e->button() == Qt::LeftButton &&
        m_flashButton && m_flashButton->isDown())
    {
        flashPlayback(true);
    }
}

void VCSlider::mouseReleaseEvent(QMouseEvent *e)
{
    if (mode() == Doc::Design)
    {
        VCWidget::mouseReleaseEvent(e);
    }
    else if (m_playbackIsFlashing)
    {
        flashPlayback(false);
    }
}

/*****************************************************************************
 * Playback
 *****************************************************************************/

void VCSlider::setPlaybackFunction(quint32 fid)
{
    Function* old = m_doc->function(m_playbackFunction);
    if (old != NULL)
    {
        /* Get rid of old function connections */
        disconnect(old, SIGNAL(running(quint32)),
                this, SLOT(slotPlaybackFunctionRunning(quint32)));
        disconnect(old, SIGNAL(stopped(quint32)),
                this, SLOT(slotPlaybackFunctionStopped(quint32)));
        disconnect(old, SIGNAL(attributeChanged(int, qreal)),
                this, SLOT(slotPlaybackFunctionIntensityChanged(int, qreal)));
        if (old->type() == Function::SceneType)
        {
            disconnect(old, SIGNAL(flashing(quint32,bool)),
                       this, SLOT(slotPlaybackFunctionFlashing(quint32,bool)));
        }
    }

    Function* function = m_doc->function(fid);
    if (function != NULL)
    {
        /* Connect to the new function */
        connect(function, SIGNAL(running(quint32)),
                this, SLOT(slotPlaybackFunctionRunning(quint32)));
        connect(function, SIGNAL(stopped(quint32)),
                this, SLOT(slotPlaybackFunctionStopped(quint32)));
        connect(function, SIGNAL(attributeChanged(int, qreal)),
                this, SLOT(slotPlaybackFunctionIntensityChanged(int, qreal)));
        if (function->type() == Function::SceneType)
        {
            connect(function, SIGNAL(flashing(quint32,bool)),
                    this, SLOT(slotPlaybackFunctionFlashing(quint32,bool)));
        }

        m_playbackFunction = fid;
    }
    else
    {
        /* No function attachment */
        m_playbackFunction = Function::invalidId();
    }
}

quint32 VCSlider::playbackFunction() const
{
    return m_playbackFunction;
}

void VCSlider::setPlaybackValue(uchar value)
{
    if (m_externalMovement == true || value == m_playbackValue)
        return;

    QMutexLocker locker(&m_playbackValueMutex);
    m_playbackValue = value;
    m_playbackChangeCounter = 5;
    /* Show only (S3): a new value is a move -- by a hand, its input, or an
       audio bar (then the audio widget's session) -- and what it starts is
       stamped with it, not with when the tick gets to it (R6-5). */
    m_liveEpoch.store(GenericFader::stampEpoch(), std::memory_order_relaxed);
}

uchar VCSlider::playbackValue() const
{
    return m_playbackValue;
}

void VCSlider::notifyFunctionStarting(quint32 fid, qreal functionIntensity, bool excludeMonitored)
{
    Q_UNUSED(excludeMonitored)

    if (mode() == Doc::Design || sliderMode() != Playback)
        return;

    if (fid == playbackFunction())
        return;

    if (m_slider != NULL)
    {
        int value = SCALE(1.0 - functionIntensity, 0, 1.0,
                          m_slider->minimum(), m_slider->maximum());
        if (m_slider->value() > value)
        {
            m_externalMovement = true;
            m_slider->setValue(value);
            m_externalMovement = false;

            Function* function = m_doc->function(m_playbackFunction);
            if (function != NULL)
            {
                qreal pIntensity = qreal(value) / qreal(UCHAR_MAX);
                adjustFunctionIntensity(function, pIntensity * intensity());
                if (value == 0 && !function->stopped())
                    function->stop(functionParent());
            }
        }
    }
}

bool VCSlider::playbackFlashEnable() const
{
    return m_playbackFlashEnable;
}

void VCSlider::setPlaybackFlashEnable(bool enable)
{
    m_playbackFlashEnable = enable;

    if (enable == false && m_flashButton != NULL)
    {
        delete m_flashButton;
        m_flashButton = NULL;
    }
    else if (enable == true && m_flashButton == NULL)
    {
        m_flashButton = new FlashButton(this);
        m_flashButton->setIconSize(QSize(32, 32));
        m_flashButton->setStyle(AppUtil::saneStyle());
        m_flashButton->setIcon(QIcon(":/flash.png"));
        m_flashButton->setToolTip(tr("Flash Function"));
        layout()->addWidget(m_flashButton);
        layout()->setAlignment(m_flashButton, Qt::AlignHCenter);

        m_flashButton->show();
    }
}

void VCSlider::flashPlayback(bool on)
{
    // Once each way: a pad sends its pressure as it's held, and a release
    // can come with nothing flashing. Neither is where to go back to.
    if (on == m_playbackIsFlashing)
        return;

    if (on)
        m_playbackFlashPreviousValue = m_playbackValue;
    m_playbackIsFlashing = on;

    setPlaybackValue(on ? UCHAR_MAX : m_playbackFlashPreviousValue);
}

void VCSlider::slotPlaybackFunctionRunning(quint32 fid)
{
    Q_UNUSED(fid);
}

void VCSlider::slotPlaybackFunctionStopped(quint32 fid)
{
    if (fid != playbackFunction())
        return;

    m_externalMovement = true;
    if (m_slider)
        m_slider->setValue(0);
    resetIntensityOverrideAttribute();
    updateFeedback();
    m_externalMovement = false;
}

void VCSlider::slotPlaybackFunctionIntensityChanged(int attrIndex, qreal fraction)
{
    //qDebug() << "Function intensity changed" << attrIndex << fraction << m_playbackChangeCounter;

    if (attrIndex != Function::Intensity || m_playbackChangeCounter)
        return;

    m_externalMovement = true;
    if (m_slider)
        m_slider->setValue(int(floor((qreal(m_slider->maximum()) * fraction) + 0.5)));
    updateFeedback();
    m_externalMovement = false;
}

void VCSlider::slotPlaybackFunctionFlashing(quint32 fid, bool flashing)
{
    if (fid != playbackFunction())
        return;

    m_externalMovement = true;
    if (m_slider)
        m_slider->setValue(flashing ? m_slider->maximum() : m_slider->minimum());
    updateFeedback();
    m_externalMovement = false;
}

FunctionParent VCSlider::functionParent() const
{
    return FunctionParent(FunctionParent::ManualVCWidget, id());
}

/*********************************************************************
 * Submaster
 *********************************************************************/

void VCSlider::emitSubmasterValue()
{
    Q_ASSERT(sliderMode() == Submaster);

    emit submasterValueChanged(SCALE(float(m_levelValue), float(0),
                float(UCHAR_MAX), float(0), float(1)) * intensity());
}

/*****************************************************************************
 * DMXSource
 *****************************************************************************/

void VCSlider::writeDMX(MasterTimer *timer, QList<Universe *> universes)
{
    if (sliderMode() == Level)
        writeDMXLevel(timer, universes);
    else if (sliderMode() == Playback)
        writeDMXPlayback(timer, universes);
    else if (sliderMode() == Parameter)
        writeDMXParameter(timer, universes);
}

void VCSlider::writeDMXLevel(MasterTimer *timer, QList<Universe *> universes)
{
    Q_UNUSED(timer);

    QMutexLocker locker(&m_levelValueMutex);

    /* Let go of by the emergency stop and not moved since: nothing written,
       every channel but pan and tilt let go of, once (the move rebuilds
       them: m_levelValueChanged). Pan and tilt are never let go of here,
       as Stop ALL leaves every head (FixtureRest): the slider's position
       channels stay where they are (an ordinary LTP one has normally left
       the fader already, its value held by the universe). */
    const quint32 stopped = m_stopSession.load(std::memory_order_relaxed);
    if (stopped != 0)
    {
        if (m_liveEpoch.load(std::memory_order_relaxed) < stopped)
        {
            if (m_stopLetGo == stopped)
                return;
            m_stopLetGo = stopped;
            Doc *doc = m_doc;
            QMutexLocker fLocker(&m_fadersMapMutex);
            for (const QSharedPointer<GenericFader> &fader : std::as_const(m_fadersMap))
                if (!fader.isNull())
                    fader->release([doc](const FadeChannel &fc) {
                        return !FixtureRest::holdsPosition(doc, fc.fixture(), fc.channel());
                    }, 0);
            return;
        }
        m_stopSession.store(0, std::memory_order_relaxed);
        m_stopLetGo = 0;
        m_levelValueChanged = true;
    }

    int r = 0, g = 0, b = 0, c = 0, m = 0, y = 0;

    if (m_cngType == ClickAndGoWidget::RGB)
    {
        float f = 0;
        if (m_slider)
            f = SCALE(float(m_levelValue), float(m_slider->minimum()),
                      float(m_slider->maximum()), float(0), float(200));

        if (uchar(f) != 0)
        {
            QColor modColor = m_cngRGBvalue.lighter(uchar(f));
            r = modColor.red();
            g = modColor.green();
            b = modColor.blue();
        }
    }
    else if (m_cngType == ClickAndGoWidget::CMY)
    {
        float f = 0;
        if (m_slider)
            f = SCALE(float(m_levelValue), float(m_slider->minimum()),
                      float(m_slider->maximum()), float(0), float(200));
        if (uchar(f) != 0)
        {
            QColor modColor = m_cngRGBvalue.lighter(uchar(f));
            c = modColor.cyan();
            m = modColor.magenta();
            y = modColor.yellow();
        }
    }

    if (m_levelValueChanged)
    {
        QListIterator <LevelChannel> it(m_levelChannels);
        while (it.hasNext() == true)
        {
            LevelChannel lch(it.next());
            Fixture *fxi = m_doc->fixture(lch.fixture);
            if (fxi == NULL)
                continue;

            quint32 universe = fxi->universe();
            if (universe >= quint32(universes.count()))
                continue;       // deleted with the light in it

            // Guard only the map lookup/insert; the fader QSharedPointer keeps
            // the entry alive for the per-channel work below without the lock.
            QSharedPointer<GenericFader> fader;
            {
                QMutexLocker fLocker(&m_fadersMapMutex);
                fader = m_fadersMap.value(universe, QSharedPointer<GenericFader>());
                if (fader.isNull())
                {
                    fader = universes[universe]->requestFader(m_monitorEnabled ? Universe::Override : Universe::Auto);
                    fader->setName(QStringLiteral("VC %1").arg(id()));     // WhyOn: the widget
                    fader->adjustIntensity(intensity());
                    m_fadersMap[universe] = fader;
                    if (m_monitorEnabled)
                    {
                        qDebug() << "VC slider monitor enabled";
                        fader->setMonitoring(true);
                        connect(fader.data(), SIGNAL(preWriteData(quint32,QByteArray)),
                                this, SLOT(slotUniverseWritten(quint32,QByteArray)));
                    }
                }
            }

            // Show only: the slider's own stamp, on whatever fader it writes.
            fader->setLiveEpoch(m_liveEpoch.load(std::memory_order_relaxed));
            GenericFader::ChannelRef fc = fader->getChannelFader(m_doc, universes[universe], lch.fixture, lch.channel);
            if (fc->universe() == Universe::invalid())
            {
                fader->remove(fc.get());
                continue;
            }

            int chType = fc->flags();
            const QLCChannel *qlcch = fxi->channel(lch.channel);
            if (qlcch == NULL)
                continue;

            // set override flag if needed
            if (m_isOverriding)
                fc->addFlag(FadeChannel::Override);

            // request to autoremove LTP channels when set -- not on a
            // Show-only fixture: S0 builds its channels from scratch every
            // frame, so the slider keeps asserting what it holds there.
            if (qlcch->group() != QLCChannel::Intensity && (fxi->outputRules() & Fixture::ShowOnly) == 0)
                fc->addFlag(FadeChannel::AutoRemove);

            // Each channel's own: a dimmer after the colours is at the
            // slider's level, not at the last colour's
            uchar modLevel = m_levelValue;
            if (chType & FadeChannel::Intensity)
            {
                if (m_cngType == ClickAndGoWidget::RGB)
                {
                    if (qlcch->colour() == QLCChannel::Red)
                        modLevel = uchar(r);
                    else if (qlcch->colour() == QLCChannel::Green)
                        modLevel = uchar(g);
                    else if (qlcch->colour() == QLCChannel::Blue)
                        modLevel = uchar(b);
                }
                else if (m_cngType == ClickAndGoWidget::CMY)
                {
                    if (qlcch->colour() == QLCChannel::Cyan)
                        modLevel = uchar(c);
                    else if (qlcch->colour() == QLCChannel::Magenta)
                        modLevel = uchar(m);
                    else if (qlcch->colour() == QLCChannel::Yellow)
                        modLevel = uchar(y);
                }
            }

            fc->setStart(fc->current());
            fc->setTarget(modLevel);
            fc->setReady(false);
            fc->setElapsed(0);
            fc.release();

            CaptureManager *cm = m_doc->captureManager();
            if (cm != NULL && cm->isCapturing())
                cm->recordOverride(lch.fixture, lch.channel, modLevel, caption());

            //qDebug() << "VC Slider write channel" << fc->target();
        }
    }
    m_levelValueChanged = false;
}

/**
 * Walk a Color (wheel) channel's capabilities, find the preset whose
 * stored colour is nearest to @p target in plain Euclidean RGB, and
 * return its midpoint DMX value. Used to make RGB sliders also drive
 * fixtures that only have a colour wheel.
 */
static uchar nearestColorWheelValue(const QLCChannel *qch, const QColor &target)
{
    if (qch == NULL)
        return 0;
    int bestDist = INT_MAX;
    uchar bestValue = 0;
    for (QLCCapability *cap : qch->capabilities())
    {
        if (cap == NULL)
            continue;
        QVariantList resources = cap->resources();
        if (resources.isEmpty())
            continue;
        QColor c = resources.first().value<QColor>();
        if (!c.isValid())
            continue;
        int dr = c.red() - target.red();
        int dg = c.green() - target.green();
        int db = c.blue() - target.blue();
        int d = dr * dr + dg * dg + db * db;
        if (d < bestDist)
        {
            bestDist = d;
            bestValue = cap->middle();
        }
    }
    return bestValue;
}

void VCSlider::writeDMXParameter(MasterTimer *timer, QList<Universe *> universes)
{
    Q_UNUSED(timer);

    QMutexLocker locker(&m_levelValueMutex);
    if (!m_levelValueChanged)
        return;

    uchar value = m_levelValue;
    int chType = roleToChannelType(m_parameterRole);
    int controlByte = m_parameterControlByte;

    // RGB-W slider moves also feed Doc::m_programmerColor so that
    // fixtures with a colour wheel (but no individual RGB channels) can
    // follow what the user is asking for. The wheel write happens once
    // per fixture below.
    int primaryColour = QLCChannel::NoColour;
    switch (chType)
    {
    case QLCChannel::Red:   primaryColour = QLCChannel::Red;   break;
    case QLCChannel::Green: primaryColour = QLCChannel::Green; break;
    case QLCChannel::Blue:  primaryColour = QLCChannel::Blue;  break;
    case QLCChannel::White: primaryColour = QLCChannel::White; break;
    default: break;
    }
    const bool isRGBWRole = (primaryColour != QLCChannel::NoColour);
    if (isRGBWRole && controlByte == QLCChannel::MSB)
        m_doc->setProgrammerColorComponent(primaryColour, value);

    // Look-level routing: when the Programming canvas has a scene (or
    // specific palette) focused, route the edit to the palette's abstract
    // value rather than writing individual fixture channels. If taken,
    // skip the per-fixture DMX loop — the scene's runtime faders re-expand
    // the palette on the next tick, driving all fixture channels uniformly.
    // Sub-selection (pad cells) bypasses look routing so individual fixture
    // deviations still work at channel level.
    if (m_doc->programmerSubSelection().isEmpty() && controlByte == QLCChannel::MSB)
    {
        const int groupIndex = roleToGroupIndex(m_parameterRole);
        if (m_doc->routeProgrammerEditByChannelType(chType, groupIndex, value) != Function::invalidId())
        {
            m_levelValueChanged = false;
            return;
        }
    }

    QList<quint32> selection = m_doc->programmerSelection();
    // Pad-grid sub-selection: when non-empty, restrict writes to
    // only the fixtures the user picked via the pad matrix. Empty
    // sub-selection means "the whole programmer selection", which
    // is the default behavior.
    const QSet<quint32> sub = m_doc->programmerSubSelection();
    if (!sub.isEmpty())
    {
        QList<quint32> filtered;
        for (quint32 fid : selection)
        {
            if (sub.contains(fid))
                filtered.append(fid);
        }
        selection = filtered;
    }
    CaptureManager *cm = m_doc->captureManager();
    bool capturing = (cm != NULL && cm->isCapturing());

    auto writeChannel = [&](quint32 fid, Fixture *fxi, quint32 ch, uchar val)
    {
        quint32 universe = fxi->universe();
        if (universe >= (quint32)universes.size())
            return;

        QSharedPointer<GenericFader> fader;
        {
            QMutexLocker fLocker(&m_fadersMapMutex);
            fader = m_fadersMap.value(universe, QSharedPointer<GenericFader>());
            if (fader.isNull())
            {
                fader = universes[universe]->requestFader();
                fader->setName(QStringLiteral("VC %1").arg(id()));         // WhyOn: the widget
                fader->adjustIntensity(intensity());
                m_fadersMap[universe] = fader;
            }
        }
        fader->setLiveEpoch(m_liveEpoch.load(std::memory_order_relaxed));

        GenericFader::ChannelRef fc = fader->getChannelFader(m_doc, universes[universe],
                                                 fid, ch);
        if (fc->universe() == Universe::invalid())
        {
            fader->remove(fc.get());
            return;
        }

        // Non-intensity channels are LTP — auto-remove when this slider
        // stops asserting them so the rest of the show can take over
        // cleanly.
        const QLCChannel *qch = fxi->channel(ch);
        if (qch != NULL && qch->group() != QLCChannel::Intensity
            && (fxi->outputRules() & Fixture::ShowOnly) == 0)      // S0: kept asserting
            fc->addFlag(FadeChannel::AutoRemove);

        fc->setStart(fc->current());
        fc->setTarget(val);
        fc->setReady(false);
        fc->setElapsed(0);
        // routing the edit below may ask a universe for a fader: not while
        // holding this one, which that universe's thread may be waiting on
        fc.release();

        // Edit-routing: if a running Scene "owns" this (fid, ch),
        // mutate the scene in place — Scene::setValue injects into
        // its running fader, so the change is visible immediately
        // and the scene becomes the source on subsequent ticks. The
        // scene is added to Doc::editedSceneIds() and Save will
        // persist it. Otherwise (no owner), fall back to the
        // programmer values map for "save as new scene" on Save.
        if (m_doc->routeProgrammerEdit(fid, ch, val) == Function::invalidId())
            m_doc->setProgrammerValue(fid, ch, val);

        if (capturing)
            cm->recordOverride(fid, ch, val, caption());
    };

    for (quint32 fid : selection)
    {
        Fixture *fxi = m_doc->fixture(fid);
        if (fxi == NULL)
            continue;

        const int headCount = fxi->heads();
        const int groupIndex = roleToGroupIndex(m_parameterRole);
        for (int h = 0; h < headCount; ++h)
        {
            // For indexed-sibling roles (Gobo2, Effect2, Zoom) skip
            // the head-cache lookup entirely — that cache only knows
            // about the FIRST channel of each group, so head 0's Gobo
            // is what it'd return regardless of index.
            quint32 ch = QLCChannel::invalid();
            if (groupIndex == 0)
                ch = fxi->channelNumber(chType, controlByte, h);
            // QLCFixtureHead only caches Pan/Tilt/Intensity/PrimaryColour, so
            // Colour-wheel/Gobo/Speed/Effect/Beam/Shutter/Maintenance/Prism
            // come back invalid even when the channel exists. Fall back to the
            // mode-wide search before giving up. Single-head fallback only — for
            // multi-head fixtures the mode-level lookup would alias every head
            // to the same channel.
            if (ch == QLCChannel::invalid()
                && headCount == 1
                && fxi->fixtureMode() != NULL)
            {
                ch = fxi->fixtureMode()->channelNumberByGroupIndex(
                    static_cast<QLCChannel::Group>(chType),
                    groupIndex,
                    static_cast<QLCChannel::ControlByte>(controlByte));
            }
            if (ch != QLCChannel::invalid())
                writeChannel(fid, fxi, ch, value);
        }

        // RGB-W role → also drive a colour-wheel channel if present, so
        // a single fixture group can mix par-cans (RGB) and movers
        // (colour wheel) and they'll move together visually.
        if (isRGBWRole && fxi->fixtureMode() != NULL)
        {
            quint32 wheelCh = fxi->fixtureMode()->channelNumber(
                QLCChannel::Colour, QLCChannel::MSB);
            if (wheelCh != QLCChannel::invalid())
            {
                uchar wheelValue = nearestColorWheelValue(
                    fxi->channel(wheelCh), m_doc->programmerColor());
                writeChannel(fid, fxi, wheelCh, wheelValue);
            }
        }
    }
    m_levelValueChanged = false;
}

void VCSlider::writeDMXPlayback(MasterTimer* timer, QList<Universe *> ua)
{
    Q_UNUSED(ua);

    QMutexLocker locker(&m_playbackValueMutex);

    if (m_playbackChangeCounter == 0)
        return;

    Function* function = m_doc->function(m_playbackFunction);
    if (function == NULL || mode() == Doc::Design)
        return;

    uchar value = m_playbackValue;
    qreal pIntensity = qreal(value) / qreal(UCHAR_MAX);
    /* Show only (R6-5): starting the function again after a stop (All Off
       inside the five ticks) is not a move: it is as old as the last real
       move, so a stop's new session holds it until the slider moves. */
    GenericFader::StampScope lastMove(m_liveEpoch.load(std::memory_order_relaxed));

    if (value == 0)
    {
        // Make sure we ignore the fade out time
        if (function->stopped() == false)
        {
            function->stop(functionParent());
            resetIntensityOverrideAttribute();
        }
    }
    else
    {
        if (function->stopped() == true)
        {
#if 0 // temporarily revert #699 until a better solution is found
            // Since this function is started by a fader, its fade in time
            // is decided by the fader movement.
            function->start(timer, functionParent(),
                            0, 0, Function::defaultSpeed(), Function::defaultSpeed());
#endif
            function->start(timer, functionParent());
        }
        adjustFunctionIntensity(function, pIntensity * intensity());
        emit functionStarting(m_playbackFunction, pIntensity);
    }
    m_playbackChangeCounter--;
}

/*****************************************************************************
 * Top label
 *****************************************************************************/

void VCSlider::setTopLabelText(int value)
{
    QString text;

    if (m_sliderMode == SpeedMaster)
    {
        m_topLabel->setText(speedMasterValueText());
        emit valueChanged(m_topLabel->text());
        return;
    }
    if (m_sliderMode == EffectControl)
    {
        m_topLabel->setText(VCEffectControl::valueText(m_doc, m_effectTarget, m_effectControl.role));
        emit valueChanged(m_topLabel->text());
        return;
    }

    if (valueDisplayStyle() == ExactValue)
    {
        text = text.asprintf("%.3d", value);
    }
    else
    {

        float f = 0;
        if (m_slider)
            f = SCALE(float(value), float(m_slider->minimum()),
                      float(m_slider->maximum()), float(0), float(100));
        text = text.asprintf("%.3d%%", static_cast<int> (f));
    }
    m_topLabel->setText(text);
    emit valueChanged(text);
}

QString VCSlider::topLabelText()
{
    return m_topLabel->text();
}

/*****************************************************************************
 * Slider
 *****************************************************************************/

void VCSlider::setSliderValue(uchar value, bool scale, bool external)
{
    if (m_slider == NULL)
        return;

    float val = value;

    /* Scale from input value range to this slider's range */
    if (scale)
    {
        val = SCALE(float(value), float(0), float(UCHAR_MAX),
                float(m_slider->minimum()),
                float(m_slider->maximum()));
    }

    /* Request the UI to update */
    if (m_slider->isSliderDown() == false && val != m_slider->value())
       emit requestSliderUpdate(val);

    switch (sliderMode())
    {
        case Level:
        {
            if (m_monitorEnabled == true && m_isOverriding == false && m_slider->isSliderDown())
            {
                if (m_resetButton != nullptr)
                    m_resetButton->setStyleSheet(QString("QToolButton{ background: red; }"));
                m_isOverriding = true;
                updateOverrideFeedback(true);
            }
            setLevelValue(val, external);
            setClickAndGoWidgetFromLevel(val);
        }
        break;

        case Playback:
        {
            setPlaybackValue(value);
        }
        break;

        case Submaster:
        {
            setLevelValue(val);
            emitSubmasterValue();
        }
        break;

        case Parameter:
        {
            // Show-mode lock: drop programmer parameter writes while
            // locked. Selection navigation + Save/Revert/PadMode all
            // remain functional — only this slider's value-output is
            // suppressed. Keep m_levelValue updated for visual
            // tracking but don't flag dirty.
            if (m_doc->isShowLocked())
            {
                m_levelValue = uchar(val);
                break;
            }
            // setLevelValue tracks m_levelValue + m_levelValueChanged
            // which writeDMXParameter consumes on the next tick.
            setLevelValue(val, external);
        }
        break;

        case GrandMaster:
        {
            // The Grand Master is a show control: it works in Operate, where
            // the show lock now always is (Q80).
            InputOutputMap *iom = m_doc->inputOutputMap();
            if (iom != NULL && iom->grandMasterValue() != uchar(val))
                iom->setGrandMasterValue(uchar(val));
        }
        break;

        case SpeedMaster:
            applySpeedMaster(uchar(val));
        break;

        case EffectControl:
            applyEffectControl(int(val));
        break;

        case GroupMaster:
        {
            // A show control, as the Grand Master: it works in Operate.
            FixtureGroup *grp = m_doc->fixtureGroup(m_groupMasterId);
            if (grp != nullptr && grp->hasMaster())
                grp->setMasterLevel(uchar(val));
        }
        break;
    }
}

void VCSlider::setSliderShadowValue(int value)
{
    if (m_widgetMode == WSlider)
    {
        ClickAndGoSlider *sl = qobject_cast<ClickAndGoSlider*> (m_slider);
        if (sl != nullptr)
            sl->setShadowLevel(value);
    }
}

int VCSlider::sliderValue() const
{
    if (m_slider)
        return m_slider->value();

    return 0;
}

void VCSlider::setWidgetStyle(SliderWidgetStyle mode)
{
    if (mode == m_widgetMode)
        return;

    if (mode == WKnob)
    {
        qDebug() << "Switching to knob widget";
        disconnect(m_slider, SIGNAL(valueChanged(int)),
                this, SLOT(slotSliderMoved(int)));

        QLayoutItem* item;
        while ((item = m_hbox->takeAt(0)) != NULL)
        {
            delete item->widget();
            delete item;
        }

        m_slider = NULL;

        m_slider = new KnobWidget(this);
        m_slider->setEnabled(false);
        m_slider->setRange(levelLowLimit(), levelHighLimit());
        m_hbox->addWidget(m_slider);
        m_slider->show();
        connect(m_slider, SIGNAL(valueChanged(int)),
                this, SLOT(slotSliderMoved(int)));
    }
    else if (mode == WSlider)
    {
        qDebug() << "Switching to slider widget";
        disconnect(m_slider, SIGNAL(valueChanged(int)),
                this, SLOT(slotSliderMoved(int)));

        QLayoutItem* item;
        while ((item = m_hbox->takeAt(0)) != NULL)
        {
            delete item->widget();
            delete item;
        }

        m_slider = NULL;
        m_hbox->addStretch();
        m_slider = new ClickAndGoSlider(this);
        m_slider->setEnabled(false);
        m_slider->setRange(levelLowLimit(), levelHighLimit());
        m_hbox->addWidget(m_slider);
        m_slider->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
        m_slider->setMinimumWidth(32);
        m_slider->setMaximumWidth(80);
        m_slider->setStyleSheet(CNG_DEFAULT_STYLE);
        m_hbox->addStretch();
        m_slider->show();
        connect(m_slider, SIGNAL(valueChanged(int)),
                this, SLOT(slotSliderMoved(int)));
    }
    connect(this, SIGNAL(requestSliderUpdate(int)),
            m_slider, SLOT(setValue(int)));
    m_widgetMode = mode;
    update();
}

VCSlider::SliderWidgetStyle VCSlider::widgetStyle() const
{
    return m_widgetMode;
}

QString VCSlider::widgetStyleToString(VCSlider::SliderWidgetStyle style)
{
    if (style == VCSlider::WSlider)
        return QString("Slider");
    else if (style == VCSlider::WKnob)
        return QString("Knob");

    return QString();
}

VCSlider::SliderWidgetStyle VCSlider::stringToWidgetStyle(QString style)
{
    if (style == "Slider")
        return VCSlider::WSlider;
    else if (style == "Knob")
        return VCSlider::WKnob;

    return VCSlider::WSlider;
}

void VCSlider::updateFeedback()
{
    int fbv = 0;
    if (m_slider)
    {
        if (invertedAppearance() == true)
            fbv = m_slider->maximum() - m_slider->value() + m_slider->minimum();
        else
            fbv = m_slider->value();
        fbv = int(SCALE(float(fbv), float(m_slider->minimum()),
                        float(m_slider->maximum()), float(0), float(UCHAR_MAX)));
    }
    sendFeedback(fbv);
}

void VCSlider::updateOverrideFeedback(bool on)
{
    QSharedPointer<QLCInputSource> src = inputSource(overrideResetInputSourceId);
    if (!src.isNull() && src->isValid() == true)
        sendFeedback(src->feedbackValue(on ? QLCInputFeedback::UpperValue : QLCInputFeedback::LowerValue), overrideResetInputSourceId);
}

void VCSlider::slotSliderMoved(int value)
{
    /* Set text for the top label */
    setTopLabelText(value);

    /* Do the rest only if the slider is being moved by the user */
    if (m_slider->isSliderDown() == false)
        return;

    setSliderValue(value, false);

    /* A hazard on a Level slider stays off (board Q352/Q353): said, once
       in a while, never dark without a word. */
    if (m_sliderMode == Level && value > 0)
        if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
        {
            QSet<quint32> seen;
            for (const LevelChannel &lc : std::as_const(m_levelChannels))
                if (!seen.contains(lc.fixture))
                {
                    seen.insert(lc.fixture);
                    k->noteHandOnHazard(lc.fixture);
                }
        }

    updateFeedback();
}

/*****************************************************************************
 * Bottom label
 *****************************************************************************/
void VCSlider::setBottomLabelText(const QString& text)
{
    m_bottomLabel->setText(AppUtil::safeText(text));
}

QString VCSlider::bottomLabelText()
{
    return m_bottomLabel->text();
}

/*****************************************************************************
 * External input
 *****************************************************************************/

void VCSlider::slotInputValueChanged(quint32 universe, quint32 channel, uchar value)
{
    quint32 pagedCh = (page() << 16) | channel;

    /* The flash's release is always taken: its frame disabled or its page
       turned while the pad was held, the fader stayed at full. */
    if (value == 0 && m_playbackIsFlashing && acceptsInput() == false)
    {
        QSharedPointer<QLCInputSource> flash = inputSource(flashButtonInputSourceId);
        if (!flash.isNull() && flash->universe() == universe && flash->channel() == pagedCh)
            flashPlayback(false);
    }

    /* Don't let input data through in design mode or if disabled */
    if (acceptsInput() == false)
        return;

    if (checkInputSource(universe, pagedCh, value, sender(), sliderInputSourceId))
    {
        if (m_slider)
        {
            /* When 'values catching" is enabled, controllers that do not have motorized faders
             * can catch up with the current slider value by entering a certain threshold
             * or by 'surpassing' the current value */
            /* An inverted slider reads its fader upside down: the pick-up
             * judges the value the slider would take, against where the
             * slider is on the same 0..255 scale (so lowering a master is
             * lowering it, and an inverted slider at 0 is where its fader
             * is at the top). */
            value = uchar(pickupValue(value));

            /* An encoder (Relative / Encoder mode) has no position: its
             * value is the slider's own plus a step, so it never waits to
             * be picked up (it would wait for ever after a reset) */
            QSharedPointer<QLCInputSource> src = inputSource(sliderInputSourceId);
            const bool absolute = src.isNull() ||
                                  src->workingMode() == QLCInputSource::Absolute;
            /* What the fader is, as its surface type declares it (S2): the
               pick-up's rule follows it */
            m_pickup.setFact(m_doc->inputOutputMap()->faderFact(universe, channel));
            m_pickup.setMaster(isMasterMode());
            if ((!absolute || !picksUp()) && m_pickup.last() >= 0)
            {
                m_pickup.reset();       // made an encoder since: no wait left
                updatePickupHint();
            }

            if (picksUp() && absolute)
            {
                m_pickup.setSource(universe, pagedCh);   // another fader: start over
                bool sendBack = false;
                if (m_pickup.accept(value, pickupCurrent(), &sendBack) == false)
                {
                    /* A motor fader starts to wait: it is sent the slider's
                       value once and drives itself there */
                    if (sendBack)
                        updateFeedback();
                    updatePickupHint();
                    return;
                }
                updatePickupHint();
            }

            if (m_monitorEnabled == true && m_isOverriding == false)
            {
                m_resetButton->setStyleSheet(QString("QToolButton{ background: red; }"));
                m_isOverriding = true;
                updateOverrideFeedback(true);
            }

            setSliderValue(value, true, true);
        }
    }
    else if (checkInputSource(universe, pagedCh, value, sender(), overrideResetInputSourceId))
    {
        if (value > 0)
            slotResetButtonClicked();
    }
    else if (checkInputSource(universe, pagedCh, value, sender(), flashButtonInputSourceId))
    {
        flashPlayback(value ? true : false);
    }
}

void VCSlider::inputDeviceLost(quint32 universe)
{
    QSharedPointer<QLCInputSource> src = inputSource(sliderInputSourceId);
    if (!src.isNull() && src->universe() == universe)
    {
        /* Where the fader is now is not known: a replugged fader (and the
           state it dumps) waits to be picked up instead of jumping the
           level to wherever it was left. The level stays where it is. */
        m_pickup.reset();
        updatePickupHint();
    }
    QSharedPointer<QLCInputSource> flash = inputSource(flashButtonInputSourceId);
    if (!flash.isNull() && flash->universe() == universe && m_playbackIsFlashing)
        flashPlayback(false);
}

void VCSlider::adjustIntensity(qreal val)
{
    VCWidget::adjustIntensity(val);

    if (sliderMode() == Playback)
    {
        Function* function = m_doc->function(m_playbackFunction);
        if (function == NULL || mode() == Doc::Design)
            return;

        qreal pIntensity = qreal(m_playbackValue) / qreal(UCHAR_MAX);
        adjustFunctionIntensity(function, pIntensity * intensity());
    }
    else if (sliderMode() == Level)
    {
        // Snapshot under the lock: writeDMXLevel/writeDMXParameter insert into
        // m_fadersMap on the MasterTimer thread while this runs on the GUI thread.
        QList<QSharedPointer<GenericFader> > faders;
        {
            QMutexLocker fLocker(&m_fadersMapMutex);
            faders = m_fadersMap.values();
        }
        foreach (QSharedPointer<GenericFader> fader, faders)
        {
            if (!fader.isNull())
                fader->adjustIntensity(val);
        }
    }
}

/*****************************************************************************
 * Load & Save
 *****************************************************************************/

bool VCSlider::loadXML(QXmlStreamReader &root)
{
    bool visible = false;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    SliderMode sliderMode = Playback;
    QString str;

    if (root.name() != KXMLQLCVCSlider)
    {
        qWarning() << Q_FUNC_INFO << "Slider node not found";
        return false;
    }

    /* Widget commons */
    loadXMLCommon(root);

    QXmlStreamAttributes attrs = root.attributes();

    /* Widget style */
    if (attrs.hasAttribute(KXMLQLCVCSliderWidgetStyle))
        setWidgetStyle(stringToWidgetStyle(attrs.value(KXMLQLCVCSliderWidgetStyle).toString()));

    if (attrs.value(KXMLQLCVCSliderInvertedAppearance).toString() == "false")
        setInvertedAppearance(false);
    else
        setInvertedAppearance(true);

    /* Values catching */
    if (attrs.hasAttribute(KXMLQLCVCSliderCatchValues))
        setCatchValues(true);

    /* Children */
    while (root.readNextStartElement())
    {
        //qDebug() << "VC Slider tag:" << root.name();
        if (root.name() == KXMLQLCWindowState)
        {
            loadXMLWindowState(root, &x, &y, &w, &h, &visible);
            setGeometry(x, y, w, h);
        }
        else if (root.name() == KXMLQLCVCWidgetAppearance)
        {
            loadXMLAppearance(root);
        }
        else if (root.name() == KXMLQLCVCSliderMode)
        {
            QXmlStreamAttributes mAttrs = root.attributes();
            sliderMode = stringToSliderMode(root.readElementText());

            str = mAttrs.value(KXMLQLCVCSliderValueDisplayStyle).toString();
            setValueDisplayStyle(stringToValueDisplayStyle(str));

            if (mAttrs.hasAttribute(KXMLQLCVCSliderClickAndGoType))
            {
                str = mAttrs.value(KXMLQLCVCSliderClickAndGoType).toString();
                setClickAndGoType(ClickAndGoWidget::stringToClickAndGoType(str));
            }

            if (mAttrs.hasAttribute(KXMLQLCVCSliderLevelMonitor))
            {
                if (mAttrs.value(KXMLQLCVCSliderLevelMonitor).toString() == "false")
                    setChannelsMonitorEnabled(false);
                else
                    setChannelsMonitorEnabled(true);
            }
        }
        else if (root.name() == KXMLQLCVCSliderOverrideReset)
        {
            QString str = loadXMLSources(root, overrideResetInputSourceId);
            if (str.isEmpty() == false)
                m_overrideResetKeySequence = stripKeySequence(QKeySequence(str));
        }
        else if (root.name() == KXMLQLCVCSliderLevel)
        {
            loadXMLLevel(root);
        }
        else if (root.name() == KXMLQLCVCWidgetInput)
        {
            loadXMLInput(root);
        }
        else if (root.name() == KXMLQLCVCSliderPlayback)
        {
            loadXMLPlayback(root);
        }
        else if (root.name() == KXMLQLCVCSliderParameter)
        {
            QXmlStreamAttributes pAttrs = root.attributes();
            if (pAttrs.hasAttribute(KXMLQLCVCSliderParameterRole))
                setParameterRole(stringToParameterRole(
                    pAttrs.value(KXMLQLCVCSliderParameterRole).toString()));
            if (pAttrs.hasAttribute(KXMLQLCVCSliderParameterByte))
                setParameterControlByte(
                    pAttrs.value(KXMLQLCVCSliderParameterByte).toInt());
            root.skipCurrentElement();
        }
        else if (root.name() == KXMLQLCVCEffectControl)
        {
            m_effectControl.loadXML(root);
        }
        else if (root.name() == KXMLQLCVCSliderGroupMaster)
        {
            bool ok = false;
            const quint32 gid = root.attributes().value(KXMLQLCVCSliderGroupMasterGroup).toUInt(&ok);
            if (ok)
                setGroupMaster(gid);
            root.skipCurrentElement();
        }
        else if (root.name() == KXMLQLCVCSliderSpeedMaster)
        {
            QXmlStreamAttributes sAttrs = root.attributes();
            setSpeedMaster(sAttrs.value(KXMLQLCVCSliderSpeedMasterIndex).toInt() - 1);
            setSpeedControl(sAttrs.value(KXMLQLCVCSliderSpeedMasterControl) == QLatin1String("Tempo")
                            ? SpeedTempo : SpeedRate);
            if (sAttrs.hasAttribute(KXMLQLCVCSliderSpeedMasterMin))
                setTempoRange(sAttrs.value(KXMLQLCVCSliderSpeedMasterMin).toInt(),
                              sAttrs.value(KXMLQLCVCSliderSpeedMasterMax).toInt());
            root.skipCurrentElement();
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown slider tag:" << root.name().toString();
            root.skipCurrentElement();
        }
    }

    /* Set the mode last, after everything else has been set */
    setSliderMode(sliderMode);

    return true;
}

bool VCSlider::loadXMLLevel(QXmlStreamReader &level_root)
{
    QString str;

    if (level_root.name() != KXMLQLCVCSliderLevel)
    {
        qWarning() << Q_FUNC_INFO << "Slider level node not found";
        return false;
    }

    QXmlStreamAttributes attrs = level_root.attributes();

    /* Level low limit */
    str = attrs.value(KXMLQLCVCSliderLevelLowLimit).toString();
    setLevelLowLimit(str.toInt());

    /* Level high limit */
    str = attrs.value(KXMLQLCVCSliderLevelHighLimit).toString();
    setLevelHighLimit(str.toInt());

    /* Level value */
    str = attrs.value(KXMLQLCVCSliderLevelValue).toString();
    setLevelValue(str.toInt());

    QXmlStreamReader::TokenType tType = level_root.readNext();

    if (tType == QXmlStreamReader::EndElement)
    {
        level_root.readNext();
        return true;
    }

    if (tType == QXmlStreamReader::Characters)
        tType = level_root.readNext();

    // check if there is a Channel tag defined
    if (tType == QXmlStreamReader::StartElement)
    {
        /* Children */
        do
        {
            if (level_root.name() == KXMLQLCVCSliderChannel)
            {
                /* Fixture & channel */
                str = level_root.attributes().value(KXMLQLCVCSliderChannelFixture).toString();
                addLevelChannel(
                    static_cast<quint32>(str.toInt()),
                    static_cast<quint32> (level_root.readElementText().toInt()));
            }
            else
            {
                qWarning() << Q_FUNC_INFO << "Unknown slider level tag:" << level_root.name().toString();
                level_root.skipCurrentElement();
            }
        } while (level_root.readNextStartElement());
    }

    return true;
}

bool VCSlider::loadXMLPlayback(QXmlStreamReader &pb_root)
{
    if (pb_root.name() != KXMLQLCVCSliderPlayback)
    {
        qWarning() << Q_FUNC_INFO << "Slider playback node not found";
        return false;
    }

    /* Children */
    while (pb_root.readNextStartElement())
    {
        if (pb_root.name() == KXMLQLCVCSliderPlaybackFunction)
        {
            /* Function */
            setPlaybackFunction(pb_root.readElementText().toUInt());
        }
        else if (pb_root.name() == KXMLQLCVCSliderPlaybackFlash)
        {
            setPlaybackFlashEnable(true);
            QString str = loadXMLSources(pb_root, flashButtonInputSourceId);
            if (str.isEmpty() == false)
                m_playbackFlashKeySequence = stripKeySequence(QKeySequence(str));
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown slider playback tag:" << pb_root.name().toString();
            pb_root.skipCurrentElement();
        }
    }

    return true;
}

bool VCSlider::saveXML(QXmlStreamWriter *doc)
{
    QString str;

    Q_ASSERT(doc != NULL);

    /* VC Slider entry */
    doc->writeStartElement(KXMLQLCVCSlider);

    saveXMLCommon(doc);

    /* Widget style */
    doc->writeAttribute(KXMLQLCVCSliderWidgetStyle, widgetStyleToString(widgetStyle()));

    /* Inverted appearance */
    if (invertedAppearance() == true)
        doc->writeAttribute(KXMLQLCVCSliderInvertedAppearance, "true");
    else
        doc->writeAttribute(KXMLQLCVCSliderInvertedAppearance, "false");

    /* Values catching */
    if (catchValues() == true)
        doc->writeAttribute(KXMLQLCVCSliderCatchValues, "true");

    /* Window state */
    saveXMLWindowState(doc);

    /* Appearance */
    saveXMLAppearance(doc);

    /* External input */
    saveXMLInput(doc, inputSource(sliderInputSourceId));

    /* SliderMode */
    doc->writeStartElement(KXMLQLCVCSliderMode);

    /* Value display style */
    str = valueDisplayStyleToString(valueDisplayStyle());
    doc->writeAttribute(KXMLQLCVCSliderValueDisplayStyle, str);

    /* Click And Go type */
    str = ClickAndGoWidget::clickAndGoTypeToString(m_cngType);
    doc->writeAttribute(KXMLQLCVCSliderClickAndGoType, str);

    /* Monitor channels */
    if (sliderMode() == Level)
    {
        if (channelsMonitorEnabled() == true)
            doc->writeAttribute(KXMLQLCVCSliderLevelMonitor, "true");
        else
            doc->writeAttribute(KXMLQLCVCSliderLevelMonitor, "false");
    }

    doc->writeCharacters(sliderModeToString(m_sliderMode));

    /* End the <SliderMode> tag */
    doc->writeEndElement();

    if (sliderMode() == Level && channelsMonitorEnabled() == true)
    {
        doc->writeStartElement(KXMLQLCVCSliderOverrideReset);
        if (m_overrideResetKeySequence.toString().isEmpty() == false)
            doc->writeTextElement(KXMLQLCVCWidgetKey, m_overrideResetKeySequence.toString());
        saveXMLInput(doc, inputSource(overrideResetInputSourceId));
        doc->writeEndElement();
    }

    /* Level */
    doc->writeStartElement(KXMLQLCVCSliderLevel);
    /* Level low limit */
    doc->writeAttribute(KXMLQLCVCSliderLevelLowLimit, QString::number(levelLowLimit()));
    /* Level high limit */
    doc->writeAttribute(KXMLQLCVCSliderLevelHighLimit, QString::number(levelHighLimit()));
    /* Level value */
    doc->writeAttribute(KXMLQLCVCSliderLevelValue, QString::number(levelValue()));

    /* Level channels */
    QListIterator <LevelChannel> it(m_levelChannels);
    while (it.hasNext() == true)
    {
        LevelChannel lch(it.next());
        lch.saveXML(doc);
    }

    /* End the <Level> tag */
    doc->writeEndElement();

    /* Playback */
    doc->writeStartElement(KXMLQLCVCSliderPlayback);
    /* Playback function */
    doc->writeTextElement(KXMLQLCVCSliderPlaybackFunction, QString::number(playbackFunction()));

    if (sliderMode() == Playback && playbackFlashEnable() == true)
    {
        doc->writeStartElement(KXMLQLCVCSliderPlaybackFlash);
        if (m_playbackFlashKeySequence.toString().isEmpty() == false)
            doc->writeTextElement(KXMLQLCVCWidgetKey, m_playbackFlashKeySequence.toString());
        saveXMLInput(doc, inputSource(flashButtonInputSourceId));
        doc->writeEndElement();
    }

    /* End the <Playback> tag */
    doc->writeEndElement();

    /* Parameter mode */
    doc->writeStartElement(KXMLQLCVCSliderParameter);
    doc->writeAttribute(KXMLQLCVCSliderParameterRole,
                        parameterRoleToString(m_parameterRole));
    doc->writeAttribute(KXMLQLCVCSliderParameterByte,
                        QString::number(m_parameterControlByte));
    doc->writeEndElement();

    /* Effect mode (only when in it) */
    if (m_sliderMode == EffectControl)
        m_effectControl.saveXML(doc);

    /* Group master mode (only when in it) */
    if (m_sliderMode == GroupMaster)
    {
        doc->writeStartElement(KXMLQLCVCSliderGroupMaster);
        doc->writeAttribute(KXMLQLCVCSliderGroupMasterGroup, QString::number(m_groupMasterId));
        doc->writeEndElement();
    }

    /* Speed master mode (only when in it: older shows stay as they were) */
    if (m_sliderMode == SpeedMaster)
    {
        doc->writeStartElement(KXMLQLCVCSliderSpeedMaster);
        doc->writeAttribute(KXMLQLCVCSliderSpeedMasterIndex, QString::number(m_speedMaster + 1));
        doc->writeAttribute(KXMLQLCVCSliderSpeedMasterControl,
                            m_speedControl == SpeedTempo ? QStringLiteral("Tempo") : QStringLiteral("Rate"));
        if (m_speedControl == SpeedTempo)
        {
            doc->writeAttribute(KXMLQLCVCSliderSpeedMasterMin, QString::number(m_tempoMin));
            doc->writeAttribute(KXMLQLCVCSliderSpeedMasterMax, QString::number(m_tempoMax));
        }
        doc->writeEndElement();
    }

    /* End the <Slider> tag */
    doc->writeEndElement();

    return true;
}

/****************************************************************************
 * LevelChannel implementation
 ****************************************************************************/

VCSlider::LevelChannel::LevelChannel(quint32 fid, quint32 ch)
{
    this->fixture = fid;
    this->channel = ch;
}

VCSlider::LevelChannel::LevelChannel(const LevelChannel& lc)
{
    *this = lc;
}

VCSlider::LevelChannel &VCSlider::LevelChannel::operator=(const VCSlider::LevelChannel &lc)
{
    if (this != &lc)
    {
        this->fixture = lc.fixture;
        this->channel = lc.channel;
    }

    return *this;
}

bool VCSlider::LevelChannel::operator==(const LevelChannel& lc) const
{
    return (this->fixture == lc.fixture && this->channel == lc.channel);
}

bool VCSlider::LevelChannel::operator<(const LevelChannel& lc) const
{
    if (this->fixture < lc.fixture)
        return true;
    else if (this->fixture == lc.fixture && this->channel < lc.channel)
        return true;
    else
        return false;
}

void VCSlider::LevelChannel::saveXML(QXmlStreamWriter *doc) const
{
    Q_ASSERT(doc != NULL);

    doc->writeStartElement(KXMLQLCVCSliderChannel);

    doc->writeAttribute(KXMLQLCVCSliderChannelFixture,
                       QString::number(this->fixture));

    doc->writeCharacters(QString::number(this->channel));
    doc->writeEndElement();
}

void VCSlider::FlashButton::mousePressEvent(QMouseEvent *e)
{
    QToolButton::mousePressEvent(e);
    // ignore event so that it can be
    // forwarded to parent widget
    e->ignore();
}

void VCSlider::FlashButton::mouseReleaseEvent(QMouseEvent *e)
{
    QToolButton::mouseReleaseEvent(e);
    // ignore event so that it can be
    // forwarded to parent widget
    e->ignore();
}
