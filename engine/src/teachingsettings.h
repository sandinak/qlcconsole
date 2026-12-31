/*
  Q Light Controller Plus
  teachingsettings.h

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

#ifndef TEACHINGSETTINGS_H
#define TEACHINGSETTINGS_H

#include <QObject>
#include <QByteArray>
#include <QString>
#include <QUrl>
#include <QXmlStreamAttributes>

#include "qlcengine_export.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCTeaching QStringLiteral("Teaching")

/**
 * Teaching mode (docs/features/teaching.md): a flag saved with the show.
 * A show handed to students carries it. It turns on the classroom features
 * (scramble practice and its score), holds real network output until the
 * teacher allows it, and warns when the show is run for real.
 *
 * Saved under the Engine as <Teaching Enabled="1" AllowOutput="1"
 * AllowShowControl="1" BlindShowControl="hold" Lesson=".." Link=".."
 * HandedOut=".."/>, only while Teaching is on, so a
 * show without it is byte-for-byte what it was. QLC+ 4 and older builds skip
 * the element. The instructor PIN is the show's own (ShowOperate): one PIN
 * per show. Unknown attributes of a newer build are kept and written back.
 */
class QLC_ENGINE_EXPORT TeachingSettings final : public QObject
{
    Q_OBJECT

public:
    explicit TeachingSettings(Doc *doc);

    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);

    /** The teacher let real (network) output through in a Teaching show. */
    bool allowOutput() const { return m_allowOutput; }
    void setAllowOutput(bool on);
    /** Teaching holds real network output now. */
    bool holdsOutput() const { return m_enabled && !m_allowOutput; }

    /** Instructor flag (Q203): a GO's cue triggers out to QLab / OSC / MSC
     *  are held in a Teaching show. Default held; AllowShowControl="1" lets
     *  them through. */
    bool allowShowControl() const { return m_allowShowControl; }
    void setAllowShowControl(bool on);
    /** Instructor flag (Q203): in a Teaching show, hold show control out
     *  while Blind is on (default: send, as in any show). Saved as
     *  BlindShowControl="hold". */
    bool holdShowControlInBlind() const { return m_holdInBlind; }
    void setHoldShowControlInBlind(bool on);
    /** Why a GO's show control out is held now, or empty: "Teaching" or
     *  "Blind (Teaching)". @a blind is the Blind state. */
    QString showControlHeldBecause(bool blind) const;

    /** Instructor flag: tips (Tips, the footer's tip chip) show in this show
     *  for its students even where the computer has them turned off, and a
     *  tip's ⋯ menu says the instructor turned them on. Saved as Tips="1",
     *  only while Teaching is on; a handout copy carries it. */
    bool tipsForStudents() const { return m_tipsForStudents; }
    void setTipsForStudents(bool on);

    /** Lesson number ("3.6") and the page of its handout; both optional. */
    QString lesson() const { return m_lesson; }
    QString link() const { return m_link; }
    /** link() as a web page to open; empty when it is anything else (a file,
     *  a program): the show came from somebody, and one click opens it. */
    QUrl handout() const;
    void setLesson(const QString &lesson, const QString &link);

    /** How Rehearse (board Q445) calls and scores the cues: kept with the
     *  show beside Teaching's other settings, written (RehearseOnTime,
     *  RehearseMissed, RehearseStandby, RehearseSpeak) only when changed
     *  from the defaults, so a show that never changed them is
     *  byte-for-byte what it was. They apply in any show, Teaching or not. */
    struct Rehearse
    {
        int onTimeMs = 500;     //!< a GO within this of the cue's time is on time
        int missedMs = 2000;    //!< no GO this long after: missed
        int standbyMs = 5000;   //!< the Standby call comes this long before
        bool speak = false;     //!< the calls are spoken too (the operator voice)
        static constexpr int minOnTimeMs() { return 100; }
        static constexpr int maxOnTimeMs() { return 3000; }
        static constexpr int maxMissedMs() { return 10000; }
        static constexpr int minStandbyMs() { return 1000; }
        static constexpr int maxStandbyMs() { return 30000; }
        bool operator==(const Rehearse &o) const
        {
            return onTimeMs == o.onTimeMs && missedMs == o.missedMs && standbyMs == o.standbyMs
                   && speak == o.speak;
        }
        bool operator!=(const Rehearse &o) const { return !(*this == o); }
        /** Each value inside its range, missed no shorter than on time */
        Rehearse bounded() const;
    };
    Rehearse rehearse() const { return m_rehearse; }
    void setRehearse(const Rehearse &rehearse);

    /** When Make Student Handout wrote the show (ISO date time), or empty. */
    QString handedOut() const { return m_handedOut; }
    void setHandedOut(const QString &when);

    /** The show as Make Student Handout wrote it (the whole file, deflated),
     *  kept inside the handout so the teacher can put the show back to it
     *  (Reset to handout). Empty in a show that was not made by a handout.
     *  Saved as the text of the Teaching element; never part of itself. */
    QByteArray handoutSnapshot() const { return m_snapshot; }
    bool hasHandoutSnapshot() const { return m_snapshot.isEmpty() == false; }
    /** Without marking the show modified: it travels with the file. */
    void setHandoutSnapshot(const QByteArray &snapshot);
    /** Deflate / inflate the file bytes of a show (the format of the
     *  snapshot); inflate gives empty for a damaged one. */
    static QByteArray packSnapshot(const QByteArray &file);
    static QByteArray unpackSnapshot(const QByteArray &snapshot);

    /** What a copy of the show is written with instead of the open show's
     *  own settings (Make Student Handout): nothing is changed in the open
     *  show, so nothing is held, marked modified or undone. */
    struct SaveOverride
    {
        bool enabled = true;
        bool allowOutput = false;
        QString lesson;
        QString link;
        QString handedOut;
        QByteArray snapshot;    //!< the Reset to handout state, or empty
    };
    /** Set for the duration of one save of the copy, then cleared with
     *  nullptr; the pointer is not owned. */
    void setSaveOverride(const SaveOverride *saveOverride) { m_saveOverride = saveOverride; }

    /** Back to off (a new show). */
    void reset();

    /** Write the element (nothing when off). */
    void saveXML(QXmlStreamWriter *doc) const;
    void loadXML(QXmlStreamReader &root);

signals:
    void teachingChanged();

private:
    void changed();
    void applyOutputHold();

private:
    Doc *m_doc;
    bool m_enabled = false;
    bool m_allowOutput = false;
    bool m_allowShowControl = false;
    bool m_holdInBlind = false;
    bool m_tipsForStudents = false;
    QString m_lesson;
    QString m_link;
    QString m_handedOut;
    QByteArray m_snapshot;
    Rehearse m_rehearse;
    QXmlStreamAttributes m_unknown;
    const SaveOverride *m_saveOverride = nullptr;
};

/** @} */

#endif
