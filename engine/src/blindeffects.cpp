/*
  Q Light Controller Plus
  blindeffects.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#include "blindeffects.h"

#include "collection.h"
#include "doc.h"
#include "effectinstance.h"
#include "effectscriptrunner.h"
#include "fixture.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "scene.h"
#include "showtreecontroller.h"

BlindEffects::BlindEffects(Doc *doc)
    : m_doc(doc)
    , m_stage(doc)
{
    m_stage.leaveStage();
}

BlindEffects::~BlindEffects()
{
    clear();
}

void BlindEffects::clear()
{
    qDeleteAll(m_instances);
    m_instances.clear();
    m_signature.clear();
    m_clockMs = 0;
    m_stage.leaveStage();
}

void BlindEffects::setCue(quint32 cueId)
{
    QList<quint32> scenes;
    ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    const ShowTree::Cue *c = st != nullptr ? st->cue(cueId) : nullptr;
    if (c != nullptr)
    {
        // A hit's over those of the cue under it, as it plays.
        if (const ShowTree::Cue *under = st->cue(st->cueUnderHit(cueId)))
            if (const Collection *coll = qobject_cast<const Collection *>(m_doc->function(under->collection)))
                scenes = coll->functions();
        for (quint32 fid : st->cueFunctions(cueId))
            if (!scenes.contains(fid))
                scenes << fid;
    }
    setScenes(scenes);
}

QString BlindEffects::signatureOf(const QList<quint32> &sceneIds) const
{
    QString sig;
    for (quint32 sid : sceneIds)
    {
        Scene *scene = qobject_cast<Scene *>(m_doc->function(sid));
        if (scene == nullptr)
            continue;
        for (quint32 pid : scene->palettes())
        {
            QLCPalette *pal = m_doc->palette(pid);
            if (pal == nullptr || pal->type() != QLCPalette::Effect)
                continue;
            sig += QStringLiteral("%1:%2:%3|").arg(sid).arg(pid).arg(pal->scriptPath());
        }
    }
    return sig;
}

void BlindEffects::setScenes(const QList<quint32> &sceneIds)
{
    const QString sig = m_doc != nullptr ? signatureOf(sceneIds) : QString();
    if (sig == m_signature)
    {
        // The same effects: an edit to their settings shows at once.
        for (EffectInstance *inst : m_instances)
            inst->reloadParamsFromPalette();
        return;
    }
    clear();
    m_signature = sig;
    if (sig.isEmpty())
        return;

    // As EffectScriptRunner::createInstancesForScene() makes them: one
    // instance an effect look, playing every scene of the cue that has it.
    QHash<quint32, EffectInstance *> byPalette;
    for (quint32 sid : sceneIds)
    {
        Scene *scene = qobject_cast<Scene *>(m_doc->function(sid));
        if (scene == nullptr)
            continue;
        for (quint32 pid : scene->palettes())
        {
            QLCPalette *pal = m_doc->palette(pid);
            if (pal == nullptr || pal->type() != QLCPalette::Effect)
                continue;
            if (EffectInstance *existing = byPalette.value(pid))
            {
                existing->addScene(sid);
                continue;
            }
            EffectInstance *inst = new EffectInstance(m_doc, sid, pid);
            if (!inst->isValid())
            {
                delete inst;
                continue;
            }
            inst->setOffStageClock(0);
            inst->setStageBeams(&m_stage);
            byPalette.insert(pid, inst);
            m_instances.append(inst);
        }
    }
    advance(0);
}

void BlindEffects::advance(qint64 ms)
{
    m_clockMs += qMax<qint64>(0, ms);
    m_stage.begin(m_clockMs);
    for (EffectInstance *inst : m_instances)
    {
        inst->setOffStageClock(m_clockMs);
        inst->runTick();
    }
}

QHash<quint32, QByteArray> BlindEffects::apply(QHash<quint32, QByteArray> levels) const
{
    if (m_instances.isEmpty())
        return levels;
    QList<EffectInstance::DmxWrite> writes;
    for (EffectInstance *inst : m_instances)
        writes += inst->dmxWrites();
    QVector<SharedDimmer> shared;
    const QList<EffectInstance::DmxWrite> composed = EffectScriptRunner::composeWrites(writes, m_doc, &shared);
    // A ring on some pixels of a bar with one dimmer, over what is there now.
    QList<std::pair<quint32, std::pair<int, uchar> > > bars;
    for (const SharedDimmer &bar : std::as_const(shared))
    {
        const QByteArray under = levels.value(bar.fixture);
        bar.lay([&under](int c) { return c < under.size() ? uchar(under.at(c)) : uchar(0); },
                [&bars, &bar](int c, uchar value) { bars << std::make_pair(bar.fixture, std::make_pair(c, value)); });
    }
    for (const EffectInstance::DmxWrite &w : composed)
    {
        Fixture *fx = m_doc->fixture(w.fixtureId);
        if (fx == nullptr || w.channel >= fx->channels())
            continue;
        QByteArray &bytes = levels[w.fixtureId];
        if (bytes.size() != int(fx->channels()))
            bytes = QByteArray(int(fx->channels()), 0);
        // As the effect's Override fader lays it on the scene: an
        // intensity the higher, unless the effect owns the channel.
        const QLCChannel *ch = fx->channel(w.channel);
        const bool htp = !w.replace && ch != nullptr && ch->group() == QLCChannel::Intensity;
        const uchar now = uchar(bytes.at(int(w.channel)));
        // Part way over what is under it (a ring over a wash), as the fader mixes it.
        if (w.depth < 1.0f)
        {
            const float from = now * (w.scale >= 0.0f ? w.scale : 1.0f);
            bytes[int(w.channel)] = char(uchar(qBound(0, qRound(from + (w.value - from) * w.depth), 255)));
            continue;
        }
        bytes[int(w.channel)] = char(htp ? qMax(now, w.value) : w.value);
    }
    for (const auto &value : std::as_const(bars))
    {
        QByteArray &bytes = levels[value.first];
        if (value.second.first < bytes.size())
            bytes[value.second.first] = char(value.second.second);
    }
    if (wantsBeams())
        m_stage.setValues(levels);
    return levels;
}

bool BlindEffects::wantsBeams() const
{
    for (const EffectInstance *inst : m_instances)
        if (inst->wantsBeams())
            return true;
    return false;
}
