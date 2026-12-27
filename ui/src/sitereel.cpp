/*
  Q Light Controller Plus
  sitereel.cpp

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

/* The website's video clips: the real app, offscreen, on the demo show, a
   few seconds a feature. Each clip sets a view up, then moves it on frame by
   frame (a camera swinging round the rig, a colour being picked, a command
   typed, GO pressed, a stick pushed) while the engine plays in real time.
   tools/site-reel.sh runs it and encodes the frames. */

#include <QApplication>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QKeyEvent>
#include <QSpinBox>
#include <QAction>
#include <QElapsedTimer>
#include <QColorDialog>
#include <QDockWidget>
#include <QToolButton>
#include <QCheckBox>
#include <QLineEdit>
#include <QSplitter>
#include <QTabWidget>
#include <QTreeWidgetItemIterator>
#include <QPainterPath>
#include <QPainter>
#include <QThread>
#include <QTimer>
#include <QComboBox>
#include <QFile>
#include <QDir>
#include <QtMath>
#include <algorithm>
#include <climits>
#include <memory>

#include "followspotmover.h"
#include "followspotframing.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturedef.h"
#include "inputoutputmap.h"
#include "universe.h"
#include "genericfader.h"
#include "inputoutputmanager.h"
#include "connectionstree.h"
#include "outputpatch.h"
#include "qlcpalette.h"
#include "scene.h"
#include "programmingmanager.h"
#include "programmingoutline.h"
#include "structurestudioview.h"
#include "monitorgraphicsview.h"
#include "monitorinventorypanel.h"
#include "monitorlayerspanel.h"
#include "stageplatform.h"
#include "truss.h"
#include "fixture.h"
#include "addfixture.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "focuscontrolmap.h"
#include "focusmodepanel.h"
#include "programmercontroller.h"
#include "showtreeview.h"
#include "showcontrol.h"
#include "showstatus.h"
#include "systemtuning.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "gamepadrole.h"
#include "stagetarget.h"
#include "fixturegroup.h"
#include "mastertimer.h"
#include "workbench.h"
#include "cuerunner.h"
#include "helpshots.h"
#include "function.h"
#include "chaser.h"
#include "chaseraction.h"
#include "monitor.h"
#include "app.h"
#include "doc.h"

namespace
{
// The clips' size: 16:10, as the site's montage. Run with
// QT_SCALE_FACTOR=1.5 for 1920x1200 frames.
const int kReelWidth = 1280;
const int kReelHeight = 800;
const int kFrameMs = 40;            // 25 frames a second of show time

void settle()
{
    for (int i = 0; i < 2; ++i)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::sendPostedEvents(NULL, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
    }
}

/** 0 before @a from, 1 after @a to, eased between. */
double ease(int ms, int from, int to)
{
    if (ms <= from)
        return 0.0;
    if (ms >= to)
        return 1.0;
    const double t = double(ms - from) / double(to - from);
    return t * t * (3.0 - 2.0 * t);
}

/** @a view's frame: the grab filling the clip's size, the picture-in-picture over its
    lower right corner. */
QImage compose(const HelpShots::ReelView &view)
{
    QImage base = view.grab->grab().toImage();
    const qreal dpr = base.devicePixelRatio();
    base.setDevicePixelRatio(1.0);
    QImage out(QSize(qRound(kReelWidth * dpr), qRound(kReelHeight * dpr)), QImage::Format_RGB32);
    out.fill(view.grab->palette().color(QPalette::Window));
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.setRenderHint(QPainter::Antialiasing);
    // Filled, its middle kept: a grab a little off its shape loses an edge.
    const QSize fill = base.size().scaled(out.size(), Qt::KeepAspectRatioByExpanding);
    p.drawImage(QRect(QPoint((out.width() - fill.width()) / 2, (out.height() - fill.height()) / 2), fill),
                base);
    if (QWidget *inset = view.pipNow ? view.pipNow() : view.pip.data())
    {
        QImage pip = inset->grab().toImage();
        pip.setDevicePixelRatio(1.0);
        const int margin = qRound(out.width() * 0.02);
        QRect at;
        if (view.pipAt.isEmpty())
        {
            const QSize size = pip.size().scaled(QSize(qRound(out.width() * 0.38), qRound(out.height() * 0.46)),
                                                 Qt::KeepAspectRatio);
            at = QRect(out.width() - margin - size.width(), out.height() - margin - size.height(),
                       size.width(), size.height());
        }
        else
        {
            const QRect box(qRound(view.pipAt.x() * out.width()), qRound(view.pipAt.y() * out.height()),
                            qRound(view.pipAt.width() * out.width()), qRound(view.pipAt.height() * out.height()));
            const QSize size = pip.size().scaled(box.size(), Qt::KeepAspectRatio);
            at = QRect(box.topLeft(), size);
        }
        const qreal radius = 10 * dpr;
        for (int i = 1; i <= 4; ++i)        // a soft shadow under it
        {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 40));
            p.drawRoundedRect(QRectF(at).adjusted(-i * 2, -i * 2 + 4, i * 2, i * 2 + 4), radius, radius);
        }
        QPainterPath clip;
        clip.addRoundedRect(QRectF(at), radius, radius);
        p.save();
        p.setClipPath(clip);
        p.drawImage(at, pip);
        p.restore();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(255, 255, 255, 70), 1.5 * dpr));
        p.drawRoundedRect(QRectF(at), radius, radius);
    }
    p.end();
    return out;
}

/* The Show Tree commands the tree and GO clips type and play: a production
   of four cues on the demo's Pars and Movers: looks, a target, an effect,
   fades, and a cue that brings the next one on by itself. A | is where the
   typing stops and Tab completes the rest. */
const char *const kCommands[] = {
    "cue + \"Opening\"",
    "Pars colour Cyan dimmer Full",
    "fade 2",
    "cue + \"Movers in\"",
    "Movers colour White dimmer Full aim Centre",
    "fade 2",
    "cue + \"Chorus\"",
    "Pars colour Amber",
    "Movers effect \"Movement - o|rbit, a ring of beams\"",
    "fade in 3 out 1",
    "follow 4",
    "cue + \"Finale\"",
    "Pars colour White",
    "Movers effect \"Movement - ballyhoo on Speed 2\"",
    "fade 1",
};
const int kCommandCount = int(sizeof(kCommands) / sizeof(kCommands[0]));
const int kTypedCommands = 12;      // the tree clip types these; the rest go in at once
QString command(int i) { return QString::fromUtf8(kCommands[i]).remove(QLatin1Char('|')); }
/** What is typed of it before Tab (all of it: no Tab). */
QString typedPart(int i) { return QString::fromUtf8(kCommands[i]).section(QLatin1Char('|'), 0, 0); }
}

void HelpShots::nextClip()
{
    if (m_clips.isEmpty())
    {
        fprintf(stderr, "[REEL] done, %d failed\n", m_failed);
        m_app->doc()->resetModified();
        QCoreApplication::exit(m_failed == 0 ? 0 : 1);
        return;
    }
    const Clip clip = m_clips.takeFirst();
    if (!record(clip))
        ++m_failed;
    QTimer::singleShot(50, this, &HelpShots::nextClip);
}

