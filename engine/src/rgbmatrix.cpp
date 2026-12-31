/*
  Q Light Controller Plus
  rgbmatrix.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <QDebug>
#include <cmath>
#include <QDir>

#include "rgbscriptscache.h"
#include "qlcfixturehead.h"
#include "fixturegroup.h"
#include "genericfader.h"
#include "fadechannel.h"
#include "rgbmatrix.h"
#include "rgbimage.h"
#include "doc.h"

/* The next step's map, computed on the scripts' thread (RGBMatrix::askNextMap()) */
struct RGBMatrix::NextMap
{
    MapKey key;
    RGBMap map;
    std::atomic<bool> ready { false };
    std::atomic<bool> cancelled { false };
};

bool RGBMatrix::MapKey::isFor(const QSize &sz, uint colour, int index, int gen) const
{
    return size == sz && rgb == colour && step == index && generation == gen;
}

/* QLC_MAPS_AHEAD=0: every map at its step, as before (for an A/B) */
static std::atomic<bool> s_mapsAhead { qgetenv("QLC_MAPS_AHEAD") != "0" };
static std::atomic<quint64> s_mapsLate { 0 };

void RGBMatrix::setMapsAhead(bool on)
{
    s_mapsAhead.store(on, std::memory_order_relaxed);
}

bool RGBMatrix::mapsAhead()
{
    return s_mapsAhead.load(std::memory_order_relaxed);
}

quint64 RGBMatrix::mapsLate()
{
    return s_mapsLate.load(std::memory_order_relaxed);
}

#define KXMLQLCRGBMatrixStartColor      QStringLiteral("MonoColor")
#define KXMLQLCRGBMatrixEndColor        QStringLiteral("EndColor")
#define KXMLQLCRGBMatrixColor           QStringLiteral("Color")
#define KXMLQLCRGBMatrixColorIndex      QStringLiteral("Index")

#define KXMLQLCRGBMatrixFixtureGroup    QStringLiteral("FixtureGroup")
#define KXMLQLCRGBMatrixDimmerControl   QStringLiteral("DimmerControl")
#define KXMLQLCRGBMatrixPersistent      QStringLiteral("Persistent")

#define KXMLQLCRGBMatrixProperty        QStringLiteral("Property")
#define KXMLQLCRGBMatrixPropertyName    QStringLiteral("Name")
#define KXMLQLCRGBMatrixPropertyValue   QStringLiteral("Value")

#define KXMLQLCRGBMatrixControlMode         QStringLiteral("ControlMode")
#define KXMLQLCRGBMatrixControlModeRgb      QStringLiteral("RGB")
#define KXMLQLCRGBMatrixControlModeAmber    QStringLiteral("Amber")
#define KXMLQLCRGBMatrixControlModeWhite    QStringLiteral("White")
#define KXMLQLCRGBMatrixControlModeUV       QStringLiteral("UV")
#define KXMLQLCRGBMatrixControlModeDimmer   QStringLiteral("Dimmer")
#define KXMLQLCRGBMatrixControlModeShutter  QStringLiteral("Shutter")

/****************************************************************************
 * Initialization
 ****************************************************************************/

RGBMatrix::RGBMatrix(Doc *doc)
    : Function(doc, Function::RGBMatrixType)
    , m_dimmerControl(false)
    , m_fixtureGroupID(FixtureGroup::invalidId())
    , m_group(NULL)
    , m_requestEngineCreation(true)
    , m_runAlgorithm(NULL)
    , m_algorithm(NULL)
    , m_stepHandler(new RGBMatrixStep())
    , m_stepsCount(0)
    , m_stepBeatDuration(0)
    , m_controlMode(RGBMatrix::ControlModeRgb)
{
    setName(tr("New RGB Matrix"));
    setDuration(500);

    m_rgbColors.fill(QColor(), RGBAlgorithmColorDisplayCount);
    setColor(0, Qt::red);

    setAlgorithm(RGBAlgorithm::algorithm(doc, "Stripes"));

    // A direction edited while it runs is taken on the next tick (only on a
    // change: write() reads one flag).
    m_directionSeen = direction();
    connect(this, &Function::changed, this, [this]() {
        if (direction() != m_directionSeen)
        {
            m_directionSeen = direction();
            m_directionEdited = true;
        }
    });

    /* Its group deleted: let go of before the group is, or the next frame,
       preview or list of its lights reads what is gone. The number is kept,
       and with it the group once an undo puts it back. */
    connect(doc, &Doc::fixtureGroupRemoved, this, [this](quint32 id) {
        QMutexLocker algoLocker(&m_algorithmMutex);
        if (id == m_fixtureGroupID)
            m_group = NULL;
    });
    connect(doc, &Doc::fixtureGroupAdded, this, [this](quint32 id) {
        QMutexLocker algoLocker(&m_algorithmMutex);
        if (id == m_fixtureGroupID)
            m_group = this->doc()->fixtureGroup(id);
    });
}

RGBMatrix::~RGBMatrix()
{
    //if (m_runAlgorithm != NULL)
    //    delete m_runAlgorithm;
    {
        QMutexLocker algorithmLocker(&m_algorithmMutex);
        dropNextMap(true);
    }
    delete m_algorithm;
    delete m_stepHandler;
}

QIcon RGBMatrix::getIcon() const
{
    return QIcon(":/rgbmatrix.png");
}

void RGBMatrix::setTotalDuration(quint32 msec)
{
    QMutexLocker algorithmLocker(&m_algorithmMutex);

    if (m_algorithm == NULL)
        return;

    FixtureGroup *grp = doc()->fixtureGroup(fixtureGroup());
    if (grp == NULL)
        return;

    // an algorithm might have no steps (e.g. an image not loaded yet)
    // or fail to report them (-1)
    int steps = m_algorithm->rgbMapStepCount(grp->size());
    setDuration(msec / uint(qMax(1, steps)));
}

quint32 RGBMatrix::totalDuration()
{
    QMutexLocker algorithmLocker(&m_algorithmMutex);

    if (m_algorithm == NULL)
        return 0;

    FixtureGroup *grp = doc()->fixtureGroup(fixtureGroup());
    if (grp == NULL)
        return 0;

    //qDebug () << "Algorithm steps:" << m_algorithm->rgbMapStepCount(grp->size());
    return qMax(0, m_algorithm->rgbMapStepCount(grp->size())) * duration();
}

void RGBMatrix::setDimmerControl(bool dimmerControl)
{
    m_dimmerControl = dimmerControl;
}

bool RGBMatrix::dimmerControl() const
{
    return m_dimmerControl;
}

/****************************************************************************
 * Copying
 ****************************************************************************/

