/*
  Q Light Controller Plus
  footersave_test.cpp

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

#include <QApplication>
#include <QStatusBar>
#include <QToolButton>
#include <QAbstractButton>
#include <QTabBar>
#include <QDirIterator>
#include <QRegularExpression>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QLabel>
#include <QFrame>
#include <QElapsedTimer>
#include <QScopeGuard>
#include <QLineEdit>
#include <QMessageBox>
#include <QTimer>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "programmercontroller.h"
#include "venuecorrections.h"
#include "testchannels.h"
#undef protected
#undef private
#include "powerdistribution.h"
#include "showreview.h"
#include "programmingmanager.h"
#include "doc.h"
#include "showtreecontroller.h"
#include "showtreeview.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "previewkeep.h"
#include "outputrulekeeper.h"
#include "scene.h"
#include "qlcfile.h"
#include "recoverycopy.h"
#include "qlcconfig.h"
#include "footersave_test.h"
#include "qlcfixturedefcache.h"
#include "rigowner.h"
#include "noteedit.h"
#include "qlcchannel.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"

namespace
{

/* Where every footer chip is and whether the footer squeezed it: a save
   that changes any of it is the footer jumping. */
QStringList footer(App *app)
{
    QStringList out;
    QStatusBar *sb = app->statusBar();
    for (QWidget *w : sb->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
    {
        if (!w->isVisibleTo(sb))
            continue;
        QString name = w->objectName();
        if (w == app->m_statusPowerLabel)
            name = QStringLiteral("power");
        else if (w == app->m_statusDirtyLabel)
            name = QStringLiteral("unsaved");
        else if (w == app->m_statusStandby)
            name = QStringLiteral("next cue");
        else if (w == app->m_statusProgrammerLabel)
            name = QStringLiteral("programmer");
        else if (name.isEmpty())
            name = QString::fromLatin1(w->metaObject()->className());
        out << QStringLiteral("%1 at %2 width %3%4").arg(name).arg(w->x()).arg(w->width())
               .arg(w->property("statusSqueezed").toBool() ? QStringLiteral(" (squeezed)") : QString());
    }
    return out;
}

void settle(int ms)
{
    QElapsedTimer t;
    t.start();
    do
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    while (t.elapsed() < ms);
}

/* Until two looks at the footer a beat apart agree (at most 5 s): what a
   chip's own timer or a queued fit changes has landed. */
void footerStill(App *app)
{
    QElapsedTimer still;
    still.start();
    QStringList was = footer(app);
    do
    {
        settle(60);
        const QStringList now = footer(app);
        if (now == was)
            return;
        was = now;
    } while (still.elapsed() < 5000);
}

}

void FooterSave_Test::initTestCase()
{
    m_app = new App();
    m_app->init();
    QString src = qEnvironmentVariable("FOOTER_SHOW");
    if (src.isEmpty())
        src = QStringLiteral(FOOTERSAVE_SHOW);
    const QString show = m_dir.filePath(QStringLiteral("show.") + QFileInfo(src).suffix());
    QVERIFY(QFile::copy(src, show));
    QFile::setPermissions(show, QFile::ReadOwner | QFile::WriteOwner);
    QCOMPARE(m_app->loadXML(show), QFile::NoError);
    m_app->resize(1280, 800);
    m_app->show();
    settle(300);
}

void FooterSave_Test::cleanupTestCase()
{
    m_app->doc()->resetModified();
    delete m_app;
    m_app = nullptr;
}

/* "Testing channels: N held": the footer says Connections' Test mode is
   holding channels, from every tab; gone when Test is. */
void FooterSave_Test::theTestChannelsChipSaysHowManyAreHeld()
{
    QToolButton *chip = m_app->testChannelsChip();
    QVERIFY(chip != nullptr);
    TestChannels *t = m_app->doc()->testChannels();
    QVERIFY(!chip->isVisible());
    m_app->doc()->setMode(Doc::Design);
    QVERIFY(t->setOn(true));
    QVERIFY(!chip->isVisible());                         // on, but none held: not "0 held"
    QVERIFY(t->setValue(0, 5, 99));
    QVERIFY(t->setValue(0, 6, 40));
    QVERIFY(chip->isVisible());
    QCOMPARE(chip->text(), QString("Test: 2 held"));
    t->setOn(false);
    QVERIFY(!chip->isVisible());
}

void FooterSave_Test::savingLeavesTheFooterWhereItWas()
{
    sweepSaves();
}

void FooterSave_Test::savingWithEditsInTheProgrammerLeavesTheFooterWhereItWas()
{
    /* A scene edited through the programmer: its pre-edit state survives the
       save, and the chip turns from the red line to the longer grey one. */
    ProgrammerController *pc = m_app->doc()->programmer();
    QVERIFY(pc != nullptr);
    pc->m_editedScenes.insert(1);
    auto tidy = qScopeGuard([&]() {
        pc->m_editedScenes.clear();
        m_app->slotProgrammerDirtyChanged(false);
    });
    m_app->slotProgrammerDirtyChanged(true);
    QVERIFY(m_app->m_statusProgrammerLabel->isVisibleTo(m_app->statusBar()));
    sweepSaves();
    QVERIFY(m_app->m_statusProgrammerLabel->text().contains(QStringLiteral("saved, revertable")));
}

namespace
{
/* Counts what a chip does to the footer: a style change is a re-polish. */
class StyleCounter : public QObject
{
public:
    QHash<QObject *, int> styles;
    void watch(QWidget *w) { if (w != nullptr) { w->installEventFilter(this); styles[w] = 0; } }
    void reset() { for (auto it = styles.begin(); it != styles.end(); ++it) it.value() = 0; }
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::StyleChange)
            ++styles[o];
        return false;
    }
};
}

