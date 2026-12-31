/*
  Q Light Controller Plus - qlcconsole fork
  mutate.h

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

#ifndef SHOWFUZZ_MUTATE_H
#define SHOWFUZZ_MUTATE_H

#include <QByteArray>
#include <QList>
#include <QRandomGenerator>
#include <QStringList>

/* A show file damaged in ways a seed decides: the same seed and file give the
   same damage, so a fault found once can be run again. */
class Mutator
{
public:
    Mutator(const QByteArray &xml, quint32 seed) : m_xml(xml), m_rng(seed) {}

    QByteArray run()
    {
        const int kind = int(m_rng.bounded(100));
        if (kind < 12)
            return truncated();
        if (kind < 25)
            return bytes();
        const int n = 1 + int(m_rng.bounded(kind < 80 ? 6 : 60));
        for (int i = 0; i < n; ++i)
            structure();
        return m_xml;
    }

    QStringList said;

private:
    int at(qsizetype n) { return n <= 0 ? 0 : int(m_rng.bounded(quint32(n))); }

    QByteArray truncated()
    {
        const int cut = at(m_xml.size());
        said << QStringLiteral("cut at %1").arg(cut);
        return m_xml.left(cut);
    }

    QByteArray bytes()
    {
        const int n = 1 + at(20);
        for (int i = 0; i < n && !m_xml.isEmpty(); ++i)
        {
            const int p = at(m_xml.size());
            const int how = at(4);
            if (how == 0)
                m_xml[p] = char(at(256));
            else if (how == 1)
                m_xml[p] = char(m_xml.at(p) ^ (1 << at(8)));
            else if (how == 2)
                m_xml.remove(p, 1 + at(200));
            else
                m_xml.replace(p, 512, QByteArray(512, '\0'));
            said << QStringLiteral("byte %1 how %2").arg(p).arg(how);
        }
        return m_xml;
    }

    /* The value of an attribute or a text element, somewhere: its place. */
    bool value(int *from, int *to)
    {
        for (int tries = 0; tries < 50; ++tries)
        {
            const int p = at(m_xml.size());
            const int eq = m_xml.indexOf("=\"", p);
            const int gt = m_xml.indexOf('>', p);
            if (at(3) != 0 && eq >= 0)
            {
                *from = eq + 2;
                *to = m_xml.indexOf('"', *from);
                if (*to >= 0)
                    return true;
            }
            else if (gt >= 0)
            {
                *from = gt + 1;
                *to = m_xml.indexOf('<', *from);
                if (*to > *from && !m_xml.mid(*from, *to - *from).trimmed().isEmpty())
                    return true;
            }
        }
        return false;
    }

    QByteArray odd(const QByteArray &was)
    {
        static const QList<QByteArray> odds = {
            "", "0", "1", "-1", "2", "3", "255", "256", "511", "512", "513", "65535", "65536", "2147483647", "-2147483648",
            "2147483648", "4294967295", "4294967296", "99999999999999999999", "1e308", "-1e308", "nan", "inf", "-inf",
            "0.0000001", "abc", "true", "false", "True", " ", "\xE2\x80\xAE", "%1%2%3%n", "../../../../etc/passwd",
            "/dev/zero", "&#10;", "&lt;b&gt;", "1,2,3", ",", ",,,,", "0,0,0,0,0,0", "|", ":", "-", "#", "#ffffff"
        };
        const int k = at(12);
        if (k == 0)
            return QByteArray(1 + at(20000), 'A');
        if (k == 1)
        {
            QByteArray v = was;         // one digit moved: a number still, of something else
            for (int i = 0; i < v.size(); ++i)
                if (v.at(i) >= '0' && v.at(i) <= '9' && at(3) == 0)
                    v[i] = char('0' + at(10));
            return v;
        }
        if (k == 2)
        {
            int f = 0, t = 0;           // another place's value: an id of another thing, itself
            if (value(&f, &t))
                return m_xml.mid(f, t - f);
        }
        if (k == 3)
            return QByteArray::number(at(40));
        return odds.at(at(odds.size()));
    }

