/*
  Q Light Controller Plus
  collection.cpp

  Copyright (c) Heikki Junnila
                Massimo Callegari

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

#include <QString>
#include <QDebug>
#include <QFile>
#include <QList>
#include <QMutexLocker>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "mastertimer.h"
#include "collection.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "qlcpalette.h"
#include "scene.h"
#include "blocking.h"
#include "universe.h"
#include "function.h"
#include "doc.h"

/*****************************************************************************
 * Initialization
 *****************************************************************************/

Collection::Collection(Doc* doc)
    : Function(doc, Function::CollectionType)
{
    setName(tr("New Collection"));

    // Listen to member Function removals
    connect(doc, SIGNAL(functionRemoved(quint32)),
            this, SLOT(slotFunctionRemoved(quint32)));
}

Collection::~Collection()
{
}

QIcon Collection::getIcon() const
{
    return QIcon(":/collection.png");
}

quint32 Collection::totalDuration()
{
    quint32 totalDuration = 0;

    // the members of a Collection run in parallel,
    // so the Collection lasts as long as the longest one
    foreach (QVariant fid, functions())
    {
        Function* function = doc()->function(fid.toUInt());
        if (function == nullptr)
            continue;
        totalDuration = qMax(totalDuration, function->totalDuration());
    }

    return totalDuration;
}

/*****************************************************************************
 * Copying
 *****************************************************************************/

Function* Collection::createCopy(Doc* doc, bool addToDoc)
{
    Q_ASSERT(doc != NULL);

    Function* copy = new Collection(doc);
    if (copy->copyFrom(this) == false)
    {
        delete copy;
        copy = NULL;
    }
    if (addToDoc == true && doc->addFunction(copy) == false)
    {
        delete copy;
        copy = NULL;
    }

    return copy;
}

bool Collection::copyFrom(const Function* function)
{
    const Collection* coll = qobject_cast<const Collection*> (function);
    if (coll == NULL)
        return false;

    m_functions.clear();
    m_functions = coll->m_functions;

    return Function::copyFrom(function);
}

/*****************************************************************************
 * Contents
 *****************************************************************************/

bool Collection::addFunction(quint32 fid, int insertIndex)
{
    if (fid != this->id() && m_functions.contains(fid) == false)
    {
        {
            QMutexLocker locker(&m_functionListMutex);
            if (insertIndex < 0 || insertIndex > m_functions.size())
                m_functions.append(fid);
            else
                m_functions.insert(insertIndex, fid);
        }

        emit changed(this->id());
        emit functionsChanged();
        return true;
    }
    else
    {
        return false;
    }
}

bool Collection::removeFunction(quint32 fid)
{
    int num = 0;
    {
        QMutexLocker locker(&m_functionListMutex);
        num = m_functions.removeAll(fid);
    }

    if (num > 0)
    {
        emit changed(this->id());
        emit functionsChanged();
        return true;
    }
    else
    {
        return false;
    }
}

QList<quint32> Collection::functions() const
{
    QMutexLocker locker(&m_functionListMutex);
    return m_functions;
}

void Collection::slotFunctionRemoved(quint32 fid)
{
    {
        // Drop it from the running set too, otherwise postRun()/write() would
        // later look it up (now NULL, as Doc has removed it) and dereference it.
        QMutexLocker locker(&m_functionListMutex);
        m_runningChildren.remove(fid);
    }
    removeFunction(fid);
}

/*****************************************************************************
 * Load & Save
 *****************************************************************************/

bool Collection::saveXML(QXmlStreamWriter *doc) const
{
    int i = 0;

    Q_ASSERT(doc != NULL);

    /* Function tag */
    doc->writeStartElement(KXMLQLCFunction);

    /* Common attributes */
    saveXMLCommon(doc);

    /* Steps */
    QListIterator <quint32> it(m_functions);
    while (it.hasNext() == true)
    {
        /* Step tag */
        doc->writeStartElement(KXMLQLCFunctionStep);

        /* Step number */
        doc->writeAttribute(KXMLQLCFunctionNumber, QString::number(i++));

        /* Step Function ID */
        doc->writeCharacters(QString::number(it.next()));
        doc->writeEndElement();
    }

    /* End the <Function> tag */
    doc->writeEndElement();

    return true;
}

