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

#include <QFontMetrics>
#include <QHelpEvent>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>

#include <algorithm>

#include "networkpicture.h"
#include "inputoutputmap.h"
#include "networkroute.h"
#include "networktopology.h"
#include "outputpatch.h"
#include "phonewifi.h"
#include "qlcioplugin.h"
#include "rignetwork.h"
#include "showwebaccess.h"
#include "statecolours.h"
#include "universe.h"
#include "doc.h"

namespace
{
const qreal kPad = 9;       //!< inside a box
const qreal kGap = 10;      //!< between boxes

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

/** A broadcast address is every node there, not a device */
bool isBroadcast(const QString &ip, const QString &network)
{
    const QHostAddress a(ip);
    if (a == QHostAddress(QHostAddress::Broadcast))
        return true;
    const QPair<QHostAddress, int> net = QHostAddress::parseSubnet(network);
    if (net.second < 1 || net.second > 30)
        return false;
    const quint32 host = 0xffffffffu >> net.second;
    return (net.first.toIPv4Address() | host) == a.toIPv4Address();
}

/** What a plugin is called on the picture */
QString pluginWords(const QString &plugin)
{
    if (plugin == QLatin1String("ArtNet"))
        return QStringLiteral("Art-Net");
    if (plugin == QLatin1String("E1.31"))
        return QStringLiteral("sACN");
    return plugin;
}
}

/*****************************************************************************
 * The model
 *****************************************************************************/