Function* RGBMatrix::createCopy(Doc* doc, bool addToDoc)
{
    Q_ASSERT(doc != NULL);

    Function *copy = new RGBMatrix(doc);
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

bool RGBMatrix::copyFrom(const Function* function)
{
    const RGBMatrix *mtx = qobject_cast<const RGBMatrix*> (function);
    if (mtx == NULL)
        return false;

    setDimmerControl(mtx->dimmerControl());
    setFixtureGroup(mtx->fixtureGroup());
    // The FLAG copies; the resume point does not. A copy is a different matrix,
    // so it is a different effect and starts from the top.
    setPersistent(mtx->persistent());

    m_rgbColors.clear();
    foreach (QColor col, mtx->getColors())
        m_rgbColors.append(col);

    if (mtx->algorithm() != NULL)
        setAlgorithm(mtx->algorithm()->clone());
    else
        setAlgorithm(NULL);
    // An algorithm this computer can't load travels with the copy unchanged
    m_unknownAlgorithmXML = mtx->m_unknownAlgorithmXML;

    setControlMode(mtx->controlMode());

    return Function::copyFrom(function);
}

/****************************************************************************
 * Fixtures
 ****************************************************************************/

quint32 RGBMatrix::fixtureGroup() const
{
    return m_fixtureGroupID;
}

void RGBMatrix::setFixtureGroup(quint32 id)
{
    m_fixtureGroupID = id;
    {
        QMutexLocker algoLocker(&m_algorithmMutex);
        m_group = doc()->fixtureGroup(m_fixtureGroupID);
    }
    m_stepsCount = algorithmStepsCount();
}

QList<quint32> RGBMatrix::components() const
{
    if (m_group != NULL)
        return m_group->fixtureList();

    return QList<quint32>();
}

/****************************************************************************
 * Algorithm
 ****************************************************************************/

void RGBMatrix::setPersistent(bool persist)
{
    if (m_persistent == persist)
        return;
    m_persistent = persist;
    // Turning it off must not leave a stale resume point behind, or turning it
    // back on later would jump to wherever the script happened to be long ago.
    if (!persist)
        m_persistedStepIndex = -1;
    emit changed(id());
}

void RGBMatrix::setAlgorithm(RGBAlgorithm *algo)
{
    {
        QMutexLocker algorithmLocker(&m_algorithmMutex);
        dropNextMap(true);
        m_mapGeneration++;
        // A running matrix must not go on with the one deleted here
        if (m_runAlgorithm == m_algorithm)
        {
            m_runAlgorithm = NULL;
            m_requestEngineCreation = true;
        }
        delete m_algorithm;
        m_algorithm = algo;
        m_unknownAlgorithmXML.clear();

        // A different algorithm is a different effect: its step space and its
        // internal state are unrelated to the old one, so the resume point is
        // meaningless now.
        m_persistedStepIndex = -1;

        m_requestEngineCreation = true;

        /** If there's been a change of Script algorithm "on the fly",
         *  then re-apply the properties currently set in this RGBMatrix */
        if (m_algorithm != NULL && m_algorithm->type() == RGBAlgorithm::Script)
        {
            RGBScript *script = static_cast<RGBScript*> (m_algorithm);
            QMapIterator<QString, QString> it(m_properties);
            while (it.hasNext())
            {
                it.next();
                if (script->setProperty(it.key(), it.value()) == false)
                {
                    /** If the new algorithm doesn't expose a property,
                     *  then remove it from the cached list, otherwise
                     *  it would be carried around forever (and saved on XML) */
                    m_properties.take(it.key());
                }
            }

            // As many as the script says, held to what a matrix can have
            const QVector<uint> colors = script->rgbMapGetColors();
            const int count = int(qMin<qsizetype>(colors.count(), kMaxColors));
            if (count > m_rgbColors.count())
                m_rgbColors.resize(count);
            for (int i = 0; i < count; i++)
                m_rgbColors.replace(i, QColor::fromRgb(colors.at(i)));
        }
    }
    m_stepsCount = algorithmStepsCount();

    emit changed(id());
}

RGBAlgorithm *RGBMatrix::algorithm() const
{
    return m_algorithm;
}

QRecursiveMutex& RGBMatrix::algorithmMutex()
{
    return m_algorithmMutex;
}


int RGBMatrix::stepsCount() const
{
    return m_stepsCount;
}

int RGBMatrix::algorithmStepsCount()
{
    QMutexLocker algorithmLocker(&m_algorithmMutex);

    if (m_algorithm == NULL)
        return 0;

    FixtureGroup *grp = doc()->fixtureGroup(fixtureGroup());
    if (grp != NULL)
        return m_algorithm->rgbMapStepCount(grp->size());

    return 0;
}

void RGBMatrix::previewMap(int step, RGBMatrixStep *handler)
{
    QMutexLocker algorithmLocker(&m_algorithmMutex);
    if (m_algorithm == NULL || handler == NULL)
        return;

    if (m_group == NULL)
        m_group = doc()->fixtureGroup(fixtureGroup());

    if (m_group != NULL)
    {
        setMapColors(m_algorithm);
        m_algorithm->rgbMap(m_group->size(), handler->stepColor().rgb(), step, handler->m_map);
    }
}

/****************************************************************************
 * Color
 ****************************************************************************/

void RGBMatrix::setColor(int i, QColor c)
{
    if (i < 0 || i >= kMaxColors)
        return;

    {
        QMutexLocker algorithmLocker(&m_algorithmMutex);
        // Under the lock: the timer reads the first two as it steps
        if (i >= m_rgbColors.count())
            m_rgbColors.resize(i + 1);
        m_rgbColors.replace(i, c);
        if (m_algorithm != NULL)
        {
            m_algorithm->setColors(m_rgbColors);
            updateColorDelta();
        }
        setMapColors(m_algorithm);
        // After the script has the colours: a map asked for from here has them
        m_mapGeneration++;
    }
    emit changed(id());
}

QColor RGBMatrix::getColor(int i) const
{
    if (i < 0 || i >= m_rgbColors.count())
        return QColor();

    return m_rgbColors.at(i);
}

QVector<QColor> RGBMatrix::getColors() const
{
    return m_rgbColors;
}

void RGBMatrix::updateColorDelta()
{
    if (m_rgbColors.count() > 1)
        m_stepHandler->calculateColorDelta(m_rgbColors[0], m_rgbColors[1], m_algorithm);
}

void RGBMatrix::setMapColors(RGBAlgorithm *algorithm)
{
    QMutexLocker algorithmLocker(&m_algorithmMutex);
    if (algorithm == NULL)
        return;

    if (algorithm->apiVersion() < 3)
        return;

    if (m_group == NULL)
        m_group = doc()->fixtureGroup(fixtureGroup());

    QVector<unsigned int> rawColors;
    const int acceptColors = algorithm->acceptColors();
    rawColors.reserve(acceptColors);
    for (int i = 0; i < acceptColors; i++)
    {
        if (m_rgbColors.count() > i)
        {
            QColor col = m_rgbColors.at(i);
            rawColors.append(col.isValid() ? col.rgb() : 0);
        }
        else
        {
            rawColors.append(0);
        }
    }

    algorithm->rgbMapSetColors(rawColors);
}

/************************************************************************
 * Properties
 ************************************************************************/

void RGBMatrix::setProperty(QString propName, QString value)
{
    QMutexLocker algoLocker(&m_algorithmMutex);
    m_properties[propName] = value;
    if (m_algorithm != NULL && m_algorithm->type() == RGBAlgorithm::Script)
    {
        RGBScript *script = static_cast<RGBScript*> (m_algorithm);
        script->setProperty(propName, value);
        m_mapGeneration++;      // after: a map asked for from here has it

        QVector<uint> colors = script->rgbMapGetColors();
        for (int i = 0; i < colors.count(); i++)
            setColor(i, QColor::fromRgb(colors.at(i)));
    }
    m_stepsCount = algorithmStepsCount();
}

QString RGBMatrix::property(QString propName)
{
    QMutexLocker algoLocker(&m_algorithmMutex);

    /** If the property is cached, then return it right away */
    QMap<QString, QString>::iterator it = m_properties.find(propName);
    if (it != m_properties.end())
        return it.value();

    /** Otherwise, let's retrieve it from the Script */
    if (m_algorithm != NULL && m_algorithm->type() == RGBAlgorithm::Script)
    {
        RGBScript *script = static_cast<RGBScript*> (m_algorithm);
        return script->property(propName);
    }

    return QString();
}

/****************************************************************************
 * Load & Save
 ****************************************************************************/

QString RGBMatrix::unknownAlgorithmXML() const
{
    return m_unknownAlgorithmXML;
}

namespace
{
/* Copy the element @a root is on, with everything inside it, into a string,
   leaving @a root on its end element (as readElementText() does). */
QString copyElement(QXmlStreamReader &root)
{
    QString xml;
    QXmlStreamWriter w(&xml);
    int depth = 0;
    for (;;)
    {
        if (root.isStartElement())
            depth++;
        else if (root.isEndElement())
            depth--;
        /* Token by token, names and attributes only: writeCurrentToken()
           carries the reader's namespace along. A show saved by us declares
           one on <Workspace>, so every copy came out as <n1:Algorithm
           xmlns:n1=...>, which saved back as nothing at all -- the effect
           vanished on the second save. */
        if (root.isStartElement())
        {
            w.writeStartElement(root.name().toString());
            foreach (const QXmlStreamAttribute &attr, root.attributes())
                w.writeAttribute(attr.name().toString(), attr.value().toString());
        }
        else if (root.isEndElement())
            w.writeEndElement();
        else if (root.isCharacters())
            w.writeCharacters(root.text().toString());
        if (depth <= 0 || root.atEnd() || root.hasError())
            break;
        root.readNext();
    }
    return xml;
}
}

bool RGBMatrix::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCFunction)
    {
        qWarning() << Q_FUNC_INFO << "Function node not found";
        return false;
    }

    if (root.attributes().value(KXMLQLCFunctionType).toString() != typeToString(Function::RGBMatrixType))
    {
        qWarning() << Q_FUNC_INFO << "Function is not an RGB matrix";
        return false;
    }

    /* Load matrix contents */
    while (root.readNextStartElement())
    {
        if (root.name() == KXMLQLCFunctionSpeed)
        {
            loadXMLSpeed(root);
        }
        else if (root.name() == KXMLQLCFunctionTempoType)
        {
            loadXMLTempoType(root);
        }
        else if (root.name() == KXMLQLCRGBAlgorithm)
        {
            /* Keep the element: when its algorithm can't be loaded here (a
               script that isn't installed on this computer), it is saved
               back exactly as it came, rather than lost on the first save
               and reopened as the default. */
            const QString xml = copyElement(root);
            QXmlStreamReader algoXML(xml);
            algoXML.readNextStartElement();
            const QString type = algoXML.attributes().value(KXMLQLCRGBAlgorithmType).toString();
            RGBAlgorithm *algo = RGBAlgorithm::loader(doc(), algoXML);
            setAlgorithm(algo);
            if (algo == NULL)
            {
                QXmlStreamReader nameXML(xml);
                nameXML.readNextStartElement();
                const QString what = (type == KXMLQLCRGBScript)
                        ? nameXML.readElementText(QXmlStreamReader::SkipChildElements).trimmed()
                        : type;
                m_unknownAlgorithmXML = xml;
                qWarning() << Q_FUNC_INFO << "RGB matrix" << name()
                           << "uses an algorithm that can't be loaded:" << type << what;
                if (doc() != NULL)
                    doc()->appendToErrorLog(
                        tr("RGB matrix <b>%1</b> uses the effect <b>%2</b>, which isn't installed "
                           "on this computer. It won't run here; saving keeps it as it was.")
                            .arg(name().toHtmlEscaped(), what.toHtmlEscaped()));
            }
        }
        else if (root.name() == KXMLQLCRGBMatrixFixtureGroup)
        {
            setFixtureGroup(root.readElementText().toUInt());
        }
        else if (root.name() == KXMLQLCFunctionDirection)
        {
            loadXMLDirection(root);
        }
        else if (root.name() == KXMLQLCFunctionRunOrder)
        {
            loadXMLRunOrder(root);
        }
        // Legacy support
        else if (root.name() == KXMLQLCRGBMatrixStartColor)
        {
            setColor(0, QColor::fromRgb(QRgb(root.readElementText().toUInt())));
        }
        else if (root.name() == KXMLQLCRGBMatrixEndColor)
        {
            setColor(1, QColor::fromRgb(QRgb(root.readElementText().toUInt())));
        }
        else if (root.name() == KXMLQLCRGBMatrixColor)
        {
            int colorIdx = root.attributes().value(KXMLQLCRGBMatrixColorIndex).toInt();
            setColor(colorIdx, QColor::fromRgb(QRgb(root.readElementText().toUInt())));
        }
        else if (root.name() == KXMLQLCRGBMatrixControlMode)
        {
            setControlMode(stringToControlMode(root.readElementText()));
        }
        else if (root.name() == KXMLQLCRGBMatrixProperty)
        {
            QString name = root.attributes().value(KXMLQLCRGBMatrixPropertyName).toString();
            QString value = root.attributes().value(KXMLQLCRGBMatrixPropertyValue).toString();
            setProperty(name, value);
            root.skipCurrentElement();
        }
        else if (root.name() == KXMLQLCRGBMatrixDimmerControl)
        {
            setDimmerControl(root.readElementText().toInt());
        }
        else if (root.name() == KXMLQLCRGBMatrixPersistent)
        {
            setPersistent(root.readElementText().toInt() != 0);
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown RGB matrix tag:" << root.name();
            root.skipCurrentElement();
        }
    }

    return true;
}

