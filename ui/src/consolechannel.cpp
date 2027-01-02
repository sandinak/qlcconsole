/*
  Q Light Controller
  consolechannel.cpp

  Copyright (c) Heikki Junnila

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

#include <QPainter>
#include <QContextMenuEvent>
#include <QIntValidator>
#include <QWidgetAction>
#include <QVBoxLayout>
#include <QToolButton>
#include <QSpinBox>
#include <QDebug>
#include <QLabel>
#include <QMenu>
#include <QList>

#include "whyonpanel.h"
#include "qlcchannel.h"
#include "qlccapability.h"

#include "inputoutputmap.h"
#include "qlcinputsource.h"
#include "channelsgroup.h"
#include "doc.h"
#include "fixture.h"
#include "apputil.h"
#include "fixtureglass.h"
#include "consolechannel.h"

/*****************************************************************************
 * Initialization
 *****************************************************************************/

ConsoleChannel::ConsoleChannel(QWidget* parent, Doc* doc, quint32 fixture, quint32 channel, bool isCheckable)
    : QGroupBox(parent)
    , m_doc(doc)
    , m_fixture(fixture)
    , m_chIndex(channel)
    , m_group(Fixture::invalidId())
    , m_presetButton(NULL)
    , m_cngWidget(NULL)
    , m_spin(NULL)
    , m_slider(NULL)
    , m_label(NULL)
    , m_resetButton(NULL)
    , m_showResetButton(false)
    , m_menu(NULL)
    , m_selected(false)
{
    Q_ASSERT(doc != NULL);
    Q_ASSERT(channel != QLCChannel::invalid());

    if (isCheckable == true)
        setCheckable(true);
    setFocusPolicy(Qt::NoFocus);
    init();
}

ConsoleChannel::~ConsoleChannel()
{
}

void ConsoleChannel::init()
{
    Fixture* fxi = m_doc->fixture(m_fixture);
    //Q_ASSERT(fxi != NULL);

    new QVBoxLayout(this);
    layout()->setSpacing(0);
    layout()->setContentsMargins(0, 2, 0, 2);

    if (fxi != NULL)
    {
        m_presetButton = new QToolButton(this);
        m_presetButton->setStyle(AppUtil::saneStyle());
        layout()->addWidget(m_presetButton);
        layout()->setAlignment(m_presetButton, Qt::AlignHCenter);
        m_presetButton->setIconSize(QSize(32, 32));
        m_presetButton->setMinimumSize(QSize(32, 32));
        m_presetButton->setMaximumSize(QSize(32, 32));
        m_presetButton->setFocusPolicy(Qt::NoFocus);

        /* Create a menu only if channel has sophisticated contents */
        if (fxi->fixtureDef() != NULL && fxi->fixtureMode() != NULL)
            initMenu();
        else
            m_presetButton->setStyleSheet("QToolButton { border-image: url(:/intensity.png) 0 0 0 0 stretch stretch; }");
    }

    /* Value edit */
    m_spin = new QSpinBox(this);
    m_spin->setRange(0, UCHAR_MAX);
    m_spin->setValue(0);
    m_spin->setMinimumWidth(25);
    m_spin->setMaximumWidth(40);
    m_spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_spin->setStyle(AppUtil::saneStyle());
    layout()->addWidget(m_spin);
    m_spin->setAlignment(Qt::AlignCenter);
    m_spin->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    layout()->setAlignment(m_spin, Qt::AlignHCenter);

    /* Value slider */
    m_slider = new ClickAndGoSlider(this);
    m_slider->setInvertedAppearance(false);
    m_slider->setRange(0, UCHAR_MAX);
    m_slider->setPageStep(1);
    m_slider->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    m_slider->setFocusPolicy(Qt::NoFocus);
    connect(m_slider, SIGNAL(controlClicked()),
            this, SLOT(slotControlClicked()));

    QString style = "QSlider::groove:vertical { background: transparent; width: 32px; } "

                    "QSlider::handle:vertical { "
                    "background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #ddd, stop:0.45 #888, stop:0.50 #000, stop:0.55 #888, stop:1 #999);"
                    "border: 1px solid #5c5c5c;"
                    "border-radius: 4px; margin: 0 -1px; height: 20px; }"

                    "QSlider::handle:vertical:hover {"
                    "background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #eee, stop:0.45 #999, stop:0.50 #ff0000, stop:0.55 #999, stop:1 #ccc);"
                    "border: 1px solid #000; }"

                    "QSlider::add-page:vertical { background: QLinearGradient( x1: 0, y1: 0, x2: 1, y2: 0, stop: 0 #78d, stop: 1 #97CDEC );"
                    "border: 1px solid #5288A7; margin: 0 13px; }"

                    "QSlider::sub-page:vertical { background: QLinearGradient( x1: 0, y1: 0, x2: 1, y2: 0, stop: 0 #888, stop: 1 #ddd );"
                    "border: 1px solid #8E8A86; margin: 0 13px; }"

                    "QSlider::handle:vertical:disabled { background: QLinearGradient(x1:0, y1:0, x2:0, y2:1, stop:0 #ddd, stop:0.45 #888, stop:0.50 #444, stop:0.55 #888, stop:1 #999);"
                    "border: 1px solid #666; }";

    QString userStyle = AppUtil::getStyleSheet("CONSOLE_CHANNEL_COMMON");
    if (!userStyle.isEmpty())
        style = userStyle;

    m_slider->setMinimumWidth(25);
    m_slider->setMaximumWidth(40);
    m_slider->setVisible(false);
    m_slider->setSliderStyleSheet(style);
    layout()->addWidget(m_slider);
    //layout()->setAlignment(m_slider, Qt::AlignHCenter);

    /* Channel number label */
    m_label = new QLabel(this);
    m_label->setMinimumWidth(25);
    m_label->setMaximumWidth(80);
    layout()->addWidget(m_label);
    m_label->setAlignment(Qt::AlignCenter);
    m_label->setText(QString::number(m_chIndex + 1));
    m_label->setFocusPolicy(Qt::NoFocus);
    m_label->setWordWrap(true);

    /* Set tooltip */
    if (fxi == NULL)
    {
        setToolTip(tr("Intensity"));
    }
    else
    {
        const QLCChannel *ch = fxi->channel(m_chIndex);
        Q_ASSERT(ch != NULL);
        setToolTip(QString("%1").arg(ch->name()));
        setValue(ch->defaultValue(), false);
        m_channel = ch;
    }

    connect(m_spin, SIGNAL(valueChanged(int)), this, SLOT(slotSpinChanged(int)));
    connect(m_slider, SIGNAL(valueChanged(int)), this, SLOT(slotSliderChanged(int)));
    connect(this, SIGNAL(toggled(bool)), this, SLOT(slotChecked(bool)));
}