void FooterSave_Test::routineUpdatesChangeNoChipAndMoveNone()
{
    m_app->m_showFooterLoad = true;
    m_app->m_statusLoadLabel->setVisible(true);
    m_app->resize(1280, 800);
    settle(300);
    StyleCounter count;
    const QList<QWidget *> chips = { m_app->m_statusModeLabel, m_app->m_statusRigNetLabel, m_app->m_statusReviewLabel,
                                     m_app->m_statusTimelineLabel, m_app->m_statusLoadLabel, m_app->m_statusDirtyLabel,
                                     m_app->m_statusStandby };
    for (QWidget *w : chips)
        count.watch(w);
    auto routine = [this]() {
        m_app->slotUpdateHealthFooter();
        m_app->updateStatusBar();
        m_app->updateRigNetworkFooter();
        m_app->updateReviewStatus();
        m_app->slotTimelineControlChanged();
        m_app->slotUpdateStandby();
        m_app->slotDocModified(m_app->doc()->isModified());
    };
    routine();                  // the first reading may set each chip once
    settle(100);
    const QStringList before = footer(m_app);
    QStringList texts;
    for (QWidget *w : chips)
        if (QLabel *l = qobject_cast<QLabel *>(w))
            texts << l->text();
    count.reset();
    for (int i = 0; i < 6; ++i)
    {
        routine();
        settle(60);
    }
    for (QWidget *w : chips)
        QVERIFY2(count.styles.value(w) == 0,
                 qPrintable(QStringLiteral("%1 was restyled %2 times by routine updates")
                            .arg(w->objectName().isEmpty() ? QString::fromLatin1(w->metaObject()->className())
                                                           : w->objectName()).arg(count.styles.value(w))));
    QCOMPARE(footer(m_app), before);
}

void FooterSave_Test::anAutosaveDoesNotTurnTheDirtyChipOverAndBack()
{
    m_app->resize(1280, 800);
    m_app->doc()->setModified();
    settle(100);
    StyleCounter count;
    count.watch(m_app->m_statusDirtyLabel);
    const QString unsaved = QString::fromUtf8("● Unsaved changes");
    QCOMPARE(m_app->m_statusDirtyLabel->text(), unsaved);
    const QStringList before = footer(m_app);
    QStringList seen;
    for (int cycle = 0; cycle < 3; ++cycle)
    {
        m_app->slotAutosave();
        seen << m_app->m_statusDirtyLabel->text();
        m_app->doc()->setModified();    // the next edit
        seen << m_app->m_statusDirtyLabel->text();
        settle(50);
    }
    QCOMPARE(seen, QStringList() << unsaved << unsaved << unsaved << unsaved << unsaved << unsaved);
    QCOMPARE(count.styles.value(m_app->m_statusDirtyLabel), 0);
    QCOMPARE(footer(m_app), before);
    QVERIFY(!m_app->m_lastAutosaveTime.isEmpty());      // it did autosave
    m_app->doc()->resetModified();
}

void FooterSave_Test::aChipTheFooterKeepsIsLaidOutWhole()
{
    /* Low-priority chips on, so that at each width some are squeezed after
       the last one that fits: their gaps are still in the bar's layout. */
    QStatusBar *sb = m_app->statusBar();
    QList<QLabel *> extra = { m_app->m_statusTeachingLabel, m_app->m_statusRigNetLabel,
                              m_app->m_statusUpdateLabel, m_app->m_statusTimecodeLabel };
    QList<QPair<QLabel *, QString>> before;
    for (QLabel *l : extra)
    {
        QVERIFY(l != nullptr);
        before << qMakePair(l, l->isVisibleTo(sb) ? l->text() : QString());
        if (l->text().isEmpty())
            l->setText(QStringLiteral("A chip"));
        l->show();
    }
    auto tidy = qScopeGuard([&]() {
        for (const auto &w : std::as_const(before))
        {
            w.first->setText(w.second);
            w.first->setVisible(!w.second.isEmpty());
        }
        m_app->resize(1280, 800);
        settle(60);
    });
    QStringList cut;
    for (int width = 1400; width >= 820; width -= 10)
    {
        m_app->resize(width, 800);
        /* Fitted and still: a chip's own timer (Next, the Follow chip, the
           power estimate) can change it after a fit, and the fit that
           follows is queued -- under load, after a fixed wait. */
        QElapsedTimer still;
        still.start();
        QStringList was;
        do
        {
            m_app->fitStatusBar();
            settle(40);
            const QStringList now = footer(m_app);
            if (now == was)
                break;
            was = now;
        } while (still.elapsed() < 3000);
        for (QWidget *w : m_app->statusChipsByPriority())
        {
            if (!w->isVisibleTo(sb) || w->property("statusSqueezed").toBool())
                continue;
            const int want = qMin(qMax(w->sizeHint().width(), w->minimumSizeHint().width()),
                                  w->maximumWidth());
            if (w->width() < want)
                cut << QStringLiteral("window %1: %2 %3 is %4 wide, wants %5")
                           .arg(width).arg(QString::fromLatin1(w->metaObject()->className()))
                           .arg(w->objectName()).arg(w->width()).arg(want);
        }
    }
    QVERIFY2(cut.isEmpty(), qPrintable(cut.mid(0, 8).join(QLatin1Char('\n'))));
}

void FooterSave_Test::theLoadAndNextChipsKeepTheirRoom()
{
    m_app->m_showFooterLoad = true;
    m_app->m_statusLoadLabel->setVisible(true);
    const QFont f = m_app->m_statusLoadLabel->font();
    const int stallText = QFontMetrics(f).horizontalAdvance(
        QStringLiteral("Load: 123.45 / 20 ms (100%)  stall 100 ms"));
    m_app->resize(2400, 800);       // room for every chip
    settle(300);
    QVERIFY2(m_app->m_statusLoadLabel->width() >= stallText,
             qPrintable(QStringLiteral("Load chip %1 px, its stall text %2 px")
                        .arg(m_app->m_statusLoadLabel->width()).arg(stallText)));

    // A production named at length: the Next chip names it in front of the cue.
    ShowTreeController *st = m_app->doc()->showTree();
    const QString longName = QString(260, QLatin1Char('W'));
    const quint32 prod = st->addProduction(longName);
    const quint32 was = st->currentProduction();
    QVERIFY(st->setCurrentProduction(prod));
    const quint32 list = st->addCueList(prod, "Main", ShowTree::ListMode::Tracking);
    QVERIFY(st->addCue(list, -1, "One") != 0);
    for (int width = 1500; width >= 900; width -= 150)
    {
        m_app->resize(width, 800);
        settle(60);
        m_app->slotUpdateStandby();
        settle(60);
        if (!m_app->m_statusStandby->isVisibleTo(m_app->statusBar()))
            continue;
        QVERIFY2(m_app->m_statusStandby->width() <= qMax(480, width / 4) + 40,
                 qPrintable(QStringLiteral("Next cue chip %1 px at window %2")
                            .arg(m_app->m_statusStandby->width()).arg(width)));
        if (qEnvironmentVariableIsSet("FOOTER_SHOTS"))   // before/after pictures, on request
            m_app->statusBar()->grab().save(QStringLiteral("%1/footer-%2.png")
                                            .arg(qEnvironmentVariable("FOOTER_SHOTS")).arg(width));
        QVERIFY(m_app->m_statusStandby->text().endsWith(QString::fromUtf8("…")));
        QVERIFY(m_app->m_statusStandby->toolTip().contains(longName));
    }
    if (was != ShowTree::invalidId())
        st->setCurrentProduction(was);
}