bool RGBMatrix::saveXML(QXmlStreamWriter *doc) const
{
    Q_ASSERT(doc != NULL);

    /* Function tag */
    doc->writeStartElement(KXMLQLCFunction);

    /* Common attributes */
    saveXMLCommon(doc);

    /* Tempo type */
    saveXMLTempoType(doc);

    /* Speeds */
    saveXMLSpeed(doc);

    /* Direction */
    saveXMLDirection(doc);

    /* Run order */
    saveXMLRunOrder(doc);

    /* Algorithm */
    if (m_algorithm != NULL)
    {
        m_algorithm->saveXML(doc);
    }
    else if (m_unknownAlgorithmXML.isEmpty() == false)
    {
        /* One this computer can't load: write it back as it came */
        QXmlStreamReader algoXML(m_unknownAlgorithmXML);
        while (algoXML.readNext() != QXmlStreamReader::Invalid && algoXML.atEnd() == false)
        {
            if (algoXML.isStartDocument() || algoXML.isEndDocument())
                continue;
            doc->writeCurrentToken(algoXML);
        }
    }

    /* LEGACY - Dimmer Control */
    if (dimmerControl())
        doc->writeTextElement(KXMLQLCRGBMatrixDimmerControl, QString::number(dimmerControl()));

    /* Keep the script running across stop/start (see RGBMatrix::persistent()) */
    if (persistent())
        doc->writeTextElement(KXMLQLCRGBMatrixPersistent, QStringLiteral("1"));

    /* Colors */
    for (int i = 0; i < m_rgbColors.count(); i++)
    {
        if (m_rgbColors.at(i).isValid() == false)
            continue;

        doc->writeStartElement(KXMLQLCRGBMatrixColor);
        doc->writeAttribute(KXMLQLCRGBMatrixColorIndex, QString::number(i));
        doc->writeCharacters(QString::number(m_rgbColors.at(i).rgb()));
        doc->writeEndElement();
    }

    /* Control Mode */
    doc->writeTextElement(KXMLQLCRGBMatrixControlMode, RGBMatrix::controlModeToString(m_controlMode));

    /* Fixture Group */
    doc->writeTextElement(KXMLQLCRGBMatrixFixtureGroup, QString::number(fixtureGroup()));

    /* Properties */
    QMapIterator<QString, QString> it(m_properties);
    while (it.hasNext())
    {
        it.next();
        doc->writeStartElement(KXMLQLCRGBMatrixProperty);
        doc->writeAttribute(KXMLQLCRGBMatrixPropertyName, it.key());
        doc->writeAttribute(KXMLQLCRGBMatrixPropertyValue, it.value());
        doc->writeEndElement();
    }

    /* End the <Function> tag */
    doc->writeEndElement();

    return true;
}

