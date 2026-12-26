/*
  Q Light Controller Plus - Test Unit
  channelsselection_test.cpp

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

/* Channel Behaviour & Modifiers on a real rig. It made a combo box and a
   button for every channel before it opened: over a minute for his show's
   26,463 (2026-12-23). Counted here, not timed: timings() prints the times
   for the show in QLC_CHSEL_SHOW. */

#include <QtTest>
#include <QComboBox>
#include <QDir>
#include <QPushButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QElapsedTimer>
#include <QHeaderView>
#include <QScrollBar>
#include <QToolButton>
#include <QTemporaryDir>
#include <QTimer>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "channelsselection.h"
#include "channelmodifiereditor.h"
#undef protected
#undef private

#include "channelmodifier.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcmodifierscache.h"
#include "windowspace.h"
#include "doc.h"
#include "fixture.h"
#include "channelsselection_test.h"

// The columns, as channelsselection.cpp numbers them
enum { ColCanFade = 2, ColBehaviour = 3, ColModifier = 4 };

namespace
{
int widgets(ChannelsSelection &cfg)
{
    return int(cfg.m_channelsTree->viewport()->findChildren<QComboBox *>().count()
               + cfg.m_channelsTree->viewport()->findChildren<QPushButton *>().count());
}

/** Let the queued work, and the widgets deleted later, go through. */
void settle()
{
    QTest::qWait(20);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/** The first channel row on screen without its combo box and button, or how
 *  many rows on screen have them. */
QString visibleRows(ChannelsSelection &cfg, int *count)
{
    QTreeWidget *tree = cfg.m_channelsTree;
    *count = 0;
    for (QTreeWidgetItem *it = tree->itemAt(0, 0);
         it != nullptr && tree->visualItemRect(it).top() < tree->viewport()->height();
         it = tree->itemBelow(it))
    {
        if (it->parent() == nullptr || it->parent()->parent() == nullptr)
            continue;
        if (tree->itemWidget(it, ColBehaviour) == nullptr || tree->itemWidget(it, ColModifier) == nullptr)
            return it->parent()->text(0) + " / " + it->text(0);
        ++*count;
    }
    return QString();
}

/** All the fixtures of the type (and mode) that is patched most. */
QList<Fixture *> mostUsedType(Doc *doc)
{
    QHash<QString, QList<Fixture *>> byMode;
    QList<Fixture *> best;
    for (Fixture *f : doc->fixtures())
    {
        if (!f->isPatched() || f->fixtureMode() == nullptr || f->channels() < 6)
            continue;
        QList<Fixture *> &l = byMode[f->fixtureDef()->name() + "|" + f->fixtureMode()->name()];
        l << f;
        if (l.size() > best.size())
            best = l;
    }
    return best;
}
} // namespace

void ChannelsSelection_Test::initTestCase()
{
    m_app = new App();
    m_app->init();
    m_app->resize(1440, 900);
    m_app->show();
    QString src = qEnvironmentVariable("QLC_CHSEL_SHOW");
    if (src.isEmpty())
        src = QStringLiteral(CHANNELSSELECTION_WORKSPACES "DanceHysteria-0.1.qlcc");
    QTemporaryDir dir;
    const QString copy = dir.filePath(QFileInfo(src).fileName());
    QVERIFY2(QFile::copy(src, copy), qPrintable(src));
    QTimer closer;
    closer.setInterval(50);
    connect(&closer, &QTimer::timeout, []() {
        if (QDialog *d = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
            d->reject();
    });
    closer.start();
    m_app->clearDocument();
    QCOMPARE(m_app->loadXML(copy), QFile::NoError);
    QTest::qWait(300);
    QVERIFY(m_app->doc()->fixtures().count() > 200);
}

void ChannelsSelection_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
}

void ChannelsSelection_Test::onlyTheRowsOnScreenHaveWidgets()
{
    ChannelsSelection cfg(m_app->doc(), m_app, ChannelsSelection::ConfigurationMode);
    cfg.resize(900, 600);
    cfg.expandFixture(mostUsedType(m_app->doc()).first()->id());
    cfg.show();
    settle();
    int rows = 0;
    QString bare = visibleRows(cfg, &rows);
    QVERIFY2(bare.isEmpty(), qPrintable(bare));
    QVERIFY(rows > 3);
    QCOMPARE(widgets(cfg), 2 * rows);
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
        cfg.grab().save(shots + "/channel-behaviour.png");

    cfg.findChild<QToolButton *>("treeExpandAll")->click();
    settle();
    QScrollBar *bar = cfg.m_channelsTree->verticalScrollBar();
    for (int i = 0; i <= 8; ++i)
    {
        bar->setValue(bar->maximum() * i / 8);
        settle();
        bare = visibleRows(cfg, &rows);
        QVERIFY2(bare.isEmpty(), qPrintable(bare));
        QVERIFY(rows > 0);
        QCOMPARE(widgets(cfg), 2 * rows);
    }

    // A taller window shows more rows: they have theirs too.
    cfg.resize(900, 900);
    settle();
    bare = visibleRows(cfg, &rows);
    QVERIFY2(bare.isEmpty(), qPrintable(bare));

    cfg.findChild<QToolButton *>("treeCollapseAll")->click();
    settle();
    QCOMPARE(widgets(cfg), 0);
}

void ChannelsSelection_Test::aChangeOffScreenIsKeptAndSaved()
{
    Doc *doc = m_app->doc();
    const QList<Fixture *> same = mostUsedType(doc);
    QVERIFY(same.size() > 1);
    Fixture *first = same.first();
    const quint32 ch = 3;
    const bool wasHTP = first->forcedHTPChannels().contains(int(ch))
        || (first->channel(ch)->group() == QLCChannel::Intensity && !first->forcedLTPChannels().contains(int(ch)));
    // The app finds its templates where it is installed, not in a build tree
    QVERIFY(doc->modifiersCache()->load(QDir(QLC_TEST_RESOURCE_ROOT "modifierstemplates"), true));
    const QString modifier = doc->modifiersCache()->templateNames().value(0);
    QVERIFY(!modifier.isEmpty());

    // What the others have, to see it untouched
    QHash<quint32, QString> before;
    auto state = [](Fixture *f) {
        QString s;
        QDebug(&s) << f->forcedHTPChannels() << f->forcedLTPChannels();
        for (quint32 c = 0; c < f->channels(); ++c)
            s += (f->channelCanFade(int(c)) ? "f" : "-")
                 + (f->channelModifier(c) ? f->channelModifier(c)->name() : QString());
        return s;
    };
    for (Fixture *f : doc->fixtures())
        before.insert(f->id(), state(f));

    ChannelsSelection cfg(doc, m_app, ChannelsSelection::ConfigurationMode);
    cfg.resize(900, 600);
    cfg.expandFixture(first->id());
    cfg.show();
    settle();
    QTreeWidget *tree = cfg.m_channelsTree;
    QTreeWidgetItem *row = tree->currentItem()->child(int(ch));
    cfg.m_applyAllCheck->setChecked(true);
    QComboBox *combo = qobject_cast<QComboBox *>(tree->itemWidget(row, ColBehaviour));
    QVERIFY(combo != nullptr);
    QCOMPARE(combo->currentText(), wasHTP ? QString("HTP") : QString("LTP"));
    combo->setCurrentIndex(wasHTP ? 1 : 0);

    // Its modifier, picked in the window its button opens
    QPushButton *button = qobject_cast<QPushButton *>(tree->itemWidget(row, ColModifier));
    QVERIFY(button != nullptr);
    QTimer::singleShot(50, this, [&]() {
        ChannelModifierEditor *ed = qobject_cast<ChannelModifierEditor *>(QApplication::activeModalWidget());
        if (ed == nullptr)
            return;
        for (QTreeWidgetItem *it : ed->m_templatesTree->findItems(modifier, Qt::MatchExactly))
            ed->m_templatesTree->setCurrentItem(it);
        ed->accept();
    });
    button->click();
    QCOMPARE(button->text(), modifier);

    // Away and back: the row's widgets are new, what they say is not.
    cfg.findChild<QToolButton *>("treeExpandAll")->click();
    settle();
    tree->verticalScrollBar()->setValue(tree->verticalScrollBar()->maximum());
    settle();
    QVERIFY(tree->itemWidget(row, ColBehaviour) == nullptr);
    tree->scrollToItem(row);
    settle();
    combo = qobject_cast<QComboBox *>(tree->itemWidget(row, ColBehaviour));
    button = qobject_cast<QPushButton *>(tree->itemWidget(row, ColModifier));
    QVERIFY(combo != nullptr && button != nullptr);
    QCOMPARE(combo->currentText(), wasHTP ? QString("LTP") : QString("HTP"));
    QVERIFY(combo->styleSheet().contains("red"));
    QCOMPARE(button->text(), modifier);

    cfg.accept();
    for (Fixture *f : doc->fixtures())
    {
        if (f->fixtureDef() != nullptr && f->fixtureDef()->name() == first->fixtureDef()->name())
            continue;
        QVERIFY2(state(f) == before.value(f->id()), qPrintable(f->name()));
    }
    for (Fixture *f : same)
    {
        const bool htp = f->forcedHTPChannels().contains(int(ch))
            || (f->channel(ch)->group() == QLCChannel::Intensity && !f->forcedLTPChannels().contains(int(ch)));
        QVERIFY2(htp != wasHTP, qPrintable(f->name()));
        QVERIFY2(f->channelModifier(ch) != nullptr, qPrintable(f->name()));
        QCOMPARE(f->channelModifier(ch)->name(), modifier);
    }
}

void ChannelsSelection_Test::theModifierWindowOpensOverThisOne()
{
    ChannelsSelection cfg(m_app->doc(), m_app, ChannelsSelection::ConfigurationMode);
    cfg.expandFixture(mostUsedType(m_app->doc()).first()->id());
    cfg.setModal(true);
    cfg.show();
    settle();
    QTreeWidgetItem *row = cfg.m_channelsTree->currentItem()->child(0);
    QPushButton *button = qobject_cast<QPushButton *>(cfg.m_channelsTree->itemWidget(row, ColModifier));
    QVERIFY(button != nullptr);
    const int before = WindowSpace::tiedCount();
    QWidget *parent = nullptr;
    int tied = -1;
    QTimer::singleShot(100, this, [&]() {
        QDialog *ed = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (ed == nullptr)
            return;
        parent = ed->parentWidget();
        tied = WindowSpace::tiedCount() - before;
        ed->reject();
    });
    button->click();
    QCOMPARE(parent, static_cast<QWidget *>(&cfg));
    QCOMPARE(tied, 1);
}

void ChannelsSelection_Test::timings()
{
    if (qEnvironmentVariableIsEmpty("QLC_CHSEL_SHOW"))
        QSKIP("prints how long each step takes: QLC_CHSEL_SHOW=/path/to/show.qlcc");
    Doc *doc = m_app->doc();
    int chans = 0;
    for (Fixture *f : doc->fixtures())
        chans += f->isPatched() ? int(f->channels()) : 0;
    const QList<Fixture *> same = mostUsedType(doc);
    qInfo("%d fixtures, %d channels, %d of one type", int(doc->fixtures().count()), chans, int(same.size()));
    QElapsedTimer t;
    t.start();
#define LAP(what) qInfo("%-34s %6lld ms", what, t.restart())
    ChannelsSelection *cfg = new ChannelsSelection(doc, m_app, ChannelsSelection::ConfigurationMode);
    LAP("build");
    cfg->expandFixture(same.first()->id());
    LAP("expandFixture");
    cfg->show();
    QCoreApplication::processEvents();
    cfg->grab();
    LAP("show + paint");
    QTreeWidgetItem *fi = cfg->m_channelsTree->currentItem();
    QTreeWidgetItem *ch = fi->child(3);
    cfg->m_applyAllCheck->setChecked(true);
    QCoreApplication::processEvents();
    LAP("tick apply to same type");
    QComboBox *cb = qobject_cast<QComboBox *>(cfg->m_channelsTree->itemWidget(ch, ColBehaviour));
    QVERIFY(cb);
    cb->setCurrentIndex(cb->currentIndex() ? 0 : 1);
    QCoreApplication::processEvents();
    cfg->grab();
    LAP("change behaviour, all of type");
    ch->setCheckState(ColCanFade, ch->checkState(ColCanFade) ? Qt::Unchecked : Qt::Checked);
    QCoreApplication::processEvents();
    cfg->grab();
    LAP("tick can fade, all of type");
    fi->setExpanded(false);
    QCoreApplication::processEvents();
    cfg->grab();
    LAP("collapse one fixture");
    fi->setExpanded(true);
    QCoreApplication::processEvents();
    cfg->grab();
    LAP("expand one fixture");
    cfg->findChild<QToolButton *>("treeExpandAll")->click();
    QCoreApplication::processEvents();
    cfg->grab();
    LAP("Expand All");
    QScrollBar *sb = cfg->m_channelsTree->verticalScrollBar();
    for (int i = 1; i <= 10; i++)
    {
        sb->setValue(sb->maximum() * i / 10);
        QCoreApplication::processEvents();
        cfg->grab();
    }
    LAP("scroll through, 10 steps");
    cfg->accept();
    QCoreApplication::processEvents();
    LAP("OK");
    delete cfg;
    LAP("close");
}

QTEST_MAIN(ChannelsSelection_Test)
