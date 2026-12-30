/*
  Q Light Controller Plus
  savedby061.h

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

#ifndef SAVEDBY061_H
#define SAVEDBY061_H

#include <QRegularExpression>
#include <QString>

/** What 0.6.1 makes of @a saved, a show of 0.7's: without what it doesn't
 *  know, and, when it changed a cue (@a baked), the sub-cues' chasers made
 *  again its way, with no step for the cue's own look. */
inline QString savedBy061(QString saved, bool baked)
{
    static const QRegularExpression subs(QStringLiteral("<SubCues [^>]*>"));
    static const QRegularExpression rule(QStringLiteral(" (Start|End)=\"[^\"]*\""));
    static const QRegularExpression chaser(QStringLiteral("<Function [^>]* SubCueHead=\"1\".*?</Function>"),
                                           QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression step(QStringLiteral("<Step Number=\"(\\d+)\"[^>]*(/>|>[^<]*</Step>)"));
    QString out;
    qsizetype at = 0;
    for (auto it = subs.globalMatch(saved); it.hasNext();)
    {
        const QRegularExpressionMatch m = it.next();
        out += saved.mid(at, m.capturedStart() - at) + m.captured().remove(rule);
        at = m.capturedEnd();
    }
    saved = out + saved.mid(at);
    out.clear();
    at = 0;
    for (auto it = chaser.globalMatch(saved); it.hasNext();)
    {
        const QRegularExpressionMatch m = it.next();
        QString f = m.captured();
        f.remove(QStringLiteral(" SubCueHead=\"1\""));
        if (baked)
        {
            QString made;
            qsizetype from = 0;
            for (auto st = step.globalMatch(f); st.hasNext();)
            {
                const QRegularExpressionMatch s = st.next();
                const int number = s.captured(1).toInt();
                made += f.mid(from, s.capturedStart() - from);
                if (number > 0)
                    made += s.captured().replace(QStringLiteral("Number=\"%1\"").arg(number),
                                                 QStringLiteral("Number=\"%1\"").arg(number - 1));
                from = s.capturedEnd();
            }
            f = made + f.mid(from);
        }
        out += saved.mid(at, m.capturedStart() - at) + f;
        at = m.capturedEnd();
    }
    return out + saved.mid(at);
}

#endif
