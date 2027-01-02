/*
  Q Light Controller Plus
  showfiles_test.cpp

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

#include <QtTest>
#include "../common/fixtureeditor.h"
#include <QApplication>
#include <QCryptographicHash>
#include <QDialog>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QPainter>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTimer>
#include <QScopeGuard>
#include <cstdio>
#include <functional>
#include <algorithm>

#include "showfiles_test.h"

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "fixturemanager.h"
#include "fixtureremap.h"
#include "monitor.h"
#undef protected
#undef private
#include "fixturetreewidget.h"
#include "monitorgraphicsview.h"
#include "doc.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "channelsgroup.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcpalette.h"
#include "function.h"
#include "scene.h"
#include "chaser.h"
#include "collection.h"
#include "universe.h"
#include "inputoutputmap.h"
#include "monitorproperties.h"
#include "gobolibrary.h"
#include "truss.h"
#include "tower.h"
#include "showtreecontroller.h"
#include "programmercontroller.h"
#include "recoverycopy.h"
#include "venuecorrections.h"
#include "shutterautoopen.h"
#include "virtualconsole.h"
#include "outputrulekeeper.h"
#include "showoperate.h"
#include "vcframe.h"
#include "vcwidget.h"

/* Close whatever modal opens while a show loads or saves (a missing
   definition's question, an old-show notice): a test must never wait for a
   click. Each one closed is remembered, and said, so a test can see it. */
static QStringList g_closed;

static void closeModalsFor(int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms)
    {
        QWidget *w = modalOrFixtureEditor();
        // The load's own progress is not a question.
        if (w != nullptr && qobject_cast<QProgressDialog *>(w) == nullptr)
        {
            QString what = w->metaObject()->className();
            if (QMessageBox *box = qobject_cast<QMessageBox *>(w))
                what += QStringLiteral(": ") + box->text();
            g_closed << what;
            qWarning() << "closed a modal while a show opened:" << what;
            if (QDialog *d = qobject_cast<QDialog *>(w))
                d->reject();
            else
                w->close();
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
}

/* A watchdog for the length of one call: any modal it opens is closed. */
class ModalCloser
{
public:
    ModalCloser()
    {
        m_timer.setInterval(50);
        QObject::connect(&m_timer, &QTimer::timeout, []() {
            QWidget *w = modalOrFixtureEditor();
            if (w != nullptr && qobject_cast<QProgressDialog *>(w) == nullptr)
            {
                QString what = w->metaObject()->className();
                if (QMessageBox *box = qobject_cast<QMessageBox *>(w))
                    what += QStringLiteral(": ") + box->text();
                g_closed << what;
                qWarning() << "closed a modal while a show opened:" << what;
                if (QDialog *d = qobject_cast<QDialog *>(w))
                    d->reject();
                else
                    w->close();
            }
        });
        m_timer.start();
    }
private:
    QTimer m_timer;
};

static QByteArray fileBytes(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QByteArray();
    return f.readAll();
}

/* Every file in a folder (recursively) with its hash: what is there. */
static QStringList folderState(const QString &dir)
{
    QStringList out;
    QDirIterator it(dir, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext())
    {
        const QString p = it.next();
        out << QDir(dir).relativeFilePath(p) + QStringLiteral(" ")
               + QString::fromLatin1(QCryptographicHash::hash(fileBytes(p),
                                                              QCryptographicHash::Sha1).toHex());
    }
    out.sort();
    return out;
}

/* The shows every build has, or every one found here. */
static QStringList showFiles()
{
    QStringList out;
    QDir dir(QStringLiteral(SHOWFILES_WORKSPACES));
    for (const QString &name : dir.entryList({ QStringLiteral("*.qxw"), QStringLiteral("*.qlcc") },
                                             QDir::Files, QDir::Name))
        out << dir.absoluteFilePath(name);
    out << QStringLiteral(SHOWFILES_SAMPLE);
    return out;
}

static bool savedByQlcconsole(const QString &path)
{
    const QByteArray head = fileBytes(path).left(4096);
    const int a = head.indexOf("<Name>");
    const int b = head.indexOf("</Name>", a);
    if (a < 0 || b < 0)
        return false;
    return ShutterAutoOpen::savedByQlcconsole(QString::fromUtf8(head.mid(a + 6, b - a - 6)));
}

void ShowFiles_Test::initTestCase()
{
    m_app = new App();
    m_app->init();
}

void ShowFiles_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
}

void ShowFiles_Test::cleanup()
{
    ModalCloser closer;
    m_app->clearDocument();
    closeModalsFor(50);
}

void ShowFiles_Test::addShowRows(bool stockOnly)
{
    QTest::addColumn<QString>("path");
    int rows = 0;
    for (const QString &path : showFiles())
    {
        if (stockOnly && savedByQlcconsole(path))
            continue;
        QTest::newRow(qPrintable(QFileInfo(path).fileName())) << path;
        ++rows;
    }
    QVERIFY2(rows > 0, "no show files found");
}

/* What a show is, in lines: a difference names what changed. */
QStringList ShowFiles_Test::fingerprint() const
{
    Doc *doc = m_app->doc();
    QStringList out;

    for (Fixture *fx : doc->fixtures())
    {
        const QLCFixtureDef *def = fx->fixtureDef();
        const QLCFixtureMode *mode = fx->fixtureMode();
        out << QStringLiteral("fixture %1 '%2' %3/%4/%5 u%6 a%7 ch%8 look%9 rules%10")
                   .arg(fx->id()).arg(fx->name())
                   .arg(def ? def->manufacturer() : QString())
                   .arg(def ? def->model() : QString())
                   .arg(mode ? mode->name() : QString())
                   .arg(fx->universe()).arg(fx->address()).arg(fx->channels())
                   .arg(int(fx->stageLook())).arg(int(fx->outputRules()));
    }
    for (FixtureGroup *g : doc->fixtureGroups())
        out << QStringLiteral("group %1 '%2' path '%3' heads %4 size %5x%6")
                   .arg(g->id()).arg(g->name()).arg(g->path())
                   .arg(g->headList().size()).arg(g->size().width()).arg(g->size().height());
    for (ChannelsGroup *g : doc->channelsGroups())
        out << QStringLiteral("channels group %1 '%2' %3")
                   .arg(g->id()).arg(g->name()).arg(g->getChannels().size());
    for (QLCPalette *p : doc->palettes())
        out << QStringLiteral("palette %1 '%2' type %3 values %4")
                   .arg(p->id()).arg(p->name()).arg(int(p->type())).arg(p->values().size());
    for (Function *f : doc->functions())
    {
        QString line = QStringLiteral("function %1 %2 '%3' path '%4'")
                           .arg(f->id()).arg(f->typeString()).arg(f->name()).arg(f->path(true));
        if (Scene *s = qobject_cast<Scene *>(f))
            line += QStringLiteral(" values %1").arg(s->values().size());
        else if (Chaser *c = qobject_cast<Chaser *>(f))
            line += QStringLiteral(" steps %1").arg(c->stepsCount());
        else if (Collection *c = qobject_cast<Collection *>(f))
        {
            QStringList ids;
            for (quint32 id : c->functions())
                ids << QString::number(id);
            line += QStringLiteral(" members ") + ids.join(',');
        }
        out << line;
    }
    for (Universe *u : doc->inputOutputMap()->universes())
        out << QStringLiteral("universe %1 '%2' passthrough %3")
                   .arg(u->id()).arg(u->name()).arg(u->passthrough());

    MonitorProperties *mp = doc->monitorProperties();
    out << QStringLiteral("plot fixtures %1 trusses %2 decks %3 targets %4 towers %5 scenery %6")
               .arg(mp->fixtureItemsID().size()).arg(mp->trusses().size())
               .arg(mp->platforms().size()).arg(mp->stageTargets().size())
               .arg(mp->towers().size()).arg(mp->sceneries().size());

    if (ShowTreeController *tree = doc->showTree())
        out << QStringLiteral("show tree productions %1 group sets %2")
                   .arg(tree->productions().size()).arg(tree->groupSets().size());

    QStringList widgets;
    if (VirtualConsole::instance() != nullptr && VirtualConsole::instance()->contents() != nullptr)
        for (VCWidget *w : VirtualConsole::instance()->contents()->findChildren<VCWidget *>())
            widgets << QStringLiteral("vc %1 %2 '%3'").arg(w->id()).arg(w->type()).arg(w->caption());
    widgets.sort();
    out << widgets;

    out << QStringLiteral("auto-open shutters %1").arg(doc->shutterAutoOpen()->isEnabled());
    out << QStringLiteral("view %1").arg(int(m_app->workspaceView()));
    return out;
}