/****************************************************************************
 * Running
 ****************************************************************************/

void RGBMatrix::tap()
{
    if (stopped() == false)
    {
        FixtureGroup *grp = doc()->fixtureGroup(fixtureGroup());
        // Filter out taps that are too close to each other
        if (grp != NULL && uint(m_roundTime.elapsed()) >= (duration() / 4))
        {
            roundCheck();
            resetElapsed();
        }
    }
}

void RGBMatrix::checkEngineCreation()
{
    m_runAlgorithm = m_algorithm;
    m_requestEngineCreation = false;
}

void RGBMatrix::preRun(MasterTimer *timer)
{
    {
        QMutexLocker algorithmLocker(&m_algorithmMutex);

        m_group = doc()->fixtureGroup(m_fixtureGroupID);
        if (m_group == NULL)
        {
            // No fixture group to control
            stop(FunctionParent::master());
            return;
        }

        if (m_algorithm != NULL)
        {
            checkEngineCreation();

            // Copy direction from parent class direction
            m_directionEdited = false;
            m_stepHandler->initializeDirection(direction(), m_rgbColors[0], m_rgbColors[1], m_stepsCount, m_runAlgorithm);

            // Persistent matrix: initializeDirection() has just reset the step
            // index to the top, which is exactly what we do NOT want — put the
            // resume point back. The script object itself is not recreated
            // (m_runAlgorithm == m_algorithm), so whatever state the script keeps
            // internally is still there; restoring the step is what makes the
            // effect pick up mid-flight rather than restart.
            if (m_persistent && m_persistedStepIndex >= 0 &&
                m_persistedStepIndex < m_stepsCount)
            {
                m_stepHandler->setCurrentStepIndex(m_persistedStepIndex);
            }

            if (m_runAlgorithm->type() == RGBAlgorithm::Script)
            {
                RGBScript *script = static_cast<RGBScript*> (m_runAlgorithm);
                /* From the running timer: queued to the scripts' thread, not
                   waited for -- the first map, asked for after, is made with
                   them (one thread, in order) */
                std::shared_ptr<std::atomic<int>> jobs = m_mapJobs;
                const QMap<QString, QString> props = m_properties;
                bool queued = false;
                if (aheadHere() && !props.isEmpty())
                {
                    jobs->fetch_add(1, std::memory_order_acq_rel);
                    queued = RGBScript::runOnScriptThread([script, props, jobs]() {
                        for (auto it = props.cbegin(); it != props.cend(); ++it)
                            script->setProperty(it.key(), it.value());
                        jobs->fetch_sub(1, std::memory_order_acq_rel);
                    });
                    if (!queued)
                        jobs->fetch_sub(1, std::memory_order_acq_rel);
                }
                if (!queued)
                {
                    QMapIterator<QString, QString> it(m_properties);
                    while (it.hasNext())
                    {
                        it.next();
                        script->setProperty(it.key(), it.value());
                    }
                }
            }
            else if (m_runAlgorithm->type() == RGBAlgorithm::Image)
            {
                RGBImage *image = static_cast<RGBImage*> (m_runAlgorithm);
                if (image->animatedSource())
                    image->rewindAnimation();
            }
        }
    }

    m_roundTime.restart();

    Function::preRun(timer);
}

