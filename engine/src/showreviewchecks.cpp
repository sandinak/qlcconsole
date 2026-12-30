/*
  Q Light Controller Plus - qlcconsole
  showreviewchecks.cpp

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

/* Show Review's checks over the patch, fixtures, effects, power, files and
   names (docs/design/SHOW_REVIEW.md section 3). Each is a pure read of the
   Doc. Where the footer's readiness list already finds a problem, the check
   reads the same Doc queries (one source of truth) and the footer entry is
   shown under the check's id (ShowReview::footerCheckId()). */

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QVector3D>
#include <QRegularExpression>
#include <QSettings>
#include <QFileInfo>
#include <QFile>
#include <QDir>
#include <QMap>
#include <QSet>
#include <QVector>
#include <algorithm>

#include "showreviewcontext.h"
#include "qlcfile.h"
#include "measurementunits.h"
#include "fixturerest.h"
#include "outputrulekeeper.h"
#include "showoperate.h"
#include "stagemachines.h"
#include "crewcalls.h"
#include "showwebaccess.h"
#include "deskrecord.h"
#include "showtreecontroller.h"
#include "programmercontroller.h"
#include "venuecorrections.h"
#include "teachingsettings.h"
#include "powerdistribution.h"
#include "fixturedefupdates.h"
#include "showembedding.h"
#include "channelmodifier.h"
#include "fixturegroup.h"
#include "qlcphysical.h"
#include "rgbmatrix.h"
#include "righeads.h"
#include "placementcheck.h"
#include "nolightzone.h"
#include "efx.h"
#include "efxfixture.h"
#include "chaser.h"
#include "show.h"
#include "track.h"
#include "monitorproperties.h"
#include "fixturedefcheck.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "effectruns.h"
#include "speedmasters.h"
#include "focuscalls.h"
#include "collection.h"
#include "gobolibrary.h"
#include "fixtureglass.h"
#include "fixture.h"
#include "scene.h"
#include "video.h"
#include "audio.h"
#include "audioplugincache.h"
#include "doc.h"

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowReview", text);
}

static QString trn(const char *text, int n)
{
    return QCoreApplication::translate("ShowReview", text, nullptr, n);
}

/** "Spot 1, Spot 2, Spot 3 and 4 more" */
static QString nameList(ReviewContext &ctx, QList<quint32> ids, int max = 4)
{
    QStringList names;
    for (int i = 0; i < ids.count() && i < max; ++i)
        names << ctx.fixtureName(ids.at(i));
    QString s = names.join(QStringLiteral(", "));
    if (ids.count() > max)
        s = trn("%1 and %n more", ids.count() - max).arg(s);
    return s;
}

static QStringList fixtureKeys(const QList<quint32> &ids)
{
    QStringList keys;
    for (quint32 id : ids)
        keys << QStringLiteral("fx:%1").arg(id);
    return keys;
}

static QVariantList variantIds(const QList<quint32> &ids)
{
    QVariantList v;
    for (quint32 id : ids)
        v << id;
    return v;
}

static QByteArray idBytes(QList<quint32> ids)
{
    std::sort(ids.begin(), ids.end());
    QByteArray b;
    for (quint32 id : ids)
        b += QByteArray::number(id) + ',';
    return b;
}

static QString address(const Fixture *fx)
{
    return QStringLiteral("%1/%2–%3").arg(fx->universe() + 1).arg(fx->address() + 1)
            .arg(fx->address() + fx->channels());
}

/** The subject a generated function stands for in words, and its keys:
 *  a Show Tree cue, else the function itself. */
static QString functionSubject(ReviewContext &ctx, quint32 fid, QStringList *keys, QString *jump,
                               QVariantList *jumpData)
{
    ShowTreeController *st = ctx.doc()->showTree();
    quint32 listId = ShowTree::invalidId(), cueId = ShowTree::invalidId();
    if (st->generatedNode(fid, &listId, &cueId) && cueId != ShowTree::invalidId())
    {
        const ShowTree::CueList *list = st->cueList(listId);
        if (list != nullptr)
        {
            *keys << QStringLiteral("list:%1/cue:%2").arg(listId).arg(cueId);
            *jump = QStringLiteral("cue");
            *jumpData = QVariantList() << cueId;
            const int idx = list->indexOf(cueId);
            return list->looks ? tr("hit %1").arg(st->cueLabel(*list, idx)) : ctx.cueText(*list, idx);
        }
    }
    *keys << QStringLiteral("fn:%1").arg(fid);
    *jump = QStringLiteral("function");
    *jumpData = QVariantList() << fid;
    return QStringLiteral("'%1'").arg(ctx.functionName(fid));
}

/****************************************************************************
 * Patch and outputs (PAT)
 ****************************************************************************/

static void pat01(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    QMap<quint32, QList<Fixture *>> byUniverse;
    for (Fixture *fx : doc->fixtures())
        if (fx != nullptr && fx->isPatched())
            byUniverse[fx->universe()] << fx;
    for (auto it = byUniverse.begin(); it != byUniverse.end(); ++it)
    {
        QList<Fixture *> &fxs = it.value();
        std::sort(fxs.begin(), fxs.end(), [](Fixture *a, Fixture *b) {
            return a->address() != b->address() ? a->address() < b->address() : a->id() < b->id();
        });
        for (int i = 0; i < fxs.count(); ++i)
        {
            for (int j = i + 1; j < fxs.count(); ++j)
            {
                Fixture *a = fxs.at(i), *b = fxs.at(j);
                if (b->address() >= a->address() + a->channels())
                    break;
                const quint32 from = b->address() + 1;
                const quint32 to = qMin(a->address() + a->channels(), b->address() + b->channels());
                QByteArray fp = QByteArray::number(a->id()) + ':' + address(a).toUtf8() + ';'
                                + QByteArray::number(b->id()) + ':' + address(b).toUtf8();
                out << ReviewContext::make(QStringLiteral("PAT-01"), ReviewFinding::Blocker,
                    tr("%1 (%2) and %3 (%4) share channels %5–%6.")
                        .arg(a->name(), address(a), b->name(), address(b)).arg(from).arg(to),
                    fixtureKeys({ a->id(), b->id() }), fp,
                    QStringLiteral("status:fixtures.clash"), variantIds({ a->id(), b->id() }));
            }
        }
    }
    // Fixtures the file put where another already was: loaded unpatched.
    for (quint32 fid : doc->addressClashes())
    {
        Fixture *fx = doc->fixture(fid);
        if (fx == nullptr)
            continue;
        out << ReviewContext::make(QStringLiteral("PAT-01"), ReviewFinding::Blocker,
            tr("%1 wants universe %2, address %3, which another fixture has: it loaded unpatched "
               "and sends nothing.").arg(fx->name()).arg(fx->universe() + 1).arg(fx->address() + 1),
            fixtureKeys({ fid }), "clash:" + address(fx).toUtf8(),
            QStringLiteral("status:fixtures.clash"), variantIds({ fid }));
    }
}

static void pat02(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (Fixture *fx : ctx.doc()->fixtures())
    {
        if (fx == nullptr || !fx->isPatched() || fx->address() + fx->channels() <= 512)
            continue;
        out << ReviewContext::make(QStringLiteral("PAT-02"), ReviewFinding::Blocker,
            tr("%1 starts at %2/%3 and needs %4 channels: it runs past the end of the universe.")
                .arg(fx->name()).arg(fx->universe() + 1).arg(fx->address() + 1).arg(fx->channels()),
            fixtureKeys({ fx->id() }), address(fx).toUtf8(),
            QStringLiteral("status:fixtures.clash"), variantIds({ fx->id() }));
    }
}

static void pat03(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    QList<quint32> used, unused;
    const QSet<quint32> &inUse = ctx.usedFixtures();
    for (Fixture *fx : ctx.doc()->fixtures())
    {
        // A clash is PAT-01's, not merely unpatched (as in the footer).
        if (fx == nullptr || fx->isPatched() || fx->addressClash())
            continue;
        (inUse.contains(fx->id()) ? used : unused) << fx->id();
    }
    if (!used.isEmpty())
        out << ReviewContext::make(QStringLiteral("PAT-03"), ReviewFinding::Warning,
            trn("%n fixture(s) the show lights aren't patched: %1. They send nothing.", used.count())
                .arg(nameList(ctx, used)),
            fixtureKeys(used), idBytes(used), QStringLiteral("status:fixtures.unpatched"), variantIds(used));
    if (!unused.isEmpty())
        out << ReviewContext::make(QStringLiteral("PAT-03"), ReviewFinding::Note,
            trn("%n fixture(s) in the inventory, unpatched and unused: %1.", unused.count())
                .arg(nameList(ctx, unused)),
            fixtureKeys(unused), idBytes(unused), QStringLiteral("status:fixtures.unpatched"), variantIds(unused));
}

static void pat04(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    for (Fixture *fx : doc->fixtures())
    {
        quint32 first = 0;
        if (fx == nullptr || !fx->isPatched()
            || !doc->isOnNotOurs(fx->universe(), fx->address(), fx->channels(), &first))
            continue;
        out << ReviewContext::make(QStringLiteral("PAT-04"), ReviewFinding::Blocker,
            tr("%1 is on %2, which the venue keeps (not ours) from %3/%4.")
                .arg(fx->name(), address(fx)).arg(fx->universe() + 1).arg(first + 1),
            fixtureKeys({ fx->id() }), address(fx).toUtf8() + ':' + QByteArray::number(first),
            QStringLiteral("status:fixtures.clash"), variantIds({ fx->id() }));
    }
}

static void pat06(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    QMap<quint32, int> used;
    for (Fixture *fx : ctx.doc()->fixtures())
        if (fx != nullptr && fx->isPatched())
            used[fx->universe()]++;
    const bool any = ctx.anyOutput();
    QStringList preview;
    QList<quint32> previewUnis;
    for (auto it = used.constBegin(); it != used.constEnd(); ++it)
    {
        if (ctx.universeHasOutput(it.key()))
            continue;
        if (!any)
        {
            preview << QString::number(it.key() + 1);
            previewUnis << it.key();
            continue;
        }
        out << ReviewContext::make(QStringLiteral("PAT-06"), ReviewFinding::Warning,
            trn("Universe %1 has %n fixture(s) and goes nowhere: it has no output.", it.value())
                .arg(it.key() + 1),
            { QStringLiteral("uni:%1").arg(it.key()) }, QByteArray::number(it.value()),
            QStringLiteral("status:universes.nooutput"), QVariantList() << it.key());
    }
    if (!preview.isEmpty())
        out << ReviewContext::make(QStringLiteral("PAT-06"), ReviewFinding::Note,
            tr("The show patches no output anywhere (universes %1): it only previews. Patch "
               "outputs in Connections before it runs a rig.").arg(preview.join(QStringLiteral(", "))),
            { QStringLiteral("uni:none") }, preview.join(QLatin1Char(',')).toUtf8(),
            QStringLiteral("status:universes.nooutput"), QVariantList() << previewUnis.first());
}

/****************************************************************************
 * Fixtures and definitions (FIX)
 ****************************************************************************/

static void fix01(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    QMap<QString, QList<quint32>> byModel;
    for (Fixture *fx : ctx.doc()->fixtures())
        if (fx != nullptr && fx->definitionUnavailable())
            byModel[fx->unavailableManufacturer() + QLatin1Char(' ') + fx->unavailableModel()] << fx->id();
    for (auto it = byModel.constBegin(); it != byModel.constEnd(); ++it)
        out << ReviewContext::make(QStringLiteral("FIX-01"), ReviewFinding::Blocker,
            trn("No definition for '%1' (%n fixture(s): %2). They stand in as dimmers: install the "
                "definition, or open the show where it is and save it as .qlcc to carry it.",
                it.value().count()).arg(it.key(), nameList(ctx, it.value())),
            fixtureKeys(it.value()), it.key().toUtf8() + ':' + idBytes(it.value()),
            QStringLiteral("status:fixtures.nodefinition"), variantIds(it.value()));
}

/** A fixture on an older definition than the one to hand: who, what changes
 *  in plain words, and a modifier the new one makes needless. The cues are
 *  named where it is updated (Review…), before anything changes. */
static void fix03(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (const FixtureDefUpdates::OlderInUse &o : FixtureDefUpdates::olderInUse(ctx.doc()))
    {
        QList<quint32> ids;
        for (const Fixture *fx : o.fixtures)
            ids << fx->id();
        QString text = trn("%n fixture(s) use an older definition of %1: %2.", int(ids.count()))
                           .arg(o.name, nameList(ctx, ids));
        QStringList changes = o.impact.refused;
        changes << o.impact.channels;
        // A channel that became another kind has no plain line of its own.
        for (const QString &c : o.impact.confirm)
            if (o.impact.channels.isEmpty())
                changes << c;
        text += QLatin1Char(' ') + (changes.isEmpty()
            ? tr("Updating changes nothing the show uses.")
            : tr("Updating changes: %1.").arg(changes.join(QStringLiteral("; "))));
        if (!o.impact.modifiers.isEmpty())
            text += QLatin1Char(' ') + tr("After that, these modifiers aren't needed to avoid the strobe: %1.")
                                           .arg(o.impact.modifiers.join(QStringLiteral(", ")));
        const bool embedded = !o.embeddedKey.isEmpty();
        out << ReviewContext::make(QStringLiteral("FIX-03"), ReviewFinding::Warning, text, fixtureKeys(ids),
            o.fingerprint, embedded ? QStringLiteral("status:embedded.differ")
                                    : QStringLiteral("status:definitions.outofdate"),
            QVariantList() << (embedded ? o.embeddedKey : o.path));
    }
}

static void fix30(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    struct Users { QStringList channels; QList<quint32> ids; };
    QMap<QString, Users> byName;
    for (Fixture *fx : ctx.doc()->fixtures())
    {
        if (fx == nullptr)
            continue;
        const QList<quint32> missing = fx->missingModifierChannels();
        for (quint32 c : missing)
        {
            Users &u = byName[fx->channelModifier(c)->name()];
            const QLCChannel *ch = fx->channel(c);
            u.channels << tr("%1 channel %2 %3").arg(fx->name()).arg(c + 1)
                              .arg(ch != nullptr ? ch->name() : QString()).trimmed();
            if (!u.ids.contains(fx->id()))
                u.ids << fx->id();
        }
    }
    for (auto it = byName.constBegin(); it != byName.constEnd(); ++it)
    {
        const int kMost = 6;
        QString who = it.value().channels.mid(0, kMost).join(QStringLiteral(", "));
        if (it.value().channels.size() > kMost)
            who = tr("%1 and %2 more").arg(who).arg(it.value().channels.size() - kMost);
        out << ReviewContext::make(QStringLiteral("FIX-30"), ReviewFinding::Blocker,
            tr("The channel modifier '%1' is not on this computer, nor in the show: %2. Until it is "
               "back the values go out unchanged, with no curve and no limit: a dimmer it kept out "
               "of a strobe range can strobe. The show keeps the name.").arg(it.key(), who),
            fixtureKeys(it.value().ids), it.key().toUtf8() + ':' + idBytes(it.value().ids),
            QStringLiteral("status:fixtures.nomodifier"), variantIds(it.value().ids));
    }
}

static void fix05(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    MonitorProperties *mp = doc->monitorProperties();
    // A show that doesn't use the plot at all isn't asked to.
    if (mp == nullptr || mp->fixtureItemsID().isEmpty())
        return;
    QSet<quint32> needsPlace;
    if (doc->programmer() != nullptr && doc->programmer()->focusCalls() != nullptr)
        for (const FocusCall &call : doc->programmer()->focusCalls()->calls())
            for (quint32 fid : FocusCalls::fixturesOf(doc, call))
                needsPlace.insert(fid);
    QList<quint32> warn, note;
    for (Fixture *fx : doc->fixtures())
    {
        if (fx == nullptr || !fx->isPatched() || doc->isVenueFixture(fx->id()) || mp->containsFixture(fx->id()))
            continue;
        (needsPlace.contains(fx->id()) ? warn : note) << fx->id();
    }
    if (!warn.isEmpty())
        out << ReviewContext::make(QStringLiteral("FIX-05"), ReviewFinding::Warning,
            trn("%n fixture(s) in focus calls aren't on the plot, so focus can't aim them: %1.", warn.count())
                .arg(nameList(ctx, warn)),
            fixtureKeys(warn), idBytes(warn), QStringLiteral("plot"), variantIds(warn));
    if (!note.isEmpty())
        out << ReviewContext::make(QStringLiteral("FIX-05"), ReviewFinding::Note,
            trn("%n patched fixture(s) aren't on the plot: %1.", note.count()).arg(nameList(ctx, note)),
            fixtureKeys(note), idBytes(note), QStringLiteral("plot"), variantIds(note));
}