void ConsoleChannel::showEvent(QShowEvent *)
{
    if (m_styleSheet.isEmpty() == false)
    {
        setChannelStyleSheet(m_styleSheet);
        m_slider->setVisible(true);
        m_styleSheet = "";
    }
}

/*****************************************************************************
 * Fixture & Channel
 *****************************************************************************/

quint32 ConsoleChannel::fixture() const
{
    return m_fixture;
}

quint32 ConsoleChannel::channelIndex() const
{
    return m_chIndex;
}

const QLCChannel *ConsoleChannel::channel()
{
    return m_channel;
}

/*************************************************************************
 * Group
 *************************************************************************/
void ConsoleChannel::setLabel(QString label)
{
    m_label->setText(label);
}

void ConsoleChannel::setChannelsGroup(quint32 grpid)
{
    m_group = grpid;
    m_pickup.reset();
    ChannelsGroup *grp = m_doc->channelsGroup(grpid);
    connect(grp, SIGNAL(valueChanged(quint32,uchar)),
            this, SLOT(slotInputValueChanged(quint32,uchar)));
}

void ConsoleChannel::slotInputValueChanged(quint32 channel, uchar value)
{
    Q_UNUSED(channel)
    // A channel group's external fader is picked up before it follows (Q299)
    ChannelsGroup *grp = m_doc->channelsGroup(m_group);
    QSharedPointer<QLCInputSource> src = grp != NULL ? grp->inputSource() : QSharedPointer<QLCInputSource>();
    // Another fader drives the group now: where the old one was is no guide
    bool sendBack = false;
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (!src.isNull() && src->isValid())
    {
        m_pickup.setSource(src->universe(), src->channel());
        // Its type's declared fact sets the rule (S2)
        m_pickup.setFact(iom->faderFact(src->universe(), src->channel()));
    }
    if (m_pickup.accept(value, m_slider->value(), &sendBack))
        setValue(value);
    // A motor fader starts to wait: it is sent the group's value once
    if (sendBack && !src.isNull() && src->isValid())
        iom->sendFeedBack(src->universe(), src->channel(), uchar(m_slider->value()), QVariant());
    const QString hint = pickupHint();
    if (!hint.isEmpty())
        m_slider->setToolTip(hint);
    else if (!m_slider->toolTip().isEmpty() && m_slider->toolTip() == m_lastHint)
        m_slider->setToolTip(QString());
    m_lastHint = hint;
}

