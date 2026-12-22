/*
  Q Light Controller Plus
  loadbreakdown.h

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

#ifndef LOADBREAKDOWN_H
#define LOADBREAKDOWN_H

#include <QFrame>
#include <QList>
#include <QPointer>

#include "mastertimer.h"
#include "qlcui_export.h"

class Doc;
class QLabel;
class QTimer;
class QVBoxLayout;

/** The footer's Load chip, clicked: the heaviest running functions, each
 *  with what its write() costs per engine tick and its share, a click on
 *  one jumping to it. A popup: it closes on a click away.
 *
 *  The engine measures only while this is shown (MasterTimer::
 *  setFunctionCostProbe()); the numbers are a snapshot the engine's timer
 *  thread filled, read here twice a second. */
class QLC_UI_EXPORT LoadBreakdown final : public QFrame
{
    Q_OBJECT

public:
    static constexpr int kRows = 8;

    explicit LoadBreakdown(Doc *doc, QWidget *parent = nullptr);
    ~LoadBreakdown() override;

    /** Read the engine's window and redraw (the timer does it; a test too) */
    void refresh();

    /** Stand over @a chip, right edges together, on its screen: kept there
     *  as the list grows and shrinks (it used to grow from where it was
     *  first put, with "Measuring…" in it, down and right off the screen) */
    void setAnchor(QWidget *chip);

    /** The widest a function's name is shown, in pixels: longer ones end
     *  in "…", whole in the row's tooltip */
    int nameWidth() const;

signals:
    /** A row was clicked: show this function */
    void jumpTo(quint32 functionId);
    /** Hidden (a row, a click away, Escape) */
    void closed();

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    /** Over the anchor again, after a change of size */
    void place();
    QString rowText(quint32 id, double msPerTick, double share) const;

    Doc *m_doc;
    QPointer<QWidget> m_anchor;
    QTimer *m_timer = nullptr;
    QLabel *m_head = nullptr;
    QVBoxLayout *m_rows = nullptr;
};

#endif