static void fix07(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    QMap<QString, QList<quint32>> silent;
    QHash<QString, QString> files;
    for (Fixture *fx : ctx.doc()->fixtures())
    {
        if (fx == nullptr)
            continue;
        const QLCFixtureMode *mode = fx->fixtureMode();
        if (mode == nullptr || mode->physical().declaresOutput() || !FixtureDefCheck::expectsLight(mode))
            continue;
        const QLCFixtureDef *def = fx->fixtureDef();
        const QString type = def != nullptr
            ? QStringLiteral("%1 %2 (%3)").arg(def->manufacturer(), def->model(), mode->name())
            : mode->name();
        silent[type] << fx->id();
        files.insert(type, def != nullptr ? def->definitionSourceFile() : QString());
    }
    for (auto it = silent.constBegin(); it != silent.constEnd(); ++it)
        out << ReviewContext::make(QStringLiteral("FIX-07"), ReviewFinding::Note,
            trn("'%1' gives no lumens or power (%n fixture(s)): the plot and the power check guess.",
                it.value().count()).arg(it.key()),
            fixtureKeys(it.value()), it.key().toUtf8(),
            QStringLiteral("status:fixtures.output"), QVariantList() << files.value(it.key()));
}

static void fix14(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const QMap<QString, QList<quint32>> dups = ctx.doc()->duplicateFixtureNames();
    for (auto it = dups.constBegin(); it != dups.constEnd(); ++it)
        out << ReviewContext::make(QStringLiteral("FIX-14"), ReviewFinding::Note,
            trn("%n fixtures are called '%1': where a fixture is picked by name they can't be told apart.",
                it.value().count()).arg(it.key()),
            fixtureKeys(it.value()), it.key().toUtf8() + ':' + idBytes(it.value()),
            QStringLiteral("status:fixtures.duplicates"), QVariantList() << it.key());
}

/** Gobo slots a fixture's definition names but has no usable picture for, and
 *  the show hasn't fitted one in either (Gobo Wheels); @p folders counts those
 *  whose picture is a bare folder. */
static int pictureLessSlots(const Fixture *fx, const MonitorProperties *mp, int *folders)
{
    int count = 0;
    for (quint32 i = 0; i < fx->channels(); ++i)
    {
        const QLCChannel *ch = fx->channel(i);
        QSet<QString> seen;
        for (QLCCapability *cap : GoboLibrary::standInCaps(ch))
        {
            const QString base = GoboLibrary::slotBaseName(cap->name());
            if (mp != nullptr && !mp->goboSwap(fx->id(), i, cap->min()).isEmpty())
                continue;
            if (seen.contains(base))
                continue;
            seen.insert(base);
            ++count;
            if (GoboLibrary::pictureProblem(cap) == GoboLibrary::PointsAtFolder)
                ++*folders;
        }
    }
    return count;
}

static void fix17(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    // One finding per definition, however many fixtures use it.
    QMap<QString, QList<quint32>> byDef;
    QMap<QString, int> slotCount, folderCount;
    for (Fixture *fx : ctx.doc()->fixtures())
    {
        if (fx == nullptr || fx->fixtureDef() == nullptr)
            continue;
        int folders = 0;
        const int n = pictureLessSlots(fx, ctx.doc()->monitorProperties(), &folders);
        if (n == 0)
            continue;
        const QString def = fx->fixtureDef()->manufacturer() + QLatin1Char(' ') + fx->fixtureDef()->model();
        byDef[def] << fx->id();
        if (n > slotCount.value(def))
        {
            slotCount[def] = n;
            folderCount[def] = folders;
        }
    }
    for (auto it = byDef.constBegin(); it != byDef.constEnd(); ++it)
    {
        const int n = slotCount.value(it.key());
        const bool folder = folderCount.value(it.key()) == n;
        const QString text = folder
            ? trn("%1: %n gobo slot(s) point at a folder, not a picture; the rig view draws a stand-in "
                  "(%2 fixture(s)). Fit pictures in Gobo Wheels.", n)
            : trn("%1: %n gobo slot(s) have no picture; the rig view draws a stand-in "
                  "(%2 fixture(s)). Fit pictures in Gobo Wheels.", n);
        out << ReviewContext::make(QStringLiteral("FIX-17"), ReviewFinding::Note,
            text.arg(it.key()).arg(it.value().count()),
            fixtureKeys(it.value()), it.key().toUtf8() + ':' + QByteArray::number(n),
            QStringLiteral("gobowheels"), QVariantList() << it.value().first());
    }
}

/** A Gobo look named after glass a unit has loaded ("Moon", Gobo Wheels…)
 *  that reaches a light without it: that light ignores the look. One finding
 *  per look, naming the lights; resolved once per look and light. */
static void fix19(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    // Every name some unit has loaded; nothing loaded, nothing to check.
    QStringList loaded;
    for (Fixture *fx : doc->fixtures())
        loaded += FixtureGlass::loadedNames(doc, fx->id());
    if (loaded.isEmpty())
        return;
    QMap<quint32, QSet<quint32>> reached;     // look -> the lights its cues give it
    for (Function *f : doc->functionsByType(Function::SceneType))
    {
        Scene *sc = qobject_cast<Scene *>(f);
        if (sc == nullptr)
            continue;
        QList<quint32> pids;
        for (quint32 pid : sc->palettes())
        {
            const QLCPalette *p = doc->palette(pid);
            if (p == nullptr || !p->isGoboByName())
                continue;
            for (const QString &n : loaded)
            {
                if (QLCPalette::sameGoboName(n, p->goboName()))
                {
                    pids << pid;
                    break;
                }
            }
        }
        if (pids.isEmpty())
            continue;
        const QList<quint32> direct = sc->fixtures();
        QSet<quint32> fids(direct.begin(), direct.end());
        for (quint32 gid : sc->fixtureGroups())
        {
            if (const FixtureGroup *g = doc->fixtureGroup(gid))
            {
                for (quint32 id : g->fixtureList())
                    fids.insert(id);
            }
        }
        for (quint32 pid : pids)
            reached[pid].unite(fids);
    }
    for (auto it = reached.constBegin(); it != reached.constEnd(); ++it)
    {
        const QLCPalette *p = doc->palette(it.key());
        QList<quint32> missing;
        for (quint32 id : it.value())
        {
            const Fixture *fx = doc->fixture(id);
            // Only lights with a gobo wheel to load it in.
            if (fx == nullptr || fx->fixtureMode() == nullptr
                || fx->fixtureMode()->channelNumber(QLCChannel::Gobo, QLCChannel::MSB) == QLCChannel::invalid())
                continue;
            if (p->goboValueFor(fx) < 0)
                missing << id;
        }
        if (missing.isEmpty())
            continue;
        std::sort(missing.begin(), missing.end());
        out << ReviewContext::make(QStringLiteral("FIX-19"), ReviewFinding::Warning,
            trn("Gobo look '%1' asks for loaded glass %2 fixture(s) don't have: %3. They ignore it. "
                "Load it in their Gobo Wheels, or take them out of the look.", int(missing.count()))
                .arg(ctx.paletteName(it.key()), p->goboName(), nameList(ctx, missing)),
            fixtureKeys(missing) << QStringLiteral("pal:%1").arg(it.key()),
            QByteArray::number(it.key()) + ':' + idBytes(missing),
            QStringLiteral("gobowheels"), QVariantList() << missing.first());
    }
}

static void fix15(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (const PlacementCheck::Buried &b : PlacementCheck::buried(ctx.doc()))
        out << ReviewContext::make(QStringLiteral("FIX-15"), ReviewFinding::Warning,
            PlacementCheck::problemText(ctx.doc(), b) + QStringLiteral(". ")
                + PlacementCheck::fixText(ctx.doc(), b) + QStringLiteral("."),
            fixtureKeys(QList<quint32>() << b.fixtureId),
            QByteArray::number(b.fixtureId) + ':' + QByteArray::number(b.platformId) + ':'
                + QByteArray::number(qRound(b.depth * 100.0f)),
            QStringLiteral("status:fixtures.buried"), QVariantList() << b.fixtureId);
}

static void fix16(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (const PlacementCheck::OffRow &o : PlacementCheck::offRow(ctx.doc()))
        out << ReviewContext::make(QStringLiteral("FIX-16"), ReviewFinding::Warning,
            PlacementCheck::problemText(ctx.doc(), o) + QStringLiteral(". ")
                + PlacementCheck::fixText(ctx.doc(), o) + QStringLiteral("."),
            fixtureKeys(QList<quint32>() << o.fixtureId),
            QByteArray::number(o.fixtureId) + ':' + QByteArray::number(o.sitId),
            QStringLiteral("status:fixtures.offrow"), QVariantList() << o.fixtureId);
}

static void fix18(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    /* Once per definition used in the show: it says 0 for its beam angle or
       (with pan/tilt channels) its pan/tilt range, so the rig view and aims
       use Fixture::effectiveBeam()'s defaults. */
    QMap<const QLCFixtureDef *, QList<quint32>> byDef;
    QMap<const QLCFixtureDef *, Fixture::EffectiveBeam> shown;
    for (Fixture *fx : ctx.doc()->fixtures())
    {
        if (fx == nullptr || fx->fixtureDef() == nullptr || fx->fixtureMode() == nullptr)
            continue;
        const Fixture::EffectiveBeam eb = fx->effectiveBeam();
        if (!eb.lensAssumed && !eb.panAssumed && !eb.tiltAssumed)
            continue;
        byDef[fx->fixtureDef()] << fx->id();
        Fixture::EffectiveBeam &acc = shown[fx->fixtureDef()];
        if (eb.lensAssumed) { acc.lensAssumed = true; acc.lensMax = eb.lensMax; }
        if (eb.panAssumed || eb.tiltAssumed)
        {
            acc.panAssumed = acc.panAssumed || eb.panAssumed;
            acc.tiltAssumed = acc.tiltAssumed || eb.tiltAssumed;
            acc.panMax = eb.panMax;
            acc.tiltMax = eb.tiltMax;
        }
    }
    // Two definitions can share a name (a copy, a second file): tell them apart.
    QHash<QString, int> nameCount;
    for (auto it = byDef.constBegin(); it != byDef.constEnd(); ++it)
        nameCount[QStringLiteral("%1 %2").arg(it.key()->manufacturer(), it.key()->model()).trimmed()]++;
    /* In a stable order (name, then first fixture): the map is keyed by pointer,
       whose order changes from load to load -- and so would the labels. */
    QList<const QLCFixtureDef *> order = byDef.keys();
    std::sort(order.begin(), order.end(), [&](const QLCFixtureDef *x, const QLCFixtureDef *y) {
        const QString nx = QStringLiteral("%1 %2").arg(x->manufacturer(), x->model());
        const QString ny = QStringLiteral("%1 %2").arg(y->manufacturer(), y->model());
        return nx != ny ? nx < ny : byDef.value(x).first() < byDef.value(y).first();
    });
    QSet<QString> usedLabels;
    for (const QLCFixtureDef *def : order)
    {
        const auto it = byDef.constFind(def);
        const Fixture::EffectiveBeam &e = shown.value(it.key());
        const bool pt = e.panAssumed || e.tiltAssumed;
        QString what, assume;
        if (e.lensAssumed && pt)
            what = QCoreApplication::translate("ShowReview", "no beam angle and no pan/tilt range");
        else if (e.lensAssumed)
            what = QCoreApplication::translate("ShowReview", "no beam angle");
        else
            what = QCoreApplication::translate("ShowReview", "no pan/tilt range");
        if (e.lensAssumed)
            assume = QStringLiteral("%1\u00B0").arg(e.lensMax);
        if (pt)
            assume += QString(assume.isEmpty() ? QString() : QStringLiteral(" / "))
                + QStringLiteral("%1\u00B0\u00D7%2\u00B0").arg(e.panMax).arg(e.tiltMax);
        QString name = QStringLiteral("%1 %2").arg(it.key()->manufacturer(), it.key()->model()).trimmed();
        if (nameCount.value(name) > 1)
        {
            // By its first fixture (a source file path is not stable across a reload).
            Fixture *first = ctx.doc()->fixture(it.value().first());
            name += QStringLiteral(" (%1)").arg(first != nullptr ? first->name() : QString::number(it.value().first()));
            if (usedLabels.contains(name))      // even its first fixture's name is shared
                name += QStringLiteral(" #%1").arg(it.value().first());
            usedLabels.insert(name);
        }
        out << ReviewContext::make(QStringLiteral("FIX-18"), ReviewFinding::Note,
            trn("%1: %2 in its definition (%n fixture(s)); the rig view and aims assume %3. "
                "Fix the definition so they use the real figures.",
                it.value().count()).arg(name, what, assume),
            fixtureKeys(it.value()), name.toUtf8() + ':' + idBytes(it.value()),
            QStringLiteral("status:fixtures.output"), QVariantList() << it.key()->definitionSourceFile());
    }
}

/****************************************************************************
 * Effects (FX)
 ****************************************************************************/

QHash<quint32, QString> ShowReviewChecks::designEffectProblems(Doc *doc)
{
    QHash<quint32, QString> why;
    QSet<quint32> inScenes;
    for (Function *f : doc->functionsByType(Function::SceneType))
        if (Scene *sc = qobject_cast<Scene *>(f))
            for (quint32 pid : sc->palettes())
                inScenes.insert(pid);
    for (QLCPalette *p : doc->palettes())
    {
        if (p == nullptr || p->type() != QLCPalette::Effect || !inScenes.contains(p->id()))
            continue;
        if (p->scriptPath().isEmpty())
            why.insert(p->id(), QCoreApplication::translate("AppUtil", "no effect is chosen"));
        else if (!QFile::exists(p->scriptPath()))
            why.insert(p->id(), QCoreApplication::translate("AppUtil", "its script is not on this computer (%1)")
                                    .arg(QFileInfo(p->scriptPath()).fileName()));
    }
    return why;
}

static void fx07(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const QHash<quint32, QString> why = ShowReviewChecks::designEffectProblems(ctx.doc());
    QList<quint32> ids = why.keys();
    std::sort(ids.begin(), ids.end());
    for (quint32 pid : ids)
        out << ReviewContext::make(QStringLiteral("FX-07"), ReviewFinding::Blocker,
            tr("Effect '%1' can't run: %2.").arg(ctx.paletteName(pid), why.value(pid)),
            { QStringLiteral("pal:%1").arg(pid) }, why.value(pid).toUtf8(),
            QStringLiteral("palette"), QVariantList() << pid);
}

/****************************************************************************
 * Power and safety (PWR)
 ****************************************************************************/

static double defaultVoltage()
{
    // The Power window's default (PowerDistributionWidget's KDefaultVoltageKey)
    return QSettings().value(QStringLiteral("power/defaultVoltage"), 120.0).toDouble();
}

static bool powerSetUp(const PowerDistribution *pd)
{
    if (pd == nullptr)
        return false;
    for (const PowerSource &s : pd->sources())
        for (const PowerCircuit &c : s.circuits)
            if (!c.fixtures.isEmpty())
                return true;
    return false;
}

/** A scene's values with its palettes of the kinds in @a types resolved
 *  (as the power estimate resolves a scene, PowerEstimator::
 *  functionFixtureWatts()) -- only those kinds: an aim or a gobo by name is
 *  costly to resolve and moves no intensity and no strobe. */
static QList<SceneValue> sceneValues(Doc *doc, Scene *scene, const QSet<int> &types,
                                     QHash<QString, QList<SceneValue>> *cache = nullptr)
{
    QList<SceneValue> all = scene->values();
    QString targets;
    for (quint32 pid : scene->palettes())
    {
        QLCPalette *pal = doc->palette(pid);
        if (pal == nullptr || !types.contains(int(pal->type())))
            continue;
        if (cache == nullptr)
        {
            all += pal->valuesFromFixtures(doc, scene->fixtures());
            all += pal->valuesFromFixtureGroups(doc, scene->fixtureGroups());
            continue;
        }
        // The tree's scenes play the same palette on the same group cue
        // after cue: each pair resolved once.
        if (targets.isEmpty())
        {
            QStringList t;
            for (quint32 id : scene->fixtures())
                t << QString::number(id);
            t << QStringLiteral("|");
            for (quint32 id : scene->fixtureGroups())
                t << QString::number(id);
            targets = t.join(QLatin1Char(','));
        }
        const QString key = QString::number(pid) + QLatin1Char(':') + targets;
        auto it = cache->constFind(key);
        if (it == cache->constEnd())
            it = cache->insert(key, pal->valuesFromFixtures(doc, scene->fixtures())
                                    + pal->valuesFromFixtureGroups(doc, scene->fixtureGroups()));
        all += it.value();
    }
    return all;
}