QString ConsoleChannel::pickupHint() const
{
    if (!m_pickup.waiting(m_slider->value()))
        return QString();
    return FaderPickup::hintText(m_label->text(), int(m_slider->value() * 100.0 / UCHAR_MAX + 0.5));
}

/*****************************************************************************
 * Value
 *****************************************************************************/

void ConsoleChannel::setValue(uchar value, bool apply)
{
    if (m_slider->value() == value &&
        m_spin->value() == value)
            return;

    if (apply == false)
    {
        m_spin->blockSignals(true);
        m_slider->blockSignals(true);
    }

    m_slider->setValue(int(value));
    m_spin->setValue(int(value));

    if (apply == false)
    {
        m_spin->blockSignals(false);
        m_slider->blockSignals(false);
    }
}

uchar ConsoleChannel::value() const
{
    return uchar(m_slider->value());
}

void ConsoleChannel::slotSpinChanged(int value)
{
    if (value != m_slider->value())
        m_slider->setValue(value);

    if (m_group == Fixture::invalidId())
        emit valueChanged(m_fixture, m_chIndex, value);
    else
        emit groupValueChanged(m_group, value);
}

void ConsoleChannel::slotSliderChanged(int value)
{
    if (value != m_spin->value())
        m_spin->setValue(value);
}
void ConsoleChannel::slotChecked(bool state)
{
    emit checked(m_fixture, m_chIndex, state);

    // Emit the current value also when turning the channel back on
    if (state == true)
        emit valueChanged(m_fixture, m_chIndex, m_slider->value());
}

/*************************************************************************
 * Look & Feel
 *************************************************************************/

void ConsoleChannel::setChannelStyleSheet(const QString &styleSheet)
{
    if (isVisible())
    {
        if (QGroupBox::styleSheet() != styleSheet)
            QGroupBox::setStyleSheet(styleSheet);
    }
    else
        m_styleSheet = styleSheet;
}

void ConsoleChannel::showResetButton(bool show)
{
    if (show == true)
    {
        if (m_resetButton == NULL)
        {
            m_resetButton = new QToolButton(this);
            m_resetButton->setStyle(AppUtil::saneStyle());
            layout()->addWidget(m_resetButton);
            layout()->setAlignment(m_resetButton, Qt::AlignHCenter);
            m_resetButton->setIconSize(QSize(32, 32));
            m_resetButton->setMinimumSize(QSize(32, 32));
            m_resetButton->setMaximumSize(QSize(32, 32));
            m_resetButton->setFocusPolicy(Qt::NoFocus);
            m_resetButton->setIcon(QIcon(":/fileclose.png"));
            m_resetButton->setToolTip(tr("Reset this channel"));
        }
        connect(m_resetButton, SIGNAL(clicked(bool)),
                this, SLOT(slotResetButtonClicked()));
    }
    else
    {
        if (m_resetButton != NULL)
        {
            layout()->removeWidget(m_resetButton);
            delete m_resetButton;
            m_resetButton = NULL;
        }
    }
}

bool ConsoleChannel::hasResetButton()
{
    return m_resetButton != NULL ? true : false;
}

