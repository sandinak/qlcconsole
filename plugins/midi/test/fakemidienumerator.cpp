/*
  Q Light Controller Plus
  fakemidienumerator.cpp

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

#include "fakemidienumerator.h"
#include "midienumerator.h"
#include "midiinputdevice.h"

namespace
{
class FakeInput final : public MidiInputDevice
{
public:
    explicit FakeInput(const QString &name) : MidiInputDevice(name, name) {}
    bool open() override { m_open = true; return true; }
    void close() override { m_open = false; }
    bool isOpen() const override { return m_open; }

private:
    bool m_open = false;
};

QStringList s_boards;
QList<MidiInputDevice *> s_inputs;
}

void FakeMidi::list(const QStringList &boards)
{
    s_boards = boards;
}

MidiInputDevice *FakeMidi::input(const QString &board)
{
    for (MidiInputDevice *dev : std::as_const(s_inputs))
        if (dev->name() == board)
            return dev;
    return nullptr;
}

MidiEnumerator::MidiEnumerator(QObject *parent)
    : QObject(parent)
    , d_ptr(nullptr)
{
}

MidiEnumerator::~MidiEnumerator()
{
    qDeleteAll(s_inputs);
    s_inputs.clear();
}

void MidiEnumerator::rescan()
{
    // As the system's: a board that stays keeps its device.
    const QList<MidiInputDevice *> was = s_inputs;
    s_inputs.clear();
    for (const QString &board : std::as_const(s_boards))
    {
        MidiInputDevice *dev = nullptr;
        for (MidiInputDevice *old : was)
            if (old->name() == board)
                dev = old;
        s_inputs << (dev != nullptr ? dev : new FakeInput(board));
    }
    for (MidiInputDevice *old : was)
        if (!s_inputs.contains(old))
            delete old;
    if (was != s_inputs)
        emit configurationChanged();
}

QList<MidiOutputDevice *> MidiEnumerator::outputDevices() const { return {}; }
QList<MidiInputDevice *> MidiEnumerator::inputDevices() const { return s_inputs; }
MidiOutputDevice *MidiEnumerator::outputDevice(const QVariant &) const { return nullptr; }
MidiInputDevice *MidiEnumerator::inputDevice(const QVariant &uid) const { return FakeMidi::input(uid.toString()); }
