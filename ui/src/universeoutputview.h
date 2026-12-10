/*
  Q Light Controller Plus
  universeoutputview.h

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

#ifndef UNIVERSEOUTPUTVIEW_H
#define UNIVERSEOUTPUTVIEW_H

#include <QByteArray>
#include <QColor>
#include <QVector>
#include <QString>
#include <QRect>
#include <QWidget>

class QLabel;
class QTimer;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * What one universe is sending, live ("it would be nice to see what's being
 * sent out on a U if selected"): its 512 channels as a grid, each with its
 * value, coloured by the kind of channel (red, green, blue ... a dimmer, pan
 * and tilt arrows) and brighter the higher the value, with a legend under
 * it. A fixture's channels are grouped: an outline round each contiguous run
 * (an open-ended bracket where it wraps to the next row), neighbours tinted
 * alternately, its name at the start of the run when it fits, an overlap in
 * red, and the whole run lit while the pointer is on any channel of it. Values are what goes out -- after the grand master -- as
 * the universe writes them; a hover says whose channel it is and what.
 */
class UniverseOutputView final : public QWidget
{
    Q_OBJECT

public:
    explicit UniverseOutputView(Doc *doc, QWidget *parent = nullptr);

    /** What a channel is, for the colour of its block: an emitter colour, a
     *  dimmer, pan, tilt, or one of the other groups (read from the
     *  definition's group and colour as the Simple Desk reads them). */
    enum Kind { Plain = 0, Red, Green, Blue, Amber, White, UV, Cyan, Magenta, Yellow, Lime, Indigo,
                Dimmer, Pan, Tilt, ColourWheel, Gobo, Shutter, Speed, PrismKind, BeamKind,
                EffectKind, OtherKind };
    static Kind kindOf(const class QLCChannel *channel);
    /** The block's fill: a dull shade at 0 rising to the bright colour at 255. */
    static QColor fillFor(Kind kind, int value);
    static QColor emitterColour(Kind kind);

    /** Show @p universe (an index; invalid shows nothing). */
    void setUniverse(quint32 universe);
    quint32 universe() const { return m_universe; }

    /** The values as last seen (for tests). */
    QByteArray values() const { return m_values; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    /** Lay the channels out as many to a row (4-16) as @p width holds. */
    void fitWidth(int width);
    int columns() const { return m_cols; }
    /** The width that shows @p columns channels a row. */
    static int widthFor(int columns);

    /** Where @p channel (0-based) is, in words: its address and, for a
     *  used one, the fixture, its address range and which of its channels
     *  this is ("121 · Front Wash 3 (121-136) · ch 4 Blue"); for a free one,
     *  the free run it sits in ("121 · free 121-140, 20 channels"). What
     *  the header line says while the pointer is over that cell. */
    QString describe(int channel) const;
    /** The address the label at the left of grid row @p row reads (the
     *  row's first channel, from the live column count). */
    int rowStart(int row) const { return row * m_cols + 1; }
    /** One fixture's contiguous run of channels on this universe (0-based,
     *  inclusive). Computed once per universe and patch change, not per paint. */
    struct Run
    {
        quint32 fixtureId = 0;
        QString name;
        int first = 0;
        int last = 0;
        /** Another fixture's channels sit on some of these. */
        bool overlaps = false;
        /** What the label at its start says ("" when it does not fit). */
        QString label;
    };
    /** The runs, by first channel. */
    const QVector<Run> &runs() const;
    /** The index into runs() of the run channel @p channel belongs to (the
     *  later one of two that overlap), or -1 for an unpatched channel. */
    int runAt(int channel) const;
    /** Whether two fixtures are patched on @p channel. */
    bool overlapsAt(int channel) const;
    /** Whether @p run is lit: the one under the pointer, and the selected one. */
    bool isHighlighted(int run) const;
    /** The run under the pointer, or -1. */
    int hoveredRun() const;
    /** Click a channel (outside Test mode) selects its fixture's run; a click
     *  elsewhere clears it. */
    void selectFixture(quint32 fixtureId);
    int selectedRun() const;
    /** The outline of the segment of @p run in grid row @p row: its cells,
     *  and whether it is open at the left / right (continues from / onto
     *  another row). An empty rect when the run is not on that row. */
    QRect segmentRect(int run, int row, bool *openLeft = nullptr, bool *openRight = nullptr) const;
    /** The colour a run's outline is drawn in (red when it overlaps). */
    QColor outlineColour(int run) const;

    /** Test mode on the map (Doc::testChannels()): a click or a drag on a
     *  block sets that channel's value (top of the block 255, bottom 0), a
     *  double-click asks for a number 0-255, a right-click lets that channel
     *  go. Off: the map only looks. */
    void setTestMode(bool on);
    bool testMode() const { return m_testMode; }
    /** The value a press at @p y gives in @p cell. */
    static int valueAtY(const QRect &cell, int y);
    /** The channel (0-based) the header line is describing, or -1. */
    int hovered() const { return m_hovered; }

protected:
    void paintEvent(QPaintEvent *) override;
    bool event(QEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    static void paintMark(class QPainter &p, Kind kind, const QRect &cell, int value);
    void paintLegend(class QPainter &p, int top);
    int legendHeight() const;

private slots:
    void slotUniverseWritten(quint32 index, const QByteArray &data);

private:
    void showHeader(const QString &text);
    /** The channel (0-based) under @p pos, or -1. */
    int channelAt(const QPoint &pos) const;
    QRect cellRect(int channel) const;
    void updateHeader();
    /** The header line on @p channel (describe()), or back to its own
     *  text (-1). */
    void hoverChannel(int channel);
    int m_hovered = -1;
    bool m_testMode = false;
    int m_dragChannel = -1;
    int m_pressY = 0;
    bool m_pendingClick = false;
    void applyTest(int channel, int y);

    void rebuildRuns() const;
    void invalidateRuns();
    void paintRuns(class QPainter &p, const QRect &clip, bool outlines) const;
    mutable bool m_runsDirty = true;
    mutable QVector<Run> m_runs;
    mutable QVector<int> m_runOf;          // per channel: index into m_runs, -1 free
    mutable QVector<quint8> m_overlap;     // per channel: how many fixtures beyond the first
    mutable QVector<quint8> m_kind;        // per channel: Kind of the owning fixture's channel
    quint32 m_selectedId = 0;
    bool m_hasSelected = false;

    Doc *m_doc;
    quint32 m_universe;
    QByteArray m_values;
    QLabel *m_header;
    QString m_headerText;
    QTimer *m_repaint;
    int m_cols = 16;
    int rows() const;
    bool m_dirty = false;
};

/** @} */

#endif