namespace
{
/* A hazard's word, read bottom to top in a strip beside its fader. */
class FaderWord final : public QWidget
{
public:
    explicit FaderWord(QWidget *parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("channelLock"));
        setFixedWidth(14);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    }
    void setMark(ConsoleChannel::HazardMark mark)
    {
        m_mark = mark;
        setAccessibleName(ConsoleChannel::hazardWord(mark));
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const QString word = ConsoleChannel::hazardWord(m_mark);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QFont f = font();
        f.setBold(true);
        f.setPixelSize(12);
        const int room = height() - 2;
        while (f.pixelSize() > 7 && QFontMetrics(f).horizontalAdvance(word) + 8 > room)
            f.setPixelSize(f.pixelSize() - 1);
        const QSizeF tag(qMin(room, QFontMetrics(f).horizontalAdvance(word) + 8), width() - 1);
        const bool out = m_mark == ConsoleChannel::HazardOut;
        p.translate(width() / 2.0, height() / 2.0);
        p.rotate(-90);
        const QRectF r(-tag.width() / 2, -tag.height() / 2, tag.width(), tag.height());
        p.setPen(Qt::NoPen);
        p.setBrush(out ? QColor(0x5c, 0, 0) : QColor(Qt::white));
        p.drawRoundedRect(r, 3, 3);
        p.setPen(out ? QColor(Qt::white) : QColor(0x1c, 0x1c, 0x1c));
        p.setFont(f);
        p.drawText(r, Qt::AlignCenter, word);
    }

private:
    ConsoleChannel::HazardMark m_mark = ConsoleChannel::HazardSafe;
};
}

QString ConsoleChannel::hazardWord(HazardMark mark)
{
    switch (mark)
    {
    case HazardSafe: return tr("SAFE");
    case HazardKeptOff: return tr("KEPT OFF");
    case HazardArmed: return tr("ARMED");
    case HazardHoldDown: return tr("HOLD DOWN");
    case HazardOut: return tr("ACTIVE");
    case HazardLockedOut: return tr("LOCKED OUT");
    case NoHazard: break;
    }
    return QString();
}

StateColours::Role ConsoleChannel::hazardRole(HazardMark mark)
{
    if (mark == HazardOut)
        return StateColours::Risk;
    return mark == HazardArmed || mark == HazardHoldDown ? StateColours::Warn : StateColours::Safe;
}

QString ConsoleChannel::hazardStyle(HazardMark mark)
{
    const StateColours::Role role = hazardRole(mark);
    return QStringLiteral("QGroupBox { background-color: %1; border: 1px solid palette(mid); border-radius: 4px; } "
                          "QLabel { color: %2; }")
        .arg(StateColours::fill(role).name(), StateColours::onFill(role).name());
}

void ConsoleChannel::setLocked(const QString &reason, HazardMark mark, LockKind kind)
{
    if (reason == m_lockReason && (reason.isEmpty() || (mark == m_hazardMark && kind == m_lockKind)))
        return;
    const bool was = !m_lockReason.isEmpty();
    m_lockReason = reason;
    m_hazardMark = mark;
    m_lockKind = kind;
    if (!reason.isEmpty() && !was)
        m_openToolTip = toolTip();
    setToolTip(reason.isEmpty() ? m_openToolTip : reason);
    // Shut, not hidden: what goes out is still read here.
    const bool lock = isLocked();
    m_spin->setEnabled(!lock);
    m_slider->setEnabled(!lock);
    if (m_presetButton != NULL)
        m_presetButton->setEnabled(!lock);
    const bool look = lock && kind == LookOnly;
    if (m_resetButton != NULL)
        m_resetButton->setEnabled(!look);
    const bool marked = hazardMark() != NoHazard;
    if (marked && m_lockMark == nullptr)
    {
        QVBoxLayout *box = qobject_cast<QVBoxLayout *>(layout());
        // The word has a strip of its own beside the fader, never on it.
        m_lockMark = new FaderWord(this);
        const int at = box->indexOf(m_slider);
        box->removeWidget(m_slider);
        QHBoxLayout *row = new QHBoxLayout();
        row->setSpacing(1);
        row->setContentsMargins(2, 0, 1, 0);
        row->addWidget(m_lockMark);
        row->addWidget(m_slider);
        box->insertLayout(at, row);
        m_offButton = new QToolButton(this);
        m_offButton->setObjectName(QStringLiteral("channelOff"));
        m_offButton->setStyle(AppUtil::saneStyle());
        m_offButton->setText(tr("Off"));
        m_offButton->setFocusPolicy(Qt::NoFocus);
        box->insertWidget(box->indexOf(m_label) + 1, m_offButton, 0, Qt::AlignHCenter);
        connect(m_offButton, &QToolButton::clicked, this, [this]() { emit offRequest(m_fixture, m_chIndex); });
        // Turning a mouse wheel to scroll never raises one (eventFilter()).
        m_slider->installEventFilter(this);
        m_spin->installEventFilter(this);
    }
    if (m_lockMark != nullptr)
    {
        static_cast<FaderWord *>(m_lockMark)->setMark(mark);
        m_lockMark->setVisible(marked);
        m_offButton->setVisible(marked && !look);
        m_offButton->setToolTip(tr("Turn this hazard off, all of it, and keep it off until a GO fires it "
                                   "again after you let go here"));
    }
    update();
}

