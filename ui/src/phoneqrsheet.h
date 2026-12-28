/*
  Q Light Controller Plus - qlcconsole
  phoneqrsheet.h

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

#ifndef PHONEQRSHEET_H
#define PHONEQRSHEET_H

#include <QCoreApplication>
#include <QList>
#include <QRect>
#include <QString>
#include <QStringList>
#include <functional>

#include "qlcui_export.h"

class QPainter;
class QPrinter;
class QWidget;

/** @addtogroup ui UI
 * @{
 */

/**
 * Print Sheets… ▸ QR Codes Only… (Settings ▸ Crew & Phones ▸ Edit…, the Crew and
 * Hazards tabs; PhoneSheetDialog has the page for each person): one
 * printable sheet with every phone's QR in the show -- each crew station's
 * and, with Spotters use their phones on, each spotter's -- labelled with
 * its role and name ("Crew: House", "Spotter: Alex") and the address it
 * opens, in words. The secret is in the code only, never in the words.
 * As many pages as it takes (twelve cards a page at most).
 */
class QLC_UI_EXPORT PhoneQrSheet final
{
    Q_DECLARE_TR_FUNCTIONS(PhoneQrSheet)

public:
    struct Card
    {
        /** In words, on the card: "Crew: House" */
        QString label;
        /** In words, under the code: "http://172.18.2.10:9999/crew" */
        QString address;
        /** What the code says (the address with the pairing secret, or
         *  PhoneWifi::code() on the card that joins the Wi-Fi) */
        QString link;
        bool joinsWifi() const { return link.startsWith(QLatin1String("WIFI:")); }
    };

    /** The most cards on one page */
    static constexpr int kPerPage = 12;
    static int pageCount(int cards);

    /** Page @p pageIndex of @p cards, drawn on @p painter within @p page.
     *  The number of codes drawn. Every string drawn is added to
     *  @p drawn (tests read it: the words, never a secret). */
    static int paintPage(QPainter *painter, const QRect &page, const QList<Card> &cards, int pageIndex,
                         QStringList *drawn = nullptr);

    /** The system's print dialog (a PDF from there), then every page.
     *  False when cancelled or the printer could not start (@p why). */
    static bool print(const QList<Card> &cards, QWidget *parent, QString *why = nullptr);
    /** @p printer set up (Letter, upright, 12 mm margins) and the system's
     *  print dialog asked. False: cancelled. */
    static bool askPrinter(QPrinter *printer, QWidget *parent, const QString &docName, const QString &title);
    /** Tests: answer the print dialog instead of showing it */
    static void setPrintAsker(const std::function<bool(QPrinter *, QWidget *)> &asker);
};

/** @} */

#endif
