/*
  Q Light Controller Plus - Test Unit
  ptouchwalk_test.cpp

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

#include <QTreeWidgetItemIterator>
#include <QContextMenuEvent>
#include <QAbstractItemView>
#include <QTemporaryDir>
#include <QApplication>
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QComboBox>
#include <QMenuBar>
#include <QSettings>
#include <QPointer>
#include <QLabel>
#include <QTimer>
#include <QMenu>
#include <QFile>
#include <QDir>
#include <QWindow>
#include <QtTest>

#include <atomic>
#include <functional>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#undef protected
#undef private

#include "patchlabelsdialog.h"
#include "patchlistdialog.h"
#include "ptouchprinter.h"
#include "fixture.h"
#include "doc.h"

#include "ptouchwalk_test.h"

namespace
{

QString plain(QString text)
{
    return text.remove(QLatin1Char('&'));
}

/* The pictures (<tag>-NN-what.png) and what each step saw (<tag>-notes.txt)
   in QLC_SHOT_DIR; nothing is saved without it. */
struct Walk
{
    QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    QString tag;
    QStringList notes;
    QStringList wrong;
    int n = 0;

    explicit Walk(const QString &t) : tag(t)
    {
        if (!dir.isEmpty())
            QDir().mkpath(dir);
    }
    ~Walk()
    {
        QFile f(QDir(dir).filePath(tag + "-notes.txt"));
        if (!dir.isEmpty() && f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            f.write((notes.join('\n') + '\n').toUtf8());
    }
    void shot(const QString &what, QWidget *w)
    {
        const QString name = QString("%1-%2-%3.png").arg(tag).arg(++n, 2, 10, QLatin1Char('0')).arg(what);
        notes << QString("        [shot %1]").arg(name);
        if (!dir.isEmpty())
            w->grab().save(QDir(dir).filePath(name));
    }
    /** What a step says, and whether the screen agreed. */
    bool see(bool same, const QString &step, const QString &screen)
    {
        const QString line = QString("%1 | step: %2 | app: %3").arg(same ? "same  " : "DIFFER", step, screen);
        notes << line;
        qInfo().noquote() << line;
        if (!same)
            wrong << line;
        return same;
    }
};

/* @a act once @a ready, from whatever event loop is running by then: the
   dialogs of this walk open one inside the other, each with its own loop,
   so a step is set up before the click that opens its dialog. */
void when(QObject *owner, const std::function<bool()> &ready, const std::function<void()> &act)
{
    QTimer *t = new QTimer(owner);
    t->setInterval(30);
    QObject::connect(t, &QTimer::timeout, owner, [t, ready, act]() {
        if (!ready())
            return;
        t->stop();
        t->deleteLater();
        act();
    });
    t->start();
}

template <class T> T *shown()
{
    for (QWidget *w : QApplication::topLevelWidgets())
        if (T *d = qobject_cast<T *>(w))
            if (d->isVisible())
                return d;
    return nullptr;
}

QMessageBox *box(const char *name)
{
    QMessageBox *b = shown<QMessageBox>();
    return b != nullptr && b->objectName() == QLatin1String(name) ? b : nullptr;
}

/* Through the window system, as a hand's mouse moves (rdmwalk's pointTo:
   a menu ignores a click before the pointer has been anywhere). */
void pointTo(QWidget *w, const QPoint &pos)
{
    if (QWindow *win = w->window()->windowHandle())
        QTest::mouseMove(win, win->mapFromGlobal(w->mapToGlobal(pos)));
}

void click(QWidget *w)
{
    pointTo(w, w->rect().center());
    QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, w->rect().center());
}

/* The open menu: pictured, and @a item clicked where it is drawn. */
void pick(QObject *owner, Walk *walk, const QString &item, const QString &picture)
{
    when(owner, []() { return qobject_cast<QMenu *>(QApplication::activePopupWidget()) != nullptr; },
         [=]() {
             QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
             QStringList offered;
             QAction *hit = nullptr;
             for (QAction *a : menu->actions())
             {
                 if (a->isSeparator())
                     continue;
                 offered << plain(a->text());
                 if (plain(a->text()) == item && a->isEnabled())
                     hit = a;
             }
             walk->shot(picture, menu);
             if (!walk->see(hit != nullptr, QString("the menu offers %1").arg(item), offered.join(", ")))
             {
                 menu->close();
                 return;
             }
             const QPoint at = menu->actionGeometry(hit).center();
             pointTo(menu, at);
             QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, at);
         });
}