bool Collection::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCFunction)
    {
        qWarning() << Q_FUNC_INFO << "Function node not found";
        return false;
    }

    if (root.attributes().value(KXMLQLCFunctionType).toString() != typeToString(Function::CollectionType))
    {
        qWarning() << Q_FUNC_INFO << root.attributes().value(KXMLQLCFunctionType).toString()
                   << "is not a collection";
        return false;
    }

    /* Load collection contents */
    while (root.readNextStartElement())
    {
        if (root.name() == KXMLQLCFunctionStep)
            addFunction(root.readElementText().toUInt());
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown collection tag:" << root.name();
            root.skipCurrentElement();
        }
    }

    return true;
}

void Collection::postLoad()
{
    Doc* doc = qobject_cast <Doc*> (parent());
    Q_ASSERT(doc != NULL);

    /* Check that all member functions exist (nonexistent functions can
       be present only when a corrupted file has been loaded) */
    QMutableListIterator<quint32> it(m_functions);
    while (it.hasNext() == true)
    {
        /* Remove any nonexistent member functions */
        Function* function = doc->function(it.next());

        if (function == NULL || function->contains(id())) // forbid self-containment
            it.remove();
    }
}

bool Collection::contains(quint32 functionId) const
{
    Doc* doc = qobject_cast <Doc*> (parent());
    Q_ASSERT(doc != NULL);

    // Walk a copy taken under the lock (see components()); not holding it
    // while looking inside the members.
    foreach (quint32 fid, components())
    {
        Function* function = doc->function(fid);
        // contains() can be called during init, function may be NULL
        if (function == NULL)
            continue;

        if (function->id() == functionId)
            return true;
        if (function->contains(functionId))
            return true;
    }

    return false;
}

QList<quint32> Collection::components() const
{
    // A copy under the lock: the cue-list runner reads it on the DMX thread
    // (the hand-over) while the Show Tree may be re-baking the members.
    QMutexLocker locker(&m_functionListMutex);
    return m_functions;
}

/*****************************************************************************
 * Running
 *****************************************************************************/

FunctionParent Collection::functionParent() const
{
    return FunctionParent(FunctionParent::Function, id());
}

bool Collection::hasNoIntensity() const
{
    const QList<quint32> members = functions();
    bool looks = false;
    for (quint32 fid : members)
    {
        const Function *f = doc()->function(fid);
        const Scene *s = qobject_cast<const Scene *>(f);
        if (s == nullptr)
        {
            if (f != nullptr)
                return false;       // a matrix, a chaser: its own levels
            continue;
        }
        if (!s->values().isEmpty())
            return false;
        const QList<quint32> palettes = s->palettes();
        for (quint32 pid : palettes)
            if (const QLCPalette *p = doc()->palette(pid))
            {
                if (p->type() == QLCPalette::Dimmer || p->type() == QLCPalette::Effect)
                    return false;
                looks = looks || p->type() == QLCPalette::Color;
            }
    }
    return looks;
}

