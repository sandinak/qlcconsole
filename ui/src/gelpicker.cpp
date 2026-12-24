/*
  Q Light Controller Plus
  gelpicker.cpp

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

#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPixmap>
#include <QStringListModel>
#include <QVBoxLayout>

#include "colourmatch.h"
#include "gellibrary.h"
#include "gelpicker.h"

static const int kSourceRole = Qt::UserRole + 1;

static QIcon swatchIcon(const QColor &c)
{
    QPixmap px(44, 32);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor(0, 0, 0, 90));
    p.setBrush(c);
    p.drawRoundedRect(QRectF(0.5, 0.5, 43, 31), 4, 4);
    return QIcon(px);
}

GelPicker::GelPicker(QWidget *parent, const QString &current)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("gelPicker"));
    setWindowTitle(tr("Gels and Whites"));
    QVBoxLayout *v = new QVBoxLayout(this);

    QHBoxLayout *top = new QHBoxLayout();
    m_book = new QComboBox(this);
    m_book->setObjectName(QStringLiteral("gelPickerBook"));
    m_book->addItem(tr("Every book"), QString());
    for (const QString &b : GelLibrary::brands())
        m_book->addItem(b, b);
    m_book->addItem(tr("Whites by temperature"), QStringLiteral("K"));
    top->addWidget(m_book);
    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("gelPickerSearch"));
    m_search->setPlaceholderText(tr("Number or name: 201, R80, \"lavender\""));
    m_search->setClearButtonEnabled(true);
    top->addWidget(m_search, 1);
    v->addLayout(top);

    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("gelPickerList"));
    m_list->setViewMode(QListView::IconMode);
    m_list->setResizeMode(QListView::Adjust);
    m_list->setMovement(QListView::Static);
    m_list->setUniformItemSizes(true);
    m_list->setIconSize(QSize(44, 32));
    m_list->setGridSize(QSize(112, 78));
    m_list->setWordWrap(true);
    m_list->setMinimumSize(560, 360);
    v->addWidget(m_list, 1);

    QLabel *note = new QLabel(tr("A gel is the colour it makes of a tungsten lamp. Each light makes it "
                                 "as near as its own LEDs can; colour wheels take the nearest slot."), this);
    note->setWordWrap(true);
    note->setStyleSheet(QStringLiteral("color: palette(mid);"));
    v->addWidget(note);

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(bb);

    connect(m_book, &QComboBox::currentIndexChanged, this, [this]() { fill(); });
    connect(m_search, &QLineEdit::textChanged, this, [this]() { fill(); });
    connect(m_list, &QListWidget::itemActivated, this, [this](QListWidgetItem *it) { pick(it); });
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) { pick(it); });

    // Open on the book of what is set now ("L201": Lee), the whites for a K.
    if (ColourMatch::isKelvin(current))
        m_book->setCurrentIndex(m_book->findData(QStringLiteral("K")));
    else
    {
        const GelLibrary::Gel g = GelLibrary::find(current);
        if (g.isValid())
            m_book->setCurrentIndex(qMax(0, m_book->findData(g.brand)));
    }
    fill();
    if (!current.isEmpty())
        for (int i = 0; i < m_list->count(); ++i)
            if (m_list->item(i)->data(kSourceRole).toString().compare(current, Qt::CaseInsensitive) == 0)
            {
                m_list->setCurrentRow(i);
                m_list->scrollToItem(m_list->item(i), QAbstractItemView::PositionAtCenter);
            }
    m_search->setFocus();
}

QList<int> GelPicker::whites()
{
    return { 2700, 3200, 4300, 5600, 6500 };
}

void GelPicker::fill()
{
    m_list->clear();
    const QString book = m_book->currentData().toString();
    const QString text = m_search->text().trimmed();

    if (book.isEmpty() || book == QLatin1String("K"))
    {
        QList<int> ks = whites();
        double typed = 0.0;
        if (ColourMatch::isKelvin(text, &typed) && !ks.contains(qRound(typed)))
            ks.prepend(qRound(typed));
        for (int k : ks)
        {
            const QString label = QStringLiteral("%1 K").arg(k);
            if (!text.isEmpty() && !label.contains(text, Qt::CaseInsensitive)
                && !(ColourMatch::isKelvin(text) && qRound(typed) == k))
                continue;
            QListWidgetItem *it = new QListWidgetItem(
                swatchIcon(ColourMatch::xyToRgb(ColourMatch::kelvinToXy(k))), label, m_list);
            it->setData(kSourceRole, QStringLiteral("%1K").arg(k));
            it->setToolTip(tr("White at %1 K").arg(k));
        }
        if (book == QLatin1String("K"))
            return;
    }

    const QList<GelLibrary::Gel> gels = text.isEmpty() ? GelLibrary::all() : GelLibrary::search(text, 2000);
    for (const GelLibrary::Gel &g : gels)
    {
        if (!book.isEmpty() && g.brand != book)
            continue;
        QListWidgetItem *it = new QListWidgetItem(swatchIcon(g.swatch()),
                                                  g.code + QLatin1Char('\n') + g.name, m_list);
        it->setData(kSourceRole, g.code);
        it->setToolTip(tr("%1 %2 — %3, %4% transmission").arg(g.brand, g.code, g.name)
                           .arg(g.transmission, 0, 'f', 1));
    }
}

void GelPicker::pick(QListWidgetItem *item)
{
    if (item == nullptr)
        return;
    m_source = item->data(kSourceRole).toString();
    accept();
}

QCompleter *GelPicker::makeCompleter(QObject *parent)
{
    QStringList words;
    for (int k : whites())
        words << QStringLiteral("%1K").arg(k);
    for (const GelLibrary::Gel &g : GelLibrary::all())
        words << g.label();
    QCompleter *c = new QCompleter(new QStringListModel(words, parent), parent);
    c->setCaseSensitivity(Qt::CaseInsensitive);
    c->setFilterMode(Qt::MatchContains);
    c->setMaxVisibleItems(12);
    return c;
}

QString GelPicker::sourceFromText(const QString &text)
{
    QString canonical;
    if (ColourMatch::parseSource(text, &canonical).isValid())
        return canonical;
    // A completer line: "L201 Full C.T. Blue".
    const QString first = text.trimmed().section(QLatin1Char(' '), 0, 0);
    if (ColourMatch::parseSource(first, &canonical).isValid())
        return canonical;
    return QString();
}
