/*
  Q Light Controller Plus
  transportclick.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QGuiApplication>
#include <QSettings>
#include <QTemporaryDir>
#include <QSoundEffect>
#include <QDataStream>
#include <QFile>
#include <QUrl>
#include <QtMath>

#include "transportclick.h"

namespace
{
/* A 16-bit mono WAV of a short decaying sine: a woodblock-like tick. */
bool writeTick(const QString &path, double freq)
{
    const int rate = 44100;
    const int samples = rate * 40 / 1000;      // 40 ms
    QByteArray pcm;
    pcm.resize(samples * 2);
    for (int i = 0; i < samples; i++)
    {
        const double t = double(i) / rate;
        const double env = qExp(-t * 90.0);
        const qint16 v = qint16(qSin(2.0 * M_PI * freq * t) * env * 24000.0);
        pcm[2 * i] = char(v & 0xff);
        pcm[2 * i + 1] = char((v >> 8) & 0xff);
    }

    QFile f(path);
    if (f.open(QIODevice::WriteOnly) == false)
        return false;
    QDataStream out(&f);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << quint32(36 + pcm.size());
    out.writeRawData("WAVEfmt ", 8);
    out << quint32(16) << quint16(1) << quint16(1) << quint32(rate)
        << quint32(rate * 2) << quint16(2) << quint16(16);
    out.writeRawData("data", 4);
    out << quint32(pcm.size());
    out.writeRawData(pcm.constData(), int(pcm.size()));
    return true;
}
}

TransportClick::TransportClick(QObject *parent)
    : QObject(parent)
{
}

TransportClick::~TransportClick()
{
    delete m_dir;   // the sounds are children
}

#define SETTINGS_CLICK_SOUND "timeline/clickSound"
#define SETTINGS_CLICK_VOLUME "timeline/clickVolume"

bool TransportClick::soundOn()
{
    return QSettings().value(SETTINGS_CLICK_SOUND, true).toBool();
}

void TransportClick::setSoundOn(bool on)
{
    QSettings().setValue(SETTINGS_CLICK_SOUND, on);
}

int TransportClick::volume()
{
    return qBound(0, QSettings().value(SETTINGS_CLICK_VOLUME, 70).toInt(), 100);
}

void TransportClick::setVolume(int percent)
{
    QSettings().setValue(SETTINGS_CLICK_VOLUME, qBound(0, percent, 100));
}

bool TransportClick::audible() const
{
    return QGuiApplication::platformName() != QLatin1String("offscreen");
}

void TransportClick::ensureSounds()
{
    if (m_tried)
        return;
    m_tried = true;
    if (audible() == false)
        return;

    m_dir = new QTemporaryDir();
    if (m_dir->isValid() == false)
        return;
    const QString hi = m_dir->filePath(QStringLiteral("click-accent.wav"));
    const QString lo = m_dir->filePath(QStringLiteral("click.wav"));
    if (writeTick(hi, 1760.0) == false || writeTick(lo, 1175.0) == false)
        return;

    m_high = new QSoundEffect(this);
    m_high->setSource(QUrl::fromLocalFile(hi));
    m_low = new QSoundEffect(this);
    m_low->setSource(QUrl::fromLocalFile(lo));
}

void TransportClick::click(bool accent)
{
    m_count++;
    if (accent)
        m_accents++;

    const bool sound = soundOn() && volume() > 0;
    if (sound)
    {
        m_sounded++;
        ensureSounds();
    }
    QSoundEffect *fx = sound ? (accent ? m_high : m_low) : nullptr;
    if (fx != nullptr)
    {
        fx->setVolume(volume() / 100.0);
        if (fx->isPlaying())
            fx->stop();
        fx->play();
    }
    emit clicked(accent);
}
