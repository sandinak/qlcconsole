/* Show Review's checks over the Virtual Console (docs/design/SHOW_REVIEW.md
   section 3.4, and CUE-13): hits nobody can fire, buttons with no function,
   the same key or input on two widgets, Cue Runners on no list, and cue
   lists nothing can play. They read the VcIndex -- what the Virtual Console
   holds, with or without its UI -- and the Show Tree. A Doc with no Virtual
   Console source has no index, and these stay quiet. */

#include <QCoreApplication>
#include <QKeySequence>
#include <QMap>
#include <QSet>
#include <algorithm>

#include "showreviewcontext.h"
#include "showtreecontroller.h"
#include "inputoutputmap.h"
#include "controlmap.h"
#include "hitbuttons.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowReview", text);
}

static QString trn(const char *text, int n)
{
    return QCoreApplication::translate("ShowReview", text, nullptr, n);
}

static const quint32 kInvalid = 0xFFFFFFFF;

static QString vcKey(const VcWidget &w)
{
    return QStringLiteral("vc:%1").arg(w.id);
}

/** "Button 'Haze on' (in 'Busk')" */
static QString widgetText(const VcIndex &vc, int index)
{
    const VcWidget &w = vc.widgets.at(index);
    QString kind;
    if (w.type == QLatin1String("Button"))
        kind = tr("Button");
    else if (w.type == QLatin1String("Slider"))
        kind = tr("Slider");
    else if (w.type == QLatin1String("CueList"))
        kind = tr("Cue List");
    else if (w.type == QLatin1String("CueRunner"))
        kind = tr("Cue Runner");
    else if (w.type == QLatin1String("Matrix"))
        kind = tr("Matrix");
    else if (w.type == QLatin1String("Properties"))
        return w.label();
    else
        kind = tr("Widget");
    return QStringLiteral("%1 '%2' (%3)").arg(kind, w.label(), vc.place(index));
}

static QString inputText(quint32 universe, quint32 channel)
{
    return tr("universe %1, channel %2").arg(universe + 1).arg(channel + 1);
}

/** The first few names of @a names, then how many more. */
static QString nameList(const QStringList &names, int max = 3)
{
    QStringList head = names.mid(0, max);
    QString s = head.join(QStringLiteral(", "));
    if (names.count() > max)
        s = trn("%1 and %n more", names.count() - max).arg(s);
    return s;
}

/****************************************************************************
 * VC-03 Hits nobody can fire
 ****************************************************************************/

/** The boards of this show, by their profiles: here or kept while they are
 *  away. One set to Busking fires no hits. */
static QStringList showBoards(ReviewContext &ctx)
{
    const HitButtons *buttons = ctx.doc()->hitButtons();
    QStringList boards = ctx.options().boards;
    if (ctx.options().outputsLoaded && ctx.doc()->inputOutputMap() != nullptr)
    {
        boards.clear();
        const InputOutputMap *iom = ctx.doc()->inputOutputMap();
        for (quint32 u = 0; u < iom->universesCount(); ++u)
            if (const QString board = iom->boardProfileName(u); !board.isEmpty() && !boards.contains(board))
                boards << board;
    }
    for (int i = boards.count() - 1; i >= 0; --i)
        if (buttons == nullptr || buttons->isBusking(boards.at(i)))
            boards.removeAt(i);
    return boards;
}

