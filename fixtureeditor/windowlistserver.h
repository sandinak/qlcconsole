/*
  Q Light Controller Plus
  windowlistserver.h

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

#ifndef WINDOWLISTSERVER_H
#define WINDOWLISTSERVER_H

#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <functional>

class QLocalServer;
class QLocalSocket;

/** Tells qlcconsole which definitions are open here, for its Window menu,
 *  and brings one forward when it is picked there. The other end, and what
 *  is said, is ui/src/fixtureeditorlink.h. */
class WindowListServer final : public QObject
{
    Q_OBJECT

public:
    using List = QList<QPair<int, QString>>;    ///< id (never 0), name

    /** @param list  what is open now, asked each time
     *  @param show  bring one forward by its id; 0 = the window as it is */
    WindowListServer(std::function<List()> list, std::function<void(int)> show,
                     QObject *parent = nullptr);

    /** Start answering. A socket a crashed editor left behind is replaced,
     *  so only the one running editor may call this. */
    bool listen(const QString &name);

private:
    void read(QLocalSocket *client);

    std::function<List()> m_list;
    std::function<void(int)> m_show;
    QLocalServer *m_server;
};

#endif