void FooterSave_Test::aLookingJumpKeepsThePreviewPlaying()
{
    Doc *doc = m_app->doc();
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    QVERIFY(!doc->fixtureGroups().isEmpty() || !doc->fixtures().isEmpty());
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName("Preview group");
    doc->addFixtureGroup(g);
    g->assignFixture(doc->fixtures().first()->id());
    QLCPalette *red = new QLCPalette(QLCPalette::Color, doc);
    red->setName("Preview red");
    red->setValue(QColor(255, 0, 0));
    QVERIFY(doc->addPalette(red));
    ShowTree::Target target;
    target.groups << g->id();
    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction("Jumps");
    const quint32 list = st->addCueList(prod, "Jumps", ShowTree::ListMode::Tracking);
    const quint32 cue = st->addCue(list, -1, "Red");
    QVERIFY(st->setTargetLook(cue, target, st->lookForPalette(red->id())));
    QVERIFY(st->setCurrentProduction(prod));
    doc->setMode(Doc::Design);
    m_app->showContext(QStringLiteral("Show Tree"));
    settle(100);
    bool picked = false;
    for (QTreeWidgetItemIterator it(view->tree()); *it && !picked; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == cue)
        {
            view->tree()->setCurrentItem(*it);
            picked = true;
        }
    QVERIFY(picked);
    QTRY_COMPARE_WITH_TIMEOUT(st->previewState(), ShowTreeController::PreviewState::Playing, 3000);

    // The Show Status "Show" jump, the Review line, the Why-on line: look only.
    m_app->showContextKeepingPreview(QStringLiteral("Lighting Studio"));
    settle(100);
    QVERIFY(!view->isVisible());
    QCOMPARE(st->previewState(), ShowTreeController::PreviewState::Playing);
    // Back on the Show Tree it plays on, the same cue.
    m_app->showContext(QStringLiteral("Show Tree"));
    settle(100);
    QCOMPARE(st->previewedCue(), cue);
    QCOMPARE(st->previewState(), ShowTreeController::PreviewState::Playing);

    // Any other way out of the tab still lets go of the stage.
    m_app->showContext(QStringLiteral("Lighting Studio"));
    settle(100);
    QVERIFY(st->previewState() != ShowTreeController::PreviewState::Playing);
    m_app->showContext(QStringLiteral("Show Tree"));
    st->stopPreview();
}

QFile::FileError FooterSave_Test::save()
{
    // The lights have no definitions in a test: saved anyway.
    QTimer answer;
    connect(&answer, &QTimer::timeout, this, []() {
        QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (box != nullptr && box->button(QMessageBox::Save) != nullptr)
            box->button(QMessageBox::Save)->click();
    });
    answer.start(20);
    return m_app->slotFileSave();
}

quint32 FooterSave_Test::cueOnItsPage()
{
    ShowTreeController *st = m_app->doc()->showTree();
    const quint32 prod = st->addProduction("Typing");
    const quint32 list = st->addCueList(prod, "Typing", ShowTree::ListMode::Tracking);
    const quint32 cue = st->addCue(list, -1, "Before");
    st->setCurrentProduction(prod);
    m_app->doc()->setMode(Doc::Design);
    m_app->showContext(QStringLiteral("Show Tree"));
    m_app->activateWindow();
    settle(100);
    ShowTreeView *view = ShowTreeView::instance();
    if (view == nullptr || !view->selectNode(cue) || save() != QFile::NoError)
        return ShowTree::invalidId();
    m_app->activateWindow();        // the save's question had the keyboard
    settle(100);
    return QTest::qWaitForWindowActive(m_app) ? cue : ShowTree::invalidId();
}

void FooterSave_Test::savingTakesWhatIsBeingTyped_data()
{
    QTest::addColumn<QString>("field");
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("inFile");
    QTest::newRow("note") << "stCueNote" << "House to half" << "House to half";
    QTest::newRow("name") << "stCueName" << "Opener" << "Opener";
    QTest::newRow("number") << "stCueNumber" << "47.5" << "\"47.5\"";
    QTest::newRow("called at") << "stCueCalledAt" << "1:02.5" << "\"62500\"";
    QTest::newRow("fade in") << "stCueFadeIn" << "7.3" << "\"7300\"";
}

