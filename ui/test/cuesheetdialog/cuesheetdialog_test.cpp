/*
  Q Light Controller Plus
  cuesheetdialog_test.cpp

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

#include <QTemporaryDir>
#include <QTextTable>
#include <QTextBrowser>
#include <QPushButton>
#include <QToolButton>
#include <QComboBox>
#include <QMenu>
#include <QtTest>
#include <cmath>

#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "cuesheetdialog.h"
#include "showtreeview.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "doc.h"

#include "cuesheetdialog_test.h"

using namespace ShowTree;

void CueSheetDialog_Test::init()
{
    m_doc = new Doc(this);
    Fixture *fxi = new Fixture(m_doc);
    fxi->setName("Dim 1");
    fxi->setAddress(0);
    fxi->setUniverse(0);
    fxi->setChannels(1);
    m_doc->addFixture(fxi);
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("Front");
    m_doc->addFixtureGroup(g);
    g->assignFixture(fxi->id());
    QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, m_doc);
    p->setName("Half");
    p->setValue(128);
    m_doc->addPalette(p);

    ShowTreeController *st = m_doc->showTree();
    m_prod = st->addProduction("Dance Hysteria");
    const quint32 list = st->addCueList(m_prod, "Main");
    const quint32 a = st->addCue(list, -1, "House");
    const quint32 b = st->addCue(list, 0, "Walk-in");
    Look half;
    half.key = KeyDimmer;
    half.palettes << p->id();
    Target front;
    front.groups << g->id();
    QVERIFY(st->setLayerLook(a, st->addLayer(a, front), half));
    QVERIFY(b != invalidId());
}

void CueSheetDialog_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

void CueSheetDialog_Test::showsTheCueSheetAndTheTrackingSheet()
{
    CueSheetDialog dlg(m_doc, m_prod);
    QCOMPARE(dlg.page(), CueSheetDialog::CueSheetPage);
    QVERIFY(dlg.title().startsWith("Cue sheet"));
    QVERIFY(dlg.title().contains("Dance Hysteria"));
    QTextBrowser *view = dlg.findChild<QTextBrowser *>("cueSheetView");
    QVERIFY(view != nullptr);
    QVERIFY(view->toPlainText().contains("Walk-in"));
    QVERIFY(view->toPlainText().contains("Fade in"));

    dlg.setPage(CueSheetDialog::TrackingPage);
    QVERIFY(dlg.title().startsWith("Tracking sheet"));
    QVERIFY(view->toPlainText().contains("Front"));
    QVERIFY(view->toPlainText().contains("Half"));
    QVERIFY(view->toPlainText().contains("(Half)"));         // tracked into Walk-in
    QCOMPARE(dlg.findChild<QComboBox *>("cueSheetPage")->currentIndex(), 1);
}

void CueSheetDialog_Test::theNotesColumnHoldsEveryNotesPaneEntry()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 walk = st->productions().first().lists.first().cues.at(1).id;
    QVERIFY(st->addNote(ShowTree::NoteKind::Cue, walk, "Call the follow spot") != invalidId());
    QVERIFY(st->addNote(ShowTree::NoteKind::Cue, walk, "Dim the house") != invalidId());
    CueSheetDialog dlg(m_doc, m_prod);
    QTextBrowser *view = dlg.findChild<QTextBrowser *>("cueSheetView");
    QVERIFY(view != nullptr);
    QVERIFY(view->toPlainText().contains("Note: Call the follow spot"));
    QVERIFY(view->toPlainText().contains("Note: Dim the house"));

    // QLC_SHOT_DIR: the dialog at the three sizes.
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
        for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1920, 1080) })
        {
            dlg.resize(sz);
            dlg.show();
            QTest::qWait(100);
            QVERIFY(dlg.grab().save(QString("%1/cuesheet-%2x%3.png").arg(dir).arg(sz.width()).arg(sz.height())));
        }
}

/* The sheet's shaded cells (column headings, song rows) are light in every
   theme, so their text is dark in every theme: the dark theme's own text
   colour on them could not be read (0.6.0). */