static void compareLines(const QStringList &got, const QStringList &want)
{
    QStringList lost, gained;
    for (const QString &l : want)
        if (!got.contains(l))
            lost << l;
    for (const QString &l : got)
        if (!want.contains(l))
            gained << l;
    const int shown = 12;
    QVERIFY2(lost.isEmpty() && gained.isEmpty() && got.size() == want.size(),
             qPrintable(QStringLiteral("lost %1: %2\ngained %3: %4")
                            .arg(lost.size()).arg(lost.mid(0, shown).join(QStringLiteral("\n  ")))
                            .arg(gained.size()).arg(gained.mid(0, shown).join(QStringLiteral("\n  ")))));
}

static QFile::FileError open(App *app, const QString &path)
{
    ModalCloser closer;
    app->clearDocument();
    const QFile::FileError e = app->loadXML(path);
    closeModalsFor(30);         // and the venue question queued after it
    return e;
}

static QFile::FileError save(App *app, const QString &path)
{
    ModalCloser closer;
    const QFile::FileError e = app->saveXML(path);
    closeModalsFor(10);
    return e;
}

void ShowFiles_Test::aShowSavedAndOpenedAgainIsTheSame_data()
{
    addShowRows(false);
}

void ShowFiles_Test::aShowSavedAndOpenedAgainIsTheSame()
{
    QFETCH(QString, path);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ext = QFileInfo(path).suffix();
    const QString copy = dir.filePath(QStringLiteral("original.") + ext);
    QVERIFY(QFile::copy(path, copy));

    QCOMPARE(open(m_app, copy), QFile::NoError);
    // A whole show is not taken for a damaged one.
    QVERIFY(m_app->damagedFile().isEmpty());
    const QStringList first = fingerprint();
    QVERIFY2(first.size() > 3, "the show opened empty");

    /* A QLC+ 4.x show opens with Auto-open shutters off, so it sends the
       same DMX here as in QLC+; saved here, the setting is in the file and
       it opens the same (aStockShowOpensWithAutoOpenOff, for every stock
       show without opening each again). */
    const bool stock = !savedByQlcconsole(path) && !fileBytes(path).contains("<ShutterAutoOpen");
    if (stock)
        QVERIFY2(!m_app->doc()->shutterAutoOpen()->isEnabled(),
                 "a QLC+ show must send the DMX it sends in QLC+");

    const QString a = dir.filePath(QStringLiteral("saved-a.") + ext);
    QCOMPARE(save(m_app, a), QFile::NoError);
    if (stock)
        QVERIFY(fileBytes(a).contains("<ShutterAutoOpen"));

    QCOMPARE(open(m_app, a), QFile::NoError);
    compareLines(fingerprint(), first);
    if (QTest::currentTestFailed())
        return;
    if (stock)
        QVERIFY(!m_app->doc()->shutterAutoOpen()->isEnabled());

    // Saved again, it is the same file: nothing drifts each time it's saved.
    const QString b = dir.filePath(QStringLiteral("saved-b.") + ext);
    QCOMPARE(save(m_app, b), QFile::NoError);
    QString A = QString::fromUtf8(fileBytes(a));
    QString B = QString::fromUtf8(fileBytes(b));
    QVERIFY(!A.isEmpty());
    if (A != B)
    {
        const QStringList la = A.split('\n'), lb = B.split('\n');
        int i = 0;
        while (i < la.size() && i < lb.size() && la.at(i) == lb.at(i))
            ++i;
        QFAIL(qPrintable(QStringLiteral("the second save differs at line %1:\n  was: %2\n  now: %3")
                             .arg(i + 1).arg(la.value(i)).arg(lb.value(i))));
    }
}

void ShowFiles_Test::aShowFromANewerBuildOpens_data()
{
    QTest::addColumn<QString>("path");
    // A stock QLC+ 4 show, the old sample, and a qlcconsole 0.1 show.
    QTest::newRow("help-demo.qxw") << QStringLiteral(SHOWFILES_WORKSPACES) + QStringLiteral("help-demo.qxw");
    QTest::newRow("Sample.qxw") << QStringLiteral(SHOWFILES_SAMPLE);
    QTest::newRow("DanceHysteria-0.1.qlcc")
        << QStringLiteral(SHOWFILES_WORKSPACES) + QStringLiteral("DanceHysteria-0.1.qlcc");
}

/* Put @p what after the opening tag of the first @p n elements named @p tag
   that have content (not <tag/>). How many it went into. */
static int insertInto(QString &xml, const QString &tag, const QString &what, int n)
{
    int done = 0;
    int from = 0;
    while (done < n)
    {
        const int at = xml.indexOf(QStringLiteral("<") + tag, from);
        if (at < 0)
            break;
        const QChar next = xml.at(at + tag.size() + 1);
        const int close = xml.indexOf('>', at);
        from = close + 1;
        if ((next != ' ' && next != '>') || close < 0 || xml.at(close - 1) == '/')
            continue;
        xml.insert(close + 1, what);
        from += what.size();
        ++done;
    }
    return done;
}

void ShowFiles_Test::aShowFromANewerBuildOpens()
{
    QFETCH(QString, path);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ext = QFileInfo(path).suffix();
    const QString copy = dir.filePath(QStringLiteral("original.") + ext);
    QVERIFY(QFile::copy(path, copy));

    // What this build makes of it, saved by this build.
    QCOMPARE(open(m_app, copy), QFile::NoError);
    const QString saved = dir.filePath(QStringLiteral("saved.") + ext);
    QCOMPARE(save(m_app, saved), QFile::NoError);
    QCOMPARE(open(m_app, saved), QFile::NoError);
    const QStringList known = fingerprint();

    /* The same file as a later build might write it: new elements in
       elements that hold elements (not in text ones such as a chaser's or
       a collection's <Step>id</Step>, which no reader could take). */
    QString xml = QString::fromUtf8(fileBytes(saved));
    const QString future = QStringLiteral("<FromTheFuture Kind=\"x\"><Nested A=\"1\">text</Nested><Empty/></FromTheFuture>");
    int places = 0;
    for (const QString &tag : { QStringLiteral("Workspace"), QStringLiteral("Engine"),
                                QStringLiteral("InputOutputMap"), QStringLiteral("Fixture"),
                                QStringLiteral("FixtureGroup"), QStringLiteral("Function"),
                                QStringLiteral("Monitor"),
                                QStringLiteral("VirtualConsole"), QStringLiteral("Frame"),
                                QStringLiteral("Button"), QStringLiteral("Slider"),
                                QStringLiteral("SimpleDesk"), QStringLiteral("ShowTree") })
        places += insertInto(xml, tag, future, 3);
    QVERIFY2(places > 10, qPrintable(QString::number(places)));
    // An attribute it doesn't know, on every element that has attributes.
    xml.replace(QRegularExpression(QStringLiteral("<([A-Za-z]+) ([A-Za-z]+=\")")),
                QStringLiteral("<\\1 FutureAttr=\"7\" \\2"));
    const QString newer = dir.filePath(QStringLiteral("newer.") + ext);
    QFile f(newer);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(xml.toUtf8());
    f.close();

    QCOMPARE(open(m_app, newer), QFile::NoError);
    compareLines(fingerprint(), known);
}

