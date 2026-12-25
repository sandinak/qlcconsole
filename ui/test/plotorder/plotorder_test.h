/*
  Q Light Controller Plus - Test Unit
  plotorder_test.cpp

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
#ifndef PLOTORDER_TEST_H
#define PLOTORDER_TEST_H

#include <QObject>
#include <QStringList>

class Doc;
class Monitor;
class QWidget;
class Fixture;
class MonitorProperties;
class MonitorLayersPanel;
class MonitorGraphicsView;
class QTreeWidgetItem;

/** The order in Plot Layers decides what the plot draws on top (his ask
 *  2026-12-23: "the ordering of plot layers .. and then the ordering in the
 *  layer .. all should count"). */
class PlotOrder_Test final : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** Nobody ordered anything: lights over trusses over decks, the higher
     *  deck over the lower, and what hangs on a truss over it. */
    void byKindUntilOrdered();
    /** A layer dragged over another draws over it, and takes the click. */
    void theTopLayerIsOnTop();
    /** Two rows of one group swapped, in a locked layer; one undo step. */
    void rowsInAGroupCount();
    /** Beside a light on another truss it isn't hung on it. */
    void aLineBetweenRowsNeverMounts();
    void mouseDragsInAGroup_data();
    /** The fountain, with a real mouse: a drop on a line goes there and never
     *  into the fixture group beside it. */
    void mouseDragsInAGroup();
    void oneUndoPerGroupChange();
    /** A light under a deck stays under the grid's; one clear of it doesn't. */
    /** plotThings() has each kind's own height as its item sets it, on the
     *  plan and in Front: ordering puts it back to that. */
    void everyKindKeepsItsOwnHeight();
    void onlyWhatIsCoveredGoesUnder();
    void frontAndSideKeepTheirOwn();
    /** A show from before: looks the same until its list is ordered, then
     *  draws by it with its layers in the order they were left; one undo. */
    void anOlderShowLooksTheSameUntilOrdered();
    void theOrderIsSaved();
    /** A new light among ordered things goes over the decks, a new layer on top. */
    void whatIsAddedLater();
    /** Pictures, before and after (QLC_SHOT_DIR). */
    void pictures();

private:
    Fixture *light(const QString &name, double x, double y, quint32 layer);
    void put(quint32 fid, double xMm, double yMm);
    quint32 deck(const QString &name, double x, double y, double w, double d, double h, quint32 layer);
    QTreeWidgetItem *row(const QString &name) const;
    /** As a drag of @p name's row to the line above or below @p beside. */
    void drag(const QString &name, const QString &beside, bool below);
    /** The mouse itself, press to release: @p part 0 above the row, 1 on it, 2 below. */
    void mouseDrag(const QString &name, const QString &onto, int part);
    QStringList rowsIn(const QString &group) const;
    void settle();
    double z(const QString &name) const;
    QString onTopAt(double x, double y) const;

    Doc *m_doc = nullptr;
    MonitorProperties *m_props = nullptr;
    QWidget *m_host = nullptr;
    Monitor *m_mon = nullptr;
    MonitorGraphicsView *m_view = nullptr;
    MonitorLayersPanel *m_panel = nullptr;
};

#endif
