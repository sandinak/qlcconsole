/*
  Q Light Controller Plus
  vcbutton.cpp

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

#include <QStyleOptionButton>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QDialogButtonBox>
#include <QWidgetAction>
#include <QColorDialog>
#include <QImageReader>
#include <QInputDialog>
#include <QFileDialog>
#include <QPaintEvent>
#include <QMimeData>
#include <QDataStream>
#include <QMouseEvent>
#include <QMessageBox>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QComboBox>
#include <QDateTime>
#include <QByteArray>
#include <QSettings>
#include <QPainter>
#include <QString>
#include <QLabel>
#include <QDebug>
#include <QEvent>
#include <QTimer>

#include <functional>
#include <QBrush>
#include <QStyle>
#include <QMenu>
#include <QSize>
#include <QPen>

#if defined(WIN32) || defined(Q_OS_WIN)
 #include <QStyleFactory>
#endif

#include "qlcinputsource.h"
#include "qlcchannel.h"
#include "qlcmacros.h"
#include "qlcfile.h"
#include "collection.h"
#include "scene.h"
#include "fixture.h"
#include "fixturegroup.h"

#include "vcbuttonproperties.h"
#include "vcpropertieseditor.h"
#include "virtualconsole.h"
#include "chaseraction.h"
#include "mastertimer.h"
#include "vcsoloframe.h"
#include "showtreecontroller.h"
#include "hitmap.h"
#include "teachinglog.h"
#include "effectscriptrunner.h"
#include "vcbutton.h"
#include "controlmap.h"
#include "blackoutkeyguard.h"
#include "function.h"
#include "apputil.h"
#include "chaser.h"
#include "doc.h"
#include "fixturerest.h"
#include "showcontrol.h"
#include "lastlookeffect.h"
#include "showmanager.h"

const QSize VCButton::defaultSize(QSize(50, 50));

/*****************************************************************************
 * Initialization
 *****************************************************************************/

VCButton::VCButton(QWidget* parent, Doc* doc) : VCWidget(parent, doc)
    , m_iconPath()
    , m_selectionMode(SelectReplace)
    , m_blackoutFadeOutTime(0)
    , m_startupIntensityEnabled(false)
    , m_startupIntensity(1.0)
    , m_flashOverrides(false)
    , m_flashForceLTP(false)
{
    /* Set the class name "VCButton" as the object name as well */
    setObjectName(VCButton::staticMetaObject.className());

    /* No function is initially attached to the button */
    m_function = Function::invalidId();
    m_armedHit = Function::invalidId();

    setType(VCWidget::ButtonWidget);
    // Hits dragged from the Show Tree (Q154).
    setAcceptDrops(true);
    setCaption(QString());
    setState(Inactive);
    setAction(Toggle);
    setFrameStyle(KVCFrameStyleNone);

    /* Menu actions */
    m_chooseIconAction = new QAction(QIcon(":/image.png"), tr("Choose…"),
                                     this);
    m_chooseIconAction->setShortcut(QKeySequence("SHIFT+C"));

    m_resetIconAction = new QAction(QIcon(":/undo.png"), tr("None"), this);
    m_resetIconAction->setShortcut(QKeySequence("SHIFT+ALT+C"));

    connect(m_chooseIconAction, SIGNAL(triggered(bool)),
            this, SLOT(slotChooseIcon()));
    connect(m_resetIconAction, SIGNAL(triggered(bool)),
            this, SLOT(slotResetIcon()));

    /* Initial size */
    QSettings settings;
    QVariant var = settings.value(SETTINGS_BUTTON_SIZE);
    if (var.isValid() == true)
        resize(var.toSize());
    else
        resize(defaultSize);

    var = settings.value(SETTINGS_BUTTON_STATUSLED);
    if (var.isValid() == true && var.toBool() == true)
        m_ledStyle = true;
    else
        m_ledStyle = false;

    setStyle(AppUtil::saneStyle());

    /* Listen to function removals */
    connect(m_doc, SIGNAL(functionRemoved(quint32)),
            this, SLOT(slotFunctionRemoved(quint32)));
}

VCButton::~VCButton()
{
}

void VCButton::setID(quint32 id)
{
    VCWidget::setID(id);

    if (caption().isEmpty())
        setCaption(tr("Button %1").arg(id));
}

/*****************************************************************************
 * Clipboard
 *****************************************************************************/

VCWidget* VCButton::createCopy(VCWidget* parent) const
{
    Q_ASSERT(parent != NULL);

    VCButton* button = new VCButton(parent, m_doc);
    if (button->copyFrom(this) == false)
    {
        delete button;
        button = NULL;
    }

    return button;
}

bool VCButton::copyFrom(const VCWidget* widget)
{
    const VCButton* button = qobject_cast <const VCButton*> (widget);
    if (button == NULL)
        return false;

    /* Copy button-specific stuff */
    setIconPath(button->iconPath());
    setKeySequence(button->keySequence());
    setFunction(button->function());
    setHits(button->hits());
    setSamePlace(button->samePlace());
    enableStartupIntensity(button->isStartupIntensityEnabled());
    setStartupIntensity(button->startupIntensity());
    setStopAllFadeOutTime(button->stopAllFadeTime());
    setSelectionFixtures(button->selectionFixtures());
    setSelectionGroups(button->selectionGroups());
    setSelectionMode(button->selectionMode());
    m_padMode = button->padMode();
    m_padRow = button->padRow();
    m_padCol = button->padCol();
    setAction(button->action());
    m_state = button->m_state;

    m_flashForceLTP = button->flashForceLTP();
    m_flashOverrides = button->flashOverrides();

    /* Copy common stuff */
    return VCWidget::copyFrom(widget);
}

/*****************************************************************************
 * Properties
 *****************************************************************************/

void VCButton::editProperties()
{
    VCButtonProperties prop(this, m_doc);
    if (prop.exec() == QDialog::Accepted)
        m_doc->setModified();
}

/*****************************************************************************
 * Background color
 *****************************************************************************/

void VCButton::setBackgroundImage(const QString& path)
{
    m_bgPixmap = QPixmap(path);
    m_backgroundImage = path;
    m_doc->setModified();
    update();
}

void VCButton::setBackgroundColor(const QColor& color)
{
    QPalette pal = palette();

    m_hasCustomBackgroundColor = true;
    m_backgroundImage = QString();
    pal.setColor(QPalette::Button, color);
    setPalette(pal);

    m_doc->setModified();
}

void VCButton::resetBackgroundColor()
{
    QColor fg;

    m_hasCustomBackgroundColor = false;
    m_backgroundImage = QString();

    /* Store foreground color */
    if (m_hasCustomForegroundColor == true)
        fg = palette().color(QPalette::ButtonText);

    /* Reset the whole palette to application palette */
    setPalette(QApplication::palette());

    /* Restore foreground color */
    if (fg.isValid() == true)
    {
        QPalette pal = palette();
        pal.setColor(QPalette::ButtonText, fg);
        setPalette(pal);
    }

    m_doc->setModified();
}

QColor VCButton::backgroundColor() const
{
    return palette().color(QPalette::Button);
}

/*****************************************************************************
 * Foreground color
 *****************************************************************************/

void VCButton::setForegroundColor(const QColor& color)
{
    QPalette pal = palette();

    m_hasCustomForegroundColor = true;

    pal.setColor(QPalette::WindowText, color);
    pal.setColor(QPalette::ButtonText, color);
    setPalette(pal);

    m_doc->setModified();
}

void VCButton::resetForegroundColor()
{
    QColor bg;

    m_hasCustomForegroundColor = false;

    /* Store background color */
    if (m_hasCustomBackgroundColor == true)
        bg = palette().color(QPalette::Button);

    /* Reset the whole palette to application palette */
    setPalette(QApplication::palette());

    /* Restore background color */
    if (bg.isValid() == true)
        setBackgroundColor(bg);

    m_doc->setModified();
}

QColor VCButton::foregroundColor() const
{
    return palette().color(QPalette::ButtonText);
}

/*****************************************************************************
 * Button icon
 *****************************************************************************/

QString VCButton::iconPath() const
{
    return m_iconPath;
}

void VCButton::setIconPath(const QString& iconPath)
{
    m_iconPath = iconPath;

    updateIcon();
    m_doc->setModified();
    update();
}

void VCButton::slotChooseIcon()
{
    /* No point coming here if there is no VC */
    VirtualConsole *vc = VirtualConsole::instance();
    if (vc == NULL)
        return;

    QString formats;
    QListIterator <QByteArray> it(QImageReader::supportedImageFormats());
    while (it.hasNext() == true)
        formats += QString("*.%1 ").arg(QString(it.next()).toLower());

    QString path;
    path = QFileDialog::getOpenFileName(this, tr("Select button icon"),
                                        iconPath(), tr("Images (%1)").arg(formats));
    if (path.isEmpty() == false)
    {
        foreach (VCWidget *widget, vc->selectedWidgets())
        {
            VCButton *button = qobject_cast<VCButton*> (widget);
            if (button != NULL)
                button->setIconPath(path);
        }
    }
}

void VCButton::updateIcon()
{
    if (m_action == Blackout)
    {
        m_icon = QIcon(":/blackout.png");
        m_iconSize = QSize(26, 26);
    }
    else if (m_action == StopAll)
    {
        m_icon = QIcon(":/panic.png");
        m_iconSize = QSize(26, 26);
    }
    else if (iconPath().isEmpty() == false)
    {
        m_icon = QIcon(iconPath());
        m_iconSize = QSize(26, 26);
    }
    else
    {
        m_icon = QIcon();
        m_iconSize = QSize(-1, -1);
    }
}

void VCButton::slotResetIcon()
{
    setIconPath(QString());
    update();
}

/*****************************************************************************
 * Function attachment
 *****************************************************************************/

void VCButton::setFunction(quint32 fid)
{
    // Another function given: the button no longer fires its hits.
    if (!m_hits.isEmpty() && fid != m_function)
    {
        bool ours = false;
        for (quint32 h : m_hits)
            ours = ours || fid == m_doc->showTree()->lookFunction(h);
        if (!ours)
            setHits(QList<quint32>());
    }
    attachFunction(fid);
}

void VCButton::attachFunction(quint32 fid)
{
    Function* old = m_doc->function(m_function);
    if (old != NULL)
    {
        /* Get rid of old function connections */
        disconnect(old, SIGNAL(running(quint32)),
                this, SLOT(slotFunctionRunning(quint32)));
        disconnect(old, SIGNAL(stopped(quint32)),
                this, SLOT(slotFunctionStopped(quint32)));
        disconnect(old, SIGNAL(flashing(quint32,bool)),
                this, SLOT(slotFunctionFlashing(quint32,bool)));
    }

    Function* function = m_doc->function(fid);
    if (function != NULL)
    {
        /* Connect to the new function */
        connect(function, SIGNAL(running(quint32)),
                this, SLOT(slotFunctionRunning(quint32)));
        connect(function, SIGNAL(stopped(quint32)),
                this, SLOT(slotFunctionStopped(quint32)));
        connect(function, SIGNAL(flashing(quint32,bool)),
                this, SLOT(slotFunctionFlashing(quint32,bool)));

        m_function = fid;
        setToolTip(function->name());
    }
    else
    {
        /* No function attachment */
        m_function = Function::invalidId();
        setToolTip(QString());
    }
}

