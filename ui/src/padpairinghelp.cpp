/*
  Q Light Controller Plus - qlcconsole
  padpairinghelp.cpp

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

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QUrl>
#include <QVBoxLayout>
#include <climits>

#include "padpairinghelp.h"
#include "doc.h"
#include "inputoutputmap.h"
#include "inputpatch.h"
#include "ioplugincache.h"
#include "qlcioplugin.h"
#include "statecolours.h"

namespace
{
/** A PlayStation pad from the front with only what step 2 needs on it: the
 *  two buttons to hold, lit and named. */
class HoldPicture final : public QWidget
{
public:
    HoldPicture(const QString &small, QWidget *parent)
        : QWidget(parent)
        , m_small(small)
    {
        setObjectName(QStringLiteral("padPairingPicture"));
        setFixedHeight(210);
        setAccessibleName(PadPairingHelp::tr("Hold %1, left of the touchpad, and the PS button, under it").arg(small));
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        // Drawn 480 x 210, in the middle.
        const qreal s = qMin(1.0, width() / 480.0);
        p.translate((width() - 480 * s) / 2, 0);
        p.scale(s, s);

        const QColor ink = palette().color(QPalette::WindowText);
        QColor line = ink, faint = ink;
        line.setAlphaF(0.65f);
        faint.setAlphaF(0.07f);
        const QColor lit(0x1e, 0x88, 0xe5);

        QPainterPath body;
        body.moveTo(170, 28);
        body.cubicTo(200, 18, 280, 18, 310, 28);
        body.cubicTo(345, 34, 352, 60, 360, 100);
        body.cubicTo(370, 150, 372, 196, 346, 198);
        body.cubicTo(326, 199, 318, 160, 300, 146);
        body.lineTo(180, 146);
        body.cubicTo(162, 160, 154, 199, 134, 198);
        body.cubicTo(108, 196, 110, 150, 120, 100);
        body.cubicTo(128, 60, 135, 34, 170, 28);
        p.setPen(QPen(line, 2));
        p.setBrush(faint);
        p.drawPath(body);

        // The rest of the pad, quiet: touchpad, D-pad, face buttons, sticks, Options.
        p.setPen(QPen(line, 1.2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(196, 32, 88, 48), 6, 6);
        p.drawRoundedRect(QRectF(153, 60, 10, 32), 3, 3);
        p.drawRoundedRect(QRectF(142, 71, 32, 10), 3, 3);
        for (const QPointF &c : { QPointF(322, 60), QPointF(322, 92), QPointF(306, 76), QPointF(338, 76) })
            p.drawEllipse(c, 7, 7);
        p.drawEllipse(QPointF(196, 118), 18, 18);
        p.drawEllipse(QPointF(284, 118), 18, 18);
        p.drawRoundedRect(QRectF(290, 34, 7, 15), 3.5, 3.5);

        // The two to hold.
        p.setPen(QPen(lit, 1.5));
        p.drawLine(QPointF(182, 41), QPointF(92, 41));
        p.drawLine(QPointF(240, 116), QPointF(240, 170));
        p.setBrush(lit);
        p.drawRoundedRect(QRectF(182, 33, 9, 17), 4.5, 4.5);
        p.drawEllipse(QPointF(240, 106), 10, 10);

        QFont f = font();
        f.setBold(true);
        p.setFont(f);
        p.setPen(ink);
        p.drawText(QRectF(0, 26, 86, 30), Qt::AlignRight | Qt::AlignVCenter, m_small);
        p.drawText(QRectF(170, 172, 140, 24), Qt::AlignHCenter | Qt::AlignTop, PadPairingHelp::tr("PS button"));
    }

private:
    QString m_small;
};
}

PadPairingHelp::Platform PadPairingHelp::thisPlatform()
{
#if defined(Q_OS_MACOS)
    return Mac;
#elif defined(Q_OS_WIN)
    return Windows;
#else
    return Linux;
#endif
}