/** What @a f puts out, channel by channel (universe * 512 + address):
 *  scenes from their values, collections HTP over their members, each scene
 *  resolved once (@a cache). */
static void functionChannels(Doc *doc, Function *f, QHash<quint32, QHash<quint32, uchar>> &cache,
                             QHash<QString, QList<SceneValue>> &paletteCache,
                             QHash<quint32, uchar> &out, QSet<quint32> &visited)
{
    if (f == nullptr || visited.contains(f->id()))
        return;
    visited.insert(f->id());
    if (Scene *scene = qobject_cast<Scene *>(f))
    {
        auto it = cache.find(scene->id());
        if (it == cache.end())
        {
            QHash<quint32, uchar> ch;
            // Dimmer and colour palettes are resolved, so a colour set through
            // a palette draws what the same colour typed in would; a colour
            // nothing sets still counts as white, the most it can draw
            // (see pwr01()). Aims, gobos and the like move no intensity.
            static const QSet<int> lit { int(QLCPalette::Dimmer), int(QLCPalette::Color) };
            for (const SceneValue &sv : sceneValues(doc, scene, lit, &paletteCache))
            {
                Fixture *fx = doc->fixture(sv.fxi);
                if (fx == nullptr)
                    continue;
                const quint32 key = fx->universe() * 512u + fx->address() + sv.channel;
                // An explicit 0 is kept: a colour set to nothing is not "unset"
                // (which counts as white).
                auto at = ch.find(key);
                if (at == ch.end())
                    ch.insert(key, uchar(sv.value));
                else if (uchar(sv.value) > at.value())
                    at.value() = uchar(sv.value);
            }
            it = cache.insert(scene->id(), ch);
        }
        for (auto c = it.value().constBegin(); c != it.value().constEnd(); ++c)
        {
            auto at = out.find(c.key());
            if (at == out.end())
                out.insert(c.key(), c.value());
            else if (c.value() > at.value())
                at.value() = c.value();
        }
    }
    else if (Collection *col = qobject_cast<Collection *>(f))
    {
        for (quint32 mid : col->functions())
            functionChannels(doc, doc->function(mid), cache, paletteCache, out, visited);
    }
}

static void pwr01(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    PowerDistribution *pd = doc->powerDistribution();
    if (!powerSetUp(pd))
        return;
    ShowTreeController *st = doc->showTree();
    const double dflt = defaultVoltage();
    QHash<quint32, QHash<quint32, uchar>> sceneCache;
    QHash<QString, QList<SceneValue>> paletteCache;

    // Each circuit at rest (standby only), once; a look then changes only
    // the fixtures it touches.
    struct Circ { int s; int c; double idle = 0; };
    QList<Circ> circs;
    QHash<quint32, int> circOf;                 // fixture -> index in circs
    QHash<quint32, double> idleOf;
    QHash<quint32, quint32> fixtureAt;          // universe * 512 + address -> fixture
    QSet<quint32> colourAt;                     // the colour-mixing intensity channels
    const PowerEstimator::PreGMReader dark = [](quint32, quint32) -> uchar { return 0; };
    for (int s = 0; s < pd->sources().size(); ++s)
        for (int c = 0; c < pd->sources().at(s).circuits.size(); ++c)
        {
            Circ circ;
            circ.s = s;
            circ.c = c;
            for (quint32 fid : pd->sources().at(s).circuits.at(c).fixtures)
            {
                Fixture *fx = doc->fixture(fid);
                if (fx == nullptr || circOf.contains(fid))
                    continue;
                const double idle = PowerEstimator::fixtureWatts(fx, dark);
                idleOf.insert(fid, idle);
                circ.idle += idle;
                circOf.insert(fid, circs.count());
                if (fx->isPatched())
                    for (quint32 ch = 0; ch < fx->channels(); ++ch)
                    {
                        const quint32 abs = fx->universe() * 512u + fx->address() + ch;
                        fixtureAt.insert(abs, fid);
                        const QLCChannel *qch = fx->channel(ch);
                        if (qch != nullptr && qch->group() == QLCChannel::Intensity
                            && qch->colour() != QLCChannel::NoColour)
                            colourAt.insert(abs);
                    }
            }
            circs << circ;
        }

    for (Function *fn : doc->functions())
    {
        const bool scene = fn->type() == Function::SceneType;
        if (!scene && fn->type() != Function::CollectionType)
            continue;
        QHash<quint32, uchar> channels;
        QSet<quint32> visited;
        functionChannels(doc, fn, sceneCache, paletteCache, channels, visited);
        bool lit = false;
        for (auto it = channels.constBegin(); it != channels.constEnd() && !lit; ++it)
            lit = it.value() > 0;
        if (!lit)
            continue;                           // lights nothing
        QSet<quint32> touched;
        for (auto it = channels.constBegin(); it != channels.constEnd(); ++it)
        {
            auto at = fixtureAt.constFind(it.key());
            if (at != fixtureAt.constEnd())
                touched.insert(at.value());
        }
        if (touched.isEmpty())
            continue;
        // A cue's own scenes are counted in its collection, together.
        quint32 listId = 0, cueId = ShowTree::invalidId(), layerId = ShowTree::invalidId();
        if (scene && st->generatedNode(fn->id(), &listId, &cueId, &layerId) && layerId != ShowTree::invalidId())
            continue;
        // A colour the scene sets neither by value nor by a colour palette
        // counts as white: the most the look can draw.
        const PowerEstimator::PreGMReader read = [&channels, &colourAt](quint32 uni, quint32 addr) -> uchar {
            const quint32 abs = uni * 512u + addr;
            auto it = channels.constFind(abs);
            if (it != channels.constEnd())
                return it.value();
            return colourAt.contains(abs) ? 255 : 0;
        };
        QVector<double> watts(circs.count());
        for (int i = 0; i < circs.count(); ++i)
            watts[i] = circs.at(i).idle;
        QSet<int> loaded;
        for (quint32 fid : touched)
        {
            const int i = circOf.value(fid, -1);
            if (i < 0)
                continue;
            watts[i] += PowerEstimator::fixtureWatts(doc->fixture(fid), read) - idleOf.value(fid);
            loaded.insert(i);
        }
        QList<int> order = loaded.values();
        std::sort(order.begin(), order.end());
        for (int i : order)
        {
            const PowerSource &src = pd->sources().at(circs.at(i).s);
            const PowerCircuit &cir = src.circuits.at(circs.at(i).c);
            const double srcV = src.voltage > 0.0 ? src.voltage : dflt;
            const double cw = watts.at(i);
            if (cw <= 0.0 || cir.ratedAmps <= 0.0)
                continue;
            const double amps = cw / cir.effectiveVoltage(srcV);
            const double limit = cir.deratedLimit();
            if (amps <= limit)
                continue;
            const bool over = amps > cir.ratedAmps;
            QStringList keys;
            QString jump;
            QVariantList data;
            const QString subject = functionSubject(ctx, fn->id(), &keys, &jump, &data);
            keys << QStringLiteral("circ:%1.%2").arg(circs.at(i).s).arg(circs.at(i).c);
            const QString circuit = src.name.isEmpty() ? cir.name : QStringLiteral("%1 %2").arg(src.name, cir.name);
            const QString text = over
                ? tr("%1 can draw %2 A on circuit %3 — over its %4 A breaker.")
                : tr("%1 can draw %2 A on circuit %3 (%4 A breaker) — over %5 % of it.");
            QString msg = text.arg(subject).arg(amps, 0, 'f', 1).arg(circuit).arg(cir.ratedAmps, 0, 'f', 0);
            if (!over)
                msg = msg.arg(cir.deratePercent);
            out << ReviewContext::make(QStringLiteral("PWR-01"),
                over ? ReviewFinding::Blocker : ReviewFinding::Warning, msg, keys,
                QByteArray::number(amps, 'f', 1) + '/' + QByteArray::number(cir.ratedAmps) + '/'
                    + QByteArray::number(cir.deratePercent),
                jump, data);
        }
    }
}

static void pwr03(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    PowerDistribution *pd = doc->powerDistribution();
    if (!powerSetUp(pd))
        return;
    QList<quint32> loose;
    for (Fixture *fx : doc->fixtures())
    {
        if (fx == nullptr || !fx->isPatched() || PowerEstimator::basis(fx) == PowerEstimator::NoLoad)
            continue;
        int s = -1, c = -1;
        pd->circuitOf(fx->id(), s, c);
        if (s < 0)
            loose << fx->id();
    }
    if (!loose.isEmpty())
        out << ReviewContext::make(QStringLiteral("PWR-03"), ReviewFinding::Warning,
            trn("%n fixture(s) are on no circuit, so the power check can't count them: %1.", loose.count())
                .arg(nameList(ctx, loose)),
            fixtureKeys(loose), idBytes(loose), QStringLiteral("power"), variantIds(loose));
}

/** How fast a value of @a ch flashes (Hz); 0: not a strobe; -1: a strobe
 *  whose definition gives no rate, set above half its range ("may be"). */
static double strobeHz(const QLCChannel *ch, uchar value)
{
    QLCCapability *cap = ch->searchCapability(value);
    if (cap == nullptr)
        return 0;
    switch (cap->preset())
    {
        case QLCCapability::StrobeFrequency:
            return cap->resource(0).toDouble();
        case QLCCapability::StrobeFreqRange:
        {
            const double lo = cap->resource(0).toDouble(), hi = cap->resource(1).toDouble();
            const int span = int(cap->max()) - int(cap->min());
            const double at = span > 0 ? double(int(value) - int(cap->min())) / span : 1.0;
            return lo + (hi - lo) * at;
        }
        case QLCCapability::StrobeSlowToFast:
        case QLCCapability::StrobeRandomSlowToFast:
            return value > (int(cap->min()) + int(cap->max())) / 2 ? -1 : 0;
        case QLCCapability::StrobeFastToSlow:
        case QLCCapability::StrobeRandomFastToSlow:
            return value < (int(cap->min()) + int(cap->max())) / 2 ? -1 : 0;
        default:
            return 0;
    }
}

/** How fast the effect @a pal flashes the lights of @a scene (Hz): the Strobe
 *  effect's Speed, a Dimmer Phaser's rate (the Strobe preset is one), at the
 *  speed they play now. 0: it doesn't, or is over in three flashes or fewer;
 *  -1: Native Strobe, whose speed is the fixture's own. */
static double effectFlashHz(Doc *doc, const Scene *scene, const QLCPalette *pal)
{
    if (pal == nullptr || pal->type() != QLCPalette::Effect)
        return 0;
    const QString script = QFileInfo(pal->scriptPath()).fileName();
    const bool strobe = script == QLatin1String("strobe.js");
    const bool phaser = script == QLatin1String("dimmer-phaser.js");
    const QMap<QString, double> params = pal->effectParamValues();
    if (script == QLatin1String("native-strobe.js"))
        return params.value(QStringLiteral("strobeRate"), 0.5) >= 0.5 ? -1 : 0;
    if (!strobe && !phaser)
        return 0;
    // Under a tenth of full is no flash.
    if (phaser && qAbs(params.value(QStringLiteral("maxDim"), 1.0)
                       - params.value(QStringLiteral("minDim"), 0.0)) < 0.1)
        return 0;
    int master = int(params.value(QStringLiteral("__speedMaster"), double(SpeedMasters::Inherit)));
    if (master == SpeedMasters::Inherit)
        master = scene->effectiveSpeedMaster();
    double hz = doc->speedMasters()->perSecond(params.value(QStringLiteral("rate"), strobe ? 3.0 : 1.0), master,
                                               params.value(QStringLiteral("__ownRate"), 1.0),
                                               EffectRuns::resolve(params, false, false).runs);
    while (strobe && hz > 10.0)
        hz /= 2;                            // as the script holds it
    return hz;
}

static void pwr05(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    struct Flash { QList<quint32> sure, maybe; double hz = 0; QString subject; QStringList keys;
                   QString jump; QVariantList data; QByteArray fp; };
    QMap<QString, Flash> bySubject;
    for (Function *f : doc->functionsByType(Function::SceneType))
    {
        Scene *scene = qobject_cast<Scene *>(f);
        if (scene == nullptr)
            continue;
        // Strobe comes from raw values or a strobe / shutter palette; whether
        // the light is up, from a dimmer.
        static const QSet<int> kinds { int(QLCPalette::Strobe), int(QLCPalette::Shutter),
                                       int(QLCPalette::Dimmer) };
        const QList<SceneValue> all = sceneValues(doc, scene, kinds);
        QHash<quint32, double> hzOf;
        QSet<quint32> lit, dark;
        for (const SceneValue &sv : all)
        {
            Fixture *fx = doc->fixture(sv.fxi);
            const QLCChannel *ch = fx != nullptr ? fx->channel(sv.channel) : nullptr;
            if (ch == nullptr)
                continue;
            if (ch->group() == QLCChannel::Intensity && ch->colour() == QLCChannel::NoColour)
                (sv.value > 0 ? lit : dark).insert(sv.fxi);
            const double hz = strobeHz(ch, sv.value);
            if (hz != 0)
                hzOf[sv.fxi] = qMax(hzOf.value(sv.fxi), hz);
        }
        // An effect that flashes them: only what is over 3 a second is kept,
        // so what was accepted before stays accepted.
        for (quint32 pid : scene->palettes())
        {
            const QLCPalette *pal = doc->palette(pid);
            const double hz = effectFlashHz(doc, scene, pal);
            if (hz >= 0 && hz <= 3.0)
                continue;
            const bool lasers = pal->effectParamValues().value(QStringLiteral("lasers"), 0.0) >= 0.5;
            const bool strobe = QFileInfo(pal->scriptPath()).fileName() == QLatin1String("strobe.js");
            QList<quint32> ids = scene->fixtures();
            for (quint32 gid : scene->fixtureGroups())
                if (const FixtureGroup *g = doc->fixtureGroup(gid))
                    ids += g->fixtureList();
            for (quint32 id : ids)
            {
                const Fixture *fx = doc->fixture(id);
                if (fx == nullptr || !FixtureRest::takesStrobe(fx, strobe && lasers))
                    continue;
                if (hz > 0)
                    hzOf[id] = qMax(hzOf.value(id), hz);
                else if (hzOf.value(id) == 0)
                    hzOf[id] = -1;
            }
        }
        if (hzOf.isEmpty())
            continue;
        QStringList keys;
        QString jump;
        QVariantList data;
        const QString subject = functionSubject(ctx, scene->id(), &keys, &jump, &data);
        Flash &fl = bySubject[keys.join(QLatin1Char(','))];
        fl.subject = subject;
        fl.keys = keys;
        fl.jump = jump;
        fl.data = data;
        QList<quint32> ids = hzOf.keys();
        std::sort(ids.begin(), ids.end());
        for (quint32 fid : ids)
        {
            // Dark the whole cue: it doesn't flash.
            if (dark.contains(fid) && !lit.contains(fid))
                continue;
            const double hz = hzOf.value(fid);
            if (hz > 3.0)
            {
                if (!fl.sure.contains(fid))
                    fl.sure << fid;
                fl.hz = qMax(fl.hz, hz);
            }
            else if (hz < 0 && !fl.maybe.contains(fid))
                fl.maybe << fid;
            fl.fp += QByteArray::number(fid) + '@' + QByteArray::number(hz, 'f', 1) + ';';
        }
    }
    for (auto it = bySubject.constBegin(); it != bySubject.constEnd(); ++it)
    {
        const Flash &fl = it.value();
        if (!fl.sure.isEmpty())
        {
            // decided (SHOW_REVIEW.md Q7, can change): four lights or more at
            // once is "a large part of the stage" -- a warning; fewer, a note.
            const bool large = fl.sure.count() >= 4;
            out << ReviewContext::make(QStringLiteral("PWR-05"),
                large ? ReviewFinding::Warning : ReviewFinding::Note,
                tr("%1 strobes %2 at about %3 Hz — over 3 a second. Post a strobe warning, or slow it "
                   "to 3 or under.").arg(fl.subject, nameList(ctx, fl.sure)).arg(qRound(fl.hz)),
                fl.keys, fl.fp, fl.jump, fl.data);
        }
        else if (!fl.maybe.isEmpty())
        {
            out << ReviewContext::make(QStringLiteral("PWR-05"), ReviewFinding::Note,
                tr("%1 may strobe %2 faster than 3 a second (the definition gives no rate; it's set "
                   "past half way).").arg(fl.subject, nameList(ctx, fl.maybe)),
                fl.keys, fl.fp, fl.jump, fl.data);
        }
    }
}

