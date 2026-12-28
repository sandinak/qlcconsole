/*
  Q Light Controller Plus - qlcconsole
  phonesheetdialog.h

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

#ifndef PHONESHEETDIALOG_H
#define PHONESHEETDIALOG_H

#include <QCoreApplication>
#include <QDialog>
#include <QHash>
#include <QList>
#include <functional>

#include "phonesheet.h"
#include "phonewifi.h"
#include "qlcui_export.h"

class QLineEdit;
class QPainter;
class QLabel;
class QPushButton;
class QTableWidget;
class QTextDocument;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/** One person's sheet and what their phone needs */
struct PhoneSheetPage
{
    PhoneSheet sheet;
    QString show;       //!< the production, in words
    QString address;    //!< in words: "http://172.18.2.10:9999/spotter"
    QString link;       //!< what the QR says (with the pairing secret)
    QString pin;        //!< the crew PIN; empty: a line to write it on
    PhoneWifi wifi;     //!< the Wi-Fi to join first; unset: a line to write it on
};

/**
 * The page a phone user is handed: their QR and PIN, what they do, and
 * the cues to watch for, on as many Letter pages as the cues need. The
 * pairing secret is in the QR only, never in the words. With the Wi-Fi's
 * name known (PhoneWifi), its code is beside theirs, the two numbered in
 * the order they are scanned; its password is in the code only too.
 */
class QLC_UI_EXPORT PhoneSheetPrint final
{
    Q_DECLARE_TR_FUNCTIONS(PhoneSheetPrint)

public:
    /** The page body as laid out, in pixels at 96 an inch */
    enum { kWidth = 710, kHeight = 930, kFooter = 30 };

    /** @p page's text, its QR in it. The caller owns it. */
    static QTextDocument *document(const PhoneSheetPage &page);
    static int pageCount(const PhoneSheetPage &page);
    /** Page @p index of @p page on @p painter within @p area */
    static void paint(QPainter *painter, const QRect &area, const PhoneSheetPage &page, int index);
    /** The system's print dialog (a PDF from there), then every page of
     *  everyone. False when cancelled or the printer did not start (@p why). */
    static bool print(const QList<PhoneSheetPage> &pages, QWidget *parent, QString *why = nullptr);
};

/**
 * Print Sheets… (Hazards & Crew, both tabs): who
 * gets a sheet, what each of them does in the operator's words (kept with
 * the show), and the crew PIN to print. The PIN is kept hashed, so it is
 * typed here unless it was set in this window. The show's own PIN is never
 * printed: it works GO from a phone and opens Design.
 */
class QLC_UI_EXPORT PhoneSheetDialog final : public QDialog
{
    Q_OBJECT

public:
    /** @p pages: everyone with a phone, their PIN not filled in.
     *  @p pin: the crew PIN, when known */
    PhoneSheetDialog(Doc *doc, const QList<PhoneSheetPage> &pages, const QString &pin, QWidget *parent = nullptr);

    enum Choice { Nothing, Sheets, Codes };
    /** What was pressed: a sheet each, or every QR code on one sheet */
    Choice choice() const { return m_choice; }
    /** The sheets ticked, with the jobs and the PIN as typed */
    QList<PhoneSheetPage> chosen() const;
    /** The jobs that were changed: PhoneSheet::key() -> the words */
    QHash<QString, QString> changedJobs() const;

    /** Set Crew PIN…, shown while the show has none: asks for one, sets it
     *  and returns it (empty: cancelled) */
    void setPinSetter(const std::function<QString()> &setter);

    /** Tests: run in place of exec() */
    static void setRunner(const std::function<void(PhoneSheetDialog *)> &runner);
    static void run(PhoneSheetDialog *dialog);

    QTableWidget *table() const { return m_table; }
    QLineEdit *pinEdit() const { return m_pin; }
    QLabel *pinNote() const { return m_pinNote; }
    /** Which Wi-Fi is on the sheets, or that there is none */
    QLabel *wifiNote() const { return m_wifiNote; }
    QPushButton *printButton() const { return m_print; }
    QPushButton *codesButton() const { return m_codes; }

private:
    void refresh();

private:
    Doc *m_doc;
    QList<PhoneSheetPage> m_pages;
    PhoneWifi m_wifi;
    QLabel *m_wifiNote = nullptr;
    std::function<QString()> m_pinSetter;
    Choice m_choice = Nothing;
    QTableWidget *m_table = nullptr;
    QLineEdit *m_pin = nullptr;
    QLabel *m_pinNote = nullptr;
    QPushButton *m_setPin = nullptr;
    QPushButton *m_print = nullptr;
    QPushButton *m_codes = nullptr;
};

/** @} */

#endif
