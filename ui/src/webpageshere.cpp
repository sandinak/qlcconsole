/*
  qlcconsole
  webpageshere.cpp

  Copyright (c) qlcconsole contributors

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

#include <QFileInfo>
#include <QSettings>
#include <QStringList>

#include "webpageshere.h"

namespace
{
/** One name for one file, however it was reached */
QString nameOf(const QString &showFile)
{
    if (showFile.isEmpty())
        return QString();
    const QFileInfo file(showFile);
    const QString real = file.canonicalFilePath();      // empty: it isn't there
    return real.isEmpty() ? file.absoluteFilePath() : real;
}

QStringList served()
{
    return QSettings().value(WebPagesHere::settingKey()).toStringList();
}

void keep(const QStringList &shows)
{
    if (shows.isEmpty())
        QSettings().remove(WebPagesHere::settingKey());
    else
        QSettings().setValue(WebPagesHere::settingKey(), shows);
}
}

bool WebPagesHere::servedFor(const QString &showFile)
{
    return !showFile.isEmpty() && served().contains(nameOf(showFile));
}

void WebPagesHere::remember(const QString &showFile)
{
    if (showFile.isEmpty())
        return;
    QStringList shows = served();
    const QString name = nameOf(showFile);
    if (!shows.isEmpty() && shows.first() == name)
        return;
    shows.removeAll(name);
    shows.prepend(name);
    keep(shows.mid(0, kShows));
}

void WebPagesHere::forget(const QString &showFile)
{
    QStringList shows = served();
    if (shows.removeAll(nameOf(showFile)) > 0)
        keep(shows);
}
