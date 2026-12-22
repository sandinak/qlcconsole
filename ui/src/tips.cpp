/*
  Q Light Controller Plus
  tips.cpp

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

#include <QCryptographicHash>
#include <QGuiApplication>
#include <QKeySequence>
#include <QFileInfo>
#include <QSettings>

#include "tips.h"
#include "helpbrowser.h"
#include "inputoutputmap.h"
#include "showtreecontroller.h"
#include "teachingsettings.h"
#include "doc.h"

namespace
{
const QString kEnabled = QStringLiteral("tips/enabled");
const QString kSeen = QStringLiteral("tips/seen/");
const QString kSeenIn = QStringLiteral("tips/seenIn/");
const QString kOff = QStringLiteral("tips/off/");

bool headlessPlatform()
{
    const QString p = QGuiApplication::platformName();
    return p == QLatin1String("offscreen") || p == QLatin1String("minimal")
           || qEnvironmentVariableIsSet("QLC_NO_RECOVERY_PROMPT");
}

/* Remove @p key, or every key under it when it is a group; how many went. */
int removeAll(QSettings &s, const QString &key)
{
    int n = 0;
    if (s.contains(key))
    {
        s.remove(key);
        ++n;
    }
    s.beginGroup(key);
    n += s.allKeys().count();
    s.remove(QString());
    s.endGroup();
    return n;
}
}

Tips *Tips::instance()
{
    static Tips *s_instance = new Tips();
    return s_instance;
}

Tips::Tips()
    : QObject(nullptr)
{
}

QString Tips::gamepadAims()   { return QStringLiteral("gamepadAims"); }
QString Tips::buildIntro()    { return QStringLiteral("buildIntro"); }
QString Tips::undoDelete()    { return QStringLiteral("undoDelete"); }
QString Tips::f1Help()        { return QStringLiteral("f1Help"); }
QString Tips::cueRightClick() { return QStringLiteral("cueRightClick"); }
QString Tips::tabWindow()     { return QStringLiteral("tabWindow"); }

QList<Tips::Tip> Tips::rows()
{
    using L = ShowLevel;
    const QString undoKey = QKeySequence(QKeySequence::Undo).toString(QKeySequence::NativeText);
    return {
        { gamepadAims(),
          tr("A game pad aims lights faster than a board's encoders. Plug one in to try it."),
          { L::Student, L::Standard }, QStringLiteral("control-surfaces.md#game-controllers") },
        { buildIntro(),
          tr("New to Build? Scenes hold looks, and looks are made of palettes."),
          { L::Standard }, QStringLiteral("build.md#building-a-look-step-by-step") },
        { undoDelete(),
          tr("%1 brings back what you just deleted.").arg(undoKey),
          { L::Student, L::Standard }, QStringLiteral("shortcuts.md") },
        { f1Help(),
          tr("F1 opens the Help for whatever you're looking at."),
          { L::Student, L::Standard }, QStringLiteral("getting-started.md") },
        { cueRightClick(),
          tr("Right-click a cue in the Show Tree for everything it can do."),
          { L::Student }, QStringLiteral("show-tree.md") },
        { tabWindow(),
          tr("Shift-click a tab to open it in its own window and see both at once."),
          { L::Standard, L::Advanced }, QStringLiteral("shortcuts.md") },
    };
}

Tips::Tip Tips::row(const QString &id)
{
    for (const Tip &t : rows())
        if (t.id == id)
            return t;
    return Tip();
}

/*********************************************************************
 * This computer's choices
 *********************************************************************/

bool Tips::enabled()
{
    return QSettings().value(kEnabled, true).toBool();
}

void Tips::setEnabled(bool on)
{
    if (on == enabled())
        return;
    const bool was = active();
    QSettings().setValue(kEnabled, on);
    m_lastActive = active();
    if (!active() && !m_current.isEmpty())
        emit tipWithdrawn();
    if (was != active())
        emit activeChanged(active());
}

bool Tips::isOff(const QString &id)
{
    return QSettings().value(kOff + id, false).toBool();
}

void Tips::setOff(const QString &id, bool off)
{
    QSettings s;
    if (off)
        s.setValue(kOff + id, true);
    else
        s.remove(kOff + id);
}

QString Tips::seenKey(const QString &id) const
{
    if (teachingShow())
        return kSeenIn + (m_fileKey.isEmpty() ? QStringLiteral("untitled") : m_fileKey)
               + QLatin1Char('/') + id;
    return kSeen + id;
}

bool Tips::isSeen(const QString &id) const
{
    return QSettings().value(seenKey(id), false).toBool();
}

void Tips::setSeen(const QString &id)
{
    QSettings().setValue(seenKey(id), true);
}

QStringList Tips::offerKeys()
{
    return {
        QStringLiteral("surfaces/declined"),               // "Is this a …? Use It", declined (SurfaceAutoPatch)
        QStringLiteral("thisComputersDesk/neverOfferMove"), // Never for This Show (ConsoleJobsOffer)
        QStringLiteral("stockNoticeOff"),                  // Don't ask again for this show (Save as .qlcc)
        QStringLiteral("controlsurfaces/labelstrips"),     // the label strips' first-connect offer
        QStringLiteral("qlcConversion/tourSeen"),          // what changed from QLC+, read or skipped (ConversionTour)
    };
}