void RGBMatrix::write(MasterTimer *timer, QList<Universe *> universes)
{
    Q_UNUSED(timer);

    {
        QMutexLocker algorithmLocker(&m_algorithmMutex);
        if (m_group == NULL)
        {
            // No fixture group to control
            stop(FunctionParent::master());
            return;
        }

        // No time to do anything.
        if (duration() == 0)
            return;

        if (m_algorithm != NULL && m_requestEngineCreation)
            checkEngineCreation();

        if (m_directionEdited.load(std::memory_order_relaxed) && m_directionEdited.exchange(false)
            && runOrder() != PingPong)
            m_stepHandler->setDirection(direction());

        // Invalid/nonexistent script
        if (m_runAlgorithm == NULL || m_runAlgorithm->apiVersion() == 0)
            return;

        if (isPaused() == false)
        {
            const QSize size = m_group->size();
            // Get a new map every time elapsed is reset to zero
            if (elapsed() < MasterTimer::tick())
            {
                if (tempoType() == Beats)
                    m_stepBeatDuration = beatsToTime(duration(), timer->beatTimeDuration());

                //qDebug() << "RGBMatrix step" << m_stepHandler->currentStepIndex() << ", color:" << QString::number(m_stepHandler->stepColor().rgb(), 16);
                const uint rgb = m_stepHandler->stepColor().rgb();
                const int step = m_stepHandler->currentStepIndex();
                bool haveMap = false;
                const bool first = m_stepHandler->m_map.isEmpty();
                m_waitingForMap = false;
                if (takeReadyMap())
                {
                    haveMap = true;
                    // A map for an older step (a script slower than its
                    // steps) still goes out: the newest one there is
                    if (!m_shownMapFor.isFor(size, rgb, step, m_mapGeneration.load()))
                        s_mapsLate.fetch_add(1, std::memory_order_relaxed);
                }
                else if (aheadHere())
                {
                    /* Not ready (late, or a run's first step): the last map
                       stays out -- the first: nothing yet -- until one is;
                       the tick never waits for the script */
                    if (m_nextMap.isNull() && !askMap(size, rgb, step))
                    {
                        // no scripts' thread: made here, as ever
                    }
                    else if (first && firstMapInTime() && takeReadyMap())
                    {
                        // A run's first map, made in the little it is waited for
                        haveMap = true;
                    }
                    else
                    {
                        if (!first)
                            s_mapsLate.fetch_add(1, std::memory_order_relaxed);
                        m_waitingForMap = true;
                    }
                }
                if (!haveMap && !m_waitingForMap)
                {
                    // A tick by hand, no script, no scripts' thread
                    dropNextMap(false);
                    m_runAlgorithm->rgbMap(size, rgb, step, m_stepHandler->m_map);
                    m_shownMapFor = MapKey { size, rgb, step, m_mapGeneration.load() };
                    haveMap = true;
                }
                if (haveMap)
                {
                    updateMapChannels(m_stepHandler->m_map, m_group, universes);
                    askNextMap(size);
                }
            }
            else if (m_waitingForMap && takeReadyMap())
            {
                m_waitingForMap = false;
                updateMapChannels(m_stepHandler->m_map, m_group, universes);
                askNextMap(size);
            }
            else if (m_waitingForMap && m_nextMap.isNull() && aheadHere())
            {
                // What was asked for was from before an edit: ask again
                askMap(size, m_stepHandler->stepColor().rgb(), m_stepHandler->currentStepIndex());
            }
        }
    }

    if (isPaused() == false)
    {
        // Increment the ms elapsed time
        incrementElapsed();

        /* Check if we need to change direction, stop completely or go to next step
         * The cases are:
         * 1- time tempo type: act normally, on ms elapsed time
         * 2- beat tempo type, beat occurred: check if the elapsed beats is a multiple of
         *    the step beat duration. If so, proceed to the next step
         * 3- beat tempo type, not beat: if the ms elapsed time reached the step beat
         *    duration in ms, and the ms time to the next beat is not less than 1/16 of
         *    the step beat duration in ms, then proceed to the next step. If the ms time to the
         *    next beat is less than 1/16 of the step beat duration in ms, then defer the step
         *    change to case #2, to resync the matrix to the next beat
         */
        /* On a speed master (its own, or a collection's or chase's handed
           down) a step lasts its time at 120 BPM and follows the master's
           tempo: twice as fast at 240, held while it is paused. */
        const double rate = tempoType() == Time ? speedMasterRate() : 1.0;
        if (tempoType() == Time && (rate == 1.0 ? elapsed() >= duration()
                                                : double(elapsed()) * rate >= double(duration())))
        {
            roundCheck();
        }
        else if (tempoType() == Beats)
        {
            if (timer->isBeat())
            {
                incrementElapsedBeats();
                qDebug() << "Elapsed beats:" << elapsedBeats() << ", time elapsed:" << elapsed() << ", step time:" << m_stepBeatDuration;
                if (elapsedBeats() % duration() == 0)
                {
                    roundCheck();
                    resetElapsed();
                }
            }
            else if (elapsed() >= m_stepBeatDuration && (uint)timer->timeToNextBeat() > m_stepBeatDuration / 16)
            {
                qDebug() << "Elapsed exceeded";
                roundCheck();
            }
        }
    }
}

void RGBMatrix::postRun(MasterTimer *timer, QList<Universe *> universes)
{
    // Remember where the script had got to, so the next start resumes here
    // instead of running from the first frame. Captured before anything else in
    // the teardown can disturb the step handler.
    if (m_persistent)
    {
        QMutexLocker algorithmLocker(&m_algorithmMutex);
        m_persistedStepIndex = m_stepHandler->currentStepIndex();
    }

    uint fadeout = overrideFadeOutSpeed() == defaultSpeed() ? fadeOutSpeed() : overrideFadeOutSpeed();

    /* If no fade out is needed, dismiss all the requested faders.
     * Otherwise, set all the faders to fade out and let Universe dismiss them
     * when done */
    if (fadeout == 0)
    {
        dismissAllFaders();
    }
    else
    {
        if (tempoType() == Beats)
            fadeout = beatsToTime(fadeout, timer->beatTimeDuration());

        foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
        {
            if (!fader.isNull())
                fader->setFadeOut(true, fadeout);
        }
    }

    m_fadersMap.clear();

    {
        QMutexLocker algorithmLocker(&m_algorithmMutex);
        dropNextMap(false);
        m_waitingForMap = false;
        m_stepHandler->m_map.clear();   // the next run's first map is computed at its step
        checkEngineCreation();
        if (m_runAlgorithm != NULL)
            m_runAlgorithm->postRun();
    }

    Function::postRun(timer, universes);
}