static void pwr06(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (Fixture *fx : ctx.doc()->fixtures())
    {
        if (fx == nullptr)
            continue;
        const Fixture::OutputRules rules = fx->outputRules();
        if (!(rules & (Fixture::ExemptBlackout | Fixture::ExemptGrandMaster)))
            continue;
        // A relay or a house / work light is what the rules are for.
        if (rules & (Fixture::Switch | Fixture::OnAtOpen))
            continue;
        const QLCFixtureDef *def = fx->fixtureDef();
        if (def == nullptr)
            continue;
        switch (def->type())
        {
            case QLCFixtureDef::MovingHead: case QLCFixtureDef::Scanner: case QLCFixtureDef::ColorChanger:
            case QLCFixtureDef::Strobe: case QLCFixtureDef::Flower: case QLCFixtureDef::Effect:
            case QLCFixtureDef::LEDBarBeams: case QLCFixtureDef::LEDBarPixels: case QLCFixtureDef::Laser:
                break;
            default:
                continue;
        }
        QStringList what;
        if (rules & Fixture::ExemptBlackout)
            what << tr("Blackout");
        if (rules & Fixture::ExemptGrandMaster)
            what << tr("the Grand Master");
        out << ReviewContext::make(QStringLiteral("PWR-06"), ReviewFinding::Warning,
            tr("%1 ignores %2. Blackout is a safety control: is it a work light on purpose?")
                .arg(fx->name(), what.join(tr(" and "))),
            fixtureKeys({ fx->id() }), QByteArray::number(int(rules)), QStringLiteral("fixtures"),
            variantIds({ fx->id() }));
    }
}

/* Board Q351: a fixture whose Behaves as was set by hand differs from what
   its definition and symbol suggest -- listed, so a show handed on says
   what was decided. One set to less than its definition allows is FIX-21. */
static void fix20(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (Fixture *fx : ctx.doc()->fixtures())
    {
        if (fx == nullptr || !fx->behaviourOverridden() || FixtureRest::behaviourRefused(fx))
            continue;
        const Fixture::Behaviour set = Fixture::Behaviour(fx->behaviourSetting());
        // What it would be without the unit's word: an old show's type row, else the definition or the guess.
        const Fixture::Behaviour guess = FixtureRest::defaultBehaviour(fx);
        if (set == guess)
            continue;
        const OutputRuleKeeper *keeper = ctx.doc()->outputRuleKeeper();
        const bool typed = keeper != nullptr && keeper->hazardTypeOf(fx);
        out << ReviewContext::make(QStringLiteral("FIX-20"), ReviewFinding::Note,
            (typed ? tr("%1 behaves as %2 (its old hazard type says %3).")
                   : tr("%1 behaves as %2 (its definition suggests %3)."))
                .arg(fx->name(), Fixture::behaviourName(set), Fixture::behaviourName(guess)),
            fixtureKeys({ fx->id() }), QByteArray::number(int(set)) + '/' + QByteArray::number(int(guess)),
            QStringLiteral("fixtures"), variantIds({ fx->id() }));
    }
}

/* A unit set to less than its definition says (owner, 2026-12-23: the
   definition is authoritative; a unit can only be made more hazardous).
   Not followed, and said: shows saved before could have a laser as a Light. */
static void fix21(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (Fixture *fx : ctx.doc()->fixtures())
    {
        if (!FixtureRest::behaviourRefused(fx))
            continue;
        const Fixture::Behaviour set = Fixture::Behaviour(fx->behaviourSetting());
        const Fixture::Behaviour is = FixtureRest::behaviour(fx);
        out << ReviewContext::make(QStringLiteral("FIX-21"), ReviewFinding::Warning,
            tr("%1 is set to behave as %2, but its definition makes it a %3: it stays a hazard and "
               "fires only when armed or held.")
                .arg(fx->name(), Fixture::behaviourName(set), Fixture::behaviourName(is)),
            fixtureKeys({ fx->id() }), QByteArray::number(int(set)) + '/' + QByteArray::number(int(is)),
            QStringLiteral("fixtures"), variantIds({ fx->id() }));
    }
}

/** The hazards in the show by definition and mode, in a stable order */
static QList<QList<Fixture *>> hazardsByDefinition(ReviewContext &ctx)
{
    QMap<QString, QList<Fixture *>> byName;
    for (Fixture *fx : ctx.doc()->fixtures())
        if (fx != nullptr && fx->fixtureDef() != nullptr && fx->fixtureMode() != nullptr
            && FixtureRest::declaredHazard(fx).isHazard())
            byName[QStringLiteral("%1 %2\n%3\n%4").arg(fx->fixtureDef()->manufacturer(), fx->fixtureDef()->model(),
                                                      fx->fixtureMode()->name(),
                                                      fx->fixtureDef()->definitionSourceFile())] << fx;
    return byName.values();
}

static QString definitionName(const Fixture *fx)
{
    return QStringLiteral("%1 %2").arg(fx->fixtureDef()->manufacturer(), fx->fixtureDef()->model()).trimmed();
}

static QList<quint32> idsOf(const QList<Fixture *> &list)
{
    QList<quint32> ids;
    for (const Fixture *fx : list)
        ids << fx->id();
    return ids;
}

/* docs/design/HAZARD_MARKS.md: a hazard whose definition doesn't say, for
   every channel, at which values it is dangerous. Locked at every value
   there; safe, but the unit cannot be moved or focused by hand either. */
static void fix27(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (const QList<Fixture *> &units : hazardsByDefinition(ctx))
    {
        const Fixture *fx = units.first();
        const HazardMarks marks = FixtureRest::declaredHazard(fx);
        QStringList left;
        for (const QLCChannel *ch : fx->fixtureMode()->channels())
            if (ch != nullptr && !marks.allReviewed({ ch->name() }))
                left << ch->name();
        if (left.isEmpty())
            continue;
        QString why;
        if (HazardMarks::isUnclassedLaser(fx->fixtureDef(), fx->fixtureMode())
            && !fx->fixtureDef()->hazardMarks().isHazard())
            why = tr("%1 is a laser whose definition gives no laser class, so it counts as a hazard, dark until "
                     "it is armed. Set its class, as its label says, in the Fixture Editor's Hazard tab.")
                      .arg(definitionName(fx));
        else if (left.size() == fx->fixtureMode()->channels().size())
            why = tr("%1 is a hazard, but its definition doesn't say which channels are dangerous: every "
                     "channel is locked at every value until it is armed or held.").arg(definitionName(fx));
        else
            why = trn("%1: %n of its channel(s) not confirmed in the Hazard tab, and locked at every value: %2.",
                      int(left.size())).arg(definitionName(fx), left.join(QStringLiteral(", ")));
        out << ReviewContext::make(QStringLiteral("FIX-27"), ReviewFinding::Note, why,
            fixtureKeys(idsOf(units)), left.join(QLatin1Char('/')).toUtf8(), QStringLiteral("fixtures"),
            variantIds(idsOf(units)));
    }
}

/* All zeros is not dark on every hazard. Only where somebody has looked: a
   channel nobody has reviewed is FIX-27's. */
static void fix28(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (const QList<Fixture *> &units : hazardsByDefinition(ctx))
    {
        const Fixture *fx = units.first();
        const HazardMarks marks = FixtureRest::declaredHazard(fx);
        QStringList never;
        for (const QLCChannel *ch : fx->fixtureMode()->channels())
        {
            if (ch == nullptr || !marks.channels.contains(ch->name()))
                continue;
            const HazardMarks::Channel c = marks.channels.value(ch->name());
            bool known = false;
            marks.offValue(ch->name(), &known);
            if (!known && (c.reviewed || c.zeroUnknown))
                never << ch->name();
        }
        if (never.isEmpty())
            continue;
        out << ReviewContext::make(QStringLiteral("FIX-28"), ReviewFinding::Warning,
            tr("%1: no value is known to turn off %2. A stop sends 0, which may not be dark: use its key "
               "switch or emergency stop.").arg(definitionName(fx), never.join(QStringLiteral(", "))),
            fixtureKeys(idsOf(units)), never.join(QLatin1Char('/')).toUtf8(), QStringLiteral("fixtures"),
            variantIds(idsOf(units)));
    }
}

/* Owner, 2026-12-23: a laser that being held off may not put out. (One with
   no class is a hazard here: FIX-27 lists it.) Where somebody has marked
   every channel, FIX-28 speaks. A class 1 or 2 one is a light. */
static void fix26(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (Fixture *fx : ctx.doc()->fixtures())
    {
        if (!FixtureRest::isLaser(fx) || !FixtureRest::isHazard(fx) || FixtureRest::laserDarkAtZero(fx)
            || fx->fixtureMode() == nullptr)
            continue;
        const HazardMarks marks = FixtureRest::declaredHazard(fx);
        QStringList names;
        for (const QLCChannel *ch : fx->fixtureMode()->channels())
            if (ch != nullptr)
                names << ch->name();
        if (marks.allReviewed(names))
            continue;
        out << ReviewContext::make(QStringLiteral("FIX-26"), ReviewFinding::Warning,
            tr("%1's definition doesn't say that 0 turns its beam off, so it may still fire when the "
               "app holds it off. Check the real unit with every channel at 0, and use its key switch "
               "until you have.").arg(fx->name()),
            fixtureKeys({ fx->id() }), QByteArray("off"), QStringLiteral("fixtures"), variantIds({ fx->id() }));
    }
}

/* Machinery a person moves whose move is called to nobody's phone. */
static void fix31(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    const StageMachines *machines = doc->stageMachines();
    if (!machines->hasHandMoved())
        return;
    QSet<quint32> said;
    for (const ShowTree::Production &p : doc->showTree()->productions())
        for (const ShowTree::CueList &l : p.lists)
        {
            const Chaser *ch = l.isSubCues() || l.looks ? nullptr : qobject_cast<Chaser *>(doc->function(l.chaser));
            for (int step = 0; ch != nullptr && step < ch->stepsCount(); ++step)
                for (const StageMachines::HandMove &m : machines->handMoves(ch, step))
                {
                    if (said.contains(m.fixture) || !doc->crewCalls()->stationName(m.station).isEmpty())
                        continue;
                    said.insert(m.fixture);
                    out << ReviewContext::make(QStringLiteral("FIX-31"), ReviewFinding::Warning,
                        tr("%1 is moved by a person, but no crew station is chosen for it: its cues call nobody's "
                           "phone (first in cue %2).").arg(m.name, ch->stepCue(step)),
                        fixtureKeys({ m.fixture }), QByteArray::number(m.station), QStringLiteral("fixtures"),
                        variantIds({ m.fixture }));
                }
        }
}

/* Board Q352/Q353: the hazards some scene sets above off (a cue's, a VC
   button's, any): the ones the spotter has to let fire. */
static QList<quint32> hazardsCued(Doc *doc)
{
    const OutputRuleKeeper *k = doc->outputRuleKeeper();
    return k != nullptr ? k->hazardsCued() : QList<quint32>();
}