void Collection::preRun(MasterTimer *timer)
{
    Doc *doc = this->doc();
    Q_ASSERT(doc != NULL);
    /* A cue with its blocking, and its follow spots' subjects: before its
       members start, so they build their aim at the new marks on their first
       frame; what stays up from the cue before re-aims over this cue's fade
       in. */
    Blocking::startCue(doc, this, overrideFadeInSpeed() == defaultSpeed() || overrideFadeInSpeed() == infiniteSpeed()
                                  ? 0 : overrideFadeInSpeed());
    const bool noIntensity = m_flashPlays && hasNoIntensity();
    {
        QMutexLocker locker(&m_functionListMutex);
        m_runningChildren.clear();
        m_overrideIdByMember.clear();
        foreach (quint32 fid, m_functions)
        {
            Function *function = doc->function(fid);
            if (function == NULL) // may be NULL if deleted while running
            {
                // Push a placeholder so m_intensityOverrideIds stays INDEX-PARALLEL
                // with m_functions: adjustAttribute() below indexes it by the
                // m_functions position, so skipping an entry here would shift every
                // later override onto the wrong function and run .at(i) off the end
                // of the list.
                m_intensityOverrideIds << Function::invalidAttributeId();
                continue;
            }

            m_intensityOverrideIds << function->requestAttributeOverride(Function::Intensity, getAttributeValue(Function::Intensity));
            m_overrideIdByMember.insert(function->id(), m_intensityOverrideIds.last());

            // Append the IDs of all functions started by this collection
            // to a set so that we can track which of them are still controlled
            // by this collection which are not.
            m_runningChildren << function->id();

            // Listen to the children's stopped signals so that this Collection
            // can give up its rights to stop the function later.
            connect(function, SIGNAL(stopped(quint32)),
                    this, SLOT(slotChildStopped(quint32)));

            // Listen to the children's stopped signals so that this collection
            // can give up its rights to stop the function later.
            connect(function, SIGNAL(running(quint32)),
                    this, SLOT(slotChildStarted(quint32)));

            //function->adjustAttribute(getAttributeValue(Function::Intensity), Function::Intensity);
            // Propagate this collection's fader priority to each member (the Show
            // timeline lowers a collection to Background so the VC overrides it).
            // An override hit raises them over the show (unless what
            // started it chose a priority).
            function->setFadePriority(m_hitOverride && fadePriority() == Universe::Auto
                                      ? int(Universe::HitOverride) : fadePriority());
            if (Scene *scene = noIntensity ? qobject_cast<Scene *>(function) : nullptr)
                scene->setColourOnly(true, QSet<quint32>(m_functions.constBegin(), m_functions.constEnd()));
            function->setInheritedSpeedMaster(effectiveSpeedMaster());
            // The curve of the fades it is started with: its cue's.
            function->setInheritedFadeShape(inheritedFadeShape() != 0 ? inheritedFadeShape() : hitFadeShape());
            // A Show Tree hit's own fades, unless what started it gave some.
            uint fadeIn = overrideFadeInSpeed(), fadeOut = overrideFadeOutSpeed();
            if (fadeIn == defaultSpeed() && m_hitFadeIn != 0)
                fadeIn = m_hitFadeIn;
            if (fadeOut == defaultSpeed() && m_hitFadeOut != 0)
                fadeOut = m_hitFadeOut;
            function->start(timer, functionParent(), 0, fadeIn, fadeOut, overrideDuration());
        }
        m_tick = 1;
    }
    Function::preRun(timer);
}

void Collection::setPause(bool enable)
{
    Doc *doc = this->doc();
    Q_ASSERT(doc != NULL);
    QMutexLocker locker(&m_functionListMutex);
    const QSet<quint32> running = m_runningChildren;
    locker.unlock();
    for (quint32 fid : running)
    {
        Function *function = doc->function(fid);
        if (function == NULL) // may be NULL if deleted while running
            continue;
        function->setPause(enable);
    }
    Function::setPause(enable);
}

void Collection::write(MasterTimer *timer, QList<Universe *> universes)
{
    Q_UNUSED(timer);
    Q_UNUSED(universes);

    if (isPaused())
        return;

    // During first tick, children may be stopped & started.
    if (m_tick == 1)
        m_tick = 2;
    else if (m_tick == 2)
    {
        m_tick = 0;
        Doc *doc = this->doc();
        Q_ASSERT(doc != NULL);

        QMutexLocker locker(&m_functionListMutex);
        foreach (quint32 fid, m_runningChildren)
        {
            Function *function = doc->function(fid);
            if (function == NULL) // may be NULL if deleted while running
            continue;

            // First tick may correspond to this collection starting the function
            // Now that first tick is over, stop listening to running signal
            disconnect(function, SIGNAL(running(quint32)),
                    this, SLOT(slotChildStarted(quint32)));
        }
    }

    incrementElapsed();

    {
        QMutexLocker locker(&m_functionListMutex);
        if (m_runningChildren.size() > 0)
            return;
    }

    stop(functionParent());
}