bool ConsoleChannel::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Wheel && hazardMark() != NoHazard)
    {
        event->ignore();        // the page scrolls instead
        return true;
    }
    return QGroupBox::eventFilter(watched, event);
}

void ConsoleChannel::paintEvent(QPaintEvent *event)
{
    QGroupBox::paintEvent(event);
    // Safe (or locked out) is hatched as well as green: it reads without the colour, and
    // apart from the pale green of every other fixture.
    if (hazardMark() != HazardSafe && hazardMark() != HazardKeptOff && hazardMark() != HazardLockedOut)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setClipRect(rect().adjusted(2, 2, -2, -2));
    p.setPen(QPen(QColor(0x2e, 0x7d, 0x46, 150), 4));
    for (int y = -width(); y < height() + width(); y += 14)
        p.drawLine(0, y + width(), width(), y);
}

void ConsoleChannel::slotResetButtonClicked()
{
    emit resetRequest(m_fixture, m_chIndex);
}

/*****************************************************************************
 * Menu
 *****************************************************************************/

void ConsoleChannel::initMenu()
{
    Fixture* fxi = m_doc->fixture(fixture());
    Q_ASSERT(fxi != NULL);

    const QLCChannel* ch = fxi->channel(m_chIndex);
    Q_ASSERT(ch != NULL);

    // Get rid of a possible previous menu
    if (m_menu != NULL)
    {
        delete m_menu;
        m_menu = NULL;
    }

    // Create a popup menu and set the channel name as its title
    m_menu = new QMenu(this);
    m_presetButton->setMenu(m_menu);
    m_presetButton->setPopupMode(QToolButton::InstantPopup);

    QString btnIconStr = ch->getIconNameFromGroup(ch->group());
    if (btnIconStr.startsWith(":"))
        m_presetButton->setStyleSheet("QToolButton { border-image: url(" + btnIconStr + ") 0 0 0 0 stretch stretch; }");
    else
    {
        m_presetButton->setStyleSheet("QToolButton { background: " + btnIconStr + "; }");
        setIntensityButton(ch);
    }

    switch(ch->group())
    {
    case QLCChannel::Colour:
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::Preset, ch);
        break;
    case QLCChannel::Effect:
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::Preset, ch);
        break;
    case QLCChannel::Gobo:
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::Preset, ch);
        break;
    default:
        break;
    }

    if (m_cngWidget != NULL)
    {
        QWidgetAction* action = new QWidgetAction(this);
        action->setDefaultWidget(m_cngWidget);
        m_menu->addAction(action);
        connect(m_cngWidget, SIGNAL(levelChanged(uchar)),
                this, SLOT(slotClickAndGoLevelChanged(uchar)));
        connect(m_cngWidget, SIGNAL(levelAndPresetChanged(uchar,QImage)),
                this, SLOT(slotClickAndGoLevelAndPresetChanged(uchar, QImage)));
    }
    else
    {
        QAction* action = m_menu->addAction(m_presetButton->icon(), ch->name());
        m_menu->setTitle(ch->name());
        action->setEnabled(false);
        m_menu->addSeparator();

        // Initialize the preset menu only for intelligent fixtures
        initCapabilityMenu(ch);
    }
}