NetworkPicture::NetworkPicture(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("networkPicture"));
    setAccessibleName(tr("What goes where"));
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setSizePolicy(policy);
    connect(StateColours::instance(), &StateColours::changed, this, QOverload<>::of(&QWidget::update));
    refresh();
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

    // This computer's connections, each with an address of its own.
    for (const NetworkRoute::LocalAddress &a : NetworkRoute::localAddresses())
    {
        if (a.ip.isLoopback() || a.tunnel || a.ip.protocol() != QAbstractSocket::IPv4Protocol)
            continue;
        Card c;
        c.address = a.ip.toString();
        c.title = connectionName(a.iface, c.address);
        c.network = NetworkRoute::networkOf(a.ip, a.prefix);
        if (showNets.isEmpty())
            c.whose = tr("The show has no network set");
        else if (RigNetwork::contains(showNets, a.ip))
            c.whose = tr("The show's network");
        else
            c.whose = tr("Another network, not the show's");
        c.wifi = PhoneWifi::on(c.network).name;
        if (!c.wifi.isEmpty())
            c.whose = QStringLiteral("%1, %2").arg(c.wifi, showNets.isEmpty() ? tr("the show has no network set")
                                                   : RigNetwork::contains(showNets, a.ip) ? tr("the show's network")
                                                                                          : tr("not the show's"));
        m.cards << c;
    }
    auto cardAt = [&m](const QString &ip) {
        const QHostAddress a(ip);
        for (int i = 0; i < m.cards.size(); ++i)
            if (!a.isNull() && QHostAddress(m.cards.at(i).address) == a)
                return i;
        return -1;
    };
    auto cardOn = [&m](const QString &network) {
        for (int i = 0; i < m.cards.size(); ++i)
            if (!network.isEmpty() && m.cards.at(i).here && m.cards.at(i).network == network)
                return i;
        return -1;
    };
    auto cardNamed = [&m](const QString &title, const QString &detail, bool here) {
        for (int i = 0; i < m.cards.size(); ++i)
            if (m.cards.at(i).title == title && m.cards.at(i).whose == detail)
                return i;
        Card c;
        c.title = title;
        c.whose = detail;
        c.here = here;
        m.cards << c;
        return int(m.cards.size()) - 1;
    };

    // The universes, those that go the same way together.
    const NetworkTopology *nodes = doc->networkTopology();
    QHash<QString, int> flowOf;
    QHash<int, QList<int> > numbers;
    for (quint32 u = 0; u < ioMap->universesCount(); ++u)
        for (int o = 0; o < ioMap->outputPatchesCount(u); ++o)
        {
            OutputPatch *op = ioMap->outputPatch(u, o);
            if (op == nullptr || op->plugin() == nullptr)
                continue;
            const bool pending = op->isPending();
            const QString line = pending ? op->pendingUid() : op->outputName();
            const QStringList targets = targetsOf(op->getPluginParameters());
            const bool byAddress = NetworkRoute::isAddressIdentity(line);
            Flow f;
            f.how = pluginWords(op->pluginName());
            f.state = op->isHeld() ? Held : pending ? NoWay : Sending;
            f.why = op->isHeld() ? op->heldReason() : op->reconnectHeld();
            QString network;        // where it goes, for "every node on"

            if (byAddress && QHostAddress(line).isLoopback())
                f.card = cardNamed(tr("Inside this computer"), QString(), true);
            else if (byAddress || (!targets.isEmpty() && !QHostAddress(targets.first()).isLoopback()))
            {
                if (byAddress)
                {
                    f.card = cardAt(line);
                    if (f.card < 0)
                        f.card = cardOn(op->pendingNetwork());
                }
                else        // aimed at a device: whichever way the system would send
                {
                    const QHostAddress from = NetworkRoute::sourceFor(QHostAddress(targets.first()));
                    f.card = from.isNull() ? -1 : cardAt(from.toString());
                }
                if (f.card < 0)
                {
                    const QString wants = !op->pendingNetwork().isEmpty() ? op->pendingNetwork()
                                          : byAddress ? line : targets.first();
                    f.card = cardNamed(tr("Not connected"), tr("%1 isn't here").arg(wants), false);
                    // Whatever else would hold it: there is nowhere to send it.
                    f.state = NoWay;
                    f.why = tr("Nothing on this computer is on %1. Is its cable in?").arg(wants);
                }
                network = m.cards.at(f.card).network;
            }
            else if (!targets.isEmpty())
                f.card = cardNamed(tr("Inside this computer"), QString(), true);
            else
            {
                f.card = cardNamed(tr("USB and other hardware"), QString(), true);
                if (f.state == NoWay && f.why.isEmpty())
                    f.why = tr("%1 isn't plugged in.").arg(op->deviceText());
            }

            // What it reaches.
            int node = -1, port = -1;
            nodes->portForUniverse(u, node, port);
            const QString target = targets.isEmpty() ? QString() : targets.first();
            const bool everyone = target.isEmpty() || isBroadcast(target, network);
            if (node >= 0 && !nodes->nodes().at(node).name.isEmpty())
            {
                f.to = nodes->nodes().at(node).name;
                f.toHow = !everyone ? target : nodes->nodes().at(node).ipHint;
            }
            else if (network.isEmpty() && !byAddress && targets.isEmpty())
                f.to = op->deviceText();
            else if (everyone)
            {
                f.to = tr("%1 nodes").arg(f.how);
                f.toHow = network.isEmpty() ? QString() : tr("Any on %1").arg(network);
            }
            else
            {
                f.to = f.how == QLatin1String("WLED") ? tr("WLED") : tr("%1 node").arg(f.how);
                f.toHow = targets.join(tr(", "));
            }

            const QString key = QStringList({ f.how, f.to, f.toHow, QString::number(f.card),
                                              QString::number(f.state) }).join(QLatin1Char('\n'));
            int at = flowOf.value(key, -1);
            if (at < 0)
            {
                at = int(m.flows.size());
                flowOf.insert(key, at);
                m.flows << f;
            }
            numbers[at] << int(u) + 1;
            Card &c = m.cards[m.flows.at(at).card];
            // Sending beats held beats nothing: one line of many still goes out.
            if (c.dmx == Nothing || f.state == Sending || (f.state == Held && c.dmx == NoWay))
                c.dmx = f.state;
        }
    for (int i = 0; i < m.flows.size(); ++i)
        m.flows[i].title = universesText(numbers.value(i));

    // The web pages: which connections serve them, and to whom.
    const bool running = web->state() == ShowWebAccess::Running || web->state() == ShowWebAccess::CommandLine;
    if (web->isEnabled() || running)
    {
        m.web = tr("Web pages");
        const QString bind = web->bindHost();
        const QString also = web->crewListenHost();
        const QPair<QHostAddress, int> phoneOnly = web->phoneOnlyNetwork().isEmpty()
            ? qMakePair(QHostAddress(), -1) : QHostAddress::parseSubnet(web->phoneOnlyNetwork());
        const bool everywhere = bind == QLatin1String("0.0.0.0");
        if (web->state() == ShowWebAccess::Failed)
            m.webHow = tr("Port %1: could not start").arg(web->port());
        else if (bind == QLatin1String("127.0.0.1"))
            m.webHow = tr("Port %1, this computer only").arg(web->port());
        else if (bind.isEmpty())
            m.webHow = tr("Port %1: no network to open on").arg(web->port());
        else
            m.webHow = tr("Port %1").arg(web->port());
        const bool served = web->state() != ShowWebAccess::Failed;
        const QString join = served && web->network() ? web->qrHost() : QString();
        for (Card &c : m.cards)
        {
            if (!served || !c.here || c.address.isEmpty()
                || !(everywhere || c.address == bind || c.address == also))
                continue;
            const bool phonesOnly = phoneOnly.second >= 0 && QHostAddress(c.address).isInSubnet(phoneOnly);
            c.web = phonesOnly ? tr("Web pages: crew and spotters") : tr("Web pages: every page");
            c.phones = phonesOnly ? tr("Crew and spotters") : tr("Phones and tablets");
            c.join = !join.isEmpty() && c.address == join;
        }
        if (web->network() && web->crewNetworkUnusable())
            m.note = web->crewNetworkSentence();
    }

    // Those in use first, then the rest as the computer lists them; a missing one last.
    QList<int> order;
    for (int i = 0; i < m.cards.size(); ++i)
        order << i;
    auto rank = [&m](int i) {
        const Card &c = m.cards.at(i);
        return !c.here ? 3 : c.dmx == Nothing ? 2 : c.address.isEmpty() ? 1 : 0;
    };
    std::stable_sort(order.begin(), order.end(), [rank](int a, int b) { return rank(a) < rank(b); });
    QList<Card> sorted;
    QHash<int, int> now;
    for (int i : std::as_const(order))
    {
        now.insert(i, int(sorted.size()));
        sorted << m.cards.at(i);
    }
    m.cards = sorted;
    for (Flow &f : m.flows)
        f.card = now.value(f.card);
    for (Card &c : m.cards)
    {
        QStringList tip { c.title };
        if (!c.address.isEmpty())
            tip << tr("%1 on %2").arg(c.address, c.network);
        if (!c.whose.isEmpty())
            tip << c.whose;
        if (c.join)
            tip << tr("Phones join this network: every QR code opens %1.").arg(web->phoneBaseUrl());
        c.tip = tip.join(QLatin1Char('\n'));
    }
    return m;
}