quint32 VCButton::function() const
{
    return m_function;
}

void VCButton::setHit(quint32 hitId)
{
    setHits(hitId == Function::invalidId() ? QList<quint32>() : QList<quint32>({ hitId }));
}

void VCButton::setHits(const QList<quint32> &hitIds)
{
    ShowTreeController *st = m_doc->showTree();
    QList<quint32> hits;
    for (quint32 h : hitIds)
        if (h != Function::invalidId() && !hits.contains(h))
            hits << h;
    if (m_hits.isEmpty() && !hits.isEmpty())
    {
        connect(st, &ShowTreeController::changed, this, &VCButton::slotShowTreeChanged);
        connect(st, &ShowTreeController::hitArmingChanged, this, &VCButton::slotShowTreeChanged);
    }
    else if (!m_hits.isEmpty() && hits.isEmpty())
    {
        disconnect(st, &ShowTreeController::changed, this, &VCButton::slotShowTreeChanged);
        disconnect(st, &ShowTreeController::hitArmingChanged, this, &VCButton::slotShowTreeChanged);
        m_armedHit = Function::invalidId();
        update();
    }
    const bool changed = m_hits != hits;
    m_hits = hits;
    slotShowTreeChanged();
    // Show checks (Q157): overrides, shared places, dead hits.
    if (changed)
    {
        HitMap::watch(m_doc);
        HitMap::refreshChecks(m_doc);
    }
}

bool VCButton::addHits(const QList<quint32> &hitIds)
{
    QList<quint32> hits = m_hits;
    for (quint32 h : hitIds)
        if (m_doc->showTree()->isLook(h) && !hits.contains(h))
            hits << h;
    if (hits == m_hits)
        return false;
    if (m_action != Toggle && m_action != Flash)
        setAction(Toggle);
    setHits(hits);
    return true;
}

void VCButton::prepareHitPress()
{
    m_together.clear();
    const ShowTreeController *st = m_doc->showTree();
    const QList<quint32> tier = st->armedTier(m_hits);
    if (tier.count() < 2 || m_samePlace == SamePlaceUnset)
        return;
    if (m_samePlace == StepThrough)
    {
        const quint32 pick = tier.at(m_hitStep % tier.count());
        ++m_hitStep;
        const quint32 fid = st->lookFunction(pick);
        if (fid != m_function)
            attachFunction(fid);
        m_armedHit = pick;
        update();
        return;
    }
    for (quint32 h : tier)
    {
        const quint32 fid = st->lookFunction(h);
        if (fid != m_function && fid != Function::invalidId())
            m_together << fid;
    }
}

void VCButton::together(int op)
{
    for (quint32 fid : m_together)
        if (Function *f = m_doc->function(fid))
        {
            if (op == 1)
            {
                adjustFunctionIntensity(f, intensity());
                f->start(m_doc->masterTimer(), functionParent());
            }
            else if (op == 2)
            {
                adjustFunctionIntensity(f, intensity());
                f->flash(m_doc->masterTimer(), flashOverrides(), flashForceLTP());
            }
            else if (op == 3)
                f->unFlash(m_doc->masterTimer());
            else
                f->stop(functionParent());
        }
    if (op == 0 || op == 3)
        m_together.clear();
}

bool VCButton::armedOverrides() const
{
    if (m_armedHit == Function::invalidId() || m_hits.count() < 2)
        return false;
    const ShowTreeController *st = m_doc->showTree();
    for (quint32 h : m_hits)
        if (h != m_armedHit && st->isHitArmed(h) && st->hitOverrides(m_armedHit, h))
            return true;
    return false;
}

bool VCButton::addHitsAsking(const QList<quint32> &hitIds, QWidget *parent)
{
    QList<quint32> hits = m_hits;
    int same = m_samePlace;
    if (!HitMap::askToAdd(m_doc, hits, same, hitIds, parent) && same == m_samePlace)
        return false;
    m_samePlace = SamePlace(same);
    if (m_action != Toggle && m_action != Flash)
        setAction(Toggle);
    setHits(hits);
    m_doc->setModified();
    return true;
}

const char *VCButton::hitMimeType()
{
    // ShowTreeView::cueMimeType(): its cue rows, hits among them.
    return "application/x-qlcconsole-showtree-cues";
}

void VCButton::slotShowTreeChanged()
{
    if (m_hits.isEmpty())
        return;
    // The hit gone (deleted, maybe to come back on undo) or none armed: the
    // button keeps its hits and fires nothing meanwhile.
    const ShowTreeController *st = m_doc->showTree();
    const quint32 armed = st->armedHit(m_hits);
    const quint32 fid = armed == Function::invalidId() ? Function::invalidId() : st->lookFunction(armed);
    if (fid != m_function)
    {
        // What it held leaves with its place (Q154): let go over its fade out.
        if (state() == Active && m_armedHit != armed && m_armedHit != Function::invalidId())
        {
            if (Function *held = m_doc->function(m_function))
            {
                if (m_action == Flash)
                    held->unFlash(m_doc->masterTimer());
                else if (m_action == Toggle)
                    held->stop(functionParent());
                together(m_action == Flash ? 3 : 0);
                resetIntensityOverrideAttribute();
            }
            setState(Inactive);
        }
        attachFunction(fid);
    }
    m_armedHit = armed;
    const ShowTree::Cue *c = armed == Function::invalidId() ? nullptr : st->cue(armed);
    if (c != nullptr && m_hits.count() == 1)
    {
        if (const Function *f = m_doc->function(fid))
            setToolTip(f->name());     // renamed
    }
    else if (c != nullptr)
        setToolTip(tr("%1, %2 (%n hit(s) on this button)", "", int(m_hits.count()))
                   .arg(c->name, st->hitPlace(armed)));
    else
        setToolTip(tr("No hit armed now: the button does nothing here"));
    update();
}

void VCButton::adjustFunctionIntensity(Function *f, qreal value)
{
    qreal finalValue = isStartupIntensityEnabled() ? startupIntensity() * value : value;

    VCWidget::adjustFunctionIntensity(f, finalValue);
}

void VCButton::notifyFunctionStarting(quint32 fid, qreal intensity, bool excludeMonitored)
{
    Q_UNUSED(intensity);

    if (mode() == Doc::Design)
        return;

    if (fid == m_function || m_function == Function::invalidId())
        return;

    if (excludeMonitored)
    {
        // stop the controlled Function only if actively started
        // by this Button or if monitoring the startup Function
        if (m_state != Active && m_function != m_doc->startupFunction())
            return;
    }

    if (action() == VCButton::Toggle)
    {
        Function *f = m_doc->function(m_function);
        if (f != NULL)
        {
            f->stop(functionParent());
            resetIntensityOverrideAttribute();
        }
    }
}

void VCButton::slotFunctionRemoved(quint32 fid)
{
    /* Invalidate the button's function if it's the one that was removed */
    if (fid == m_function)
    {
        attachFunction(Function::invalidId());
        resetIntensityOverrideAttribute();
        // A hit's Collection rebuilt: the button takes the new one.
        slotShowTreeChanged();
    }
}

/*****************************************************************************
 * Button state
 *****************************************************************************/

VCButton::ButtonState VCButton::state() const
{
    return m_state;
}

void VCButton::setState(ButtonState state)
{
    if (state == m_state)
        return;

    m_state = state;

    emit stateChanged(m_state);

    updateFeedback();

    update();
}

void VCButton::updateState()
{
    ButtonState state = Inactive;

    if (m_action == Blackout)
    {
        if (m_doc->inputOutputMap()->blackout())
            state = Active;
    }
    else if (m_action == Toggle)
    {
        Function* function = m_doc->function(m_function);
        if (function != NULL && function->isRunning())
            state = Active;
    }

    if (m_state != state)
        setState(state);
}

/*****************************************************************************
 * Key sequence handler
 *****************************************************************************/

void VCButton::setKeySequence(const QKeySequence& keySequence)
{
    m_keySequence = QKeySequence(keySequence);
}

QKeySequence VCButton::keySequence() const
{
    return m_keySequence;
}

void VCButton::slotKeyPressed(const QKeySequence& keySequence)
{
    if (acceptsInput() == false)
        return;

    if (m_keySequence == keySequence)
    {
        /* A Blackout button's own key is a Blackout key (Q369): held where
           the Blackout key guard says, as the Control Map's keys are. */
        ControlMap *cm = m_action == Blackout ? m_doc->controlMap() : nullptr;
        if (cm != nullptr)
        {
            cm->blackoutGuard()->press(QStringLiteral("vc:%1:key").arg(id()), 0xFFFFFFFF,
                                       keySequence.toString(QKeySequence::NativeText));
            return;
        }
        pressFunction();
    }
}

void VCButton::slotKeyReleased(const QKeySequence& keySequence)
{
    /* A Blackout key's release is matched on the key alone (Q369 review):
       the press drops Ctrl and the release keeps every modifier, and a
       modifier let go first changes it -- a release lost there would let
       a tap black out the show and leave the key dead. Before the
       acceptsInput() check: a release is always safe, and one dropped in
       Design would leave the key down. */
    if (m_action == Blackout && m_doc->controlMap() != nullptr && !m_keySequence.isEmpty()
        && !keySequence.isEmpty() && m_keySequence[0].key() == keySequence[0].key())
    {
        m_doc->controlMap()->blackoutGuard()->release(QStringLiteral("vc:%1:key").arg(id()));
        return;
    }

    /* A Flash's too: its frame disabled or its page turned while the key was
       down, the release was dropped and the light stayed on. */
    if (m_keySequence == keySequence && (m_action == Flash || acceptsInput()))
        releaseFunction();
}

void VCButton::slotModeChanged(Doc::Mode mode)
{
    /* Design with a Flash held (a key, a pad, the mouse): its release does
       nothing there, and the light would stay on. */
    if (mode == Doc::Design && m_action == Flash && state() == Active)
        releaseFunction();
    VCWidget::slotModeChanged(mode);
}