void RGBMatrix::roundCheck()
{
    QMutexLocker algorithmLocker(&m_algorithmMutex);
    if (m_algorithm == NULL)
        return;

    if (m_stepHandler->checkNextStep(runOrder(), m_rgbColors[0], m_rgbColors[1], m_stepsCount) == false)
        stop(FunctionParent::master());

    m_roundTime.restart();

    if (tempoType() == Beats)
        roundElapsed(m_stepBeatDuration);
    else
        roundElapsed(duration());
}

bool RGBMatrix::aheadHere() const
{
    return mapsAhead() && MasterTimer::inTimerFrame() && m_runAlgorithm != NULL
           && m_runAlgorithm->type() == RGBAlgorithm::Script;
}

namespace
{
/* All the matrices of a frame together wait at most this for their runs'
   first maps (a matrix starting on a chase step with no fade would go out
   dark for a frame without); a map slower than that comes a frame late */
std::atomic<qint64> s_firstMapWaitNs { 3000000 };
}

void RGBMatrix::setFirstMapWaitUs(qint64 us)
{
    s_firstMapWaitNs.store(us * 1000, std::memory_order_relaxed);
}

bool RGBMatrix::firstMapInTime()
{
    if (m_nextMap.isNull())
        return false;
    /* The timer's thread only (aheadHere()): its budget, renewed each tick */
    static thread_local QElapsedTimer window;
    static thread_local qint64 spentNs = 0;
    const qint64 tickNs = qint64(MasterTimer::tick()) * 1000000;
    if (!window.isValid() || window.nsecsElapsed() >= tickNs)
    {
        window.start();
        spentNs = 0;
    }
    const qint64 budgetNs = s_firstMapWaitNs.load(std::memory_order_relaxed);
    QElapsedTimer waited;
    waited.start();
    while (!m_nextMap->ready.load(std::memory_order_acquire)
           && spentNs + waited.nsecsElapsed() < budgetNs)
        QThread::usleep(50);
    spentNs += waited.nsecsElapsed();
    return m_nextMap->ready.load(std::memory_order_acquire);
}

bool RGBMatrix::takeReadyMap()
{
    if (m_nextMap.isNull() || !m_nextMap->ready.load(std::memory_order_acquire))
        return false;
    QSharedPointer<NextMap> done = m_nextMap;
    m_nextMap.reset();
    /* Made before an edit, or for another size: not what this matrix is now */
    if (done->key.generation != m_mapGeneration.load() || done->key.size != m_group->size())
        return false;
    m_stepHandler->m_map = std::move(done->map);
    m_shownMapFor = done->key;
    return true;
}

void RGBMatrix::askNextMap(const QSize &size)
{
    if (!aheadHere() || m_rgbColors.size() < 2 || !m_nextMap.isNull())
        return;
    /* Where the steps go next: what roundCheck() will do, on a copy */
    RGBMatrixStep next = *m_stepHandler;
    next.m_map = RGBMap();
    if (!next.checkNextStep(runOrder(), m_rgbColors[0], m_rgbColors[1], m_stepsCount))
        return;     // the last step of a single shot
    askMap(size, next.stepColor().rgb(), next.currentStepIndex());
}

bool RGBMatrix::askMap(const QSize &size, uint rgb, int step)
{
    QSharedPointer<NextMap> ask = QSharedPointer<NextMap>::create();
    ask->key = MapKey { size, rgb, step, m_mapGeneration.load() };
    RGBScript *script = static_cast<RGBScript *>(m_runAlgorithm);
    /* Every job queued is counted until it has run (m_mapJobs, shared with
       the job): the script is never deleted while one may still use it --
       waitForMapJobs() before every delete */
    std::shared_ptr<std::atomic<int>> jobs = m_mapJobs;
    jobs->fetch_add(1, std::memory_order_acq_rel);
    if (!RGBScript::runOnScriptThread([ask, script, jobs]() {
            if (!ask->cancelled.load(std::memory_order_acquire))
            {
                script->rgbMap(ask->key.size, ask->key.rgb, ask->key.step, ask->map);
                ask->ready.store(true, std::memory_order_release);
            }
            jobs->fetch_sub(1, std::memory_order_acq_rel);
        }))
    {
        jobs->fetch_sub(1, std::memory_order_acq_rel);
        return false;
    }
    m_nextMap = ask;
    return true;
}

void RGBMatrix::dropNextMap(bool wait)
{
    if (!m_nextMap.isNull())
    {
        m_nextMap->cancelled.store(true, std::memory_order_release);
        m_nextMap.reset();
    }
    if (wait)
        waitForMapJobs();
}

void RGBMatrix::waitForMapJobs()
{
    /* A script also has colour updates queued (setColor() does not wait
       for them, nor count them): before it is deleted, everything asked
       of the scripts' thread has run -- at once when that thread is idle */
    if (m_mapJobs->load(std::memory_order_acquire) > 0
        || (m_algorithm != NULL && m_algorithm->type() == RGBAlgorithm::Script))
        RGBScript::waitForScriptThread();
}

int RGBMatrix::mapJobsQueued() const
{
    return m_mapJobs->load(std::memory_order_acquire);
}

GenericFader::ChannelRef RGBMatrix::getFader(Universe *universe, quint32 fixtureID, quint32 channel)
{
    // get the universe Fader first. If doesn't exist, create it
    if (universe == NULL)
        return GenericFader::ChannelRef();

    QSharedPointer<GenericFader> fader = m_fadersMap.value(universe->id(), QSharedPointer<GenericFader>());
    if (fader.isNull())
    {
        fader = universe->requestFader();
        fader->adjustIntensity(getAttributeValue(Intensity));
        fader->setBlendMode(blendMode());
        fader->setName(name());
        fader->setParentFunctionID(id());
        m_fadersMap[universe->id()] = fader;
    }

    return fader->getChannelFader(doc(), universe, fixtureID, channel);
}

void RGBMatrix::updateFaderValues(FadeChannel *fc, uchar value, uint fadeTime, uint fadeOutTime)
{
    fc->setStart(fc->current());
    fc->setTarget(value);
    fc->setElapsed(0);
    fc->setReady(false);
    // fade in/out depends on target value
    if (value == 0)
        fc->setFadeTime(fadeOutTime);
    else
        fc->setFadeTime(fadeTime);
}