QString PadPairingHelp::kindOf(const QString &device, const QString &profile)
{
    const QString both = device + QLatin1Char('\n') + profile;
    if (both.contains(QLatin1String("dualsense"), Qt::CaseInsensitive))
        return QStringLiteral("dualsense");
    if (both.contains(QLatin1String("dualshock"), Qt::CaseInsensitive))
        return QStringLiteral("dualshock4");
    if (both.contains(QLatin1String("xbox"), Qt::CaseInsensitive))
        return QStringLiteral("xbox");
    return QString();
}

QString PadPairingHelp::shortName(const QString &kind)
{
    if (kind == QLatin1String("dualsense"))
        return tr("DualSense");
    if (kind == QLatin1String("dualshock4"))
        return tr("DualShock 4");
    if (kind == QLatin1String("xbox"))
        return tr("Xbox controller");
    return tr("controller");
}

QString PadPairingHelp::settingsUrl(Platform platform)
{
    switch (platform)
    {
        case Mac: return QStringLiteral("x-apple.systempreferences:com.apple.BluetoothSettings");
        case Windows: return QStringLiteral("ms-settings:bluetooth");
        case Linux: break;
    }
    return QString();
}

QStringList PadPairingHelp::steps(const QString &kind, Platform platform)
{
    QStringList list;
    /* The makers' own steps (checked 2026-12-23): playstation.com "How to use
       DualSense wireless controllers with PC, Mac and mobile devices",
       support.apple.com 111100 (PlayStation) and 111101 (Xbox). */
    if (kind == QLatin1String("dualsense"))
        list << tr("Unplug its USB cable. If the white lights under the touchpad are on, hold the "
                   "<b>PS button</b> until they go out.")
             << tr("Hold <b>Create</b> (the small button left of the touchpad), then hold the <b>PS button</b> "
                   "too. Let go when the light bar flashes.");
    else if (kind == QLatin1String("dualshock4"))
        list << tr("Unplug its USB cable. If its light bar is on, hold the <b>PS button</b> until it goes out.")
             << tr("Hold <b>Share</b> (the small button left of the touchpad) and the <b>PS button</b> together. "
                   "Let go when the light bar flashes.");
    else if (kind == QLatin1String("xbox"))
        list << tr("Press the <b>Xbox button</b> to switch it on.")
             << tr("Hold the small <b>Pair button</b> on its top edge for a few seconds. Let go when the "
                   "Xbox button flashes quickly.");
    else
        return list;

    const QString pad = shortName(kind);
    switch (platform)
    {
        case Mac:
            list << tr("Open the Mac's Bluetooth settings (the button below), find the %1 under Nearby Devices "
                       "and click <b>Connect</b>.").arg(pad);
            break;
        case Windows:
            list << tr("Open Windows' Bluetooth settings (the button below), click <b>Add device</b>, then "
                       "<b>Bluetooth</b>, and pick the controller.");
            break;
        case Linux:
            list << tr("Open this computer's Bluetooth settings and pick the controller from the list.");
            break;
    }
    return list;
}

bool PadPairingHelp::isKindHere(const Doc *doc, const QString &kind)
{
    if (doc == nullptr || doc->ioPluginCache() == nullptr || kind.isEmpty())
        return false;
    for (QLCIOPlugin *plugin : doc->ioPluginCache()->plugins())
    {
        if (plugin == nullptr || (plugin->capabilities() & QLCIOPlugin::Input) == 0)
            continue;
        const QStringList lines = plugin->inputs();
        for (int l = 0; l < lines.size(); ++l)
            if (kindOfLine(plugin, quint32(l)) == kind)
                return true;
    }
    return false;
}

QString PadPairingHelp::kindOfLine(QLCIOPlugin *plugin, quint32 line)
{
    if (plugin == nullptr || plugin->inputConnectionInfo(line).isEmpty())
        return QString();       // no game controller
    const QString kind = plugin->inputDeviceKind(line);
    return !kind.isEmpty() ? kind : kindOf(plugin->inputs().value(int(line)), QString());
}