void FooterSave_Test::savingTakesWhatIsBeingTyped()
{
    QFETCH(QString, field);
    QFETCH(QString, typed);
    QFETCH(QString, inFile);
    QVERIFY(cueOnItsPage() != ShowTree::invalidId());
    QVERIFY(!m_app->doc()->isModified());
    const auto inShow = [this, &inFile]() {
        QFile f(m_app->fileName());
        return f.open(QIODevice::ReadOnly) && f.readAll().contains(inFile.toUtf8());
    };
    QVERIFY(!inShow());

    QWidget *w = ShowTreeView::instance()->findChild<QWidget *>(field);
    QVERIFY(w != nullptr);
    ShowTreeView::instance()->showCueTab(field == "stCueCalledAt" ? ShowTreeView::CueTimingTab
                                                                  : ShowTreeView::CueEditTab);
    settle(50);
    QVERIFY(w->isVisible());
    w->setFocus(Qt::MouseFocusReason);
    QCOMPARE(QApplication::focusWidget(), w);
    QTest::keyClick(w, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClicks(w, typed);
    if (QLineEdit *line = qobject_cast<QLineEdit *>(w))
        line->setCursorPosition(2);

    // Close asks, and Cancel leaves it as it was.
    QString asked;
    QTimer answer;
    connect(&answer, &QTimer::timeout, this, [&asked]() {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
        {
            asked = box->text();
            box->reject();
        }
    });
    answer.start(20);
    QVERIFY(!m_app->saveModifiedDoc("Close"));
    answer.stop();
    QVERIFY(!asked.isEmpty());

    QCOMPARE(save(), QFile::NoError);
    QVERIFY(inShow());
    QVERIFY(!m_app->doc()->isModified());
    QCOMPARE(m_app->focusWidget(), w);              // still typing
    if (QLineEdit *line = qobject_cast<QLineEdit *>(w))
        if (line->text() == typed)
            QCOMPARE(line->cursorPosition(), 2);
    if (NoteEdit *note = qobject_cast<NoteEdit *>(w))
    {
        QVERIFY(note->isExpanded());
        QTest::keyClicks(note, ", then out");
        QCOMPARE(note->text(), typed + ", then out");
    }
}

void FooterSave_Test::savingTakesANameTypedInTheTree()
{
    const quint32 cue = cueOnItsPage();
    QVERIFY(cue != ShowTree::invalidId());
    ShowTreeView *view = ShowTreeView::instance();
    view->tree()->setFocus(Qt::MouseFocusReason);
    QTest::keyClick(view->tree(), Qt::Key_F2);
    QTRY_VERIFY(qobject_cast<QLineEdit *>(QApplication::focusWidget()) != nullptr);
    QWidget *editor = QApplication::focusWidget();
    QVERIFY(view->tree()->isAncestorOf(editor));
    QTest::keyClick(editor, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClicks(editor, "Typed in its row");
    QCOMPARE(save(), QFile::NoError);
    QCOMPARE(m_app->doc()->showTree()->cue(cue)->name, QString("Typed in its row"));
    QVERIFY(!m_app->doc()->isModified());
    settle(100);
    QCOMPARE(m_app->focusWidget(), static_cast<QWidget *>(view->tree()));
}

void FooterSave_Test::closeAsksAboutANameTypedInTheTree()
{
    const quint32 cue = cueOnItsPage();
    QVERIFY(cue != ShowTree::invalidId());
    QVERIFY(!m_app->doc()->isModified());
    QTreeWidget *tree = ShowTreeView::instance()->tree();
    tree->setFocus(Qt::MouseFocusReason);
    QTest::keyClick(tree, Qt::Key_F2);
    QTRY_VERIFY(qobject_cast<QLineEdit *>(QApplication::focusWidget()) != nullptr);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_A, Qt::ControlModifier);
    QTest::keyClicks(QApplication::focusWidget(), "Typed, then closed");
    bool asked = false;
    QTimer answer;
    connect(&answer, &QTimer::timeout, this, [&asked]() {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
        {
            asked = true;
            box->reject();
        }
    });
    answer.start(20);
    QVERIFY(!m_app->saveModifiedDoc("Close"));      // it closed, the name gone
    QVERIFY(asked);
    QCOMPARE(m_app->doc()->showTree()->cue(cue)->name, QString("Typed, then closed"));
}

void FooterSave_Test::theAutosaveTakesANoteButNotHalfANumber()
{
    const quint32 cue = cueOnItsPage();
    QVERIFY(cue != ShowTree::invalidId());
    ShowTreeController *st = m_app->doc()->showTree();
    const QString number = st->cue(cue)->number;
    QLineEdit *field = ShowTreeView::instance()->findChild<QLineEdit *>("stCueNumber");
    QVERIFY(field != nullptr && field->isVisible());
    field->setFocus(Qt::MouseFocusReason);
    QTest::keyClick(field, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClicks(field, "88");
    m_app->slotAutosave();
    QCOMPARE(st->cue(cue)->number, number);
    QCOMPARE(field->text(), QString("88"));
    field->setText(number);

    NoteEdit *note = ShowTreeView::instance()->findChild<NoteEdit *>("stCueNote");
    QVERIFY(note != nullptr);
    note->setFocus(Qt::MouseFocusReason);
    QTest::keyClicks(note, "Wait for the bell");
    m_app->slotAutosave();
    const QString copy = m_app->autosaveFilePath();
    QFile f(copy);
    QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(copy));
    QVERIFY(f.readAll().contains("Wait for the bell"));
    f.close();
    QVERIFY(note->hasFocus() && note->isExpanded());
    QCOMPARE(note->textCursor().position(), int(qstrlen("Wait for the bell")));
    QCOMPARE(save(), QFile::NoError);
}

void FooterSave_Test::noTextIsUtf8ReadAsLatin1()
{
    /* UTF-8 bytes seen as Latin-1: a lead byte (Â Ã â ð) then a 0x80-0xBF
       code point -- no real text has that pair. */
    const QRegularExpression bad(QStringLiteral("[\u00C2\u00C3\u00E2\u00F0][\u0080-\u00BF]"));
    QStringList found;
    auto check = [&](const QString &what, const QString &text) {
        if (bad.match(text).hasMatch())
            found << what + QStringLiteral(": ") + text;
    };
    for (QWidget *w : m_app->findChildren<QWidget *>())
    {
        const QString name = QString::fromLatin1(w->metaObject()->className()) + QLatin1Char('#') + w->objectName();
        if (auto *b = qobject_cast<QAbstractButton *>(w))
            check(name, b->text());
        if (auto *l = qobject_cast<QLabel *>(w))
            check(name, l->text());
        if (auto *tb = qobject_cast<QTabBar *>(w))
            for (int i = 0; i < tb->count(); ++i)
                check(name, tb->tabText(i));
        if (auto *tree = qobject_cast<QTreeWidget *>(w))
            for (QTreeWidgetItemIterator it(tree); *it; ++it)
                for (int c = 0; c < tree->columnCount(); ++c)
                    check(name, (*it)->text(c));
        check(name + QStringLiteral(" tooltip"), w->toolTip());
    }
    QVERIFY2(found.isEmpty(), qPrintable(found.join(QLatin1Char('\n'))));

    /* The same, at the source: a QStringLiteral / QLatin1String holding
       UTF-8 escape bytes is read as Latin-1 (Qt 6 puts the bytes in a u""
       literal), which is how the Plot layers' "▾" came out as "â–¾". */
    const QRegularExpression literal(QStringLiteral(
        "(QStringLiteral|QLatin1String|QLatin1StringView)\\(\"[^\"\\n]*\\\\x[eEfF][0-9a-fA-F]\\\\x[89a-bA-B][0-9a-fA-F]"));
    QStringList sources;
    QDirIterator it(QStringLiteral(FOOTERSAVE_UI_SRC), { "*.cpp", "*.h" }, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext())
    {
        QFile f(it.next());
        if (f.open(QIODevice::ReadOnly) && literal.match(QString::fromUtf8(f.readAll())).hasMatch())
            sources << f.fileName();
    }
    QVERIFY2(sources.isEmpty(), qPrintable(QStringLiteral("UTF-8 escape bytes in a Latin-1 literal: ")
                                           + sources.join(QStringLiteral(", "))));
}

void FooterSave_Test::sweepSaves()
{
    // The power chip on (a show with its power set up), a cue list's Next.
    PowerDistribution *power = m_app->doc()->powerDistribution();
    if (power->sources().isEmpty())
        power->sources().append(PowerSource());
    m_app->m_showFooterPower = true;
    /* Every chip as the app's own timers leave it, BEFORE the first reading:
       the rig's real estimate ("0.3 A", a character shorter than this one)
       and the Next chip come on timers (500 and 250 ms). A fixed wait for
       them lost the race on a busy Mac, and the reading that came late,
       mid-sweep, was taken for the save moving the footer (gate 043j). */
    QSignalSpy readings(ProgrammingManager::instance(), &ProgrammingManager::powerEstimateChanged);
    emit ProgrammingManager::instance()->powerEstimateChanged(12.5, 1.4, false, QString());
    m_app->doc()->setModified();        // what the estimate reads changed: its next tick reads it
    QTRY_VERIFY_WITH_TIMEOUT(readings.count() >= 2, 10000);
    /* The Show Review runs 2 s after the show last changed: the sweep's
       edits keep putting it off, until one step takes longer than that on
       a busy host -- and its chip came on mid-sweep (gate 043j, newaudio).
       Its findings now, so a later run only says the same. */
    m_app->m_reviewTimer->stop();
    m_app->doc()->showReview()->run();
    m_app->slotUpdateStandby();
    footerStill(m_app);                 // then the footer as those leave it
    QVERIFY(m_app->m_statusPowerLabel->isVisibleTo(m_app->statusBar()));

    // Wide to narrow, through where the footer squeezes one chip after another.
    for (int width = 1500; width >= 850; width -= 25)
    {
        m_app->resize(width, 800);
        settle(30);
        m_app->doc()->setModified();
        footerStill(m_app);             // laid out at this width, under load too
        const QStringList unsaved = footer(m_app);
        // Settled: fitting the footer again changes nothing (a chip squeezed
        // at one fit and back at the next is the footer flickering).
        m_app->fitStatusBar();
        settle(30);
        QCOMPARE(footer(m_app), unsaved);
        QCOMPARE(m_app->m_statusDirtyLabel->text(), QString::fromUtf8("● Unsaved changes"));

        QCOMPARE(m_app->saveXML(m_app->fileName()), QFile::NoError);   // what File ▸ Save writes
        settle(30);
        QVERIFY(!m_app->doc()->isModified());
        QCOMPARE(m_app->m_statusDirtyLabel->text(), QString::fromUtf8("✓ Saved"));
        const QStringList saved = footer(m_app);
        if (saved != unsaved)
        {
            QStringList moved;
            for (int i = 0; i < qMax(saved.size(), unsaved.size()); ++i)
                if (saved.value(i) != unsaved.value(i))
                    moved << unsaved.value(i) + QStringLiteral(" -> ") + saved.value(i);
            QFAIL(qPrintable(QStringLiteral("window %1 wide, saving moved the footer: %2")
                             .arg(width).arg(moved.join(QStringLiteral("; ")))));
        }
    }
}

int main(int argc, char **argv)
{
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    FooterSave_Test test;
    return QTest::qExec(&test, argc, argv);
}

void FooterSave_Test::aShowEditedOnTheWebOpensUnsavedAndSaysSo()
{
    // A tree to mark: one list, one cue.
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    const quint32 list = st->addCueList(st->addProduction(QStringLiteral("Web")), QStringLiteral("Web"),
                                        ShowTree::ListMode::Tracking);
    QVERIFY(st->addCue(list, -1, QStringLiteral("One")) != ShowTree::invalidId());
    const QString plain = m_dir.filePath(QStringLiteral("web-plain.qlcc"));
    QCOMPARE(m_app->saveXML(plain), QFile::NoError);
    QString text;
    {
        QFile f(plain);
        QVERIFY(f.open(QIODevice::ReadOnly));
        text = QString::fromUtf8(f.readAll());
    }
    QCOMPARE(text.count(QStringLiteral("<ShowTree ")), 1);
    QVERIFY(!text.contains(QStringLiteral("EditedBy")));
    text.replace(QStringLiteral("<ShowTree "), QStringLiteral("<ShowTree EditedBy=\"web\" "));
    const QString marked = m_dir.filePath(QStringLiteral("web-marked.qlcc"));
    {
        QFile f(marked);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(text.toUtf8());
    }
    const QString said = QStringLiteral("Cues edited on the web were rebuilt");
    auto notice = [this]() {
        return m_app->m_viewNotice != nullptr && !m_app->m_viewNotice->isHidden()
               ? m_app->m_viewNoticeText->text() : QString();
    };

    // Marked: rebuilt as it opens, so not as the file says -- unsaved, and said.
    m_app->clearDocument();
    QCOMPARE(m_app->loadXML(marked), QFile::NoError);
    settle(100);
    QVERIFY2(doc->isModified(), "a show rebuilt as it opened says it is saved");
    QVERIFY2(notice().contains(said), qPrintable(notice()));
    QVERIFY(!st->productions().isEmpty());

    // Unmarked: as saved, and nothing said.
    m_app->clearDocument();
    QCOMPARE(m_app->loadXML(plain), QFile::NoError);
    settle(100);
    QVERIFY(!doc->isModified());
    QVERIFY2(!notice().contains(said), qPrintable(notice()));
    doc->resetModified();
}


namespace
{
QString fileText(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

/* What a qlcconsole 0.5.x loader does with the root (App::loadXML before
   Q419 C): anything but <Workspace> is "Workspace node not found". */
bool olderBuildOpens(const QString &text)
{
    QXmlStreamReader r(text);
    return r.readNextStartElement() && r.name() == QLatin1String("Workspace");
}
}

void FooterSave_Test::aPhoneArmedHazardSavesARootOlderBuildsRefuse()
{
    m_app->clearDocument();
    Doc *doc = m_app->doc();
    Fixture *hazer = new Fixture(doc);
    hazer->setName(QStringLiteral("Hazer"));
    hazer->setChannels(1);
    hazer->setAddress(0);
    QVERIFY(doc->addFixture(hazer));
    OutputRuleKeeper *k = doc->outputRuleKeeper();
    k->rebuild();
    QVERIFY(k->hazards().contains(hazer->id()) && !k->isBurstHazard(hazer->id()));
    // No spotter list: the root every build opens.
    const QString path = m_dir.filePath(QStringLiteral("hazer.qlcc"));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QString text = fileText(path);
    QVERIFY2(text.contains(QStringLiteral("<Workspace ")) && !text.contains(QStringLiteral("MinVersion")),
             qPrintable(text.left(400)));
    QVERIFY(olderBuildOpens(text));
    // The hazer armed from the LSO's phone: a root older builds refuse.
    const quint32 lso = k->addSpotter(QStringLiteral("LSO"));
    QVERIFY(k->setSpottersOf(hazer->id(), { lso }));
    QCOMPARE(k->hazardsOlderBuildsCannotHonour(), QStringList({ QStringLiteral("Hazer") }));
    m_app->hideViewNotice();
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    text = fileText(path);
    QVERIFY2(text.contains(QStringLiteral("<!DOCTYPE Workspace>")), qPrintable(text.left(400)));
    QVERIFY2(text.contains(QStringLiteral("<ShowWorkspace ")) && text.contains(QStringLiteral("</ShowWorkspace>"))
                 && text.contains(QStringLiteral("MinVersion=\"%1\"").arg(QLCFile::newWorkspaceMinVersion())),
             qPrintable(text.left(400)));
    QVERIFY(!olderBuildOpens(text));
    // Said once, at the save that moved it.
    QVERIFY(m_app->m_viewNotice->isVisibleTo(m_app));
    QVERIFY2(m_app->m_viewNoticeText->text().contains(QStringLiteral("Older qlcconsole versions can't open this show")),
             qPrintable(m_app->m_viewNoticeText->text()));
    m_app->hideViewNotice();
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QVERIFY(!m_app->m_viewNotice->isVisibleTo(m_app));
    /* Saved as a .qxw (the file type for QLC+ 4) on the newer root: said
       every time -- QLC+ 4 can't open it either (review S3). */
    const QString qxw = m_dir.filePath(QStringLiteral("hazer-for-qlc4.qxw"));
    for (int i = 0; i < 2; ++i)
    {
        m_app->hideViewNotice();
        QCOMPARE(m_app->saveXML(qxw), QFile::NoError);
        QVERIFY(m_app->m_viewNotice->isVisibleTo(m_app));
        QVERIFY2(m_app->m_viewNoticeText->text().contains(QStringLiteral("QLC+ 4 can't open this .qxw")),
                 qPrintable(m_app->m_viewNoticeText->text()));
    }
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    // Show Review says why, as a note.
    ShowReview::Options o;
    o.checks = QStringList() << QStringLiteral("FIX-22");
    o.record = false;
    bool said = false;
    for (const ReviewFinding &f : doc->showReview()->run(o).findings)
        said = said || (f.severity == ReviewFinding::Note && f.message.contains(QStringLiteral("can't open this show"))
                        && f.message.contains(QStringLiteral("Hazer")));
    QVERIFY(said);
    // This build opens it again, the list with it, and knows its root.
    m_app->clearDocument();
    QVERIFY(QLCFile::showLoadRefusal(path).isEmpty());
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    QVERIFY(m_app->m_showRootNew);
    k = m_app->doc()->outputRuleKeeper();
    Fixture *back = nullptr;
    for (Fixture *f : m_app->doc()->fixtures())
        if (f->name() == QLatin1String("Hazer"))
            back = f;
    QVERIFY(back != nullptr);
    k->rebuild();
    QCOMPARE(k->spottersOf(back->id()), QList<quint32>({ k->spotterId(QStringLiteral("LSO")) }));
    // The last such list gone: the usual root again.
    QVERIFY(k->setSpottersOf(back->id(), { OutputRuleKeeper::kBoardOperator }));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    text = fileText(path);
    QVERIFY2(text.contains(QStringLiteral("<Workspace ")) && !text.contains(QStringLiteral("ShowWorkspace"))
                 && !text.contains(QStringLiteral("MinVersion")),
             qPrintable(text.left(400)));
    QVERIFY(olderBuildOpens(text));
    QVERIFY(!m_app->m_showRootNew);
    m_app->clearDocument();
}

void FooterSave_Test::aShowNeedingANewerReleaseIsRefused()
{
    const QString own = QStringLiteral(QLCCONSOLE_VERSION);
    // The rule: release numbers only, a "-rc1" suffix read as its numbers (N4).
    QVERIFY(QLCFile::compareVersions(QStringLiteral("0.5.3"), QStringLiteral("0.5.10")) < 0);
    QVERIFY(QLCFile::compareVersions(QStringLiteral("0.6"), QStringLiteral("0.6.0")) == 0);
    QVERIFY(QLCFile::compareVersions(QStringLiteral("0.5.3-rc1"), QStringLiteral("0.5.3")) == 0);
    QVERIFY(QLCFile::compareVersions(QStringLiteral("0.5.3-rc1"), QStringLiteral("0.5.2")) > 0);
    QVERIFY(QLCFile::isReleaseVersion(QStringLiteral("0.6.0-rc1")));
    QVERIFY(!QLCFile::isReleaseVersion(QStringLiteral("v0.6")));
    QVERIFY(!QLCFile::isReleaseVersion(QStringLiteral("next")));
    QVERIFY(QLCFile::loadRefusal(QString(), QStringLiteral("0.5.3")).isEmpty());          // none named
    QVERIFY(QLCFile::loadRefusal(QStringLiteral("0.5.3"), QStringLiteral("0.5.3")).isEmpty());
    QVERIFY(QLCFile::loadRefusal(QStringLiteral("0.5.2"), QStringLiteral("0.5.3")).isEmpty());
    QVERIFY(!QLCFile::loadRefusal(QStringLiteral("0.5.4"), QStringLiteral("0.5.3")).isEmpty());
    // Fails closed (review S1): a version it can't read is refused.
    for (const char *bad : { "v0.6", "next", "0.6.x", "?" })
        QVERIFY2(!QLCFile::loadRefusal(QLatin1String(bad), QStringLiteral("0.5.3")).isEmpty(), bad);
    // What a show on the newer root writes: never above this build's own release.
    QVERIFY(QLCFile::compareVersions(QLCFile::newWorkspaceMinVersion(), own) <= 0);
    QVERIFY(QLCFile::loadRefusal(QLCFile::newWorkspaceMinVersion(), own).isEmpty());

    auto write = [this](const QString &name, const QString &rootAttrs, bool creator) {
        const QString path = m_dir.filePath(name);
        QFile f(path);
        if (f.open(QIODevice::WriteOnly))
            f.write(QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE Workspace>\n"
                                   "<ShowWorkspace xmlns=\"http://www.qlcplus.org/Workspace\"%1>\n%2"
                                   " <Engine/>\n</ShowWorkspace>\n")
                        .arg(rootAttrs, creator ? QStringLiteral(" <Creator><Name>qlcconsole</Name>"
                                                                 "<Version>4.14.4+qlcconsole.1</Version></Creator>\n")
                                                : QString())
                        .toUtf8());
        return path;
    };
    // Above this release, with or without a Creator (S1: no build ids, no escape).
    const QString future = write(QStringLiteral("future.qxw"), QStringLiteral(" MinVersion=\"99.1\""), true);
    const QString bare = write(QStringLiteral("future-bare.qxw"), QStringLiteral(" MinVersion=\"99.1\""), false);
    const QString garbled = write(QStringLiteral("garbled.qxw"), QStringLiteral(" MinVersion=\"next\""), true);
    const QString empty = write(QStringLiteral("empty.qxw"), QStringLiteral(" MinVersion=\"\""), true);
    for (const QString &path : { future, bare, garbled, empty })
        QVERIFY2(!QLCFile::showLoadRefusal(path).isEmpty(), qPrintable(path));
    QVERIFY(QLCFile::showLoadRefusal(future).contains(QStringLiteral("99.1")));
    QVERIFY(QLCFile::showLoadRefusal(future).contains(own));

    // Refused before the show on the desk is cleared (N2), and said.
    m_app->clearDocument();
    Fixture *keep = new Fixture(m_app->doc());
    keep->setName(QStringLiteral("Keep me"));
    keep->setChannels(1);
    QVERIFY(m_app->doc()->addFixture(keep));
    const bool wasNoGui = m_app->m_noGui;
    m_app->m_noGui = true;
    QVERIFY(m_app->refuseNewerShow(future));
    QVERIFY(m_app->m_loadRefusal.contains(QStringLiteral("99.1")));
    m_app->m_loadRefusal.clear();
    QCOMPARE(m_app->doc()->fixtures().size(), 1);
    // A web-access upload (S2): refused before anything is cleared.
    QFile f(future);
    QVERIFY(f.open(QIODevice::ReadOnly));
    m_app->slotLoadDocFromMemory(QString::fromUtf8(f.readAll()));
    QCOMPARE(m_app->doc()->fixtures().size(), 1);
    QVERIFY(m_app->m_loadRefusal.contains(QStringLiteral("99.1")));
    QVERIFY(m_app->m_viewNoticeText->text().contains(QStringLiteral("99.1")));
    m_app->m_loadRefusal.clear();
    // Import (S2): not read at all.
    QString err;
    QVERIFY(m_app->loadScratchDoc(future, err) == nullptr);
    QVERIFY2(err.contains(QStringLiteral("99.1")), qPrintable(err));
    m_app->m_noGui = wasNoGui;
    // loadXML itself refuses too, and a refusal is cleared after it is said (N1).
    QCOMPARE(m_app->loadXML(future), QFile::ReadError);
    QVERIFY(!m_app->m_loadRefusal.isEmpty());
    m_app->m_loadRefusal.clear();
    // The same show needing only this release: it opens.
    const QString fine = write(QStringLiteral("fine.qxw"), QStringLiteral(" MinVersion=\"%1\"").arg(own), true);
    QVERIFY(QLCFile::showLoadRefusal(fine).isEmpty());
    QCOMPARE(m_app->loadXML(fine), QFile::NoError);
    QVERIFY(m_app->m_loadRefusal.isEmpty());
    m_app->clearDocument();
}

void FooterSave_Test::aBurstOnAPhoneListIsTheQ421Question()
{
    /* Board Q421 B: any hazard, Burst or Running, whose spotters are not
       the Board operator alone keeps 0.5.0-0.5.2 out (they have no hazard
       arming and would fire it on its cue, ungated); one on the Board
       operator alone keeps the usual root, and Save says what that means. */
    QCOMPARE(bool(OutputRuleKeeper::kEveryHazardKeepsOlderBuildsOut), false);
    m_app->clearDocument();
    m_app->m_ungatedWarned = false;
    Doc *doc = m_app->doc();
    Fixture *jet = new Fixture(doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    QVERIFY(doc->addFixture(jet));
    OutputRuleKeeper *k = doc->outputRuleKeeper();
    k->rebuild();
    QVERIFY(k->isBurstHazard(jet->id()));
    const QString path = m_dir.filePath(QStringLiteral("jet.qlcc"));
    // On the Board operator alone: <Workspace>, and the warning, once a session.
    m_app->hideViewNotice();
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QString text = fileText(path);
    QVERIFY2(text.contains(QStringLiteral("<Workspace ")) && !text.contains(QStringLiteral("ShowWorkspace")),
             qPrintable(text.left(300)));
    QVERIFY(olderBuildOpens(text));
    QVERIFY(m_app->m_viewNotice->isVisibleTo(m_app));
    QCOMPARE(m_app->m_viewNoticeText->text(),
             QStringLiteral("qlcconsole 0.5.2 and older open this show and play its hazards on their cues "
                            "with no hold or arm."));
    m_app->hideViewNotice();
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QVERIFY(!m_app->m_viewNotice->isVisibleTo(m_app));
    /* As a .qxw (QLC+ 4's file type): the warning names QLC+ 4 too, and is
       not covered by the .qxw notice that follows it (review Q1, N-b). */
    m_app->m_ungatedWarned = false;
    const QString qxw = m_dir.filePath(QStringLiteral("jet.qxw"));
    QCOMPARE(m_app->saveXML(qxw), QFile::NoError);
    QVERIFY(olderBuildOpens(fileText(qxw)));
    QVERIFY(m_app->m_viewNotice->isVisibleTo(m_app));
    QVERIFY2(m_app->m_viewNoticeText->text().contains(
                 QStringLiteral("QLC+ 4 and qlcconsole 0.5.2 and older open this show and play its hazards on their "
                                "cues with no hold or arm.")),
             qPrintable(m_app->m_viewNoticeText->text()));
    QVERIFY(m_app->m_ungatedWarned);
    m_app->hideViewNotice();
    // Show Review says it too, once cues fire the jet.
    Scene *blast = new Scene(doc);
    blast->setName(QStringLiteral("Blast"));
    blast->setValue(jet->id(), 0, 255);
    doc->addFunction(blast);
    ShowReview::Options o;
    o.checks = QStringList() << QStringLiteral("FIX-22");
    o.record = false;
    bool said = false;
    for (const ReviewFinding &f : doc->showReview()->run(o).findings)
        said = said || (f.severity == ReviewFinding::Note
                        && f.message.contains(QStringLiteral("0.5.2 and older open this show")));
    QVERIFY(said);
    // On [Stage manager] (a Burst, a phone): <ShowWorkspace>, older builds refused.
    const quint32 sm = k->addSpotter(QStringLiteral("Stage manager"));
    QVERIFY(k->setSpottersOf(jet->id(), { sm }));
    QVERIFY(k->olderBuildsMustNotOpen(jet, { sm }));
    QCOMPARE(k->hazardsOlderBuildsCannotHonour(), QStringList({ QStringLiteral("CO2 jet") }));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    text = fileText(path);
    QVERIFY2(text.contains(QStringLiteral("<ShowWorkspace ")), qPrintable(text.left(300)));
    QVERIFY(!olderBuildOpens(text));
    // A mixed list, and nobody: the same.
    QVERIFY(k->olderBuildsMustNotOpen(jet, { OutputRuleKeeper::kBoardOperator, sm }));
    QVERIFY(k->olderBuildsMustNotOpen(jet, {}));
    // A light never counts.
    Fixture *par = new Fixture(doc);
    par->setName(QStringLiteral("Par 1"));
    par->setChannels(1);
    par->setAddress(5);
    QVERIFY(doc->addFixture(par));
    QVERIFY(!k->olderBuildsMustNotOpen(par, { sm }));
    QVERIFY(k->setSpottersOf(par->id(), { sm }));
    QVERIFY(!k->hazardsOlderBuildsCannotHonour().contains(QStringLiteral("Par 1")));
    m_app->clearDocument();
}

void FooterSave_Test::aVenuePinNotWrittenKeepsTheShowUnsavedAfterSave()
{
    Doc *doc = m_app->doc();
    {
        // A show never saved owes its venues to its first save: no "could not be written".
        m_app->clearDocument();
        VenueCorrections *fresh = doc->programmer()->venueCorrections();
        fresh->m_rewriteUnsaved = true;
        QVERIFY(m_app->venuePinsOwedReason().isEmpty());
        QCOMPARE(m_app->closePromptMessage(QStringLiteral("Save?")), QStringLiteral("Save?"));
        fresh->m_rewriteUnsaved = false;
    }
    const QString path = m_dir.filePath(QStringLiteral("VenuePin.qlcc"));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    VenueCorrections *v = doc->programmer()->venueCorrections();
    const QString a = v->addVenue(QStringLiteral("Lincoln HS"));
    QVERIFY(v->setActiveVenue(a));
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(QStringLiteral("Glitter Box"));
    def->setType(QLCFixtureDef::Effect);
    QLCChannel *ch = new QLCChannel();
    ch->setName(QStringLiteral("Output"));
    ch->setGroup(QLCChannel::Intensity);
    def->addChannel(ch);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("1ch"));
    mode->insertChannel(ch, 0);
    def->addMode(mode);
    doc->fixtureDefCache()->addFixtureDef(def);
    Fixture *house = new Fixture(doc);
    house->setName(QStringLiteral("House glitter"));
    house->setFixtureDefinition(def, mode);
    house->setAddress(70);
    house->setOwner(RigOwner::House);
    QVERIFY(doc->addFixture(house));
    QVERIFY(v->recordRig());
    QVERIFY(v->save());
    OutputRuleKeeper *k = doc->outputRuleKeeper();
    OutputRuleKeeper::HazardType row = OutputRuleKeeper::newTypeFor(house);
    row.limitMs = 400;
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    // The venues file can no longer be written (a folder where it was).
    QVERIFY(QFile::remove(v->filePath()));
    QVERIFY(QDir().mkdir(v->filePath()));
    auto back = qScopeGuard([v]() { QDir().rmdir(v->filePath()); });
    QVERIFY(!k->setHazardTypes({}, k->hazardTypesGeneration()));   // refused, its copy pinned in memory
    QVERIFY(v->hasUnsavedRewrites());
    // File ▸ Save, as a Close's "Save?" runs it: the show is still unsaved right after.
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QVERIFY(doc->isModified());
    // The close prompt names why, and what closing without saving loses.
    const QString prompt = m_app->closePromptMessage(QStringLiteral("Save the show?"));
    QVERIFY2(prompt.contains(QStringLiteral("could not be written")) && prompt.contains(QStringLiteral("loses them")),
             qPrintable(prompt));
    QVERIFY(!m_app->venuePinsOwedReason().isEmpty());
    // File ▸ Save keeps the recovery copy while something stays unsaved.
    m_app->slotAutosave();
    const QString copy = m_app->autosaveFilePath();
    QVERIFY(QFile::exists(copy));
    m_app->slotFileSave();
    QCOMPARE(m_app->autosaveFilePath(), copy);
    // Written again: made from the show as just saved, so the next open doesn't call it older work.
    QCOMPARE(RecoveryCopy::read(copy).base, QLCFile::fingerprint(path));
    QFile::remove(copy);
    m_app->clearDocument();
}