void VCButton::updateFeedback()
{
    //if (m_state == Monitoring)
    //    return;

    QSharedPointer<QLCInputSource> src = inputSource();
    if (src.isNull() || !src->isValid())
        return;

    // SaveProgrammer / RevertProgrammer LED follows dirty state, not
    // m_state: blink while dirty, off when clean. The blink phase is
    // toggled by the timer in slotProgrammerDirtyBlink().
    if (m_action == SaveProgrammer || m_action == RevertProgrammer)
    {
        const bool dirty = (m_doc != NULL && m_doc->isProgrammerDirty());
        const QLCInputFeedback::FeedbackType type =
            (dirty && m_dirtyBlinkPhase) ? QLCInputFeedback::UpperValue
                                         : QLCInputFeedback::LowerValue;
        sendFeedback(src->feedbackValue(type), src, src->feedbackExtraParams(type));
        return;
    }

    if (m_state == Inactive)
        sendFeedback(src->feedbackValue(QLCInputFeedback::LowerValue), src, src->feedbackExtraParams(QLCInputFeedback::LowerValue));
    else if (m_state == Monitoring)
        sendFeedback(src->feedbackValue(QLCInputFeedback::MonitorValue), src, src->feedbackExtraParams(QLCInputFeedback::MonitorValue));
    else
        sendFeedback(src->feedbackValue(QLCInputFeedback::UpperValue), src, src->feedbackExtraParams(QLCInputFeedback::UpperValue));
}

/*****************************************************************************
 * External input
 *****************************************************************************/

void VCButton::slotInputValueChanged(quint32 universe, quint32 channel, uchar value)
{
    /* A Blackout key's release goes to the guard whatever the mode (Q369
       review): held in Operate and let go in Design, a dropped release
       would leave the key down and dead. A release is always safe. */
    if (m_action == Blackout && value == 0 && m_doc->controlMap() != nullptr)
    {
        QSharedPointer<QLCInputSource> src = inputSource();
        if (!src.isNull() && src->isValid() && src->universe() == universe
            && (src->channel() & 0xFFFF) == (channel & 0xFFFF))
            m_doc->controlMap()->blackoutGuard()->release(QStringLiteral("vc:%1").arg(id()));
    }

    /* A Flash's release too, from the control that holds it: its frame
       disabled or its page turned meanwhile, the light stayed on. */
    if (m_action == Flash && value == 0 && state() == Active && m_flashHeldFrom == universe && !acceptsInput())
    {
        QSharedPointer<QLCInputSource> src = inputSource();
        if (!src.isNull() && src->isValid() && src->universe() == universe
            && (src->channel() & 0xFFFF) == (channel & 0xFFFF))
            releaseFunction();
    }

    /* Don't let input data through in design mode or if disabled */
    if (acceptsInput() == false)
        return;

    if (checkInputSource(universe, (page() << 16) | channel, value, sender()))
    {
        /* A device that came back dumps its state: a "pressed" with no
           release from this control first is not the operator's (phase R;
           an unwanted press live is worse than a missed one). */
        ControlMap *cm = m_doc->controlMap();
        if (cm != nullptr
            && cm->isTriggerDump(universe, channel, value,
                                 caption().isEmpty() ? tr("a Virtual Console button") : caption()))
            return;

        /* Played from a board, a Blackout button is a Blackout key: the
           Blackout key guard's (Q369), held for a second in Operate by
           default; its release lets go of an arming. A click on the
           screen acts at once, as the toolbar's Blackout. */
        if (m_action == Blackout && cm != nullptr)
        {
            BlackoutKeyGuard *guard = cm->blackoutGuard();
            const QString source = QStringLiteral("vc:%1").arg(id());
            if (value > 0)
                guard->press(source, universe, caption().isEmpty() ? tr("the Blackout button") : caption());
            else
            {
                guard->release(source);
                updateFeedback();
            }
            return;
        }
        if (m_action == Flash)
        {
            // Keep the button depressed only while the external button is kept down.
            // Raise the button when the external button is raised.
            if (state() == Inactive && value > 0)
            {
                pressFunction();
                if (state() == Active)
                    m_flashHeldFrom = universe;
            }
            else if (state() == Active && value == 0)
            {
                releaseFunction();
                m_flashHeldFrom = 0xFFFFFFFF;
            }
        }
        else
        {
            if (value > 0)
            {
                // Only toggle when the external button is pressed.
                pressFunction();
            }
            else
            {
                // Work around the "internal" feedback of some controllers
                // by updating feedback state after button release.
                updateFeedback();
            }
        }
    }
}

void VCButton::inputDeviceLost(quint32 universe)
{
    /* Its release will never come: the flash goes off as if the button
       were let go (phase R). */
    if (m_flashHeldFrom != universe)
        return;
    m_flashHeldFrom = 0xFFFFFFFF;
    if (m_action == Flash && state() == Active)
        releaseFunction();
}

/*****************************************************************************
 * Button action
 *****************************************************************************/

void VCButton::setAction(Action action)
{
    // Blackout signal connection
    if (m_action == Blackout && action != Blackout)
        disconnect(m_doc->inputOutputMap(), SIGNAL(blackoutChanged(bool)),
                this, SLOT(slotBlackoutChanged(bool)));
    else if (m_action != Blackout && action == Blackout)
        connect(m_doc->inputOutputMap(), SIGNAL(blackoutChanged(bool)),
                this, SLOT(slotBlackoutChanged(bool)));

    // Programmer selection signal connection
    if (m_action == SelectFixtures && action != SelectFixtures)
        disconnect(m_doc, SIGNAL(programmerSelectionChanged()),
                   this, SLOT(slotProgrammerSelectionChanged()));
    else if (m_action != SelectFixtures && action == SelectFixtures)
        connect(m_doc, SIGNAL(programmerSelectionChanged()),
                this, SLOT(slotProgrammerSelectionChanged()));

    // PadModeSelect → padModeChanged subscription. Functor-style
    // connect (compile-time type-checked) — the old SIGNAL/SLOT
    // string macros silently fail on enum types whose qualifier
    // doesn't normalize identically between signal-side and slot-side.
    if (m_action == PadModeSelect && action != PadModeSelect)
        disconnect(m_doc, &Doc::padModeChanged,
                   this, &VCButton::slotPadModeChanged);
    else if (m_action != PadModeSelect && action == PadModeSelect)
        connect(m_doc, &Doc::padModeChanged,
                this, &VCButton::slotPadModeChanged);

    // FixturePadCell → selection + sub-selection + pad-mode subscriptions.
    // Pad-mode change uses a lambda since the existing slot has a
    // different signature and is also reused for the other two signals.
    if (m_action == FixturePadCell && action != FixturePadCell)
    {
        disconnect(m_doc, &Doc::programmerSelectionChanged,
                   this, &VCButton::slotProgrammerSubSelectionChanged);
        disconnect(m_doc, &Doc::programmerSubSelectionChanged,
                   this, &VCButton::slotProgrammerSubSelectionChanged);
        disconnect(m_doc, &Doc::padModeChanged, this, nullptr);
    }
    else if (m_action != FixturePadCell && action == FixturePadCell)
    {
        connect(m_doc, &Doc::programmerSelectionChanged,
                this, &VCButton::slotProgrammerSubSelectionChanged);
        connect(m_doc, &Doc::programmerSubSelectionChanged,
                this, &VCButton::slotProgrammerSubSelectionChanged);
        connect(m_doc, &Doc::padModeChanged,
                this, [this](Doc::PadMode){ slotProgrammerSubSelectionChanged(); });
    }

    // SaveProgrammer / RevertProgrammer share the same dirty-state
    // subscription + blink machinery — both LEDs follow the dirty
    // flag, both buttons need to flip on/off in sync with it.
    auto wantsDirtyTracking = [](Action a) {
        return a == SaveProgrammer || a == RevertProgrammer;
    };
    const bool wasTracking = wantsDirtyTracking(m_action);
    const bool willTrack   = wantsDirtyTracking(action);

    if (wasTracking && !willTrack)
    {
        disconnect(m_doc, SIGNAL(programmerDirtyChanged(bool)),
                   this, SLOT(slotProgrammerDirtyChanged(bool)));
        if (m_dirtyBlinkTimer != nullptr)
            m_dirtyBlinkTimer->stop();
    }
    else if (!wasTracking && willTrack)
    {
        connect(m_doc, SIGNAL(programmerDirtyChanged(bool)),
                this, SLOT(slotProgrammerDirtyChanged(bool)));
        if (m_dirtyBlinkTimer == nullptr)
        {
            m_dirtyBlinkTimer = new QTimer(this);
            m_dirtyBlinkTimer->setInterval(500);
            connect(m_dirtyBlinkTimer, SIGNAL(timeout()),
                    this, SLOT(slotProgrammerDirtyBlink()));
        }
    }

    // SuspendTimeline / FollowTimecode → follow the global ShowManager state so
    // the button LED reflects whether the timeline is suspended / following.
    if (ShowManager::instance() != NULL)
    {
        if (m_action == SuspendTimeline && action != SuspendTimeline)
            disconnect(ShowManager::instance(), SIGNAL(timelineControlChanged()),
                       this, SLOT(slotTimelineControlChanged()));
        else if (m_action != SuspendTimeline && action == SuspendTimeline)
            connect(ShowManager::instance(), SIGNAL(timelineControlChanged()),
                    this, SLOT(slotTimelineControlChanged()));

        if (m_action == FollowTimecode && action != FollowTimecode)
            disconnect(ShowManager::instance(), SIGNAL(followTimecodeChanged(bool)),
                       this, SLOT(slotFollowTimecodeChanged(bool)));
        else if (m_action != FollowTimecode && action == FollowTimecode)
            connect(ShowManager::instance(), SIGNAL(followTimecodeChanged(bool)),
                    this, SLOT(slotFollowTimecodeChanged(bool)));
    }

    // Action update
    m_action = action;
    updateIcon();

    // Update tooltip
    if (m_action == Blackout)
        setToolTip(tr("Toggle Blackout"));
    else if (m_action == StopAll)
        setToolTip(tr("Stop ALL functions!"));
    else if (m_action == SelectFixtures)
        setToolTip(tr("Programmer: %1 selection")
                       .arg(selectionModeToString(m_selectionMode)));
    else if (m_action == SaveProgrammer)
        setToolTip(tr("Save programmer values as a new Scene"));
    else if (m_action == RevertProgrammer)
        setToolTip(tr("Discard programmer edits — restore edited "
                      "scenes to their saved values"));
    else if (m_action == SuspendTimeline)
        setToolTip(tr("Suspend / resume the running show timeline "
                      "(VC takeover). Lit while suspended."));
    else if (m_action == FollowTimecode)
        setToolTip(tr("Arm / disarm Follow MIDI Time Code on the current show. "
                      "Lit while following."));

    if (m_action == SelectFixtures)
        slotProgrammerSelectionChanged();
    if (m_action == SaveProgrammer || m_action == RevertProgrammer)
        slotProgrammerDirtyChanged(m_doc->isProgrammerDirty());
    if (m_action == PadModeSelect)
        slotPadModeChanged(m_doc->padMode());
    if (m_action == FixturePadCell)
        slotProgrammerSubSelectionChanged();
    if (m_action == SuspendTimeline)
        slotTimelineControlChanged();
    if (m_action == FollowTimecode)
        slotFollowTimecodeChanged(false);
}