static QString stateWords(NetworkPicture::State state)
{
    switch (state)
    {
    case NetworkPicture::Sending: return NetworkPicture::tr("sending");
    case NetworkPicture::Held: return NetworkPicture::tr("held");
    case NetworkPicture::NoWay: return NetworkPicture::tr("no way out");
    case NetworkPicture::Nothing: break;
    }
    return NetworkPicture::tr("nothing sent here");
}

static StateColours::Role stateRole(NetworkPicture::State state)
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

QStringList NetworkPicture::inWords(const Model &model)
{
    QStringList out;
    for (const Flow &f : model.flows)
    {
        const Card &c = model.cards.at(f.card);
        QString line = tr("%1 (%2) to %3 through %4: %5.")
                           .arg(f.title, f.how, f.to, c.title, stateWords(f.state));
        if (!f.why.isEmpty())
            line += QLatin1Char(' ') + f.why;
        out << line;
    }
    for (const Card &c : model.cards)
    {
        QStringList says;
        if (!c.whose.isEmpty())
            says << c.whose;
        if (c.dmx == Nothing)
            says << tr("No DMX is sent here");
        if (!c.web.isEmpty())
            says << c.web;
        if (c.join)
            says << tr("Phones join here");
        out << (c.address.isEmpty() ? c.title : QStringLiteral("%1, %2").arg(c.title, c.address))
                   + QStringLiteral(": ") + says.join(QStringLiteral(". ")) + QLatin1Char('.');
    }
    if (!model.web.isEmpty())
        out << QStringLiteral("%1: %2.").arg(model.web, model.webHow);
    if (!model.note.isEmpty())
        out << model.note;
    return out;
}