static void fix22(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const DeskRecord *desk = ctx.doc()->deskRecord();
    const OutputRuleKeeper *keeper = ctx.doc()->outputRuleKeeper();
    QStringList burst, running, phoned, unheld, alone, lso, keep;
    QList<quint32> keepIds;
    // Its key is set on this computer, but nobody can press it now (its device away, not patched, turned off).
    QStringList burstDead, runningDead;
    QList<quint32> burstDeadIds, runningDeadIds;
    QList<quint32> burstIds, runningIds, phonedIds, unheldIds, aloneIds, lsoIds;
    for (quint32 id : hazardsCued(ctx.doc()))
    {
        const Fixture *fx = ctx.doc()->fixture(id);
        const bool isBurst = FixtureRest::behaviour(fx) == Fixture::HazardBurstBehaviour;
        /* Hazard workflow H1 (board Q408/Q409/Q411): each hazard has a list
           of spotters and fires only while every one of them holds (arms).
           The Board operator's hold and arm are this computer's keys; the
           others' are their phones. */
        const QList<quint32> list = keeper != nullptr ? keeper->spottersOf(id)
                                                      : QList<quint32>({ OutputRuleKeeper::kBoardOperator });
        // The show is incomplete: nobody, or somebody with no hold -- never fires.
        if (list.isEmpty())
            continue;               // said below, for every hazard
        QStringList lost;
        for (quint32 s : list)
            if (keeper != nullptr && !keeper->spotterHasHoldId(s))
                lost << (keeper->spotterName(s).isEmpty() ? tr("a spotter no longer in the show")
                                                          : keeper->spotterName(s));
        if (!lost.isEmpty())
        {
            unheld << QStringLiteral("%1 (%2)").arg(fx->name(), lost.join(QStringLiteral(", ")));
            unheldIds << id;
            continue;
        }
        /* H3: a Running hazard whose type needs a laser safety officer, with
           nobody but the Board operator on its list: it never fires. */
        if (keeper != nullptr && keeper->lacksLso(fx))
        {
            lso << fx->name();
            lsoIds << id;
            continue;
        }
        bool phone = false;
        for (quint32 s : list)
            phone = phone || s != OutputRuleKeeper::kBoardOperator;
        if (phone)
        {
            phoned << fx->name();
            phonedIds << id;
        }
        // This computer cannot hold (arm) for the Board operator.
        if (!list.contains(OutputRuleKeeper::kBoardOperator))
            continue;
        /* One its spotters must hold needs this computer's Hazard hold as
           well as its Hazard arm. */
        if (!isBurst && keeper != nullptr && keeper->mustHold(id)
            && (desk == nullptr || !desk->isLive(DeskRecord::HazardHold)))
        {
            if (desk != nullptr && desk->isSet(DeskRecord::HazardHold))
            {
                burstDead << fx->name();
                burstDeadIds << id;
            }
            else
            {
                keep << fx->name();
                keepIds << id;
            }
        }
        const DeskRecord::Role needs = isBurst ? DeskRecord::HazardHold : DeskRecord::HazardArm;
        if (desk != nullptr && desk->isLive(needs))
            continue;
        if (desk != nullptr && desk->isSet(needs))
        {
            (isBurst ? burstDead : runningDead) << fx->name();
            (isBurst ? burstDeadIds : runningDeadIds) << id;
            continue;
        }
        (isBurst ? burst : running) << fx->name();
        (isBurst ? burstIds : runningIds) << id;
    }
    /* Nobody on its list: whether or not a cue uses it yet (the owner,
       2026-12-23: "a hazard with no spotters is never allowed to fire and
       should indicate that and throw a review error"). */
    if (keeper != nullptr)
        for (quint32 id : keeper->hazards())
            if (const Fixture *fx = ctx.doc()->fixture(id); fx != nullptr && keeper->spottersOf(id).isEmpty())
            {
                alone << fx->name();
                aloneIds << id;
            }
    if (!alone.isEmpty())
        out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Blocker,
            tr("NO SPOTTER on %1: it never fires, in any mode. Tick who must clear it in "
               "Settings ▸ Hazards.").arg(alone.join(QStringLiteral(", "))),
            fixtureKeys(aloneIds), QByteArray("nospotter"), QStringLiteral("hazards"), variantIds(aloneIds));
    /* Per mode (the owner, 2026-12-23: dry or live "per modes ... and have
       alerts as needed"): the show's own settings, whatever mode it is in. */
    if (keeper != nullptr)
    {
        using Mode = OutputRuleKeeper::ShowMode;
        using Firing = OutputRuleKeeper::Firing;
        const OutputRuleKeeper::SpotterPlan plan = keeper->spotterPlan();
        QStringList dry, noRehearsal, lsoRehearsal, fewer, real;
        QList<quint32> dryIds, noRehearsalIds, lsoRehearsalIds, fewerIds, realIds;
        for (quint32 id : keeper->hazards())
        {
            const Fixture *fx = ctx.doc()->fixture(id);
            if (fx == nullptr)
                continue;
            if (keeper->startsAs(id, Mode::Operate) == Firing::Dry)
            {
                dry << fx->name();
                dryIds << id;
            }
            const QList<quint32> inShow = plan.listOf(id), rehearsal = plan.listIn(id, Mode::Rehearsal);
            if (rehearsal.isEmpty() && !inShow.isEmpty())
            {
                noRehearsal << fx->name();
                noRehearsalIds << id;
            }
            else if (!rehearsal.isEmpty() && keeper->lacksLso(fx, Mode::Rehearsal) && !keeper->lacksLso(fx))
            {
                lsoRehearsal << fx->name();
                lsoRehearsalIds << id;
            }
            else if (std::any_of(inShow.cbegin(), inShow.cend(),
                                 [&rehearsal](quint32 s) { return !rehearsal.contains(s); }))
            {
                fewer << QStringLiteral("%1 (%2)").arg(fx->name(), keeper->spotterNames(rehearsal));
                fewerIds << id;
            }
            if (keeper->isBurstHazard(id) && keeper->startsAs(id, Mode::Rehearsal) == Firing::Live)
            {
                real << fx->name();
                realIds << id;
            }
        }
        auto say = [&out](ReviewFinding::Severity severity, const QString &text, const QList<quint32> &ids,
                          const QByteArray &key) {
            if (!ids.isEmpty())
                out << ReviewContext::make(QStringLiteral("FIX-22"), severity, text, fixtureKeys(ids), key,
                                           QStringLiteral("hazards"), variantIds(ids));
        };
        say(ReviewFinding::Blocker,
            tr("DRY RUN in Operate on %1: its cues go and the audience never sees it. Set it to Live in "
               "Settings ▸ Hazards.").arg(dry.join(QStringLiteral(", "))), dryIds, QByteArray("drylive"));
        say(ReviewFinding::Blocker,
            tr("NO SPOTTER in Rehearsal on %1: it never fires there. Tick who clears it, or use the same list as "
               "Operate, in Settings ▸ Hazards.").arg(noRehearsal.join(QStringLiteral(", "))),
            noRehearsalIds, QByteArray("nospotterrehearsal"));
        say(ReviewFinding::Blocker,
            tr("%1 needs a laser safety officer, and in Rehearsal only the Board operator is on its list: it never "
               "fires there. Add the LSO in Settings ▸ Hazards.").arg(lsoRehearsal.join(QStringLiteral(", "))),
            lsoRehearsalIds, QByteArray("nolsorehearsal"));
        say(ReviewFinding::Warning,
            tr("Fewer people clear these in Rehearsal than in Operate: %1. Check that is what you want in "
               "Settings ▸ Hazards.").arg(fewer.join(QStringLiteral(", "))), fewerIds, QByteArray("fewer"));
        say(ReviewFinding::Warning,
            tr("FIRES FOR REAL in Rehearsal: %1. Each run of its cue uses some up. Set it to Dry for Rehearsal in "
               "Settings ▸ Hazards, or accept this.").arg(real.join(QStringLiteral(", "))), realIds,
            QByteArray("realrehearsal"));
    }
    if (!lso.isEmpty())
        out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Blocker,
            tr("Cues fire %1, whose type needs a laser safety officer, but only the Board operator is on its "
               "list: it never fires. Add the LSO to its spotters in Settings ▸ Hazards.")
                .arg(lso.join(QStringLiteral(", "))),
            fixtureKeys(lsoIds), QByteArray("nolso"), QStringLiteral("hazards"), variantIds(lsoIds));
    if (!keep.isEmpty())
        out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Blocker,
            tr("Cues fire %1, set to Must Hold with the Board operator among its spotters, but no Hazard hold is "
               "set on this computer: they never fire. Set Hazard hold in Control ▸ Control Surfaces… ▸ Hazards, "
               "or make it Arm Once in Settings ▸ Hazards.")
                .arg(keep.join(QStringLiteral(", "))),
            fixtureKeys(keepIds), QByteArray("keephold"), QStringLiteral("hazardkeys"), variantIds(keepIds));
    if (!burst.isEmpty())
        out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Blocker,
            tr("Cues fire %1 (a Burst hazard) with the Board operator among its spotters, but no Hazard hold "
               "is set on this computer: they never fire. Set Hazard hold in Control ▸ Control Surfaces… ▸ Hazards, or "
               "give it other spotters in Settings ▸ Hazards.")
                .arg(burst.join(QStringLiteral(", "))),
            fixtureKeys(burstIds), QByteArray("hold"), QStringLiteral("hazardkeys"), variantIds(burstIds));
    /* Set, but nobody can press it: it looked done (the owner, 2026-12-22:
       hazard keys left on a MIDI port long gone, and nothing said so). */
    auto dead = [&](DeskRecord::Role role, const QString &what, const QList<quint32> &ids, const QByteArray &key) {
        out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Blocker,
            tr("%1 can't be pressed (%2), and cues fire %3. Plug its device in, or Learn it on another control "
               "in Control ▸ Control Surfaces… ▸ Hazards.")
                .arg(DeskRecord::roleName(role), desk->stateText(role), what),
            fixtureKeys(ids), key, QStringLiteral("hazardkeys"), variantIds(ids));
    };
    if (!burstDead.isEmpty())
        dead(DeskRecord::HazardHold, tr("%1, which then never fires").arg(burstDead.join(QStringLiteral(", "))),
             burstDeadIds, QByteArray("holddead"));
    if (!runningDead.isEmpty())
        dead(DeskRecord::HazardArm, tr("%1, which then never fires").arg(runningDead.join(QStringLiteral(", "))),
             runningDeadIds, QByteArray("armdead"));
    // A show that fires hazards with no Kill: nothing turns one off at once.
    const QList<quint32> cued = hazardsCued(ctx.doc());
    if (!cued.isEmpty() && desk != nullptr && desk->isSet(DeskRecord::HazardKill)
        && !desk->isLive(DeskRecord::HazardKill))
        dead(DeskRecord::HazardKill, tr("hazards it would turn off at once"), cued, QByteArray("killdead"));
    if (!cued.isEmpty() && (desk == nullptr || !desk->isSet(DeskRecord::HazardKill)))
        out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Warning,
            tr("Cues fire hazards, but no Hazard kill is set on this computer: the spotter has nothing "
               "that turns them all off at once. Set it in Control ▸ Control Surfaces… ▸ Hazards."),
            fixtureKeys(cued), QByteArray("kill"), QStringLiteral("hazardkeys"), variantIds(cued));
    if (!running.isEmpty())
        out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Blocker,
            tr("Cues fire %1 (a Running hazard) with the Board operator among its spotters, but no Hazard arm "
               "is set on this computer: they never fire. Set Hazard arm in Control ▸ Control Surfaces… ▸ Hazards, or "
               "give it other spotters in Settings ▸ Hazards.")
                .arg(running.join(QStringLiteral(", "))),
            fixtureKeys(runningIds), QByteArray("arm"), QStringLiteral("hazardkeys"), variantIds(runningIds));
    if (!unheld.isEmpty())
        out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Blocker,
            tr("Cues fire %1, but that spotter has no hold: a show has at most %2 spotters (the first %2 "
               "in the list), or the spotter is gone, so it never fires. Remove a spotter or change its "
               "spotters in Settings ▸ Hazards.")
                .arg(unheld.join(QStringLiteral(", "))).arg(OutputRuleKeeper::kMaxSpotters),
            fixtureKeys(unheldIds), QByteArray("nohold"), QStringLiteral("hazards"), variantIds(unheldIds));
    /* Spotters' phones with no show PIN: anyone on the show Wi-Fi who opens
       the spotter page could hold a hazard for them. */
    if (!phoned.isEmpty() && (ctx.doc()->operateSettings() == nullptr || !ctx.doc()->operateSettings()->hasPin()))
        out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Warning,
            tr("%1 held from a spotter's phone, but the show has no PIN: anyone on the show Wi-Fi who "
               "opens the spotter page could hold it. Give the show a PIN (Settings ▸ Operate & PIN).")
                .arg(phoned.join(QStringLiteral(", "))),
            fixtureKeys(phonedIds), QByteArray("phonepin"), QStringLiteral("hazards"), variantIds(phonedIds));
    /* H2 (board Q410): "Spotters use their phones" is on, so the phones must
       be able to get in, and only with a PIN. */
    if (keeper != nullptr && keeper->spotterPhones())
    {
        const ShowOperate *op = ctx.doc()->operateSettings();
        if (op == nullptr || !op->hasPin())
            out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Blocker,
                tr("Spotters use their phones, but the show has no PIN: no phone can hold, arm or kill. Set "
                   "a PIN in Settings ▸ Operate & PIN."),
                QStringList() << QStringLiteral("show"), QByteArray("phonesnopin"), QStringLiteral("hazards"));
        const ShowWebAccess *web = ctx.doc()->webAccess();
        if (web != nullptr && web->isEnabled() && web->network() && web->state() != ShowWebAccess::Failed
            && web->crewNetworkUnusable())
            out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Blocker,
                web->crewNetworkMissing()
                    ? tr("Spotters use their phones, but the crew network %1 is not on this computer: no phone can "
                         "reach the spotter page. Connect this computer's crew interface, or pick another network in "
                         "Settings ▸ Web Pages ▸ Phones join.").arg(web->crewNetwork())
                    : tr("Spotters use their phones, but the crew network %1 overlaps the show network %2, so it is not "
                         "used and no phone gets a QR. Pick another network in Settings ▸ Web Pages ▸ Phones join.").arg(web->crewNetwork(), web->crewNetworkConflict()),
                QStringList() << QStringLiteral("show"), QByteArray("phonesnoaddress"), QStringLiteral("hazards"));
        else if (web != nullptr && web->isEnabled() && web->network()
            && (web->state() == ShowWebAccess::Failed || web->phoneBaseUrl().isEmpty()))
            out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Blocker,
                tr("Spotters use their phones, but web access %1: no phone can reach the spotter page. Join "
                   "this computer to the show network, or see Settings ▸ Web Pages.")
                    .arg(web->state() == ShowWebAccess::Failed ? tr("did not start") : tr("has no address a phone can reach")),
                QStringList() << QStringLiteral("show"), QByteArray("phonesnoaddress"), QStringLiteral("hazards"));
        else if (web != nullptr && web->isEnabled() && web->network() && web->crewNetwork().isEmpty()
                 && web->showNetworks().isEmpty())
            out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Warning,
                tr("No show network is known (a USB-DMX or sACN-only rig, or Art-Net not set up): the spotters' "
                   "QRs point at %1, this computer's default route, which may be the house network. Make sure "
                   "phones reach it only on the show's own network, or set the show's networks in Settings ▸ "
                   "Show Network.").arg(web->phoneHost()),
                QStringList() << QStringLiteral("show"), QByteArray("phonesnoshownet"), QStringLiteral("hazards"));
        else if (web != nullptr && web->isEnabled() && web->network() && web->phoneHostOffShowNetwork())
            out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Warning,
                tr("The spotters' QRs point at %1, which is not on the show network (%2): a phone there sends "
                   "the page and the PIN over plain http on another network. Pick the show network's address "
                   "in Settings ▸ Hazards.")
                    .arg(web->phoneHost(), web->showNetworks().join(QStringLiteral(", "))),
                QStringList() << QStringLiteral("show"), QByteArray("phonesoffnetwork"), QStringLiteral("hazards"));
        if (keeper->qrRotationUnsaved())
            out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Warning,
                tr("A spotter's QR was replaced but the show is not saved: until it is, an earlier save, a "
                   "backup or an autosave brings the old card back. Save the show."),
                QStringList() << QStringLiteral("show"), QByteArray("qrunsaved"), QStringLiteral("hazards"));
        if (web == nullptr || !web->isEnabled() || !web->network())
            out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Blocker,
                tr("Spotters use their phones, but web access is off or reachable from this computer only: "
                   "no phone can reach the spotter page. Apply it again in Settings ▸ Hazards, or turn "
                   "web access on in Settings ▸ Web Pages."),
                QStringList() << QStringLiteral("show"), QByteArray("phonesweb"), QStringLiteral("hazards"));
    }
    /* H3: a hazard's kept protections in a venue's stored copy not yet
       written beside the show: lost if the show is closed without a save
       that can write it. */
    const VenueCorrections *venues = ctx.doc()->programmer() != nullptr ? ctx.doc()->programmer()->venueCorrections()
                                                                         : nullptr;
    if (venues != nullptr && venues->hasUnsavedRewrites())
        out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Warning,
            tr("A hazard's kept protections in a venue's stored copy are not saved: the venues file beside the "
               "show could not be written. Save the show somewhere it can be written before closing it."),
            QStringList() << QStringLiteral("show"), QByteArray("venuepinunsaved"), QStringLiteral("hazards"));
    /* Board Q419 C: the show is saved in a form older builds refuse to
       open, because of these hazards (released 0.5.0-0.5.2 have no hazard
       arming and play every hazard on its cue, ungated). Said, so nobody
       is surprised at the door. */
    if (keeper != nullptr)
    {
        const QStringList newer = keeper->hazardsOlderBuildsCannotHonour();
        /* Q421 B: hazards on the Board operator alone keep the usual root,
           so 0.5.0-0.5.2 open the show and play them ungated -- said when
           cues fire them. */
        if (newer.isEmpty() && !hazardsCued(ctx.doc()).isEmpty())
            out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Note,
                tr("qlcconsole 0.5.2 and older open this show and play its hazards on their cues with no hold "
                   "or arm (they have no hazard arming). Run it on %1 or later only, or give a hazard a "
                   "spotter besides the Board operator: older versions then refuse to open it (and here it "
                   "then also needs that spotter's hold or arm).")
                    .arg(QLCFile::newWorkspaceSince()),
                QStringList() << QStringLiteral("show"), QByteArray("olderungated"), QStringLiteral("hazards"));
        if (!newer.isEmpty())
            out << ReviewContext::make(QStringLiteral("FIX-22"), ReviewFinding::Note,
                (newer.size() <= 1
                     ? tr("Older qlcconsole versions (before %2) can't open this show: %1 needs its spotters, and "
                          "0.5.0 to 0.5.2 have no hazard arming -- they play every hazard on its cue, ungated. It "
                          "is saved so that they refuse it.")
                     : tr("Older qlcconsole versions (before %2) can't open this show: %1 need their spotters, "
                          "and 0.5.0 to 0.5.2 have no hazard arming -- they play every hazard on its cue, "
                          "ungated. It is saved so that they refuse it."))
                    .arg(newer.size() <= 1 ? newer.value(0)
                                           : tr("%1 and %2").arg(QStringList(newer.mid(0, newer.size() - 1))
                                                                     .join(QStringLiteral(", ")), newer.last()),
                         QLCFile::newWorkspaceSince()),
                QStringList() << QStringLiteral("show"), QByteArray("newerroot"), QStringLiteral("hazards"));
    }
}

/* Third review N7: a hazard takes only its cue's own level -- an effect on
   it (an EFX, an RGB matrix, an effect look, a chaser inside the cue) never
   drives it. Said on the cue, so nobody waits for a haze chase that never
   comes. */
static void fix24(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    ShowTreeController *st = doc->showTree();
    if (st == nullptr)
        return;
    QSet<quint32> hazards;
    for (Fixture *fx : doc->fixtures())
        if (fx != nullptr && FixtureRest::isHazard(fx))
            hazards.insert(fx->id());
    if (hazards.isEmpty())
        return;
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
            for (const ShowTree::Cue &c : l.cues)
            {
                QStringList what;
                QSet<quint32> on;
                QList<quint32> fids;
                if (const Collection *coll = qobject_cast<const Collection *>(doc->function(c.collection)))
                    fids = coll->functions();
                for (int i = 0; i < fids.size() && i < 256; ++i)
                {
                    Function *f = doc->function(fids.at(i));
                    if (f == nullptr)
                        continue;
                    if (const Collection *sub = qobject_cast<const Collection *>(f))
                    {
                        fids << sub->functions();
                        continue;
                    }
                    QSet<quint32> fxs;
                    if (const EFX *efx = qobject_cast<const EFX *>(f))
                        for (const EFXFixture *ef : efx->fixtures())
                            fxs.insert(ef->head().fxi);
                    else if (const RGBMatrix *m = qobject_cast<const RGBMatrix *>(f))
                    {
                        if (const FixtureGroup *g = doc->fixtureGroup(m->fixtureGroup()))
                            for (quint32 id : g->fixtureList())
                                fxs.insert(id);
                    }
                    else if (qobject_cast<const Chaser *>(f) != nullptr)
                        fxs = hazards;      // a chase inside a cue: anything it may reach
                    else if (const Scene *sc = qobject_cast<const Scene *>(f))
                    {
                        bool effect = false;
                        for (quint32 pid : sc->palettes())
                            if (const QLCPalette *pal = doc->palette(pid))
                                effect = effect || pal->type() == QLCPalette::Effect;
                        if (effect)
                        {
                            for (quint32 id : sc->fixtures())
                                fxs.insert(id);
                            for (quint32 gid : sc->fixtureGroups())
                                if (const FixtureGroup *g = doc->fixtureGroup(gid))
                                    for (quint32 id : g->fixtureList())
                                        fxs.insert(id);
                        }
                    }
                    const QSet<quint32> hit = fxs & hazards;
                    if (!hit.isEmpty())
                    {
                        on += hit;
                        what << f->name();
                    }
                }
                if (on.isEmpty())
                    continue;
                QStringList names;
                QList<quint32> ids = on.values();
                std::sort(ids.begin(), ids.end());
                for (quint32 id : ids)
                    if (const Fixture *fx = doc->fixture(id))
                        names << fx->name();
                const QString cueName = c.number.isEmpty() ? c.name : c.number + QLatin1Char(' ') + c.name;
                out << ReviewContext::make(QStringLiteral("FIX-24"), ReviewFinding::Note,
                    tr("Cue %1: %2 does not drive %3 -- a hazard takes only its cue's own level, never an "
                       "effect's.").arg(cueName, what.join(QStringLiteral(", ")), names.join(QStringLiteral(", "))),
                    fixtureKeys(ids), QByteArray::number(c.id), QStringLiteral("fixtures"), variantIds(ids));
            }
}