VCButton::Action VCButton::action() const
{
    return m_action;
}

QString VCButton::actionToString(VCButton::Action action)
{
    if (action == Flash)
        return QString(KXMLQLCVCButtonActionFlash);
    else if (action == Blackout)
        return QString(KXMLQLCVCButtonActionBlackout);
    else if (action == StopAll)
        return QString(KXMLQLCVCButtonActionStopAll);
    else if (action == SelectFixtures)
        return QString(KXMLQLCVCButtonActionSelect);
    else if (action == SaveProgrammer)
        return QString(KXMLQLCVCButtonActionSaveProgrammer);
    else if (action == RevertProgrammer)
        return QString(KXMLQLCVCButtonActionRevertProgrammer);
    else if (action == PadModeSelect)
        return QString(KXMLQLCVCButtonActionPadModeSelect);
    else if (action == FixturePadCell)
        return QString(KXMLQLCVCButtonActionFixturePadCell);
    else if (action == ChaserStepNext)
        return QString(KXMLQLCVCButtonActionChaserStepNext);
    else if (action == ChaserStepPrev)
        return QString(KXMLQLCVCButtonActionChaserStepPrev);
    else if (action == SuspendTimeline)
        return QString(KXMLQLCVCButtonActionSuspendTimeline);
    else if (action == FollowTimecode)
        return QString(KXMLQLCVCButtonActionFollowTimecode);
    else if (action == ClearLastLook)
        return QString(KXMLQLCVCButtonActionClearLastLook);
    else
        return QString(KXMLQLCVCButtonActionToggle);
}

VCButton::Action VCButton::stringToAction(const QString& str)
{
    if (str == KXMLQLCVCButtonActionFlash)
        return Flash;
    else if (str == KXMLQLCVCButtonActionBlackout)
        return Blackout;
    else if (str == KXMLQLCVCButtonActionStopAll)
        return StopAll;
    else if (str == KXMLQLCVCButtonActionSelect)
        return SelectFixtures;
    else if (str == KXMLQLCVCButtonActionSaveProgrammer)
        return SaveProgrammer;
    else if (str == KXMLQLCVCButtonActionRevertProgrammer)
        return RevertProgrammer;
    else if (str == KXMLQLCVCButtonActionPadModeSelect)
        return PadModeSelect;
    else if (str == KXMLQLCVCButtonActionFixturePadCell)
        return FixturePadCell;
    else if (str == KXMLQLCVCButtonActionChaserStepNext)
        return ChaserStepNext;
    else if (str == KXMLQLCVCButtonActionChaserStepPrev)
        return ChaserStepPrev;
    else if (str == KXMLQLCVCButtonActionSuspendTimeline)
        return SuspendTimeline;
    else if (str == KXMLQLCVCButtonActionFollowTimecode)
        return FollowTimecode;
    else if (str == KXMLQLCVCButtonActionClearLastLook)
        return ClearLastLook;
    else
        return Toggle;
}

void VCButton::setPadMode(Doc::PadMode mode)
{
    m_padMode = mode;
    if (m_action == PadModeSelect)
        slotPadModeChanged(m_doc != NULL ? m_doc->padMode() : Doc::PadModeOff);
}

void VCButton::setPadCell(int row, int col)
{
    m_padRow = row;
    m_padCol = col;
    if (m_action == FixturePadCell)
        slotProgrammerSubSelectionChanged();
}

quint32 VCButton::resolveFixturePadFixture() const
{
    if (m_doc == NULL || m_padRow < 0 || m_padCol < 0)
        return Function::invalidId();
    quint32 gid = m_doc->activeProgrammerGroup();
    if (gid == Function::invalidId())
        return Function::invalidId();
    FixtureGroup *grp = m_doc->fixtureGroup(gid);
    if (grp == NULL)
        return Function::invalidId();
    const QList<quint32> fixtures = grp->fixtureList();
    const int idx = m_padRow * 8 + m_padCol;
    if (idx < 0 || idx >= fixtures.size())
        return Function::invalidId();
    return fixtures.at(idx);
}

QString VCButton::selectionModeToString(VCButton::SelectionMode mode)
{
    switch (mode)
    {
    case SelectAdd:    return KXMLQLCVCButtonSelectModeAdd;
    case SelectRemove: return KXMLQLCVCButtonSelectModeRemove;
    case SelectToggle: return KXMLQLCVCButtonSelectModeToggle;
    default:           return KXMLQLCVCButtonSelectModeReplace;
    }
}

VCButton::SelectionMode VCButton::stringToSelectionMode(const QString& str)
{
    if (str == KXMLQLCVCButtonSelectModeAdd)    return SelectAdd;
    if (str == KXMLQLCVCButtonSelectModeRemove) return SelectRemove;
    if (str == KXMLQLCVCButtonSelectModeToggle) return SelectToggle;
    return SelectReplace;
}

void VCButton::setSelectionFixtures(const QList<quint32>& fixtureIds)
{
    m_selectionFixtures = fixtureIds;
    if (m_doc != NULL) m_doc->setModified();
    slotProgrammerSelectionChanged();
}

QList<quint32> VCButton::selectionFixtures() const
{
    return m_selectionFixtures;
}

void VCButton::setSelectionGroups(const QList<quint32>& groupIds)
{
    m_selectionGroups = groupIds;
    if (m_doc != NULL) m_doc->setModified();
    slotProgrammerSelectionChanged();
}

QList<quint32> VCButton::selectionGroups() const
{
    return m_selectionGroups;
}

void VCButton::setSelectionMode(VCButton::SelectionMode mode)
{
    if (m_selectionMode == mode)
        return;
    m_selectionMode = mode;
    if (m_doc != NULL) m_doc->setModified();
}

VCButton::SelectionMode VCButton::selectionMode() const
{
    return m_selectionMode;
}

QList<quint32> VCButton::resolveSelectionTargets() const
{
    QList<quint32> ids;
    QSet<quint32> seen;
    for (quint32 fid : m_selectionFixtures)
    {
        if (seen.contains(fid))
            continue;
        ids.append(fid);
        seen.insert(fid);
    }
    Doc *doc = m_doc;
    if (doc != NULL)
    {
        for (quint32 gid : m_selectionGroups)
        {
            FixtureGroup *grp = doc->fixtureGroup(gid);
            if (grp == NULL)
                continue;
            for (quint32 fid : grp->fixtureList())
            {
                if (seen.contains(fid))
                    continue;
                ids.append(fid);
                seen.insert(fid);
            }
        }
    }
    return ids;
}

void VCButton::slotProgrammerSelectionChanged()
{
    if (m_action != SelectFixtures)
        return;
    if (m_doc == NULL)
        return;
    QList<quint32> targets = resolveSelectionTargets();
    bool active = !targets.isEmpty()
                  && m_doc->allInProgrammerSelection(targets);
    ButtonState newState = active ? Active : Inactive;
    if (state() != newState)
    {
        setState(newState);
        // Push the new state to the surface (LED on/off on APC40 etc.).
        updateFeedback();
    }
}

void VCButton::slotProgrammerDirtyChanged(bool dirty)
{
    if (m_action != SaveProgrammer && m_action != RevertProgrammer)
        return;
    if (dirty)
    {
        if (m_dirtyBlinkTimer != nullptr && !m_dirtyBlinkTimer->isActive())
            m_dirtyBlinkTimer->start();
        m_dirtyBlinkPhase = true; // first blink: lit
    }
    else
    {
        if (m_dirtyBlinkTimer != nullptr)
            m_dirtyBlinkTimer->stop();
        m_dirtyBlinkPhase = false;
    }
    updateFeedback();
    update();
}

void VCButton::slotProgrammerDirtyBlink()
{
    if (m_action != SaveProgrammer && m_action != RevertProgrammer)
        return;
    m_dirtyBlinkPhase = !m_dirtyBlinkPhase;
    updateFeedback();
    update();
}

void VCButton::slotPadModeChanged(Doc::PadMode mode)
{
    if (m_action != PadModeSelect)
        return;
    setState(mode == m_padMode ? Active : Inactive);
}

void VCButton::slotTimelineControlChanged()
{
    if (m_action != SuspendTimeline)
        return;
    // Lit when the timeline is suspended (this button has taken it over).
    const bool suspended = ShowManager::instance() != NULL &&
                           ShowManager::instance()->timelineSuspended();
    setState(suspended ? Active : Inactive);
    updateFeedback();
}

void VCButton::slotFollowTimecodeChanged(bool enabled)
{
    Q_UNUSED(enabled)
    if (m_action != FollowTimecode)
        return;
    const bool following = ShowManager::instance() != NULL &&
                           ShowManager::instance()->followTimecode();
    setState(following ? Active : Inactive);
    updateFeedback();
}

void VCButton::slotProgrammerSubSelectionChanged()
{
    if (m_action != FixturePadCell || m_doc == NULL)
        return;

    // Three visual states for a pad cell in FixtureSelect mode:
    //   Active     — fixture is in the sub-selection (lit, green)
    //   Monitoring — fixture exists at this idx but isn't selected
    //                yet (candidate, orange in VC; same MIDI velocity
    //                as Active by default, can be customized via
    //                input source feedback values for distinct LED
    //                colors on RGB controllers like APC40 mk2)
    //   Inactive   — no fixture at this idx, OR mode != FixtureSelect
    if (m_doc->padMode() != Doc::PadModeFixtureSelect)
    {
        setState(Inactive);
        return;
    }
    const quint32 fid = resolveFixturePadFixture();
    if (fid == Function::invalidId())
    {
        setState(Inactive);
        return;
    }
    setState(m_doc->isInProgrammerSubSelection(fid) ? Active : Monitoring);
}