static void vc03(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const VcIndex &vc = ctx.vc();
    if (!vc.available)
        return;
    Doc *doc = ctx.doc();
    ShowTreeController *st = doc->showTree();
    const QSet<quint32> hits = vc.hitsFired();
    const QSet<quint32> functions = vc.functionsUsed();
    QSet<quint32> mapped;       // hits and functions the control map fires
    if (doc->controlMap() != nullptr)
        for (const ControlMap::Binding &b : doc->controlMap()->bindings())
            if (b.target.type == ControlMap::HitTarget || b.target.type == ControlMap::FunctionTarget)
                mapped.insert(b.target.id);
    /* Hit buttons are there without a trigger: a cue's H1 to H4 and the
       show's 1 to 4 on the game controller, more on a board. */
    const HitButtons *buttons = doc->hitButtons();
    QStringList boards = showBoards(ctx);
    if (buttons != nullptr)
        boards.prepend(HitButtons::padBoard());
    for (const Production &p : st->productions())
    {
        const CueList *looks = p.looks();
        if (looks == nullptr)
            continue;
        for (const Cue &hit : looks->cues)
        {
            const quint32 fn = st->lookFunction(hit.id);
            if (hits.contains(hit.id) || mapped.contains(hit.id))
                continue;
            if (fn != kInvalid && (functions.contains(fn) || mapped.contains(fn)
                                   || !doc->getUsage(fn).isEmpty()))
                continue;
            const int job = st->hitButtonJob(hit.id);
            if (job != HitButtons::Nothing
                && std::any_of(boards.constBegin(), boards.constEnd(), [buttons, job](const QString &board) {
                       return buttons->buttonFor(board, job) != nullptr;
                   }))
                continue;
            const QString name = st->cueLabel(*looks, looks->indexOf(hit.id));    // "1.1.2.H1 Ahhh"
            out << ReviewContext::make(QStringLiteral("VC-03"), ReviewFinding::Warning,
                (hit.scope == HitScope::Cue
                     ? tr("Hit '%1' has no button: none on the game controller, this show's boards or the "
                          "Virtual Console, and no key. Only the Run tab and Sub GO play it.")
                     : tr("Hit '%1' has no button: none on the game controller, this show's boards or the "
                          "Virtual Console, and no key. Only the Run tab plays it.")).arg(name),
                { QStringLiteral("list:%1/cue:%2").arg(looks->id).arg(hit.id) },
                QByteArray::number(fn), QStringLiteral("cue"), QVariantList() << hit.id);
        }
    }
}

/****************************************************************************
 * VC-04 Buttons with no function
 ****************************************************************************/

static void vc04(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const VcIndex &vc = ctx.vc();
    if (!vc.available)
        return;
    Doc *doc = ctx.doc();
    ShowTreeController *st = doc->showTree();
    auto add = [&](int i, const QString &message, const QByteArray &fp) {
        const VcWidget &w = vc.widgets.at(i);
        out << ReviewContext::make(QStringLiteral("VC-04"), ReviewFinding::Warning, message,
                                   { vcKey(w) }, fp, QStringLiteral("vc"), QVariantList() << w.id);
    };
    for (int i = 0; i < vc.widgets.count(); ++i)
    {
        const VcWidget &w = vc.widgets.at(i);
        if (w.id == kInvalid)
            continue;
        const bool button = w.type == QLatin1String("Button");
        const bool plays = button && (w.action.isEmpty() || w.action == QLatin1String("Toggle")
                                      || w.action == QLatin1String("Flash"));
        if (plays || w.type == QLatin1String("Matrix")
            || (w.type == QLatin1String("Slider") && w.mode == QLatin1String("Playback")))
        {
            bool hit = false;
            for (quint32 h : w.hits)
                hit = hit || st->isLook(h);
            if (hit || (w.function != kInvalid && doc->function(w.function) != nullptr))
                continue;
            const QByteArray fp = QByteArray::number(w.function);
            add(i, w.function != kInvalid
                    ? tr("%1 does nothing: its function was deleted.").arg(widgetText(vc, i))
                    : tr("%1 does nothing: it has no function.").arg(widgetText(vc, i)), fp);
        }
        else if (w.type == QLatin1String("Slider") && w.mode == QLatin1String("Level"))
        {
            QList<quint32> gone;
            for (const auto &ch : w.levelChannels)
                if (doc->fixture(ch.first) == nullptr && !gone.contains(ch.first))
                    gone << ch.first;
            if (gone.isEmpty())
                continue;
            std::sort(gone.begin(), gone.end());
            QByteArray fp;
            for (quint32 f : gone)
                fp += QByteArray::number(f) + ',';
            add(i, trn("%1 sets channels of %n fixture(s) that were deleted.", gone.count())
                       .arg(widgetText(vc, i)), fp);
        }
        else if (w.type == QLatin1String("CueList"))
        {
            if (w.chaser != kInvalid && doc->function(w.chaser) != nullptr)
                continue;
            add(i, w.chaser != kInvalid
                    ? tr("%1 shows a cue list that was deleted.").arg(widgetText(vc, i))
                    : tr("%1 has no cue list.").arg(widgetText(vc, i)), QByteArray::number(w.chaser));
        }
    }
}

/****************************************************************************
 * VC-05 Same key twice, VC-06 Same input twice
 ****************************************************************************/