void ShowFiles_Test::openingAShowNeverWritesIt_data()
{
    addShowRows(false);
}

void ShowFiles_Test::openingAShowNeverWritesIt()
{
    QFETCH(QString, path);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString copy = dir.filePath(QFileInfo(path).fileName());
    QVERIFY(QFile::copy(path, copy));
    QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner);
    /* The App's own crash-recovery autosave (<show>.<computer>.autosave, every five
       minutes from App::init) is not the show being written: on a slow
       host this suite outlasts five minutes and the timer can land while
       a show is open (val, 2026-10-26). Everything else must be as it was. */
    const QString autosave = QFileInfo(RecoveryCopy::fileName(copy)).fileName();
    auto state = [&dir, &autosave]() {
        QStringList out;
        for (const QString &line : folderState(dir.path()))
            if (!line.startsWith(autosave))
                out << line;
        return out;
    };
    const QStringList before = state();

    QCOMPARE(open(m_app, copy), QFile::NoError);
    QCoreApplication::processEvents();
    /* Opened and not touched, it is not modified: closing it asks nothing
       and no autosave is written (aShowOpensUnmodified, folded in here so
       each show is opened once for both). */
    QVERIFY2(!m_app->doc()->isModified(), "opened, not changed: nothing to save");
    // Looked at, and closed without saving.
    m_app->clearDocument();
    QCoreApplication::processEvents();

    const QStringList after = state();
    QVERIFY2(after == before, qPrintable(QStringLiteral("before:\n%1\nafter:\n%2")
                                         .arg(before.join('\n'), after.join('\n'))));
}

void ShowFiles_Test::aDamagedShowOpensAndIsNotSavedOver_data()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<double>("kept");
    const QStringList shows = {
        QStringLiteral(SHOWFILES_WORKSPACES "/help-demo.qxw"),
        QStringLiteral(SHOWFILES_WORKSPACES "/stage-structures-demo.qxw"),
        QStringLiteral(SHOWFILES_WORKSPACES "/DanceHysteria-0.1.qlcc"),
        QStringLiteral(SHOWFILES_SAMPLE),
    };
    /* One cut per show, the cut points taken in turn, so every show and
       every point is covered without opening each show three times (the
       suite ran past CI Windows' five minutes with all twelve). */
    const double cuts[] = { 0.3, 0.6, 0.95 };
    int n = 0;
    for (const QString &show : shows)
    {
        if (!QFileInfo::exists(show))
            continue;
        const double kept = cuts[n++ % 3];
        QTest::newRow(qPrintable(QStringLiteral("%1 %2%").arg(QFileInfo(show).fileName())
                                     .arg(int(kept * 100))))
            << show << kept;
    }
}

void ShowFiles_Test::aDamagedShowOpensAndIsNotSavedOver()
{
    QFETCH(QString, path);
    QFETCH(double, kept);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString copy = dir.filePath(QFileInfo(path).fileName());
    const QByteArray whole = fileBytes(path);
    QVERIFY(!whole.isEmpty());
    {
        QFile f(copy);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(whole.left(int(whole.size() * kept)));
    }
    const QByteArray cut = fileBytes(copy);

    g_closed.clear();
    QCOMPARE(open(m_app, copy), QFile::NoError);
    QCOMPARE(m_app->damagedFile(), copy);
    QCOMPARE(m_app->fileName(), copy);
    QVERIFY2(g_closed.join('\n').contains(QStringLiteral("damaged or incomplete (line")),
             qPrintable(QStringLiteral("said: ") + g_closed.join(QStringLiteral(" | "))));
    QVERIFY2(m_app->doc()->errorLog().contains(QStringLiteral("damaged or incomplete")),
             qPrintable(m_app->doc()->errorLog()));
    QVERIFY(!m_app->doc()->isModified());

    // Save: Save As, not the original. Its dialog closed: nothing written.
    g_closed.clear();
    {
        ModalCloser closer;
        m_app->doc()->setModified();
        m_app->slotFileSave();
        closeModalsFor(30);
    }
    /* Its Save As dialog -- or, first, the question about fixtures with no
       definition on this computer (Sample, help-demo here), which Save As
       asks too; closed, it saves nothing. */
    const QString said = g_closed.join('\n');
    QVERIFY2(said.contains(QStringLiteral("QFileDialog"))
             || said.contains(QStringLiteral("standing in as dimmers")),
             qPrintable(QStringLiteral("said: ") + g_closed.join(QStringLiteral(" | "))));
    QCOMPARE(fileBytes(copy), cut);
    QCOMPARE(m_app->damagedFile(), copy);

    // Saved under a name of its own: an ordinary show, Save saves it.
    const QString recovered = dir.filePath(QStringLiteral("recovered.") + QFileInfo(path).suffix());
    QCOMPARE(save(m_app, recovered), QFile::NoError);
    QVERIFY(m_app->damagedFile().isEmpty());
    QCOMPARE(m_app->fileName(), recovered);
    QCOMPARE(fileBytes(copy), cut);
    QCOMPARE(open(m_app, recovered), QFile::NoError);
    QVERIFY(m_app->damagedFile().isEmpty());
    QVERIFY(!m_app->doc()->errorLog().contains(QStringLiteral("damaged or incomplete")));
    // (That a whole show is not taken for a damaged one is checked for
    // every show in aShowSavedAndOpenedAgainIsTheSame.)
}

void ShowFiles_Test::aStockShowOpensWithAutoOpenOff()
{
    /* One stock show through every step here; every other stock show is
       checked the same way in aShowSavedAndOpenedAgainIsTheSame. */
    const QString path = QStringLiteral(SHOWFILES_SAMPLE);    // QLC+'s own sample
    QVERIFY(!savedByQlcconsole(path));
    QVERIFY(!fileBytes(path).contains("<ShutterAutoOpen"));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString copy = dir.filePath(QFileInfo(path).fileName());
    QVERIFY(QFile::copy(path, copy));

    QCOMPARE(open(m_app, copy), QFile::NoError);
    QVERIFY2(!m_app->doc()->shutterAutoOpen()->isEnabled(),
             "a QLC+ show must send the DMX it sends in QLC+");

    // Saved here, it says so -- and opens with it off still.
    const QString saved = dir.filePath(QStringLiteral("saved.") + QFileInfo(path).suffix());
    QCOMPARE(save(m_app, saved), QFile::NoError);
    QVERIFY(fileBytes(saved).contains("<ShutterAutoOpen"));
    QCOMPARE(open(m_app, saved), QFile::NoError);
    QVERIFY(!m_app->doc()->shutterAutoOpen()->isEnabled());

    // A new show keeps it on.
    m_app->clearDocument();
    QVERIFY(m_app->doc()->shutterAutoOpen()->isEnabled());
}

