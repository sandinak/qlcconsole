/*
  Q Light Controller Plus
  stagepoints.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <algorithm>
#include <QCoreApplication>
#include <QRectF>
#include <QVector2D>

#include "stagepoints.h"
#include "monitorproperties.h"
#include "stageplatform.h"
#include "stagetarget.h"
#include "blocking.h"

namespace
{
QString tr(const char *text)
{
    return QCoreApplication::translate("StagePoints", text);
}

float across(const QVector3D &a, const QVector3D &b)
{
    return (a - b).toVector2D().length();
}
}

bool StagePoints::canBeMark(const StageTarget *t)
{
    return t != nullptr && t->kind() != StageTarget::Kind::Person && !t->isLine()
           && !StageTarget::isHandPropKind(t->kind()) && !t->name().trimmed().isEmpty();
}

QList<StagePoints::Point> StagePoints::all(const MonitorProperties *mp, quint32 except)
{
    QList<Point> out;
    if (mp == nullptr)
        return out;
    // A mark is where it is put down, whichever cue is shown.
    BlockingScope home(0);
    for (const StageTarget *t : mp->stageTargets())
        if (t->id() != except && canBeMark(t))
            out << Point{ t->name().trimmed(), QString(), mp->targetPosition(t, 0), t->id() };
    std::sort(out.begin(), out.end(), [](const Point &a, const Point &b) {
        const int c = a.name.compare(b.name, Qt::CaseInsensitive);
        return c != 0 ? c < 0 : a.mark < b.mark;
    });
    const int marks = int(out.size());

    // The deck, with the apron in front of it; the grid on a bare floor.
    QRectF stage(0.0, 0.0, double(mp->gridSize().x() * mp->gridUnitMetres()), double(mp->downstageEdgeY()));
    if (const StagePlatform *deck = mp->mainDeck())
        stage = QRectF(double(deck->originX()), double(deck->originY()), double(deck->width()),
                       double(mp->downstageEdgeY() - deck->originY()));
    if (stage.width() <= 0.0 || stage.height() <= 0.0)
        return out;
    static const char *const names[3][3] = { { "USR", "USC", "USL" }, { "SR", "C", "SL" }, { "DSR", "DSC", "DSL" } };
    const QString what[3][3] = {
        { tr("Upstage Right"), tr("Upstage Centre"), tr("Upstage Left") },
        { tr("Stage Right"), tr("Centre Stage"), tr("Stage Left") },
        { tr("Downstage Right"), tr("Downstage Centre"), tr("Downstage Left") } };
    // Each the middle of its ninth; the centre ones on the centre line.
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col)
        {
            const QString name = QString::fromLatin1(names[row][col]);
            if (std::any_of(out.cbegin(), out.cbegin() + marks, [&name](const Point &p) {
                    return p.name.compare(name, Qt::CaseInsensitive) == 0; }))
                continue;
            const float x = float(double(mp->stageCentre().x()) + (col - 1) * stage.width() / 3.0);
            const float y = float(stage.top() + (2 * row + 1) * stage.height() / 6.0);
            out << Point{ name, what[row][col], QVector3D(x, y, mp->platformHeightAt(x, y)), 0xFFFFFFFF };
        }
    return out;
}

StagePoints::Point StagePoints::at(const MonitorProperties *mp, const QVector3D &pos, quint32 except)
{
    Point best;
    float least = reach();
    for (const Point &p : all(mp, except))
    {
        const float d = across(p.pos, pos);
        // As near as a mark, an area is that mark's place.
        if (d < least || (d == least && best.name.isEmpty()))
        {
            least = d;
            best = p;
        }
    }
    return best;
}

QString StagePoints::placeText(const MonitorProperties *mp, const QVector3D &pos, quint32 except)
{
    const Point p = at(mp, pos, except);
    return p.name.isEmpty() ? mp->stagePositionText(pos) : p.name;
}

StagePoints::Moves StagePoints::movesTo(const MonitorProperties *mp, quint32 mark)
{
    Moves out;
    if (mp == nullptr || !canBeMark(mp->stageTarget(mark)))
        return out;
    for (const StageTarget *t : mp->stageTargets())
        if (t->id() != mark)
            for (quint32 set : t->blockedSets())
            {
                if (set == 0 || !t->blocked(set).hasOffset || !t->isMovedIn(set))
                    continue;
                BlockingScope recorded(set);
                if (at(mp, mp->targetPosition(t, set), t->id()).mark == mark)
                    out << qMakePair(t->id(), set);
            }
    return out;
}

void StagePoints::carry(MonitorProperties *mp, const Moves &moves, const QVector3D &by)
{
    for (const QPair<quint32, quint32> &m : moves)
        if (StageTarget *t = mp->stageTarget(m.first))
        {
            StageTarget::Blocked b = t->blocked(m.second);
            b.offset += by;
            t->setBlocked(m.second, b);
        }
}