/* A list opened and the entry @a text clicked in it. */
bool choose(QComboBox *combo, const QString &text)
{
    const int row = combo->findText(text);
    if (row < 0)
        return false;
    click(combo);
    // A list ignores a click that may be the end of the one that opened it.
    QTest::qWait(QApplication::doubleClickInterval() + 100);
    QAbstractItemView *view = combo->view();
    const QModelIndex index = combo->model()->index(row, combo->modelColumn());
    view->scrollTo(index);
    const QPoint at = view->visualRect(index).center();
    pointTo(view->viewport(), at);
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QTest::qWait(100);
    return combo->currentText() == text;
}

/* A PT-P710BT's answers, with 12 mm tape in it. Its thread is the job's. */
std::atomic<int> s_pages(0);

QByteArray statusOf(int type)
{
    QByteArray b = QByteArray::fromHex("802042307630") + QByteArray(26, '\0');
    b[10] = char(12);
    b[11] = char(1);
    b[18] = char(type);
    return b;
}

class StandIn final : public PTouch::Link
{
public:
    bool open(QString *) override { return true; }
    bool write(const QByteArray &bytes) override
    {
        if (bytes == PTouch::statusRequest())
        {
            m_out += statusOf(PTouch::Reply);
            return true;
        }
        QThread::msleep(700);       // the tape runs
        ++s_pages;
        m_out += statusOf(PTouch::PhaseChange) + statusOf(PTouch::Completed);
        return true;
    }
    QByteArray read(int max, int ms) override
    {
        const QByteArray b = m_out.left(max);
        m_out.remove(0, b.size());
        if (b.isEmpty())
            QThread::msleep(ulong(qMin(ms, 5)));
        return b;
    }
    bool isThere() override { return true; }
    void close() override {}

private:
    QByteArray m_out;
};

void printerIs(bool usb, bool paired)
{
    PTouch::setLinkForTest([]() -> PTouch::Link * { return new StandIn; }, usb, paired);
}

} // namespace

/*********************************************************************
 * The walk
 *********************************************************************/

void PTouchWalk_Test::initTestCase()
{
    m_app = new App();
    m_app->init();
    m_app->resize(1440, 900);
    m_app->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_app));
    m_app->activateWindow();
    m_app->raise();

    const char *names[] = { "SL Spot", "Centre Wash", "SR Spot" };
    for (int i = 0; i < 3; ++i)
    {
        Fixture *f = new Fixture(m_app->doc());
        f->setName(QString::fromLatin1(names[i]));
        f->setUniverse(0);
        f->setAddress(quint32(i * 16));
        f->setChannels(8);
        QVERIFY(m_app->doc()->addFixture(f));
    }
}

void PTouchWalk_Test::cleanupTestCase()
{
    PTouch::setLinkForTest([]() -> PTouch::Link * { return nullptr; }, false);
    delete m_app;
    m_app = nullptr;
}

void PTouchWalk_Test::printALabel_data()
{
    QTest::addColumn<bool>("usb");
    QTest::addColumn<bool>("paired");
    QTest::addColumn<QString>("tape");
    QTest::addColumn<QString>("over");
    QTest::addColumn<QString>("says");

    QTest::newRow("usb") << true << false << "12 mm (TZe)" << "Over USB" << "Printed.";
    QTest::newRow("bluetooth") << false << true << "12 mm (TZe)" << "Over Bluetooth" << "Printed.";
    QTest::newRow("not-found-first") << false << false << "12 mm (TZe)" << "Over USB" << "Printed.";
    // The wrong tape is said before any is used.
    QTest::newRow("wrong-tape") << true << false << "24 mm (TZe)" << "Over USB" << "12 mm";
}