void VCButton::saveProgrammer()
{
    if (m_doc == NULL)
        return;
    if (!m_doc->isProgrammerDirty())
    {
        // Briefly flash the button to acknowledge the press even though
        // there's nothing to save.
        blink(150);
        return;
    }

    // Fold any raw programmer values that a now-running scene owns into
    // that scene first. Covers "edit a look, *then* start its chase /
    // collection, then Save" — without this those edits would only ever
    // offer Create-new even though an existing scene owns them.
    m_doc->rerouteProgrammerValues();

    // Two buckets to commit:
    //  - editedSceneIds()   — scenes already mutated in memory; just
    //                          mark Doc modified so the workspace saves.
    //  - programmerValues   — channels with no running-scene owner;
    //                          collect into a brand-new Scene with a
    //                          user-provided name.
    const bool hasEditedScenes = !m_doc->editedSceneIds().isEmpty();
    const bool hasNewValues    = m_doc->hasProgrammerValues();

    if (hasEditedScenes)
        m_doc->setModified();

    // Build dedup-aware row data for the dialog.
    auto categoryLabel = [](Doc::SaveCategory c) -> QString {
        switch (c)
        {
        case Doc::SaveCatPosition:  return tr("Position");
        case Doc::SaveCatColor:     return tr("Color");
        case Doc::SaveCatSpecial:   return tr("Special");
        case Doc::SaveCatIntensity: return tr("Intensity");
        default:                    return tr("Other");
        }
    };

    struct EditedRow {
        quint32 sceneId = Function::invalidId();
        QString sceneName;
        quint32 matchId = Function::invalidId();
        QString matchName;
    };
    QList<EditedRow> editedRows;
    for (quint32 sid : m_doc->editedSceneIds())
    {
        Function *fn = m_doc->function(sid);
        if (fn == NULL)
            continue;
        EditedRow row;
        row.sceneId = sid;
        row.sceneName = fn->name();
        Scene *scene = qobject_cast<Scene*>(fn);
        if (scene != NULL)
        {
            QHash<quint32, QHash<quint32, uchar>> vals;
            for (const SceneValue &sv : scene->values())
                vals[sv.fxi][sv.channel] = sv.value;
            row.matchId = m_doc->findMatchingScene(vals, sid);
            if (row.matchId != Function::invalidId())
            {
                Function *m = m_doc->function(row.matchId);
                if (m != NULL) row.matchName = m->name();
            }
        }
        editedRows.append(row);
    }

    QList<Doc::SaveBucket> buckets;
    if (hasNewValues)
        buckets = m_doc->proposedSaveBuckets();

    struct BucketRow {
        Doc::SaveBucket bucket;
        quint32 matchId = Function::invalidId();
        QString matchName;
    };
    QList<BucketRow> bucketRows;
    for (const Doc::SaveBucket &b : buckets)
    {
        BucketRow row;
        row.bucket = b;
        row.matchId = m_doc->findMatchingScene(b.values);
        if (row.matchId != Function::invalidId())
        {
            Function *m = m_doc->function(row.matchId);
            if (m != NULL) row.matchName = m->name();
        }
        bucketRows.append(row);
    }

    if (editedRows.isEmpty() && bucketRows.isEmpty())
    {
        blink(150);
        return;
    }

    // Build dialog
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Save programmer"));
    QVBoxLayout *layout = new QVBoxLayout(&dlg);

    QTreeWidget *editedTree = nullptr;
    if (!editedRows.isEmpty())
    {
        layout->addWidget(new QLabel(
            tr("Edited running scenes — your edits already mutated "
               "these. \"Use existing\" reverts the scene to its "
               "pre-edit values and swaps the running collection to "
               "play the matching scene instead:"), &dlg));
        editedTree = new QTreeWidget(&dlg);
        editedTree->setColumnCount(3);
        editedTree->setHeaderLabels(QStringList()
            << tr("Scene") << tr("Match") << tr("Action"));
        editedTree->setRootIsDecorated(false);
        for (const EditedRow &r : editedRows)
        {
            QTreeWidgetItem *it = new QTreeWidgetItem(editedTree);
            it->setText(0, r.sceneName);
            const bool hasMatch = (r.matchId != Function::invalidId());
            it->setText(1, hasMatch ? r.matchName : tr("(no exact match)"));
            QComboBox *combo = new QComboBox(editedTree);
            combo->addItem(tr("Keep edit"));
            if (hasMatch)
            {
                combo->addItem(tr("Use existing — revert + swap in collection"));
                combo->setCurrentIndex(1); // default to "use existing" when matched
            }
            editedTree->setItemWidget(it, 2, combo);
        }
        editedTree->resizeColumnToContents(0);
        editedTree->resizeColumnToContents(1);
        layout->addWidget(editedTree, 1);
    }

    // Item-keyed bucket data so rows can be split/replaced at runtime
    // without an index-parallel list getting out of sync.
    QHash<QTreeWidgetItem*, BucketRow> bucketData;
    QTreeWidget *bucketTree = nullptr;
    if (!bucketRows.isEmpty())
    {
        layout->addWidget(new QLabel(
            tr("Non-routed values default to one inclusive Scene per "
               "category (the largest group covering the edited "
               "fixtures). Use the Group dropdown to split per "
               "contributing group. Edit Name / Path or pick "
               "\"Use existing\" if a matching scene already exists:"),
            &dlg));
        bucketTree = new QTreeWidget(&dlg);
        bucketTree->setColumnCount(6);
        bucketTree->setHeaderLabels(QStringList()
            << tr("Save") << tr("Category") << tr("Group")
            << tr("Name") << tr("Path") << tr("Action"));
        bucketTree->setRootIsDecorated(false);

        // Adds one bucket row. When allowSplit is true the Group column
        // becomes a dropdown offering "Split per group", which replaces
        // the row with one sub-row per contributing group.
        std::function<void(const BucketRow&, bool)> addBucketItem;
        addBucketItem = [&](const BucketRow &r, bool allowSplit)
        {
            const Doc::SaveBucket &b = r.bucket;
            QTreeWidgetItem *it = new QTreeWidgetItem(bucketTree);
            it->setFlags(it->flags() | Qt::ItemIsUserCheckable
                                      | Qt::ItemIsEditable);
            it->setCheckState(0, Qt::Checked);
            it->setText(1, categoryLabel(b.category));
            it->setText(3, b.defaultName);
            it->setText(4, b.defaultPath);

            if (allowSplit)
            {
                QComboBox *gcombo = new QComboBox(bucketTree);
                gcombo->addItem(tr("%1 (all)").arg(b.groupName));
                gcombo->addItem(tr("Split per group"));
                bucketTree->setItemWidget(it, 2, gcombo);
                connect(gcombo,
                        QOverload<int>::of(&QComboBox::activated),
                        bucketTree, [&, it](int idx) {
                    if (idx != 1)
                        return;
                    // Defer the tree surgery so we're not deleting the
                    // combo that's mid-signal.
                    QTimer::singleShot(0, bucketTree, [&, it]() {
                        const BucketRow parent = bucketData.value(it);
                        const QList<Doc::SaveBucket> subs =
                            m_doc->splitBucketByGroup(parent.bucket);
                        bucketData.remove(it);
                        delete it;
                        for (const Doc::SaveBucket &sub : subs)
                        {
                            BucketRow sr;
                            sr.bucket = sub;
                            sr.matchId = m_doc->findMatchingScene(sub.values);
                            if (sr.matchId != Function::invalidId())
                            {
                                Function *m = m_doc->function(sr.matchId);
                                if (m != NULL) sr.matchName = m->name();
                            }
                            addBucketItem(sr, false);
                        }
                    });
                });
            }
            else
            {
                it->setText(2, b.groupName);
            }

            // Action options carry a stable code in itemData (not index,
            // since options are conditional):
            //   0 = create new (static, per-fixture)
            //   1 = create group scene (dynamic, follows membership)
            //   2 = use existing match
            QComboBox *combo = new QComboBox(bucketTree);
            combo->addItem(tr("Create new"), 0);
            const bool hasGroup = (b.fixtureGroupId != Function::invalidId());
            if (hasGroup)
                combo->addItem(tr("Create group scene (follows membership)"), 1);
            if (r.matchId != Function::invalidId())
                combo->addItem(tr("Use existing: %1").arg(r.matchName), 2);

            // Default: prefer an existing match; else a dynamic group
            // scene when the bucket targets a group; else create new.
            int defCode = 0;
            if (r.matchId != Function::invalidId())
                defCode = 2;
            else if (hasGroup)
                defCode = 1;
            const int defIdx = combo->findData(defCode);
            if (defIdx >= 0)
                combo->setCurrentIndex(defIdx);
            bucketTree->setItemWidget(it, 5, combo);

            bucketData.insert(it, r);
        };

        for (const BucketRow &r : bucketRows)
        {
            const bool splittable =
                m_doc->splitBucketByGroup(r.bucket).size() > 1;
            addBucketItem(r, splittable);
        }

        bucketTree->resizeColumnToContents(0);
        bucketTree->resizeColumnToContents(1);
        bucketTree->setColumnWidth(2, 150);
        bucketTree->setColumnWidth(3, 160);
        bucketTree->setColumnWidth(4, 200);
        layout->addWidget(bucketTree, 1);
    }

    QDialogButtonBox *bb = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(bb);

    dlg.resize(820, 480);
    if (dlg.exec() != QDialog::Accepted)
        return;

    // ---- Apply choices ----
    const quint32 runningCol = m_doc->singleRunningCollection();

    // Edited scenes: Keep edit (no-op) OR Use existing (revert + swap)
    if (editedTree != nullptr)
    {
        for (int i = 0; i < editedTree->topLevelItemCount(); ++i)
        {
            QTreeWidgetItem *it = editedTree->topLevelItem(i);
            QComboBox *combo = qobject_cast<QComboBox*>(
                editedTree->itemWidget(it, 2));
            if (combo == nullptr || combo->currentIndex() != 1)
                continue; // Keep edit
            const EditedRow &r = editedRows.at(i);
            // Revert this scene to its pre-edit snapshot, then swap any
            // running collection's reference to the matching scene.
            m_doc->revertSceneFromSnapshot(r.sceneId);
            for (quint32 cid : m_doc->collectionsContaining(r.sceneId))
            {
                if (cid == runningCol || runningCol == Function::invalidId())
                {
                    m_doc->replaceSceneInCollection(cid, r.sceneId, r.matchId);
                    if (cid == runningCol)
                        break; // stop after the running one
                }
            }
        }
    }

    // Bucket rows: Create new OR Use existing (+ optionally add to running)
    if (bucketTree != nullptr)
    {
        for (int i = 0; i < bucketTree->topLevelItemCount(); ++i)
        {
            QTreeWidgetItem *it = bucketTree->topLevelItem(i);
            if (it->checkState(0) != Qt::Checked)
                continue;
            const BucketRow r = bucketData.value(it);
            QComboBox *combo = qobject_cast<QComboBox*>(
                bucketTree->itemWidget(it, 5));
            // 0=create new, 1=group scene, 2=use existing (see addBucketItem)
            int action = (combo != nullptr) ? combo->currentData().toInt() : 0;
            if (action == 2 && r.matchId == Function::invalidId())
                action = 0; // safety: no match to use

            if (action == 2)
            {
                // Don't create a new scene. If a single collection is
                // running and doesn't already reference the match,
                // add it as a child.
                if (runningCol != Function::invalidId())
                {
                    Collection *coll = qobject_cast<Collection*>(
                        m_doc->function(runningCol));
                    if (coll != NULL && !coll->functions().contains(r.matchId))
                    {
                        coll->addFunction(r.matchId);
                        m_doc->setModified();
                    }
                }
            }
            else
            {
                const QString name = it->text(3).trimmed();
                const QString path = it->text(4).trimmed();
                quint32 fid = (action == 1)
                    ? m_doc->saveBucketAsGroupScene(r.bucket, name, path)
                    : m_doc->saveBucketAsScene(r.bucket, name, path);
                // Group-scene build can fail (e.g. no palette-able
                // channels) — fall back to a static per-fixture scene.
                if (fid == Function::invalidId() && action == 1)
                    fid = m_doc->saveBucketAsScene(r.bucket, name, path);
                if (fid == Function::invalidId())
                {
                    QMessageBox::warning(this, tr("Save programmer"),
                        tr("Failed to create scene \"%1\".").arg(name));
                }
            }
        }
    }

    if (!editedRows.isEmpty())
        m_doc->setModified();
    m_doc->clearProgrammerValues();
    blink(250);
}

