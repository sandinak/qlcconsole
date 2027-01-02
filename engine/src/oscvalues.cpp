/*
  Q Light Controller Plus
  oscvalues.cpp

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

#include <QtEndian>
#include <cstring>
#include <cmath>

#include "oscvalues.h"

namespace
{
/** Walks a stretch of the datagram; never past its end. */
class Reader
{
public:
    Reader(const char *data, qsizetype size) : m_data(data), m_left(size) {}

    qsizetype left() const { return m_left; }
    const char *at() const { return m_data; }

    /** The next @p size bytes, or nullptr when they aren't there. */
    const char *take(qsizetype size)
    {
        if (size < 0 || size > m_left)
            return nullptr;
        const char *from = m_data;
        m_data += size;
        m_left -= size;
        return from;
    }

    /** A text: NUL-ended, padded to 4. @p length: without the NULs. */
    const char *text(qsizetype *length)
    {
        const void *nul = m_left > 0 ? std::memchr(m_data, 0, size_t(m_left)) : nullptr;
        if (nul == nullptr)
            return nullptr;
        *length = static_cast<const char *>(nul) - m_data;
        return take((*length + 4) & ~qsizetype(3));
    }

    template <typename Raw> bool number(Raw *out)
    {
        const char *from = take(qsizetype(sizeof(Raw)));
        if (from == nullptr)
            return false;
        *out = qFromBigEndian<Raw>(from);
        return true;
    }

private:
    const char *m_data;
    qsizetype m_left;
};

/** OSC's pattern letters, and what an address never has. */
bool addressLetter(char c)
{
    return c > 0x20 && c < 0x7f && std::strchr("#*,?[]{}", c) == nullptr;
}

bool isAddress(const char *text, qsizetype length)
{
    if (length < 2 || length > OscValues::kLongestAddress || text[0] != '/')
        return false;
    for (qsizetype i = 1; i < length; ++i)
        if (!addressLetter(text[i]))
            return false;
    return true;
}

void readMessage(Reader in, QList<OscValues::Value> *out)
{
    qsizetype addressLength = 0, tagLength = 0;
    const char *address = in.text(&addressLength);
    if (address == nullptr || !isAddress(address, addressLength))
        return;
    const char *tags = in.text(&tagLength);
    if (tags == nullptr || tagLength < 2 || tags[0] != ',')
        return;

    OscValues::Value v;
    switch (tags[1])
    {
        case 'f':
        {
            quint32 raw;
            if (!in.number(&raw))
                return;
            float f;
            std::memcpy(&f, &raw, sizeof f);
            v.value = double(f);
            break;
        }
        case 'd':
        {
            quint64 raw;
            if (!in.number(&raw))
                return;
            std::memcpy(&v.value, &raw, sizeof v.value);
            break;
        }
        case 'i':
        {
            qint32 raw;
            if (!in.number(&raw))
                return;
            v.value = double(raw);
            break;
        }
        case 'T': v.value = 1.0; break;
        case 'F': v.value = 0.0; break;
        default: return;
    }
    if (!std::isfinite(v.value))
        return;

    // The sender's name for it: only straight after the number.
    if (tagLength >= 3 && tags[2] == 's')
    {
        qsizetype length = 0;
        if (const char *name = in.text(&length))
            v.label = OscValues::plainLabel(QString::fromUtf8(
                name, qMin(length, qsizetype(4 * OscValues::kLongestLabel))));
    }
    v.address = QString::fromLatin1(address, addressLength);
    out->append(v);
}

void readPacket(Reader in, QList<OscValues::Value> *out, int depth)
{
    static const char kBundle[8] = { '#', 'b', 'u', 'n', 'd', 'l', 'e', '\0' };
    if (in.left() < qsizetype(sizeof kBundle)
        || std::memcmp(in.at(), kBundle, sizeof kBundle) != 0)
    {
        readMessage(in, out);
        return;
    }
    if (depth >= OscValues::kDeepest || in.take(16) == nullptr)     // its name and its time
        return;
    while (out->size() < OscValues::kMostValues)
    {
        qint32 size;
        if (!in.number(&size) || size <= 0)
            return;
        const char *part = in.take(size);
        if (part == nullptr)
            return;
        readPacket(Reader(part, size), out, depth + 1);
    }
}
}

QList<OscValues::Value> OscValues::read(const QByteArray &datagram)
{
    QList<Value> out;
    readPacket(Reader(datagram.constData(), datagram.size()), &out, 0);
    return out;
}

bool OscValues::isAddress(const QString &address)
{
    if (address.size() > kLongestAddress)
        return false;
    for (const QChar &c : address)
        if (c.unicode() > 0x7e)
            return false;
    const QByteArray text = address.toLatin1();
    return ::isAddress(text.constData(), text.size());
}

QString OscValues::plainLabel(const QString &text)
{
    QString out;
    for (qsizetype i = 0; i < text.size() && out.size() < kLongestLabel; ++i)
    {
        const QChar c = text.at(i);
        if (c.isHighSurrogate())
        {
            // A letter of two halves: both, or neither.
            if (i + 1 < text.size() && text.at(i + 1).isLowSurrogate() && out.size() + 2 <= kLongestLabel)
            {
                const char32_t whole = QChar::surrogateToUcs4(c, text.at(i + 1));
                if (QChar::isPrint(whole))
                    out += QStringView(text).mid(i, 2);
                ++i;
            }
            continue;
        }
        if (c.isLowSurrogate() || c == QChar::ReplacementCharacter)
            continue;
        // Blanks are one blank; the marks that turn text round are not print.
        if (c.isSpace())
            out += QLatin1Char(' ');
        else if (c.isPrint())
            out += c;
    }
    return out.simplified();
}