/** A key as one spelling, so "ctrl+b" and "Ctrl+B" are one key. */
static QString normalKey(const QString &key)
{
    return QKeySequence(key, QKeySequence::PortableText).toString(QKeySequence::PortableText);
}

/** The keys Operate itself answers to, and what they do: the GO keys
 *  (App::m_cueGoAction and friends) and Space. */
static QMap<QString, QString> appShortcuts()
{
    QMap<QString, QString> m;
    auto put = [&m](const QKeySequence &k, const QString &what) {
        m.insert(k.toString(QKeySequence::PortableText), what);
    };
    put(QKeySequence(Qt::CTRL | Qt::Key_Return), tr("GO"));
    put(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Return), tr("Back"));
    put(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Return), tr("Sub GO"));
    put(QKeySequence(Qt::CTRL | Qt::ALT | Qt::SHIFT | Qt::Key_Return), tr("Sub Back"));
    put(QKeySequence(Qt::Key_Space), tr("GO in a Cue Runner"));
    return m;
}

struct Holder
{
    int widget;
    QString role;
};

/** Of @a holders, those that can be live with another widget among them. */
static QList<Holder> clashing(const VcIndex &vc, const QList<Holder> &holders,
                              const std::function<bool(const Holder &, const Holder &)> &differ)
{
    QList<Holder> out;
    for (int a = 0; a < holders.count(); ++a)
    {
        bool clash = false;
        for (int b = 0; b < holders.count() && !clash; ++b)
            clash = a != b && holders.at(a).widget != holders.at(b).widget
                    && vc.canBeLiveTogether(holders.at(a).widget, holders.at(b).widget)
                    && differ(holders.at(a), holders.at(b));
        if (clash)
            out << holders.at(a);
    }
    return out;
}

static QStringList holderNames(const VcIndex &vc, const QList<Holder> &holders)
{
    QStringList names;
    for (const Holder &h : holders)
    {
        QString n = widgetText(vc, h.widget);
        if (!h.role.isEmpty())
            n = tr("%1, %2").arg(n, h.role);
        if (!names.contains(n))
            names << n;
    }
    return names;
}

static void vc05(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const VcIndex &vc = ctx.vc();
    if (!vc.available)
        return;
    QMap<QString, QList<Holder>> byKey;
    for (int i = 0; i < vc.widgets.count(); ++i)
        for (const VcBinding &b : vc.widgets.at(i).bindings)
            if (!b.key.isEmpty())
                byKey[normalKey(b.key)] << Holder { i, b.role };
    for (auto it = byKey.constBegin(); it != byKey.constEnd(); ++it)
    {
        const QString shown = QKeySequence(it.key(), QKeySequence::PortableText).toString(QKeySequence::NativeText);
        const QList<Holder> clash = clashing(vc, it.value(), [](const Holder &, const Holder &) { return true; });
        if (clash.count() >= 2)
        {
            QStringList targets;
            QByteArray fp = it.key().toUtf8();
            for (const Holder &h : clash)
            {
                targets << vcKey(vc.widgets.at(h.widget));
                fp += '|' + QByteArray::number(vc.widgets.at(h.widget).id) + h.role.toUtf8();
            }
            targets.removeDuplicates();
            const QStringList names = holderNames(vc, clash);
            out << ReviewContext::make(QStringLiteral("VC-05"), ReviewFinding::Warning,
                tr("Key %1 is on %2: one press does both.").arg(shown, names.count() == 2
                       ? tr("both %1 and %2").arg(names.at(0), names.at(1)) : nameList(names)),
                targets, fp, QStringLiteral("vc"),
                QVariantList() << vc.widgets.at(clash.first().widget).id);
        }
    }
    // A key Operate answers to itself.
    const QMap<QString, QString> app = appShortcuts();
    for (auto it = byKey.constBegin(); it != byKey.constEnd(); ++it)
    {
        auto what = app.constFind(it.key());
        if (what == app.constEnd())
            continue;
        for (const Holder &h : it.value())
        {
            const VcWidget &w = vc.widgets.at(h.widget);
            if (w.id == kInvalid)
                continue;
            out << ReviewContext::make(QStringLiteral("VC-05"), ReviewFinding::Warning,
                tr("Key %1 on %2 is also %3 in Operate: one press does both.")
                    .arg(QKeySequence(it.key(), QKeySequence::PortableText).toString(QKeySequence::NativeText),
                         holderNames(vc, { h }).first(), what.value()),
                { vcKey(w), QStringLiteral("shortcut:") + it.key() }, it.key().toUtf8() + h.role.toUtf8(),
                QStringLiteral("vc"), QVariantList() << w.id);
        }
    }
}