void VCButton::setStopAllFadeOutTime(int ms)
{
    m_blackoutFadeOutTime = ms;
}

int VCButton::stopAllFadeTime() const
{
    return m_blackoutFadeOutTime;
}

/*****************************************************************************
 * Intensity adjustment
 *****************************************************************************/

void VCButton::enableStartupIntensity(bool enable)
{
    m_startupIntensityEnabled = enable;
}

bool VCButton::isStartupIntensityEnabled() const
{
    return m_startupIntensityEnabled;
}

void VCButton::setStartupIntensity(qreal fraction)
{
    m_startupIntensity = CLAMP(fraction, qreal(0), qreal(1));
}

qreal VCButton::startupIntensity() const
{
    return m_startupIntensity;
}

void VCButton::slotAttributeChanged(int value)
{
#if 0
    ClickAndGoSlider *slider = (ClickAndGoSlider *)sender();
    int idx = slider->property("attrIdx").toInt();

    Function* func = m_doc->function(m_function);
    if (func != NULL)
        func->adjustAttribute((qreal)value / 100, idx);
#else
    Q_UNUSED(value)
#endif
}



/*****************************************************************************
 * Flash Properties
 *****************************************************************************/

bool VCButton::flashOverrides() const
{
    return m_flashOverrides;
}

void VCButton::setFlashOverride(bool shouldOverride)
{
    m_flashOverrides = shouldOverride;
}

bool VCButton::flashForceLTP() const
{
    return m_flashForceLTP;
}

void VCButton::setFlashForceLTP(bool forceLTP)
{
    m_flashForceLTP = forceLTP;
}



/*****************************************************************************
 * Button press / release handlers
 *****************************************************************************/

void VCButton::pressFunction()
{
    /* Don't allow pressing during design mode */
    if (mode() == Doc::Design)
        return;

    Function* f = NULL;
    // A same-place tier of hits: the next one, or all of them (Q157).
    if (!m_hits.isEmpty() && ((m_action == Toggle && state() != Active)
                              || (m_action == Flash && state() == Inactive)))
        prepareHitPress();
    // Teaching show: a hit fired is written to the "what just happened" log.
    if (!m_hits.isEmpty() && m_doc->goLog()->active() && state() != Active)
    {
        const quint32 armed = m_doc->showTree()->armedHit(m_hits);
        if (armed != Function::invalidId())
            m_doc->goLog()->hit(armed);
    }
    if (m_action == Toggle)
    {
        f = m_doc->function(m_function);
        if (f == NULL)
            return;

        // if the button is in a SoloFrame and the function is running but was
        // started by a different function (a chaser or collection), turn other
        // functions off and start this one.
        // A hit whose one-shot effects (Once / N times) have all finished
        // and is still on: the press plays them again instead of turning it
        // off. While one still runs, the press turns it off as usual.
        if (state() == Active && f->isRunning()
            && m_doc->effectScriptRunner()->oneShotState(m_function) == 1
            && m_doc->effectScriptRunner()->restartOneShots(m_function))
        {
            for (quint32 fid : m_together)
                m_doc->effectScriptRunner()->restartOneShots(fid);
            return;
        }
        if (state() == Active && !(isChildOfSoloFrame() && f->startedAsChild()))
        {
            f->stop(functionParent());
            together(0);
            resetIntensityOverrideAttribute();
        }
        else
        {
            adjustFunctionIntensity(f, intensity());

            // starting a Chaser is a special case, since it is necessary
            // to use Chaser Actions to properly start the first
            // Chaser step with the right intensity
            if (f->type() == Function::ChaserType || f->type() == Function::SequenceType)
            {
                ChaserAction action;
                action.m_action = ChaserSetStepIndex;
                action.m_stepIndex = 0;
                action.m_masterIntensity = intensity();
                action.m_stepIntensity = 1.0;
                action.m_fadeMode = Chaser::FromFunction;

                Chaser *chaser = qobject_cast<Chaser*>(f);
                chaser->setAction(action);
            }

            f->start(m_doc->masterTimer(), functionParent());
            together(1);
            setState(Active);
            emit functionStarting(m_function);
        }
    }
    else if (m_action == Flash && state() == Inactive)
    {
        f = m_doc->function(m_function);
        if (f != NULL)
        {
            adjustFunctionIntensity(f, intensity());
            f->flash(m_doc->masterTimer(), flashOverrides(), flashForceLTP());
            together(2);
            setState(Active);
        }
    }
    else if (m_action == Blackout)
    {
        m_doc->inputOutputMap()->toggleBlackout();
    }
    else if (m_action == StopAll)
    {
        /* No fade: the one ALL OFF path, as the main Stop All, the desk's
           stop and the pad's take (ShowControl::allOff()). A fade is a
           timed fade and stop, put at rest after it (UX-70). */
        if (stopAllFadeTime() <= 0 && m_doc->showControl() != nullptr)
            m_doc->showControl()->allOff(ShowControl::RouteOther);
        else
            FixtureRest::stopAll(m_doc, stopAllFadeTime());
    }
    else if (m_action == SelectFixtures)
    {
        QList<quint32> targets = resolveSelectionTargets();
        switch (m_selectionMode)
        {
        case SelectAdd:
            m_doc->addToProgrammerSelection(targets);
            break;
        case SelectRemove:
            m_doc->removeFromProgrammerSelection(targets);
            break;
        case SelectToggle:
            m_doc->toggleInProgrammerSelection(targets);
            break;
        case SelectReplace:
        default:
            m_doc->setProgrammerSelection(targets);
            break;
        }
    }
    else if (m_action == SaveProgrammer)
    {
        saveProgrammer();
    }
    else if (m_action == RevertProgrammer)
    {
        if (m_doc->isProgrammerDirty())
        {
            m_doc->revertProgrammer();
            blink(250);
        }
        else
        {
            blink(150);
        }
    }
    else if (m_action == PadModeSelect)
    {
        qDebug() << "[VCButton] PadModeSelect press: id=" << id()
                 << "current=" << m_doc->padMode()
                 << "target=" << m_padMode;
        // Toggle: pressing the active mode's button switches pads off;
        // pressing an inactive mode's button enters that mode.
        if (m_doc->padMode() == m_padMode)
            m_doc->setPadMode(Doc::PadModeOff);
        else
            m_doc->setPadMode(m_padMode);
    }
    else if (m_action == FixturePadCell)
    {
        if (m_doc->padMode() != Doc::PadModeFixtureSelect)
        {
            blink(150);    // wrong mode — acknowledge but no-op
            return;
        }
        const quint32 fid = resolveFixturePadFixture();
        if (fid == Function::invalidId())
        {
            blink(150);    // no fixture mapped to this cell
            return;
        }
        m_doc->toggleInProgrammerSubSelection(fid);
        // Visually identify the toggled fixture so the user can see
        // which physical light corresponds to this pad.
        m_doc->flashFixture(fid);
    }
    else if (m_action == ChaserStepNext)
    {
        m_doc->stepCurrentChaser(+1);
        blink(120);
    }
    else if (m_action == ChaserStepPrev)
    {
        m_doc->stepCurrentChaser(-1);
        blink(120);
    }
    else if (m_action == SuspendTimeline)
    {
        if (ShowManager::instance() != NULL)
            ShowManager::instance()->toggleTimelineSuspended();
        else
            blink(150);
    }
    else if (m_action == FollowTimecode)
    {
        if (ShowManager::instance() != NULL)
            ShowManager::instance()->toggleFollowTimecode();
        else
            blink(150);
    }
    else if (m_action == ClearLastLook)
    {
        // Drop a stopped show's held last look — go dark on the held channels.
        if (m_doc != NULL && m_doc->lastLook() != NULL)
            m_doc->lastLook()->clear();
        blink(120);
    }
}

FunctionParent VCButton::functionParent() const
{
    return FunctionParent(FunctionParent::ManualVCWidget, id());
}

void VCButton::releaseFunction()
{
    /* Don't allow operation during design mode: only a Flash that is still
       held is let go of (one already off does nothing below) */
    if (mode() == Doc::Design && m_action != Flash)
        return;
    m_flashHeldFrom = 0xFFFFFFFF;

    if (m_action == Flash && state() == Active)
    {
        Function* f = m_doc->function(m_function);
        if (f != NULL)
        {
            f->unFlash(m_doc->masterTimer());
            together(3);
            resetIntensityOverrideAttribute();
            setState(Inactive);
        }
    }
}

void VCButton::letGo()
{
    if (state() != Active || (m_action != Flash && m_action != Toggle))
        return;
    Function *f = m_doc->function(m_function);
    if (f == NULL)
        return;
    if (m_action == Flash)
        f->unFlash(m_doc->masterTimer());
    else
        f->stop(functionParent());
    together(m_action == Flash ? 3 : 0);
    resetIntensityOverrideAttribute();
    if (m_action == Flash)
        setState(Inactive);
}

void VCButton::slotFunctionRunning(quint32 fid)
{
    if (fid == m_function && m_action == Toggle)
    {
        if (state() == Inactive)
            setState(Monitoring);
        emit functionStarting(m_function);
    }
}

void VCButton::slotFunctionStopped(quint32 fid)
{
    if (fid == m_function && m_action == Toggle)
    {
        resetIntensityOverrideAttribute();
        setState(Inactive);
        blink(250);
    }
}

void VCButton::slotFunctionFlashing(quint32 fid, bool state)
{
    // Do not change the state of the button for Blackout or Stop All Functions buttons
    if (m_action != Toggle && m_action != Flash)
        return;

    if (fid != m_function)
        return;

    // if the function was flashed by another button, and the function is still running, keep the button pushed
    Function* f = m_doc->function(m_function);
    if (state == false && m_action == Toggle && f != NULL && f->isRunning())
    {
        return;
    }

    setState(state ? Active : Inactive);
}

void VCButton::blink(int ms)
{
    slotBlink();
    QTimer::singleShot(ms, this, SLOT(slotBlink()));
}

void VCButton::slotBlink()
{
    // This function is called twice with same XOR mask,
    // thus creating a brief opposite-color -- normal-color blink
    QPalette pal = palette();
    QColor color(pal.color(QPalette::Button));
    color.setRgb(color.red()^0xff, color.green()^0xff, color.blue()^0xff);
    pal.setColor(QPalette::Button, color);
    setPalette(pal);
}

