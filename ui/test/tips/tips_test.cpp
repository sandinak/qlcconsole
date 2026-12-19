/*
  Q Light Controller Plus - Unit test
  tips_test.cpp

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
#include <QPushButton>
#include <QToolButton>
#include <QTreeWidget>
#include <QStatusBar>
#include <QSettings>
#include <QFileInfo>
#include <QAction>
#include <QBuffer>
#include <QLabel>
#include <QMenu>
#include <QFile>
#include <QSet>
#include <QtTest>

#include "tips_test.h"
#include "tips.h"
#include "tipchip.h"
#include "tipsdialog.h"
#include "showlevel.h"
#include "teachingsettings.h"
#include "inputoutputmap.h"
#include "doc.h"

void Tips_Test::initTestCase()
{
    m_doc = new Doc(this);
    Tips::instance()->setDoc(m_doc);
    m_bar = new QStatusBar();
    m_chip = new TipChip(m_bar);
    m_bar->addWidget(m_chip);
    m_bar->resize(1000, 30);
    m_bar->show();
}

void Tips_Test::init()
{
    Tips *tips = Tips::instance();
    m_chip->withdraw();
    tips->showAgain();
    QSettings().remove(QStringLiteral("tips/enabled"));
    tips->setTestMode(true, true);
    tips->resetTiming();
    tips->setBusyCheck(nullptr);
    m_doc->setMode(Doc::Design);
    m_doc->teachingSettings()->reset();
    ShowLevel::instance()->resetForShow();
    ShowLevel::instance()->setLevel(ShowLevel::Standard);
    m_doc->inputOutputMap()->setRehearsalHold(false);
}

void Tips_Test::cleanup()
{
    m_chip->withdraw();
}

void Tips_Test::cleanupTestCase()
{
    Tips::instance()->showAgain();
    Tips::instance()->setDoc(nullptr);
    delete m_bar;
    m_bar = nullptr;
}

TipChip *Tips_Test::showOne(const QString &id)
{
    if (!Tips::instance()->trigger(id))
        return nullptr;
    return m_chip;
}

void Tips_Test::everyTipIsComplete()
{
    QSet<QString> ids;
    const QList<Tips::Tip> rows = Tips::rows();
    QVERIFY(rows.size() >= 6);
    for (const Tips::Tip &t : rows)
    {
        QVERIFY2(!t.id.isEmpty(), "a tip with no id");
        QVERIFY2(!ids.contains(t.id), qPrintable(QStringLiteral("two tips are called %1").arg(t.id)));
        ids.insert(t.id);
        QVERIFY2(!t.text.isEmpty() && t.text.size() <= Tips::maxLength(),
                 qPrintable(QStringLiteral("%1: %2 characters").arg(t.id).arg(t.text.size())));
        QVERIFY2(!t.levels.isEmpty(), qPrintable(t.id + QStringLiteral(" is for no level")));
        const QString page = t.helpTopic.section(QLatin1Char('#'), 0, 0);
        QVERIFY2(QFileInfo::exists(QStringLiteral(QLC_FEATURES_DIR) + QLatin1Char('/') + page),
                 qPrintable(QStringLiteral("%1: no Help page %2").arg(t.id, page)));
        QCOMPARE(Tips::row(t.id).text, t.text);
    }
}

void Tips_Test::theHelpListsEveryTip()
{
    QFile f(QStringLiteral(QLC_TIPS_HELP));
    QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString help = QString::fromUtf8(f.readAll());
    const int at = help.indexOf(QStringLiteral("\n## Tips"));
    QVERIFY2(at >= 0, "getting-started.md has no Tips section");
    const QString section = help.mid(at, help.indexOf(QStringLiteral("\n## "), at + 5) - at);
    for (const Tips::Tip &t : Tips::rows())
    {
        // Past its first word: the undo tip starts with this computer's keys.
        const QString words = t.text.section(QLatin1Char(' '), 1);
        QVERIFY2(section.contains(words),
                 qPrintable(QStringLiteral("the Help's Tips section doesn't list: %1").arg(t.text)));
    }
}

void Tips_Test::aTriggerInDesignShowsTheTip()
{
    QSignalSpy shown(Tips::instance(), &Tips::tipShown);
    QVERIFY(Tips::instance()->whyNot(Tips::f1Help()).isEmpty());
    QVERIFY(showOne(Tips::f1Help()) != nullptr);
    QCOMPARE(shown.count(), 1);
    QVERIFY(m_chip->isVisible());
    QCOMPARE(m_chip->tipId(), Tips::f1Help());
    QCOMPARE(m_chip->text(), Tips::row(Tips::f1Help()).text);
    QCOMPARE(Tips::instance()->current(), Tips::f1Help());
    // One at a time.
    QCOMPARE(Tips::instance()->whyNot(Tips::undoDelete()), QStringLiteral("showing"));
    // The chip never takes the keyboard.
    QCOMPARE(m_chip->focusPolicy(), Qt::NoFocus);
    QCOMPARE(m_chip->gotItButton()->focusPolicy(), Qt::NoFocus);

    // The UX review's shot (QLC_SHOT_DIR, check-all.sh --shots).
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
        m_bar->grab().save(dir + QStringLiteral("/tips-footer-chip.png"));
}

void Tips_Test::noTipInOperate()
{
    m_doc->setMode(Doc::Operate);
    for (const Tips::Tip &t : Tips::rows())
    {
        ShowLevel::instance()->setLevel(t.levels.first());
        QCOMPARE(Tips::instance()->whyNot(t.id), QStringLiteral("operate"));
        QVERIFY(!Tips::instance()->trigger(t.id));
    }
    QVERIFY(!m_chip->isVisible());
}

void Tips_Test::noTipInARehearsal()
{
    m_doc->inputOutputMap()->setRehearsalHold(true);
    QCOMPARE(Tips::instance()->whyNot(Tips::f1Help()), QStringLiteral("rehearsal"));
    QVERIFY(!Tips::instance()->trigger(Tips::f1Help()));
    m_doc->inputOutputMap()->setRehearsalHold(false);
}

void Tips_Test::aTipGoesWhenOperateStarts()
{
    QVERIFY(showOne(Tips::f1Help()) != nullptr);
    QVERIFY(m_chip->isVisible());
    m_doc->setMode(Doc::Operate);
    QVERIFY2(!m_chip->isVisible(), "a tip stayed up in Operate");
    QVERIFY(Tips::instance()->current().isEmpty());
    QVERIFY2(!Tips::instance()->isSeen(Tips::f1Help()), "a tip put away by Operate counted as seen");

    // A rehearsal starting puts it away too, at the next tick.
    m_doc->setMode(Doc::Design);
    QVERIFY(showOne(Tips::f1Help()) != nullptr);
    m_doc->inputOutputMap()->setRehearsalHold(true);
    m_chip->tick(1000, true);
    QVERIFY(!m_chip->isVisible());
    m_doc->inputOutputMap()->setRehearsalHold(false);
}

void Tips_Test::gotItSticks()
{
    QVERIFY(showOne(Tips::f1Help()) != nullptr);
    m_chip->gotItButton()->click();
    QVERIFY(!m_chip->isVisible());
    QVERIFY(Tips::instance()->current().isEmpty());
    // In the settings, where a restart finds it: not just in memory.
    QCOMPARE(QSettings().value(QStringLiteral("tips/seen/") + Tips::f1Help()).toBool(), true);
    QCOMPARE(Tips::instance()->whyNot(Tips::f1Help()), QStringLiteral("seen"));
    for (int i = 0; i < 3; ++i)
        QVERIFY2(!Tips::instance()->trigger(Tips::f1Help()), "a tip showed again after Got It");
}

void Tips_Test::tenSecondsInFrontIsSeen()
{
    QVERIFY(showOne(Tips::f1Help()) != nullptr);
    m_chip->tick(30000, false);          // in the background: not read
    QVERIFY(!Tips::instance()->isSeen(Tips::f1Help()));
    m_chip->tick(9000, true);
    QVERIFY(!Tips::instance()->isSeen(Tips::f1Help()));
    m_chip->tick(1000, true);
    QVERIFY(Tips::instance()->isSeen(Tips::f1Help()));
    QVERIFY(m_chip->isVisible());
    m_chip->tick(TipChip::lifeMs(), false);
    QVERIFY2(!m_chip->isVisible(), "a tip stayed past its minute");

    // Up a minute but never in front: it goes, and comes back next time.
    QVERIFY(showOne(Tips::undoDelete()) != nullptr);
    m_chip->tick(TipChip::lifeMs(), false);
    QVERIFY(!m_chip->isVisible());
    QVERIFY(!Tips::instance()->isSeen(Tips::undoDelete()));
    QVERIFY(Tips::instance()->whyNot(Tips::undoDelete()).isEmpty());
}

void Tips_Test::dontShowThisTipTurnsOneOff()
{
    QVERIFY(showOne(Tips::f1Help()) != nullptr);
    QAction *dont = m_chip->moreMenu()->findChild<QAction *>(QStringLiteral("tipDontShow"));
    QVERIFY(dont != nullptr);
    dont->trigger();
    QVERIFY(!m_chip->isVisible());
    QVERIFY(Tips::isOff(Tips::f1Help()));
    QCOMPARE(Tips::instance()->whyNot(Tips::f1Help()), QStringLiteral("tip off"));
    // The others still show.
    QVERIFY(Tips::instance()->whyNot(Tips::undoDelete()).isEmpty());
}

void Tips_Test::turnOffTipsStopsAll()
{
    QSignalSpy active(Tips::instance(), &Tips::activeChanged);
    QVERIFY(showOne(Tips::f1Help()) != nullptr);
    QAction *off = m_chip->moreMenu()->findChild<QAction *>(QStringLiteral("tipTurnOff"));
    QVERIFY(off != nullptr);
    off->trigger();
    QVERIFY(!m_chip->isVisible());
    QVERIFY(!Tips::enabled());
    QCOMPARE(active.count(), 1);
    QCOMPARE(active.first().first().toBool(), false);
    QVERIFY2(m_bar->currentMessage().contains(QStringLiteral("View ▸ Tips")),
             qPrintable(m_bar->currentMessage()));
    for (const Tips::Tip &t : Tips::rows())
        QCOMPARE(Tips::instance()->whyNot(t.id), QStringLiteral("off"));

    // On again (View ▸ Tips, Settings): they show.
    Tips::instance()->setEnabled(true);
    QVERIFY(Tips::instance()->whyNot(Tips::undoDelete()).isEmpty());
}

void Tips_Test::showTipsAgainBringsThemBack()
{
    QSettings s;
    Tips::instance()->setSeen(Tips::f1Help());
    Tips::instance()->setOff(Tips::undoDelete(), true);
    s.setValue(QStringLiteral("surfaces/declined/X-Touch"), true);
    s.setValue(QStringLiteral("thisComputersDesk/neverOfferMove"), QStringList { QStringLiteral("/a/show.qlcc") });
    s.setValue(QStringLiteral("stockNoticeOff"), QStringList { QStringLiteral("/a/show.qxw") });
    s.setValue(QStringLiteral("controlsurfaces/labelstrips/X-Touch"), true);
    s.setValue(QStringLiteral("thisComputersDesk/other"), 7);        // not an offer: stays
    s.setValue(QStringLiteral("surfaces/seen/X-Touch"), true);       // not a Never: stays

    QVERIFY(Tips::instance()->showAgain() >= 6);

    QVERIFY(Tips::instance()->whyNot(Tips::f1Help()).isEmpty());
    QVERIFY(Tips::instance()->whyNot(Tips::undoDelete()).isEmpty());
    QVERIFY(!s.contains(QStringLiteral("surfaces/declined/X-Touch")));
    QVERIFY(!s.contains(QStringLiteral("thisComputersDesk/neverOfferMove")));
    QVERIFY(!s.contains(QStringLiteral("stockNoticeOff")));
    QVERIFY(!s.contains(QStringLiteral("controlsurfaces/labelstrips/X-Touch")));
    QCOMPARE(s.value(QStringLiteral("thisComputersDesk/other")).toInt(), 7);
    QVERIFY(s.value(QStringLiteral("surfaces/seen/X-Touch")).toBool());
    s.remove(QStringLiteral("thisComputersDesk/other"));
    s.remove(QStringLiteral("surfaces/seen/X-Touch"));
}

void Tips_Test::aTipShowsOnlyAtItsLevels()
{
    ShowLevel *level = ShowLevel::instance();
    for (const Tips::Tip &t : Tips::rows())
    {
        for (ShowLevel::Level l : { ShowLevel::Student, ShowLevel::Standard, ShowLevel::Advanced })
        {
            level->setLevel(l);
            const QString why = Tips::instance()->whyNot(t.id);
            if (t.levels.contains(l))
                QVERIFY2(why.isEmpty(), qPrintable(t.id + QStringLiteral(": ") + why));
            else
                QCOMPARE(why, QStringLiteral("level"));
        }
    }
    // No Build tip for a student, whose level hides Build.
    QVERIFY(!Tips::row(Tips::buildIntro()).levels.contains(ShowLevel::Student));
    // Advanced gets only the few marked for it.
    level->setLevel(ShowLevel::Advanced);
    QVERIFY(Tips::instance()->whyNot(Tips::tabWindow()).isEmpty());
    QCOMPARE(Tips::instance()->whyNot(Tips::cueRightClick()), QStringLiteral("level"));
}

void Tips_Test::theGapAndTheQuietStartHold()
{
    Tips *tips = Tips::instance();
    tips->setTestMode(true, false);
    tips->resetTiming();
    tips->showOpened();
    QCOMPARE(tips->whyNot(Tips::f1Help()), QStringLiteral("quiet start"));

    tips->resetTiming();                   // the show opened long ago
    QVERIFY(showOne(Tips::f1Help()) != nullptr);
    m_chip->gotIt();
    QCOMPARE(tips->whyNot(Tips::undoDelete()), QStringLiteral("gap"));
    QVERIFY(!tips->trigger(Tips::undoDelete()));
    tips->setTestMode(true, true);
}

void Tips_Test::noTipWhenBusyOrHeadless()
{
    Tips *tips = Tips::instance();
    bool busy = true;
    tips->setBusyCheck([&busy]() { return busy; });
    QCOMPARE(tips->whyNot(Tips::f1Help()), QStringLiteral("busy"));
    busy = false;
    QVERIFY(tips->whyNot(Tips::f1Help()).isEmpty());
    tips->setBusyCheck(nullptr);

    // This program runs offscreen: nobody to read a tip.
    tips->setTestMode(false, true);
    QCOMPARE(tips->whyNot(Tips::f1Help()), QStringLiteral("headless"));
    tips->setTestMode(true, true);
}

void Tips_Test::aTeachingShowCanTurnTipsOn()
{
    Tips *tips = Tips::instance();
    TeachingSettings *teach = m_doc->teachingSettings();
    tips->setEnabled(false);
    QCOMPARE(tips->whyNot(Tips::f1Help()), QStringLiteral("off"));

    QSignalSpy active(tips, &Tips::activeChanged);
    teach->setEnabled(true);
    teach->setTipsForStudents(true);
    ShowLevel::instance()->setLevel(ShowLevel::Student);
    QVERIFY(tips->forcedOn());
    QVERIFY(tips->active());
    QVERIFY(active.count() >= 1);
    QVERIFY(tips->whyNot(Tips::cueRightClick()).isEmpty());

    // No Turn Off Tips: a line saying the instructor turned them on.
    QVERIFY(showOne(Tips::cueRightClick()) != nullptr);
    QVERIFY(m_chip->moreMenu()->findChild<QAction *>(QStringLiteral("tipInstructorOn")) != nullptr);
    QVERIFY(m_chip->moreMenu()->findChild<QAction *>(QStringLiteral("tipTurnOff")) == nullptr);
    m_chip->gotIt();

    // Seen per show file: the next class's copy gets it fresh.
    tips->showOpened(QStringLiteral("/class/a/show.qlcc"));
    tips->resetTiming();
    QVERIFY(tips->whyNot(Tips::cueRightClick()).isEmpty());
    tips->setSeen(Tips::cueRightClick());
    QCOMPARE(tips->whyNot(Tips::cueRightClick()), QStringLiteral("seen"));
    tips->showOpened(QStringLiteral("/class/b/show.qlcc"));
    tips->resetTiming();
    QVERIFY(tips->whyNot(Tips::cueRightClick()).isEmpty());
    // ...and this computer's own seen list is untouched.
    QVERIFY(!QSettings().contains(QStringLiteral("tips/seen/") + Tips::cueRightClick()));

    // Saved with the show, Tips="1", and read back.
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    {
        QXmlStreamWriter w(&buf);
        w.writeStartDocument();
        teach->saveXML(&w);
        w.writeEndDocument();
    }
    QVERIFY2(buf.data().contains("Tips=\"1\""), buf.data().constData());
    teach->reset();
    QVERIFY(!teach->tipsForStudents());
    QXmlStreamReader r(buf.data());
    QVERIFY(r.readNextStartElement());
    teach->loadXML(r);
    QVERIFY(teach->tipsForStudents());

    // Off in a show that is not Teaching.
    teach->setEnabled(false);
    QVERIFY(!tips->forcedOn());
    tips->showOpened();
    teach->reset();
}

void Tips_Test::allTipsTurnsOneOff()
{
    TipsDialog dlg;
    QTreeWidget *list = dlg.list();
    QCOMPARE(list->topLevelItemCount(), Tips::rows().size());
    QTreeWidgetItem *item = nullptr;
    for (int i = 0; i < list->topLevelItemCount(); ++i)
        if (list->topLevelItem(i)->data(TipsDialog::TipColumn, Qt::UserRole).toString() == Tips::undoDelete())
            item = list->topLevelItem(i);
    QVERIFY(item != nullptr);
    QCOMPARE(item->checkState(TipsDialog::TipColumn), Qt::Checked);
    QVERIFY(dlg.findChild<QPushButton *>(QStringLiteral("tipsShowMe_") + Tips::undoDelete()) != nullptr);
    item->setCheckState(TipsDialog::TipColumn, Qt::Unchecked);
    QVERIFY(Tips::isOff(Tips::undoDelete()));
    item->setCheckState(TipsDialog::TipColumn, Qt::Checked);
    QVERIFY(!Tips::isOff(Tips::undoDelete()));
}

QTEST_MAIN(Tips_Test)