int Tips::showAgain()
{
    QSettings s;
    int n = 0;
    for (const QString &g : { QStringLiteral("tips/seen"), QStringLiteral("tips/seenIn"),
                              QStringLiteral("tips/off") })
        n += removeAll(s, g);
    for (const QString &k : offerKeys())
        n += removeAll(s, k);
    return n;
}

/*********************************************************************
 * The show
 *********************************************************************/

void Tips::setDoc(Doc *doc)
{
    if (m_doc == doc)
        return;
    if (!m_doc.isNull())
    {
        disconnect(m_doc, nullptr, this, nullptr);
        if (m_doc->teachingSettings() != nullptr)
            disconnect(m_doc->teachingSettings(), nullptr, this, nullptr);
    }
    m_doc = doc;
    if (doc == nullptr)
        return;
    connect(doc, &Doc::modeChanged, this, [this](Doc::Mode mode) {
        if (mode == Doc::Operate && !m_current.isEmpty())
            emit tipWithdrawn();
    });
    if (TeachingSettings *t = doc->teachingSettings())
    {
        m_lastActive = active();
        connect(t, &TeachingSettings::teachingChanged, this, [this]() {
            if (m_lastActive == active())
                return;
            m_lastActive = active();
            if (!m_lastActive && !m_current.isEmpty())
                emit tipWithdrawn();
            emit activeChanged(m_lastActive);
        });
    }
}

Doc *Tips::doc() const
{
    return m_doc.data();
}

void Tips::showOpened(const QString &fileName)
{
    m_opened.start();
    m_fileKey.clear();
    if (!fileName.isEmpty())
        m_fileKey = QString::fromLatin1(QCryptographicHash::hash(
                        QFileInfo(fileName).absoluteFilePath().toUtf8(),
                        QCryptographicHash::Sha1).toHex().left(16));
    if (!m_current.isEmpty())
        emit tipWithdrawn();
    m_lastActive = active();
    emit activeChanged(m_lastActive);
}

bool Tips::teachingShow() const
{
    return !m_doc.isNull() && m_doc->teachingSettings() != nullptr && m_doc->teachingSettings()->enabled();
}

bool Tips::forcedOn() const
{
    return teachingShow() && m_doc->teachingSettings()->tipsForStudents();
}

bool Tips::active() const
{
    return enabled() || forcedOn();
}

/*********************************************************************
 * Showing one
 *********************************************************************/

QString Tips::whyNot(const QString &id) const
{
    const Tip t = row(id);
    if (t.id.isEmpty())
        return QStringLiteral("unknown");
    if (!m_current.isEmpty())
        return QStringLiteral("showing");
    // 1. on, this tip not off, not seen
    if (!active())
        return QStringLiteral("off");
    if (isOff(id))
        return QStringLiteral("tip off");
    if (isSeen(id))
        return QStringLiteral("seen");
    // 2. Design, nothing running, no rehearsal
    if (m_doc.isNull() || m_doc->mode() == Doc::Operate)
        return QStringLiteral("operate");
    if (m_doc->showTree() != nullptr && !m_doc->showTree()->listsRunning().isEmpty())
        return QStringLiteral("running");
    if (m_doc->inputOutputMap() != nullptr && m_doc->inputOutputMap()->rehearsalHold())
        return QStringLiteral("rehearsal");
    // 3. the level
    if (!t.levels.contains(ShowLevel::instance()->effectiveLevel()))
        return QStringLiteral("level");
    // 4. the gap and the quiet start
    if (!m_skipTiming)
    {
        if (m_lastShown.isValid() && m_lastShown.elapsed() < gapMs())
            return QStringLiteral("gap");
        if (m_opened.isValid() && m_opened.elapsed() < quietMs())
            return QStringLiteral("quiet start");
    }
    // 5. a dialog or a notice
    if (m_busy && m_busy())
        return QStringLiteral("busy");
    // 6. nobody to read it
    if (!m_allowHeadless && headlessPlatform())
        return QStringLiteral("headless");
    return QString();
}

bool Tips::trigger(const QString &id)
{
    if (!whyNot(id).isEmpty())
        return false;
    m_current = id;
    m_lastShown.start();
    emit tipShown(id);
    return true;
}

bool Tips::mayStay() const
{
    if (!active() || m_doc.isNull() || m_doc->mode() == Doc::Operate)
        return false;
    if (m_doc->showTree() != nullptr && !m_doc->showTree()->listsRunning().isEmpty())
        return false;
    if (m_doc->inputOutputMap() != nullptr && m_doc->inputOutputMap()->rehearsalHold())
        return false;
    return true;
}

void Tips::hidden(const QString &id)
{
    if (m_current == id)
        m_current.clear();
}

void Tips::setShowMe(const QString &id, const std::function<void()> &action)
{
    if (action)
        m_showMe.insert(id, action);
    else
        m_showMe.remove(id);
}

void Tips::showMe(const QString &id)
{
    if (m_showMe.contains(id))
    {
        m_showMe.value(id)();
        return;
    }
    const Tip t = row(id);
    if (!t.helpTopic.isEmpty())
        HelpBrowser::open(t.helpTopic);
}

/*********************************************************************
 * Tests
 *********************************************************************/

void Tips::setTestMode(bool allowHeadless, bool skipTiming)
{
    m_allowHeadless = allowHeadless;
    m_skipTiming = skipTiming;
}

void Tips::resetTiming()
{
    m_lastShown.invalidate();
    m_opened.invalidate();
    m_current.clear();
}
