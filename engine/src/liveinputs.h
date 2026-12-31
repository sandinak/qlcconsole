/*
  Q Light Controller Plus
  liveinputs.h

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

#ifndef LIVEINPUTS_H
#define LIVEINPUTS_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QHash>
#include <QList>

#include "qlcengine_export.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class Fixture;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCLiveInputs QStringLiteral("LiveInputs")

/**
 * The show's live inputs (docs/design/LIVE_INPUTS.md): numbers other apps
 * send while the show runs -- how loud a microphone is, from the mixer's app
 * -- each with a name of its own, and used by that name. An effect or a
 * stage target never knows who sends it.
 *
 * The rows are saved with the show; what is heard never is. Everything kept
 * from the network has an end (mostInputs(), mostStrays()). It fires nothing,
 * and never reaches a hazard: mayDrive().
 *
 * Main thread.
 */
class QLC_ENGINE_EXPORT LiveInputs final : public QObject
{
    Q_OBJECT

public:
    explicit LiveInputs(Doc *doc);

    /** What a row's value is once nothing has been heard for a while. */
    enum Quiet
    {
        Falls,          ///< nothing
        Holds           ///< what it was
    };

    /** One row of the list. */
    struct Input
    {
        QString name;               ///< what it is used by; unique, any case
        QString address;            ///< the OSC address it is heard on; unique
        double low = 0.0;           ///< the sender's number for nothing
        double high = 1.0;          ///< and for full
        Quiet quiet = Falls;

        bool operator==(const Input &o) const
        {
            return name == o.name && address == o.address && low == o.low && high == o.high
                   && quiet == o.quiet;
        }
        bool operator!=(const Input &o) const { return !(*this == o); }
    };

    /** The most rows a show has. */
    static constexpr int mostInputs() { return 128; }
    /** The longest name. */
    static constexpr int longestName() { return 64; }
    /** Not heard for this long: quiet. Senders repeat themselves. */
    static constexpr int quietMs() { return 2000; }
    /** What Try gives a row. */
    static constexpr double tryLevel() { return 0.8; }

    /*********************************************************************
     * The rows
     *********************************************************************/
    QList<Input> inputs() const;
    QStringList names() const;
    int count() const { return int(m_rows.size()); }
    bool isEmpty() const { return m_rows.isEmpty(); }
    /** The row called @p name (any case), or -1. */
    int indexOf(const QString &name) const;
    int indexOfAddress(const QString &address) const;

    /** Why @p input can't be a row (empty: it can), @p except the row being
     *  changed. In words for the person. */
    QString problem(const Input &input, int except = -1) const;
    /** A name no row has, from @p wanted ("Elphaba", "Elphaba 2"). */
    QString freeName(const QString &wanted) const;

    /** Add a row: where it is, or -1 (problem() says why). */
    int add(const Input &input);
    /** Change row @p index. A new name goes to everything that uses the old
     *  one. False: problem() says why. */
    bool change(int index, const Input &input);
    /** Take row @p index out. Who used it keeps the name: put back, it works
     *  again. */
    bool remove(int index);

    /** The people (stage targets) whose mic is @p name. */
    QList<quint32> targetsOf(const QString &name) const;
    /** Whose mic @p name is: exactly these. */
    void setTargetsOf(const QString &name, const QList<quint32> &targets);
    /** Any stage target has a mic: the show uses live inputs. */
    bool isUsed() const;

    /*********************************************************************
     * Live (never saved)
     *********************************************************************/
    /** One number arrived, for @p address from computer @p from, called
     *  @p label by who sent it. */
    void hear(const QString &address, double value, const QString &label, const QString &from);

    /** Row @p name's value, 0..1; 0 for one there isn't. */
    double level(const QString &name) const;
    /** It has been heard just now (or is being tried): level() is what it is,
     *  not what is left of it. */
    bool heard(const QString &name) const;
    /** Any row is heard. */
    bool anyHeard() const;

    /** A row's state, for the page. */
    struct State
    {
        double level = 0.0;
        double raw = 0.0;           ///< the sender's own number
        bool heard = false;
        bool tried = false;
        qint64 agoMs = -1;          ///< since it was last heard; -1: never
        QString from;               ///< by which computer
        QString label;              ///< the sender's name for it
    };
    State state(int index) const;

    /** Something arriving that no row wants. */
    struct Stray
    {
        QString address;
        QString label;
        QString from;
        double value = 0.0;
        qint64 agoMs = 0;
    };
    /** The most kept, and for how long after the last word of one. */
    static constexpr int mostStrays() { return 128; }
    static constexpr int strayMs() { return 30000; }
    /** The strays now, by address (numbers in order: 2 before 10). */
    QList<Stray> strays() const;

    /** Row @p name as if it were heard at tryLevel(), until @p on is false.
     *  Refused in Operate; let go of when the show goes there. */
    bool setTried(const QString &name, bool on);

    /** What an effect script that asks for "live" is given: "level" and
     *  "heard", each by name. */
    QVariantMap scriptData() const;
    /** Goes up each time something was heard or tried. */
    quint64 stamp() const { return m_stamp; }

    /** Whether something that follows live inputs may drive @p fx: only what
     *  is a light by the Strobe effect's rule (FixtureRest::takesStrobe()).
     *  Never a hazard, a relay, a curtain, a machine or a laser. */
    static bool mayDrive(const Fixture *fx);

    void reset();
    bool loadXML(QXmlStreamReader &root);
    /** Writes nothing when there are no rows. */
    bool saveXML(QXmlStreamWriter *doc) const;

signals:
    /** The rows, or whose mic one is. */
    void changed();

private:
    struct Row
    {
        Input input;
        double raw = 0.0;
        qint64 at = -1;             ///< when it was heard last; -1: never
        bool tried = false;
        QString from;
        QString label;
    };
    struct Unwanted
    {
        double raw = 0.0;
        qint64 at = 0;
        QString from;
        QString label;
    };
    static double levelOf(const Row &row, qint64 now);
    static bool isHeard(const Row &row, qint64 now);
    /** m_byName and m_byAddress again. */
    void index();

    Doc *m_doc;
    QList<Row> m_rows;
    QHash<QString, int> m_byName;       ///< case folded
    QHash<QString, int> m_byAddress;
    QHash<QString, Unwanted> m_strays;
    quint64 m_stamp = 0;
};

/** @} */

#endif
