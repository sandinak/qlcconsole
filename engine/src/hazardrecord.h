/*
  Q Light Controller Plus - qlcconsole
  hazardrecord.h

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

#ifndef HAZARDRECORD_H
#define HAZARDRECORD_H

#include <QDateTime>
#include <QObject>
#include <QString>
#include "qlcengine_export.h"

class BoardLogWriter;
class Doc;
class QThread;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The hazard record on disk: every line of OutputRuleKeeper::hazardLog()
 * (an arm, a hold, a fire, a skip, a kill, a disarm; it says who), with its
 * date and time, the mode and the cue playing. One plain-text file per run of
 * the app that had any, "hazards-<yyyyMMdd-HHmmss>.log", so what happened
 * with a hazard can still be read after the app has closed.
 *
 * Written on its own thread (BoardLogWriter): a line is only handed over
 * here, on the main thread, and nothing waits for the disk. A crash loses at
 * most the last BoardLogWriter::kFlushMs.
 */
class QLC_ENGINE_EXPORT HazardRecord final : public QObject
{
    Q_OBJECT

public:
    /** The newest files kept: about a season of rehearsals and shows. */
    static constexpr int kKeep = 200;

    /** Keep @a doc's hazard log in @a dir (empty: defaultDir()). */
    explicit HazardRecord(Doc *doc, const QString &dir = QString(), QObject *parent = nullptr);
    ~HazardRecord() override;

    /** The platform's folder (QLC_HAZARDLOG_DIR wins), beside the boards'
     *  logs: macOS ~/Library/Logs/qlcconsole/hazards. */
    static QString defaultDir();

    QString dir() const { return m_dir; }

    /** The show open now, by its file (empty: not saved yet): written once,
     *  before the first line that belongs to it. */
    void setShowFile(const QString &file);

    /** @a line as it is written: "OPERATE · 1.2.1 Chorus · <line>". */
    QString recordText(const QString &line) const;

signals:
    /** To the writer's thread (queued). */
    void fileLine(const QString &name, qint64 msecs, const QString &line);

private slots:
    void slotHazardLogged(const QString &stamped);

private:
    QString modeWord() const;
    /** Every cue playing in the show's lists, "1.2.1 Chorus"; "no cue". */
    QString cuesPlaying() const;

    Doc *m_doc;
    QString m_dir;
    QString m_show;
    bool m_showSaid = false;
    QThread *m_thread = nullptr;
};

/** @} */

#endif