void ShowFiles_Test::collectForTransferTakesTheVenues()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // A show whose definitions are all in the app, saved here as Tour.qlcc.
    const QString demo = dir.filePath(QStringLiteral("demo.qxw"));
    QVERIFY(QFile::copy(QStringLiteral(SHOWFILES_WORKSPACES) + QStringLiteral("help-demo.qxw"), demo));
    QCOMPARE(open(m_app, demo), QFile::NoError);
    const QString show = dir.filePath(QStringLiteral("Tour.qlcc"));
    QCOMPARE(save(m_app, show), QFile::NoError);
    QCOMPARE(m_app->fileName(), show);

    // A venue with a correction, kept beside the show.
    Doc *doc = m_app->doc();
    VenueCorrections *venues = doc->programmer()->venueCorrections();
    const QString lincoln = venues->addVenue(QStringLiteral("Lincoln HS"));
    QVERIFY(venues->setActiveVenue(lincoln));
    QString why;
    QVERIFY2(venues->save(&why), qPrintable(why));
    const QByteArray kept = fileBytes(VenueCorrections::sidecarPath(show));
    QVERIFY(kept.contains("Lincoln HS"));

    // Collect into a folder of its own, somewhere else.
    QTemporaryDir away;
    QVERIFY(away.isValid());
    /* What it asks, in turn: the definitions this computer lacks (Save
       anyway), the folder, then what it collected. */
    /* Answered from a timer, one at a time: each must return to its own
       event loop before the next can open. */
    QString told;
    const QString parent = away.path();
    QTimer answer;
    answer.setInterval(30);
    connect(&answer, &QTimer::timeout, this, [&told, &answer, parent]() {
        QWidget *w = modalOrFixtureEditor();
        if (QFileDialog *fd = qobject_cast<QFileDialog *>(w))
        {
            // Opened on the folder, and Choose.
            fd->setDirectory(parent);
            static_cast<QDialog *>(fd)->accept();
        }
        else if (QMessageBox *box = qobject_cast<QMessageBox *>(w))
        {
            if (box->button(QMessageBox::Save) != nullptr)
                box->button(QMessageBox::Save)->click();
            else
            {
                told = box->text();
                answer.stop();
                box->accept();
            }
        }
    });
    answer.start();
    m_app->slotFileCollectForTransfer();
    QCoreApplication::processEvents();
    QVERIFY2(told.startsWith(QStringLiteral("Collected")), qPrintable(told));

    const QString folder = QDir(away.path()).absoluteFilePath(QStringLiteral("Tour"));
    const QString moved = QDir(folder).absoluteFilePath(QStringLiteral("Tour.qlcc"));
    QVERIFY2(QFile::exists(moved), qPrintable(told));
    const QString sidecar = VenueCorrections::sidecarPath(moved);
    QVERIFY2(QFile::exists(sidecar), qPrintable(folderState(away.path()).join('\n')));

    // This window goes on with the show it has open.
    QCOMPARE(m_app->fileName(), show);

    // Opened from there, it has its venue, applied.
    QCOMPARE(open(m_app, moved), QFile::NoError);
    venues = m_app->doc()->programmer()->venueCorrections();
    QVERIFY(venues->venueNames().contains(QStringLiteral("Lincoln HS")));
    QCOMPARE(venues->activeVenue(), QStringLiteral("Lincoln HS"));
}

void ShowFiles_Test::aRemappedShowKeepsItsFileType_data()
{
    QTest::addColumn<QString>("show");
    QTest::addColumn<QString>("typed");     // over the name offered; empty = as offered
    QTest::addColumn<QString>("saved");
    QTest::newRow("qlcc") << "Spring.qlcc" << "" << "Spring (remapped).qlcc";
    QTest::newRow("qxw") << "Spring.qxw" << "" << "Spring (remapped).qxw";
    QTest::newRow("dots in the name") << "Act 1.2.qlcc" << "" << "Act 1.2 (remapped).qlcc";
    QTest::newRow("qlcc, a name typed") << "Spring.qlcc" << "New rig" << "New rig.qlcc";
    QTest::newRow("qxw, a name typed") << "Spring.qxw" << "New rig" << "New rig.qxw";
    QTest::newRow("qlcc, typed as qxw") << "Spring.qlcc" << "New rig.qxw" << "New rig.qxw";
    QTest::newRow("no file yet") << "" << "" << "";
}

void ShowFiles_Test::aRemappedShowKeepsItsFileType()
{
    QFETCH(QString, show);
    QFETCH(QString, typed);
    QFETCH(QString, saved);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    m_app->clearDocument();
    if (show.isEmpty())
    {
        // Nothing is made up for it: OK asks, as Save As does.
        QCOMPARE(FixtureRemap(m_app->doc(), m_app).m_targetProjectLabel->text(), QString());
        return;
    }
    Fixture *light = new Fixture(m_app->doc());
    light->setChannels(1);
    QVERIFY(m_app->doc()->addFixture(light));
    QCOMPARE(m_app->saveXML(dir.filePath(show)), QFile::NoError);
    FixtureRemap remap(m_app->doc(), m_app);
    if (!typed.isEmpty())
        remap.m_targetProjectLabel->setText(dir.filePath(typed));
    remap.accept();
    QCOMPARE(QFileInfo(m_app->fileName()).fileName(), saved);
    QCOMPARE(QDir(dir.path()).entryList({ "*.qlcc", "*.qxw" }, QDir::Files, QDir::Name),
             saved < show ? QStringList({ saved, show }) : QStringList({ show, saved }));
    QVERIFY(!m_app->doc()->isModified());
    m_app->clearDocument();
}