/** What a binding does, so two on one input that do the same aren't a clash. */
static QString jobOf(const VcWidget &w, const QString &role)
{
    return QStringLiteral("%1/%2/%3/%4/%5/%6").arg(w.type, role).arg(w.function).arg(w.chaser)
        .arg(w.follow).arg(w.group);
}

static void vc06(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const VcIndex &vc = ctx.vc();
    if (!vc.available)
        return;
    QMap<QPair<quint32, quint32>, QList<Holder>> byInput;
    for (int i = 0; i < vc.widgets.count(); ++i)
        for (const VcBinding &b : vc.widgets.at(i).bindings)
            if (b.hasInput)
                byInput[qMakePair(b.universe, b.channel)] << Holder { i, b.role };
    for (auto it = byInput.constBegin(); it != byInput.constEnd(); ++it)
    {
        const QList<Holder> clash = clashing(vc, it.value(), [&vc](const Holder &a, const Holder &b) {
            return jobOf(vc.widgets.at(a.widget), a.role) != jobOf(vc.widgets.at(b.widget), b.role);
        });
        if (clash.count() < 2)
            continue;
        QStringList targets;
        QByteArray fp = QByteArray::number(it.key().first) + '/' + QByteArray::number(it.key().second);
        for (const Holder &h : clash)
        {
            targets << vcKey(vc.widgets.at(h.widget));
            fp += '|' + QByteArray::number(vc.widgets.at(h.widget).id) + h.role.toUtf8();
        }
        targets.removeDuplicates();
        const QStringList names = holderNames(vc, clash);
        out << ReviewContext::make(QStringLiteral("VC-06"), ReviewFinding::Warning,
            tr("Input %1 fires %2: one control, two jobs.").arg(inputText(it.key().first, it.key().second),
                names.count() == 2 ? tr("both %1 and %2").arg(names.at(0), names.at(1)) : nameList(names)),
            targets, fp, QStringLiteral("vc"), QVariantList() << vc.widgets.at(clash.first().widget).id);
    }
}

/****************************************************************************
 * VC-08 Cue Runner on no list
 ****************************************************************************/

static void vc08(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const VcIndex &vc = ctx.vc();
    if (!vc.available)
        return;
    ShowTreeController *st = ctx.doc()->showTree();
    bool anyList = false;
    for (const Production &p : st->productions())
        anyList = anyList || !st->playableLists(p.id).isEmpty();
    for (int i = 0; i < vc.widgets.count(); ++i)
    {
        const VcWidget &w = vc.widgets.at(i);
        if (w.type != QLatin1String("CueRunner") || w.id == kInvalid)
            continue;
        QString message;
        if (w.follows)
        {
            const CueList *l = st->cueList(w.follow);
            if (l == nullptr)
                message = tr("%1 follows a cue list that was deleted.");
            else if (l->looks || l->isSubCues())
                message = tr("%1 follows a list that isn't one GO can play.");
        }
        else if (!anyList)
            message = tr("%1 follows the current production, and the show has no cue list.");
        if (message.isEmpty())
            continue;
        out << ReviewContext::make(QStringLiteral("VC-08"), ReviewFinding::Warning,
            message.arg(widgetText(vc, i)), { vcKey(w) },
            QByteArray::number(w.follow) + (w.follows ? "f" : "c"), QStringLiteral("vc"),
            QVariantList() << w.id);
    }
}

/****************************************************************************
 * CUE-13 A list nothing can play
 ****************************************************************************/

