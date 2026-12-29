/*
  qlcconsole
  networkpicture.h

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

#ifndef NETWORKPICTURE_H
#define NETWORKPICTURE_H

#include <QList>
#include <QPair>
#include <QStringList>
#include <QWidget>

#include "qlcui_export.h"

class QLabel;
class QVBoxLayout;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * The networks this computer is on, drawn: the computer on the left, a line
 * to each network, and on each what it is (the show's or not), whether DMX
 * goes out there and whether phones open the web pages there. Settings ▸
 * Network has it at the top. The devices on them are Connections' and are
 * not here, nor is what goes out by USB.
 *
 * A line is what really happens now: solid while DMX is sent, dashed while
 * it is held (not one of the show's networks, or Teaching), with a cross
 * where a network the show needs isn't here, thin where no DMX goes. Each
 * says so in words too, so it never hangs on colour.
 *
 * What it says about DMX and about the web pages is a row to press: it
 * opens the setting that decides it.
 *
 * read() makes the model from the show and this computer's connections and
 * draws nothing, so a test asks it directly.
 */
class QLC_UI_EXPORT NetworkPicture final : public QWidget
{
    Q_OBJECT

public:
    enum State { Nothing, Sending, Held, NoWay };

    /** How this computer is on a network */
    struct Connection
    {
        QString iface;              //!< "en0"
        QString name;               //!< "Ethernet (en0)"
        QString address;            //!< "10.0.1.20"
    };

    /** One network: one this computer is on, or one the show's DMX needs
     *  that is not here */
    struct Network
    {
        QString network;            //!< "10.0.1.0/24"
        QString wifi;               //!< its Wi-Fi's name, when this computer keeps one
        bool shows = false;         //!< one of the show's networks
        bool here = true;
        QList<Connection> connections;
        bool off = false;           //!< this computer sends no DMX on any of them
        QList<int> sending;         //!< the universes (from 1) that go out here,
        QList<int> held;            //!< ...that would, and are held,
        QList<int> noWay;           //!< ...that have no way out
        QString why;                //!< held, or no way out: the reason
        QString web;                //!< "Web pages: every page"; empty: none served
        bool join = false;          //!< the QR codes send phones here
        QString joinAddress;        //!< "http://10.0.1.20:9999", when they do

        /** What its line shows: one universe of many still goes out */
        State dmx() const;
    };
    struct Model
    {
        QList<Network> networks;    //!< those DMX goes out on first, a missing one last
        bool showHasNetworks = false;
        QString note;               //!< "Phones join 10.20.0.0/24, which isn't here."
    };

    explicit NetworkPicture(Doc *doc, QWidget *parent = nullptr);

    static Model read(Doc *doc);
    /** Every network of it in words, for a screen reader and tests: "The
     *  show's network, 10.0.1.0/24: Ethernet (en0), 10.0.1.20. DMX: sending
     *  4 universes (Universes 1 to 4)." */
    static QStringList inWords(const Model &model);
    /** "Universe 5", "Universes 6 and 7", "Universes 1 to 4 and 9" */
    static QString universesText(QList<int> numbers);
    /** A connection's kind in words with its name, "Wi-Fi (en0)" */
    static QString connectionName(const QString &iface, const QString &address);

    const Model &model() const { return m_model; }
    /** Read it again; drawn when something changed */
    void refresh();

signals:
    /** Its DMX row was pressed: show what decides it */
    void dmxPressed(const QString &network);
    /** Its web pages row was pressed */
    void webPressed(const QString &network);

protected:
    void paintEvent(QPaintEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void rebuild();
    /** How wide the computer and its lines are, left of the networks */
    int computerWidth() const;
    int lineWidth() const;

private:
    Doc *m_doc;
    Model m_model;
    QStringList m_words;
    QVBoxLayout *m_cardLayout;
    QList<QWidget *> m_cards;       //!< one a network
    QLabel *m_note;
};

/** @} */

#endif