void ShowFiles_Test::saveAsToAnotherFolderTakesThePictures()
{
    QTemporaryDir base;
    QVERIFY(base.isValid());
    QDir root(base.path());
    QVERIFY(root.mkpath(QStringLiteral("Show 2")) && root.mkpath(QStringLiteral("Show"))
            && root.mkpath(QStringLiteral("Downloads")) && root.mkpath(QStringLiteral("Elsewhere")));
    const QString oldFolder = root.absoluteFilePath(QStringLiteral("Show 2"));
    const QString newFolder = root.absoluteFilePath(QStringLiteral("Show"));
    const QString picture = root.absoluteFilePath(QStringLiteral("Downloads/stones.jpg"));
    {
        QFile f(picture);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("stones");
    }

    // A show in "Show 2" whose truss and tower wear a picture from elsewhere.
    const QString demo = QDir(oldFolder).absoluteFilePath(QStringLiteral("demo.qxw"));
    QVERIFY(QFile::copy(QStringLiteral(SHOWFILES_WORKSPACES) + QStringLiteral("help-demo.qxw"), demo));
    QCOMPARE(open(m_app, demo), QFile::NoError);
    MonitorProperties *mp = m_app->doc()->monitorProperties();
    Truss *truss = mp->addTruss();
    truss->setSock(true);
    truss->setSockPattern(picture);
    Tower *tower = mp->addTower();
    tower->setFaces(true);
    tower->setFacesPattern(picture);
    const QString oldShow = QDir(oldFolder).absoluteFilePath(QStringLiteral("Tour.qlcc"));
    QCOMPARE(save(m_app, oldShow), QFile::NoError);
    QCOMPARE(fileBytes(QDir(oldFolder).absoluteFilePath(QStringLiteral("images/stones.jpg"))),
             QByteArray("stones"));
    const QStringList oldBefore = folderState(oldFolder);

    // File > Save As..., into "Show".
    const QString newShow = QDir(newFolder).absoluteFilePath(QStringLiteral("Tour.qlcc"));
    QTimer answer;
    answer.setInterval(30);
    connect(&answer, &QTimer::timeout, this, [&answer, newShow]() {
        QWidget *w = modalOrFixtureEditor();
        if (QFileDialog *fd = qobject_cast<QFileDialog *>(w))
        {
            fd->selectFile(newShow);
            answer.stop();
            static_cast<QDialog *>(fd)->accept();
        }
        else if (QMessageBox *box = qobject_cast<QMessageBox *>(w))
        {
            if (box->button(QMessageBox::Save) != nullptr)
                box->button(QMessageBox::Save)->click();
            else
                box->accept();
        }
    });
    answer.start();
    QCOMPARE(m_app->slotFileSaveAs(), QFile::NoError);
    answer.stop();
    QCoreApplication::processEvents();
    QCOMPARE(m_app->fileName(), newShow);
    QCOMPARE(QDir(m_app->doc()->workspacePath()).absolutePath(), newFolder);

    // The picture went into the new folder; nothing was written in the old.
    QCOMPARE(fileBytes(QDir(newFolder).absoluteFilePath(QStringLiteral("images/stones.jpg"))),
             QByteArray("stones"));
    QCOMPARE(folderState(oldFolder), oldBefore);
    const QByteArray xml = fileBytes(newShow);
    QVERIFY2(xml.contains("SockPattern=\"images/stones.jpg\""), xml.constData());
    QVERIFY(xml.contains("FacesPattern=\"images/stones.jpg\""));
    QVERIFY(!xml.contains("Show 2"));

    // Opened from its new place, it finds them there.
    auto inFolder = [](const QString &path, const QString &folder) {
        return QFileInfo(path).exists()
               && QFileInfo(QFileInfo(path).absolutePath()).canonicalFilePath()
                      == QFileInfo(QDir(folder).absoluteFilePath(QStringLiteral("images"))).canonicalFilePath();
    };
    QCOMPARE(open(m_app, newShow), QFile::NoError);
    mp = m_app->doc()->monitorProperties();
    QVERIFY(!mp->trusses().isEmpty() && !mp->towers().isEmpty());
    QVERIFY2(inFolder(mp->trusses().last()->sockPattern(), newFolder),
             qPrintable(mp->trusses().last()->sockPattern()));
    QVERIFY2(inFolder(mp->towers().last()->facesPattern(), newFolder),
             qPrintable(mp->towers().last()->facesPattern()));

    // Saved by name from code (the same App::saveXML), it is the same story.
    const QString elsewhere = root.absoluteFilePath(QStringLiteral("Elsewhere/Tour.qlcc"));
    const QStringList newBefore = folderState(newFolder);
    QCOMPARE(save(m_app, elsewhere), QFile::NoError);
    QCOMPARE(folderState(newFolder), newBefore);
    QVERIFY(QFile::exists(root.absoluteFilePath(QStringLiteral("Elsewhere/images/stones.jpg"))));
    QVERIFY(fileBytes(elsewhere).contains("SockPattern=\"images/stones.jpg\""));

    // A save that fails leaves the show's folder as it was.
    const QString folderBefore = m_app->doc()->workspacePath();
    QVERIFY(save(m_app, root.absoluteFilePath(QStringLiteral("nowhere/at/all/Tour.qlcc")))
            != QFile::NoError);
    QCOMPARE(m_app->doc()->workspacePath(), folderBefore);
    QVERIFY(!QFile::exists(root.absoluteFilePath(QStringLiteral("nowhere"))));     // nor a picture copied there
}

/* A step of a test, said on stderr (the App's own message handler takes
   qInfo() and qWarning()): where it stands if it stops. */
static void step(const QString &what)
{
    fprintf(stderr, "[showfiles] %s\n", qPrintable(what));
    fflush(stderr);
}

/* QLC_AUTOSAVE_SHOTS: the question over the app, for a person to look at. */
static void shootVersionOrNewShow(App *app, QMessageBox *box)
{
    const QString dir = qEnvironmentVariable("QLC_AUTOSAVE_SHOTS");
    if (dir.isEmpty())
        return;
    QDir().mkpath(dir);
    box->ensurePolished();
    box->adjustSize();
    QPixmap shot(app->size() * 2);
    shot.setDevicePixelRatio(2);
    app->render(&shot);
    QPixmap over(box->size() * 2);
    over.setDevicePixelRatio(2);
    box->render(&over);
    QPainter p(&shot);
    p.drawPixmap(QPoint((app->width() - box->width()) / 2, 220), over);
    p.end();
    shot.save(dir + QStringLiteral("/save-as-version-or-new-show.png"));
}

/* File ▸ Save As… to @p path; a new version of the show or a new one by
   @p kind (the button's name, "Return" or "Cancel"), every other question Yes (Save where
   there is one): the questions' words, in @p asked. A window it does not
   know, or one that stays up, is said and closed after 30 s: the test
   fails with what was there, never hangs. */
static QFile::FileError saveAsTo(App *app, const QString &path, QStringList *asked,
                                 const QString &kind = QStringLiteral("NewShow"))
{
    QTimer answer;
    answer.setInterval(30);
    QElapsedTimer since;
    since.start();
    QPointer<QWidget> last;
    QPointer<QFileDialog> accepted;
    QElapsedTimer lastFor;
    lastFor.start();
    QObject::connect(&answer, &QTimer::timeout, app, [&, asked, path]() {
        QWidget *w = modalOrFixtureEditor();
        if (w == nullptr)
        {
            // Nothing modal for a while: whatever box is up (a sheet, say) is said and answered.
            if (lastFor.elapsed() < 5000)
                return;
            for (QWidget *top : QApplication::topLevelWidgets())
                if (QMessageBox *box = qobject_cast<QMessageBox *>(top); box != nullptr && box->isVisible())
                {
                    step(QStringLiteral("save as %1 -- a box not modal: %2").arg(path, box->text()));
                    asked->append(box->text());
                    if (box->button(QMessageBox::Yes) != nullptr)
                        box->button(QMessageBox::Yes)->click();
                    else
                        box->accept();
                }
            lastFor.restart();
            return;
        }
        if (w != last)
        {
            last = w;
            lastFor.restart();
            QString what = QString::fromLatin1(w->metaObject()->className()) + QStringLiteral(" \"")
                           + w->windowTitle() + QStringLiteral("\"");
            if (QMessageBox *box = qobject_cast<QMessageBox *>(w))
                what += QStringLiteral(": ") + box->text();
            step(QStringLiteral("save as %1 -- %2").arg(path, what));
        }
        if (since.elapsed() > 30000 || lastFor.elapsed() > 10000)
        {
            asked->append(QStringLiteral("STUCK on %1 \"%2\"").arg(w->metaObject()->className(), w->windowTitle()));
            if (QDialog *d = qobject_cast<QDialog *>(w))
                d->reject();
            else
                w->close();
            return;
        }
        if (QFileDialog *fd = qobject_cast<QFileDialog *>(w))
        {
            // Once: a second accept() under a box the first one opened would nest without end.
            if (accepted == fd)
                return;
            accepted = fd;
            // Replacing a file is the dialog's own question, not this test's.
            fd->setOption(QFileDialog::DontConfirmOverwrite, true);
            fd->selectFile(path);
            // Typed too: a file that isn't there yet, beside the one selected, is not selected.
            if (QLineEdit *name = fd->findChild<QLineEdit *>(QStringLiteral("fileNameEdit")))
                name->setText(path);
            static_cast<QDialog *>(fd)->accept();
        }
        else if (QMessageBox *box = qobject_cast<QMessageBox *>(w))
        {
            asked->append(box->text());
            if (box->objectName() == QLatin1String("VersionOrNewShow"))
            {
                asked->append(box->informativeText());
                shootVersionOrNewShow(app, box);
                // Return: the button it stands on.
                QPushButton *picked = kind == QLatin1String("Return") ? box->defaultButton()
                                      : kind == QLatin1String("Cancel")
                                          ? qobject_cast<QPushButton *>(box->button(QMessageBox::Cancel))
                                          : box->findChild<QPushButton *>(kind);
                if (picked != nullptr)
                    picked->click();
                else
                    asked->append(QStringLiteral("STUCK: no button %1").arg(kind));
            }
            else if (box->button(QMessageBox::Save) != nullptr)
                box->button(QMessageBox::Save)->click();
            else if (box->button(QMessageBox::Yes) != nullptr)
                box->button(QMessageBox::Yes)->click();
            else
                box->accept();
        }
    });
    answer.start();
    const QFile::FileError error = app->slotFileSaveAs();
    answer.stop();
    closeModalsFor(10);
    return error;
}

