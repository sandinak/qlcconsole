/*
  Q Light Controller Plus - Unit test
  oscsay.h

  OSC messages as another program sends them, byte by byte: what the live
  inputs' tests (and the tests of what listens) say to the app.

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef OSCSAY_H
#define OSCSAY_H

#include <QByteArray>
#include <QtEndian>
#include <QList>
#include <cstring>

namespace OscSay
{
/** A text, NUL-ended and padded to 4. */
inline QByteArray text(QByteArray s)
{
    s.append('\0');
    while (s.size() % 4 != 0)
        s.append('\0');
    return s;
}

template <typename Raw> inline QByteArray number(Raw v)
{
    QByteArray out(qsizetype(sizeof(Raw)), '\0');
    qToBigEndian<Raw>(v, out.data());
    return out;
}

/** "@p address ,f @p value", or with a name ",fs". */
inline QByteArray message(const QByteArray &address, float value, const QByteArray &name = QByteArray())
{
    quint32 raw;
    std::memcpy(&raw, &value, sizeof raw);
    return text(address) + text(name.isEmpty() ? ",f" : ",fs") + number(raw)
           + (name.isEmpty() ? QByteArray() : text(name));
}

inline QByteArray bundle(const QList<QByteArray> &parts)
{
    QByteArray out = text("#bundle") + number(quint64(1));
    for (const QByteArray &p : parts)
        out += number(qint32(p.size())) + p;
    return out;
}
}

#endif