/* A Burst hazard whose level carries on into the cue after the one that
   fires it (board Q404 A): a burst usually ends in its own cue. Each cue
   it tracks on into still needs the spotter's Hold, and its Burst limit
   counts the whole span -- said once per span, on the cue that fires it. */
static void fix25(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    ShowTreeController *st = doc->showTree();
    if (st == nullptr)
        return;
    QList<quint32> bursts;
    for (Fixture *fx : doc->fixtures())
        if (fx != nullptr && FixtureRest::behaviour(fx) == Fixture::HazardBurstBehaviour)
            bursts << fx->id();
    if (bursts.isEmpty())
        return;
    // Only theirs, each cue: not every look of every cue (a review runs on
    // each change).
    const QSet<quint32> burstSet(bursts.cbegin(), bursts.cend());
    auto up = [](const QByteArray &v) { return std::any_of(v.cbegin(), v.cend(), [](char c) { return c != 0; }); };
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
        {
            if (l.looks || l.isSubCues())
                continue;
            QHash<quint32, int> start;          // hazard -> the cue that began its span
            QSet<quint32> said;
            QHash<quint32, QByteArray> before;
            for (int ci = 0; ci < l.cues.count(); ++ci)
            {
                const QHash<quint32, QByteArray> now = st->cueLevels(l.cues.at(ci).id, burstSet);
                for (quint32 id : std::as_const(bursts))
                {
                    const bool was = ci > 0 && up(before.value(id));
                    const bool is = up(now.value(id));
                    if (is && !was)
                    {
                        start.insert(id, ci);
                        said.remove(id);
                    }
                    else if (is && was && !said.contains(id))
                    {
                        said.insert(id);
                        const int at = start.value(id, ci - 1);
                        const ShowTree::Cue &c = l.cues.at(at);
                        const Fixture *fx = doc->fixture(id);
                        out << ReviewContext::make(QStringLiteral("FIX-25"), ReviewFinding::Warning,
                            tr("%1 stays up past %2 — a burst usually ends in its own cue.")
                                .arg(fx != nullptr ? fx->name() : tr("A hazard"), ctx.cueText(l, at)),
                            { QStringLiteral("list:%1/cue:%2").arg(l.id).arg(c.id) },
                            "fix25:" + QByteArray::number(l.id) + ':' + QByteArray::number(c.id) + ':'
                                + QByteArray::number(id),
                            QStringLiteral("cue"), QVariantList() << c.id);
                    }
                }
                before = now;
            }
        }
}

/* Every hazard and every switch, guessed or set: what a stop and a run do
   to it differ from a light, so a show handed on says so. The kind is in
   the fingerprint: a rename that changes it comes back. */
static void fix23(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const OutputRuleKeeper *keeper = ctx.doc()->outputRuleKeeper();
    for (Fixture *fx : ctx.doc()->fixtures())
    {
        if (fx == nullptr)
            continue;
        const Fixture::Behaviour b = FixtureRest::behaviour(fx);
        if (!Fixture::isHazardBehaviour(int(b)) && b != Fixture::SwitchBehaviour)
            continue;
        /* Where its kind comes from: its definition, the unit set by hand, an
           old show's type row (FIX-29), or a guess. */
        const bool hazard = Fixture::isHazardBehaviour(int(b));
        const bool typed = hazard && keeper != nullptr && keeper->hazardTypeOf(fx);
        const bool declared = hazard && FixtureRest::declaredBehaviour(fx) == b;
        QString source = declared ? tr("its definition")
                                  : fx->behaviourOverridden() ? tr("set by hand")
                                                              : typed ? tr("its old hazard type") : tr("guessed");
        if (hazard && fx->hazardClearanceMm() > 0.0)
            source += tr("; keep clear %1").arg(MeasurementUnits::formatLength(fx->hazardClearanceMm()));
        if (hazard && !fx->hazardNotes().isEmpty())
            source += QStringLiteral("; ") + fx->hazardNotes();
        QString what;
        switch (b)
        {
            case Fixture::HazardBurstBehaviour:
                what = tr("fires only while the spotter's Hazard hold is held");
                break;
            case Fixture::HazardRunningBehaviour:
                what = tr("fires once the spotter's Hazard arm has armed it, until their Hazard kill");
                break;
            default:
                what = tr("holds its state while editing and through a stop");
                break;
        }
        QString message = tr("%1 behaves as %2 (%3): it %4.").arg(fx->name(), Fixture::behaviourName(b), source, what);
        // The fingerprint is the kind alone, so an acceptance made before still stands.
        out << ReviewContext::make(QStringLiteral("FIX-23"), ReviewFinding::Note, message,
            fixtureKeys({ fx->id() }), QByteArray::number(int(b)),
            QStringLiteral("fixtures"), variantIds({ fx->id() }));
    }
}

/* A hazard type's row in a show saved before the definition decided (owner,
   2026-12-23): it still protects as it did; Fix puts it on its fixtures.
   Its limit, clearance and notes are said here: nothing on screen else does. */
static void fix29(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const OutputRuleKeeper *keeper = ctx.doc()->outputRuleKeeper();
    if (keeper == nullptr)
        return;
    for (const OutputRuleKeeper::HazardType &t : keeper->hazardTypes())
    {
        QList<quint32> units;
        bool looser = false;
        for (const Fixture *fx : ctx.doc()->fixtures())
            if (fx != nullptr && OutputRuleKeeper::typeKeyOf(fx) == t.key())
            {
                units << fx->id();
                looser = looser || (t.kind == int(Fixture::HazardRunningBehaviour) && !fx->behaviourOverridden()
                                    && FixtureRest::guessBehaviour(fx) == Fixture::HazardBurstBehaviour);
            }
        QStringList says { Fixture::behaviourName(Fixture::Behaviour(t.kind)) };
        if (t.limitMs > 0)
            says << tr("a %1 Burst limit").arg(OutputRuleKeeper::limitText(t.limitMs));
        if (t.needsLso)
            says << tr("an LSO");
        if (t.clearanceMm > 0.0)
            says << tr("keep clear %1").arg(MeasurementUnits::formatLength(t.clearanceMm));
        if (!t.notes.isEmpty())
            says << t.notes;
        QString message = units.isEmpty()
            ? tr("An old hazard type is still in the show: %1 (%2). None of it is in the rig here.")
                  .arg(OutputRuleKeeper::typeName(t), says.join(QStringLiteral(", ")))
            : trn("%1 still has a hazard type from an older show (%2), for %n fixture(s).", int(units.size()))
                  .arg(OutputRuleKeeper::typeName(t), says.join(QStringLiteral(", ")));
        message += QLatin1Char(' ') + tr("Hazards come from the definition now: Fix puts this on its fixtures.");
        if (looser)
            message += QLatin1Char(' ') + tr("Some of them then need a hold to fire: they are Bursts by their "
                                             "definition or name.");
        out << ReviewContext::make(QStringLiteral("FIX-29"), ReviewFinding::Warning, message,
            units.isEmpty() ? QStringList { QStringLiteral("hazardtype:%1").arg(t.key()) } : fixtureKeys(units),
            t.key().toUtf8(), QStringLiteral("hazards"), QVariantList { t.key() });
    }
}

/* H3: a type's row that makes units guessed as Burst run as Running -- by
   design the show's row wins, but they no longer need a hold: said. */
static void fix23RunsBursts(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const OutputRuleKeeper *keeper = ctx.doc()->outputRuleKeeper();
    if (keeper == nullptr)
        return;
    QMap<QString, QList<quint32>> byType;
    QHash<QString, QString> names;
    for (Fixture *fx : ctx.doc()->fixtures())
    {
        OutputRuleKeeper::HazardType t;
        if (fx == nullptr || fx->behaviourOverridden() || !keeper->hazardTypeOf(fx, &t)
            || t.kind != int(Fixture::HazardRunningBehaviour)
            || FixtureRest::guessBehaviour(fx) != Fixture::HazardBurstBehaviour)
            continue;
        byType[t.key()] << fx->id();
        names.insert(t.key(), OutputRuleKeeper::typeName(t));
    }
    for (auto it = byType.constBegin(); it != byType.constEnd(); ++it)
        out << ReviewContext::make(QStringLiteral("FIX-23"), ReviewFinding::Warning,
            trn("%1's row makes %n unit(s) guessed as Burst run as Running: they no longer need a hold.",
                int(it.value().size())).arg(names.value(it.key())),
            fixtureKeys(it.value()), QByteArray("burstrunning"), QStringLiteral("hazards"), variantIds(it.value()));
}

/****************************************************************************
 * Files (FILE)
 ****************************************************************************/

static QList<QPair<Function *, QString>> mediaFiles(Doc *doc)
{
    QList<QPair<Function *, QString>> files;
    for (Function *f : doc->functions())
    {
        if (Audio *a = qobject_cast<Audio *>(f))
        {
            if (!a->getSourceFileName().isEmpty())
                files << qMakePair(f, a->getSourceFileName());
        }
        else if (Video *v = qobject_cast<Video *>(f))
        {
            const QString url = v->sourceUrl();
            if (!url.isEmpty() && !url.contains(QStringLiteral("://")))
                files << qMakePair(f, url);
        }
    }
    return files;
}

static void file01(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    if (doc->workspacePath().isEmpty())
        return;                                 // an unsaved show has no folder yet
    for (const auto &m : mediaFiles(doc))
    {
        if (!QFileInfo::exists(m.second))
            continue;                           // FILE-02's
        if (!QDir::isAbsolutePath(doc->normalizeComponentPath(m.second)))
            continue;
        out << ReviewContext::make(QStringLiteral("FILE-01"), ReviewFinding::Warning,
            tr("'%1' plays %2, outside the show's folder: it works on this computer only. "
               "File ▸ Collect for Transfer copies it in.")
                .arg(m.first->name(), QDir::toNativeSeparators(m.second)),
            { QStringLiteral("fn:%1").arg(m.first->id()) }, m.second.toUtf8(),
            QStringLiteral("function"), QVariantList() << m.first->id());
    }
}

static void file02(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    for (const auto &m : mediaFiles(ctx.doc()))
    {
        if (QFileInfo::exists(m.second))
            continue;
        out << ReviewContext::make(QStringLiteral("FILE-02"), ReviewFinding::Blocker,
            tr("'%1' plays %2, which isn't there.")
                .arg(m.first->name(), QFileInfo(m.second).fileName()),
            { QStringLiteral("fn:%1").arg(m.first->id()) }, m.second.toUtf8(),
            QStringLiteral("function"), QVariantList() << m.first->id());
    }
}

static void file08(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    // A video track left in Build or Train (Q444 B): fine while building,
    // but in the show its picture never reaches the audience.
    for (Function *f : ctx.doc()->functionsByType(Function::ShowType))
    {
        Show *show = qobject_cast<Show *>(f);
        if (show == nullptr)
            continue;
        for (Track *t : show->videoTracksOffScreen())
        {
            const QString mode = Track::playModeName(t->playMode());
            out << ReviewContext::make(QStringLiteral("FILE-08"), ReviewFinding::Warning,
                tr("%1 is in %2: its video won't reach the audience screen (show '%3').")
                    .arg(t->name(), mode, show->name()),
                { QStringLiteral("show:%1/track:%2").arg(show->id()).arg(t->id()) },
                mode.toUtf8(), QStringLiteral("function"), QVariantList() << show->id());
        }
    }
}

static void file07(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    // Only when this run knows the verdict: a Doc that never loaded the
    // audio plugins (a headless tool) says nothing about this computer.
    AudioPluginCache *cache = ctx.doc()->audioPluginCache();
    if (cache == nullptr || !cache->loadAttempted() || cache->decoderCount() > 0)
        return;
    QStringList targets;
    QVariantList ids;
    for (Function *f : ctx.doc()->functions())
    {
        if (qobject_cast<Audio *>(f))
        {
            targets << QStringLiteral("fn:%1").arg(f->id());
            ids << f->id();
        }
    }
    if (targets.isEmpty())
        return;
    out << ReviewContext::make(QStringLiteral("FILE-07"), ReviewFinding::Blocker,
        tr("Audio can't play: the audio library didn't load."),
        targets, QByteArray("nodecoder"), QStringLiteral("function"), ids.mid(0, 1));
}

/****************************************************************************
 * Naming (NAME)
 ****************************************************************************/

static bool namedCheck(ReviewContext &ctx, Function *f)
{
    if (f == nullptr || !f->isVisible() || ctx.doc()->showTree()->isGenerated(f->id()))
        return false;
    return f->type() == Function::SceneType || f->type() == Function::CollectionType;
}

static void name01(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    // SS-PP.II-Description (memory: show-naming-convention), learned per folder.
    static const QRegularExpression pattern(QStringLiteral("^\\d+-\\d+\\.\\d+-\\S"));
    QMap<QString, QList<Function *>> byFolder;
    for (Function *f : ctx.doc()->functions())
        if (namedCheck(ctx, f))
            byFolder[f->path(true)] << f;
    for (auto it = byFolder.constBegin(); it != byFolder.constEnd(); ++it)
    {
        QList<Function *> on, off;
        for (Function *f : it.value())
            (pattern.match(f->name()).hasMatch() ? on : off) << f;
        // Only where the folder has a pattern: two or more, and most of it.
        if (on.count() < 2 || on.count() <= off.count())
            continue;
        QStringList examples;
        for (int i = 0; i < on.count() && i < 2; ++i)
            examples << on.at(i)->name();
        for (Function *f : off)
            out << ReviewContext::make(QStringLiteral("NAME-01"), ReviewFinding::Note,
                tr("'%1' sits among %2…: name it the same way.")
                    .arg(f->name(), examples.join(QStringLiteral(", "))),
                { QStringLiteral("fn:%1").arg(f->id()) }, f->name().toUtf8(),
                QStringLiteral("function"), QVariantList() << f->id());
    }
}

static void name02(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    static const QRegularExpression defaults(
        QStringLiteral("^(New (Scene|Chaser|Sequence|Collection|EFX|RGB Matrix|Script|Audio|Video|Show))( \\d+)?$"
                       "|^Copy of |\\(Copy\\)$"));
    for (Function *f : ctx.doc()->functions())
    {
        if (f == nullptr || !f->isVisible() || ctx.doc()->showTree()->isGenerated(f->id())
            || !defaults.match(f->name()).hasMatch())
            continue;
        out << ReviewContext::make(QStringLiteral("NAME-02"), ReviewFinding::Note,
            tr("'%1' still has a default name: say what it is.").arg(f->name()),
            { QStringLiteral("fn:%1").arg(f->id()) }, f->name().toUtf8(),
            QStringLiteral("function"), QVariantList() << f->id());
    }
}


/****************************************************************************
 * More patch, fixture, effect and file checks
 ****************************************************************************/

static QString venueKey(const QString &venue)
{
    QString v = venue;
    v.replace(QLatin1Char(','), QLatin1Char(' ')).replace(QLatin1Char('/'), QLatin1Char(' '));
    return QStringLiteral("venue:") + v;
}

static void pat05(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    VenueCorrections *vc = ctx.doc()->programmer() != nullptr ? ctx.doc()->programmer()->venueCorrections() : nullptr;
    if (vc == nullptr)
        return;
    for (const QString &name : vc->venueNames())
    {
        const bool applied = vc->activeVenue() == name;
        for (const VenueRig::Clash &c : vc->clashes(name))
        {
            // The applied venue's not-ours is PAT-04's (it names the fixture).
            if (applied && c.kind == VenueRig::Clash::NotOursKind)
                continue;
            const bool slot = c.kind == VenueRig::Clash::Slot;
            out << ReviewContext::make(QStringLiteral("PAT-05"),
                slot ? ReviewFinding::Warning : ReviewFinding::Blocker,
                tr("At %1: %2").arg(name, c.text),
                { venueKey(name), QStringLiteral("clash:%1.%2.%3.%4").arg(int(c.kind)).arg(c.universe)
                                      .arg(c.address).arg(c.channels) },
                c.text.toUtf8(), QStringLiteral("venue"), QVariantList() << name);
        }
    }
}

