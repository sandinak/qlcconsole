/*
  Q Light Controller Plus
  appsignals.cpp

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

/* App's answer to a Unix signal: save, or save and quit, with nobody at the
   screen (his ask 2026-12-24). Nothing here may ask a question. */

#include <QCoreApplication>
#include <QProgressDialog>
#include <QStatusBar>
#include <QDateTime>
#include <QSaveFile>
#include <QDebug>
#include <QDir>
#include <cstdio>

#include "signalwatcher.h"
#include "app.h"
#include "recoverycopy.h"
#include "doc.h"

/** How often it looks again while something is in the way */
#define SIGNAL_RETRY_MS 100
/** Windows it closes before it gives up quitting (one may open the next) */
#define SIGNAL_MAX_CLOSES 30

void App::listenForSignals()
{
    if (m_signalWatcher != nullptr)
        return;
    m_signalWatcher = new SignalWatcher(this);
    connect(m_signalWatcher, &SignalWatcher::caught, this, &App::slotSignalCaught);
}

QString App::signalResultFile()
{
    return QDir(userDataFolder()).filePath(QStringLiteral("last-signal.txt"));
}

void App::slotSignalCaught(int signo)
{
    const bool quit = SignalWatcher::asksToQuit(signo);
    if (m_signalPending)
    {
        // Still busy with the last one: one answer for both, quitting if either asks.
        if (quit && !m_signalQuit)
        {
            m_signalQuit = true;
            m_signalName = SignalWatcher::name(signo);
        }
        return;
    }
    m_signalPending = true;
    m_signalQuit = quit;
    m_signalName = SignalWatcher::name(signo);
    m_signalCloses = 0;
    m_signalClock.start();
    qDebug() << "[Signal]" << m_signalName << "received";
    answerSignal();
}

void App::answerSignal()
{
    /* A show half read (or a long job with its progress bar up) is never
       written over the whole one. */
    if (m_startupWindow != nullptr || m_loadProgressDialog != nullptr
        || m_doc->loadStatus() == Doc::Loading
        || qobject_cast<QProgressDialog *>(QApplication::activeModalWidget()) != nullptr)
    {
        if (m_signalClock.elapsed() < m_signalPatienceMs)
            QTimer::singleShot(SIGNAL_RETRY_MS, this, &App::answerSignal);
        else
            finishSignal(QStringLiteral("NOT SAVED: qlcconsole is busy (opening a show, or a long job)"), false);
        return;
    }

    // Operate and Rehearsal: a signal never takes the stage dark.
    const bool live = m_doc->mode() == Doc::Operate;
    QString inTheWay;
    if (m_signalQuit && !live)
    {
        /* An open menu or dialog is closed first, as Escape does, so what
           opened it ends as cancelled and not in the middle of quitting. */
        QWidget *w = QApplication::activePopupWidget();
        if (w == nullptr)
            w = QApplication::activeModalWidget();
        if (w != nullptr && m_signalCloses < SIGNAL_MAX_CLOSES)
        {
            ++m_signalCloses;
            w->close();
            QTimer::singleShot(SIGNAL_RETRY_MS, this, &App::answerSignal);
            return;
        }
        if (w != nullptr)
            inTheWay = w->windowTitle().isEmpty() ? QStringLiteral("a window") : w->windowTitle();
    }

    QString said;
    const bool safe = saveForSignal(live, &said);
    if (m_signalQuit && live)
        said += QStringLiteral(" (not quitting: the show is running, in Operate or Rehearsal)");
    else if (m_signalQuit && !safe)
        said += QStringLiteral(" (not quitting: that would lose work)");
    else if (m_signalQuit && !inTheWay.isEmpty())
        said += QStringLiteral(" (not quitting: \"%1\" is open and won't close)").arg(inTheWay);
    finishSignal(said, m_signalQuit && !live && safe && inTheWay.isEmpty());
}

