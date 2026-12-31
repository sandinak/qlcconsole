/*
  Q Light Controller Plus
  hiddmxdevice.cpp

  Copyright (c) Massimo Callegari
                Florian Euchner
                Stefan Krupop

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

#include <errno.h>
#if !defined(WIN32) && !defined(Q_OS_WIN)
  #include <unistd.h>
#endif

#include <atomic>
#include <thread>

#include <QApplication>
#include <QByteArray>
#include <QDeadlineTimer>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QDebug>
#include <QFile>
#include <QWaitCondition>

#include "hiddmxdevice.h"
#include "qlcmacros.h"
#include "hidapi.h"
#include "hidplugin.h"

struct HIDDMXDevice::Writer
{
    /** What the interface is to be told, in order */
    struct Job
    {
        bool mode;              // data is an interface mode, else a frame
        QByteArray data;
        bool force;             // a frame: every channel, changed or not
    };

    explicit Writer(hid_device *h) : handle(h), sent(512, char(0)) {}

    /** Any thread; never waits for the interface */
    void add(const Job &job)
    {
        QMutexLocker locker(&lock);
        if (!job.mode && !jobs.isEmpty() && !jobs.last().mode)
        {
            jobs.last().data = job.data;
            jobs.last().force |= job.force;
        }
        else
            jobs.append(job);
        wake.wakeAll();
    }

    /** What waits is still sent, for @a ms at most. False: the interface
     *  hangs. The handle is the thread's from here: if its write ever comes
     *  back it sends nothing more, as the interface may be somebody else's
     *  by then (plugged in again), and closes it. It uses nothing but what
     *  is in here, so the plugin and the app can go meanwhile. */
    bool finish(int ms)
    {
        QMutexLocker locker(&lock);
        quit = true;
        wake.wakeAll();
        const QDeadlineTimer deadline(ms);
        while (!done && wake.wait(&lock, deadline)) {}
        left = !done;
        return done;
    }

    void run()
    {
        QMutexLocker locker(&lock);
        for (;;)
        {
            while (jobs.isEmpty() && !quit)
                wake.wait(&lock);
            if (jobs.isEmpty() || left)
                break;
            const Job job = jobs.takeFirst();
            locker.unlock();
            if (job.mode)
                hid_write(handle, (const unsigned char *)job.data.constData(), size_t(job.data.size()));
            else
                sendFrame(job.data, job.force);
            locker.relock();
        }
        done = true;
        if (left)
            hid_close(handle);
        wake.wakeAll();
    }

    void sendFrame(const QByteArray &universe, bool force)
    {
        for (int i = 0; i < 16; i++)
        {
            const int startOff = i * 32;
            if (startOff >= universe.size() || left)
                return;

            QByteArray chunk = universe.mid(startOff, 32);
            if (chunk.size() < 32)
                chunk.append(QByteArray(32 - chunk.size(), char(0)));
            if (force == false && chunk == sent.mid(startOff, 32))
                continue;
            sent.replace(startOff, 32, chunk);

            chunk.prepend(char(i));
            chunk.prepend(char(0));
            hid_write(handle, (const unsigned char *)chunk.constData(), size_t(chunk.size()));
        }
    }

    QMutex lock;
    QWaitCondition wake;
    QList<Job> jobs;
    bool quit = false;
    bool done = false;          // the thread has ended
    std::atomic_bool left { false };    // nobody waits for it any more; set under the lock
    hid_device *const handle;
    QByteArray sent;            // the thread's own
};

HIDDMXDevice::HIDDMXDevice(HIDPlugin* parent, quint32 line, const QString &name, const QString& path)
    : HIDDevice(parent, line, name, path)
{
    m_capabilities = QLCIOPlugin::Output;
    m_mode = DMX_MODE_NONE;
    init();
}

HIDDMXDevice::~HIDDMXDevice()
{
    closeInput();
    closeOutput();
    /* Never closed under a reader still in a read (the bounded stop above
       may have left it there): it ends within HID_DMX_READ_TIMEOUT of the
       device answering. Unbounded: HIDPlugin::removeDevice() deletes the
       device on the calling thread (the GUI's, no universe lock held), and
       a reader that never returns holds it there. */
    if (isRunning())
        wait();
    if (m_handle == nullptr)
        return;
    if (m_writer->finish(1000))
        hid_close(m_handle);
    else
        qWarning() << Q_FUNC_INFO << m_name << "takes nothing: left to close by itself";
}