void RGBMatrix::updateMapChannels(const RGBMap& map, const FixtureGroup *grp, QList<Universe *> universes)
{
    uint fadeTime = (overrideFadeInSpeed() == defaultSpeed()) ? fadeInSpeed() : overrideFadeInSpeed();
    uint fadeOutTime = fadeOutSpeed();
    if (tempoType() == Beats)
    {
        // Counted in beats, as the steps and the last fade out are
        const int beat = doc()->masterTimer()->beatTimeDuration();
        fadeTime = beatsToTime(fadeTime, beat);
        fadeOutTime = beatsToTime(fadeOutTime, beat);
    }

    // Create/modify fade channels for ALL heads in the group
    QMapIterator<QLCPoint, GroupHead> it(grp->headsMap());
    while (it.hasNext())
    {
        it.next();
        QLCPoint pt = it.key();
        GroupHead grpHead = it.value();
        Fixture *fxi = doc()->fixture(grpHead.fxi);
        if (fxi == NULL)
            continue;

        QLCFixtureHead head = fxi->head(grpHead.head);

        if (pt.x() < 0 || pt.y() < 0 || pt.y() >= map.count() || pt.x() >= map[pt.y()].count())
            continue;

        uint col = map[pt.y()][pt.x()];
        QVector<quint32> channelList;
        QVector<uchar> valueList;

        if (m_controlMode == ControlModeRgb)
        {
            channelList = head.rgbChannels();

            if (channelList.size() == 3)
            {
                valueList.append(qRed(col));
                valueList.append(qGreen(col));
                valueList.append(qBlue(col));
            }
            else
            {
                channelList = head.cmyChannels();

                if (channelList.size() == 3)
                {
                    // CMY color mixing
                    QColor cmyCol(col);
                    valueList.append(cmyCol.cyan());
                    valueList.append(cmyCol.magenta());
                    valueList.append(cmyCol.yellow());
                }
            }
        }
        else if (m_controlMode == ControlModeShutter)
        {
            channelList = head.shutterChannels();

            if (channelList.size())
            {
                // make sure only one channel is in the list
                channelList.resize(1);
                valueList.append(rgbToGrey(col));
            }
        }
        else if (m_controlMode == ControlModeDimmer || m_dimmerControl)
        {
            // Collect all dimmers that affect current head:
            // They are the master dimmer (affects whole fixture)
            // and per-head dimmer.
            //
            // If there are no RGB or CMY channels, the least important* dimmer channel
            // is used to create grayscale image.
            //
            // The rest of the dimmer channels are set to full if dimmer control is
            // enabled and target color is > 0 (see
            // https://www.qlcplus.org/forum/viewtopic.php?f=29&t=11090)
            //
            // Note: If there is only one head, and only one dimmer channel,
            // make it a master dimmer in fixture definition.
            //
            // *least important - per head dimmer if present,
            // otherwise per fixture dimmer if present

            quint32 masterDim = fxi->masterIntensityChannel();
            quint32 headDim = head.channelNumber(QLCChannel::Intensity, QLCChannel::MSB);

            if (masterDim != QLCChannel::invalid())
            {
                channelList.append(masterDim);
                valueList.append(rgbToGrey(col));
            }

            if (headDim != QLCChannel::invalid() && headDim != masterDim)
            {
                channelList.append(headDim);
                // If a master dimmer is present, it carries the greyscale fade and the
                // per-head dimmer is just opened fully (on/off). With no master dimmer
                // (e.g. generic single-channel dimmers), the head dimmer must carry the
                // greyscale value itself, otherwise it would only ever output 0 or 255.
                if (masterDim != QLCChannel::invalid())
                    valueList.append(rgbToGrey(col) == 0 ? 0 : 255);
                else
                    valueList.append(rgbToGrey(col));
            }
        }
        else
        {
            if (m_controlMode == ControlModeWhite)
                channelList.append(head.channelNumber(QLCChannel::White, QLCChannel::MSB));
            else if (m_controlMode == ControlModeAmber)
                channelList.append(head.channelNumber(QLCChannel::Amber, QLCChannel::MSB));
            else if (m_controlMode == ControlModeUV)
                channelList.append(head.channelNumber(QLCChannel::UV, QLCChannel::MSB));

            valueList.append(rgbToGrey(col));
        }

        quint32 absAddress = fxi->universeAddress();

        for (int i = 0; i < channelList.count(); i++)
        {
            if (channelList.at(i) == QLCChannel::invalid())
                continue;

            quint32 universeIndex = floor((absAddress + channelList.at(i)) / 512);
            /* A fixture past the universe list (one added on a universe
               the show doesn't have) has nothing to write to. */
            if (universeIndex >= quint32(universes.count()))
                continue;

            // A level, kept under a strobe that shares its channel.
            const uchar value = fxi->levelToValue(channelList.at(i), uchar(valueList.at(i)));

            GenericFader::ChannelRef fc = getFader(universes.at(universeIndex), grpHead.fxi, channelList.at(i));
            updateFaderValues(fc.get(), value, fadeTime, fadeOutTime);
        }
    }
}

uchar RGBMatrix::rgbToGrey(uint col)
{
    uchar r = qRed(col);
    uchar g = qGreen(col);
    uchar b = qBlue(col);

    // Special case: if R=G=B (grayscale), return the value directly.
    // This avoids floating-point precision issues.
    if (r == g && g == b)
        return r;

    // the weights are taken from
    // https://en.wikipedia.org/wiki/YUV#SDTV_with_BT.601
    return uchar(round(0.299 * r + 0.587 * g + 0.114 * b));
}

/*********************************************************************
 * Attributes
 *********************************************************************/

int RGBMatrix::adjustAttribute(qreal fraction, int attributeId)
{
    int attrIndex = Function::adjustAttribute(fraction, attributeId);

    if (attrIndex == Intensity)
    {
        foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
        {
            if (!fader.isNull())
                fader->adjustIntensity(getAttributeValue(Function::Intensity));
        }
    }

    return attrIndex;
}

/*************************************************************************
 * Blend mode
 *************************************************************************/

void RGBMatrix::setBlendMode(Universe::BlendMode mode)
{
    if (mode == blendMode())
        return;

    foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
    {
        if (!fader.isNull())
            fader->setBlendMode(mode);
    }

    Function::setBlendMode(mode);
    emit changed(id());
}

/*************************************************************************
 * Control Mode
 *************************************************************************/

RGBMatrix::ControlMode RGBMatrix::controlMode() const
{
    return m_controlMode;
}

void RGBMatrix::setControlMode(RGBMatrix::ControlMode mode)
{
    m_controlMode = mode;
    emit changed(id());
}

