/*
  qlcconsole
  networkpicture.cpp

  Copyright (c) qlcconsole contributors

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

#include <QAbstractButton>
#include <QHostAddress>
#include <QLabel>
#include <QNetworkInterface>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionFocusRect>
#include <QStylePainter>
#include <QSysInfo>
#include <QVBoxLayout>

#include <algorithm>

#include "networkpicture.h"
#include "inputoutputmap.h"
#include "networkroute.h"
#include "outputpatch.h"
#include "phonewifi.h"
#include "rignetwork.h"
#include "showwebaccess.h"
#include "statecolours.h"
#include "apputil.h"
#include "doc.h"

namespace
{
const int kPad = 10;        //!< inside a card
const int kGap = 10;        //!< between cards

/** The devices a patch is aimed at by address: Art-Net's and WLED's
 *  "outputIP" (its backups too), sACN unicast's "ucastIP" */
QStringList targetsOf(const QMap<QString, QVariant> &params)
{
    QStringList out;
    for (auto it = params.constBegin(); it != params.constEnd(); ++it)
        if (it.key().startsWith(QLatin1String("outputIP")) || it.key() == QLatin1String("ucastIP"))
        {
            const QString ip = it.value().toString().trimmed();
            if (!ip.isEmpty() && !out.contains(ip))
                out << ip;
        }
    return out;
}

StateColours::Role stateRole(NetworkPicture::State state)
{
    switch (state)
    {
    case NetworkPicture::Sending: return StateColours::Live;
    case NetworkPicture::Held: return StateColours::Warn;
    case NetworkPicture::NoWay: return StateColours::Risk;
    case NetworkPicture::Nothing: break;
    }
    return StateColours::Muted;
}

/** One fact about a network, that opens the setting that decides it: the
 *  words in their colour, a ▸ at the end, underlined under the pointer */
class FactRow final : public QAbstractButton
{
public:
    FactRow(const QString &text, NetworkPicture::State state, bool bold, QWidget *parent)
        : QAbstractButton(parent), m_state(state), m_bold(bold)
    {
        setText(text);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setAttribute(Qt::WA_Hover);
    }

    /** The three corners of a QR code before the words */
    void setCode(bool on) { m_code = on; }

    QSize sizeHint() const override
    {
        const QFontMetrics fm(wordsFont());
        return QSize(fm.horizontalAdvance(text()) + 2 * fm.height() + 8, fm.height() + 6);
    }
    QSize minimumSizeHint() const override
    {
        return QSize(fontMetrics().averageCharWidth() * 16, sizeHint().height());
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QStylePainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QFont f = wordsFont();
        const QFontMetrics fm(f);
        const QColor ink = m_state == NetworkPicture::Nothing ? palette().color(QPalette::WindowText)
                                                               : StateColours::text(stateRole(m_state), palette());
        const QString arrow = QStringLiteral("\u25B8");
        const int arrowW = fm.horizontalAdvance(arrow) + 6;
        int x = 0;
        if (m_code)
        {
            const qreal s = qRound(fm.height() * 0.72), k = s * 0.4, d = s - k;
            const QPointF at(0, (height() - s) / 2);
            p.setPen(Qt::NoPen);
            p.setBrush(ink);
            for (const QPointF &c : { QPointF(0, 0), QPointF(d, 0), QPointF(0, d) })
            {
                QPainterPath ring;
                ring.addRect(QRectF(at + c, QSizeF(k, k)));
                ring.addRect(QRectF(at + c + QPointF(k / 3.4, k / 3.4), QSizeF(k - 2 * k / 3.4, k - 2 * k / 3.4)));
                p.drawPath(ring);
            }
            p.drawRect(QRectF(at + QPointF(d, d), QSizeF(k / 2, k / 2)));
            p.drawRect(QRectF(at + QPointF(d + k / 2, d + k / 2), QSizeF(k / 2, k / 2)));
            x = qRound(s) + 7;
        }
        QFont words = f;
        words.setUnderline(underMouse());
        p.setFont(words);
        p.setPen(ink);
        const QString shown = fm.elidedText(text(), Qt::ElideRight, width() - x - arrowW);
        p.drawText(QRect(x, 0, width() - x - arrowW, height()), Qt::AlignLeft | Qt::AlignVCenter, shown);
        p.setFont(f);
        p.setPen(StateColours::text(StateColours::Muted, palette()));
        p.drawText(rect(), Qt::AlignRight | Qt::AlignVCenter, arrow);
        if (hasFocus())
        {
            QStyleOptionFocusRect focus;
            focus.initFrom(this);
            focus.rect = rect();
            p.drawPrimitive(QStyle::PE_FrameFocusRect, focus);
        }
    }

private:
    QFont wordsFont() const
    {
        QFont f = font();
        f.setBold(m_bold);
        return f;
    }