void PTouchWalk_Test::printALabel()
{
    QFETCH(bool, usb);
    QFETCH(bool, paired);
    QFETCH(QString, tape);
    QFETCH(QString, over);
    QFETCH(QString, says);

    printerIs(usb, paired);
    s_pages = 0;
    QSettings().remove(SETTINGS_PATCH_LABEL_SHEET);
    QSettings().remove(SETTINGS_PATCH_LABEL_TAPE);

    Walk walk(QString::fromLatin1(QTest::currentDataTag()));
    QObject steps;          // every step still waiting goes with it
    bool finished = false;
    // A step that never comes: everything closed, and the walk fails.
    QTimer::singleShot(40000, &steps, [&]() {
        walk.see(false, "the walk goes on", "nothing came for 40 s");
        while (QWidget *m = QApplication::activeModalWidget())
        {
            walk.shot("stuck", m);
            m->close();
            m->hide();
            if (QDialog *d = qobject_cast<QDialog *>(m))
                d->done(QDialog::Rejected);
        }
    });

    // 5: the box asks, Print is clicked, the dialog says how it went.
    when(&steps, []() { return box("ptouchAsk") != nullptr; }, [&]() {
        QMessageBox *b = box("ptouchAsk");
        walk.shot("print-asks", b);
        walk.see(b->text() == QLatin1String("Print 1 label on the P-touch?")
                     && b->informativeText().startsWith(over),
                 QString("the box asks, and says %1").arg(over), b->text() + " / " + b->informativeText());
        PatchLabelsDialog *ld = shown<PatchLabelsDialog>();
        QPointer<QLabel> status = ld->findChild<QLabel *>(QStringLiteral("labelPrintStatus"));
        when(&steps, [status]() { return status && status->isVisible() && status->text().startsWith("Printing"); },
             [&walk, ld]() { walk.shot("printing", ld); });
        when(&steps, [status]() { return status && status->isVisible() && !status->text().startsWith("Printing"); },
             [&, ld, status]() {
                 walk.shot("said", ld);
                 walk.see(status->text().contains(says), QString("the window says \"%1\"").arg(says), status->text());
                 // The line fits: it doesn't squeeze the preview above it.
                 const QLabel *preview = ld->findChild<QLabel *>(QStringLiteral("labelPreview"));
                 const int needs = qRound(preview->pixmap().deviceIndependentSize().height());
                 walk.see(preview->height() >= needs, "the label's preview is whole",
                          QString("%1 high, its picture %2").arg(preview->height()).arg(needs));
                 finished = true;
                 ld->reject();
                 when(&steps, []() { return shown<PatchLabelsDialog>() == nullptr; },
                      []() { if (PatchListDialog *pl = shown<PatchListDialog>()) pl->reject(); });
             });
        click(b->findChild<QPushButton *>(QStringLiteral("ptouchPrint")));
    });

    // 4a: none found: how to connect it; it is plugged in, and Try Again finds it.
    if (!usb && !paired)
        when(&steps, []() { return box("ptouchNotFound") != nullptr; }, [&]() {
            QMessageBox *b = box("ptouchNotFound");
            walk.shot("not-found", b);
            walk.see(true, "none on USB or paired: the box says how to connect it",
                     b->text() + " / " + b->informativeText());
            printerIs(true, false);
            click(b->findChild<QPushButton *>(QStringLiteral("ptouchTryAgain")));
        });

    // 4: Fixture Labels: the stock, the tape, Print….
    when(&steps, []() { return shown<PatchLabelsDialog>() != nullptr; }, [&]() {
        PatchLabelsDialog *ld = shown<PatchLabelsDialog>();
        QTest::qWait(150);
        walk.shot("fixture-labels", ld);
        walk.see(ld->windowTitle() == QLatin1String("Fixture Labels"), "Fixture Labels opens", ld->windowTitle());
        QComboBox *stock = ld->findChild<QComboBox *>(QStringLiteral("labelSheet"));
        QComboBox *width = ld->findChild<QComboBox *>(QStringLiteral("labelTape"));
        const QString first = stock->currentText();
        const QString brother = QStringLiteral("Brother PT-P710BT (TZe tape)");
        walk.see(first == brother || choose(stock, brother), "Stock: " + brother,
                 QString("%1 (it opened on %2)").arg(stock->currentText(), first));
        walk.see(width->currentText() == tape || choose(width, tape), "Tape: " + tape, width->currentText());
        walk.shot("stock-and-tape", ld);
        QPushButton *print = ld->findChild<QPushButton *>(QStringLiteral("printLabels"));
        walk.see(plain(print->text()) == QString::fromUtf8("Print…"), "the button is Print…", print->text());
        click(print);
    });

    // 3: Patch List: one fixture right-clicked, Print Label….
    when(&steps, []() { return shown<PatchListDialog>() != nullptr; }, [&]() {
        PatchListDialog *pl = shown<PatchListDialog>();
        QTest::qWait(150);
        QTreeWidget *tree = pl->findChild<QTreeWidget *>(QStringLiteral("patchListTree"));
        QTreeWidgetItem *row = nullptr;
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            if ((*it)->text(1) == QLatin1String("SL Spot"))
                row = *it;
        walk.shot("patch-list", pl);
        if (!walk.see(row != nullptr, "Patch List opens with the fixtures in it", pl->windowTitle()))
        {
            pl->reject();
            return;
        }
        tree->scrollToItem(row);
        QRect r = tree->visualItemRect(row);
        r.setLeft(tree->header()->sectionViewportPosition(1) + 4);
        r.setWidth(4);
        pointTo(tree->viewport(), r.center());
        QTest::mousePress(tree->viewport(), Qt::RightButton, Qt::NoModifier, r.center());
        QTest::mouseRelease(tree->viewport(), Qt::RightButton, Qt::NoModifier, r.center());
        pick(&steps, &walk, QString::fromUtf8("Print Label…"), "right-click");
        if (QApplication::activePopupWidget() == nullptr)
        {
            QContextMenuEvent ev(QContextMenuEvent::Mouse, r.center(), tree->viewport()->mapToGlobal(r.center()));
            QApplication::sendEvent(tree->viewport(), &ev);
        }
    });

    // 1, 2: Fixtures in the menu bar, Patch List….
    QMenuBar *bar = m_app->menuBar();
    QAction *fixtures = nullptr;
    QStringList menus;
    for (QAction *a : bar->actions())
    {
        menus << plain(a->text());
        if (plain(a->text()) == QLatin1String("Fixtures"))
            fixtures = a;
    }
    walk.shot("app", m_app);
    QVERIFY2(walk.see(fixtures != nullptr && fixtures->isVisible(), "Fixtures is in the menu bar", menus.join(", ")),
             "no Fixtures menu");
    pick(&steps, &walk, QString::fromUtf8("Patch List…"), "fixtures-menu");
    if (bar->isVisible() && !bar->actionGeometry(fixtures).isEmpty())
    {
        // Here first: the menu runs an item only if the pointer moved since it opened.
        pointTo(bar, bar->actionGeometry(fixtures).center());
        QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, bar->actionGeometry(fixtures).center());
    }
    else    // drawn by macOS at the top of the screen
        fixtures->menu()->popup(m_app->mapToGlobal(QPoint(200, 0)));

    QTRY_VERIFY_WITH_TIMEOUT((finished && shown<PatchListDialog>() == nullptr) || !walk.wrong.isEmpty(), 45000);
    QVERIFY2(walk.wrong.isEmpty(), qPrintable(walk.wrong.join('\n')));
    QVERIFY(finished);
    QCOMPARE(int(s_pages), says == QLatin1String("Printed.") ? 1 : 0);
}

int main(int argc, char **argv)
{
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    // No I/O plugin at all: nothing is sent anywhere.
    QTemporaryDir plugins;
    qputenv("QLC_IOPLUGIN_DIR", plugins.path().toLocal8Bit());
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    PTouchWalk_Test test;
    return QTest::qExec(&test, argc, argv);
}