void ShowFiles_Test::saveAsOfAShowOnPhonesRenewsOnlyOnceWritten()
{
    QTemporaryDir base;
    QVERIFY(base.isValid());
    QDir root(QFileInfo(base.path()).canonicalFilePath());
    QVERIFY(root.mkpath(QStringLiteral("Show")) && root.mkpath(QStringLiteral("Copy"))
            && root.mkpath(QStringLiteral("Bad")) && root.mkpath(QStringLiteral("Old")));
    auto noPin = qScopeGuard([this]() { m_app->doc()->operateSettings()->setPin(QString()); });

    // A show whose spotter holds from a phone, saved: its card is printed from this file.
    step(QStringLiteral("phones: start"));
    {
        ModalCloser closer;
        m_app->clearDocument();
    }
    step(QStringLiteral("phones: cleared"));
    Doc *doc = m_app->doc();
    OutputRuleKeeper *k = doc->outputRuleKeeper();
    QVERIFY(doc->operateSettings()->setPin(QStringLiteral("2468")));
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    step(QStringLiteral("phones: on"));
    const QString original = root.absoluteFilePath(QStringLiteral("Show/Tour.qlcc"));
    step(QStringLiteral("phones: saved as the original"));
    QCOMPARE(save(m_app, original), QFile::NoError);
    const QString show = k->spotterShowId(), token = k->spotterToken(sl);
    step(QStringLiteral("phones: original saved"));
    const QByteArray originalBytes = fileBytes(original);
    QVERIFY(originalBytes.contains(QStringLiteral("Show=\"%1\"").arg(show).toUtf8()));
    QVERIFY(originalBytes.contains(token.toUtf8()));

    /* Save As where it cannot be written (a link to a drive that has gone; on
       Windows a read-only file): nothing renewed, so a Save after it writes
       the show's own into the original -- the printed card still pairs. */
    QVERIFY(root.mkpath(QStringLiteral("Bad")));
    const QString bad = root.absoluteFilePath(QStringLiteral("Bad/Tour.qlcc"));
#ifdef Q_OS_WIN
    {
        QFile f(bad);
        QVERIFY(f.open(QIODevice::WriteOnly));
    }
    QVERIFY(QFile::setPermissions(bad, QFile::ReadOwner | QFile::ReadUser));
    const auto writable = qScopeGuard([bad]() { QFile::setPermissions(bad, QFile::ReadOwner | QFile::WriteOwner); });
#else
    QVERIFY(QFile::link(root.absoluteFilePath(QStringLiteral("Gone/Tour.qlcc")), bad));
#endif
    step(QStringLiteral("phones: Save As that fails"));
    QStringList asked;
    QVERIFY(saveAsTo(m_app, bad, &asked) != QFile::NoError);
    QVERIFY2(!asked.join(QLatin1Char('\n')).contains(QStringLiteral("STUCK")), qPrintable(asked.join('\n')));
    QVERIFY2(asked.join(QLatin1Char('\n')).contains(QStringLiteral("a new version of this show, or a new show?")), qPrintable(asked.join('\n')));
    step(QStringLiteral("phones: failed Save As done"));
    QCOMPARE(m_app->fileName(), original);
    QCOMPARE(k->spotterShowId(), show);
    QVERIFY(k->spotterTokenMatches(sl, token));
    QCOMPARE(save(m_app, m_app->fileName()), QFile::NoError);
    QVERIFY(fileBytes(original).contains(QStringLiteral("Show=\"%1\"").arg(show).toUtf8()));
    QVERIFY(fileBytes(original).contains(token.toUtf8()));

    /* The same file by another spelling is no copy: asked nothing, renewed
       nothing. A symlinked folder; and the folder's case where the volume
       ignores it (macOS's default). */
    QStringList spellings;
#ifndef Q_OS_WIN
    QVERIFY(QFile::link(root.absoluteFilePath(QStringLiteral("Show")), root.absoluteFilePath(QStringLiteral("Link"))));
    spellings << root.absoluteFilePath(QStringLiteral("Link/Tour.qlcc"));
#endif
    const QString upper = root.absoluteFilePath(QStringLiteral("SHOW/Tour.qlcc"));
    if (QFileInfo::exists(upper))
        spellings << upper;
    for (const QString &same : std::as_const(spellings))
    {
        step(QStringLiteral("phones: Save As to the same file as %1").arg(same));
        asked.clear();
        QCOMPARE(saveAsTo(m_app, same, &asked), QFile::NoError);
        QVERIFY2(!asked.join(QLatin1Char('\n')).contains(QStringLiteral("STUCK")), qPrintable(asked.join('\n')));
        QVERIFY2(!asked.join(QLatin1Char('\n')).contains(QStringLiteral("a new show")),
                 qPrintable(same + QStringLiteral(": ") + asked.join('\n')));
        QCOMPARE(k->spotterShowId(), show);
        QVERIFY(k->spotterTokenMatches(sl, token));
        QVERIFY(fileBytes(original).contains(token.toUtf8()));
    }
    if (!spellings.isEmpty())
        QCOMPARE(save(m_app, original), QFile::NoError);

    // A real copy: asked, renewed once written, the copy has the new ones and the original its own.
    const QByteArray before = fileBytes(original);
    const QString copy = root.absoluteFilePath(QStringLiteral("Copy/Tour.qlcc"));
    step(QStringLiteral("phones: Save As a copy"));
    asked.clear();
    QCOMPARE(saveAsTo(m_app, copy, &asked), QFile::NoError);
    QVERIFY2(!asked.join(QLatin1Char('\n')).contains(QStringLiteral("STUCK")), qPrintable(asked.join('\n')));
    QVERIFY2(asked.join(QLatin1Char('\n')).contains(QStringLiteral("a new version of this show, or a new show?")), qPrintable(asked.join('\n')));
    QCOMPARE(m_app->fileName(), copy);
    const QString copyShow = k->spotterShowId(), copyToken = k->spotterToken(sl);
    QVERIFY(copyShow != show && copyToken != token);
    QVERIFY(fileBytes(copy).contains(QStringLiteral("Show=\"%1\"").arg(copyShow).toUtf8()));
    QVERIFY(fileBytes(copy).contains(copyToken.toUtf8()));
    QVERIFY(!fileBytes(copy).contains(token.toUtf8()));
    QCOMPARE(fileBytes(original), before);
    // Saved as it is here: nothing owed.
    QVERIFY(!doc->isModified());
    QVERIFY(!k->qrRotationUnsaved());

    /* One file by two names: the same canonical path, or a difference of
       case confirmed by one nonzero inode on one device. An inode of 0
       (SMB, FUSE), another device or another path is two files: asked. */
    const QString one = QStringLiteral("/Volumes/Show/Tour.qlcc"), cased = QStringLiteral("/Volumes/SHOW/Tour.qlcc");
    QVERIFY(App::sameFileByIds(one, one, false, 0, 0, 0, 0));
    QVERIFY(App::sameFileByIds(one, cased, true, 7, 42, 7, 42));
    QVERIFY(!App::sameFileByIds(one, cased, true, 7, 0, 7, 0));
    QVERIFY(!App::sameFileByIds(one, cased, true, 7, 42, 8, 42));
    QVERIFY(!App::sameFileByIds(one, cased, false, 0, 0, 0, 0));
    QVERIFY(!App::sameFileByIds(one, QStringLiteral("/Volumes/Copy/Tour.qlcc"), true, 7, 42, 7, 42));
    QVERIFY(!App::sameFileByIds(one, QString(), true, 7, 42, 7, 42));

    /* Refused after the copy is written (the PIN gone as it was saved): it
       fails closed -- said, every phone let go, the show left modified, and
       the next Save writes one identity, the show's own. */
    step(QStringLiteral("phones: Save As refused after the write"));
    QVERIFY(root.mkpath(QStringLiteral("Copy2")));
    const QString copy2 = root.absoluteFilePath(QStringLiteral("Copy2/Tour.qlcc"));
    bool pulled = false;
    const QMetaObject::Connection pull = connect(doc, &Doc::modified, this, [&pulled, doc](bool modified) {
        if (modified || pulled)
            return;
        pulled = true;
        doc->operateSettings()->setPin(QString());
    });
    asked.clear();
    QCOMPARE(saveAsTo(m_app, copy2, &asked), QFile::NoError);
    disconnect(pull);
    QVERIFY(pulled);
    QVERIFY2(asked.join(QLatin1Char('\n')).contains(QStringLiteral("Every phone was let go")),
             qPrintable(asked.join('\n')));
    QCOMPARE(k->spotterShowId(), copyShow);
    QVERIFY(k->spotterTokenMatches(sl, copyToken));
    QVERIFY(doc->isModified());
    QVERIFY(doc->operateSettings()->setPin(QStringLiteral("2468")));
    QCOMPARE(save(m_app, copy2), QFile::NoError);
    QVERIFY(fileBytes(copy2).contains(QStringLiteral("Show=\"%1\"").arg(copyShow).toUtf8()));
    QVERIFY(fileBytes(copy2).contains(copyToken.toUtf8()));

    /* Opened from a file with no show id (hand-edited, or a build before
       it): one is made at the open, and the show is modified so Save is
       offered; saved, it opens again with that same id -- the cards
       printed from it keep pairing. */
    QByteArray noId = fileBytes(copy);
    noId.replace(QStringLiteral(" Show=\"%1\"").arg(copyShow).toUtf8(), QByteArray());
    QVERIFY(!noId.contains(copyShow.toUtf8()));
    const QString old = root.absoluteFilePath(QStringLiteral("Old/Tour.qlcc"));
    {
        QFile f(old);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QCOMPARE(f.write(noId), qint64(noId.size()));
    }
    step(QStringLiteral("phones: open a show with no show id"));
    QCOMPARE(open(m_app, old), QFile::NoError);
    QCoreApplication::processEvents();
    k = m_app->doc()->outputRuleKeeper();
    QVERIFY(k->spotterPhones());
    const QString made = k->spotterShowId();
    QVERIFY(!made.isEmpty() && made != copyShow);
    QVERIFY2(m_app->doc()->isModified(), "a show id made at the open is owed to the file");
    QVERIFY(k->qrRotationUnsaved());
    step(QStringLiteral("phones: opened, saving"));
    QCOMPARE(save(m_app, old), QFile::NoError);
    QVERIFY(!m_app->doc()->isModified());
    QCOMPARE(open(m_app, old), QFile::NoError);
    QCoreApplication::processEvents();
    k = m_app->doc()->outputRuleKeeper();
    QCOMPARE(k->spotterShowId(), made);
    QVERIFY(!m_app->doc()->isModified());
}