    NetworkPicture::State m_state;
    bool m_bold;
    bool m_code = false;
};

QString title(const NetworkPicture::Network &n, const NetworkPicture::Model &m)
{
    if (!n.wifi.isEmpty())
        return n.wifi;
    if (!m.showHasNetworks)
        return n.here ? NetworkPicture::tr("This computer's network") : NetworkPicture::tr("A network that isn't here");
    return n.shows ? NetworkPicture::tr("The show's network") : NetworkPicture::tr("Not the show's network");
}

/** Under its name: how this computer is on it */
QString detail(const NetworkPicture::Network &n, const NetworkPicture::Model &m)
{
    QStringList says;
    if (!n.wifi.isEmpty() && m.showHasNetworks)
        says << (n.shows ? NetworkPicture::tr("The show's network") : NetworkPicture::tr("Not the show's network"));
    for (const NetworkPicture::Connection &c : n.connections)
        says << QStringLiteral("%1, %2").arg(c.name, c.address);
    if (!n.here)
        says << NetworkPicture::tr("This computer isn't on it");
    return says.join(QStringLiteral(" \u00B7 "));
}

QString count(int universes)
{
    return universes == 1 ? NetworkPicture::tr("1 universe") : NetworkPicture::tr("%1 universes").arg(universes);
}

QString dmxWords(const NetworkPicture::Network &n)
{
    QStringList says;
    if (!n.sending.isEmpty())
        says << NetworkPicture::tr("sending %1").arg(count(n.sending.size()));
    if (!n.held.isEmpty())
        says << NetworkPicture::tr("%1 held").arg(count(n.held.size()));
    if (!n.noWay.isEmpty())
        says << NetworkPicture::tr("no way out for %1").arg(count(n.noWay.size()));
    if (says.isEmpty())
        return n.off ? NetworkPicture::tr("Send DMX is off") : NetworkPicture::tr("No DMX goes out here");
    return NetworkPicture::tr("DMX: %1").arg(says.join(NetworkPicture::tr(", ")));
}

/** Which universes those are, and why some don't go */
QStringList dmxMore(const NetworkPicture::Network &n)
{
    QStringList says;
    if (!n.sending.isEmpty())
        says << NetworkPicture::tr("Sending: %1").arg(NetworkPicture::universesText(n.sending));
    if (!n.held.isEmpty())
        says << NetworkPicture::tr("Held: %1").arg(NetworkPicture::universesText(n.held));
    if (!n.noWay.isEmpty())
        says << NetworkPicture::tr("No way out: %1").arg(NetworkPicture::universesText(n.noWay));
    if (!n.why.isEmpty())
        says << n.why;
    return says;
}
}

/*****************************************************************************
 * The model
 *****************************************************************************/

NetworkPicture::State NetworkPicture::Network::dmx() const
{
    return !sending.isEmpty() ? Sending : !held.isEmpty() ? Held : !noWay.isEmpty() ? NoWay : Nothing;
}

QString NetworkPicture::universesText(QList<int> numbers)
{
    std::sort(numbers.begin(), numbers.end());
    numbers.erase(std::unique(numbers.begin(), numbers.end()), numbers.end());
    if (numbers.isEmpty())
        return QString();
    if (numbers.size() == 1)
        return tr("Universe %1").arg(numbers.first());
    QStringList runs;
    for (int i = 0; i < numbers.size();)
    {
        int j = i;
        while (j + 1 < numbers.size() && numbers.at(j + 1) == numbers.at(j) + 1)
            ++j;
        if (j - i >= 2)
            runs << tr("%1 to %2", "universe numbers").arg(numbers.at(i)).arg(numbers.at(j));
        else
            for (int k = i; k <= j; ++k)
                runs << QString::number(numbers.at(k));
        i = j + 1;
    }
    QString text = runs.takeLast();
    if (!runs.isEmpty())
        text = tr("%1 and %2", "a list's last two").arg(runs.join(tr(", ")), text);
    return tr("Universes %1").arg(text);
}

