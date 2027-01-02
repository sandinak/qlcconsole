/*
  Q Light Controller Plus
  audiotriggerwidget.cpp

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

#include <QPainter>
#include <QDebug>
#include <qmath.h>

#include "audiotriggerwidget.h"

AudioTriggerWidget::AudioTriggerWidget(QWidget *parent) :
    QWidget(parent)
  , m_volume(0)
  , m_barsNumber(0)
  , m_barWidth(0)
  , m_maxFrequency(0)
{
}

AudioTriggerWidget::~AudioTriggerWidget()
{
}

void AudioTriggerWidget::setBarsNumber(int num)
{
    m_barsNumber = qMax(0, num);
    m_spectrumBands = QVector<double>(m_barsNumber, 0.0);
    m_volume = 0;
    m_barWidth = (width() - 10) / (m_barsNumber + 1);
    update();
}

int AudioTriggerWidget::barsNumber()
{
    return m_barsNumber;
}

void AudioTriggerWidget::setMaxFrequency(int freq)
{
    m_maxFrequency = freq;
}

uchar AudioTriggerWidget::getUcharVolume()
{
    return uchar(qBound(0.0, m_volume * 255.0, 255.0));
}

uchar AudioTriggerWidget::getUcharBand(int idx)
{
    if (idx >= 0 && idx < m_barsNumber)
        return uchar(qBound(0.0, m_spectrumBands.at(idx) * 255.0, 255.0));

    return 0;
}

void AudioTriggerWidget::displaySpectrum(const QVector<double> &spectrumData, double maxMagnitude, quint32 power)
{
    if (spectrumData.size() != m_barsNumber)
        return;
    m_volume = qMin(1.0, double(power) / 0x7FFF);
    // Silence has no loudest band to measure the others by
    for (int i = 0; i < m_barsNumber; i++)
        m_spectrumBands[i] = maxMagnitude > 0 ? qBound(0.0, m_volume * spectrumData.at(i) / maxMagnitude, 1.0) : 0.0;
    update();
}

void AudioTriggerWidget::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    m_barWidth = (width() - 10) / (m_barsNumber + 1);
}

void AudioTriggerWidget::paintEvent(QPaintEvent *e)
{
    QWidget::paintEvent(e);

    if (m_barsNumber == 0)
        return;

    const int spectrumHeight = height() - 20;

    QPainter painter(this);

    // fill spectrum background
    painter.setPen(QPen(Qt::darkGray, 2));
    if (this->isEnabled())
        painter.setBrush(QBrush(Qt::black));
    else
        painter.setBrush(QBrush(Qt::gray));
    painter.drawRect(0, 0, m_barWidth * m_barsNumber, spectrumHeight);

    // fill volume bar background
    painter.setBrush(QBrush(Qt::lightGray));
    painter.drawRect(width() - m_barWidth, 0, m_barWidth, spectrumHeight);

    // fill frequencies background
    painter.setBrush(QBrush(Qt::darkGray));
    painter.drawRect(0, spectrumHeight + 1, width(), 20);

    float xpos = 1;
    painter.setBrush(QBrush(Qt::yellow));

    for (int i = 0; i < m_barsNumber; i++)
    {
        painter.setPen(QPen(Qt::NoPen));
        const double bar = m_spectrumBands.at(i) * spectrumHeight;
        painter.drawRect(xpos, spectrumHeight - bar, m_barWidth - 1, bar);
        painter.setPen(QPen(Qt::lightGray, 1));
        painter.drawLine(xpos + m_barWidth, 0, xpos + m_barWidth, spectrumHeight - 2);

        xpos += m_barWidth;
    }

    // draw frequencies scale
    float freqIncr = m_maxFrequency / 10;
    if (this->isEnabled())
        painter.setPen(QPen(Qt::black, 1));
    else
        painter.setPen(QPen(Qt::gray, 1));

    for (int i = 1; i < 11; i++)
    {
        float xpos = ((m_barWidth * m_barsNumber) / 10 * i);
        if (width() >= 500)
            painter.drawText(xpos - 50, height() - 5, QString("%1Hz").arg(freqIncr * i));
        painter.drawLine(xpos - 2, spectrumHeight + 1, xpos - 2, height());
    }
    //painter.drawText(width() - 15, height() - 5, "V");

    painter.setPen(QPen(Qt::NoPen));
    painter.setBrush(QBrush(Qt::green));
    const double volume = m_volume * spectrumHeight;
    painter.drawRect(width() - m_barWidth + 1, spectrumHeight - volume, m_barWidth - 2, volume);
}