void NetworkPicture::refresh()
{
    m_model = read(m_doc);
    const QStringList words = inWords(m_model);
    if (words == m_words && m_placed.height > 0)
        return;
    m_words = words;
    setAccessibleDescription(words.join(QLatin1Char('\n')));
    relayout();
}

/*****************************************************************************
 * Drawing it
 *****************************************************************************/

NetworkPicture::Placed NetworkPicture::place(qreal width) const
{
    Placed p;
    const qreal line = QFontMetricsF(font()).height();
    const qreal boxH = 2 * line + 2 * kPad;
    const qreal gutter = qMax<qreal>(28, width * 0.09);
    const qreal leftW = (width - 2 * gutter) * 0.30, midW = (width - 2 * gutter) * 0.38;
    const qreal rightW = width - 2 * gutter - leftW - midW;
    const qreal midX = leftW + gutter, rightX = midX + midW + gutter;

    // The address beside the name while they fit, else on a line of its own.
    QFont bold = font();
    bold.setBold(true);
    const QFontMetricsF fm(font()), bfm(bold);
    for (const Card &c : m_model.cards)
        if (bfm.horizontalAdvance(c.title) + fm.horizontalAdvance(c.address) + 14 > midW - 2 * kPad)
            p.addressBelow = true;

    p.left.resize(m_model.flows.size());
    p.right.resize(m_model.flows.size());
    qreal y = 1, leftBottom = 0;
    for (int i = 0; i < m_model.cards.size(); ++i)
    {
        const Card &c = m_model.cards.at(i);
        const qreal top = y;
        qreal rows = top;
        for (int k = 0; k < m_model.flows.size(); ++k)
        {
            const Flow &f = m_model.flows.at(k);
            if (f.card != i)
                continue;
            const QString state = stateWords(f.state);
            const QString tip = QStringLiteral("%1, %2: %3").arg(f.title, f.how, state)
                                + (f.why.isEmpty() ? QString() : QLatin1Char('\n') + f.why);
            p.left[k] = Box{ QRectF(0, rows, leftW, boxH), f.title, f.how, tip };
            p.right[k] = Box{ QRectF(rightX, rows, rightW, boxH), f.to, f.toHow,
                              f.toHow.isEmpty() ? f.to : f.to + QLatin1Char('\n') + f.toHow };
            rows += boxH + kGap;
            leftBottom = rows;
        }
        // Its own words: name, whose network, DMX; the web pages at the foot.
        qreal text = 2 * kPad + 2 * line + (c.whose.isEmpty() ? 0 : line)
                     + (p.addressBelow && !c.address.isEmpty() ? line : 0);
        const qreal foot = c.web.isEmpty() ? 0 : 2 * line + 4;
        text += foot;
        Box phones;
        if (!c.phones.isEmpty())
        {
            phones = Box{ QRectF(rightX, 0, rightW, boxH), c.phones,
                          c.join ? tr("Join %1").arg(c.wifi.isEmpty() ? c.network : c.wifi) : c.network, c.web };
            rows += boxH + kGap;
        }
        const qreal h = qMax(text, rows - top - kGap);
        p.cards << QRectF(midX, top, midW, h);
        if (!c.phones.isEmpty())
            phones.rect.moveTop(top + h - boxH);
        p.phones << phones;
        p.webLine << (c.web.isEmpty() ? 0 : top + h - boxH / 2);     // level with its phones
        y = top + h + 1.6 * kGap;
    }
    if (!m_model.web.isEmpty())
    {
        p.web = Box{ QRectF(0, qMax(leftBottom, m_model.flows.isEmpty() ? 1 : leftBottom), leftW, boxH),
                     m_model.web, m_model.webHow, QStringLiteral("%1\n%2").arg(m_model.web, m_model.webHow) };
        y = qMax(y, p.web.rect.bottom() + 1.6 * kGap);
    }
    p.legend = QRectF(0, y, width, line);
    y += line + 4;
    if (!m_model.note.isEmpty())
    {
        const QRectF r = QFontMetricsF(font()).boundingRect(QRectF(0, 0, width, 10000), Qt::TextWordWrap,
                                                            m_model.note);
        p.note = QRectF(0, y, width, r.height() + 2);
        y += r.height() + 6;
    }
    p.height = y;
    return p;
}