QString NetworkPicture::connectionName(const QString &iface, const QString &address)
{
    const QHostAddress ip(address);
    QNetworkInterface::InterfaceType type = QNetworkInterface::Unknown;
    for (const QNetworkInterface &i : QNetworkInterface::allInterfaces())
        for (const QNetworkAddressEntry &e : i.addressEntries())
            if (e.ip() == ip)
                type = i.type();
    const QString kind = type == QNetworkInterface::Wifi ? tr("Wi-Fi")
                         : type == QNetworkInterface::Ethernet ? tr("Ethernet") : QString();
    if (kind.isEmpty() || iface.startsWith(kind, Qt::CaseInsensitive))
        return iface.isEmpty() ? tr("Network") : iface;
    return iface.isEmpty() ? kind : QStringLiteral("%1 (%2)").arg(kind, iface);
}

NetworkPicture::Model NetworkPicture::read(Doc *doc)
{
    Model m;
    const InputOutputMap *ioMap = doc->inputOutputMap();
    const ShowWebAccess *web = doc->webAccess();
    const QStringList showNets = ioMap->rigNetworks();
    m.showHasNetworks = !showNets.isEmpty();

    // The networks this computer is on: two ways onto one are one network.
    for (const NetworkRoute::LocalAddress &a : NetworkRoute::localAddresses())
    {
        if (a.ip.isLoopback() || a.tunnel || a.ip.protocol() != QAbstractSocket::IPv4Protocol)
            continue;
        const QString net = NetworkRoute::networkOf(a.ip, a.prefix);
        auto at = std::find_if(m.networks.begin(), m.networks.end(),
                               [&net](const Network &n) { return n.network == net; });
        if (at == m.networks.end())
        {
            Network n;
            n.network = net;
            n.wifi = PhoneWifi::on(net).name;
            n.off = true;
            m.networks << n;
            at = m.networks.end() - 1;
        }
        at->shows = at->shows || RigNetwork::contains(showNets, a.ip);
        at->off = at->off && ioMap->connectionsOff().contains(a.iface);
        at->connections << Connection{ a.iface, connectionName(a.iface, a.ip.toString()), a.ip.toString() };
    }
    auto withAddress = [&m](const QString &ip) {
        const QHostAddress a(ip);
        for (int i = 0; i < m.networks.size(); ++i)
            for (const Connection &c : m.networks.at(i).connections)
                if (!a.isNull() && QHostAddress(c.address) == a)
                    return i;
        return -1;
    };
    auto named = [&m](const QString &network) {
        for (int i = 0; i < m.networks.size(); ++i)
            if (!network.isEmpty() && m.networks.at(i).network == network)
                return i;
        return -1;
    };

    /* The universes that go out over a network. A USB box is not one, and a
       WLED with no address yet has nowhere to send: neither is here. */
    for (quint32 u = 0; u < ioMap->universesCount(); ++u)
        for (int o = 0; o < ioMap->outputPatchesCount(u); ++o)
        {
            OutputPatch *op = ioMap->outputPatch(u, o);
            if (op == nullptr || op->plugin() == nullptr)
                continue;
            const QString line = op->isPending() ? op->pendingUid() : op->outputName();
            const QStringList targets = targetsOf(op->getPluginParameters());
            const bool byAddress = NetworkRoute::isAddressIdentity(line);
            if (byAddress ? QHostAddress(line).isLoopback()
                          : targets.isEmpty() || QHostAddress(targets.first()).isLoopback())
                continue;

            int at = -1;
            if (byAddress)
            {
                at = withAddress(line);
                if (at < 0)
                    at = named(op->pendingNetwork());
            }
            else        // aimed at a device: whichever way the system would send
            {
                const QHostAddress from = NetworkRoute::sourceFor(QHostAddress(targets.first()));
                at = from.isNull() ? -1 : withAddress(from.toString());
            }
            const bool missing = at < 0 || !m.networks.at(at).here;
            QString wants;
            if (at < 0)
            {
                // The show's network it is in, else the one it was patched on.
                wants = !op->pendingNetwork().isEmpty() ? op->pendingNetwork() : byAddress ? line : targets.first();
                const QHostAddress in(wants.section(QLatin1Char('/'), 0, 0));
                bool shows = false;
                for (const QString &s : showNets)
                    if (!shows && RigNetwork::contains({ s }, in))
                    {
                        wants = s;
                        shows = true;
                    }
                at = named(wants);
                if (at < 0)
                {
                    Network n;
                    n.network = wants;
                    n.here = false;
                    n.shows = shows;
                    m.networks << n;
                    at = int(m.networks.size()) - 1;
                }
            }
            Network &n = m.networks[at];
            QString why;
            QList<int> *list = &n.sending;
            if (missing)
            {
                // Whatever else would hold it: there is nowhere to send it.
                list = &n.noWay;
                why = tr("Nothing on this computer is on %1. Is its cable in?").arg(n.network);
            }
            else if (op->isHeld())
            {
                list = &n.held;
                why = op->heldReason();
            }
            else if (op->isPending())
            {
                list = &n.noWay;
                why = op->reconnectHeld();
            }
            if (!list->contains(int(u) + 1))
                *list << int(u) + 1;
            if (n.why.isEmpty())
                n.why = why;
        }

    // The web pages: which networks they are served on, and to whom.
    const bool running = web->state() == ShowWebAccess::Running || web->state() == ShowWebAccess::CommandLine;
    if ((web->isEnabled() || running) && web->state() != ShowWebAccess::Failed)
    {
        const QString bind = web->bindHost();
        const QString also = web->crewListenHost();
        const QPair<QHostAddress, int> phoneOnly = web->phoneOnlyNetwork().isEmpty()
            ? qMakePair(QHostAddress(), -1) : QHostAddress::parseSubnet(web->phoneOnlyNetwork());
        const QString join = web->network() ? web->qrHost() : QString();
        for (Network &n : m.networks)
            for (const Connection &c : std::as_const(n.connections))
            {
                if (bind != QLatin1String("0.0.0.0") && c.address != bind && c.address != also)
                    continue;
                const bool phonesOnly = phoneOnly.second >= 0 && QHostAddress(c.address).isInSubnet(phoneOnly);
                n.web = phonesOnly ? tr("Web pages: crew and spotters") : tr("Web pages: every page");
                if (!join.isEmpty() && c.address == join)
                {
                    n.join = true;
                    n.joinAddress = web->phoneBaseUrl();
                }
            }
    }
    if ((web->isEnabled() || running) && web->network() && web->crewNetworkUnusable())
        m.note = web->crewNetworkSentence();

    auto rank = [](const Network &n) { return !n.here ? 2 : n.dmx() == Nothing ? 1 : 0; };
    std::stable_sort(m.networks.begin(), m.networks.end(),
                     [rank](const Network &a, const Network &b) { return rank(a) < rank(b); });
    return m;
}