PadPairingHelp *PadPairingHelp::open(Doc *doc, QWidget *parent, quint32 universe,
                                     const QString &device, const QString &kind)
{
    static QPointer<PadPairingHelp> s_open;
    if (s_open && (s_open->m_doc != doc || s_open->m_universe != universe
                   || s_open->m_device != device || s_open->m_kind != kind))
        delete s_open.data();
    if (s_open.isNull())
    {
        // Over the main window, never the details window that asked (it closes).
        QWidget *main = parent;
        while (main != nullptr && main->parentWidget() != nullptr)
            main = main->parentWidget();
        s_open = new PadPairingHelp(doc, universe, device, kind, thisPlatform(), main);
        s_open->setAttribute(Qt::WA_DeleteOnClose);
    }
    s_open->show();
    s_open->raise();
    s_open->activateWindow();
    return s_open;
}

PadPairingHelp::PadPairingHelp(Doc *doc, quint32 universe, const QString &device, const QString &kind,
                               Platform platform, QWidget *parent)
    : QDialog(parent)
    , m_doc(doc)
    , m_universe(universe)
    , m_device(device)
    , m_kind(kind)
    , m_status(new QLabel(this))
    , m_use(new QPushButton(tr("Use It"), this))
{
    setObjectName(QStringLiteral("padPairingHelp"));
    setWindowTitle(kind == QLatin1String("xbox") ? tr("Connect an Xbox Controller")
                   : kind.isEmpty() ? tr("Connect a Controller")
                                    : tr("Connect a %1").arg(shortName(kind)));
    setProperty("helpTopic", QStringLiteral("connections.md#pairing-a-controller-over-bluetooth"));
    setModal(false);
    QVBoxLayout *lay = new QVBoxLayout(this);

    // What it is now, live: the last step is watching this change.
    QHBoxLayout *top = new QHBoxLayout;
    m_status->setObjectName(QStringLiteral("padPairingStatus"));
    m_status->setWordWrap(true);
    m_status->setTextFormat(Qt::PlainText);
    top->addWidget(m_status, 1);
    m_use->setObjectName(QStringLiteral("padPairingUse"));
    m_use->setAutoDefault(false);
    top->addWidget(m_use);
    lay->addLayout(top);

    // The steps scroll, so the window fits a small screen and Close stays on it.
    QScrollArea *scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QWidget *page = new QWidget(scroll);
    QVBoxLayout *body = new QVBoxLayout(page);
    body->setContentsMargins(0, 0, 0, 0);
    auto add = [body, page](const QString &html, const char *name) {
        QLabel *l = new QLabel(html, page);
        l->setObjectName(QLatin1String(name));
        l->setWordWrap(true);
        l->setTextFormat(Qt::RichText);
        body->addWidget(l);
    };
    const bool sony = kind == QLatin1String("dualsense") || kind == QLatin1String("dualshock4");
    const QStringList how = steps(kind, platform);
    if (how.isEmpty())
        add(tr("Switch it on, or plug in its cable. It reconnects by itself."), "padPairingWake");
    else
    {
        add(tr("<b>Used on this computer before?</b> Press its %1. It reconnects by itself in a few seconds.")
                .arg(sony ? tr("PS button") : tr("Xbox button")), "padPairingWake");
        QString html = tr("<b>First time, or since used with something else:</b>") + QStringLiteral("<ol>");
        for (const QString &s : how)
            html += QStringLiteral("<li>%1</li>").arg(s);
        add(html + QStringLiteral("</ol>"), "padPairingSteps");
        if (sony)
        {
            // Step 2 on the pad itself: the two buttons to hold, lit.
            body->addWidget(new HoldPicture(kind == QLatin1String("dualsense") ? tr("Create") : tr("Share"), page));
        }
        add(tr("<b>Still not here?</b> Plug it in with a USB cable that carries data (some only charge). "
               "If Bluetooth lists it but it won't connect, remove it there and start again from step 1."),
            "padPairingElse");
    }
    body->addStretch(1);
    scroll->setWidget(page);
    lay->addWidget(scroll, 1);

    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::close);
    const QString url = settingsUrl(platform);
    if (!how.isEmpty() && !url.isEmpty())
    {
        QPushButton *b = box->addButton(tr("Open Bluetooth Settings"), QDialogButtonBox::ActionRole);
        b->setObjectName(QStringLiteral("padPairingSettings"));
        b->setAutoDefault(false);
        connect(b, &QPushButton::clicked, this, [url]() { QDesktopServices::openUrl(QUrl(url)); });
    }
    lay->addWidget(box);
    // Space or Return pressed here by habit (a GO) only closes this.
    if (QPushButton *close = box->button(QDialogButtonBox::Close))
    {
        close->setDefault(true);
        close->setFocus();
    }

    connect(m_use, &QPushButton::clicked, this, &PadPairingHelp::useIt);
    connect(StateColours::instance(), &StateColours::changed, this, &PadPairingHelp::updateStatus);
    if (InputOutputMap *iom = doc != nullptr ? doc->inputOutputMap() : nullptr)
    {
        connect(iom, &InputOutputMap::inputDeviceConnected, this, &PadPairingHelp::updateStatus);
        connect(iom, &InputOutputMap::inputDeviceDisconnected, this, &PadPairingHelp::updateStatus);
        connect(iom, &InputOutputMap::offlinePatchesChanged, this, &PadPairingHelp::updateStatus);
        connect(iom, &InputOutputMap::pluginConfigurationChanged, this, &PadPairingHelp::updateStatus);
        connect(iom, &InputOutputMap::inputSlotChanged, this, &PadPairingHelp::updateStatus);
    }
    updateStatus();
    resize(560, sony ? 560 : 340);
}

