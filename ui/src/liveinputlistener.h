/*
  Q Light Controller Plus
  liveinputlistener.h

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

#ifndef LIVEINPUTLISTENER_H
#define LIVEINPUTLISTENER_H

#include <QElapsedTimer>
#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>

#include "qlcui_export.h"

class QUdpSocket;
class QTimer;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * The live inputs' way in (docs/design/LIVE_INPUTS.md): numbers other apps
 * send by OSC, on a UDP port of its own, handed to the show's LiveInputs.
 * The settings are this computer's (QSettings "liveinputs/..."): off until
 * turned on, and then heard from this computer only until one of its
 * networks is picked.
 *
 * What comes from any other network is not read, only counted, so the page
 * can say so. Nothing is ever sent back.
 */
class QLC_UI_EXPORT LiveInputListener final : public QObject
{
    Q_OBJECT

public:
    explicit LiveInputListener(Doc *doc, QObject *parent = nullptr);
    ~LiveInputListener() override;

    /** Beside Show control's 53100: QLab itself has 53000 and 53001. */
    static constexpr int DefaultPort = 53200;

    static bool isOn();
    static int port();
    /** The network it hears ("192.168.20.0/24"); empty: this computer only. */
    static QString from();

    /** The IPv4 networks this computer is on now, without its own loopback
     *  and what has no network to it (a VPN's single address). */
    struct Network
    {
        QString network;        ///< "192.168.20.0/24"
        QString address;        ///< this computer's address there
        QString line;           ///< the system's name for it, "en0"
        int index = 0;          ///< and its number
    };
    static QList<Network> networks();

    /** Saved and in effect at once. */
    void setOn(bool on);
    void setPort(int port);
    void setFrom(const QString &network);
    /** Reads the settings and listens (or stops) to match. */
    void apply();

    enum State
    {
        Off,
        Listening,
        Away,           ///< listening, and the network picked isn't there
        Failed          ///< the port can't be had
    };
    State state() const { return m_state; }
    /** The state in words. */
    QString status() const { return m_status; }
    /** What came last that was not taken, and why; empty: nothing. */
    QString refused() const { return m_refused; }
    /** How many of the show's rows are heard. */
    int heardCount() const { return m_heard; }

signals:
    void settingsChanged();
    void statusChanged();
    /** heardCount() is another. */
    void heardChanged();

private slots:
    void slotReadyRead();
    /** Once a second while it listens: is the network still there, who is
     *  still heard. */
    void slotLook();
    /** The rows, or whose mic one is, changed. */
    void slotListChanged();

private:
    /** Whether a datagram from @p sender, on the line numbered @p line
     *  (0: not said), is to be read. */
    bool isWanted(const QHostAddress &sender, int line);
    void readNetworks();
    /** Listens as the settings say, and how that stands. */
    void look();
    void setState(State state, const QString &status);
    void refuse(const QHostAddress &sender, const QString &why);
    /** The footer's word when the show follows live inputs and has none. */
    void sayInFooter();

    Doc *m_doc;
    QUdpSocket *m_socket;
    QTimer *m_look;
    State m_state = Off;
    QString m_status;
    QString m_refused;
    int m_heard = 0;
    QString m_from;             ///< from() as last read
    QSet<int> m_lines;          ///< the numbers of the lines on it
    QSet<int> m_ownLines;       ///< the loopback's
    QElapsedTimer m_linesRead;
    int m_quietLooks = 0;       ///< looks in a row with nobody heard
};

/** @} */

#endif