QStringList NetworkPicture::inWords(const Model &model)
{
    QStringList out;
    for (const Network &n : model.networks)
    {
        QStringList says { detail(n, model), dmxWords(n) };
        says << dmxMore(n);
        if (!n.web.isEmpty())
            says << n.web;
        if (n.join)
            says << tr("Phones join here");
        for (QString &s : says)
            if (s.endsWith(QLatin1Char('.')))
                s.chop(1);
        out << QStringLiteral("%1, %2: %3.").arg(title(n, model), n.network, says.join(QStringLiteral(". ")));
    }
    if (out.isEmpty())
        out << tr("This computer isn't on a network.");
    if (!model.note.isEmpty())
        out << model.note;
    return out;
}

/*****************************************************************************
 * Drawing it
 *****************************************************************************/

NetworkPicture::NetworkPicture(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("networkPicture"));
    setAccessibleName(tr("The networks this computer is on"));
    QVBoxLayout *all = new QVBoxLayout(this);
    all->setContentsMargins(0, 2, 0, 2);
    all->setSpacing(kGap);
    m_cardLayout = new QVBoxLayout();
    m_cardLayout->setSpacing(kGap);
    all->addLayout(m_cardLayout);
    m_note = new QLabel(this);
    m_note->setObjectName(QStringLiteral("networkPictureNote"));
    m_note->setWordWrap(true);
    AppUtil::setThemedText(m_note, StateColours::text(StateColours::Warn));
    all->addWidget(m_note);
    connect(StateColours::instance(), &StateColours::changed, this, [this]() {
        m_words.clear();
        refresh();
    });
    refresh();
}