static void fix02(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    // decided (can change): definition Errors only, as a warning. The editor's
    // Warnings (no size, no beam angle) stay in the fixture editor; light
    // output is FIX-07's.
    QMap<const QLCFixtureDef *, QList<quint32>> byDef;
    for (Fixture *fx : ctx.doc()->fixtures())
        if (fx != nullptr && fx->fixtureDef() != nullptr && !fx->definitionUnavailable())
            byDef[fx->fixtureDef()] << fx->id();
    for (auto it = byDef.constBegin(); it != byDef.constEnd(); ++it)
    {
        QStringList errors;
        for (const FixtureDefCheck::Issue &i : FixtureDefCheck::check(it.key()))
            if (i.level == FixtureDefCheck::Issue::Error)
                errors << i.message;
        if (errors.isEmpty())
            continue;
        const QString name = QStringLiteral("%1 %2").arg(it.key()->manufacturer(), it.key()->model()).trimmed();
        out << ReviewContext::make(QStringLiteral("FIX-02"), ReviewFinding::Warning,
            trn("The definition of '%1' has %n problem(s) (%2 fixture(s) use it): %3",
                errors.count()).arg(name, QString::number(it.value().count()), errors.first()),
            fixtureKeys(it.value()), errors.join(QLatin1Char('|')).toUtf8(),
            QStringLiteral("status:fixtures.output"), QVariantList() << it.key()->definitionSourceFile());
    }
}

static void fix08(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    VenueCorrections *vc = ctx.doc()->programmer() != nullptr ? ctx.doc()->programmer()->venueCorrections() : nullptr;
    if (vc == nullptr || vc->activeVenue().isEmpty())
        return;
    const QSet<quint32> &used = ctx.usedFixtures();
    for (quint32 fid : vc->deadLights())
    {
        if (!used.contains(fid) || ctx.doc()->fixture(fid) == nullptr)
            continue;
        out << ReviewContext::make(QStringLiteral("FIX-08"), ReviewFinding::Warning,
            tr("%1 is marked dead at %2, and the show still lights it.")
                .arg(ctx.fixtureName(fid), vc->activeVenue()),
            { QStringLiteral("fx:%1").arg(fid), venueKey(vc->activeVenue()) },
            QByteArray::number(fid), QStringLiteral("fixtures"), QVariantList() << fid);
    }
}

/** How many of group @a g's heads have no colour mixing (RGB or CMY). */
static int headsWithoutColour(Doc *doc, const FixtureGroup *g, int *total)
{
    int none = 0;
    *total = 0;
    for (const GroupHead &gh : g->headList())
    {
        Fixture *fx = doc->fixture(gh.fxi);
        if (fx == nullptr)
            continue;
        ++*total;
        if (fx->rgbChannels(gh.head).isEmpty() && fx->cmyChannels(gh.head).isEmpty())
            ++none;
    }
    return none;
}

static void fx02(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    for (Function *f : doc->functionsByType(Function::RGBMatrixType))
    {
        RGBMatrix *m = qobject_cast<RGBMatrix *>(f);
        const FixtureGroup *g = m != nullptr ? doc->fixtureGroup(m->fixtureGroup()) : nullptr;
        if (g == nullptr)
            continue;
        int total = 0;
        const int none = headsWithoutColour(doc, g, &total);
        if (none == 0)
            continue;
        out << ReviewContext::make(QStringLiteral("FX-02"), ReviewFinding::Warning,
            tr("Matrix '%1' on '%2': %3 of %4 heads have no colour mixing, so they get at most "
               "intensity.").arg(m->name(), g->name()).arg(none).arg(total),
            { QStringLiteral("fn:%1").arg(m->id()), QStringLiteral("grp:%1").arg(g->id()) },
            QByteArray::number(none) + '/' + QByteArray::number(total),
            QStringLiteral("function"), QVariantList() << m->id());
    }
}

static void fx03(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    Doc *doc = ctx.doc();
    for (Function *f : doc->functionsByType(Function::EFXType))
    {
        EFX *e = qobject_cast<EFX *>(f);
        if (e == nullptr)
            continue;
        QString why;
        if (e->width() == 0 && e->height() == 0)
            why = tr("has size 0; the lights just sit there");
        else if (e->duration() == 0)
            why = tr("has speed 0; it never gets going");
        if (why.isEmpty())
            continue;
        out << ReviewContext::make(QStringLiteral("FX-03"), ReviewFinding::Warning,
            tr("EFX '%1' %2.").arg(e->name(), why), { QStringLiteral("fn:%1").arg(e->id()) },
            why.toUtf8(), QStringLiteral("function"), QVariantList() << e->id());
    }
    for (Function *f : doc->functionsByType(Function::RGBMatrixType))
    {
        if (f->duration() != 0)
            continue;
        out << ReviewContext::make(QStringLiteral("FX-03"), ReviewFinding::Warning,
            tr("Matrix '%1' has speed 0; it never gets going.").arg(f->name()),
            { QStringLiteral("fn:%1").arg(f->id()) }, QByteArray("speed0"),
            QStringLiteral("function"), QVariantList() << f->id());
    }
}

static void file03(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    // decided (can change): what the show carries and could not use, or that
    // differs from this computer's, is listed; definitions only the show has
    // are normal for a .qlcc and stay information in the footer. The .qxw
    // "uses this computer's user folder" case isn't built.
    ShowEmbedding *e = ctx.doc()->showEmbedding();
    if (e == nullptr)
        return;
    for (const QString &p : e->problems())
    {
        // Nothing here to open: the copy is inside the show file.
        ReviewFinding f = ReviewContext::make(QStringLiteral("FILE-03"), ReviewFinding::Warning, p,
            { QStringLiteral("embedded:%1").arg(QString::fromLatin1(QCryptographicHash::hash(p.toUtf8(),
                  QCryptographicHash::Sha1).toHex().left(8))) }, p.toUtf8());
        f.howToFix = tr("Open the show on a computer that has it and save the show there: a new copy goes in.");
        out << f;
    }
    for (const ShowEmbedding::Item &it : e->differences())
    {
        // An older definition its fixtures use is FIX-03's.
        if (it.kind == ShowEmbedding::FixtureDefinition && e->newer(it) == ShowEmbedding::ComputerNewer
            && !e->definitionImpact(it.key()).fixtures.isEmpty())
            continue;
        out << ReviewContext::make(QStringLiteral("FILE-03"), ReviewFinding::Note,
            tr("%1: this computer's copy differs from the one the show carries; the show's is in use.")
                .arg(it.displayName()),
            { QStringLiteral("embedded:%1").arg(it.key()) }, it.sha256.toUtf8() + it.computerSha.toUtf8(),
            QStringLiteral("status:embedded.differ"), QVariantList() << it.key());
    }
}

static void teach01(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    const TeachingSettings *t = ctx.doc()->teachingSettings();
    if (t == nullptr || !t->enabled())
        return;
    out << ReviewContext::make(QStringLiteral("TEACH-01"), ReviewFinding::Note,
        t->allowOutput()
            ? tr("Teaching mode is on, and real output is let through. Turn it off in File ▸ Show "
                 "Settings before handing this show to a crew.")
            : tr("Teaching mode is on: real network output is held. Turn it off in File ▸ Show "
                 "Settings before handing this show to a crew."),
        { QStringLiteral("teaching") }, QByteArray(t->allowOutput() ? "out" : "held"),
        QStringLiteral("showsettings"));
}

/** Whether a ray from @a p along @a d enters the house -- downstage of
 *  @a edgeY and below @a limitZ -- before the floor, or @a range metres, stops it. */
static bool rayReachesHouse(const QVector3D &p, const QVector3D &d, double edgeY, double limitZ, double range)
{
    if (d.y() < 1e-4f)
        return false;
    const double t0 = qMax(0.0, (edgeY - p.y()) / d.y());
    if (t0 > range)
        return false;
    const double z0 = p.z() + d.z() * t0;
    if (z0 < 0.0)
        return false;
    if (z0 < limitZ)
        return true;
    // Still above eye height at the edge: it has to come down within range.
    return d.z() < 0.0f && (limitZ - p.z()) / d.z() <= range;
}

/** With house areas drawn: whether the ray from @a p along unit @a d passes
 *  over one of them below @a limitZ above its floor there -- the audience's
 *  eyes where the audience really is -- before it meets the ground, within
 *  @a range metres. Walked in 5 cm steps. */
static bool rayReachesHouseAreas(const MonitorProperties *mp, const QVector3D &p, const QVector3D &d,
                                 double limitZ, double range)
{
    const QList<HouseArea> &areas = mp->houseAreas();
    double stop = range;
    double t = 0.0;
    if (mp->groundRayHit(p, d, 1e-3, range, t))
        stop = t;
    for (double s = 0.05; s <= stop; s += 0.05)
    {
        const QVector3D q = p + d * float(s);
        const HouseArea *a = HouseGround::areaAt(areas, q.x(), q.y());
        if (a == nullptr)
            continue;
        const double floorZ = double(a->surfaceAt(q.x(), q.y()));
        if (double(q.z()) >= floorZ && double(q.z()) < floorZ + limitZ)
            return true;
    }
    return false;
}

/** A laser's power class as crew say it: 1, 2, 3R, 3B, 4 (FixtureRigProps::laserClass 1..5). */
static QString laserClassName(int c)
{
    static const char *const names[] = { "", "1", "2", "3R", "3B", "4" };
    return c >= 1 && c <= 5 ? QString::fromLatin1(names[c]) : QString();
}
/** Class 1, 2 and 3R are low power: a note, not a warning, where they reach people. */
static bool laserClassLow(int c) { return c >= 1 && c <= 3; }

static void pwr09(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    // decided (can change): with no house area drawn the house is
    // everything downstage of the stage's front edge (the deck front, or the
    // apron), and the audience's eyes are anything below 3 m there. With
    // house areas the house is those areas, and the eyes are anything
    // below 3 m above their floor (a rake's back rows are higher). A laser
    // or star projector that cannot aim itself (fixed on a mount) is asked
    // whether any ray of its beam or star field enters that space. Movers'
    // aim is by cue, and not read here. A beam is followed 30 m: past that
    // a wall or the back of the house has it.
    Doc *doc = ctx.doc();
    MonitorProperties *mp = doc->monitorProperties();
    if (mp == nullptr)
        return;
    static const double kEyeLimit = 3.0, kRange = 30.0;
    const double edge = mp->downstageEdgeY();
    for (Fixture *fx : doc->fixtures())
    {
        if (fx == nullptr || !fx->isPatched() || fx->fixtureMode() == nullptr || !mp->containsFixture(fx->id()))
            continue;
        const QLCPhysical &phy = fx->fixtureMode()->physical();
        const bool stars = phy.emission() == QLCPhysical::StarEmission;
        const bool laser = phy.emission() == QLCPhysical::LaserEmission
                           || (fx->fixtureDef() != nullptr && fx->fixtureDef()->type() == QLCFixtureDef::Laser);
        if ((!stars && !laser) || !RigHeads::isFixedUnit(fx))
            continue;
        QVector3D dir;
        if (!RigHeads::fixedThrow(doc, fx->id(), dir) || dir.isNull())
            continue;
        dir.normalize();
        const QVector3D apex = RigHeads::fixtureCentre(doc, fx->id());
        // The beam angle as the plot draws it: declared, else a star field
        // is 100 degrees across and a laser's fan 40.
        const double declared = qMax(phy.lensDegreesMin(), phy.lensDegreesMax());
        const double deg = stars ? ((declared > 0.0 && declared < 170.0) ? declared : 100.0)
                                 : (declared > 0.0 ? declared : 40.0);
        // A laser's window is H x V; a star field is a cone.
        double hDeg = deg, vDeg = deg;
        if (!stars)
            LightRays::laserWindow(phy, hDeg, vDeg);
        const LightMask mask = mp->fixtureRigProps(fx->id()).mask();
        const QVector<QVector3D> rays = stars ? LightRays::cone(dir, qDegreesToRadians(qMin(deg, 160.0) / 2.0), mask)
                                              : LightRays::window(dir, hDeg, vDeg, mask);
        // The axis and rings across the cone, not only its rim: the rays
        // that matter are often between the axis and the edge.
        bool reaches = false;
        const bool house = !mp->houseAreas().isEmpty();
        for (const QVector3D &r : rays)
            if ((reaches = house ? rayReachesHouseAreas(mp, apex, r, kEyeLimit, kRange)
                                 : rayReachesHouse(apex, r, edge, kEyeLimit, kRange)))
                break;
        if (!reaches)
            continue;
        const int lclass = laser ? mp->fixtureRigProps(fx->id()).laserClass : 0;
        const bool low = laser && laserClassLow(lclass);
        const QString eye = MonitorProperties::formatStageDistance(float(kEyeLimit));
        QString text;
        if (house)
            text = stars ? tr("%1's star field can reach the audience: it spreads over the house floor "
                              "lower than %2 above it (eye height).").arg(fx->name(), eye)
                         : tr("%1's beam can reach the audience: it crosses the house floor "
                              "lower than %2 above it (eye height).").arg(fx->name(), eye);
        else
            text = stars ? tr("%1's star field can reach the audience: it spreads over the space past the "
                              "stage edge below %2 (eye height).").arg(fx->name(), eye)
                         : tr("%1's beam can reach the audience: it enters the space past the stage edge "
                              "below %2 (eye height).").arg(fx->name(), eye);
        if (low)
            text += tr(" It is class %1, low power: check the scan and the audience distance, and tape it "
                       "off if it needs to.").arg(laserClassName(lclass));
        else if (laser && lclass > 0)
            text += tr(" It is class %1.").arg(laserClassName(lclass));
        out << ReviewContext::make(QStringLiteral("PWR-09"),
            low ? ReviewFinding::Note : ReviewFinding::Warning, text,
            { QStringLiteral("fx:%1").arg(fx->id()) },
            QByteArray::number(qRound(apex.x() * 100)) + ',' + QByteArray::number(qRound(apex.y() * 100)) + ','
                + QByteArray::number(qRound(apex.z() * 100)) + ',' + QByteArray::number(qRound(dir.x() * 100)) + ','
                + QByteArray::number(qRound(dir.y() * 100)) + ',' + QByteArray::number(qRound(dir.z() * 100)) + ','
                + QByteArray::number(qRound(deg)) + ',' + QByteArray::number(qRound(edge * 100)),
            QStringLiteral("plot"), QVariantList() << fx->id());
    }
}