void VCButton::slotBlackoutChanged(bool state)
{
    setState(state ? Active : Inactive);
}

bool VCButton::isChildOfSoloFrame() const
{
    QWidget* parent = parentWidget();
    while (parent != NULL)
    {
        if (qobject_cast<VCSoloFrame*>(parent) != NULL)
            return true;
        parent = parent->parentWidget();
    }
    return false;
}

/*****************************************************************************
 * Custom menu
 *****************************************************************************/

QMenu* VCButton::customMenu(QMenu* parentMenu) const
{
    QMenu* menu = new QMenu(parentMenu);
    menu->setTitle(tr("Icon"));
    menu->addAction(m_chooseIconAction);
    menu->addAction(m_resetIconAction);

    return menu;
}

void VCButton::adjustIntensity(qreal val)
{
    if (state() == Active)
    {
        Function* func = m_doc->function(m_function);
        if (func != NULL)
            adjustFunctionIntensity(func, val);
    }

    VCWidget::adjustIntensity(val);
}

/*****************************************************************************
 * Load & Save
 *****************************************************************************/

bool VCButton::loadXML(QXmlStreamReader &root)
{
    bool visible = false;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    if (root.name() != KXMLQLCVCButton)
    {
        qWarning() << Q_FUNC_INFO << "Button node not found";
        return false;
    }

    /* Widget commons */
    loadXMLCommon(root);

    /* Icon */
    setIconPath(m_doc->denormalizeComponentPath(root.attributes().value(KXMLQLCVCButtonIcon).toString()));

    /* Children */
    while (root.readNextStartElement())
    {
        //qDebug() << "VC Button tag:" << root.name();
        if (root.name() == KXMLQLCWindowState)
        {
            loadXMLWindowState(root, &x, &y, &w, &h, &visible);
            setGeometry(x, y, w, h);
        }
        else if (root.name() == KXMLQLCVCWidgetAppearance)
        {
            loadXMLAppearance(root);
        }
        else if (root.name() == KXMLQLCVCButtonFunction)
        {
            QString str = root.attributes().value(KXMLQLCVCButtonFunctionID).toString();
            setFunction(str.toUInt());
            // A hit: its Collection now, whatever id the file had.
            if (root.attributes().hasAttribute(KXMLQLCVCButtonFunctionHit))
            {
                bool ok = false;
                const quint32 hitId = root.attributes().value(KXMLQLCVCButtonFunctionHit).toUInt(&ok);
                QList<quint32> hits;
                if (ok && m_doc->showTree()->isLook(hitId))
                    hits << hitId;
                const QString same = root.attributes().value(QStringLiteral("SamePlace")).toString();
                m_samePlace = same == QLatin1String("Step") ? StepThrough
                              : same == QLatin1String("Together") ? Together : SamePlaceUnset;
                // The others of a button with several (Q154).
                while (root.readNextStartElement())
                {
                    if (root.name() == KXMLQLCVCButtonFunctionHit)
                    {
                        const quint32 more = root.attributes().value(KXMLQLCVCButtonFunctionID).toUInt(&ok);
                        if (ok && m_doc->showTree()->isLook(more))
                            hits << more;
                    }
                    root.skipCurrentElement();
                }
                if (!hits.isEmpty())
                    setHits(hits);
            }
            else
                root.skipCurrentElement();
        }
        else if (root.name() == KXMLQLCVCWidgetInput)
        {
            loadXMLInput(root);
        }
        else if (root.name() == KXMLQLCVCButtonAction)
        {
            QXmlStreamAttributes attrs = root.attributes();
            if (attrs.hasAttribute(KXMLQLCVCButtonStopAllFadeTime))
                setStopAllFadeOutTime(attrs.value(KXMLQLCVCButtonStopAllFadeTime).toString().toInt());

            if (attrs.hasAttribute(KXMLQLCVCButtonFlashOverride))
                setFlashOverride(attrs.value(KXMLQLCVCButtonFlashOverride).toInt());

            if (attrs.hasAttribute(KXMLQLCVCButtonFlashForceLTP))
                setFlashForceLTP(attrs.value(KXMLQLCVCButtonFlashForceLTP).toInt());

            if (attrs.hasAttribute(KXMLQLCVCButtonSelectMode))
                setSelectionMode(stringToSelectionMode(
                    attrs.value(KXMLQLCVCButtonSelectMode).toString()));

            if (attrs.hasAttribute(KXMLQLCVCButtonSelectFixtures))
            {
                QList<quint32> fids;
                for (const QString& s : attrs.value(KXMLQLCVCButtonSelectFixtures).toString()
                                             .split(',', Qt::SkipEmptyParts))
                    fids.append(s.toUInt());
                setSelectionFixtures(fids);
            }

            if (attrs.hasAttribute(KXMLQLCVCButtonSelectGroups))
            {
                QList<quint32> gids;
                for (const QString& s : attrs.value(KXMLQLCVCButtonSelectGroups).toString()
                                             .split(',', Qt::SkipEmptyParts))
                    gids.append(s.toUInt());
                setSelectionGroups(gids);
            }

            // Pad-mode + pad-cell coordinates. Persist these so a
            // saved+reloaded workspace doesn't reset PadModeSelect to
            // PadModeOff (no-op on press) or FixturePadCell to (-1,-1)
            // (can't resolve fixture index).
            if (attrs.hasAttribute(KXMLQLCVCButtonAttrPadMode))
            {
                const QString pm = attrs.value(KXMLQLCVCButtonAttrPadMode).toString();
                if (pm.compare(QStringLiteral("FixtureSelect"), Qt::CaseInsensitive) == 0)
                    setPadMode(Doc::PadModeFixtureSelect);
                else if (pm.compare(QStringLiteral("GoboSelect"), Qt::CaseInsensitive) == 0)
                    setPadMode(Doc::PadModeGoboSelect);
                else if (pm.compare(QStringLiteral("ColorPalette"), Qt::CaseInsensitive) == 0)
                    setPadMode(Doc::PadModeColorPalette);
                else
                    setPadMode(Doc::PadModeOff);
            }
            if (attrs.hasAttribute(KXMLQLCVCButtonAttrPadRow)
                && attrs.hasAttribute(KXMLQLCVCButtonAttrPadCol))
            {
                setPadCell(attrs.value(KXMLQLCVCButtonAttrPadRow).toInt(),
                           attrs.value(KXMLQLCVCButtonAttrPadCol).toInt());
            }

            // setAction last so the XML-driven SelectFixtures connection
            // happens after the fixture/group lists are populated.
            setAction(stringToAction(root.readElementText()));
        }
        else if (root.name() == KXMLQLCVCButtonKey)
        {
            setKeySequence(stripKeySequence(QKeySequence(root.readElementText())));
        }
        else if (root.name() == KXMLQLCVCButtonIntensity)
        {
            bool adjust;
            if (root.attributes().value(KXMLQLCVCButtonIntensityAdjust).toString() == KXMLQLCTrue)
                adjust = true;
            else
                adjust = false;
            setStartupIntensity(qreal(root.readElementText().toInt()) / qreal(100));
            enableStartupIntensity(adjust);
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown button tag:" << root.name().toString();
            root.skipCurrentElement();
        }
    }

    /* All buttons start raised... */
    setState(Inactive);

    return true;
}

bool VCButton::saveXML(QXmlStreamWriter *doc)
{
    Q_ASSERT(doc != NULL);

    /* VC button entry */
    doc->writeStartElement(KXMLQLCVCButton);

    saveXMLCommon(doc);

    /* Icon */
    doc->writeAttribute(KXMLQLCVCButtonIcon, m_doc->normalizeComponentPath(iconPath()));

    /* Window state */
    saveXMLWindowState(doc);

    /* Appearance */
    saveXMLAppearance(doc);

    /* Function */
    doc->writeStartElement(KXMLQLCVCButtonFunction);
    doc->writeAttribute(KXMLQLCVCButtonFunctionID, QString::number(function()));
    if (!m_hits.isEmpty())
        doc->writeAttribute(KXMLQLCVCButtonFunctionHit, QString::number(m_hits.first()));
    if (m_samePlace != SamePlaceUnset)
        doc->writeAttribute(QStringLiteral("SamePlace"), m_samePlace == StepThrough ? QStringLiteral("Step")
                                                                                   : QStringLiteral("Together"));
    for (int i = 1; i < m_hits.count(); ++i)
    {
        doc->writeStartElement(KXMLQLCVCButtonFunctionHit);
        doc->writeAttribute(KXMLQLCVCButtonFunctionID, QString::number(m_hits.at(i)));
        doc->writeEndElement();
    }
    doc->writeEndElement();

    /* Action */
    doc->writeStartElement(KXMLQLCVCButtonAction);

    if (action() == StopAll && stopAllFadeTime() != 0)
    {
        doc->writeAttribute(KXMLQLCVCButtonStopAllFadeTime, QString::number(stopAllFadeTime()));
    }
    else if (action() == Flash)
    {
        doc->writeAttribute(KXMLQLCVCButtonFlashOverride, QString::number(flashOverrides()));
        doc->writeAttribute(KXMLQLCVCButtonFlashForceLTP, QString::number(flashForceLTP()));
    }
    else if (action() == SelectFixtures)
    {
        doc->writeAttribute(KXMLQLCVCButtonSelectMode,
                            selectionModeToString(m_selectionMode));
        if (!m_selectionFixtures.isEmpty())
        {
            QStringList ids;
            for (quint32 fid : m_selectionFixtures)
                ids.append(QString::number(fid));
            doc->writeAttribute(KXMLQLCVCButtonSelectFixtures, ids.join(','));
        }
        if (!m_selectionGroups.isEmpty())
        {
            QStringList ids;
            for (quint32 gid : m_selectionGroups)
                ids.append(QString::number(gid));
            doc->writeAttribute(KXMLQLCVCButtonSelectGroups, ids.join(','));
        }
    }
    else if (action() == PadModeSelect)
    {
        QString pm;
        switch (m_padMode)
        {
        case Doc::PadModeFixtureSelect: pm = QStringLiteral("FixtureSelect"); break;
        case Doc::PadModeGoboSelect:    pm = QStringLiteral("GoboSelect");    break;
        case Doc::PadModeColorPalette:  pm = QStringLiteral("ColorPalette");  break;
        case Doc::PadModeOff:
        default:                        pm = QStringLiteral("Off");           break;
        }
        doc->writeAttribute(KXMLQLCVCButtonAttrPadMode, pm);
    }
    else if (action() == FixturePadCell)
    {
        doc->writeAttribute(KXMLQLCVCButtonAttrPadRow, QString::number(m_padRow));
        doc->writeAttribute(KXMLQLCVCButtonAttrPadCol, QString::number(m_padCol));
    }
    doc->writeCharacters(actionToString(action()));
    doc->writeEndElement();

    /* Key sequence */
    if (m_keySequence.isEmpty() == false)
        doc->writeTextElement(KXMLQLCVCButtonKey, m_keySequence.toString());

    /* Intensity adjustment */
    doc->writeStartElement(KXMLQLCVCButtonIntensity);
    doc->writeAttribute(KXMLQLCVCButtonIntensityAdjust,
                     isStartupIntensityEnabled() ? KXMLQLCTrue : KXMLQLCFalse);
    doc->writeCharacters(QString::number(int(startupIntensity() * 100)));
    doc->writeEndElement();

    /* External input */
    saveXMLInput(doc);

    /* End the <Button> tag */
    doc->writeEndElement();

    return true;
}