/* The owner saves versions often ("Tour 0.4", "Tour 0.5"): Return keeps the
   QR codes, so the cards already printed go on working. */
void ShowFiles_Test::saveAsANewVersionKeepsThePrintedCards()
{
    QTemporaryDir base;
    QVERIFY(base.isValid());
    const QDir root(QFileInfo(base.path()).canonicalFilePath());
    auto noPin = qScopeGuard([this]() { m_app->doc()->operateSettings()->setPin(QString()); });
    const QString question = QStringLiteral("a new version of this show, or a new show?");
    {
        ModalCloser closer;
        m_app->clearDocument();
    }
    Doc *doc = m_app->doc();
    OutputRuleKeeper *k = doc->outputRuleKeeper();

    // No phones: nothing to keep or renew, nothing asked.
    QStringList asked;
    QCOMPARE(saveAsTo(m_app, root.filePath(QStringLiteral("No phones.qlcc")), &asked), QFile::NoError);
    QCOMPARE(saveAsTo(m_app, root.filePath(QStringLiteral("No phones 2.qlcc")), &asked), QFile::NoError);
    QVERIFY2(!asked.join(QLatin1Char('\n')).contains(question), qPrintable(asked.join('\n')));

    {
        ModalCloser closer;
        m_app->clearDocument();
    }
    QVERIFY(doc->operateSettings()->setPin(QStringLiteral("2468")));
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    const QString show = k->spotterShowId(), token = k->spotterToken(sl);

    // Its first save, of a show with no name yet: it is no version of anything.
    const QString first = root.filePath(QStringLiteral("Tour 0.4.qlcc"));
    asked.clear();
    QCOMPARE(saveAsTo(m_app, first, &asked), QFile::NoError);
    QVERIFY2(!asked.join(QLatin1Char('\n')).contains(question), qPrintable(asked.join('\n')));
    QCOMPARE(k->spotterShowId(), show);
    const QByteArray before = fileBytes(first);
    QVERIFY2(before.contains(token.toUtf8()), qPrintable(asked.join('\n')));

    // Cancel: no file, and the show is the one it was.
    const QString second = root.filePath(QStringLiteral("Tour 0.5.qlcc"));
    doc->setModified();
    asked.clear();
    saveAsTo(m_app, second, &asked, QStringLiteral("Cancel"));
    QVERIFY2(asked.contains(QStringLiteral("Is Tour 0.5 a new version of this show, or a new show?")),
             qPrintable(asked.join('\n')));
    QVERIFY(!QFile::exists(second));
    QCOMPARE(m_app->fileName(), first);
    QVERIFY(doc->isModified());

    // Return: a new version. The same codes in the file and here, and nobody is let go.
    asked.clear();
    QCOMPARE(saveAsTo(m_app, second, &asked, QStringLiteral("Return")), QFile::NoError);
    QVERIFY2(asked.join(QLatin1Char('\n')).contains(question), qPrintable(asked.join('\n')));
    QVERIFY2(!asked.join(QLatin1Char('\n')).contains(QStringLiteral("STUCK")), qPrintable(asked.join('\n')));
    QCOMPARE(m_app->fileName(), second);
    QCOMPARE(k->spotterShowId(), show);
    QVERIFY(k->spotterTokenMatches(sl, token));
    QVERIFY(fileBytes(second).contains(QStringLiteral("Show=\"%1\"").arg(show).toUtf8()));
    QVERIFY(fileBytes(second).contains(token.toUtf8()));
    QCOMPARE(fileBytes(first), before);
    QVERIFY(!doc->isModified());

    // A new show: its own.
    asked.clear();
    QCOMPARE(saveAsTo(m_app, root.filePath(QStringLiteral("School play.qlcc")), &asked, QStringLiteral("NewShow")),
             QFile::NoError);
    QVERIFY(k->spotterShowId() != show && k->spotterToken(sl) != token);
    QVERIFY(!fileBytes(root.filePath(QStringLiteral("School play.qlcc"))).contains(token.toUtf8()));
}

/* File ▸ Collect for Transfer… into @p parent, answering its questions
   (Save anyway, the folder, the result) from a timer. Returns what it said. */