void NetworkPicture::relayout()
{
    const qreal was = m_placed.height;
    m_placed = place(qMax(width(), minimumSizeHint().width()));
    if (!qFuzzyCompare(1 + was, 1 + m_placed.height))
    {
        setFixedHeight(qCeil(m_placed.height));
        updateGeometry();
    }
    update();
}

QSize NetworkPicture::sizeHint() const
{
    return QSize(qMax(640, minimumSizeHint().width()), qCeil(m_placed.height));
}

QSize NetworkPicture::minimumSizeHint() const
{
    return QSize(fontMetrics().averageCharWidth() * 64, qCeil(m_placed.height));
}

void NetworkPicture::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (event->size().width() != event->oldSize().width())
        relayout();
}

void NetworkPicture::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange)
        relayout();
}

void NetworkPicture::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPalette pal = palette();
    const QColor ink = pal.color(QPalette::WindowText);
    const QColor quiet = StateColours::text(StateColours::Muted, pal);
    QColor edge = ink;
    edge.setAlpha(110);
    const QFontMetricsF fm(font());
    const qreal line = fm.height();
    QFont bold = font();
    bold.setBold(true);

    auto words = [&p](const QRectF &r, const QFont &f, const QColor &c, const QString &s, int flags = Qt::AlignLeft) {
        p.setFont(f);
        p.setPen(c);
        p.drawText(r, flags | Qt::AlignVCenter | Qt::TextSingleLine,
                   QFontMetricsF(f).elidedText(s, Qt::ElideRight, r.width()));
    };
    auto dmxPen = [&pal](State state) {
        QPen pen(StateColours::text(stateRole(state), pal), 3);
        pen.setCapStyle(Qt::FlatCap);
        if (state == Held)
            pen.setDashPattern({ 3, 2 });
        return pen;
    };
    auto cross = [&p, &dmxPen](const QPointF &at) {
        QPen pen = dmxPen(NoWay);
        pen.setWidthF(2.2);
        p.setPen(pen);
        p.drawLine(at + QPointF(-5, -5), at + QPointF(5, 5));
        p.drawLine(at + QPointF(-5, 5), at + QPointF(5, -5));
    };

    // The web pages' lines first, under the DMX.
    QPen webPen(quiet, 1.4);
    for (int i = 0; i < m_placed.cards.size() && !m_model.web.isEmpty(); ++i)
    {
        if (m_model.cards.at(i).web.isEmpty())
            continue;
        const QRectF &card = m_placed.cards.at(i);
        const QPointF from(m_placed.web.rect.right(), m_placed.web.rect.center().y());
        const QPointF to(card.left(), m_placed.webLine.at(i));
        const qreal bend = (to.x() - from.x()) / 2;
        QPainterPath path(from);
        path.cubicTo(from + QPointF(bend, 0), to - QPointF(bend, 0), to);
        const QRectF &phones = m_placed.phones.at(i).rect;
        const QPointF out(card.right(), to.y()), in(phones.left(), phones.center().y());
        path.moveTo(out);
        path.cubicTo(out + QPointF((in.x() - out.x()) / 2, 0), in - QPointF((in.x() - out.x()) / 2, 0), in);
        p.setPen(webPen);
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
    }
    for (int k = 0; k < m_model.flows.size(); ++k)
    {
        const Flow &f = m_model.flows.at(k);
        const QRectF &l = m_placed.left.at(k).rect, &r = m_placed.right.at(k).rect;
        const QRectF &card = m_placed.cards.at(f.card);
        const qreal y = l.center().y();
        p.setPen(dmxPen(f.state));
        if (f.state == NoWay)       // it stops short, with a cross
        {
            const qreal x = (l.right() + card.left()) / 2;
            p.drawLine(QPointF(l.right(), y), QPointF(x - 7, y));
            cross(QPointF(x, y));
            continue;
        }
        p.drawLine(QPointF(l.right(), y), QPointF(card.left(), y));
        p.drawLine(QPointF(card.right(), y), QPointF(r.left(), y));
    }

    auto box = [&](const Box &b) {
        p.setPen(QPen(edge, 1));
        p.setBrush(pal.color(QPalette::Base));
        p.drawRoundedRect(b.rect.adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
        const QRectF in = b.rect.adjusted(kPad, kPad, -kPad, -kPad);
        if (b.detail.isEmpty())
        {
            words(in, bold, ink, b.title);
            return;
        }
        words(QRectF(in.left(), in.top(), in.width(), line), bold, ink, b.title);
        words(QRectF(in.left(), in.top() + line, in.width(), line), font(), quiet, b.detail);
    };
    for (const Box &b : m_placed.left)
        box(b);
    for (const Box &b : m_placed.right)
        box(b);
    for (const Box &b : m_placed.phones)
        if (!b.rect.isEmpty())
            box(b);
    if (!m_model.web.isEmpty())
        box(m_placed.web);

    for (int i = 0; i < m_placed.cards.size(); ++i)
    {
        const Card &c = m_model.cards.at(i);
        const QRectF &r = m_placed.cards.at(i);
        QPen pen(edge, 1);
        if (!c.here)
            pen.setStyle(Qt::DashLine);
        p.setPen(pen);
        p.setBrush(pal.color(c.here ? QPalette::AlternateBase : QPalette::Window));
        p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
        const QRectF in = r.adjusted(kPad, kPad, -kPad, -kPad);
        const bool below = m_placed.addressBelow;
        const qreal ipW = c.address.isEmpty() || below ? 0 : fm.horizontalAdvance(c.address) + 4;
        words(QRectF(in.left(), in.top(), in.width() - ipW - 6, line), bold, ink, c.title);
        if (ipW > 0)
            words(QRectF(in.right() - ipW, in.top(), ipW, line), font(), quiet, c.address, Qt::AlignRight);
        qreal y = in.top() + line;
        if (below && !c.address.isEmpty())
        {
            words(QRectF(in.left(), y, in.width(), line), font(), quiet, c.address);
            y += line;
        }
        if (!c.whose.isEmpty())
        {
            // Too long for the line: the Wi-Fi's name gives way, not whose it is.
            QString whose = c.whose;
            if (!c.wifi.isEmpty() && fm.horizontalAdvance(whose) > in.width())
            {
                const QString rest = whose.mid(c.wifi.size());
                whose = fm.elidedText(c.wifi, Qt::ElideMiddle, in.width() - fm.horizontalAdvance(rest)) + rest;
            }
            words(QRectF(in.left(), y, in.width(), line), font(), quiet, whose);
            y += line;
        }
        words(QRectF(in.left(), y, in.width(), line), c.dmx == Nothing ? font() : bold,
              StateColours::text(stateRole(c.dmx), pal), tr("DMX: %1").arg(stateWords(c.dmx)));
        if (!c.web.isEmpty())
        {
            const qreal wy = m_placed.webLine.at(i) - (c.join ? line : line / 2);
            words(QRectF(in.left(), wy, in.width(), line), font(), ink, c.web);
            if (c.join)
            {
                // The three corners of a QR code, then the words.
                const qreal s = qRound(line * 0.72), x = in.left(), top = wy + line + (line - s) / 2;
                p.setPen(Qt::NoPen);
                p.setBrush(ink);
                const qreal k = s * 0.4, d = s - k;
                for (const QPointF &at : { QPointF(0, 0), QPointF(d, 0), QPointF(0, d) })
                {
                    QPainterPath ring;
                    ring.addRect(QRectF(x + at.x(), top + at.y(), k, k));
                    ring.addRect(QRectF(x + at.x() + k / 3.4, top + at.y() + k / 3.4, k - 2 * k / 3.4, k - 2 * k / 3.4));
                    p.drawPath(ring);
                }
                p.drawRect(QRectF(x + d, top + d, k / 2, k / 2));
                p.drawRect(QRectF(x + d + k / 2, top + d + k / 2, k / 2, k / 2));
                words(QRectF(in.left() + s + 6, wy + line, in.width() - s - 6, line), bold, ink,
                      tr("Phones join here"));
            }
        }
    }

    // What the lines mean: only the ones that are drawn.
    qreal x = 0;
    const qreal ly = m_placed.legend.center().y();
    auto legend = [&](const QPen &pen, const QString &text, bool crossed) {
        p.setPen(pen);
        p.drawLine(QPointF(x, ly), QPointF(x + 22, ly));
        if (crossed)
            cross(QPointF(x + 22, ly));
        x += crossed ? 34 : 28;
        words(QRectF(x, m_placed.legend.top(), m_placed.legend.right() - x, line), font(), quiet, text);
        x += fm.horizontalAdvance(text) + 18;
    };
    for (State s : { Sending, Held, NoWay })
        if (std::any_of(m_model.flows.cbegin(), m_model.flows.cend(), [s](const Flow &f) { return f.state == s; }))
            legend(dmxPen(s), tr("DMX, %1").arg(stateWords(s)), s == NoWay);
    if (!m_model.web.isEmpty())
        legend(webPen, tr("Web pages"), false);
    if (!m_model.note.isEmpty())
    {
        p.setFont(font());
        p.setPen(StateColours::text(StateColours::Warn, pal));
        p.drawText(m_placed.note, Qt::TextWordWrap, m_model.note);
    }
}

bool NetworkPicture::event(QEvent *event)
{
    if (event->type() != QEvent::ToolTip)
        return QWidget::event(event);
    const QHelpEvent *help = static_cast<QHelpEvent *>(event);
    const QPointF at = help->pos();
    QString tip;
    for (const QList<Box> *list : { &m_placed.left, &m_placed.right, &m_placed.phones })
        for (const Box &b : *list)
            if (b.rect.contains(at))
                tip = b.tip;
    if (!m_model.web.isEmpty() && m_placed.web.rect.contains(at))
        tip = m_placed.web.tip;
    for (int i = 0; i < m_placed.cards.size(); ++i)
        if (m_placed.cards.at(i).contains(at))
            tip = m_model.cards.at(i).tip;
    // On a line: the whole of it, why included.
    for (int k = 0; k < m_model.flows.size() && tip.isEmpty(); ++k)
        if (qAbs(at.y() - m_placed.left.at(k).rect.center().y()) < 8)
            tip = m_placed.left.at(k).tip;
    if (tip.isEmpty())
        QToolTip::hideText();
    else
        QToolTip::showText(help->globalPos(), tip, this);
    return true;
}