/*****************************************************************************
 * Event handlers
 *****************************************************************************/

void VCButton::paintEvent(QPaintEvent* e)
{
    QStyleOptionButton option;
    option.initFrom(this);

    /* This should look like a normal button */
    option.features = QStyleOptionButton::None;

    /* Sunken or raised based on state() status */
    if (state() == Inactive)
        option.state = QStyle::State_Raised;
    else
        option.state = QStyle::State_Sunken;

    /* Custom icons are always enabled, to see them in full color also in design mode */
    if (m_action == Toggle || m_action == Flash)
        option.state |= QStyle::State_Enabled;

    /* Icon */
    option.icon = m_icon;
    option.iconSize = m_iconSize;

    /* Paint the button */
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    style()->drawControl(QStyle::CE_PushButton, &option, &painter, this);

    if (m_backgroundImage.isEmpty() == false)
    {
        QRect pxRect = m_bgPixmap.rect();
        // if the pixmap is bigger than the button, then paint a scaled version of it
        // covering the whole button surface
        // if the pixmap is smaller than the button, draw a centered pixmap
        if (pxRect.contains(rect()))
        {
            if (m_ledStyle == true)
                painter.drawPixmap(rect(), m_bgPixmap);
            else
                painter.drawPixmap(3, 3, width() - 6, height() - 6, m_bgPixmap);
        }
        else
        {
            painter.drawPixmap((width() - pxRect.width()) / 2,
                               (height() - pxRect.height()) / 2,
                               m_bgPixmap);
        }
    }

    /* Paint caption with text wrapping. A button with several hits shows
       the one armed now (Q154). */
    QString face = caption();
    if (m_hits.count() > 1 && m_armedHit != Function::invalidId())
        if (const ShowTree::Cue *c = m_doc->showTree()->cue(m_armedHit))
            face = c->name.isEmpty() ? face : c->name;
    if (face.isEmpty() == false)
    {
        style()->drawItemText(&painter,
                              rect(),
                              Qt::AlignCenter | Qt::TextWordWrap,
                              palette(),
                              (mode() == Doc::Operate),
                              face);
    }

    /* Hits (Q154): none armed here -- dimmed and crossed, it does nothing;
       a dot marks a button holding several. */
    if (!m_hits.isEmpty() && m_armedHit == Function::invalidId())
    {
        painter.fillRect(rect(), QColor(0, 0, 0, 140));
        painter.setPen(QPen(QColor(200, 200, 200, 160), 2));
        painter.drawLine(rect().topLeft() + QPoint(4, 4), rect().bottomRight() - QPoint(4, 4));
    }
    if (armedOverrides())
    {
        // Q157 (4): the armed hit overrides a wider one here.
        QFont tiny = painter.font();
        tiny.setPointSizeF(qMax(7.0, tiny.pointSizeF() * 0.8));
        painter.setFont(tiny);
        painter.setPen(palette().color(QPalette::ButtonText));
        painter.drawText(rect().adjusted(4, 2, -4, -2), Qt::AlignLeft | Qt::AlignBottom, tr("↳ overrides"));
    }
    if (m_hits.count() > 1)
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(palette().color(QPalette::ButtonText));
        painter.drawEllipse(QPoint(rect().width() - 8, rect().height() - 8), 3, 3);
    }

    /* Flash emblem */
    if (m_action == Flash)
    {
        QIcon icon(":/flash.png");
        painter.drawPixmap(rect().width() - 18, 2,
                           icon.pixmap(QSize(16, 16), QIcon::Normal, QIcon::On));
    }

    /* Dirty highlight on programmer-action buttons: red border + filled
       corner dot for Save (commit), amber for Revert (discard). Pairs
       with the status-bar dirty notice. */
    if (m_doc != NULL && m_doc->isProgrammerDirty()
        && (m_action == SaveProgrammer || m_action == RevertProgrammer))
    {
        const QColor highlight = (m_action == SaveProgrammer)
            ? QColor(230, 0, 0, 255)        // red — commit
            : QColor(245, 165, 0, 255);     // amber — discard
        painter.setPen(QPen(highlight, 3));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(2, 2, rect().width() - 4, rect().height() - 4, 3, 3);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QBrush(highlight));
        painter.drawEllipse(rect().width() - 14, 4, 10, 10);
    }

    if (m_ledStyle == true)
    {
        painter.setPen(QPen(QColor(160, 160, 160, 255), 2));

        if (state() == Active)
        {
            if (m_flashForceLTP || m_flashOverrides)
                painter.setBrush(QBrush(QColor(230, 0, 0, 255)));
            else
                painter.setBrush(QBrush(QColor(0, 230, 0, 255)));
        }
        else if (state() == Monitoring)
            painter.setBrush(QBrush(QColor(255, 170, 0, 255)));
        else
            painter.setBrush(QBrush(QColor(110, 110, 110, 255)));

        int dim = rect().width() / 6;
        if (dim > 14) dim = 14;

        painter.drawEllipse(6, 6, dim, dim);      // Style #1
        //painter.drawRoundedRect(-1, -1, dim, dim, 3, 3);   // Style #2
    }
    else
    {
        // Style #3
        painter.setBrush(Qt::NoBrush);

        if (state() != Inactive)
        {
            int borderWidth = (rect().width() > 80)?3:2;
            painter.setPen(QPen(QColor(20, 20, 20, 255), borderWidth * 2));
            painter.drawRoundedRect(borderWidth, borderWidth,
                                    rect().width() - borderWidth * 2, rect().height() - (borderWidth * 2),
                                    borderWidth + 1,  borderWidth + 1);
            if (state() == Monitoring)
                painter.setPen(QPen(QColor(255, 170, 0, 255), borderWidth));
            else
            {
                if (m_flashForceLTP || m_flashOverrides)
                    painter.setPen(QPen(QColor(230, 0, 0, 255), borderWidth));
                else
                    painter.setPen(QPen(QColor(0, 230, 0, 255), borderWidth));
            }
            painter.drawRoundedRect(borderWidth, borderWidth,
                                    rect().width() - borderWidth * 2, rect().height() - (borderWidth * 2),
                                    borderWidth, borderWidth);
        }
        else
        {
            painter.setPen(QPen(QColor(160, 160, 160, 255), 3));
            painter.drawRoundedRect(1, 1, rect().width() - 2, rect().height() - 2, 3, 3);
        }
    }

    /* Stop painting here */
    painter.end();

    /* Draw a selection frame if appropriate */
    VCWidget::paintEvent(e);
}

void VCButton::dragEnterEvent(QDragEnterEvent *e)
{
    bool any = false;
    if (e->mimeData()->hasFormat(QLatin1String(hitMimeType())))
    {
        QByteArray data = e->mimeData()->data(QLatin1String(hitMimeType()));
        QDataStream stream(&data, QIODevice::ReadOnly);
        while (!stream.atEnd() && !any)
        {
            quint32 id;
            stream >> id;
            any = stream.status() == QDataStream::Ok && m_doc->showTree()->isLook(id);
        }
    }
    if (any)
        e->acceptProposedAction();
    else
        e->ignore();
}

void VCButton::dragMoveEvent(QDragMoveEvent *e)
{
    e->acceptProposedAction();
}

void VCButton::dropEvent(QDropEvent *e)
{
    QList<quint32> ids;
    QByteArray data = e->mimeData()->data(QLatin1String(hitMimeType()));
    QDataStream stream(&data, QIODevice::ReadOnly);
    while (!stream.atEnd())
    {
        quint32 id;
        stream >> id;
        if (stream.status() != QDataStream::Ok)
            break;
        ids << id;
    }
    if (addHitsAsking(ids, this))
    {
        e->setDropAction(Qt::CopyAction);
        e->accept();
    }
    else
        e->ignore();
}

void VCButton::mousePressEvent(QMouseEvent* e)
{
    if (mode() == Doc::Design)
        VCWidget::mousePressEvent(e);
    else if (e->button() == Qt::LeftButton)
        pressFunction();
#if 0
    else if (e->button() == Qt::RightButton)
    {
        Function* func = m_doc->function(m_function);
        if (func != NULL)
        {
            QString menuStyle = "QMenu { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #B9D9E8, stop:1 #A4C0CE);"
                            "border: 1px solid black; border-radius: 4px; font:bold; }";
            QMenu *menu = new QMenu();
            menu->setStyleSheet(menuStyle);
            int idx = 0;
            foreach (Attribute attr, func->attributes())
            {
                QString slStyle = "QSlider::groove:horizontal { border: 1px solid #999999; margin: 0; border-radius: 2px;"
                        "height: 15px; background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #B1B1B1, stop:1 #c4c4c4); }"

                        "QSlider::handle:horizontal {"
                        "background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #b4b4b4, stop:1 #8f8f8f);"
                        "border: 1px solid #5c5c5c; width: 15px; border-radius: 2px; margin: -1px 0; }"

                        "QSlider::sub-page:horizontal { background: #114EA2; border-radius: 2px; }";

                QWidget *entryWidget = new QWidget();
                QHBoxLayout *hbox = new QHBoxLayout(menu);
                hbox->setMargin(3);
                QLabel *label = new QLabel(attr.m_name);
                label->setAlignment(Qt::AlignLeft);
                label->setFixedWidth(100);
                ClickAndGoSlider *slider = new ClickAndGoSlider(menu);
                slider->setOrientation(Qt::Horizontal);
                slider->setSliderStyleSheet(slStyle);
                slider->setFixedSize(QSize(100, 18));
                slider->setMinimum(0);
                slider->setMaximum(100);
                slider->setValue(attr.m_value * 100);
                slider->setProperty("attrIdx", QVariant(idx));
                connect(slider, SIGNAL(valueChanged(int)), this, SLOT(slotAttributeChanged(int)));
                hbox->addWidget(label);
                hbox->addWidget(slider);
                entryWidget->setLayout(hbox);
                QWidgetAction *sliderBoxAction = new QWidgetAction(menu);
                sliderBoxAction->setDefaultWidget(entryWidget);
                menu->addAction(sliderBoxAction);
                idx++;
            }
            menu->exec(QCursor::pos());
        }
    }
#endif
}

void VCButton::mouseReleaseEvent(QMouseEvent* e)
{
    if (mode() == Doc::Design)
        VCWidget::mouseReleaseEvent(e);
    else
        releaseFunction();
}