bool HelpShots::record(const Clip &clip)
{
    const QString dir = m_outDir + QLatin1Char('/') + clip.name;
    QDir(dir).removeRecursively();
    QDir().mkpath(dir);

    const ReelView view = clip.setup();
    settle();
    if (view.grab.isNull())
    {
        fprintf(stderr, "[REEL] %s: nothing to grab\n", qPrintable(clip.name));
        if (clip.cleanup)
            clip.cleanup();
        return false;
    }

    QFile list(dir + QStringLiteral("/frames.txt"));
    if (!list.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return false;
    list.write("ffconcat version 1.0\n");

    /* Show time, not wall time: the engine's timer is stopped and driven
       here, a frame's worth of ticks before each frame, so a clip moves as
       smoothly as the show does however long a frame takes to draw (the
       3D view, drawn in software, takes longer than a frame). */
    MasterTimer *timer = m_app->doc()->masterTimer();
    timer->setHandDriven(true);
    /* Frames stepped by hand are "late" by the wall clock, so the rig view's
       load warning would measure the recording, not the show: it is not
       looked for while recording (a probe saying no rig view is live clears
       it), and comes back after. */
    SystemTuning *tuning = SystemTuning::instance();
    if (tuning != nullptr)
    {
        tuning->setRigProbe([](double *) { return false; });
        tuning->checkRigLoad();
    }
    const int tick = int(MasterTimer::tick());
    int showMs = 0;                 // show time the engine has reached
    int frames = 0;
    QString prevName;
    bool ok = true;
    QElapsedTimer wall;
    wall.start();
    QString footer;                 // why the footer says "Not ready", if it does
    for (int ms = 0; ms < clip.lengthMs; ms += kFrameMs)
    {
        QStringList problems;
        for (const ShowStatus::Entry &e : ShowStatus::instance()->allEntries())
            if (e.severity != ShowStatus::Ok)
                problems << e.key + QStringLiteral(": ") + e.summary;
        if (problems.join(QStringLiteral("; ")) != footer)
        {
            footer = problems.join(QStringLiteral("; "));
            fprintf(stderr, "[REEL] %s: %d ms, to check: %s\n", qPrintable(clip.name), ms,
                    footer.isEmpty() ? "nothing" : qPrintable(footer));
        }
        /* Off this thread, as the timer's own would: the engine's signals
           then reach the UI queued, as they do in a show (direct, from
           here, one waited on a lock this tick holds). */
        int ticks = 0;
        for (; showMs < ms; showMs += tick)
            ++ticks;
        if (ticks > 0)
        {
            QThread *worker = QThread::create([timer, ticks]() {
                for (int i = 0; i < ticks; ++i)
                    timer->handTick();
            });
            worker->start();
            worker->wait();
            delete worker;
        }
        // The universes compute the frame on their own threads.
        QThread::msleep(4);
        if (clip.at)
            clip.at(ms);
        m_app->doc()->resetModified();      // no "Unsaved changes" in the footer
        settle();
        if (view.grab.isNull())
        {
            fprintf(stderr, "[REEL] %s: the view went away\n", qPrintable(clip.name));
            ok = false;
            break;
        }
        const QImage img = compose(view);
        const QString name = QStringLiteral("%1.jpg").arg(frames, 5, 10, QLatin1Char('0'));
        if (!img.save(dir + QLatin1Char('/') + name, "JPG", 93))
        {
            fprintf(stderr, "[REEL] %s: can't write %s\n", qPrintable(clip.name), qPrintable(name));
            ok = false;
            break;
        }
        list.write(QStringLiteral("file '%1'\nduration %2\n")
                   .arg(name).arg(kFrameMs / 1000.0, 0, 'f', 3).toUtf8());
        prevName = name;
        ++frames;
    }
    timer->setHandDriven(false);
    if (tuning != nullptr)
        tuning->setRigProbe([](double *frameMs) { return StructureStudioView::anyLiveOnScreen(frameMs); });
    if (!prevName.isEmpty())        // the concat demuxer's last entry has no duration
        list.write(QStringLiteral("file '%1'\n").arg(prevName).toUtf8());
    list.close();

    if (clip.cleanup)
        clip.cleanup();
    settle();
    fprintf(stderr, "[REEL] %s: %d frames, %.1f s of show, recorded in %.1f s\n", qPrintable(clip.name),
            frames, clip.lengthMs / 1000.0, wall.elapsed() / 1000.0);
    return ok && frames > 0;
}

QList<HelpShots::Clip> HelpShots::clips()
{
    App *app = m_app;
    Doc *doc = app->doc();
    ProgrammingManager *pm = app->findChild<ProgrammingManager *>();

    auto function = [doc](const QString &name) -> Function * {
        for (Function *f : doc->functions())
            if (f != NULL && f->name().contains(name, Qt::CaseInsensitive))
                return f;
        fprintf(stderr, "[REEL] no function %s\n", qPrintable(name));
        return NULL;
    };
    auto start = [doc, function](const QString &name) {
        if (Function *f = function(name))
            if (!f->isRunning())
                f->start(doc->masterTimer(), FunctionParent::master());
    };
    auto stopAll = [doc]() {
        doc->masterTimer()->stopAllFunctions();
        QThread::msleep(100);
        settle();
    };
    auto window = [app]() {
        app->showNormal();
        app->resize(kReelWidth, kReelHeight);
        settle();
    };
    auto showTab = [app](QWidget *w) {
        while (w != NULL && app->m_tab->indexOf(w) < 0)
            w = w->parentWidget();
        if (w != NULL)
            app->m_tab->setCurrentWidget(w);
        settle();
    };
    /* The Rig Overview's 3D view, its window sized so the view itself is
       @a size; the software renderer (offscreen there is no graphics card). */
    auto overview = [](const QSize &size) -> StructureStudioView * {
        Monitor *mon = Monitor::instance();
        if (mon == NULL)
        {
            fprintf(stderr, "[REEL] no Lighting Studio\n");
            return NULL;
        }
        mon->showStageOverview();
        settle();
        if (mon->m_overviewDlg == NULL || mon->m_overviewView == NULL)
            return NULL;
        if (QCheckBox *gpu = mon->m_overviewDlg->findChild<QCheckBox *>(QStringLiteral("rigGpu")))
            gpu->setChecked(false);
        mon->m_overviewDlg->setFloating(true);
        mon->m_overviewDlg->resize(size);
        settle();
        StructureStudioView *view = mon->m_overviewView;
        const QSize extra = mon->m_overviewDlg->size() - view->size();
        mon->m_overviewDlg->resize(size + extra);
        settle();
        // Closer in than the fit: the rig, not the room round it.
        view->setAngledView(-20.0, 28.0);
        StructureStudioView::Camera cam = view->camera();
        cam.zoomed = true;
        cam.scale *= 1.15;
        view->setCamera(cam);
        settle();
        return view;
    };
    auto closeOverview = []() {
        Monitor *mon = Monitor::instance();
        if (mon != NULL && mon->m_overviewDlg != NULL)
            mon->m_overviewDlg->close();
        settle();
    };
    // A scene in Build's Workbench, the look whose row holds @a look selected.
    auto openScene = [pm, function, showTab](const QString &scene, const QString &look) {
        if (pm == NULL)
            return;
        showTab(pm);
        pm->setSection(ProgrammingManager::ScenesSection);
        if (QSplitter *split = pm->findChild<QSplitter *>(QStringLiteral("programmingSplitter")))
            split->setSizes(QList<int>() << 300 << split->width() - 300);
        Function *f = function(scene);
        if (f == NULL)
            return;
        pm->m_outline->rebuild();
        pm->m_workbench->clear();
        pm->showFunction(f->id());
        settle();
        ProgrammingOutline *rows = pm->m_workbench->rows();
        QTreeWidgetItem *sceneRow = rows->sceneItem(f->id());
        if (sceneRow == NULL || look.isEmpty())
            return;
        sceneRow->setExpanded(true);
        for (QTreeWidgetItemIterator it(sceneRow); *it != NULL; ++it)
            if ((*it)->text(0).contains(look, Qt::CaseInsensitive)
                && (*it)->data(0, ProgrammingOutline::KindRole).toInt() == ProgrammingOutline::PaletteRow)
            {
                rows->selectRow(ProgrammingOutline::rowOf(*it));
                break;
            }
        settle();
    };

    // The production the tree clip types and the GO clip plays.
    struct Show
    {
        quint32 production = ShowTree::invalidId();
        quint32 list = ShowTree::invalidId();
        int done = 0;               // kCommands run so far
    };
    auto show = std::make_shared<Show>();
    auto treeView = [app]() { return app->findChild<ShowTreeView *>(); };
    // Starts the production, its list selected for the first cue.
    auto newShow = [doc, show, treeView, showTab]() -> bool {
        ShowTreeView *view = treeView();
        if (view == NULL)
            return false;
        ShowTreeController *st = doc->showTree();
        if (show->production == ShowTree::invalidId())
        {
            show->production = st->addProduction(QStringLiteral("Spring Dance"));
            show->list = st->addCueList(show->production, QStringLiteral("Main"));
            st->setCurrentProduction(show->production);
            show->done = 0;
        }
        showTab(view);
        view->selectNode(show->list);
        settle();
        return true;
    };
    auto runRest = [show, treeView]() {
        ShowTreeView *view = treeView();
        for (; view != NULL && show->done < kCommandCount; ++show->done)
            if (!view->runCommand(command(show->done)))
                fprintf(stderr, "[REEL] command refused: %s (%s)\n", kCommands[show->done],
                        qPrintable(view->commandMessage()));
        settle();
    };

    /* The demo show as the story has it: its fixtures named as Add to
       Inventory numbers them ("Mover #1"), and the two follow spots the
       inventory clip adds, on the downstage truss between the pars nearest
       the middle. Once: the clip that comes first does it. */
    auto prepareShow = [doc]() -> bool {
        MonitorProperties *props = doc->monitorProperties();
        for (Fixture *fx : doc->fixtures())
        {
            const QString name = fx->name();
            if (name.startsWith(QLatin1String("Spot #")))
                return true;
            const int space = name.lastIndexOf(QLatin1Char(' '));
            if (space > 0 && !name.contains(QLatin1Char('#')))
                fx->setName(name.left(space + 1) + QLatin1Char('#') + name.mid(space + 1));
        }
        QLCFixtureDef *def = doc->fixtureDefCache()->fixtureDef(QStringLiteral("Clay Paky"),
                                                                QStringLiteral("Arolla Profile MP"));
        QLCFixtureMode *mode = def != NULL ? def->mode(QStringLiteral("Standard")) : NULL;
        Truss *front = NULL;
        for (Truss *t : props->trusses())
            if (t->name() == QLatin1String("DS Truss"))
                front = t;
        if (mode == NULL || front == NULL)
        {
            fprintf(stderr, "[REEL] no profile spot or no DS Truss\n");
            return false;
        }
        for (int i = 0; i < 2; ++i)
        {
            Fixture *fx = new Fixture(doc);
            fx->setName(QStringLiteral("Spot #%1").arg(i + 1));
            fx->setFixtureDefinition(def, mode);
            fx->setUniverse(1);
            fx->setAddress(quint32(i) * 40);
            if (!doc->addFixture(fx))
            {
                delete fx;
                fprintf(stderr, "[REEL] follow spot not patched\n");
                return false;
            }
            FixtureRigProps rp;
            rp.trussId = front->id();
            rp.trussOffset = i == 0 ? 3.8f : 6.2f;
            /* Hung facing upstage, where they work: the ends of their pan are
               then out over the house, not where the performer walks. */
            rp.panZeroDir = 180.0f;
            props->setFixtureRigProps(fx->id(), rp);
        }
        doc->resetModified();
        return true;
    };
    // The Lighting Studio, its plot from above.
    auto studioFromAbove = [showTab]() -> Monitor * {
        Monitor *mon = Monitor::instance();
        if (mon == NULL || mon->m_povCombo == NULL)
        {
            fprintf(stderr, "[REEL] no Lighting Studio\n");
            return NULL;
        }
        showTab(mon);
        if (mon->m_layersAction != NULL)
            mon->m_layersAction->setChecked(true);
        const int pov = mon->m_povCombo->findData(int(MonitorGraphicsView::PovTop));
        if (pov >= 0)
            mon->m_povCombo->setCurrentIndex(pov);
        mon->slotPOVChanged(mon->m_povCombo->currentIndex());
        settle();
        return mon;
    };

    // The Inventory and the layers list, as the rig is now.
    auto reloadLists = [](Monitor *mon) {
        if (mon->m_inventoryPanel != NULL)
            mon->m_inventoryPanel->reload();
        if (mon->m_layersPanel != NULL)
            mon->m_layersPanel->reload();
    };

    QList<Clip> list;

    /* Adding the fixtures: an empty show's Lighting Studio, Add to Inventory
       three times over (search, pick, name, how many, OK), the Inventory
       filling until all eighteen wait to be placed, which the studio clip
       does next. The dialog is the app's own, worked by key events; a modal
       one would hold the recording up, so a twin of it is what is seen, and
       at OK the panel's button opens the modal one, given the same, which is
       what adds them. The demo show is loaded again after. */
    {
        Clip c;
        c.name = QStringLiteral("inventory");
        c.lengthMs = 8200;
        struct Item
        {
            const char *search, *manufacturer, *model, *mode, *name;
            int amount;
        };
        static const Item kItems[] = {
            { "cobra", "AVE", "Cobra Wash 200", "13 Channel", "Mover", 8 },
            { "generic rgb", "Generic", "Generic RGB", "RGB Dimmer", "Par", 8 },
            { "arolla", "Clay Paky", "Arolla Profile MP", "Standard", "Spot", 2 },
        };
        static const int kItemCount = 3;
        // One fixture's round, from the dialog opening.
        const int first = 400, every = 2250;
        const int typeAt = 150, pickAt = 800, nameAt = 1000, amountAt = 1350, okAt = 1780, addAt = 1920;
        struct Fill
        {
            QPointer<AddFixture> dialog;
            int item = 0;           // the one being added
            int step = 0;           // what of it is done
        };
        auto fill = std::make_shared<Fill>();

        // The dialog's fields, set as a person does.
        auto type = [](QLineEdit *edit, const QString &text) {
            for (const QChar &ch : text)
            {
                QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(ch));
                QCoreApplication::sendEvent(edit, &press);
            }
        };
        auto edit = [](AddFixture *d, const char *name) {
            return d->findChild<QLineEdit *>(QString::fromLatin1(name));
        };
        auto pick = [](AddFixture *d, const Item &item) -> bool {
            QTreeWidget *tree = d->findChild<QTreeWidget *>(QStringLiteral("m_tree"));
            for (QTreeWidgetItemIterator it(tree); *it != NULL; ++it)
            {
                QTreeWidgetItem *row = *it;
                if (row->parent() == NULL || row->text(0) != QLatin1String(item.model)
                    || row->parent()->text(0) != QLatin1String(item.manufacturer))
                    continue;
                row->parent()->setExpanded(true);
                tree->setCurrentItem(row);
                tree->scrollToItem(row, QAbstractItemView::PositionAtCenter);
                QComboBox *modes = d->findChild<QComboBox *>(QStringLiteral("m_modeCombo"));
                const int mode = modes->findText(QString::fromLatin1(item.mode));
                if (mode < 0)
                    return false;
                modes->setCurrentIndex(mode);
                QMetaObject::invokeMethod(modes, "activated", Q_ARG(int, mode));
                return true;
            }
            return false;
        };
        auto amount = [](AddFixture *d) { return d->findChild<QSpinBox *>(QStringLiteral("m_amountSpin")); };
        auto okButton = [](AddFixture *d) {
            return d->findChild<QDialogButtonBox *>(QStringLiteral("m_buttonBox"))->button(QDialogButtonBox::Ok);
        };
        // The real thing: the Inventory's button, its modal dialog filled and OK'd.
        auto add = [=](const Item &item) {
            Monitor *mon = Monitor::instance();
            QPushButton *button = NULL;
            for (QPushButton *b : mon->m_inventoryPanel->findChildren<QPushButton *>())
                if (b->text().startsWith(QLatin1String("Add to Inventory")))
                    button = b;
            if (button == NULL)
            {
                fprintf(stderr, "[REEL] inventory: no Add to Inventory button\n");
                return;
            }
            const int before = doc->fixtures().size();
            QTimer::singleShot(0, button, [=]() {
                AddFixture *d = qobject_cast<AddFixture *>(QApplication::activeModalWidget());
                if (d == NULL)
                {
                    fprintf(stderr, "[REEL] inventory: the dialog did not open\n");
                    return;
                }
                type(edit(d, "m_searchEdit"), QString::fromLatin1(item.search));
                const bool picked = pick(d, item);
                edit(d, "m_nameEdit")->selectAll();
                type(edit(d, "m_nameEdit"), QString::fromLatin1(item.name));
                amount(d)->setValue(item.amount);
                if (picked && okButton(d)->isEnabled())
                    okButton(d)->click();
                if (d->isVisible())
                {
                    fprintf(stderr, "[REEL] inventory: %s can't be added\n", item.model);
                    d->reject();
                }
            });
            button->click();
            reloadLists(mon);
            fprintf(stderr, "[REEL] inventory: %d x %s added\n", int(doc->fixtures().size()) - before, item.model);
            if (int(doc->fixtures().size()) - before != item.amount)
                fprintf(stderr, "[REEL] inventory: %d wanted\n", item.amount);
        };

        c.setup = [=]() {
            ReelView v;
            window();
            *fill = Fill();
            Monitor *mon = studioFromAbove();
            if (mon == NULL || mon->m_inventoryPanel == NULL || mon->m_inventoryAction == NULL)
                return v;
            // A show with nothing in it yet but the room.
            const QList<Fixture *> demo = doc->fixtures();      // a copy: it shrinks
            for (const Fixture *fx : demo)
                doc->deleteFixture(fx->id());
            for (const Truss *t : mon->m_props->trusses())
                mon->m_props->removeTruss(t->id());
            mon->restoreRig(mon->rigSnapshot());
            reloadLists(mon);
            settle();
            // Opened by hand, so it stays open with nothing in it.
            mon->m_inventoryAutoOpened = false;
            mon->m_inventoryAction->setChecked(false);
            mon->m_inventoryAction->setChecked(true);
            settle();
            doc->resetModified();
            v.grab = app;
            v.pipNow = [fill]() -> QWidget * { return fill->dialog.data(); };
            // Over the plot, the Inventory on the right left clear.
            v.pipAt = QRectF(0.17, 0.13, 0.547, 0.79);
            return v;
        };
        c.at = [=](int ms) {
            if (fill->item >= kItemCount)
                return;
            const Item &item = kItems[fill->item];
            const int t = ms - first - fill->item * every;
            if (t < 0)
                return;
            if (fill->dialog.isNull())
            {
                AddFixture *d = new AddFixture(app, doc);
                d->setInventoryMode(true);
                d->resize(700, 630);
                d->show();
                fill->dialog = d;
                fill->step = 0;
            }
            AddFixture *d = fill->dialog;
            // Typed a letter at a time, what is due by now.
            auto typing = [&](QLineEdit *e, const char *text, int from, int perChar) {
                const QString all = QString::fromLatin1(text);
                const int due = qBound(0, (t - from) / perChar + 1, int(all.size()));
                const int have = e->text().size();
                if (due > have)
                    type(e, all.mid(have, due - have));
            };
            if (t >= typeAt && t < pickAt)
                typing(edit(d, "m_searchEdit"), item.search, typeAt, 50);
            if (t >= pickAt && fill->step == 0)
            {
                if (!pick(d, item))
                    fprintf(stderr, "[REEL] inventory: no %s in the list\n", item.model);
                ++fill->step;
            }
            if (t >= nameAt && fill->step == 1)
            {
                edit(d, "m_nameEdit")->selectAll();
                QKeyEvent press(QEvent::KeyPress, Qt::Key_Backspace, Qt::NoModifier);
                QCoreApplication::sendEvent(edit(d, "m_nameEdit"), &press);
                edit(d, "m_nameEdit")->clear();
                ++fill->step;
            }
            if (t >= nameAt && t < amountAt)
                typing(edit(d, "m_nameEdit"), item.name, nameAt, 50);
            if (t >= amountAt)
                amount(d)->setValue(qBound(1, 1 + (t - amountAt) / 45, item.amount));
            okButton(d)->setDown(t >= okAt);
            if (t >= addAt)
            {
                delete d;
                add(item);
                ++fill->item;
            }
        };
        c.cleanup = [=]() {
            delete fill->dialog.data();
            // The demo show again: its scenes and groups are of its own fixtures.
            const QString file = app->fileName();
            app->clearDocument();
            if (app->loadXML(file) != QFile::NoError)
                fprintf(stderr, "[REEL] inventory: can't load %s again\n", qPrintable(file));
            settle();
            prepareShow();
            settle();
        };
        list << c;
    }

    /* The rig: the same stage the studio clip laid out, in the Rig
       Overview, the show's Chorus cue (the tree clip wrote it: amber pars, a
       slow orbit on the movers) fading up while the camera swings slowly
       round the stage. One story: the stage, its looks and cues, the stage
       lit, GO. */
    {
        Clip c;
        c.name = QStringLiteral("rig");
        c.lengthMs = 6000;
        auto view = std::make_shared<QPointer<StructureStudioView>>();
        auto camera = std::make_shared<StructureStudioView::Camera>();
        c.setup = [=]() {
            ReelView v;
            window();
            // The Chorus cue (the third), from the cue list's own chaser.
            if (newShow())
            {
                runRest();
                const ShowTree::CueList *l = doc->showTree()->cueList(show->list);
                Chaser *chaser = l != NULL ? qobject_cast<Chaser *>(doc->function(l->chaser)) : NULL;
                if (chaser != NULL)
                {
                    ChaserAction action;
                    action.m_action = ChaserSetStepIndex;
                    action.m_stepIndex = 2;
                    action.m_masterIntensity = 1.0;
                    action.m_stepIntensity = 1.0;
                    action.m_fadeMode = Chaser::FromFunction;
                    chaser->setAction(action);
                    chaser->start(doc->masterTimer(), FunctionParent::master());
                }
                else
                    fprintf(stderr, "[REEL] rig: no cue list to light the stage\n");
            }
            *view = overview(QSize(kReelWidth, kReelHeight));
            if (view->isNull())
                return v;
            *camera = (*view)->camera();
            v.grab = view->data();
            return v;
        };
        c.at = [=](int ms) {
            if (!view->isNull())
            {
                // Round the stage, keeping the zoom (setAngledView() refits).
                StructureStudioView::Camera cam = *camera;
                cam.azimuth = -24.0 + 40.0 * ms / 6000.0;
                cam.elevation = 26.0 + 6.0 * qSin(ms / 6000.0 * M_PI);
                (*view)->setCamera(cam);
            }
        };
        c.cleanup = [=]() {
            stopAll();
            closeOverview();
        };
        list << c;
    }

    /* The Rig Overview page's clip, calm (owner 12-27: the 6 s rig clip was
       "wayyy to fast .. looks over done"): the same stage, the Opening cue's
       cyan wash fading up, then the Movers in cue bringing the movers' white
       beams onto centre stage, the camera drifting 10 degrees over 15 s. No
       effects, no swing. */
    {
        Clip c;
        c.name = QStringLiteral("rigcalm");
        c.lengthMs = 15000;
        auto view = std::make_shared<QPointer<StructureStudioView>>();
        auto camera = std::make_shared<StructureStudioView::Camera>();
        auto chaser = std::make_shared<QPointer<Chaser>>();
        auto stepped = std::make_shared<bool>(false);
        auto go = [](Chaser *ch, int step) {
            ChaserAction action;
            action.m_action = ChaserSetStepIndex;
            action.m_stepIndex = step;
            action.m_masterIntensity = 1.0;
            action.m_stepIntensity = 1.0;
            action.m_fadeMode = Chaser::FromFunction;
            ch->setAction(action);
        };
        c.setup = [=]() {
            ReelView v;
            window();
            *stepped = false;
            if (newShow())
            {
                runRest();
                const ShowTree::CueList *l = doc->showTree()->cueList(show->list);
                Chaser *ch = l != NULL ? qobject_cast<Chaser *>(doc->function(l->chaser)) : NULL;
                *chaser = ch;
                if (ch == NULL)
                    fprintf(stderr, "[REEL] rigcalm: no cue list to light the stage\n");
                else
                {
                    // Live from the first frame, so the view shows the cue
                    // fading up from dark, not the tree's preview of the last.
                    stopAll();
                    go(ch, 0);      // Opening: the cyan wash, 2 s fade
                    ch->start(doc->masterTimer(), FunctionParent::master());
                }
            }
            *view = overview(QSize(kReelWidth, kReelHeight));
            if (view->isNull())
                return v;
            *camera = (*view)->camera();
            v.grab = view->data();
            return v;
        };
        c.at = [=](int ms) {
            if (!chaser->isNull())
            {
                if (ms >= 6000 && !*stepped)
                {
                    *stepped = true;
                    go(chaser->data(), 1);      // Movers in: white beams on centre
                }
            }
            if (!view->isNull())
            {
                StructureStudioView::Camera cam = *camera;
                cam.azimuth = -16.0 + 10.0 * ms / 15000.0;
                cam.elevation = 27.0;
                (*view)->setCamera(cam);
            }
        };
        c.cleanup = [=]() {
            stopAll();
            closeOverview();
        };
        list << c;
    }

    /* The Rig Overview page's clip as a song (owner 12-27: "something that
       shows capability w/o looking like the operator was busking for
       something at 180bpm .. basics of a verse .. prechorus .. and chorus
       look with hits"; the pan is fine, the ballyhoo was not). Its own cue
       list on the same stage: Verse (low blue pars, movers dim on centre; the demo has no blue or magenta looks, so colours by number),
       Pre-chorus (magenta, a little more), Chorus (amber pars, white beams
       full), then four white hits on the pars, one a second, over the
       chorus. The camera turns slowly round the stage all the way. */
    {
        Clip c;
        c.name = QStringLiteral("rigsong");
        c.lengthMs = 24000;
        auto view = std::make_shared<QPointer<StructureStudioView>>();
        auto camera = std::make_shared<StructureStudioView::Camera>();
        auto chaser = std::make_shared<QPointer<Chaser>>();
        auto step = std::make_shared<int>(0);
        auto hit = std::make_shared<QPointer<Function>>();
        auto go = [](Chaser *ch, int index) {
            ChaserAction action;
            action.m_action = ChaserSetStepIndex;
            action.m_stepIndex = index;
            action.m_masterIntensity = 1.0;
            action.m_stepIntensity = 1.0;
            action.m_fadeMode = Chaser::FromFunction;
            ch->setAction(action);
        };
        c.setup = [=]() {
            ReelView v;
            window();
            *step = 0;
            *chaser = NULL;
            *hit = NULL;
            ShowTreeView *tv = treeView();
            if (newShow() && tv != NULL)
            {
                ShowTreeController *st = doc->showTree();
                const quint32 song = st->addCueList(show->production, QStringLiteral("Song"));
                tv->selectNode(song);
                settle();
                const char *const lines[] = {
                    "cue + \"Verse\"",
                    "Pars colour #2340ff dimmer 45",
                    "Movers colour #4a6cff dimmer 35 aim Centre",
                    "fade 3",
                    "cue + \"Pre-chorus\"",
                    "Pars colour #c21cff dimmer 70",
                    "Movers colour #a88cff dimmer 60 aim Centre",
                    "fade 3",
                    "cue + \"Chorus\"",
                    "Pars colour Amber dimmer Full",
                    "Movers colour White dimmer Full aim Centre",
                    "fade 1",
                    "hit \"Lift\" for list",
                    "Pars colour White dimmer Full",
                };
                for (const char *line : lines)
                    if (!tv->runCommand(QString::fromUtf8(line)))
                        fprintf(stderr, "[REEL] rigsong: refused: %s (%s)\n", line,
                                qPrintable(tv->commandMessage()));
                settle();
                const QList<quint32> hits = st->hitsAt(ShowTree::HitScope::List, song);
                if (!hits.isEmpty())
                    *hit = doc->function(st->lookFunction(hits.first()));
                if (hit->isNull())
                    fprintf(stderr, "[REEL] rigsong: no hit\n");
                const ShowTree::CueList *l = st->cueList(song);
                Chaser *ch = l != NULL ? qobject_cast<Chaser *>(doc->function(l->chaser)) : NULL;
                *chaser = ch;
                if (ch == NULL)
                    fprintf(stderr, "[REEL] rigsong: no cue list to light the stage\n");
                else
                {
                    // Off the hit, or the tree keeps previewing it over the
                    // Verse and holds the stage.
                    tv->selectNode(song);
                    settle();
                    stopAll();
                    go(ch, 0);      // Verse, from dark
                    ch->start(doc->masterTimer(), FunctionParent::master());
                }
            }
            *view = overview(QSize(kReelWidth, kReelHeight));
            if (view->isNull())
                return v;
            *camera = (*view)->camera();
            v.grab = view->data();
            return v;
        };
        c.at = [=](int ms) {
            if (!chaser->isNull())
            {
                if (ms >= 7000 && *step == 0)
                    go(chaser->data(), ++*step);        // Pre-chorus
                if (ms >= 13000 && *step == 1)
                    go(chaser->data(), ++*step);        // Chorus
            }
            if (!hit->isNull())
            {
                // Four hits a second apart from 16 s, each held 0.3 s.
                const int t = ms - 16000;
                const bool on = t >= 0 && t < 4000 && t % 1000 < 300;
                Function *f = hit->data();
                if (on && !f->isRunning())
                    f->start(doc->masterTimer(), FunctionParent::master());
                else if (!on && f->isRunning())
                    f->stop(FunctionParent::master());
            }
            if (!view->isNull())
            {
                StructureStudioView::Camera cam = *camera;
                cam.azimuth = -24.0 + 36.0 * ms / 24000.0;
                cam.elevation = 26.0 + 4.0 * qSin(ms / 24000.0 * M_PI);
                (*view)->setCamera(cam);
            }
        };
        c.cleanup = [=]() {
            stopAll();
            closeOverview();
        };
        list << c;
    }

    /* Building a look: Build's Workbench on a scene, its colour look open,
       the colour picked round the wheel while the rig follows (small,
       lower right). */
    {
        Clip c;
        c.name = QStringLiteral("look");
        c.lengthMs = 6000;
        auto picker = std::make_shared<QPointer<QColorDialog>>();
        auto from = std::make_shared<QColor>();
        c.setup = [=]() {
            ReelView v;
            window();
            // Build is a tab of the Everything view (Q228).
            app->setWorkspaceView(App::EverythingView, false);
            settle();
            openScene(QStringLiteral("05 Stage Shape"), QStringLiteral("White"));
            if (pm == NULL)
                return v;
            start(QStringLiteral("05 Stage Shape"));
            *picker = pm->findChild<QColorDialog *>(QStringLiteral("lookColor"));
            if (!picker->isNull())
                *from = (*picker)->currentColor();
            v.pip = overview(QSize(640, 400));
            // Under the scene's rows, clear of the colour picker.
            v.pipAt = QRectF(0.30, 0.56, 0.36, 0.30);
            v.grab = app;
            showTab(pm);
            return v;
        };
        c.at = [=](int ms) {
            if (picker->isNull() || ms < 700)
                return;
            // White to full colour, then once round the wheel.
            const double sat = ease(ms, 700, 1500);
            const int hue = qRound(300.0 + 360.0 * ease(ms, 900, 5600)) % 360;
            (*picker)->setCurrentColor(QColor::fromHsv(hue, qRound(255 * sat), 255));
        };
        c.cleanup = [=]() {
            if (!picker->isNull() && from->isValid())
                (*picker)->setCurrentColor(*from);
            stopAll();
            closeOverview();
            if (pm != NULL)
                pm->m_workbench->clear();
            app->setWorkspaceView(App::ConsoleView, false);
            doc->resetModified();
            settle();
        };
        list << c;
    }

    /* The Show Tree: a production written by typing, cue by cue, in its
       command line. */
    {
        Clip c;
        c.name = QStringLiteral("tree");
        // Each command typed at a steady pace, Enter, a beat to read it.
        const int perChar = 20, hold = 280, gap = 160;
        auto plan = std::make_shared<QList<QPair<int, int>>>();    // start, end of each command
        int t = 400;
        for (int i = 0; i < kTypedCommands; ++i)
        {
            const int len = int(typedPart(i).size());
            *plan << qMakePair(t, t + len * perChar + hold);
            t += len * perChar + hold + gap;
        }
        c.lengthMs = t + 700;
        c.setup = [=]() {
            ReelView v;
            window();
            if (!newShow())
                return v;
            ShowTreeView *view = treeView();
            view->focusCommandLine();
            v.grab = app;
            return v;
        };
        c.at = [=](int ms) {
            ShowTreeView *view = treeView();
            if (view == NULL)
                return;
            QLineEdit *line = view->commandLine();
            for (int i = show->done; i < kTypedCommands; ++i)
            {
                const QPair<int, int> span = plan->at(i);
                if (ms < span.first)
                    break;
                const QString cmd = command(i), typed = typedPart(i);
                if (ms < span.second)
                {
                    const int chars = (ms - span.first) / perChar;
                    if (chars < typed.size())
                        line->setText(typed.left(chars));
                    else if (line->text() != typed && line->text().trimmed() != cmd)
                        line->setText(typed);
                    else if (typed != cmd && line->text() == typed && chars > typed.size() + 4)
                    {
                        // The app's own completion, as Tab gives it.
                        QKeyEvent tab(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
                        QApplication::sendEvent(line, &tab);
                        if (line->text().trimmed() != cmd)
                        {
                            fprintf(stderr, "[REEL] Tab gave: %s\n", qPrintable(line->text()));
                            line->setText(cmd);
                        }
                    }
                    break;
                }
                if (!view->runCommand(cmd))
                    fprintf(stderr, "[REEL] command refused: %s (%s)\n", qPrintable(cmd),
                            qPrintable(view->commandMessage()));
                line->clear();
                show->done = i + 1;
            }
        };
        c.cleanup = [=]() {
            runRest();
            doc->resetModified();
        };
        list << c;
    }

    /* Running it: the Run tab, GO pressed twice, the rig (small)
       following each cue's fade. */
    {
        Clip c;
        c.name = QStringLiteral("go");
        c.lengthMs = 6000;
        auto runner = std::make_shared<QPointer<CueRunner>>();
        auto pressed = std::make_shared<int>(0);
        c.setup = [=]() {
            ReelView v;
            window();
            if (!newShow())
                return v;
            runRest();
            ShowTreeController *st = doc->showTree();
            if (const ShowTree::CueList *l = st->cueList(show->list))
                doc->showControl()->setMainCueList(l->chaser);
            *runner = app->findChild<CueRunner *>(QStringLiteral("runTab"));
            if (runner->isNull())
                return v;
            showTab(runner->data());
            // Operate, as a show is run: no offer to switch on the first GO.
            doc->setMode(Doc::Operate);
            settle();
            v.pip = overview(QSize(640, 400));
            showTab(runner->data());
            // The rig clip's cue faded out before the first frame: GO lights the stage.
            for (int i = 0; i < 80; ++i)
            {
                QThread::msleep(20);
                settle();
            }
            // Over the empty part of the cue list, clear of GO and the timings.
            v.pipAt = QRectF(0.43, 0.30, 0.40, 0.40);
            v.grab = app;
            *pressed = 0;
            return v;
        };
        c.at = [=](int ms) {
            if (runner->isNull())
                return;
            QToolButton *go = (*runner)->findChild<QToolButton *>(QStringLiteral("crGo"));
            static const int kGoAt[] = { 600, 3300 };
            if (*pressed < 2 && ms >= kGoAt[*pressed])
            {
                (*runner)->go();
                ++*pressed;
            }
            // The button held down a moment, as a press shows it.
            if (go != NULL)
            {
                bool down = false;
                for (int i = 0; i < *pressed; ++i)
                    down = down || (ms >= kGoAt[i] && ms < kGoAt[i] + 220);
                go->setDown(down);
            }
        };
        c.cleanup = [=]() {
            doc->showControl()->setMainCueList(Function::invalidId());
            doc->setMode(Doc::Design);
            stopAll();
            closeOverview();
            doc->resetModified();
        };
        list << c;
    }

    /* Focus with a game controller, on a focus call's target page: the left
       stick moves the target across the deck and the spot worked, alone and
       bright over a low blue wash, follows it; RB steps to the other one. (Nudging a head moves nothing in the Rig
       Overview, by design: it corrects the hang of the real one, and the
       picture keeps the beam where it is meant to land.) The controller map
       (small) shows what's pressed. */
    {
        Clip c;
        c.name = QStringLiteral("focus");
        c.lengthMs = 7000;
        auto pad = std::make_shared<QPointer<FocusControlMap>>();
        auto panel = std::make_shared<QPointer<FocusModePanel>>();
        auto last = std::make_shared<int>(0);
        auto nexted = std::make_shared<bool>(false);
        auto wash = std::make_shared<QList<quint32>>();       // two scenes, then their looks
        auto target = std::make_shared<quint32>(StageTarget::invalidId());
        c.setup = [=]() {
            ReelView v;
            window();
            wash->clear();
            if (!prepareShow())
                return v;
            QLCPalette *blue = new QLCPalette(QLCPalette::Color, doc);
            blue->setName(QStringLiteral("Focus Blue"));
            blue->setValue(QStringLiteral("#1c3cff"));
            doc->addPalette(blue);
            QLCPalette *low = new QLCPalette(QLCPalette::Dimmer, doc);
            low->setName(QStringLiteral("Focus Low"));
            low->setValue(70);
            doc->addPalette(low);
            Scene *night = new Scene(doc);
            night->setName(QStringLiteral("Focus Wash"));
            for (const Fixture *fx : doc->fixtures())
                if (fx->name().startsWith(QLatin1String("Par ")))
                    night->addFixture(fx->id());
            night->addPalette(blue->id());
            night->addPalette(low->id());
            doc->addFunction(night);
            /* The spots' irises open, as a show's own look has them: Focus
               mode opens shutter, gobo, prism and frost, not the iris. */
            Scene *iris = new Scene(doc);
            iris->setName(QStringLiteral("Focus Iris"));
            for (const Fixture *fx : doc->fixtures())
                if (fx->name().startsWith(QLatin1String("Spot #")) && fx->fixtureMode() != NULL)
                    for (quint32 ch = 0; ch < fx->channels(); ++ch)
                        if (fx->channel(ch) != NULL && fx->channel(ch)->name() == QLatin1String("Iris"))
                            iris->setValue(fx->id(), ch, 129);
            doc->addFunction(iris);
            *wash << night->id() << iris->id() << blue->id() << low->id();
            night->start(doc->masterTimer(), FunctionParent::master());
            iris->start(doc->masterTimer(), FunctionParent::master());

            StructureStudioView *rig = overview(QSize(kReelWidth, kReelHeight));
            FocusSession::Call call;
            call.name = QStringLiteral("Spots -> Centre");
            call.who = QStringLiteral("Spots");
            for (const Fixture *fx : doc->fixtures())
                if (fx->name().startsWith(QLatin1String("Spot #")))
                    call.fixtures << fx->id();
            for (const StageTarget *t : doc->monitorProperties()->stageTargets())
                if (t->name() == QLatin1String("Centre"))
                {
                    call.target.kind = FocusSession::Reference::Target;
                    call.target.id = t->id();
                    call.targetName = t->name();
                    *target = t->id();
                }
            FocusSession::Options o;
            o.calls << call;
            o.order = FocusSession::AsGiven;
            o.others = FocusSession::OthersDark;
            o.level = 1.0f;
            QString why;
            *panel = FocusModePanel::startWith(doc, app, o, &why, int(FocusSession::KeyboardInput));
            FocusSession *s = doc->programmer()->focusSession();
            if (panel->isNull() || rig == NULL || s == NULL)
            {
                fprintf(stderr, "[REEL] Focus mode did not start: %s\n", qPrintable(why));
                return v;
            }
            s->setFlashEnabled(false);
            if (!s->toggleTargetPage())
                fprintf(stderr, "[REEL] focus: no target page\n");
            // A pool with an edge, a few paces across, for both.
            for (int i = 0; i < s->count(); ++i)
            {
                s->nudgeBeam(-60.0f);
                s->nudgeBeam(12.0f);
                s->next();
            }
            s->setIndex(0);
            FocusControlMap *map = new FocusControlMap(app);
            map->setWindowFlags(Qt::Window);
            map->setMode(FocusControlMap::ControllerMap);
            map->setLabels(FocusControlMap::NameLabels);
            QMap<int, QString> all;
            for (int r = GamepadRole::A; r <= GamepadRole::RightTrigger; ++r)
                if (r != GamepadRole::Guide)
                    all.insert(r, QString());
            map->setControls(all);
            map->setRoleNote(GamepadRole::LeftX, QStringLiteral("move the target"));
            map->setRoleNote(GamepadRole::RB, QStringLiteral("next light"));
            map->resize(700, 420);
            *pad = map;

            // High enough to see the pool's shape on the deck, both trusses in the frame.
            rig->setAngledView(14.0, 22.0);
            StructureStudioView::Camera cam = rig->camera();
            cam.zoomed = true;
            const QPointF middle(rig->width() / 2.0, rig->height() / 2.0);
            cam.scale *= 1.08;
            cam.origin = middle + (cam.origin - middle) * 1.08 + QPointF(0.0, rig->height() * 0.03);
            rig->setCamera(cam);
            *last = 0;
            *nexted = false;
            // The last clip's cue gone and the wash up before the first frame.
            for (int i = 0; i < 60; ++i)
            {
                QThread::msleep(20);
                settle();
            }
            v.grab = rig;
            v.pip = map;
            v.pipAt = QRectF(0.015, 0.745, 0.26, 0.24);
            return v;
        };
        c.at = [=](int ms) {
            FocusSession *s = doc->programmer()->focusSession();
            if (pad->isNull() || s == NULL)
                return;
            FocusControlMap *map = pad->data();
            const double dt = (ms - *last) / 1000.0;
            *last = ms;
            /* The stick: to stage left, across to stage right, RB, then the
               other spot back across and down to the front. y up. */
            auto push = [ms](int from, int to) { return ease(ms, from, from + 200) * (1.0 - ease(ms, to - 200, to)); };
            const double x = 0.8 * push(400, 1500) - 0.95 * push(1700, 3500) + 0.95 * push(4300, 6000);
            const double y = 0.35 * push(1700, 2700) - 0.35 * push(4900, 6200);
            map->setControlValue(GamepadRole::LeftX, float(0.5 + 0.5 * x));
            map->setControlValue(GamepadRole::LeftY, float(0.5 - 0.5 * y));
            // Full over is 4 m a second on the deck.
            const double degrees = 4.0 / double(FocusSession::targetMetresPerDegree());
            if (x != 0.0 || y != 0.0)
                s->nudge(float(x * degrees * dt), float(y * degrees * dt));
            const int nextAt = 3800;
            if (!*nexted && ms >= nextAt)
            {
                s->next();
                *nexted = true;
            }
            map->setControlValue(GamepadRole::RB, ms >= nextAt && ms < nextAt + 350 ? 1.0f : 0.0f);
            if (ms % 1000 == 0)
                if (const StageTarget *t = doc->monitorProperties()->stageTarget(*target))
                {
                    const Fixture *fx = doc->fixture(s->currentFixture());
                    fprintf(stderr, "[REEL] focus: %d ms, %s on %.2f, %.2f m\n", ms,
                            fx != NULL ? qPrintable(fx->name()) : "nothing", t->x(), t->y());
                    // What the spot is sent (a check that its light is on).
                    if (fx != NULL && fx->fixtureMode() != NULL)
                    {
                        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
                        const QByteArray v = fx->universe() < quint32(ua.size())
                                                 ? ua.at(int(fx->universe()))->preGMValues() : QByteArray();
                        doc->inputOutputMap()->releaseUniverses(false);
                        QStringList out;
                        for (quint32 ch = 0; ch < fx->channels(); ++ch)
                        {
                            const QString n = fx->channel(ch)->name();
                            const int addr = int(fx->address() + ch);
                            if (n.contains(QLatin1String("Dimmer")) || n == QLatin1String("Strobe")
                                    || n == QLatin1String("Iris") || n == QLatin1String("Zoom")
                                    || n == QLatin1String("Cyan") || n == QLatin1String("Frost")
                                    || n.startsWith(QLatin1String("Tilt")) || n == QLatin1String("Pan"))
                                out << QStringLiteral("%1=%2").arg(n).arg(addr < v.size() ? uchar(v.at(addr)) : -1);
                        }
                        fprintf(stderr, "[REEL] focus: %s sends %s\n", qPrintable(fx->name()),
                                qPrintable(out.join(QLatin1Char(' '))));
                        if (ms == 2000)
                        {
                            QList<Universe *> us = doc->inputOutputMap()->universes();
                            if (fx->universe() < quint32(us.size()))
                                for (const QSharedPointer<GenericFader> &f : us.at(int(fx->universe()))->faders())
                                    if (!f.isNull())
                                        fprintf(stderr, "[REEL] focus: fader \"%s\" priority %d, %d channels, enabled %d, going %d\n",
                                                qPrintable(f->name()), f->priority(), f->channelsCount(),
                                                int(f->isEnabled()), int(f->deleteRequested()));
                        }
                        const QHash<QPair<int, int>, uchar> w = s->pendingWrites();
                        QStringList mine;
                        for (auto it = w.constBegin(); it != w.constEnd(); ++it)
                            if (it.key().first == int(fx->universe()) && it.key().second >= int(fx->address())
                                    && it.key().second < int(fx->address() + fx->channels()) && it.value() != 0)
                                mine << QStringLiteral("%1=%2").arg(fx->channel(quint32(it.key().second) - fx->address())->name())
                                            .arg(it.value());
                        fprintf(stderr, "[REEL] focus: Focus mode writes %d channels, %s: %s (active %d)\n", int(w.size()),
                                qPrintable(fx->name()), qPrintable(mine.join(QLatin1Char(' '))), int(s->isActive()));
                    }
                }
        };
        c.cleanup = [=]() {
            delete pad->data();
            if (FocusSession *s = doc->programmer()->focusSession())
            {
                s->revertTarget();      // B: back where the show has it
                s->stop();
            }
            stopAll();
            closeOverview();
            for (int i = 0; i < wash->size(); ++i)
                i < 2 ? void(doc->deleteFunction(wash->at(i))) : void(doc->deletePalette(wash->at(i)));
            wash->clear();
            doc->resetModified();
        };
        list << c;
    }

    /* Connections, the same rig: its two universes sent out as Art-Net, one
       after the other, in the settings beside the list. To this computer
       (127.0.0.1, where a visualizer listens): nothing goes onto the network
       of whoever records it, and no address of theirs is in the picture. */
    {
        Clip c;
        c.name = QStringLiteral("connections");
        c.lengthMs = 6000;
        auto done = std::make_shared<int>(0);
        auto tree = []() -> ConnectionsTree * {
            InputOutputManager *io = InputOutputManager::instance();
            return io != NULL ? io->findChild<ConnectionsTree *>() : NULL;
        };
        auto pick = [=](quint32 universe) {
            ConnectionsTree *page = tree();
            QTreeWidget *rows = page != NULL ? page->findChild<QTreeWidget *>() : NULL;
            const QString name = doc->inputOutputMap()->getUniverseNameByIndex(int(universe));
            for (QTreeWidgetItemIterator it(rows); rows != NULL && *it != NULL; ++it)
            {
                rows->setCurrentItem(*it);
                if (page->selectedUniverse() == universe)
                    return;
            }
            fprintf(stderr, "[REEL] connections: no row for %s\n", qPrintable(name));
        };
        auto patch = [=](int nodeUniverse) {
            ConnectionsTree *page = tree();
            QWidget *pane = page != NULL ? page->findChild<QWidget *>(QStringLiteral("connectionPane")) : NULL;
            QComboBox *protocol = pane != NULL ? pane->findChild<QComboBox *>(QStringLiteral("connProtocol")) : NULL;
            QLineEdit *to = pane != NULL ? pane->findChild<QLineEdit *>(QStringLiteral("connTargetIP")) : NULL;
            const int artnet = protocol != NULL ? protocol->findText(QStringLiteral("ArtNet"), Qt::MatchContains) : -1;
            QLineEdit *port = pane != NULL ? pane->findChild<QLineEdit *>(QStringLiteral("connTargetPort")) : NULL;
            if (to == NULL || port == NULL || artnet < 0)
            {
                fprintf(stderr, "[REEL] connections: no Art-Net to pick\n");
                return;
            }
            // In one go: a moment without the address would name the network's interface.
            protocol->setCurrentIndex(artnet);
            to->setText(QStringLiteral("127.0.0.1"));
            port->setText(QString::number(nodeUniverse));
            emit to->textEdited(to->text());
            emit to->editingFinished();
        };
        c.setup = [=]() {
            ReelView v;
            window();
            ConnectionsTree::setArrivalScanEnabled(false);      // no poll onto the network
            InputOutputManager *io = InputOutputManager::instance();
            if (!prepareShow() || io == NULL)
                return v;
            showTab(io);
            io->showStartPage(false);
            settle();
            ConnectionsTree *page = tree();
            QCheckBox *byUniverse = page != NULL ? page->findChild<QCheckBox *>(QStringLiteral("connectionsByUniverse")) : NULL;
            if (byUniverse == NULL)
                return v;
            byUniverse->setChecked(true);
            page->refresh();
            settle();
            pick(0);
            *done = 0;
            v.grab = app;
            return v;
        };
        c.at = [=](int ms) {
            static const int kAt[] = { 1300, 2700, 3900 };
            if (*done < 3 && ms >= kAt[*done])
            {
                *done == 1 ? pick(1) : patch(*done / 2);
                ++*done;
            }
            if (ms == 5000)
                for (quint32 u = 0; u < 2; ++u)
                {
                    if (const OutputPatch *op = doc->inputOutputMap()->outputPatch(u))
                        fprintf(stderr, "[REEL] connections: universe %u to %s, %s\n", u + 1,
                                qPrintable(op->pluginName()), qPrintable(op->outputName()));
                    else
                        fprintf(stderr, "[REEL] connections: universe %u not patched\n", u + 1);
                }
        };
        c.cleanup = [=]() { doc->resetModified(); };
        list << c;
    }

    /* The follow spot: a performer crosses the deck, the two profile spots on
       the downstage truss on them, head to foot. The stick's values go in as a
       controller's do (InputOutputMap::inputValueChanged()) and the
       Followspot look moves its subject with them; the controller map
       (small) shows the stick. */
    {
        Clip c;
        c.name = QStringLiteral("followspot");
        c.lengthMs = 7600;
        struct Spot
        {
            QList<quint32> fixtures, palettes, scenes;
            quint32 subject = StageTarget::invalidId();
            QPointer<FocusControlMap> map;
            int marks = 0;
            bool readouts = true;
            QByteArray before;          // the rig, to be left as it was
        };
        auto spot = std::make_shared<Spot>();
        const quint32 stickUniverse = 9;        // no patch there: the stick's own
        auto stick = [=](double x, double y) {  // -1..1, y up; a HID stick's 0 is up
            InputOutputMap *iom = doc->inputOutputMap();
            emit iom->inputValueChanged(stickUniverse, 0, uchar(qBound(0, qRound(127.5 + 127.5 * x), 255)), QString());
            emit iom->inputValueChanged(stickUniverse, 1, uchar(qBound(0, qRound(127.5 - 127.5 * y), 255)), QString());
        };
        c.setup = [=]() {
            ReelView v;
            window();
            *spot = Spot();
            if (!prepareShow())
                return v;
            if (Monitor *mon = Monitor::instance())
                spot->before = mon->rigSnapshot();
            MonitorProperties *props = doc->monitorProperties();
            for (const Fixture *fx : doc->fixtures())
                if (fx->name().startsWith(QLatin1String("Spot #")))
                    spot->fixtures << fx->id();
            /* One person is what to look at: the marks but the number line,
               and the subject's readout, which would cross them, are off (the
               Rig Overview's Layers and Show menus). */
            spot->marks = props->stageMarks();
            spot->readouts = props->targetPositionsVisible();
            props->setStageMarks(spot->marks & MonitorProperties::NumberLineFlag);
            props->setTargetPositionsVisible(false);

            StageTarget *who = props->addStageTarget();
            who->setName(QStringLiteral("Soloist"));
            who->setKind(StageTarget::Kind::Person);
            who->setPosition(QVector3D(5.6f, 6.0f, 0.0f));
            who->setColor(QColor(255, 180, 0));
            who->setCostumeColor(QColor(205, 45, 60));
            spot->subject = who->id();
            props->notifyStageTargetsChanged();

            auto look = [=](QLCPalette::PaletteType type, const QString &name) {
                QLCPalette *p = new QLCPalette(type, doc);
                p->setName(name);
                doc->addPalette(p);
                spot->palettes << p->id();
                return p;
            };
            QLCPalette *aim = look(QLCPalette::Aim, QStringLiteral("On Soloist"));
            aim->setStageTargetId(who->id());
            QLCPalette *follow = look(QLCPalette::Effect, QStringLiteral("Followspot"));
            follow->setScriptPath(doc->effectScriptRunner()->cache()->scriptPath(QStringLiteral("followspot")));
            follow->setEffectParamValue(FollowSpotFraming::framingKey(), FollowSpotFraming::FullBody);
            QLCPalette *white = look(QLCPalette::Color, QStringLiteral("Spot White"));
            white->setValue(QStringLiteral("#ffffff"));
            QLCPalette *full = look(QLCPalette::Dimmer, QStringLiteral("Spot Full"));
            full->setValue(255);
            QLCPalette *blue = look(QLCPalette::Color, QStringLiteral("Night Blue"));
            blue->setValue(QStringLiteral("#1c3cff"));
            QLCPalette *low = look(QLCPalette::Dimmer, QStringLiteral("Low"));
            low->setValue(120);

            auto scene = [=](const QString &name, const QList<quint32> &fixtures, const QList<QLCPalette *> &looks) {
                Scene *s = new Scene(doc);
                s->setName(name);
                for (quint32 fid : fixtures)
                    s->addFixture(fid);
                for (QLCPalette *p : looks)
                    s->addPalette(p->id());
                doc->addFunction(s);
                spot->scenes << s->id();
                s->start(doc->masterTimer(), FunctionParent::master());
            };
            QList<quint32> pars;
            for (const Fixture *fx : doc->fixtures())
                if (fx->name().startsWith(QLatin1String("Par ")))
                    pars << fx->id();
            scene(QStringLiteral("Night"), pars, { blue, low });
            scene(QStringLiteral("Follow Soloist"), spot->fixtures, { aim, white, full, follow });

            // The stick bound by hand, as Bind does: pan, then tilt.
            ProgrammerController *pc = doc->programmer();
            pc->clearAxisBindings();
            pc->bindPanAxis();
            emit doc->inputOutputMap()->inputValueChanged(stickUniverse, 0, 127, QString());
            pc->bindTiltAxis();
            emit doc->inputOutputMap()->inputValueChanged(stickUniverse, 1, 127, QString());
            // Show time, as the rest of the clip: 20 ms a tick.
            pc->followSpotMover()->setFixedDt(MasterTimer::tick() / 1000.0);

            StructureStudioView *rig = overview(QSize(kReelWidth, kReelHeight));
            if (rig == NULL)
                return v;
            // In on the stage, both trusses just in the frame.
            rig->setAngledView(14.0, 14.0);
            StructureStudioView::Camera cam = rig->camera();
            const double closer = 1.1;
            const QPointF middle(rig->width() / 2.0, rig->height() / 2.0);
            cam.zoomed = true;
            cam.scale *= closer;
            cam.origin = middle + (cam.origin - middle) * closer + QPointF(0.0, rig->height() * 0.045);
            rig->setCamera(cam);

            FocusControlMap *map = new FocusControlMap(app);
            map->setWindowFlags(Qt::Window);
            map->setMode(FocusControlMap::ControllerMap);
            map->setLabels(FocusControlMap::NameLabels);
            QMap<int, QString> all;
            for (int r = GamepadRole::A; r <= GamepadRole::RightTrigger; ++r)
                if (r != GamepadRole::Guide)
                    all.insert(r, QString());
            map->setControls(all);
            map->setRoleNote(GamepadRole::LeftX, QStringLiteral("move the spot"));
            map->setRoleNote(GamepadRole::RightX, QStringLiteral("move it finely"));
            map->resize(700, 420);
            spot->map = map;

            // The looks up and the heads on their subject before the first frame.
            for (int i = 0; i < 40; ++i)
            {
                QThread::msleep(20);
                settle();
            }
            v.grab = rig;
            v.pip = map;
            v.pipAt = QRectF(0.015, 0.745, 0.26, 0.24);
            return v;
        };
        c.at = [=](int ms) {
            if (spot->map.isNull())
                return;
            // Across to centre, a beat there, then on to stage left.
            const double go = ease(ms, 500, 800) * (1.0 - ease(ms, 2900, 3150))
                              + ease(ms, 3900, 4200) * (1.0 - ease(ms, 6500, 6800));
            const double x = 0.48 * go;
            const double y = (ms < 3500 ? -0.25 : 0.25) * go;
            stick(x, y);
            spot->map->setControlValue(GamepadRole::LeftX, float(0.5 + 0.5 * x));
            spot->map->setControlValue(GamepadRole::LeftY, float(0.5 - 0.5 * y));
            if (ms % 1000 == 0)
                if (const StageTarget *t = doc->monitorProperties()->stageTarget(spot->subject))
                    fprintf(stderr, "[REEL] followspot: %d ms, soloist at %.2f, %.2f m (%s)\n", ms, t->x(), t->y(),
                            qPrintable(doc->programmer()->followSpotStatusText()));
        };
        c.cleanup = [=]() {
            ProgrammerController *pc = doc->programmer();
            pc->clearAxisBindings();
            pc->followSpotMover()->setFixedDt(0);
            stopAll();
            closeOverview();
            delete spot->map.data();
            for (quint32 id : std::as_const(spot->scenes))
                doc->deleteFunction(id);
            for (quint32 id : std::as_const(spot->palettes))
                doc->deletePalette(id);
            if (spot->subject != StageTarget::invalidId())
                doc->monitorProperties()->removeStageTarget(spot->subject);
            doc->monitorProperties()->setStageMarks(spot->marks);
            doc->monitorProperties()->setTargetPositionsVisible(spot->readouts);
            doc->monitorProperties()->notifyStageTargetsChanged();
            settle();
            if (Monitor *mon = Monitor::instance())
                if (mon->rigSnapshot() != spot->before)
                    fprintf(stderr, "[REEL] followspot: the rig is not as it was\n");
            *spot = Spot();
            doc->resetModified();
        };
        list << c;
    }

    /* Laying out the stage in the Lighting Studio, from above: the bare
       floor, then the deck with its curtain line and apron, three risers,
       the downstage truss and its pars one by one, the upstage truss and
       its movers, the two follow spots in among the pars. The finished plot
       is the demo's rig plus the spots, the deck and risers; each step is a
       snapshot of it with the later parts taken off, put back in order (Monitor::restoreRig() redraws the plot). */
    {
        Clip c;
        c.name = QStringLiteral("studio");
        c.lengthMs = 8000;
        struct Layout
        {
            QByteArray original;        // the demo's rig, put back after
            QList<QByteArray> steps;    // bare floor first
            QList<int> at;              // ms each step after the first goes in
            int shown = -1;
        };
        auto layout = std::make_shared<Layout>();
        c.setup = [=]() {
            ReelView v;
            window();
            Monitor *mon = studioFromAbove();
            if (mon == NULL || !prepareShow())
                return v;

            MonitorProperties *props = mon->m_props;
            *layout = Layout();
            layout->original = mon->rigSnapshot();

            // The finished plot: the deck, its marks and three risers.
            const float u = props->gridUnitMetres();
            const QVector3D grid = props->gridSize();
            const float deckH = 0.9f;
            StagePlatform *deck = props->addPlatform();
            deck->setName(QStringLiteral("Deck"));
            deck->setOriginX(1.0f * u);
            deck->setOriginY(0.5f * u);
            deck->setWidth((grid.x() - 2.0f) * u);
            deck->setDepth((grid.z() - 3.0f) * u);
            deck->setHeight(deckH);
            deck->setColor(QColor(84, 92, 110));
            props->setStageMarks(MonitorProperties::CentreLineFlag | MonitorProperties::CurtainLineFlag
                                 | MonitorProperties::NumberLineFlag | MonitorProperties::ApronFlag);
            /* The apron's label hangs under the curtain line, which runs
               through the pars by default: the line a little downstage of
               them, and a deeper apron to make up for it. */
            props->setCurtainLineY(props->curtainLineY() + 1.25f * u);
            props->setApronDepth(props->autoApronDepth() + 1.5f * u);
            props->setApronFrontCurve(0.5f * u);
            // Risers in metres, whatever the grid's unit: upstage of the US truss.
            const float mid = grid.x() * u / 2.0f;
            struct RiserSpec { const char *name; float x, y, w, d, h; };
            const RiserSpec risers[] = {
                { "Riser SR", mid - 4.8f, 0.6f, 3.2f, 1.6f, 0.4f },
                { "Riser C",  mid - 1.6f, 0.3f, 3.2f, 1.9f, 0.6f },
                { "Riser SL", mid + 1.6f, 0.6f, 3.2f, 1.6f, 0.4f },
            };
            QList<quint32> riserIds;
            for (const RiserSpec &r : risers)
            {
                StagePlatform *p = props->addPlatform();
                p->setName(QString::fromLatin1(r.name));
                p->setOriginX(r.x);
                p->setOriginY(r.y);
                p->setWidth(r.w);
                p->setDepth(r.d);
                p->setHeight(deckH + r.h);
                p->setColor(QColor(136, 148, 174));
                riserIds << p->id();
            }
            mon->m_graphicsView->updatePlatforms();

            /* The demo's pars are not aimed (their beams go straight up):
               upstage and down onto the deck, so the cues light the stage. */
            for (const Fixture *fx : doc->fixtures())
            {
                if (fx == NULL || !fx->name().startsWith(QLatin1String("Par ")))
                    continue;
                FixtureRigProps rp = props->fixtureRigProps(fx->id());
                rp.fixedAim = true;
                rp.panZeroDir = 180.0f;     // upstage
                rp.aimDown = 50.0f;
                props->setFixtureRigProps(fx->id(), rp);
            }

            /* Then take it apart, last part first, a snapshot after each:
               the follow spots, the movers and the upstage truss, the pars and the
               downstage truss, the risers, the deck and marks. */
            auto fixtureNamed = [doc](const QString &name) -> quint32 {
                for (Fixture *fx : doc->fixtures())
                    if (fx->name() == name)
                        return fx->id();
                return Fixture::invalidId();
            };
            auto trussNamed = [props](const QString &name) -> quint32 {
                for (Truss *t : props->trusses())
                    if (t->name() == name)
                        return t->id();
                return UINT_MAX;
            };
            QList<QByteArray> back;
            back << mon->rigSnapshot();
            auto takeOff = [&](const QString &kind, int count, const QString &trussName) {
                for (int i = count; i >= 1; --i)
                {
                    const quint32 fid = fixtureNamed(QStringLiteral("%1 #%2").arg(kind).arg(i));
                    if (fid == Fixture::invalidId())
                        continue;
                    props->removeFixture(fid);
                    back << mon->rigSnapshot();
                }
                const quint32 tid = trussNamed(trussName);
                if (tid != UINT_MAX)
                {
                    props->removeTruss(tid);
                    back << mon->rigSnapshot();
                }
            };
            takeOff(QStringLiteral("Spot"), 2, QString());
            takeOff(QStringLiteral("Mover"), 8, QStringLiteral("US Truss"));
            takeOff(QStringLiteral("Par"), 8, QStringLiteral("DS Truss"));
            for (int i = riserIds.size() - 1; i >= 0; --i)
            {
                props->removePlatform(riserIds.at(i));
                back << mon->rigSnapshot();
            }
            props->removePlatform(deck->id());
            props->setStageMarks(MonitorProperties::NoStageMarks);
            props->setApronAuto(true);
            back << mon->rigSnapshot();
            for (int i = back.size() - 1; i >= 0; --i)
                layout->steps << back.at(i);

            /* When each goes in: the deck, the risers a beat apart, then
               each truss with its fixtures in quick order; the whole rig
               held at the end. */
            const int n = layout->steps.size() - 1;
            int t = 500;
            for (int i = 0; i < n; ++i)
            {
                layout->at << t;
                /* A beat after the deck, each riser, each truss, the
                   last par and the last mover; fixtures follow one another
                   quickly. Steps: deck, 3 risers, DS truss, 8 pars, US
                   truss, 8 movers, 2 spots. */
                const bool piece = i <= 4 || i == 12 || i == 13 || i == 21;
                t += piece ? 450 : 160;
            }
            if (t > 8000 - 1300)
                fprintf(stderr, "[REEL] studio: %d ms of steps, little hold at the end\n", t);

            mon->restoreRig(layout->steps.first());
            reloadLists(mon);
            doc->resetModified();
            layout->shown = 0;
            start(QStringLiteral("05 Stage Shape"));
            settle();
            v.grab = app;
            return v;
        };
        c.at = [=](int ms) {
            Monitor *mon = Monitor::instance();
            if (mon == NULL || layout->steps.isEmpty())
                return;
            int want = 0;
            while (want < layout->at.size() && ms >= layout->at.at(want))
                ++want;
            if (want != layout->shown)
            {
                mon->restoreRig(layout->steps.at(want));
                // The Inventory lists what still waits: one fewer each time.
                reloadLists(mon);
                layout->shown = want;
            }
        };
        c.cleanup = [=]() {
            Monitor *mon = Monitor::instance();
            stopAll();
            /* The stage stays as laid out, deck and risers and all: every
               clip after this one is the same show on the same stage. */
            if (mon != NULL && !layout->steps.isEmpty())
                mon->restoreRig(layout->steps.last());
            *layout = Layout();
            doc->resetModified();
            settle();
        };
        list << c;
    }

    /* Recorded in the story's order: the fixtures added, the stage laid out
       with them (the others are on it), its universes sent out, the looks
       and cues before the stage is lit by them, then GO, then focus, then the follow spot. */
    const QStringList story = { QStringLiteral("inventory"), QStringLiteral("studio"),
                                QStringLiteral("connections"), QStringLiteral("look"), QStringLiteral("tree"),
                                QStringLiteral("rig"), QStringLiteral("rigcalm"), QStringLiteral("rigsong"), QStringLiteral("go"), QStringLiteral("focus"),
                                QStringLiteral("followspot") };
    QList<Clip> ordered;
    for (const QString &name : story)
        for (const Clip &c : std::as_const(list))
            if (c.name == name)
                ordered << c;
    return ordered;
}