void NetworkPicture::refresh()
{
    m_model = read(m_doc);
    const QStringList words = inWords(m_model);
    if (words == m_words)
        return;
    m_words = words;
    setAccessibleDescription(words.join(QLatin1Char('\n')));
    rebuild();
}

int NetworkPicture::computerWidth() const
{
    return fontMetrics().averageCharWidth() * 20;
}

int NetworkPicture::lineWidth() const
{
    return fontMetrics().averageCharWidth() * 9;
}

void NetworkPicture::rebuild()
{
    // The row being used stays the one being used.
    QString focused;
    for (const QWidget *card : std::as_const(m_cards))
        for (const QAbstractButton *row : card->findChildren<QAbstractButton *>())
            if (row->hasFocus())
                focused = row->objectName();
    for (QWidget *card : std::as_const(m_cards))
    {
        m_cardLayout->removeWidget(card);
        // One of its rows may be what was just pressed.
        card->hide();
        card->setParent(nullptr);
        card->deleteLater();
    }
    m_cards.clear();
    m_cardLayout->setContentsMargins(computerWidth() + lineWidth(), 0, 0, 0);

    for (const Network &n : std::as_const(m_model.networks))
    {
        QWidget *card = new QWidget(this);
        card->setObjectName(QStringLiteral("network_%1").arg(n.network));
        QVBoxLayout *rows = new QVBoxLayout(card);
        rows->setContentsMargins(kPad, kPad - 2, kPad, kPad - 2);
        rows->setSpacing(1);

        QHBoxLayout *top = new QHBoxLayout();
        QLabel *name = new QLabel(title(n, m_model), card);
        QFont bold = name->font();
        bold.setBold(true);
        name->setFont(bold);
        name->setTextFormat(Qt::PlainText);
        name->setWordWrap(true);
        top->addWidget(name, 1);
        QLabel *net = new QLabel(n.network, card);
        AppUtil::setThemedText(net);
        top->addWidget(net, 0, Qt::AlignTop);
        rows->addLayout(top);
        QLabel *how = new QLabel(detail(n, m_model), card);
        how->setTextFormat(Qt::PlainText);
        how->setWordWrap(true);
        AppUtil::setThemedText(how);
        rows->addWidget(how);

        const QString network = n.network;
        FactRow *dmx = new FactRow(dmxWords(n), n.dmx(), n.dmx() != Nothing, card);
        dmx->setObjectName(QStringLiteral("networkDmx_%1").arg(network));
        QStringList tip = dmxMore(n);
        tip << (n.off ? tr("This computer sends no DMX on this connection. Click to turn it on.")
                : !m_model.showHasNetworks ? tr("The show has no network set, so DMX goes out on any. Click to set it.")
                : n.shows ? tr("DMX goes out here because the show has this network. Click for the show's networks.")
                          : tr("DMX goes out only on the show's networks. Click to see them, or to add this one."));
        dmx->setToolTip(tip.join(QLatin1Char('\n')));
        connect(dmx, &QAbstractButton::clicked, this, [this, network]() { emit dmxPressed(network); });
        rows->addWidget(dmx);
        if (!n.web.isEmpty())
        {
            FactRow *web = new FactRow(n.join ? tr("%1. Phones join here").arg(n.web) : n.web, Nothing, false, card);
            web->setCode(n.join);
            web->setObjectName(QStringLiteral("networkWeb_%1").arg(network));
            web->setToolTip((n.join ? tr("Every QR code opens %1.").arg(n.joinAddress) + QLatin1Char('\n') : QString())
                            + tr("Click to choose the network phones join."));
            connect(web, &QAbstractButton::clicked, this, [this, network]() { emit webPressed(network); });
            rows->addWidget(web);
        }
        for (QAbstractButton *row : card->findChildren<QAbstractButton *>())
        {
            row->setAccessibleName(QStringLiteral("%1, %2: %3").arg(title(n, m_model), network, row->text()));
            row->setAccessibleDescription(row->toolTip());
        }
        m_cardLayout->addWidget(card);
        card->show();
        m_cards << card;
    }
    for (QWidget *card : std::as_const(m_cards))
        if (QAbstractButton *row = focused.isEmpty() ? nullptr : card->findChild<QAbstractButton *>(focused))
            row->setFocus(Qt::OtherFocusReason);
    const QString note = m_model.networks.isEmpty() ? tr("This computer isn't on a network.") : m_model.note;
    m_note->setText(note);
    m_note->setVisible(!note.isEmpty());
    // The page is on its feet again at once, not a moment later.
    layout()->activate();
    updateGeometry();
    update();
}