void Collection::postRun(MasterTimer* timer, QList<Universe *> universes)
{
    Doc* doc = qobject_cast <Doc*> (parent());
    Q_ASSERT(doc != NULL);

    {
        QMutexLocker locker(&m_functionListMutex);
        /** Stop the member functions only if they have been started by this
            collection. */
        QSetIterator <quint32> it(m_runningChildren);
        while (it.hasNext() == true)
        {
            Function* function = doc->function(it.next());
            if (function == NULL) // may be NULL if deleted while running
            continue;
            function->stop(functionParent());
        }

        m_runningChildren.clear();

        for (int i = 0; i < m_functions.count(); i++)
        {
            Function* function = doc->function(m_functions.at(i));
            if (function == NULL) // may be NULL if deleted while running
            continue;

            /* A member another parent still runs (a Scene the next cue
               shares, docs/design/SHOW_TREE_DESIGN.md §4) keeps running: give back this
               collection's intensity override, or it would scale the
               member for as long as it runs on. */
            const int overrideId = m_overrideIdByMember.value(function->id(), Function::invalidAttributeId());
            if (overrideId != Function::invalidAttributeId() && function->stopped() == false)
                function->releaseAttributeOverride(overrideId);

            disconnect(function, SIGNAL(stopped(quint32)),
                    this, SLOT(slotChildStopped(quint32)));
            if (m_tick == 2)
            {
                disconnect(function, SIGNAL(running(quint32)),
                        this, SLOT(slotChildStarted(quint32)));
            }
        }

        m_intensityOverrideIds.clear();
        m_overrideIdByMember.clear();
    }

    Function::postRun(timer, universes);
}

void Collection::slotChildStopped(quint32 fid)
{
    QMutexLocker locker(&m_functionListMutex);
    m_runningChildren.remove(fid);
}

void Collection::slotChildStarted(quint32 fid)
{
    QMutexLocker locker(&m_functionListMutex);
    m_runningChildren << fid;
}

int Collection::adjustAttribute(qreal fraction, int attributeId)
{
    int attrIndex = Function::adjustAttribute(fraction, attributeId);

    if (isRunning() && attrIndex == Intensity)
    {
        Doc* document = doc();
        Q_ASSERT(document != NULL);

        QMutexLocker locker(&m_functionListMutex);

        for (int i = 0; i < m_functions.count(); i++)
        {
            Function* function = document->function(m_functions.at(i));
            if (function == NULL) // may be NULL if deleted while running
            continue;
            // m_intensityOverrideIds is filled in preRun() and is index-parallel
            // with m_functions, but the collection's contents can change between
            // the two, so bounds-check rather than trusting the sizes to match.
            if (i >= m_intensityOverrideIds.count())
                break;
            const int overrideId = m_intensityOverrideIds.at(i);
            if (overrideId == Function::invalidAttributeId())
                continue;  // no override was acquired for this child
            function->adjustAttribute(getAttributeValue(Function::Intensity), overrideId);
        }
    }

    return attrIndex;
}

void Collection::setBlendMode(Universe::BlendMode mode)
{
    if (mode == blendMode())
        return;

    qDebug() << "Collection" << name() << "blend mode set to" << Universe::blendModeToString(mode);

    if (isRunning())
    {
        for (int i = 0; i < m_functions.count(); i++)
        {
            Function* function = doc()->function(m_functions.at(i));
            if (function == NULL) // may be NULL if deleted while running
            continue;
            function->setBlendMode(mode);
        }
    }

    Function::setBlendMode(mode);
}

/*****************************************************************************
 * Flash (a Show Tree hit)
 *****************************************************************************/

void Collection::flash(MasterTimer *timer, bool shouldOverride, bool forceLTP)
{
    if (m_flashPlays && flashing() == false && timer != NULL && isRunning() == false)
    {
        // Held, it plays; already on (toggled), it stays as it is.
        start(timer, FunctionParent::master());
        m_flashStarted = true;
    }
    Function::flash(timer, shouldOverride, forceLTP);
}

void Collection::unFlash(MasterTimer *timer)
{
    if (m_flashStarted && flashing())
    {
        m_flashStarted = false;
        // A hit plays out (its Hold) and ends by itself; a hazard's stops now.
        ShowTreeController *st = doc() != nullptr ? doc()->showTree() : nullptr;
        if (st == nullptr || !st->hitPlaysOut(id()))
            stop(FunctionParent::master());
    }
    Function::unFlash(timer);
}