RGBMatrix::ControlMode RGBMatrix::stringToControlMode(QString mode)
{
    if (mode == KXMLQLCRGBMatrixControlModeRgb)
        return ControlModeRgb;
    else if (mode == KXMLQLCRGBMatrixControlModeAmber)
        return ControlModeAmber;
    else if (mode == KXMLQLCRGBMatrixControlModeWhite)
        return ControlModeWhite;
    else if (mode == KXMLQLCRGBMatrixControlModeUV)
        return ControlModeUV;
    else if (mode == KXMLQLCRGBMatrixControlModeDimmer)
        return ControlModeDimmer;
    else if (mode == KXMLQLCRGBMatrixControlModeShutter)
        return ControlModeShutter;

    return ControlModeRgb;
}

QString RGBMatrix::controlModeToString(RGBMatrix::ControlMode mode)
{
    switch(mode)
    {
        default:
        case ControlModeRgb:
            return QString(KXMLQLCRGBMatrixControlModeRgb);
        break;
        case ControlModeAmber:
            return QString(KXMLQLCRGBMatrixControlModeAmber);
        break;
        case ControlModeWhite:
            return QString(KXMLQLCRGBMatrixControlModeWhite);
        break;
        case ControlModeUV:
            return QString(KXMLQLCRGBMatrixControlModeUV);
        break;
        case ControlModeDimmer:
            return QString(KXMLQLCRGBMatrixControlModeDimmer);
        break;
        case ControlModeShutter:
            return QString(KXMLQLCRGBMatrixControlModeShutter);
        break;
    }
}


/*************************************************************************
 *************************************************************************
 *                          RGBMatrixStep class
 *************************************************************************
 *************************************************************************/

RGBMatrixStep::RGBMatrixStep()
    : m_direction(Function::Forward)
    , m_currentStepIndex(0)
    , m_stepColor(QColor())
    , m_crDelta(0)
    , m_cgDelta(0)
    , m_cbDelta(0)
{

}

void RGBMatrixStep::setCurrentStepIndex(int index)
{
    m_currentStepIndex = index;
}

int RGBMatrixStep::currentStepIndex() const
{
    return m_currentStepIndex;
}

void RGBMatrixStep::calculateColorDelta(QColor startColor, QColor endColor, RGBAlgorithm *algorithm)
{
    m_crDelta = 0;
    m_cgDelta = 0;
    m_cbDelta = 0;

    if (endColor.isValid() && algorithm != NULL && algorithm->acceptColors() > 1)
    {
        m_crDelta = endColor.red() - startColor.red();
        m_cgDelta = endColor.green() - startColor.green();
        m_cbDelta = endColor.blue() - startColor.blue();

        //qDebug() << "Color deltas:" << m_crDelta << m_cgDelta << m_cbDelta;
    }
}

void RGBMatrixStep::setStepColor(QColor color)
{
    m_stepColor = color;
}

QColor RGBMatrixStep::stepColor() const
{
    return m_stepColor;
}

void RGBMatrixStep::updateStepColor(int stepIndex, QColor startColor, int stepsCount)
{
    if (stepsCount <= 0)
        return;

    if (stepsCount == 1)
    {
        m_stepColor = startColor;
    }
    else
    {
        m_stepColor.setRed(startColor.red() + (m_crDelta * stepIndex / (stepsCount - 1)));
        m_stepColor.setGreen(startColor.green() + (m_cgDelta * stepIndex / (stepsCount - 1)));
        m_stepColor.setBlue(startColor.blue() + (m_cbDelta * stepIndex / (stepsCount - 1)));
    }

    //qDebug() << "RGBMatrix step" << stepIndex << ", color:" << QString::number(m_stepColor.rgb(), 16);
}

void RGBMatrixStep::initializeDirection(Function::Direction direction, QColor startColor, QColor endColor, int stepsCount, RGBAlgorithm *algorithm)
{
    m_direction = direction;

    if (m_direction == Function::Forward)
    {
        setCurrentStepIndex(0);
        setStepColor(startColor);
    }
    else
    {
        setCurrentStepIndex(stepsCount - 1);

        if (endColor.isValid())
            setStepColor(endColor);
        else
            setStepColor(startColor);
    }

    calculateColorDelta(startColor, endColor, algorithm);
}

bool RGBMatrixStep::checkNextStep(Function::RunOrder order,
                                  QColor startColor, QColor endColor, int stepsNumber)
{
    if (order == Function::PingPong && stepsNumber <= 1)
    {
        // Nowhere to turn round to: turning went to steps -1 and 1, which
        // an effect one step long hasn't got, and it went dark
        m_currentStepIndex = 0;
        updateStepColor(m_currentStepIndex, startColor, stepsNumber);
    }
    else if (order == Function::PingPong)
    {
        if (m_direction == Function::Forward && (m_currentStepIndex + 1) == stepsNumber)
        {
            m_direction = Function::Backward;
            m_currentStepIndex = stepsNumber - 2;
            if (endColor.isValid())
                m_stepColor = endColor;

            updateStepColor(m_currentStepIndex, startColor, stepsNumber);
        }
        else if (m_direction == Function::Backward && (m_currentStepIndex - 1) < 0)
        {
            m_direction = Function::Forward;
            m_currentStepIndex = 1;
            m_stepColor = startColor;
            updateStepColor(m_currentStepIndex, startColor, stepsNumber);
        }
        else
        {
            if (m_direction == Function::Forward)
                m_currentStepIndex++;
            else
                m_currentStepIndex--;
            updateStepColor(m_currentStepIndex, startColor, stepsNumber);
        }
    }
    else if (order == Function::SingleShot)
    {
        if (m_direction == Function::Forward)
        {
            if (m_currentStepIndex >= stepsNumber - 1)
                return false;
            else
            {
                m_currentStepIndex++;
                updateStepColor(m_currentStepIndex, startColor, stepsNumber);
            }
        }
        else
        {
            if (m_currentStepIndex <= 0)
                return false;
            else
            {
                m_currentStepIndex--;
                updateStepColor(m_currentStepIndex, startColor, stepsNumber);
            }
        }
    }
    else
    {
        if (m_direction == Function::Forward)
        {
            if (m_currentStepIndex >= stepsNumber - 1)
            {
                m_currentStepIndex = 0;
                m_stepColor = startColor;
            }
            else
            {
                m_currentStepIndex++;
                updateStepColor(m_currentStepIndex, startColor, stepsNumber);
            }
        }
        else
        {
            if (m_currentStepIndex <= 0)
            {
                m_currentStepIndex = stepsNumber - 1;
                if (endColor.isValid())
                    m_stepColor = endColor;
            }
            else
            {
                m_currentStepIndex--;
                updateStepColor(m_currentStepIndex, startColor, stepsNumber);
            }
        }
    }

    return true;
}

