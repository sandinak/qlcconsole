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
#include <QRectF>
#include <QStringList>
#include <QWidget>

#include "qlcui_export.h"

class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * What goes where, drawn: the show's universes and its web pages on the
 * left, this computer's connections in the middle, and what they reach (a
 * node, a WLED, a USB box, the phones) on the right. Settings ▸ Network has
 * it at the top.
 *
 * A line is what really happens now: solid while DMX is sent, dashed while
 * it is held (not one of the show's networks, or Teaching), with a cross
 * where there is no way out (a cable out, a USB box unplugged), thin for
 * the web pages. Each says so in words too, so it never hangs on colour.
 *
 * read() makes the model from the show and this computer's connections and
 * draws nothing, so a test asks it directly.
 */
class QLC_UI_EXPORT NetworkPicture final : public QWidget
{
    Q_OBJECT

public:
    enum State { Nothing, Sending, Held, NoWay };

    /** One of this computer's connections, or one the show wants that is
     *  not here */
    struct Card
    {
        QString title;      //!< "Ethernet (en0)", "USB and other hardware", "Not connected"
        QString address;    //!< "10.0.1.20"
        QString network;    //!< "10.0.1.0/24"
        QString wifi;       //!< its Wi-Fi's name, when this computer keeps one
        QString whose;      //!< "The show's network"; with a Wi-Fi, "House Wi-Fi, the show's network"
        State dmx = Nothing;
        bool here = true;
        QString web;        //!< "Web pages: every page"; empty: none served
        QString phones;     //!< who opens them, on the right
        bool join = false;  //!< the QR codes send phones here
        QString tip;
    };
    /** Universes that go the same way: one line of the picture */
    struct Flow
    {
        QString title;      //!< "Universes 1 to 4"
        QString how;        //!< "Art-Net"
        QString to;         //!< "Front truss node"
        QString toHow;      //!< "10.0.1.51"
        QString why;        //!< held, or no way out: the reason
        State state = Sending;
        int card = -1;      //!< which of the cards
    };
    struct Model
    {
        QList<Card> cards;
        QList<Flow> flows;
        QString web;        //!< "Web pages"; empty: they are off
        QString webHow;     //!< "Port 9999"
        QString note;       //!< "Phones join 10.20.0.0/24, which isn't here."
    };

    explicit NetworkPicture(Doc *doc, QWidget *parent = nullptr);

    static Model read(Doc *doc);
    /** Every line of it in words: "Universes 1 to 4 (Art-Net) to Front truss
     *  node through Ethernet (en0): sending." For a screen reader, and tests. */
    static QStringList inWords(const Model &model);
    /** "Universe 5", "Universes 6 and 7", "Universes 1 to 4 and 9" */
    static QString universesText(QList<int> numbers);
    /** A connection's kind in words with its name, "Wi-Fi (en0)" */
    static QString connectionName(const QString &iface, const QString &address);

    const Model &model() const { return m_model; }
    /** Read it again; drawn when something changed */
    void refresh();

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool event(QEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    struct Box
    {
        QRectF rect;
        QString title, detail;
        QString tip;
    };
    struct Placed
    {
        QList<QRectF> cards;
        QList<Box> left, right;         //!< one each a flow
        QList<Box> phones;              //!< one a card; empty rect: none
        QList<qreal> webLine;           //!< where a card's web pages leave it
        Box web;
        QRectF legend, note;
        bool addressBelow = false;      //!< the addresses don't fit beside the names
        qreal height = 0;
    };
    Placed place(qreal width) const;
    void relayout();

private:
    Doc *m_doc;
    Model m_model;
    QStringList m_words;
    Placed m_placed;
};

/** @} */

#endif
