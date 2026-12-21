/*
  Q Light Controller Plus
  morefold.cpp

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

#include <QHash>

#include "morefold.h"

namespace
{
QHash<QString, bool> &openStates()
{
    static QHash<QString, bool> s_open;
    return s_open;
}
}

MoreFold::MoreFold(const QString &what, const QString &sessionKey, QWidget *parent)
    : QToolButton(parent)
    , m_what(what)
    , m_key(sessionKey)
{
    setCheckable(true);
    setAutoRaise(true);
    setToolButtonStyle(Qt::ToolButtonTextOnly);
    setChecked(sessionOpen(m_key));
    connect(this, &QToolButton::toggled, this, [this](bool open) {
        setSessionOpen(m_key, open);
        updateText();
    });
    updateText();
}

void MoreFold::setCount(int count)
{
    // Always re-said: setChecked() under a QSignalBlocker skips toggled().
    m_count = count;
    updateText();
}

void MoreFold::setOpen(bool open)
{
    setChecked(open);
    updateText();
}

bool MoreFold::sessionOpen(const QString &sessionKey)
{
    return !sessionKey.isEmpty() && openStates().value(sessionKey, false);
}

void MoreFold::setSessionOpen(const QString &sessionKey, bool open)
{
    if (!sessionKey.isEmpty())
        openStates().insert(sessionKey, open);
}

void MoreFold::updateText()
{
    // Closed, the count is what is set under it (D2); nothing set, no number.
    setText(isChecked() ? tr("More %1 ▾").arg(m_what)
                        : m_count > 0 ? tr("More %1 (%2) ▸").arg(m_what).arg(m_count)
                                      : tr("More %1 ▸").arg(m_what));
}