static void cue13(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const VcIndex &vc = ctx.vc();
    if (!vc.available)
        return;
    Doc *doc = ctx.doc();
    ShowTreeController *st = doc->showTree();
    const QSet<quint32> functions = vc.functionsUsed();
    QSet<quint32> followed;
    for (const VcWidget &w : vc.widgets)
        if (w.follows)
            followed.insert(w.follow);
    QSet<quint32> listsMapped, functionsMapped;
    if (doc->controlMap() != nullptr)
        for (const ControlMap::Binding &b : doc->controlMap()->bindings())
        {
            if (b.target.type == ControlMap::CueListTarget)
                listsMapped.insert(b.target.id);
            else if (b.target.type == ControlMap::CueTarget)
            {
                if (const CueList *l = st->listOfCue(b.target.id))
                    listsMapped.insert(l->id);
            }
            else if (b.target.type == ControlMap::FunctionTarget)
                functionsMapped.insert(b.target.id);
        }
    for (const Production &p : st->productions())
    {
        const quint32 main = st->mainList(p.id);
        for (const CueList &list : p.lists)
        {
            if (list.looks || list.isSubCues() || list.id == main || list.followTimecode
                || followed.contains(list.id) || listsMapped.contains(list.id))
                continue;
            if (list.chaser != kInvalid && (functions.contains(list.chaser)
                                            || functionsMapped.contains(list.chaser)
                                            || !doc->getUsage(list.chaser).isEmpty()))
                continue;
            out << ReviewContext::make(QStringLiteral("CUE-13"), ReviewFinding::Warning,
                tr("List '%1' can't be played: it isn't the main list and nothing on the Virtual "
                   "Console runs it.").arg(list.name),
                { QStringLiteral("list:%1").arg(list.id) }, QByteArray::number(list.chaser),
                QStringLiteral("list"), QVariantList() << list.id);
        }
    }
}


/****************************************************************************
 * VC-02 A hit that overrides a wider one
 ****************************************************************************/

static void vc02(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const VcIndex &vc = ctx.vc();
    if (!vc.available)
        return;
    ShowTreeController *st = ctx.doc()->showTree();
    QSet<QPair<quint32, quint32>> done;
    auto stageOf = [&](quint32 hit, const CueList **list) {
        QHash<QPair<quint32, QString>, QPair<QString, QString>> none;
        const CueList *l = st->listOfCue(hit);
        if (l == nullptr || !l->looks)
            return none;
        const int at = l->indexOf(hit);
        const QList<ResolvedCue> &res = ctx.resolved(*l);
        if (at < 0 || res.count() != l->cues.count())
            return none;
        *list = l;
        return ShowReviewChecks::hitStage(ctx, res.at(at));
    };
    for (const VcWidget &w : vc.widgets)
    {
        if (w.hits.count() < 2)
            continue;
        for (quint32 narrow : w.hits)
            for (quint32 wide : w.hits)
            {
                if (narrow == wide || !st->hitOverrides(narrow, wide)
                    || done.contains(qMakePair(narrow, wide)))
                    continue;
                const CueList *ln = nullptr, *lw = nullptr;
                const auto a = stageOf(narrow, &ln), b = stageOf(wide, &lw);
                if (ln == nullptr || lw == nullptr)
                    continue;
                QList<quint32> shared;
                for (auto it = a.constBegin(); it != a.constEnd(); ++it)
                    if (b.contains(it.key()) && !shared.contains(it.key().first))
                        shared << it.key().first;
                if (shared.isEmpty())
                    continue;
                std::sort(shared.begin(), shared.end());
                done.insert(qMakePair(narrow, wide));
                QStringList fixtures;
                for (quint32 fid : shared.mid(0, 3))
                    fixtures << ctx.fixtureName(fid);
                QByteArray fp = QByteArray::number(narrow) + '>' + QByteArray::number(wide);
                for (quint32 fid : shared)
                    fp += ',' + QByteArray::number(fid);
                const Cue *cn = ln->cue(narrow), *cw = lw->cue(wide);
                const QString nameN = cn != nullptr && !cn->name.isEmpty() ? cn->name : st->cueLabel(*ln, ln->indexOf(narrow));
                const QString nameW = cw != nullptr && !cw->name.isEmpty() ? cw->name : st->cueLabel(*lw, lw->indexOf(wide));
                out << ReviewContext::make(QStringLiteral("VC-02"), ReviewFinding::Note,
                    tr("Hit '%1' (%2) overrides '%3' (%4) on %5, where both set the same things: "
                       "while its place is live, the button fires it instead.")
                        .arg(nameN, st->hitPlace(narrow), nameW, st->hitPlace(wide), nameList(fixtures)),
                    { QStringLiteral("list:%1/cue:%2").arg(ln->id).arg(narrow),
                      QStringLiteral("list:%1/cue:%2").arg(lw->id).arg(wide) },
                    fp, QStringLiteral("cue"), QVariantList() << narrow);
            }
    }
}

