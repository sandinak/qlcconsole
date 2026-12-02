/*
  Q Light Controller Plus - qlcconsole
  boardlogfile.cpp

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

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>
#include <QThread>
#include <algorithm>

#include "boardlogfile.h"

BoardLogWriter::BoardLogWriter(const QString &dir, qint64 maxBytes, int keep)
    : m_dir(dir)
    , m_maxBytes(maxBytes)
    , m_keep(keep)
{
    QDir().mkpath(m_dir);
    prune();
}

BoardLogWriter::~BoardLogWriter()
{
    flush();
    qDeleteAll(m_open);
}

QString BoardLogWriter::defaultDir()
{
    const QString env = qEnvironmentVariable("QLC_BOARDLOG_DIR");
    if (!env.isEmpty())
        return env;
#if defined(Q_OS_MACOS)
    return QDir::homePath() + QStringLiteral("/Library/Logs/qlcconsole/boards");
#elif defined(Q_OS_WIN)
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation).replace(QStringLiteral("AppData/Roaming"), QStringLiteral("AppData/Local"))
           + QStringLiteral("/qlcconsole/Logs/boards");
#else
    QString state = qEnvironmentVariable("XDG_STATE_HOME");
    if (state.isEmpty())
        state = QDir::homePath() + QStringLiteral("/.local/state");
    return state + QStringLiteral("/qlcconsole/boards");
#endif
}

QString BoardLogWriter::fileSafe(const QString &board)
{
    QString s = board.trimmed();
    for (QChar &c : s)
        if (!c.isLetterOrNumber() && c != QLatin1Char('-') && c != QLatin1Char('.'))
            c = QLatin1Char('_');
    return s.isEmpty() ? QStringLiteral("board") : s;
}

QString BoardLogWriter::currentFile(const QString &board) const
{
    Open *o = m_open.value(fileSafe(board));
    return o != nullptr && o->file.isOpen() ? o->file.fileName() : QString();
}

void BoardLogWriter::append(const QString &board, qint64 msecs, const QString &line)
{
    m_pending << qMakePair(fileSafe(board),
        QDateTime::fromMSecsSinceEpoch(msecs).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")) + QStringLiteral("  ") + line);
    if (m_timer == nullptr)
    {
        // Made here, on the writer's own thread.
        m_timer = new QTimer(this);
        m_timer->setSingleShot(true);
        m_timer->setInterval(kFlushMs);
        connect(m_timer, &QTimer::timeout, this, &BoardLogWriter::flush);
    }
    if (!m_timer->isActive())
        m_timer->start();
}

bool BoardLogWriter::openFile(const QString &board, Open &o)
{
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    // The same second again: a number, counted up here (a pruned file's number is not reused).
    int n = stamp == m_lastStamp ? ++m_lastN : 0;
    m_lastStamp = stamp;
    m_lastN = n;
    auto nameFor = [&](int k) {
        return k == 0 ? QStringLiteral("%1-%2.log").arg(board, stamp)
                      : QStringLiteral("%1-%2-%3.log").arg(board, stamp).arg(k, 4, 10, QLatin1Char('0'));
    };
    while (QFileInfo::exists(m_dir + QLatin1Char('/') + nameFor(n)))
        m_lastN = ++n;
    const QString name = nameFor(n);
    o.file.setFileName(m_dir + QLatin1Char('/') + name);
    if (!o.file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return false;
    o.size = 0;
    QFile latest(m_dir + QLatin1Char('/') + board + QStringLiteral("-latest.txt"));
    if (latest.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        latest.write((o.file.fileName() + QLatin1Char('\n')).toUtf8());
    prune(board);
    return true;
}

void BoardLogWriter::flush()
{
    m_lastThread = QThread::currentThread();
    QHash<QString, QByteArray> out;
    QStringList order;
    for (const auto &p : std::as_const(m_pending))
    {
        if (!out.contains(p.first))
            order << p.first;
        out[p.first] += p.second.toUtf8() + '\n';
    }
    m_pending.clear();
    for (const QString &board : std::as_const(order))
    {
        Open *&o = m_open[board];
        if (o == nullptr)
            o = new Open;
        const QByteArray bytes = out.value(board);
        if (!o->file.isOpen() && !openFile(board, *o))
            continue;
        o->file.write(bytes);
        o->file.flush();
        o->size += bytes.size();
        if (o->size >= m_maxBytes)
            o->file.close();    // the next line starts the next file
    }
}

void BoardLogWriter::prune(const QString &board)
{
    static const QRegularExpression re(QStringLiteral("^(.*)-\\d{8}-\\d{6}(?:-\\d+)?\\.log$"));
    QHash<QString, QStringList> byBoard;
    const QStringList names = QDir(m_dir).entryList({QStringLiteral("*.log")}, QDir::Files, QDir::Name);
    for (const QString &n : names)
    {
        const QRegularExpressionMatch m = re.match(n);
        if (m.hasMatch() && (board.isEmpty() || m.captured(1) == board))
            byBoard[m.captured(1)] << n;
    }
    for (QStringList &list : byBoard)
    {
        // Name order is time order (the stamp, then a -N for the same second).
        std::sort(list.begin(), list.end(), [](const QString &a, const QString &b) {
            const QString ka = QString(a).remove(QStringLiteral(".log")), kb = QString(b).remove(QStringLiteral(".log"));
            const int la = ka.size(), lb = kb.size();
            return la != lb && ka.left(qMin(la, lb)) == kb.left(qMin(la, lb)) ? la < lb : ka < kb;
        });
        while (list.size() > m_keep)
            QFile::remove(m_dir + QLatin1Char('/') + list.takeFirst());
    }
}
