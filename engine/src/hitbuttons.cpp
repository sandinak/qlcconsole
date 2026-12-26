/*
  Q Light Controller Plus
  hitbuttons.cpp

  Copyright (C) Branson Matheson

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

#include "hitbuttons.h"
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"
#include "surfacelayout.h"
#include "padnames.h"
#include "doc.h"

namespace
{
const QString kButton = QStringLiteral("Button");
const QString kBoard = QStringLiteral("Board");
const QString kControl = QStringLiteral("Control");
const QString kDoes = QStringLiteral("Does");
const QString kName = QStringLiteral("Name");
const QString kFor = QStringLiteral("For");
const QString kBusking = QStringLiteral("Busking");
const QString kNothing = QStringLiteral("Nothing");
}

HitButtons::HitButtons(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
}

QList<int> HitButtons::jobs()
{
    QList<int> out;
    for (int n = 1; n <= kMost; ++n)
        out << cueHit(n);
    for (int n = 1; n <= kMost; ++n)
        out << showHit(n);
    return out << Nothing;
}

QString HitButtons::shortText(int job)
{
    if (isCueHit(job))
        return QStringLiteral("H%1").arg(job);
    return isShowHit(job) ? tr("Show %1").arg(numberOf(job)) : QString();
}

QString HitButtons::jobText(int job)
{
    if (isCueHit(job))
        return tr("The cue's H%1").arg(job);
    return isShowHit(job) ? tr("Show hit %1").arg(numberOf(job)) : tr("Nothing");
}

const QList<HitButtons::Button> &HitButtons::buttons()
{
    static const QList<Button> all = []() {
        QList<Button> out;
        // RT held: the four face buttons, then the D-pad from the top, clockwise.
        const GamepadRole::Role face[] = { GamepadRole::A, GamepadRole::B, GamepadRole::X, GamepadRole::Y };
        const GamepadRole::Role dpad[] = { GamepadRole::DpadUp, GamepadRole::DpadRight, GamepadRole::DpadDown,
                                           GamepadRole::DpadLeft };
        for (int i = 0; i < 4; ++i)
            out << Button { padBoard(), quint32(face[i]), PadNames::name(face[i], PadNames::Xbox), cueHit(i + 1) };
        for (int i = 0; i < 4; ++i)
            out << Button { padBoard(), quint32(dpad[i]), PadNames::name(dpad[i], PadNames::Xbox), showHit(i + 1) };
        // The boards' own: each type's layout names its hit keys, as it does its GO and STOP (<Role>Hit 3</Role>).
        for (const QString &file : SurfaceLayout::builtInTypes())
        {
            const QScopedPointer<QLCInputProfile> type(QLCInputProfile::loader(file));
            if (type.isNull())
                continue;
            const SurfaceLayout drawn = SurfaceLayout::forProfile(type->name());
            QMap<int, Button> keys;     // H1 on, then the show's
            const QMap<quint32, QLCInputChannel *> channels = type->channels();
            for (auto it = channels.cbegin(); it != channels.cend(); ++it)
            {
                const int does = jobFromRole(it.value()->role());
                if (does == Nothing)
                    continue;
                const QString face = drawn.isValid() ? drawn.faceHeardOn(it.key()) : QString();
                keys.insert(does, Button { type->name(), it.key(), face.isEmpty() ? it.value()->name() : face, does });
            }
            out << keys.values();
        }
        return out;
    }();
    return all;
}

int HitButtons::jobFromRole(const QString &role)
{
    const QString kind = role.section(QLatin1Char(' '), 0, 0);
    const int n = role.section(QLatin1Char(' '), 1).toInt();
    if (n < 1 || n > kMost)
        return Nothing;
    return kind == QLatin1String("Hit") ? cueHit(n) : kind == QLatin1String("ShowHit") ? showHit(n) : int(Nothing);
}

QStringList HitButtons::boards()
{
    QStringList out;
    for (const Button &b : buttons())
        if (!out.contains(b.board))
            out << b.board;
    return out;
}

const HitButtons::Button *HitButtons::find(const QString &board, quint32 control)
{
    for (const Button &b : buttons())
        if (b.control == control && b.board == board)
            return &b;
    return nullptr;
}

int HitButtons::job(const QString &board, quint32 control) const
{
    const Button *b = find(board, control);
    return m_changes.value(qMakePair(board, control), b == nullptr ? int(Nothing) : b->job);
}

QList<quint32> HitButtons::controls(const QString &board) const
{
    QList<quint32> out;
    for (const Button &b : buttons())
        if (b.board == board && job(board, b.control) != Nothing)
            out << b.control;
    for (auto it = m_changes.cbegin(); it != m_changes.cend(); ++it)
        if (it.key().first == board && it.value() != Nothing && !out.contains(it.key().second))
            out << it.key().second;
    return out;
}

const HitButtons::Button *HitButtons::buttonFor(const QString &board, int which) const
{
    if (which == Nothing)
        return nullptr;
    for (const Button &b : buttons())
        if (b.board == board && job(board, b.control) == which)
            return &b;
    return nullptr;
}

void HitButtons::setJob(const QString &board, quint32 control, int does)
{
    Changes changes = m_changes;
    if (does != Nothing)
        for (quint32 other : controls(board))
            if (other != control && job(board, other) == does)
                changes.insert(qMakePair(board, other), Nothing);
    changes.insert(qMakePair(board, control), does);
    setChanges(changes, m_busking);
}

bool HitButtons::isDefault(const QString &board) const
{
    for (auto it = m_changes.cbegin(); it != m_changes.cend(); ++it)
        if (it.key().first == board)
            return false;
    return true;
}

void HitButtons::backToDefault(const QString &board)
{
    Changes changes;
    for (auto it = m_changes.cbegin(); it != m_changes.cend(); ++it)
        if (it.key().first != board)
            changes.insert(it.key(), it.value());
    setChanges(changes, m_busking);
}

void HitButtons::setChanges(const Changes &changes, const QStringList &busking)
{
    // A key set to its own default is no change, nor is no hit on a key that has none out of
    // the box (a board this build doesn't know is kept).
    Changes kept;
    for (auto it = changes.cbegin(); it != changes.cend(); ++it)
    {
        const Button *b = find(it.key().first, it.key().second);
        const bool known = b != nullptr || boards().contains(it.key().first);
        if (!known || it.value() != (b != nullptr ? b->job : int(Nothing)))
            kept.insert(it.key(), it.value());
    }
    QStringList free = busking;
    free.removeAll(padBoard());
    free.removeDuplicates();
    free.sort();
    if (kept == m_changes && free == m_busking)
        return;
    m_changes = kept;
    m_busking = free;
    if (m_doc != nullptr)
        m_doc->setModified();
    emit changed();
}

void HitButtons::setBusking(const QString &board, bool busking)
{
    QStringList boards = m_busking;
    boards.removeAll(board);
    if (busking)
        boards << board;
    setChanges(m_changes, boards);
}

void HitButtons::reset()
{
    if (m_changes.isEmpty() && m_busking.isEmpty())
        return;
    m_changes.clear();
    m_busking.clear();
    emit changed();
}

int HitButtons::jobFromText(const QString &text, bool *ok)
{
    *ok = true;
    if (text == kNothing)
        return Nothing;
    const bool cue = text.startsWith(QLatin1Char('H'));
    const int n = cue ? text.mid(1).toInt(ok) : text.section(QLatin1Char(' '), 1).toInt(ok);
    *ok = *ok && n >= 1 && n <= kMost && (cue || text.startsWith(QLatin1String("Show ")));
    return cue ? cueHit(n) : showHit(n);
}

void HitButtons::saveXML(QXmlStreamWriter *doc) const
{
    if (m_changes.isEmpty() && m_busking.isEmpty())
        return;
    doc->writeStartElement(KXMLQLCHitButtons);
    for (const QString &board : m_busking)
    {
        doc->writeStartElement(kBoard);
        doc->writeAttribute(kName, board);
        doc->writeAttribute(kFor, kBusking);
        doc->writeEndElement();
    }
    for (auto it = m_changes.cbegin(); it != m_changes.cend(); ++it)
    {
        const int n = numberOf(it.value());
        doc->writeStartElement(kButton);
        doc->writeAttribute(kBoard, it.key().first);
        doc->writeAttribute(kControl, QString::number(it.key().second));
        doc->writeAttribute(kDoes, it.value() == Nothing ? kNothing
                                   : isCueHit(it.value()) ? QStringLiteral("H%1").arg(n)
                                                          : QStringLiteral("Show %1").arg(n));
        doc->writeEndElement();
    }
    doc->writeEndElement();
}

void HitButtons::loadXML(QXmlStreamReader &root)
{
    m_changes.clear();
    m_busking.clear();
    while (root.readNextStartElement())
    {
        const QXmlStreamAttributes a = root.attributes();
        if (root.name() == kButton)
        {
            bool okControl = false, okJob = false;
            const quint32 control = a.value(kControl).toUInt(&okControl);
            const int job = jobFromText(a.value(kDoes).toString(), &okJob);
            if (okControl && okJob && !a.value(kBoard).isEmpty())
                m_changes.insert(qMakePair(a.value(kBoard).toString(), control), job);
        }
        else if (root.name() == kBoard && a.value(kFor) == kBusking && !a.value(kName).isEmpty())
        {
            const QString board = a.value(kName).toString();
            if (board != padBoard() && !m_busking.contains(board))
                m_busking << board;
        }
        root.skipCurrentElement();
    }
    m_busking.sort();
    // Loading doesn't modify the show.
    emit changed();
}
