/*
  Q Light Controller Plus
  simp1mscreen.h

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

#ifndef SIMP1MSCREEN_H
#define SIMP1MSCREEN_H

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QPair>
#include <QPointer>
#include <QString>
#include <functional>

#include "iopluginstub.h"

/**
 * The iCON P1-M's touchscreen as its fourth MIDI port takes iMap's write
 * (studiolive-midi-controller src/main/surfaces/icon-p1m-labels.ts):
 * F0 1D 03 10 07 21 <token> F7 begins; nine 0x25 packets (F0 1D 03 10 07 25
 * 44 <seq 1-9> 1C, 28 x 8 bytes, F7: 234 bytes) assign the controls; eight
 * 0x26 packets (... 26 44 <seq 1-8> 0A, 10 x 17 bytes, F7: 180 bytes) are
 * the labels, a style byte then two 8-character lines; two pitch bends;
 * F0 1D 03 10 07 24 <token> F7 ends, and the screen shows the new labels.
 * Whatever the app sends that line (QLCIOPlugin::sendShowControl()) lands
 * here, by the port's name; anything else is counted as malformed and the
 * write it was in is not shown. Each message's time is kept, so a test can
 * read the pace.
 */
class SimP1mScreen
{
public:
    typedef QPair<QString, QString> Label;

    /** @p nth: the second of two boards whose ports share names is 1. */
    SimP1mScreen(IOPluginStub *stub, const QString &portName, int nth = 0)
        : m_stub(stub), m_port(portName), m_nth(nth)
    {
        m_clock.start();
        std::function<bool(quint32, const QByteArray &)> previous = m_stub->m_onShowControl;
        m_stub->m_onShowControl = [this, previous](quint32 line, const QByteArray &msg) {
            if (int(line) == this->line())
                return take(msg);
            return previous ? previous(line, msg) : false;
        };
    }
    /* The stub belongs to the Doc's plugin cache: a screen that outlives
       that Doc must not write into the deleted stub (it crashed Windows). */
    ~SimP1mScreen()
    {
        if (m_stub)
            m_stub->m_onShowControl = nullptr;
    }
    /** The stub it hangs on is still there (its Doc was not deleted). */
    bool attached() const { return !m_stub.isNull(); }

    /** The plugin line its Port 4 is listed on now (-1: not listed) */
    int line() const
    {
        int seen = 0;
        if (!m_stub)
            return -1;
        for (int i = 0; i < m_stub->m_lineNames.size(); ++i)
            if (m_stub->m_lineNames.at(i) == m_port && seen++ == m_nth)
                return i;
        return -1;
    }

    /** Whole writes shown (begin to end, nothing malformed) */
    int writes() const { return m_writes; }
    int messages() const { return m_messages; }
    int malformed() const { return m_bad; }
    /** The label at @p position (0-79) shown now, each line trimmed */
    Label label(int position) const
    {
        const Label l = m_shown.value(position);
        return Label(l.first.trimmed(), l.second.trimmed());
    }
    int style(int position) const { return m_styles.value(position, -1); }
    /** The control assignments of the last write shown, 252 x 8 bytes */
    QByteArray assignments() const { return m_shownAssign; }
    /** The least time between two messages of one write (ms; -1: none) */
    qint64 minGapMs() const { return m_minGap; }
    /** When each write began (ms since this was made) */
    QList<qint64> writeStarts() const { return m_starts; }
    /** A write begun and not ended */
    bool midWrite() const { return m_open; }
    /** As it powers up: iMap's own stored layout, nothing of ours */
    void powerCycle()
    {
        m_shown.clear();
        m_styles.clear();
        m_open = false;
    }

private:
    bool take(const QByteArray &m)
    {
        ++m_messages;
        const qint64 now = m_clock.elapsed();
        if (m_open && m_last >= 0)
            m_minGap = m_minGap < 0 ? now - m_last : qMin(m_minGap, now - m_last);
        m_last = now;
        // The pitch bends iMap sends between the labels and the end.
        if (m.size() == 3 && (uchar(m.at(0)) & 0xF0) == 0xE0 && m_open)
            return true;
        const QByteArray head = QByteArray::fromHex("F01D031007");
        if (m.size() < 8 || !m.startsWith(head) || uchar(m.at(m.size() - 1)) != 0xF7)
            return bad();
        const uchar cmd = uchar(m.at(5));
        if (cmd == 0x21)
        {
            if (m.size() != 16)
                return bad();
            m_open = true;
            m_pending = m_shown;
            m_pendingStyles = m_styles;
            m_pendingAssign = QByteArray(252 * 8, char(0));
            m_starts << now;
            return true;
        }
        if (!m_open)
            return bad();
        if (cmd == 0x25)
        {
            const int seq = uchar(m.at(7));
            if (m.size() != 234 || uchar(m.at(6)) != 0x44 || uchar(m.at(8)) != 0x1C || seq < 1 || seq > 9)
                return bad();
            m_pendingAssign.replace((seq - 1) * 28 * 8, 28 * 8, m.mid(9, 28 * 8));
            return true;
        }
        if (cmd == 0x26)
        {
            const int seq = uchar(m.at(7));
            if (m.size() != 180 || uchar(m.at(6)) != 0x44 || uchar(m.at(8)) != 0x0A || seq < 1 || seq > 8)
                return bad();
            for (int i = 0; i < 10; ++i)
            {
                const int at = 9 + i * 17;
                const QByteArray text = m.mid(at + 1, 16);
                for (char c : text)
                    if (c < ' ' || c > '~')
                        return bad();
                const int position = (seq - 1) * 10 + i;
                m_pendingStyles.insert(position, uchar(m.at(at)));
                m_pending.insert(position, Label(QString::fromLatin1(text.left(8)), QString::fromLatin1(text.mid(8))));
            }
            return true;
        }
        if (cmd == 0x24)
        {
            if (m.size() != 16)
                return bad();
            m_open = false;
            m_shown = m_pending;
            m_styles = m_pendingStyles;
            m_shownAssign = m_pendingAssign;
            ++m_writes;
            return true;
        }
        return bad();
    }
    bool bad()
    {
        ++m_bad;
        m_open = false;
        return true;
    }

    QPointer<IOPluginStub> m_stub;
    QString m_port;
    int m_nth = 0;
    QElapsedTimer m_clock;
    QHash<int, Label> m_shown, m_pending;
    QHash<int, int> m_styles, m_pendingStyles;
    QByteArray m_shownAssign, m_pendingAssign;
    QList<qint64> m_starts;
    bool m_open = false;
    int m_writes = 0;
    int m_messages = 0;
    int m_bad = 0;
    qint64 m_last = -1;
    qint64 m_minGap = -1;
};

#endif
