/*
  Q Light Controller Plus - qlcconsole
  phoneqrsheet.cpp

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

#include <QPainter>
#include <QPrintDialog>
#include <QPrinter>

#include "phoneqrsheet.h"
#include "qrencoder.h"

namespace
{
std::function<bool(QPrinter *, QWidget *)> s_asker;

void text(QPainter *painter, const QRect &r, int flags, const QString &s, QStringList *drawn)
{
    painter->drawText(r, flags, s);
    if (drawn != nullptr)
        drawn->append(s);
}
}

void PhoneQrSheet::setPrintAsker(const std::function<bool(QPrinter *, QWidget *)> &asker)
{
    s_asker = asker;
}

int PhoneQrSheet::pageCount(int cards)
{
    return qMax(1, (cards + kPerPage - 1) / kPerPage);
}

int PhoneQrSheet::paintPage(QPainter *painter, const QRect &page, const QList<Card> &cards, int pageIndex,
                            QStringList *drawn)
{
    const int first = pageIndex * kPerPage;
    const int n = qBound(0, int(cards.size()) - first, int(kPerPage));
    painter->save();
    painter->fillRect(page, Qt::white);
    painter->setPen(Qt::black);
    QFont title = painter->font();
    title.setPixelSize(qMax(10, page.height() / 45));
    title.setBold(true);
    painter->setFont(title);
    const int headH = page.height() / 12;
    const int pages = pageCount(int(cards.size()));
    text(painter, QRect(page.left(), page.top(), page.width(), headH / 2), Qt::AlignLeft | Qt::AlignVCenter,
         pages > 1 ? tr("Phone QR codes (page %1 of %2)").arg(pageIndex + 1).arg(pages) : tr("Phone QR codes"),
         drawn);
    QFont small = title;
    small.setBold(false);
    small.setPixelSize(qMax(8, page.height() / 70));
    painter->setFont(small);
    text(painter, QRect(page.left(), page.top() + headH / 2, page.width(), headH / 2),
         Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
         (!cards.isEmpty() && cards.first().joinsWifi() ? tr("Scan the Wi-Fi code first and join it. ") : QString())
             + tr("Scan your own code with the phone camera. The page then asks for the crew PIN. Keep your card to yourself: it pairs the phone to your role."),
         drawn);
    const QRect grid(page.left(), page.top() + headH, page.width(), page.height() - headH);
    const int cols = n > 6 ? 3 : 2;
    const int rows = n > 6 ? 4 : qMax(1, (n + cols - 1) / cols);
    const int cw = grid.width() / cols, ch = qMin(grid.height() / rows, cw * 5 / 4);
    int drawnCodes = 0;
    for (int i = 0; i < n; ++i)
    {
        const Card &c = cards.at(first + i);
        const QRect card(grid.left() + (i % cols) * cw, grid.top() + (i / cols) * ch, cw, ch);
        painter->setPen(QPen(Qt::black, 1, Qt::DashLine));
        painter->drawRect(card.adjusted(2, 2, -2, -2));
        painter->setPen(Qt::black);
        QFont nameFont = small;
        nameFont.setBold(true);
        nameFont.setPixelSize(qMax(10, ch / 11));
        painter->setFont(nameFont);
        const int nameH = painter->fontMetrics().height() + 4;
        text(painter, QRect(card.left() + 6, card.top() + 4, card.width() - 12, nameH),
             Qt::AlignCenter | Qt::TextSingleLine, c.label, drawn);
        int size = 0;
        const QVector<quint8> m = c.link.isEmpty() ? QVector<quint8>() : QrEncoder::encode(c.link, &size);
        painter->setFont(small);
        const int addrH = painter->fontMetrics().height() + 2;
        const QRect area(card.left() + 8, card.top() + 4 + nameH, card.width() - 16,
                         card.height() - nameH - addrH - 10);
        if (!m.isEmpty())
        {
            const int quiet = 4;
            const qreal mod = qMin(area.width(), area.height()) / qreal(size + 2 * quiet);
            const qreal side = mod * (size + 2 * quiet);
            const qreal x0 = area.left() + (area.width() - side) / 2, y0 = area.top() + (area.height() - side) / 2;
            painter->fillRect(QRectF(x0, y0, side, side), Qt::white);
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x)
                    if (m[y * size + x])
                        painter->fillRect(QRectF(x0 + (x + quiet) * mod, y0 + (y + quiet) * mod, mod + 0.5, mod + 0.5),
                                          Qt::black);
            ++drawnCodes;
        }
        text(painter, QRect(card.left() + 4, card.bottom() - addrH - 4, card.width() - 8, addrH),
             Qt::AlignCenter | Qt::TextSingleLine, c.address, drawn);
    }
    painter->restore();
    return drawnCodes;
}

bool PhoneQrSheet::askPrinter(QPrinter *printer, QWidget *parent, const QString &docName, const QString &title)
{
    printer->setDocName(docName);
    printer->setPageSize(QPageSize(QPageSize::Letter));
    printer->setPageOrientation(QPageLayout::Portrait);
    printer->setPageMargins(QMarginsF(12, 12, 12, 12), QPageLayout::Millimeter);
    if (s_asker)
        return s_asker(printer, parent);
    QPrintDialog dlg(printer, parent);
    dlg.setWindowTitle(title);
    return dlg.exec() == QDialog::Accepted;
}

bool PhoneQrSheet::print(const QList<Card> &cards, QWidget *parent, QString *why)
{
    QPrinter printer(QPrinter::HighResolution);
    if (!askPrinter(&printer, parent, tr("Phone QR codes"), tr("Print QR Codes")))
        return false;
    QPainter painter(&printer);
    if (!painter.isActive())
    {
        if (why != nullptr)
            *why = tr("Could not print: the printer did not start.");
        return false;
    }
    const int pages = pageCount(int(cards.size()));
    for (int p = 0; p < pages; ++p)
    {
        if (p > 0)
            printer.newPage();
        paintPage(&painter, printer.pageRect(QPrinter::DevicePixel).toRect(), cards, p);
    }
    return true;
}