static QString collectInto(App *app, const QString &parent)
{
    QString told;
    QTimer answer;
    answer.setInterval(30);
    QObject::connect(&answer, &QTimer::timeout, app, [&told, &answer, parent]() {
        QWidget *w = modalOrFixtureEditor();
        if (QFileDialog *fd = qobject_cast<QFileDialog *>(w))
        {
            fd->setDirectory(parent);
            static_cast<QDialog *>(fd)->accept();
        }
        else if (QMessageBox *box = qobject_cast<QMessageBox *>(w))
        {
            if (box->button(QMessageBox::Save) != nullptr)
                box->button(QMessageBox::Save)->click();
            else
            {
                told = box->text();
                answer.stop();
                box->accept();
            }
        }
    });
    answer.start();
    app->slotFileCollectForTransfer();
    QCoreApplication::processEvents();
    return told;
}

void ShowFiles_Test::collectForTransferTakesThePictures()
{
    QTemporaryDir base;
    QVERIFY(base.isValid());
    QDir root(base.path());
    QVERIFY(root.mkpath(QStringLiteral("Show")) && root.mkpath(QStringLiteral("Downloads"))
            && root.mkpath(QStringLiteral("Away")));
    const QString showFolder = root.absoluteFilePath(QStringLiteral("Show"));
    auto picture = [&root](const QString &rel, const QByteArray &bytes) {
        const QString path = root.absoluteFilePath(rel);
        QFile f(path);
        if (f.open(QIODevice::WriteOnly))
            f.write(bytes);
        return path;
    };
    const QString stones = picture(QStringLiteral("Downloads/stones.jpg"), "stones");
    const QString bricks = picture(QStringLiteral("Downloads/bricks.png"), "bricks");
    const QString plan = picture(QStringLiteral("Downloads/plan.png"), "plan");

    // The operator's own gobo folder on this computer, with a logo in it
    QVERIFY(root.mkpath(QStringLiteral("MyGobos")) && root.mkpath(QStringLiteral("OtherGobos")));
    GoboLibrary::setUserDirectoryOverride(root.absoluteFilePath(QStringLiteral("MyGobos")));
    picture(QStringLiteral("MyGobos/logo.svg"), "logo");
    const QString breakup = picture(QStringLiteral("Downloads/breakup.png"), "breakup");

    // A show in "Show": a truss sock and tower faces, a picture on the plot,
    // and gobo swaps: one from the gobo folder (a name), one from a file.
    const QString demo = QDir(showFolder).absoluteFilePath(QStringLiteral("demo.qxw"));
    QVERIFY(QFile::copy(QStringLiteral(SHOWFILES_WORKSPACES) + QStringLiteral("help-demo.qxw"), demo));
    QCOMPARE(open(m_app, demo), QFile::NoError);
    Doc *doc = m_app->doc();
    MonitorProperties *mp = doc->monitorProperties();
    Truss *truss = mp->addTruss();
    truss->setSock(true);
    truss->setSockPattern(stones);
    Tower *tower = mp->addTower();
    tower->setFaces(true);
    tower->setFacesPattern(bricks);
    const quint32 imageId = mp->addImage(plan);
    QVERIFY(!doc->fixtures().isEmpty());
    const quint32 fid = doc->fixtures().first()->id();
    mp->setGoboSwap(fid, 0, 10, QStringLiteral("logo.svg"));
    mp->setGoboSwap(fid, 0, 20, breakup);
    mp->setGoboSwap(fid, 0, 30, QStringLiteral("Nowhere/missing.svg"));   // nothing to carry
    const QString show = QDir(showFolder).absoluteFilePath(QStringLiteral("Tour.qlcc"));
    QCOMPARE(save(m_app, show), QFile::NoError);
    const QString sockBefore = mp->trusses().last()->sockPattern();
    const QString imageBefore = mp->image(imageId).source;

    // Collected into a folder of its own, somewhere else.
    const QString told = collectInto(m_app, root.absoluteFilePath(QStringLiteral("Away")));
    QVERIFY2(told.startsWith(QStringLiteral("Collected")), qPrintable(told));
    const QString folder = root.absoluteFilePath(QStringLiteral("Away/Tour"));
    const QString moved = QDir(folder).absoluteFilePath(QStringLiteral("Tour.qlcc"));
    QVERIFY(QFile::exists(moved));
    const QDir images(QDir(folder).absoluteFilePath(QStringLiteral("images")));
    QCOMPARE(fileBytes(images.absoluteFilePath(QStringLiteral("stones.jpg"))), QByteArray("stones"));
    QCOMPARE(fileBytes(images.absoluteFilePath(QStringLiteral("bricks.png"))), QByteArray("bricks"));
    QCOMPARE(fileBytes(images.absoluteFilePath(QStringLiteral("plan.png"))), QByteArray("plan"));
    QCOMPARE(fileBytes(images.absoluteFilePath(QStringLiteral("logo.svg"))), QByteArray("logo"));
    QCOMPARE(fileBytes(images.absoluteFilePath(QStringLiteral("breakup.png"))), QByteArray("breakup"));

    // The collected show names them there, relatively: nothing outside it.
    const QByteArray xml = fileBytes(moved);
    QVERIFY2(xml.contains("SockPattern=\"images/stones.jpg\""), xml.constData());
    QVERIFY(xml.contains("FacesPattern=\"images/bricks.png\""));
    QVERIFY(xml.contains("Source=\"images/plan.png\""));
    QVERIFY2(xml.contains("Image=\"images/logo.svg\""), xml.constData());
    QVERIFY(xml.contains("Image=\"images/breakup.png\""));
    QVERIFY(xml.contains("Image=\"Nowhere/missing.svg\""));
    QVERIFY(!xml.contains(base.path().toUtf8()));

    // This window's show still names its own.
    QCOMPARE(m_app->fileName(), show);
    QCOMPARE(mp->goboSwap(fid, 0, 10), QStringLiteral("logo.svg"));
    QCOMPARE(mp->goboSwap(fid, 0, 20), breakup);
    QCOMPARE(mp->trusses().last()->sockPattern(), sockBefore);
    QCOMPARE(mp->image(imageId).source, imageBefore);

    // Another computer: only the folder. It finds every picture in it.
    QVERIFY(QDir(showFolder).removeRecursively());
    QVERIFY(QDir(root.absoluteFilePath(QStringLiteral("Downloads"))).removeRecursively());
    GoboLibrary::setUserDirectoryOverride(root.absoluteFilePath(QStringLiteral("OtherGobos")));
    QCOMPARE(open(m_app, moved), QFile::NoError);
    mp = m_app->doc()->monitorProperties();
    auto inImages = [&images](const QString &path) {
        return QFileInfo(path).isFile()
               && QFileInfo(QFileInfo(path).absolutePath()).canonicalFilePath()
                      == QFileInfo(images.absolutePath()).canonicalFilePath();
    };
    QVERIFY(!mp->trusses().isEmpty() && !mp->towers().isEmpty() && !mp->images().isEmpty());
    QVERIFY2(inImages(mp->trusses().last()->sockPattern()), qPrintable(mp->trusses().last()->sockPattern()));
    QVERIFY2(inImages(mp->towers().last()->facesPattern()), qPrintable(mp->towers().last()->facesPattern()));
    QVERIFY2(inImages(mp->images().last().source), qPrintable(mp->images().last().source));
    const quint32 movedFid = m_app->doc()->fixtures().first()->id();
    QCOMPARE(movedFid, fid);
    for (int slot : { 10, 20 })
    {
        const QString file = GoboLibrary::resolve(mp->goboSwap(fid, 0, uchar(slot)));
        QVERIFY2(inImages(file), qPrintable(mp->goboSwap(fid, 0, uchar(slot))));
    }
    GoboLibrary::setUserDirectoryOverride(QString());
}

QTEST_MAIN(ShowFiles_Test)