static void pwr10(ReviewContext &ctx, QList<ReviewFinding> &out)
{
    // decided (can change): a laser's power sits on a few spots when its
    // scan window is a pencil (static: under 1 degree either way) or tight
    // (the window covers under 100 square degrees, 10 x 10). Only lasers the
    // show uses are read, and the definition's window: patterns are the
    // laser's own and not described in the show. A Warning when the fixed
    // laser's window also reaches the house or a no-light zone that keeps
    // lasers out; otherwise a Note.
    static const double kStaticDeg = 1.0, kTightSquareDeg = 100.0, kEyeLimit = 3.0, kRange = 30.0;
    Doc *doc = ctx.doc();
    MonitorProperties *mp = doc->monitorProperties();
    const QSet<quint32> &used = ctx.usedFixtures();
    for (Fixture *fx : doc->fixtures())
    {
        if (fx == nullptr || !fx->isPatched() || fx->fixtureMode() == nullptr || !used.contains(fx->id()))
            continue;
        const QLCPhysical &phy = fx->fixtureMode()->physical();
        const bool laser = phy.emission() == QLCPhysical::LaserEmission
                           || (fx->fixtureDef() != nullptr && fx->fixtureDef()->type() == QLCFixtureDef::Laser);
        if (!laser)
            continue;
        double h, v;
        LightRays::laserWindow(phy, h, v);
        const bool isStatic = qMin(h, v) < kStaticDeg;
        if (!isStatic && h * v >= kTightSquareDeg)
            continue;
        bool reaches = false;
        QVector3D dir;
        if (mp != nullptr && mp->containsFixture(fx->id()) && RigHeads::isFixedUnit(fx)
            && RigHeads::fixedThrow(doc, fx->id(), dir) && !dir.isNull())
        {
            dir.normalize();
            const QVector3D apex = RigHeads::fixtureCentre(doc, fx->id());
            const QVector<QVector3D> rays = LightRays::window(dir, h, v, mp->fixtureRigProps(fx->id()).mask());
            const double edge = mp->downstageEdgeY();
            const bool house = !mp->houseAreas().isEmpty();
            for (const QVector3D &r : rays)
                if ((reaches = house ? rayReachesHouseAreas(mp, apex, r, kEyeLimit, kRange)
                                     : rayReachesHouse(apex, r, edge, kEyeLimit, kRange)))
                    break;
            for (const NoLightZone &z : mp->noLightZones())
            {
                if (reaches || !z.applies(true, 0.0))
                    continue;
                if (!house)
                    reaches = z.hitByRays(apex, rays, kRange);
                else
                    // Down into a pit: stopped by the house floor, not the deck.
                    for (const QVector3D &r : rays)
                    {
                        double t = kRange;
                        mp->groundRayHit(apex, r, 1e-6, kRange, t);
                        if ((reaches = z.hitByRay(apex, r, t, nullptr, false)))
                            break;
                    }
            }
        }
        const QString size = tr("%1 by %2 degrees").arg(qRound(h)).arg(qRound(v));
        const int lclass = mp != nullptr ? mp->fixtureRigProps(fx->id()).laserClass : 0;
        const bool low = laserClassLow(lclass);
        out << ReviewContext::make(QStringLiteral("PWR-10"),
            (reaches && !low) ? ReviewFinding::Warning : ReviewFinding::Note,
            (isStatic ? tr("%1 is a static pencil (%2): all its power stays on one spot.")
                      : tr("%1 has a tight scan window (%2): its power is packed into a few spots."))
                .arg(fx->name(), size)
                + (reaches ? tr(" Its window also reaches the audience or a no-light zone.") : QString())
                + (reaches && low ? tr(" It is class %1, low power.").arg(laserClassName(lclass)) : QString()),
            { QStringLiteral("fx:%1").arg(fx->id()) },
            QByteArray::number(qRound(h * 10)) + ',' + QByteArray::number(qRound(v * 10)) + (reaches ? ",r" : "") + ',' + QByteArray::number(lclass),
            QStringLiteral("plot"), QVariantList() << fx->id());
    }
}

/****************************************************************************
 * The list
 ****************************************************************************/

QList<ShowReview::Check> ShowReviewChecks::showChecks()
{
    typedef ShowReview S;
    return {
        { QStringLiteral("PAT-01"), tr("Two fixtures on the same channels"), S::Patch,
          tr("Two fixtures that share DMX channels fight: each one's values move the other. One of "
             "them is on the wrong address. Re-patch it somewhere free."), pat01 },
        { QStringLiteral("PAT-02"), tr("Past the end of the universe"), S::Patch,
          tr("A fixture whose channels run past 512 loses the ones over the end. Only an import or "
             "a hand-edited file can do this. Move it down, or to another universe."), pat02 },
        { QStringLiteral("PAT-03"), tr("Unpatched fixtures"), S::Patch,
          tr("A fixture with no address sends nothing. Unused, that's fine (it waits in the "
             "inventory); lit by cues, the stage will be missing it."), pat03 },
        { QStringLiteral("PAT-04"), tr("On channels the venue keeps"), S::Patch,
          tr("The venue marks some channels as not ours: its own house circuits. A fixture there "
             "drives the venue's lights. Re-patch it."), pat04 },
        { QStringLiteral("PAT-06"), tr("A universe with fixtures and no output"), S::Patch,
          tr("Fixtures on a universe with no output go nowhere. Give each universe an output in "
             "Connections; a show with none at all only previews."), pat06 },
        { QStringLiteral("FIX-01"), tr("Missing definition"), S::Fixtures,
          tr("A fixture whose definition isn't on this computer stands in as a plain dimmer: its "
             "colours, gobos and moves can't be programmed or played. Install the definition, or "
             "save the show as .qlcc where it is so the show carries it."), fix01 },
        { QStringLiteral("FIX-03"), tr("Older definition than this computer's"), S::Fixtures,
          tr("A show keeps the definitions it was made with, so a corrected one never reaches it by "
             "itself. Until it is updated a level can strobe, or a speed run backwards. Updating is "
             "your choice: it lists the channels and cues it changes first, and can be undone."), fix03 },
        { QStringLiteral("FIX-30"), tr("Missing channel modifier"), S::Fixtures,
          tr("A channel modifier shapes or limits what a channel sends. One this computer has no "
             "file of, and the show no copy of, does nothing: the channel's values go out as they "
             "are. Save the show as .qlcc where the modifier is, so the show carries it."), fix30 },
        { QStringLiteral("FIX-05"), tr("Not on the plot"), S::Fixtures,
          tr("Focus, aiming and the Rig Overview need to know where a light hangs. A fixture in a "
             "focus call that isn't on the plot can't be aimed."), fix05 },
        { QStringLiteral("FIX-07"), tr("No light output data"), S::Fixtures,
          tr("A definition with no lumens or power makes the plot and the power check guess. Set "
             "them on the definition's Physical tab."), fix07 },
        { QStringLiteral("FIX-14"), tr("Duplicate fixture names"), S::Fixtures,
          tr("Where a fixture is picked by name, two with one name can't be told apart. Number "
             "them."), fix14 },
        { QStringLiteral("FIX-15"), tr("A light buried in the stage"), S::Fixtures,
          tr("A light whose body is inside a deck, riser or step is sunk into the set: it can't be "
             "seen, and its beam starts inside it. Sit it on the top, or move it clear."), fix15 },
        { QStringLiteral("FIX-17"), tr("Gobo slots with no picture"), S::Fixtures,
          tr("A definition that names its gobo slots but draws no pictures shows a stand-in "
             "pattern in the rig view. Fit real pictures in Gobo Wheels (Fixtures menu), once per "
             "definition."), fix17 },
        { QStringLiteral("FIX-16"), tr("On the floor, its row on a deck"), S::Fixtures,
          tr("A light on the floor beside a deck whose row-mates (the same fixture type in its group, "
             "its name series or its line) stand on it is probably one left behind. Sit it on the "
             "deck, or accept the warning if the floor is deliberate."), fix16 },
        { QStringLiteral("FIX-19"), tr("Loaded gobo missing from a light"), S::Fixtures,
          tr("A Gobo look named after glass you loaded in some lights (Gobo Wheels) finds it in "
             "whichever slot each light carries it. A light in the look that has no glass of that "
             "name ignores it. Load the glass in that light too, or take it out of the look."), fix19 },
        { QStringLiteral("FIX-20"), tr("Behaves as set by hand"), S::Fixtures,
          tr("What a fixture behaves as (Light, Machinery, One-shot, Switch, Hazard) decides whether "
             "an edit or a preview may move it and what a stop does to it. One set by hand to "
             "something other than its definition suggests is listed so whoever runs the show "
             "knows. Check it is meant, then accept it."), fix20 },
        { QStringLiteral("FIX-21"), tr("A hazard set to behave as less"), S::Fixtures,
          tr("A fixture's definition decides whether it is a hazard: its Hazard tab, or a laser class of 3R "
             "or above (or none given). Fixture Properties can only make a unit more hazardous, so a unit set "
             "to Light stays a hazard. Set Behaves as back to Auto; if the definition is wrong, edit it, or a "
             "copy of it, in the Fixture Editor."), fix21 },
        { QStringLiteral("FIX-26"), tr("A laser that may still fire while it is held off"), S::Fixtures,
          tr("The app holds a laser off at the values its definition says are off, or at 0 where it doesn't "
             "say. This one names no off value at 0, and nobody has confirmed its Hazard tab, so it may still "
             "fire while it is held. Look at the real unit with everything at 0, on its key switch until you "
             "have, then mark each channel in the Fixture Editor's Hazard tab."), fix26 },
        { QStringLiteral("FIX-27"), tr("A hazard whose channels aren't marked"), S::Fixtures,
          tr("A definition's Hazard tab says which channels can make it fire, and at which values. Until a "
             "person confirms a channel there it counts as dangerous at every value, so it stays locked. "
             "Open the definition in the Fixture Editor and confirm each channel against the manual."), fix27 },
        { QStringLiteral("FIX-28"), tr("A hazard with no known off value"), S::Fixtures,
          tr("A stop sends each hazard channel the value its definition says is off. Where none is known it "
             "sends 0, and some lasers are not dark at 0. Check the manual or the unit and set it in the "
             "Fixture Editor's Hazard tab; until then the unit's own key switch or emergency stop is the "
             "sure way off."), fix28 },
        { QStringLiteral("FIX-22"), tr("Hazard cues with no spotter's control"), S::Fixtures,
          tr("A hazard fires only as the spotter lets it: a Burst (flame, CO2, confetti) while their "
             "Hazard hold is held down, a Running one (fog, haze, a laser) once their Hazard arm has "
             "armed it. With neither set on this computer, every cue that sets one skips it. Set them in "
             "Control ▸ Control Surfaces… ▸ Hazards."), fix22 },
        { QStringLiteral("FIX-29"), tr("Hazard types from an older show"), S::Fixtures,
          tr("Show Settings had a list of hazard types; a fixture's definition says it now. A show saved with "
             "that list keeps every protection it gave. Fix moves one type's row onto its fixtures: its kind, "
             "Burst limit, laser safety officer, clearance and notes. Nothing gets less protected."), fix29 },
        { QStringLiteral("FIX-23"), tr("Hazards and switches"), S::Fixtures,
          tr("Every hazard (Burst or Running) and every switch, said by its definition, set by hand, or guessed "
             "from its type and name: a stop and a run treat them differently from a light. Check each is what "
             "it is, then accept it; one that changes (a rename can) is listed again. A guess is best said in "
             "the definition: the Fixture Editor's Hazard tab."),
          [](ReviewContext &ctx, QList<ReviewFinding> &out) { fix23(ctx, out); fix23RunsBursts(ctx, out); } },
        { QStringLiteral("FIX-24"), tr("An effect on a hazard"), S::Fixtures,
          tr("A hazard takes only its cue's own level: an EFX, an RGB matrix, an effect look or a chase "
             "inside the cue never drives it (a Running hazard follows the cue's fade, a Burst snaps). "
             "Set its level in the cue itself."), fix24 },
        { QStringLiteral("FIX-25"), tr("A Burst hazard that stays up past its cue"), S::Fixtures,
          tr("A Burst (flame, CO2, confetti) usually ends in the cue that fires it. One whose level tracks "
             "on into the next cue stays out there too: the spotter has to keep holding through it, and "
             "its Burst limit counts the whole span. Set it to Out in the next cue, or accept it if it is "
             "meant."), fix25 },
        { QStringLiteral("FIX-31"), tr("Moved by hand, but nobody is called"), S::Fixtures,
          tr("A curtain or other machinery moved by a person is called by its cue. With no crew station "
             "chosen, only the Run tab says so. Choose who moves it in Fixture Properties ▸ Moved by, "
             "or accept it if the board operator calls it by voice."), fix31 },
        { QStringLiteral("FIX-18"), tr("No beam angle or pan/tilt range"), S::Fixtures,
          tr("A definition that says 0 for its lens or its pan/tilt range gives the rig view nothing to "
             "draw and the aim solver nothing to turn. They assume a default by fixture type (a moving "
             "head: 15\u00B0, 540\u00B0\u00D7270\u00B0) so it still shows and aims. Set the real figures "
             "on the definition's Physical tab."), fix18 },
        { QStringLiteral("FX-07"), tr("Effect that won't load"), S::Effects,
          tr("An effect with no script chosen, or whose script isn't on this computer, does "
             "nothing on stage."), fx07 },
        { QStringLiteral("PWR-01"), tr("A circuit over its breaker"), S::Power,
          tr("A cue that draws more than a circuit's breaker trips it mid-show; over 80 % of it "
             "(the continuous-load rule) is too close. Move fixtures to another circuit, or "
             "lower the look."), pwr01 },
        { QStringLiteral("PWR-03"), tr("Lights on no circuit"), S::Power,
          tr("Once the power is set up, a fixture on no circuit isn't counted, so the breaker "
             "check misses its draw."), pwr03 },
        { QStringLiteral("PWR-05"), tr("Flashing faster than 3 a second"), S::Power,
          tr("Light flashing more than 3 times a second can trigger photosensitive epilepsy "
             "(the guidance broadcasters and WCAG use). Many venues require a posted warning. "
             "Slow it, or accept it with the note that the warning is posted."), pwr05 },
        { QStringLiteral("PWR-06"), tr("Lights that ignore Blackout"), S::Power,
          tr("Blackout and the Grand Master are safety controls. A stage light that ignores them "
             "surprises the operator; that rule is for work and house lights."), pwr06 },
        { QStringLiteral("PAT-05"), tr("Venue clashes"), S::Patch,
          tr("Going live at a venue, its house rig, the channels it keeps and the tour's slots "
             "must fit with your patch. Each clash is checked for every venue, applied or not."), pat05 },
        { QStringLiteral("FIX-02"), tr("Definition problems"), S::Fixtures,
          tr("A fixture definition with errors (a head on a missing channel, capabilities that "
             "overlap, no model) plays wrong or loses parts of itself. Fix it in the fixture "
             "editor."), fix02 },
        { QStringLiteral("FIX-08"), tr("Dead lights still used"), S::Fixtures,
          tr("A light marked dead at the applied venue won't light, but a cue or hit still "
             "counts on it."), fix08 },
        { QStringLiteral("FX-02"), tr("RGB matrix on non-RGB lights"), S::Effects,
          tr("A matrix paints colour. Lights with no RGB or CMY mixing get intensity at most, or "
             "nothing."), fx02 },
        { QStringLiteral("FX-03"), tr("Effects that don't move"), S::Effects,
          tr("An EFX with no size, or an effect with no speed, holds the lights where they "
             "started."), fx03 },
        { QStringLiteral("PWR-09"), tr("Laser or star field into the audience"), S::Power,
          tr("A laser's beam or a star projector's field that can reach the audience, or eye "
             "height past the stage edge, is a safety problem and often a venue rule. Aim it up "
             "or away, or accept it with the note naming who approved it (the ILDA/FDA variance, "
             "the venue's laser safety officer)."), pwr09 },
        { QStringLiteral("PWR-10"), tr("Laser pattern too tight or static"), S::Power,
          tr("A laser whose scan window is a pencil or a few degrees across puts all its power "
             "on a few spots, which is what makes a beam dangerous to look at. A wide, moving "
             "pattern spreads it. Check the pattern with the laser safety officer, or accept it "
             "with the note naming who approved it."), pwr10 },
        { QStringLiteral("FILE-03"), tr("Definitions not carried with the show"), S::Files,
          tr("A .qlcc carries the definitions, scripts and channel modifiers it uses. A copy that couldn't be read, "
             "or that differs from this computer's, is worth a look before the show moves."),
          file03 },
        { QStringLiteral("TEACH-01"), tr("Teaching mode is on"), S::Teaching,
          tr("A show in Teaching mode holds real network output and warns when run for real. "
             "Before handing a show to a crew, turn it off. Accept it for a class copy."),
          teach01 },
        { QStringLiteral("FILE-01"), tr("Media outside the show folder"), S::Files,
          tr("A sound or video file outside the show's folder works on this computer only. "
             "Collect for Transfer copies it in beside the show."), file01 },
        { QStringLiteral("FILE-02"), tr("Missing media"), S::Files,
          tr("A sound or video the show plays that isn't there: the cue plays nothing."), file02 },
        { QStringLiteral("FILE-07"), tr("Audio can't play"), S::Files,
          tr("The app's audio library didn't load, so no sound in the show can play: not WAV, "
             "not MP3. Reinstall the app; if it persists, report it."), file07 },
        { QStringLiteral("FILE-08"), tr("Video kept off the audience screen"), S::Files,
          tr("A video track in Build or Train plays its picture only in the Timeline tab's Viewer, "
             "for building and rehearsing. In the show nothing reaches the audience screen. Set the "
             "track to Operate before the show, or accept it if the video is only for you."), file08 },
        { QStringLiteral("NAME-01"), tr("Names off the folder's pattern"), S::Naming,
          tr("When a folder's scenes are named SS-PP.II-Description, one that isn't is hard to "
             "find and sorts in the wrong place."), name01 },
        { QStringLiteral("NAME-02"), tr("Default and copy names"), S::Naming,
          tr("'New Scene 4' and 'Copy of …' tell the next person nothing. Say what it is."), name02 },
    };
}
