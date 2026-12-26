/*
  Q Light Controller Plus - qlcconsole
  ptouchprinter.h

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

#ifndef PTOUCHPRINTER_H
#define PTOUCHPRINTER_H

#include <QByteArray>
#include <QCoreApplication>
#include <QImage>
#include <QList>
#include <QString>
#include <QThread>

#include <functional>
#include <memory>

#include "qlcui_export.h"

/** @addtogroup ui
 * @{
 */

/**
 * A Brother PT-P710BT (P-touch CUBE Plus) printed to over USB, or over
 * Bluetooth when it is paired with the Mac, with no printer driver: Brother makes none for the Mac, so the printer never shows
 * in the system's print dialog there. The bytes are Brother's published
 * "Raster Command Reference PT-E550W/P750W/P710BT" (v1.02).
 *
 * A label is a black and white picture at 180 dpi: its width runs along the
 * tape, its height across it, centred on what the tape prints.
 */
class QLC_UI_EXPORT PTouch
{
    Q_DECLARE_TR_FUNCTIONS(PTouch)

public:
    /** The way to the printer: USB, Bluetooth, or a test's. Used from one thread. */
    class QLC_UI_EXPORT Link
    {
    public:
        virtual ~Link() {}
        /** False, with @p error in words for the user, when it can't be had. */
        virtual bool open(QString *error) = 0;
        virtual bool write(const QByteArray &bytes) = 0;
        /** What came in, at most @p max bytes; empty when nothing did in @p ms. */
        virtual QByteArray read(int max, int ms) = 0;
        /** False once the printer is gone (unplugged, turned off). */
        virtual bool isThere() = 0;
        virtual void close() = 0;
    };

    /** This computer can print to it without a driver (a Mac). */
    static bool isSupported();
    /** One is on USB and turned on. */
    static bool isConnected();
    /** One is paired over Bluetooth (on or not). Only when the user prints:
     *  the first call makes macOS ask to allow Bluetooth. */
    static bool isPaired();
    /** The way to the one on USB, else to the one paired; null where isSupported() is false. */
    static std::unique_ptr<Link> createLink();
    /** Tests: @p make in place of the USB link, @p connected what
     *  isConnected() says, @p paired isPaired(). A null @p make: never the
     *  real printer, none there. */
    static void setLinkForTest(const std::function<Link *()> &make, bool connected, bool paired = false);

    /** Dots an inch, both ways. */
    static constexpr int kDpi = 180;
    /** Dots across what a tape @p tapeMm wide prints (6: 32, 9: 50, 12: 70, 18: 112, 24: 128); 0: not a tape it takes. */
    static int printDots(int tapeMm);
    /** The dot of the 128 on the head the print starts at. */
    static int firstDot(int tapeMm);

    /** The 32 bytes the printer answers with. */
    struct Status
    {
        bool valid = false;
        int errors = 0;             //!< error information 1, and 2 in the high byte
        int tapeMm = 0;             //!< 0: no tape (or the cover is open)
        int tapeType = 0;
        int type = 0;               //!< StatusType
    };
    enum StatusType { Reply = 0, Completed = 1, Error = 2, TurnedOff = 4, Notification = 5, PhaseChange = 6 };
    static Status parseStatus(const QByteArray &bytes);
    /** Why @p status can't print labels made for @p tapeMm, in words; empty when it can. */
    static QString problem(const Status &status, int tapeMm);

    /** Clears whatever the printer was half way through, and asks for its status. */
    static QByteArray statusRequest();
    /** One page: its settings, a line of dots at a time, and its end (@p last: fed out and cut).
     *  @p tapeType: what the printer said it has in (Status::tapeType). */
    static QByteArray page(const QImage &label, int tapeMm, int tapeType, bool first, bool last);

    /** Prints @p labels, cut after each, one page at a time as the printer
     *  says it is done. Takes seconds a label: call it off the GUI thread
     *  (PTouchJob). False, with @p error in words, when it stops; @p stop
     *  is asked between waits. @p done: labels that came out. */
    static bool print(Link *link, const QList<QImage> &labels, int tapeMm, QString *error,
                      const std::function<bool()> &stop = nullptr, int *done = nullptr,
                      int replyMs = 5000, int printMs = 60000);
};

/**
 * One print, on its own thread, so the show's windows go on while the tape
 * runs. It outlives the dialog that started it and deletes itself.
 */
class QLC_UI_EXPORT PTouchJob final : public QThread
{
    Q_OBJECT

public:
    /** Starts printing. One at a time: null when a job is still running.
     *  @p listen gets the job before it runs, to connect to printed(): a
     *  printer in use is said at once, before a later connect. */
    static PTouchJob *start(const QList<QImage> &labels, int tapeMm,
                            const std::function<void(PTouchJob *)> &listen = nullptr);
    static bool isPrinting();
    /** How it went, once finished() (another may start then). */
    bool isOk() const { return m_ok; }
    QString message() const { return m_message; }

signals:
    /** @p ok, or why not in @p message (words for the user). */
    void printed(bool ok, const QString &message);

protected:
    void run() override;

private:
    PTouchJob(const QList<QImage> &labels, int tapeMm);

    QList<QImage> m_labels;
    int m_tapeMm;
    bool m_ok = false;
    QString m_message;
};

class QWidget;
class QLabel;

/** What both label dialogs do with a P-touch: ask, print, say how it went. */
namespace PTouchUi
{
    enum Answer
    {
        Printing,           //!< started, or already running
        SaveInstead,        //!< the user wants the file
        SystemDialog,       //!< the user wants another printer
        Cancelled
    };
    /** Prints @p labels on the P-touch: asks first (how many, on what
     *  tape), and, with none on USB or paired, says how to connect it, or to use
     *  P-touch Editor with @p saveText ("Save PNGs…"). Progress and the end
     *  go on @p status. @p lead: said first in the box ("Load 9 mm tape…").
     *  @p done: how it went, once it has, on the GUI thread. */
    QLC_UI_EXPORT Answer print(QWidget *parent, const QList<QImage> &labels, int tapeMm,
                               const QString &saveText, QLabel *status, const QString &lead = QString(),
                               const std::function<void(bool, const QString &)> &done = nullptr);
}

/** @} */

#endif
