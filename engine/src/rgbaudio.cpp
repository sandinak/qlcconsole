/*
  Q Light Controller Plus
  rgbaudio.cpp

  Copyright (c) Massimo Callegari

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
#include <QDebug>

#include "rgbaudio.h"
#include "audiocapture.h"
#include "doc.h"

RGBAudio::RGBAudio(Doc * doc)
    : RGBAlgorithm(doc)
    , m_bandsNumber(-1)
    , m_maxMagnitude(0)
    , m_volumePower(0)
{
}

RGBAudio::RGBAudio(const RGBAudio& a, QObject *parent)
    : QObject(parent)
    , RGBAlgorithm(a.doc())
    , m_bandsNumber(-1)
    , m_maxMagnitude(0)
    , m_volumePower(0)
{
}

RGBAudio::~RGBAudio()
{
    /* Only the capture there is: asking for the Doc's capture made one
       (buffers, an FFT plan, a beat tracker) for every RGB matrix built,
       since RGBAlgorithm::algorithm() makes and destroys a temporary of
       each kind. */
    const QSharedPointer<AudioCapture> capture = m_audioInput.toStrongRef();
    if (!capture.isNull() && m_bandsNumber > 0)
        capture->unregisterBandsNumber(m_bandsNumber);
}

RGBAlgorithm* RGBAudio::clone() const
{
    RGBAudio* audio = new RGBAudio(*this);
    return static_cast<RGBAlgorithm*> (audio);
}

void RGBAudio::setAudioCapture(const QSharedPointer<AudioCapture> &cap)
{
    qDebug() << Q_FUNC_INFO << "Audio capture set";

    m_audioInput = cap;
    connect(cap.data(), &AudioCapture::dataProcessed, this, &RGBAudio::slotAudioBarsChanged);
    m_bandsNumber = -1;
    m_spectrumValues.clear();
}

void RGBAudio::slotAudioBarsChanged(const QVector<double> &spectrumBands, double maxMagnitude, quint32 power)
{
    QMutexLocker locker(&m_mutex);
    if (spectrumBands.size() != m_bandsNumber)
        return;

    m_spectrumValues = spectrumBands;
    m_maxMagnitude = maxMagnitude;
    m_volumePower = power;
}

void RGBAudio::calculateColors(int barsHeight)
{
    if (barsHeight > 0)
    {
        QColor startColor = getColor(0);
        QColor endColor = getColor(1);
        m_barColors.clear();
        if (endColor == QColor()
            || barsHeight == 1) // to avoid division by 0 below
        {
            for (int i = 0; i < barsHeight; i++)
                m_barColors.append(startColor.rgb());
        }
        else
        {
            int crDelta = (endColor.red() - startColor.red()) / (barsHeight - 1);
            int cgDelta = (endColor.green() - startColor.green()) / (barsHeight - 1);
            int cbDelta = (endColor.blue() - startColor.blue()) / (barsHeight - 1);
            QColor pixelColor = startColor;

            for (int i = 0; i < barsHeight; i++)
            {
                m_barColors.append(pixelColor.rgb());
                pixelColor = QColor(pixelColor.red() + crDelta,
                                    pixelColor.green() + cgDelta,
                                    pixelColor.blue() + cbDelta);
            }
        }
    }
}

/****************************************************************************
 * RGBAlgorithm
 ****************************************************************************/

int RGBAudio::rgbMapStepCount(const QSize& size)
{
    Q_UNUSED(size);
    return 1;
}

void RGBAudio::rgbMapSetColors(const QVector<uint> &colors)
{
    Q_UNUSED(colors);
}

QVector<uint> RGBAudio::rgbMapGetColors()
{
    return QVector<uint>();
}

void RGBAudio::rgbMap(const QSize& size, uint rgb, int step, RGBMap &map)
{
    Q_UNUSED(step);

    QMutexLocker locker(&m_mutex);

    const QSharedPointer<AudioCapture> capture = doc()->audioInputCapture();
    if (capture != m_audioInput.toStrongRef())
        setAudioCapture(capture);

    map.resize(size.height());
    for (int y = 0; y < size.height(); y++)
    {
        map[y].resize(size.width());
        map[y].fill(0);
    }

    if (size.isEmpty())
        return;

    // on the first round, and when the group was given another size since,
    // just set the proper number of spectrum bands to receive
    const int bands = qMin(size.width(), FREQ_SUBBANDS_MAX_NUMBER);
    if (m_bandsNumber != bands)
    {
        const int last = m_bandsNumber;
        m_bandsNumber = bands;
        m_spectrumValues.clear();
        qDebug() << "[RGBAudio] set" << m_bandsNumber << "bars";
        capture->registerBandsNumber(m_bandsNumber);
        if (last > 0)
            capture->unregisterBandsNumber(last);
        return;
    }
    if (m_barColors.count() != size.height())
        calculateColors(size.height());

    double volHeight = (m_volumePower * size.height()) / 0x7FFF;
    const int columns = m_spectrumValues.isEmpty() ? 0 : size.width();
    for (int x = 0; x < columns; x++)
    {
        // A group wider than the bands there are: each on columns side by side
        const double value = m_spectrumValues.at(x * m_spectrumValues.count() / size.width());
        int barHeight;
        if (m_maxMagnitude == 0)
            barHeight = 0;
        else
        {
            barHeight = qBound(0, int((volHeight * value) / m_maxMagnitude), size.height());
        }
        for (int y = size.height() - barHeight; y < size.height(); y++)
        {
            if (m_barColors.count() == 0)
                map[y][x] = rgb;
            else
                map[y][x] = m_barColors.at(y);
        }
    }
}

void RGBAudio::postRun()
{
    QMutexLocker locker(&m_mutex);

    const QSharedPointer<AudioCapture> capture = m_audioInput.toStrongRef();
    if (!capture.isNull())
    {
        disconnect(capture.data(), &AudioCapture::dataProcessed, this, &RGBAudio::slotAudioBarsChanged);
        if (m_bandsNumber > 0)
            capture->unregisterBandsNumber(m_bandsNumber);
    }
    m_audioInput.clear();
    m_bandsNumber = -1;
    m_spectrumValues.clear();
}

QString RGBAudio::name() const
{
    return QString("Audio Spectrum");
}

QString RGBAudio::author() const
{
    return QString("Massimo Callegari");
}

int RGBAudio::apiVersion() const
{
    return 1;
}

void RGBAudio::setColors(QVector<QColor> colors)
{
    RGBAlgorithm::setColors(colors);

    // invalidate bars colors so the next time a rendering is
    // required, it will be filled with the right values
    QMutexLocker locker(&m_mutex);
    m_barColors.clear();
}

RGBAlgorithm::Type RGBAudio::type() const
{
    return RGBAlgorithm::Audio;
}

int RGBAudio::acceptColors() const
{
    return 2; // start and end colors accepted
}

bool RGBAudio::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCRGBAlgorithm)
    {
        qWarning() << Q_FUNC_INFO << "RGB Algorithm node not found";
        return false;
    }

    if (root.attributes().value(KXMLQLCRGBAlgorithmType).toString() != KXMLQLCRGBAudio)
    {
        qWarning() << Q_FUNC_INFO << "RGB Algorithm is not Audio";
        return false;
    }

    root.skipCurrentElement();

    return true;
}

bool RGBAudio::saveXML(QXmlStreamWriter *doc) const
{
    Q_ASSERT(doc != NULL);

    doc->writeStartElement(KXMLQLCRGBAlgorithm);
    doc->writeAttribute(KXMLQLCRGBAlgorithmType, KXMLQLCRGBAudio);
    doc->writeEndElement();

    return true;
}
