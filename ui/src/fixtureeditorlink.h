/*
  Q Light Controller Plus
  fixtureeditorlink.h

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

#ifndef FIXTUREEDITORLINK_H
#define FIXTUREEDITORLINK_H

#include <QList>
#include <QString>

#include "qlcui_export.h"

/** What the Fixture Editor has open, for the Window menu.
 *
 *  The editor is a program of its own (AppUtil::launchFixtureEditor()), so
 *  its windows are not ours to find. It answers on a local socket
 *  (fixtureeditor/windowlistserver.h), one line of JSON each way:
 *    {"list":true}  ->  {"pid":123,"open":[{"id":1,"name":"Chauvet Hurricane"}]}
 *    {"show":1}         brings that definition forward, 0 the editor alone
 *  Asked only as the menu opens. With no editor running the connection is
 *  refused at once, so it costs nothing. */
namespace FixtureEditorLink
{
    /** The socket's name. Not the one a second launch hands its file to
     *  ("…-instance"): what arrives there is read as a path. */
    inline QString defaultServerName() { return QStringLiteral("qlcconsole-fixtureeditor-windows"); }

    struct Definition
    {
        int id = 0;
        QString name;
    };

    struct State
    {
        bool running = false;
        qint64 pid = 0;
        QList<Definition> open;
    };

    /** The editor's state; not running when nothing answers in @p timeoutMs
     *  (an editor too busy to answer is left out of the menu, not waited for). */
    QLC_UI_EXPORT State ask(int timeoutMs = 200);

    /** Bring @p state's editor in front, on definition @p id (0: as it is).
     *  False when it is gone. */
    QLC_UI_EXPORT bool show(const State &state, int id);

    /** Another socket than the real one, for a test. Without it nothing is
     *  asked off screen: a test must not find, or raise, the editor of
     *  whoever is at the computer. Empty = the real one again. */
    QLC_UI_EXPORT void setServerName(const QString &name);
}

#endif