/****************************************************************************
 * VC-13 A busk function and a cue fight over the same fixtures
 ****************************************************************************/

static void vc13(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const VcIndex &vc = ctx.vc();
    if (!vc.available)
        return;
    ShowTreeController *st = ctx.doc()->showTree();
    // Build's functions on a button, matrix or playback slider: the busking
    // path. A list's own chaser is the cued path; a hidden one is the tree's.
    QSet<quint32> own;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            if (l.chaser != kInvalid)
                own.insert(l.chaser);
    QHash<quint32, int> widgetOf;
    QSet<quint32> busk;
    for (int i = 0; i < vc.widgets.count(); ++i)
        for (quint32 fid : vc.widgets.at(i).allFunctions())
        {
            Function *f = ctx.doc()->function(fid);
            if (f == nullptr || !f->isVisible() || own.contains(fid)
                || st->lookOfFunction(fid) != kInvalid)     // a hit is the tree's, not Build's
                continue;
            busk.insert(fid);
            if (!widgetOf.contains(fid))
                widgetOf.insert(fid, i);
        }
    for (const ShowTreeController::BuskFight &f : st->buskFights(busk))
    {
        const CueList *list = st->cueList(f.listId);
        const Cue *cue = list != nullptr ? list->cue(f.cueId) : nullptr;
        if (list == nullptr || cue == nullptr)
            continue;
        QStringList fixtures;
        for (quint32 fid : f.fixtures.mid(0, 3))
            fixtures << ctx.fixtureName(fid);
        QString where = ctx.cueText(*list, list->indexOf(f.cueId));
        if (f.cues > 1)
            where = trn("%1 and %n more cue(s)", f.cues - 1).arg(where);
        QByteArray fp = QByteArray::number(f.function) + '>' + QByteArray::number(f.listId);
        for (quint32 fid : f.fixtures)
            fp += ',' + QByteArray::number(fid);
        out << ReviewContext::make(QStringLiteral("VC-13"), ReviewFinding::Warning,
            tr("Busk '%1' (%2) and %3 both light %4: while the button is on, whichever "
               "started last wins those channels. Keep the busk look off them, or park the "
               "cue list while you busk.")
                .arg(ctx.functionName(f.function), vc.place(widgetOf.value(f.function)), where,
                     nameList(fixtures)),
            { QStringLiteral("fn:%1").arg(f.function),
              QStringLiteral("list:%1/cue:%2").arg(f.listId).arg(f.cueId) },
            fp, QStringLiteral("cue"), QVariantList() << f.cueId);
    }
}

/****************************************************************************
 * VC-07 Inputs from a universe with no input
 ****************************************************************************/

static void vc07(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const VcIndex &vc = ctx.vc();
    if (!vc.available)
        return;
    QMap<quint32, QList<int>> byUniverse;       // universe -> widgets listening
    for (int i = 0; i < vc.widgets.count(); ++i)
        for (const VcBinding &b : vc.widgets.at(i).bindings)
            if (b.hasInput && !ctx.universeHasInput(b.universe) && !byUniverse[b.universe].contains(i))
                byUniverse[b.universe] << i;
    for (auto it = byUniverse.constBegin(); it != byUniverse.constEnd(); ++it)
    {
        QStringList targets;
        QByteArray fp = QByteArray::number(it.key());
        QStringList labels;
        for (int i : it.value())
        {
            const VcWidget &w = vc.widgets.at(i);
            targets << vcKey(w);
            fp += '|' + QByteArray::number(w.id);
            labels << widgetText(vc, i);
        }
        targets.removeDuplicates();
        out << ReviewContext::make(QStringLiteral("VC-07"), ReviewFinding::Warning,
            trn("%n widget(s) listen to universe %1, which has no input patched: %2. Nothing can reach "
                "them. Patch an input there, or move them.", it.value().count())
                .arg(it.key() + 1).arg(nameList(labels)),
            targets, fp, QStringLiteral("vc"), QVariantList() << vc.widgets.at(it.value().first()).id);
    }
}

/****************************************************************************
 * VC-09 A VC Cue List on an upgraded chaser
 ****************************************************************************/