void ConsoleChannel::setIntensityButton(const QLCChannel* channel)
{
    QFont fnt = m_presetButton->font();
    fnt.setBold(true);
    m_presetButton->setFont(fnt);

    if (channel->colour() == QLCChannel::Red)
    {
        m_presetButton->setText("R"); // Don't localize
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::Red);
    }
    else if (channel->colour() == QLCChannel::Green)
    {
        m_presetButton->setText("G"); // Don't localize
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::Green);
    }
    else if (channel->colour() == QLCChannel::Blue)
    {
        QPalette pal = m_presetButton->palette();
        pal.setColor(QPalette::ButtonText, Qt::white); // Improve contrast
        m_presetButton->setPalette(pal);
        m_presetButton->setText("B"); // Don't localize
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::Blue);
    }
    else if (channel->colour() == QLCChannel::Cyan)
    {
        m_presetButton->setText("C"); // Don't localize
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::Cyan);
    }
    else if (channel->colour() == QLCChannel::Magenta)
    {
        m_presetButton->setText("M"); // Don't localize
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::Magenta);
    }
    else if (channel->colour() == QLCChannel::Yellow)
    {
        m_presetButton->setText("Y"); // Don't localize
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::Yellow);
    }
    else if (channel->colour() == QLCChannel::Amber)
    {
        m_presetButton->setText("A"); // Don't localize
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::Amber);
    }
    else if (channel->colour() == QLCChannel::White)
    {
        m_presetButton->setText("W"); // Don't localize
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::White);
    }
    else if (channel->colour() == QLCChannel::UV)
    {
        m_presetButton->setText("UV"); // Don't localize
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::UV);
    }
    else if (channel->colour() == QLCChannel::Lime)
    {
        m_presetButton->setText("L");
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::Lime);
    }
    else if (channel->colour() == QLCChannel::Indigo)
    {
        m_presetButton->setText("I");
        m_cngWidget = new ClickAndGoWidget();
        m_cngWidget->setType(ClickAndGoWidget::Indigo);
    }
    else
    {
        // None of the primary colours matched and since this is an
        // intensity channel, it must be controlling a plain dimmer OSLT.
        m_presetButton->setStyleSheet("QToolButton { border-image: url(:/intensity.png) 0 0 0 0 stretch stretch; }");
    }
}

void ConsoleChannel::initCapabilityMenu(const QLCChannel* ch)
{
    QLCCapability* cap;
    QMenu* valueMenu;
    QAction* action;
    QString s;
    QString t;

    QListIterator <QLCCapability*> it(ch->capabilities());
    while (it.hasNext() == true)
    {
        cap = it.next();

        // Set the value range and name as the menu item's name: a gobo
        // slot by the glass this unit has loaded in it, if it is named.
        const QString capName = ch->group() == QLCChannel::Gobo
            ? FixtureGlass::slotName(m_doc, m_fixture, m_chIndex, cap) : cap->name();
        s = QString("%1: %2 - %3").arg(capName)
            .arg(cap->min()).arg(cap->max());

        if (cap->max() - cap->min() > 0)
        {
            // Create submenu for ranges of more than one value
            valueMenu = new QMenu(m_menu);
            valueMenu->setTitle(s);

            /* Add a color icon */
            if (ch->group() == QLCChannel::Colour)
                valueMenu->setIcon(colorIcon(cap->name()));

            for (int i = cap->min(); i <= cap->max(); i++)
            {
                action = valueMenu->addAction(t.asprintf("%.3d", i));
                action->setData(i);
            }

            m_menu->addMenu(valueMenu);
        }
        else
        {
            // Just one value in this range, put that into the menu
            action = m_menu->addAction(s);
            action->setData(cap->min());

            /* Add a color icon */
            if (ch->group() == QLCChannel::Colour)
                action->setIcon(colorIcon(cap->name()));
        }
    }

    // Connect menu item activation signal to this
    connect(m_menu, SIGNAL(triggered(QAction*)),
            this, SLOT(slotContextMenuTriggered(QAction*)));

    // Set the menu also as the preset button's popup menu
    m_presetButton->setMenu(m_menu);
}