void HIDDMXDevice::init()
{
    /* Device name */
    m_handle = hid_open_path(path().toUtf8().constData());

    /* Made on the plugin's scan thread: no dialog here. HIDPlugin says it
       once the device is on the GUI thread (openFailed()). */
    if (!m_handle)
        return;

    m_writer = std::make_shared<Writer>(m_handle);
    std::thread([writer = m_writer]() { writer->run(); }).detach();

    /** Reset channels when opening the interface: */
    m_dmx_in_cmp.fill(0, 512);
    outputDMX(QByteArray(512, char(0)), true);
}

/*****************************************************************************
 * File operations
 *****************************************************************************/

bool HIDDMXDevice::isMergerModeEnabled() const
{
    return (m_mode & DMX_MODE_MERGER);
}

void HIDDMXDevice::enableMergerMode(bool mergerModeEnabled)
{
    if (mergerModeEnabled)
        m_mode |= DMX_MODE_MERGER;
    else
        m_mode &= ~DMX_MODE_MERGER;
    updateMode();
}

bool HIDDMXDevice::openInput()
{
    m_mode |= DMX_MODE_INPUT;
    updateMode();

    return true;
}

void HIDDMXDevice::closeInput()
{
    m_mode &= ~DMX_MODE_INPUT;
    updateMode();
}

bool HIDDMXDevice::openOutput()
{
    m_mode |= DMX_MODE_OUTPUT;
    updateMode();

    return true;
}

void HIDDMXDevice::closeOutput()
{
    m_mode &= ~DMX_MODE_OUTPUT;
    updateMode();
}

bool HIDDMXDevice::readEvent()
{
    return true;
}

/*****************************************************************************
 * Device info
 *****************************************************************************/

QString HIDDMXDevice::infoText() const
{
    QString info;

    info += QString("<H3>%1</H3><P>").arg(m_name);

    return info;
}

/*****************************************************************************
 * Input data
 *****************************************************************************/

void HIDDMXDevice::feedBack(quint32 channel, uchar value)
{
    /* HID devices don't support feedback (yet) */
    Q_UNUSED(channel);
    Q_UNUSED(value);
}

void HIDDMXDevice::run()
{
    while (m_running == true)
    {
        unsigned char buffer[35];
        int size;

        size = hid_read_timeout(m_handle, buffer, 33, HID_DMX_READ_TIMEOUT);

        /**
        * Protocol: 33 bytes in buffer[33]
        * [0]      = chunk, which is the offset by which the channel is calculated
        *            from, the nth chunk starts at address n * 32
        * [1]-[32] = channel values, where the nth value is the offset + n
        */
        while (size > 0)
        {
            if (size == 33)
            {
                unsigned short startOff = buffer[0] * 32;
                if (buffer[0] < 16)
                {
                    for (int i = 0; i < 32; i++)
                    {
                        unsigned short channel = startOff + i;
                        unsigned char value = buffer[i + 1];
                        if ((unsigned char)m_dmx_in_cmp.at(channel) != value)
                        {
                            emit valueChanged(deviceId(), m_line, channel, value);
                            m_dmx_in_cmp[channel] = value;
                        }
                    }
                }
            }

            size = hid_read_timeout(m_handle, buffer, 33, HID_DMX_READ_TIMEOUT);
        }
    }
}

/*****************************************************************************
 * Output data
 *****************************************************************************/

void HIDDMXDevice::outputDMX(const QByteArray &universe, bool forceWrite)
{
    // It could not be opened (no permission, in use): nothing to write to
    if (m_handle == nullptr)
        return;

    m_writer->add({ false, universe, forceWrite });
}

/*****************************************************************************
 * HID DMX - specific functions / driver
 *****************************************************************************/

void HIDDMXDevice::updateMode()
{
    /**
    *  Send chosen mode to the HID DMX device
    */
    unsigned char driver_mode = 0;
    if (m_mode & DMX_MODE_OUTPUT)
        driver_mode += 2;
    if (m_mode & DMX_MODE_INPUT)
        driver_mode += 4;
    if (m_mode & DMX_MODE_MERGER)
        driver_mode += 1;

    QByteArray buffer(34, char(0));
    buffer[1] = char(16);
    buffer[2] = char(driver_mode);

    if (m_handle == nullptr)
        return;     // could not be opened: nothing to write to or to read
    m_writer->add({ true, buffer, false });

    /**
    *  Start / stop input polling thread based on whether the input is activated.
    *  Bounded, as a pad's reader (HIDDevice::kReaderStopMs): a reader in a
    *  read the interface never answers stops by itself once it returns,
    *  and is restarted then if the input was opened again meanwhile. The
    *  wait used to have no end -- an interface on a wedged USB hub held
    *  whoever opened or closed it for good.
    */
    if (m_mode & DMX_MODE_INPUT)
        startReading();
    else if (stopReadingBounded() == false)
        qWarning() << Q_FUNC_INFO << m_name << "is still reading: left to stop by itself";
}