    /* An element from its "<" to past its end, by counting its own name. */
    bool element(int *from, int *to)
    {
        for (int tries = 0; tries < 50; ++tries)
        {
            const int p = m_xml.indexOf('<', at(m_xml.size()));
            if (p < 0 || p + 1 >= m_xml.size() || !isalpha(uchar(m_xml.at(p + 1))))
                continue;
            int e = p + 1;
            while (e < m_xml.size() && isalnum(uchar(m_xml.at(e))))
                ++e;
            const QByteArray name = m_xml.mid(p + 1, e - p - 1);
            if (name == "Workspace" || name == "ShowWorkspace" || (name == "Engine" && at(10) != 0))
                continue;
            int gt = m_xml.indexOf('>', e);
            if (gt < 0)
                continue;
            int depth = m_xml.at(gt - 1) == '/' ? 0 : 1;
            int q = gt + 1;
            while (depth > 0)
            {
                const int o = m_xml.indexOf('<' + name, q), c = m_xml.indexOf("</" + name + '>', q);
                if (c < 0)
                    break;
                if (o >= 0 && o < c)
                {
                    const char after = o + 1 + name.size() < m_xml.size() ? m_xml.at(o + 1 + name.size()) : '>';
                    const int g = m_xml.indexOf('>', o);
                    if ((after == ' ' || after == '>') && g > 0 && m_xml.at(g - 1) != '/')
                        ++depth;
                    q = g + 1;
                    continue;
                }
                --depth;
                q = c + name.size() + 3;
            }
            if (depth != 0)
                continue;
            *from = p;
            *to = q;
            return true;
        }
        return false;
    }

    void structure()
    {
        int f = 0, t = 0;
        const int k = at(10);
        if (k < 6)
        {
            if (!value(&f, &t))
                return;
            const QByteArray was = m_xml.mid(f, t - f), now = odd(was);
            said << QStringLiteral("%1: '%2' -> '%3'").arg(context(f), QString::fromUtf8(was.left(40)),
                                                          QString::fromUtf8(now.left(40)));
            m_xml.replace(f, t - f, now);
            return;
        }
        if (!element(&f, &t))
            return;
        const QByteArray el = m_xml.mid(f, t - f);
        const QString what = QString::fromUtf8(el.left(60).simplified());
        if (k == 6)
        {
            said << "gone: " + what;
            m_xml.remove(f, t - f);
        }
        else if (k == 7)
        {
            said << "twice: " + what;
            m_xml.insert(t, el);
        }
        else if (k == 8)
        {
            // Inside another one, or itself: nesting nobody writes.
            int f2 = 0, t2 = 0;
            if (!element(&f2, &t2))
                return;
            const int gt = m_xml.indexOf('>', f2);
            if (gt < 0 || gt >= t2 || m_xml.at(gt - 1) == '/')
                return;
            if (el.size() > 200000)
                return;
            said << "moved into " + QString::fromUtf8(m_xml.mid(f2, 40).simplified()) + ": " + what;
            m_xml.insert(gt + 1, el);
        }
        else
        {
            // An attribute gone.
            const int gt = m_xml.indexOf('>', f);
            const int eq = m_xml.indexOf("=\"", f);
            if (eq < 0 || eq > gt)
                return;
            const int sp = m_xml.lastIndexOf(' ', eq), end = m_xml.indexOf('"', eq + 2);
            if (sp < f || end < 0)
                return;
            said << "no " + QString::fromUtf8(m_xml.mid(sp, end - sp + 1).left(60)) + " in " + what;
            m_xml.remove(sp, end - sp + 1);
        }
    }

    QString context(int p) const
    {
        const int lt = m_xml.lastIndexOf('<', p);
        return QString::fromUtf8(m_xml.mid(lt, qMin(p - lt, 60)).simplified());
    }

    QByteArray m_xml;
    QRandomGenerator m_rng;
};

#endif