void CueSheetDialog_Test::shadedCellsReadInTheDarkTheme()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->productions().first().lists.first().id;
    QVERIFY(st->addSection(list, "Everybody Scream") != invalidId());

    CueSheetDialog dlg(m_doc, m_prod);
    QPalette dark = dlg.palette();
    dark.setColor(QPalette::Window, QColor(50, 50, 50));
    dark.setColor(QPalette::WindowText, QColor(240, 240, 240));
    dark.setColor(QPalette::Base, QColor(30, 30, 30));
    dark.setColor(QPalette::Text, QColor(240, 240, 240));
    dark.setColor(QPalette::Button, QColor(60, 60, 60));
    dark.setColor(QPalette::ButtonText, QColor(240, 240, 240));
    dlg.setPalette(dark);
    QTextBrowser *view = dlg.findChild<QTextBrowser *>("cueSheetView");
    QVERIFY(view != nullptr);
    view->setPalette(dark);

    // QLC_SHOT_DIR: both sheets, dark.
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
        for (const auto page : { CueSheetDialog::CueSheetPage, CueSheetDialog::TrackingPage })
        {
            dlg.setPage(page);
            dlg.resize(1024, 640);
            dlg.show();
            QTest::qWait(100);
            QVERIFY(dlg.grab().save(QString("%1/cuesheet-dark-%2.png").arg(dir).arg(int(page))));
        }

    auto luminance = [](const QColor &c) {
        auto lin = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
    };
    for (const auto page : { CueSheetDialog::CueSheetPage, CueSheetDialog::TrackingPage })
    {
        dlg.setPage(page);
        QStringList shaded;
        for (QTextFrame *frame : view->document()->rootFrame()->childFrames())
        {
            QTextTable *table = qobject_cast<QTextTable *>(frame);
            if (table == nullptr)
                continue;
            for (int r = 0; r < table->rows(); ++r)
                for (int c = 0; c < table->columns(); ++c)
                {
                    const QTextTableCell cell = table->cellAt(r, c);
                    if (cell.column() != c || cell.format().background().style() == Qt::NoBrush)
                        continue;
                    const QColor back = cell.format().background().color();
                    for (auto b = cell.begin(); !b.atEnd(); ++b)
                        for (auto f = b.currentBlock().begin(); !f.atEnd(); ++f)
                        {
                            const QTextCharFormat fmt = f.fragment().charFormat();
                            const QColor fore = fmt.hasProperty(QTextFormat::ForegroundBrush)
                                                    ? fmt.foreground().color() : dark.color(QPalette::Text);
                            const double x = luminance(fore), y = luminance(back);
                            const double contrast = (qMax(x, y) + 0.05) / (qMin(x, y) + 0.05);
                            QVERIFY2(contrast >= 4.5, qPrintable(QStringLiteral("%1: %2 on %3 is %4:1")
                                .arg(f.fragment().text(), fore.name(), back.name()).arg(contrast, 0, 'f', 1)));
                            shaded << f.fragment().text();
                        }
                }
        }
        // The headings, and on the cue sheet the song's row.
        QVERIFY(shaded.contains(page == CueSheetDialog::CueSheetPage ? QString("Fade in") : QString("Layer")));
        if (page == CueSheetDialog::CueSheetPage)
            QVERIFY2(shaded.join(", ").contains("Everybody Scream"), qPrintable(shaded.join(", ")));
    }
}

void CueSheetDialog_Test::savesWhatIsShown()
{
    CueSheetDialog dlg(m_doc, m_prod);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString error;

    QVERIFY2(dlg.saveCsv(dir.filePath("cues.csv"), &error), qPrintable(error));
    QFile cues(dir.filePath("cues.csv"));
    QVERIFY(cues.open(QIODevice::ReadOnly));
    QVERIFY(cues.readAll().startsWith("Cue list,Song,Cue,Name"));

    dlg.setPage(CueSheetDialog::TrackingPage);
    QVERIFY2(dlg.saveCsv(dir.filePath("tracking.csv"), &error), qPrintable(error));
    QFile tracking(dir.filePath("tracking.csv"));
    QVERIFY(tracking.open(QIODevice::ReadOnly));
    QVERIFY(tracking.readAll().contains("(Half)"));

    QVERIFY2(dlg.saveXlsx(dir.filePath("t.xlsx"), &error), qPrintable(error));
    QVERIFY2(dlg.savePdf(dir.filePath("t.pdf"), &error), qPrintable(error));
    QVERIFY(QFileInfo(dir.filePath("t.pdf")).size() > 0);
    QVERIFY(QFileInfo(dir.filePath("t.xlsx")).size() > 0);
    QVERIFY(!dlg.saveCsv(dir.filePath("none/x.csv"), &error));
    QVERIFY(!error.isEmpty());
}

void CueSheetDialog_Test::itOffersTheCallingScript()
{
    CueSheetDialog dlg(m_doc, m_prod);
    QPushButton *b = dlg.findChild<QPushButton *>("cueSheetCallingScript");
    QVERIFY(b != nullptr);
    QSignalSpy spy(&dlg, &CueSheetDialog::callingScriptRequested);
    dlg.show();
    b->click();
    QCOMPARE(spy.count(), 1);
    QVERIFY(!dlg.isVisible());
}

void CueSheetDialog_Test::theShowTreeMoreMenuOpensIt()
{
    ShowTreeView view(nullptr, m_doc);
    QToolButton *more = view.findChild<QToolButton *>("stMore");
    QVERIFY(more != nullptr && more->menu() != nullptr);
    QAction *sheets = nullptr;
    for (QAction *a : more->menu()->actions())
        if (a->objectName() == "stCueSheetAction")
            sheets = a;
    QVERIFY(sheets != nullptr);
    QCOMPARE(sheets->text(), QString("Cue Sheet…"));
    // One production in the show: it is the one the sheet is of.
    more->menu()->aboutToShow();
    QVERIFY(sheets->isEnabled());
    // + Production, + Sub-cue, + Hit, Merge and the cue sheet: the calling script is in the sheet's dialog.
    QCOMPARE(more->menu()->actions().count(), 5);
}

QTEST_MAIN(CueSheetDialog_Test)