QIcon ConsoleChannel::colorIcon(const QString& name)
{
    /* Return immediately with a rainbow icon -- if appropriate */
    if (name.toLower().contains("rainbow") ||
            name.toLower().contains("cw") == true)
    {
        return QIcon(":/rainbow.png");
    }
    else if (name.toLower().contains("cto") == true)
    {
        QColor color(255, 201, 0);
        QPixmap pm(32, 32);
        pm.fill(color);
        return QIcon(pm);
    }
    else if (name.toLower().contains("ctb") == true)
    {
        QColor color(0, 128, 190);
        QPixmap pm(32, 32);
        pm.fill(color);
        return QIcon(pm);
    }
    else if (name.toLower().contains("uv") == true)
    {
        QColor color(37, 0, 136);
        QPixmap pm(32, 32);
        pm.fill(color);
        return QIcon(pm);
    }

#ifdef Q_WS_X11
    QColor::setAllowX11ColorNames(true);
#endif
    QStringList colorList(QColor::colorNames());
    QString colname;
    QColor color;
    int index;

    colname = name.toLower().remove(QRegularExpression("[0-9]")).remove(' ');
    index = colorList.indexOf(colname);
    if (index != -1)
    {
        color.fromString(colname);
    }
    else
    {
        QString re("(");
        QListIterator <QString> it(name.toLower().split(" "));
        while (it.hasNext() == true)
        {
            re += it.next();
            if (it.hasNext() == true)
                re += "|";
        }
        re += ")";

        QRegularExpression regex(re, QRegularExpression::CaseInsensitiveOption);
        index = colorList.indexOf(regex);
        if (index != -1)
        {
            color.fromString(colorList.at(index));
        }
    }

    if (color.isValid() == true)
    {
        QPixmap pm(32, 32);
        pm.fill(color);
        return QIcon(pm);
    }
    else
    {
        return QIcon();
    }
}

void ConsoleChannel::contextMenuEvent(QContextMenuEvent* e)
{
    /* "Why is this on?" first, then the presets -- only if the preset menu
       has been created: generic dimmer fixtures don't have capabilities and
       so they will not have these menus either. A channel with no fixture
       (the Simple Desk's universe mode) is asked about by its address. */
    QMenu menu;     // no parent: the next page or another view takes this channel away while it is open
    QAction *why = menu.addAction(WhyOnPanel::actionText());
    why->setObjectName(QStringLiteral("whyOnAction"));
    const bool bare = m_doc->fixture(m_fixture) == NULL;
    const QVariant uni = property("whyUniverse");
    why->setEnabled(!bare || uni.isValid());
    if (m_menu != NULL)
    {
        menu.addSeparator();
        menu.addActions(m_menu->actions());
    }
    e->accept();
    QAction *picked = AppUtil::execMenuFor(&menu, this, e->globalPos());
    if (picked == NULL)
        return;
    if (picked == why)
    {
        if (bare)
            WhyOnPanel::showForAddress(m_doc, uni.toUInt(), int(m_chIndex), this, e->globalPos());
        else
            WhyOnPanel::showFor(m_doc, m_fixture, m_chIndex, this, e->globalPos());
        return;
    }
    // A preset: its data is the DMX value (slotContextMenuTriggered()).
    if (picked->data().isValid())
        slotContextMenuTriggered(picked);
}

void ConsoleChannel::slotContextMenuTriggered(QAction* action)
{
    Q_ASSERT(action != NULL);

    // The menuitem's data contains a valid DMX value
    setValue(action->data().toInt());
}

void ConsoleChannel::slotClickAndGoLevelChanged(uchar level)
{
    setValue(level);
}

void ConsoleChannel::slotClickAndGoLevelAndPresetChanged(uchar level, QImage img)
{
    Q_UNUSED(img)
    setValue(level);
}

/*************************************************************************
 * Selection
 *************************************************************************/

bool ConsoleChannel::isSelected()
{
    return m_selected;
}

void ConsoleChannel::slotControlClicked()
{
    qDebug() << "CONTROL modifier + click";
    if (m_selected == false)
    {
        m_originalStyle = styleSheet();
        int topMargin = isCheckable()?16:1;

        QString common = "QGroupBox::title {top:-15px; left: 12px; subcontrol-origin: border; background-color: transparent; } "
                         "QGroupBox::indicator { width: 18px; height: 18px; } "
                         "QGroupBox::indicator:checked { image: url(:/checkbox_full.png) } "
                         "QGroupBox::indicator:unchecked { image: url(:/checkbox_empty.png) }";
        QString ssSelected = QString("QGroupBox { background-color: qlineargradient(x1: 0, y1: 0, x2: 0, y2: 1, stop: 0 #D9D730, stop: 1 #AFAD27); "
                                 "border: 1px solid gray; border-radius: 4px; margin-top: %1px; margin-right: 1px; } "
                                 "QLabel { color: #1c1c1c; } " +  // colour-ok: the strip is light in every theme
                                 (isCheckable()?common:"")).arg(topMargin);
        setChannelStyleSheet(ssSelected);
        m_selected = true;
    }
    else
    {
        setChannelStyleSheet(m_originalStyle);
        m_selected = false;
    }
}