bool App::saveForSignal(bool live, QString *said)
{
    const QString show = QDir::toNativeSeparators(fileName());
    commitTyping();
    if (!m_doc->isModified())
    {
        *said = QStringLiteral("NOTHING TO SAVE: no unsaved changes");
        if (!show.isEmpty())
            *said += QStringLiteral(" in ") + show;
        return true;
    }

    /* Saved as Save does, less its questions: fixtures without a definition
       here are saved as what they really are (confirmSaveWithoutDefinitions()).
       A show with no name, or opened damaged (F2), has no file to save to: a
       recovery copy, offered at the next open. */
    QString failed;
    if (!live && !fileName().isEmpty() && fileName() != m_damagedFile)
    {
        const QFile::FileError error = saveXML(fileName());
        if (error == QFile::NoError && !m_doc->isModified())
        {
            removeAutosaveFile();
            *said = QStringLiteral("SAVED ") + show;
            return true;
        }
        if (error == QFile::NoError)
            failed = QStringLiteral("could not write the venues file beside ") + show;
        else if (showChangedOnDisk())       // saveXML() never writes over that
            failed = show + QStringLiteral(" was changed by another computer since it was opened here");
        else
            failed = QStringLiteral("could not write ") + show;
    }

    // While a recovery question is open, a name of its own: nothing is written over or offered twice.
    QString copy = autosaveFilePath();
    const bool offeredNext = !m_recoveryAsking;
    if (!offeredNext)
        copy = RecoveryCopy::keptName(fileName().isEmpty() ? copy.chopped(int(qstrlen(".autosave"))) : fileName(),
                                      QDateTime::currentDateTime());
    const bool copied = writeAutosave(copy);
    const QString copyText = copied ? QStringLiteral("RECOVERY COPY SAVED ") + QDir::toNativeSeparators(copy)
                                    : QStringLiteral("no recovery copy: ") + m_autosaveFailure;
    if (!failed.isEmpty() || !copied)
        *said = QStringLiteral("NOT SAVED: %1%2").arg(failed.isEmpty() ? QString() : failed + QStringLiteral("; "),
                                                      copyText);
    else
        *said = copyText;
    return failed.isEmpty() && copied && offeredNext;
}

void App::finishSignal(const QString &said, bool quit)
{
    const QString asked = m_signalName;
    const bool askedToQuit = m_signalQuit;
    m_signalPending = false;

    /* Said where the person who sent it can read it: they are not at the
       screen, and an app started from the Finder has no terminal. */
    const auto report = [&asked](const QString &text) {
        const QString line = QStringLiteral("%1 pid %2 %3: %4\n")
                                 .arg(QDateTime::currentDateTime().toString(Qt::ISODate))
                                 .arg(QCoreApplication::applicationPid())
                                 .arg(asked, text);
        fprintf(stderr, "%s", qPrintable(line));
        fflush(stderr);
        QDir().mkpath(userDataFolder());
        QSaveFile file(signalResultFile());
        if (!file.open(QIODevice::WriteOnly) || file.write(line.toUtf8()) < 0 || !file.commit())
            qWarning() << "[Signal] could not write" << signalResultFile() << file.errorString();
    };

    if (quit)
    {
        report(said + QStringLiteral("; quitting"));
        m_quitBySignal = true;
        if (close())
        {
            // A help or detached window left open must not keep it running.
            QTimer::singleShot(0, this, [this]() { m_signalExit(); });
            return;
        }
        m_quitBySignal = false;
        report(said + QStringLiteral("; still running: the main window did not close"));
        return;
    }

    report(said + QStringLiteral("; still running"));
    // And on the screen, for whoever is there.
    if (askedToQuit || said.startsWith(QLatin1String("NOT SAVED")))
        showViewNotice(tr("Asked from outside to save (%1): %2").arg(asked, said), QString(), nullptr);
    else
        statusBar()->showMessage(tr("Asked from outside to save (%1): %2").arg(asked, said), 15000);
}