static void vc09(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const VcIndex &vc = ctx.vc();
    if (!vc.available)
        return;
    Doc *doc = ctx.doc();
    ShowTreeController *st = doc->showTree();
    for (int i = 0; i < vc.widgets.count(); ++i)
    {
        const VcWidget &w = vc.widgets.at(i);
        if (w.type != QLatin1String("CueList") || w.chaser == kInvalid || w.id == kInvalid)
            continue;
        for (const Production &p : st->productions())
            for (const CueList &list : p.lists)
            {
                if (!list.inPlace)
                    continue;
                for (const CueList::Original &o : list.originals)
                {
                    if (o.function != w.chaser || doc->function(o.function) == nullptr)
                        continue;
                    out << ReviewContext::make(QStringLiteral("VC-09"), ReviewFinding::Warning,
                        tr("%1 runs the old chaser '%2', not the Show Tree list '%3' made from it. "
                           "Point it at the list.")
                            .arg(widgetText(vc, i), doc->function(o.function)->name(), list.name),
                        { vcKey(w), QStringLiteral("list:%1").arg(list.id) },
                        QByteArray::number(o.function) + '>' + QByteArray::number(list.id),
                        QStringLiteral("vc"), QVariantList() << w.id);
                }
            }
    }
}

/****************************************************************************
 * CUE-15 Sub GO with no Sub GO
 ****************************************************************************/

static void cue15(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const VcIndex &vc = ctx.vc();
    if (!vc.available)
        return;
    ShowTreeController *st = ctx.doc()->showTree();
    // decided (can change): Operate's own Sub GO key and the Control menu
    // don't count as offering it: nothing on the console shows them. A key
    // or input on a Cue Runner's Sub GO does, a Cue Runner that shows the
    // button does, and so does a VC Cue List on the parent's list.
    bool runner = false;
    QSet<quint32> cueLists;
    for (const VcWidget &w : vc.widgets)
    {
        runner = runner || (w.type == QLatin1String("CueRunner") && w.showSubGo);
        if (w.type == QLatin1String("CueList") && w.chaser != kInvalid)
            cueLists.insert(w.chaser);
        for (const VcBinding &b : w.bindings)
            if (b.role == QLatin1String("SubGo") && (!b.key.isEmpty() || b.hasInput))
                runner = true;
    }
    if (runner)
        return;
    for (const Production &p : st->productions())
        for (const CueList &sub : p.lists)
        {
            if (!sub.isSubCues())
                continue;
            int onSubGo = 0;
            // GO plays the cue's own look; Sub GO every sub-cue (an older
            // show's firstWithGo cue: the first plays with GO).
            for (int i = sub.firstWithGo ? 1 : 0; i < sub.cues.count(); ++i)
                if (!sub.cues.at(i).follow && !sub.cues.at(i).skip)
                    ++onSubGo;
            if (onSubGo == 0)
                continue;
            const CueList *parent = nullptr;
            int at = -1;
            for (const CueList &l : p.lists)
                if (l.cue(sub.subOf) != nullptr)
                {
                    parent = &l;
                    at = l.indexOf(sub.subOf);
                }
            if (parent == nullptr || cueLists.contains(parent->chaser))
                continue;
            out << ReviewContext::make(QStringLiteral("CUE-15"), ReviewFinding::Note,
                trn("%1 has %n sub-cue(s) on Sub GO, but no Cue Runner shows a Sub GO button and no "
                    "widget sends it. The Run tab's Sub GO, its key (%2) and a board's still work.", onSubGo)
                    .arg(ctx.cueText(*parent, at),
                         QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Return).toString(QKeySequence::NativeText)),
                { QStringLiteral("list:%1/cue:%2").arg(parent->id).arg(sub.subOf) },
                QByteArray::number(onSubGo), QStringLiteral("cue"), QVariantList() << sub.subOf);
        }
}

/****************************************************************************
 * CTL-01 The emergency stop's device is missing (phase R)
 ****************************************************************************/

