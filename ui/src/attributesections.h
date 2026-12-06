/*
  Q Light Controller Plus
  attributesections.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef ATTRIBUTESECTIONS_H
#define ATTRIBUTESECTIONS_H

#include <QCoreApplication>
#include <QPointer>
#include <QObject>
#include <QWidget>
#include <QString>
#include <QColor>
#include <QIcon>
#include <QList>

class QGridLayout;
class QPalette;
class QLabel;

/** @addtogroup ui UI
 * @{
 */

/**
 * The sections of a Show Tree layer page (the page the Workbench shows for
 * a cue's layer): Colour, Dimmer, Position, Gobo, Beam, Shutter and each
 * effect, told apart by a band behind each section's rows and an icon left
 * of its title, so a long effect's settings don't run into what follows.
 *
 * The band's tint is the page's own colours mixed (Window toward
 * WindowText), so it follows every theme, light or dark; the icon and the
 * bold title say the same without the colour.
 */
namespace AttributeSections
{
    enum Kind { Colour, Dimmer, Position, Gobo, Beam, Shutter, Effect, Other };

    /** The section a Show Tree attribute key belongs to ("Colour",
     *  "Position.Spread", "Beam.Zoom", "Effect.Color", "Effect."...). */
    Kind kindOf(const QString &key);
    /** Its name for tests and style: "colour", "dimmer", ... "effect". */
    QString name(Kind kind);
    /** Its title as a header row says it ("Beam"). */
    QString title(Kind kind);
    QIcon icon(Kind kind);
    /** A section whose rows are all its children (Beam: Zoom, Focus / Frost
     *  / Iris) gets a header row of its own; the others' first row is the
     *  header. */
    bool needsHeaderRow(const QString &key);
    /** A row under its section's title (inset): a line aim's Spread /
     *  Grouping / Cross and Formation, Beam's Zoom and Focus / Frost / Iris. */
    bool isChildKey(const QString &key);

    /** The band behind section @p index (they alternate), from @p pal. */
    QColor bandColour(const QPalette &pal, int index);
    /** The icon's side and the inset of a child row's title, px. */
    int iconSize();
    int childIndent();

    /** @p label (a section's title) with the section's icon left of it, in
     *  bold: the cell for the title column. Named "stSection:<name>", with
     *  the properties sectionKind (its name()) and sectionBand (the band
     *  index). The label keeps its text. */
    QWidget *titleCell(QWidget *parent, QLabel *label, Kind kind, int band);
    /** @p label as a child row's title: inset under its section's. */
    void makeChild(QLabel *label);

    /** Paints the bands behind a grid's sections: one per section, from its
     *  first row to the row before the next section's (or the end). Install
     *  on the grid's widget; start() each section as its rows are added. */
    class Bands final : public QObject
    {
    public:
        Bands(QWidget *host, QGridLayout *grid);

        /** Forget the sections (the rows are being rebuilt). */
        void clear();
        /** A section starts at @p row; returns its band index. */
        int start(int row, Kind kind);
        /** The rows end before @p row. */
        void finish(int row);
        int count() const { return m_sections.count(); }
        /** Section @p index's band, in the host's coordinates (empty before
         *  the grid is laid out). */
        QRect bandRect(int index) const;

    protected:
        bool eventFilter(QObject *watched, QEvent *event) override;

    private:
        struct Section { int first; int last; Kind kind; };
        QPointer<QWidget> m_host;
        QGridLayout *m_grid;
        QList<Section> m_sections;
    };

    /** A widget that paints band 0 behind its children: a strip of
     *  settings styled as a section (a layer page's "This cue" line). */
    class BandStrip final : public QWidget
    {
    public:
        explicit BandStrip(QWidget *parent = nullptr);

    protected:
        void paintEvent(QPaintEvent *event) override;
    };
}

/** @} */

#endif