void NetworkPicture::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange)
    {
        m_words.clear();
        refresh();
    }
}

void NetworkPicture::paintEvent(QPaintEvent *)
{
    if (m_cards.isEmpty())
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPalette pal = palette();
    const QColor ink = pal.color(QPalette::WindowText);
    const QColor quiet = StateColours::text(StateColours::Muted, pal);
    QColor edge = ink;
    edge.setAlpha(110);

    // This computer, level with the middle of its networks.
    const QFontMetrics fm(font());
    const int left = 1, right = computerWidth();
    const int boxH = 2 * fm.height() + 2 * kPad;
    const int first = m_cards.first()->geometry().center().y(), last = m_cards.last()->geometry().center().y();
    QRect box(left, (first + last - boxH) / 2, right - left, boxH);
    box.moveTop(qMax(1, box.top()));

    // One line a network: across to a rail, along it, then to the card.
    const int cardX = m_cards.first()->x();
    const int rail = right + (cardX - right) * 2 / 5;
    for (State state : { Nothing, NoWay, Held, Sending })     // what goes out over what doesn't
        for (int i = 0; i < m_cards.size(); ++i)
        {
            if (m_model.networks.at(i).dmx() != state)
                continue;
            QPen pen(state == Nothing ? quiet : StateColours::text(stateRole(state), pal), state == Nothing ? 1.4 : 3);
            pen.setCapStyle(Qt::FlatCap);
            pen.setJoinStyle(Qt::RoundJoin);
            if (state == Held)
                pen.setDashPattern({ 3, 2 });
            const int y = m_cards.at(i)->geometry().center().y();
            const int stop = state == NoWay ? cardX - 16 : cardX;
            QPainterPath path(QPointF(right, box.center().y()));
            path.lineTo(rail, box.center().y());
            path.lineTo(rail, y);
            path.lineTo(stop, y);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            p.drawPath(path);
            if (state == NoWay)                 // it stops short, with a cross
            {
                pen.setWidthF(2.2);
                p.setPen(pen);
                const QPointF at(stop + 5, y);
                p.drawLine(at + QPointF(-5, -5), at + QPointF(5, 5));
                p.drawLine(at + QPointF(-5, 5), at + QPointF(5, -5));
            }
        }

    p.setPen(QPen(edge, 1));
    p.setBrush(pal.color(QPalette::Base));
    p.drawRoundedRect(QRectF(box).adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
    const QRect in = box.adjusted(kPad, kPad, -kPad, -kPad);
    const QString host = QSysInfo::machineHostName().section(QLatin1Char('.'), 0, 0);
    QFont bold = font();
    bold.setBold(true);
    p.setFont(bold);
    p.setPen(ink);
    p.drawText(QRect(in.left(), in.top(), in.width(), fm.height()), Qt::AlignLeft | Qt::AlignVCenter,
               QFontMetrics(bold).elidedText(host.isEmpty() ? tr("This computer") : host, Qt::ElideRight, in.width()));
    p.setFont(font());
    p.setPen(quiet);
    p.drawText(QRect(in.left(), in.top() + fm.height(), in.width(), fm.height()), Qt::AlignLeft | Qt::AlignVCenter,
               host.isEmpty() ? QString() : fm.elidedText(tr("This computer"), Qt::ElideRight, in.width()));

    for (int i = 0; i < m_cards.size(); ++i)
    {
        const bool here = m_model.networks.at(i).here;
        QPen pen(edge, 1);
        if (!here)
            pen.setStyle(Qt::DashLine);
        p.setPen(pen);
        p.setBrush(pal.color(here ? QPalette::AlternateBase : QPalette::Window));
        p.drawRoundedRect(QRectF(m_cards.at(i)->geometry()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
    }
}