static void ctl01(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    ControlMap *cm = ctx.doc()->controlMap();
    if (cm == nullptr)
        return;
    const ControlMap::Binding *stop = cm->binding(ControlMap::emergencyStop());
    if (stop == nullptr || ControlMap::isKey(*stop))
        return;
    QString missing;
    if (ctx.options().outputsLoaded)
        missing = cm->stopDeviceMissing();
    // Headless (--review): no plugins and no live patch. The saved patch
    // says whether the stop's universe has an input; which device is plugged
    // in on the night isn't the file's to know.
    else if (!ctx.universeHasInput(stop->universe))
        missing = ControlMap::tr("universe %1 has no input patched").arg(stop->universe + 1);
    if (missing.isEmpty())
        return;
    out << ReviewContext::make(QStringLiteral("CTL-01"), ReviewFinding::Warning,
        tr("The emergency stop (%1): %2, so pressing it stops nothing. Plug the device in, or "
           "learn the stop again on one that is here.")
            .arg(cm->controlName(stop->universe, stop->channel), missing),
        { QStringLiteral("estop") },
        missing.toUtf8(), QStringLiteral("estop"));
}

/****************************************************************************
 * The list
 ****************************************************************************/

QList<ShowReview::Check> ShowReviewChecks::vcChecks()
{
    typedef ShowReview S;
    return {
        { QStringLiteral("CUE-13"), tr("A list nothing can play"), S::Cues,
          tr("A cue list that isn't the main list, that no Cue Runner follows, no VC Cue List or "
             "button runs and no timecode or control route reaches can't be GOne in Operate."), cue13 },
        { QStringLiteral("CUE-15"), tr("Sub GO with no Sub GO"), S::Cues,
          tr("A cue whose sub-cues wait for Sub GO needs someone to send it. The Run tab, the "
             "keyboard and a show board can; whoever runs the show from the Virtual Console sees "
             "no Sub GO there, which is easy to forget on a busy night."), cue15 },
        { QStringLiteral("VC-02"), tr("A hit that overrides a wider one"), S::Hits,
          tr("On a button holding hits from several places, the narrowest place that is live "
             "wins: a hit in a cue beats the same button's hit in the list or the production. "
             "Information, so you know which one fires."), vc02 },
        { QStringLiteral("VC-03"), tr("Hits nobody can fire"), S::Hits,
          tr("A hit has a button of its own on the game controller (a cue's H1 to H4, Show 1 to "
             "4) and on the boards with hit keys, and can be put on a Virtual Console button, a "
             "key or an input. One on none of them can only be clicked in the Run tab."), vc03 },
        { QStringLiteral("VC-13"), tr("A busk look and a cue on the same fixtures"), S::Hits,
          tr("Build is for improvising, the Show Tree for what is scripted; both can light the "
             "same fixtures, and then the one that started last wins. A scene, chaser or effect "
             "on a button that lights what a cue lights is that fight: the cue list is not "
             "stopped, and nothing is blocked."), vc13 },
        { QStringLiteral("VC-04"), tr("Buttons with no function"), S::Hits,
          tr("A button, matrix or playback slider with no function (or a deleted one), a level "
             "slider on deleted fixtures, a Cue List on a deleted list: the widget is there and "
             "does nothing."), vc04 },
        { QStringLiteral("VC-05"), tr("Same key twice"), S::Hits,
          tr("Two widgets on one key (on the same page, or always live), or a key Operate "
             "already answers to, like the GO keys: one press does both."), vc05 },
        { QStringLiteral("VC-06"), tr("Same input twice"), S::Hits,
          tr("Two widgets with different jobs on one MIDI or input control: one fader or pad "
             "moves both."), vc06 },
        { QStringLiteral("VC-07"), tr("Inputs from a universe with no input"), S::Hits,
          tr("A widget listening to an input universe the show has no input patched on can never "
             "be reached by a controller."), vc07 },
        { QStringLiteral("VC-08"), tr("Cue Runner on no list"), S::Hits,
          tr("A Cue Runner that follows a cue list that was deleted, or follows the current "
             "production in a show with no cue list, shows nothing and GOes nothing."), vc08 },
        { QStringLiteral("CTL-01"), tr("The emergency stop's device is missing"), S::ShowControl,
          tr("The stop learned on a desk that is not connected, or on a universe with no input "
             "patched, does nothing when it is pressed. The screen's Stop All still works; the "
             "desk's does not until its device is back."), ctl01 },
        { QStringLiteral("VC-09"), tr("A Cue List on an upgraded chaser"), S::Hits,
          tr("After Import in place the Show Tree list plays the show. A VC Cue List still on the "
             "old chaser plays a show that no longer matches the list."), vc09 },
    };
}