void PadPairingHelp::updateStatus()
{
    InputOutputMap *iom = m_doc.isNull() ? nullptr : m_doc->inputOutputMap();
    if (iom == nullptr)
        return;
    m_offerPlugin.clear();
    m_offerDevice.clear();
    InputPatch *ip = iom->inputPatch(m_universe);
    bool here = ip != nullptr && ip->isPatched();
    QString text;
    if (m_universe == UINT_MAX)
    {
        // Asked for a kind of pad, not for one the show waits for: any of that kind.
        const QString pad = shortName(m_kind);
        here = isKindHere(m_doc, m_kind);
        text = here ? tr("✓ %1 connected. You can close this.").arg(pad)
                    : tr("No %1 is connected.").arg(pad);
    }
    else if (here)
        text = tr("✓ %1 is connected (universe %2). You can close this.")
                   .arg(ip->inputName()).arg(m_universe + 1);
    else
    {
        text = tr("%1 is not connected (universe %2).").arg(m_device).arg(m_universe + 1);
        // Paired, but not the very pad the show had: one click takes it.
        const QList<InputOutputMap::InputSlotOffer> offers = iom->inputSlotOffers();
        for (const InputOutputMap::InputSlotOffer &o : offers)
        {
            if (o.universe != m_universe)
                continue;
            m_offerPlugin = o.plugin;
            m_offerDevice = o.device;
            text = tr("%1 is here, but this show was set up with %2.").arg(o.device, m_device);
            break;
        }
    }
    m_status->setText(text);
    m_status->setProperty("connected", here);
    m_status->setStyleSheet(QStringLiteral("QLabel { %1 padding: 6px; }")
        .arg(StateColours::chipStyle(here ? StateColours::Live : StateColours::Warn)));
    m_use->setVisible(!m_offerDevice.isEmpty());
    m_use->setToolTip(tr("Use it for universe %1, and remember it with the show").arg(m_universe + 1));
}

void PadPairingHelp::useIt()
{
    if (m_doc.isNull() || m_offerDevice.isEmpty())
        return;
    if (m_doc->inputOutputMap()->addInputSlotDevice(m_universe, m_offerPlugin, m_offerDevice))
        m_doc->setModified();
    updateStatus();
}
