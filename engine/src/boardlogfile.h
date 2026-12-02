/*
  Q Light Controller Plus - qlcconsole
  boardlogfile.h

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

#ifndef BOARDLOGFILE_H
#define BOARDLOGFILE_H

#include <QDateTime>
#include <QFile>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <QTimer>
#include "qlcengine_export.h"

class QThread;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The Board Log (SurfaceBoardLog) on disk, so it can be read without the
 * app's window: one plain-text file per board per run, "<board>-<yyyyMMdd-
 * HHmmss>.log", a line per entry with its date and millisecond, and a
 * "<board>-latest.txt" naming the newest. Rotated at maxBytes, the newest
 * keep files per board are kept (older ones go at start and at each new file).
 *
 * Lives on its own thread (SurfaceBoardLog moves it there): append() is a
 * queued slot that only buffers, and the buffer is written at most every
 * kFlushMs, so a fader's every step never touches the disk on the MIDI path.
 */
class QLC_ENGINE_EXPORT BoardLogWriter final : public QObject
{
    Q_OBJECT

public:
    static constexpr int kFlushMs = 400;
    static constexpr qint64 kMaxBytes = 5 * 1024 * 1024;
    static constexpr int kKeep = 20;

    explicit BoardLogWriter(const QString &dir, qint64 maxBytes = kMaxBytes, int keep = kKeep);
    ~BoardLogWriter() override;

    /** The platform's folder for the boards' logs (QLC_BOARDLOG_DIR wins):
     *  macOS ~/Library/Logs/qlcconsole/boards, Linux
     *  $XDG_STATE_HOME/qlcconsole/boards (~/.local/state/...), Windows
     *  %LOCALAPPDATA%/qlcconsole/Logs/boards. */
    static QString defaultDir();
    /** A board's name as a file name's start. */
    static QString fileSafe(const QString &board);

    QString dir() const { return m_dir; }
    /** The file @p board is writing now (empty before its first line). */
    QString currentFile(const QString &board) const;
    /** The thread that last wrote (tests: never the caller's). */
    QThread *writerThread() const { return m_lastThread; }

public slots:
    /** Buffer one line of @p board (queued; the disk is for flush()). */
    void append(const QString &board, qint64 msecs, const QString &line);
    /** Write what is buffered. */
    void flush();
    /** Delete a board's files beyond the newest keep (all boards when empty). */
    void prune(const QString &board = QString());

private:
    struct Open
    {
        QFile file;
        qint64 size = 0;
    };
    bool openFile(const QString &board, Open &o);

    QString m_dir;
    qint64 m_maxBytes;
    int m_keep;
    QTimer *m_timer = nullptr;
    QList<QPair<QString, QString>> m_pending;
    QHash<QString, Open *> m_open;
    QThread *m_lastThread = nullptr;
    QString m_lastStamp;
    int m_lastN = 0;
};

/** @} */

#endif
