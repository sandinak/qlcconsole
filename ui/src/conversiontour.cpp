/*
  Q Light Controller Plus
  conversiontour.cpp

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

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPushButton>
#include <QTabWidget>
#include <QFileInfo>
#include <QSettings>
#include <QPainter>
#include <QTabBar>
#include <QLabel>
#include <QTimer>
#include <QEvent>

#include "conversiontour.h"
#include "showtreecontroller.h"
#include "showembedding.h"
#include "showconverter.h"
#include "fixturegroup.h"
#include "itemicons.h"
#include "doc.h"

namespace
{
/** "1 fixture", "12 fixtures": tr()'s %n reads "fixture(s)" in English. */
QString counted(int n, const QString &one, const QString &many)
{
    return n == 1 ? one : many.arg(n);
}

/** Outlines round the marked tabs, over the bar; clicks go through. Looked
 *  up as they are painted, so tabs that move keep their marks. */
class TabMarks final : public QWidget
{
public:
    TabMarks(QTabBar *bar, ConversionTour *tour) : QWidget(bar), m_bar(bar), m_tour(tour)
    {
        setObjectName(QStringLiteral("conversionTabMarks"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        // The orange of the Help's own callouts: it reads on every theme.
        p.setPen(QPen(QColor(255, 138, 31), 2));
        const QStringList marked = m_tour->markedTabs();
        for (int i = 0; i < m_bar->count(); ++i)
            if (marked.contains(m_bar->tabData(i).toString()))
                p.drawRoundedRect(QRectF(m_bar->tabRect(i)).adjusted(2, 2, -2, -2), 4, 4);
    }

private:
    QTabBar *m_bar;
    ConversionTour *m_tour;
};
}

ConversionTour::ConversionTour(QTabWidget *tabs, QWidget *parent)
    : QFrame(parent)
    , m_tabs(tabs)
{
    setObjectName(QStringLiteral("conversionTour"));
    // Over a tab's own lists and panes: an edge that tells it from them.
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(QStringLiteral("#conversionTour { background: palette(base); border: 2px solid palette(highlight); "
                                 "border-radius: 6px; }"));
    setFocusPolicy(Qt::NoFocus);

    QVBoxLayout *lay = new QVBoxLayout(this);
    lay->setContentsMargins(16, 12, 16, 12);
    lay->setSpacing(8);

    auto label = [this, lay](const QString &name) {
        QLabel *l = new QLabel(this);
        l->setObjectName(name);
        l->setWordWrap(true);
        l->setTextFormat(Qt::RichText);
        lay->addWidget(l);
        return l;
    };
    m_count = label(QStringLiteral("conversionCount"));
    m_title = label(QStringLiteral("conversionTitle"));
    QFont f = m_title->font();
    f.setBold(true);
    f.setPointSizeF(f.pointSizeF() * 1.25);
    m_title->setFont(f);
    m_text = label(QStringLiteral("conversionText"));

    /* One group, its icon in Classic QLC+ and here. */
    m_icons = new QFrame(this);
    m_icons->setObjectName(QStringLiteral("conversionIcons"));
    m_icons->setFrameShape(QFrame::StyledPanel);
    QHBoxLayout *icons = new QHBoxLayout(m_icons);
    icons->setSpacing(12);
    auto icon = [this, icons](const QString &name, const QString &under) {
        QVBoxLayout *col = new QVBoxLayout;
        QLabel *picture = new QLabel(m_icons);
        picture->setObjectName(name);
        picture->setAlignment(Qt::AlignCenter);
        col->addWidget(picture);
        QLabel *words = new QLabel(under, m_icons);
        words->setAlignment(Qt::AlignCenter);
        col->addWidget(words);
        icons->addLayout(col);
        return picture;
    };
    m_before = icon(QStringLiteral("conversionIconBefore"), tr("Classic QLC+"));
    icons->addWidget(new QLabel(QStringLiteral("→"), m_icons));
    m_after = icon(QStringLiteral("conversionIconAfter"), tr("qlcconsole"));
    m_group = new QLabel(m_icons);
    m_group->setObjectName(QStringLiteral("conversionGroup"));
    m_group->setWordWrap(true);
    m_group->setTextFormat(Qt::PlainText);
    icons->addWidget(m_group, 1);
    lay->addWidget(m_icons);
    {
        QHBoxLayout *line = new QHBoxLayout;
        line->setSpacing(10);
        m_moreIcon = new QLabel(this);
        m_moreIcon->setObjectName(QStringLiteral("conversionMoreIcon"));
        m_more = label(QStringLiteral("conversionMore"));
        lay->removeWidget(m_more);
        line->addWidget(m_moreIcon);
        line->addWidget(m_more, 1);
        lay->addLayout(line);
    }

    QHBoxLayout *row = new QHBoxLayout;
    auto button = [this](const QString &name, const QString &words) {
        QPushButton *b = new QPushButton(words, this);
        b->setObjectName(name);
        b->setFocusPolicy(Qt::NoFocus);     // the keyboard stays with the work
        return b;
    };
    m_skip = button(QStringLiteral("conversionSkip"), tr("Skip"));
    m_skip->setToolTip(tr("Put this away. Help ▸ Coming from QLC+ 4 shows it again."));
    m_back = button(QStringLiteral("conversionBack"), tr("Back"));
    m_next = button(QStringLiteral("conversionNext"), tr("Next"));
    row->addWidget(m_skip);
    row->addStretch(1);
    row->addWidget(m_back);
    row->addWidget(m_next);
    lay->addLayout(row);
    connect(m_skip, &QPushButton::clicked, this, &ConversionTour::skip);
    connect(m_back, &QPushButton::clicked, this, &ConversionTour::back);
    connect(m_next, &QPushButton::clicked, this, &ConversionTour::next);

    m_timer = new QTimer(this);
    m_timer->setInterval(500);
    connect(m_timer, &QTimer::timeout, this, &ConversionTour::check);

    m_marks = new TabMarks(tabs->tabBar(), this);
    tabs->tabBar()->installEventFilter(this);
    parent->installEventFilter(this);
    hide();
}

/*****************************************************************************
 * The steps
 *****************************************************************************/

QList<ConversionTour::Step> ConversionTour::stepsFor(Doc *doc, const QString &qlccFile, const QString &qxwFile)
{
    QList<Step> out;
    if (doc == nullptr)
        return out;
    auto name = [](const QString &file) {
        return QStringLiteral("<b>%1</b>").arg(QFileInfo(file).fileName().toHtmlEscaped());
    };

    // 1. The show itself.
    {
        Step s;
        s.title = tr("Your show is all here");
        s.text = tr("%1, %2, %3 and your Virtual Console. Changing the view changes the tabs, not the show.")
                     .arg(counted(int(doc->fixtures().size()), tr("1 fixture"), tr("%1 fixtures")),
                          counted(int(doc->fixtureGroups().size()), tr("1 fixture group"), tr("%1 fixture groups")),
                          counted(int(doc->functions().size()), tr("1 function"), tr("%1 functions")));
        if (!qlccFile.isEmpty())
        {
            // What the save put in the file (ShowEmbedding::collect()): not
            // the definitions that ship with the app.
            int own = 0;
            foreach (const ShowEmbedding::Item &item, doc->showEmbedding()->items())
                if (item.kind == ShowEmbedding::FixtureDefinition)
                    ++own;
            s.text += QLatin1Char(' ');
            s.text += own > 0
                ? tr("%1 also carries %2 not in the app's own library, so it opens complete on another "
                     "computer.").arg(name(qlccFile), counted(own, tr("the 1 fixture definition that is"),
                                                              tr("the %1 fixture definitions that are")))
                : tr("%1 also carries any fixture definition you add yourself, so it opens complete on "
                     "another computer.").arg(name(qlccFile));
        }
        if (!qxwFile.isEmpty())
            s.text += QLatin1Char(' ') + tr("%1 is still there for QLC+ 4.").arg(name(qxwFile));
        s.open = tr("Fixtures");
        out << s;
    }
    // 2. The tabs that have another name, and the two that are put away.
    {
        Step s;
        s.title = tr("Some tabs have new names");
        s.text = tr("<b>Inputs/Outputs</b> is <b>Connections</b>, and <b>Shows</b> is <b>Timeline</b>. "
                    "<b>Functions</b> and <b>Simple Desk</b> are in the <b>Window</b> menu.");
        s.open = tr("Connections");
        s.tabs = QStringList { tr("Connections"), tr("Shows") };
        out << s;
    }
    // 3. Fixture groups, and the other kind of group.
    {
        Step s;
        s.title = tr("Fixture groups work the same");
        s.text = tr("Only the icon is new.");
        const QList<FixtureGroup *> groups = doc->fixtureGroups();
        const FixtureGroup *shown = nullptr;
        for (const FixtureGroup *g : groups)
            if (shown == nullptr && !g->fixtureList().isEmpty())
                shown = g;
        s.before = QIcon(QStringLiteral(":/group.png"));
        s.after = ItemIcons::groupIcon(doc, shown);
        s.group = shown != nullptr ? shown->name() : tr("A fixture group");
        s.moreIcon = ItemIcons::stageGroupIcon();
        s.more = tr("<b>Stage Groups</b> are new: they place things together on the plot in the "
                    "<b>Lighting Studio</b>.");
        s.open = tr("Fixtures");
        s.tabs = QStringList { tr("Fixtures"), tr("Lighting Studio") };
        out << s;
    }
    // 4. Cue lists: made already, to be made, or neither.
    {
        Step s;
        s.title = tr("Cue lists live in the Show Tree");
        int lists = 0;
        if (doc->showTree() != nullptr)
            for (const ShowTree::Production &p : doc->showTree()->productions())
                lists += int(p.lists.size());
        const int chasers = int(ShowConverter::cueListChasers(doc).size());
        if (lists > 0)
            s.text = counted(lists, tr("Your cue list is there."), tr("Your %1 cue lists are there."));
        if (chasers > 0)
            s.text += (s.text.isEmpty() ? QString() : QStringLiteral(" "))
                + counted(chasers,
                          tr("1 chaser can become a cue list. It keeps playing as it is until you choose "
                             "<b>File ▸ Upgrade This Show…</b>"),
                          tr("%1 chasers can become cue lists. They keep playing as they are until you choose "
                             "<b>File ▸ Upgrade This Show…</b>"));
        if (s.text.isEmpty())
            s.text = tr("Start one with <b>+ Production</b>. Your scenes and chasers keep playing as they are.");
        s.open = tr("Show Tree");
        s.tabs = QStringList { tr("Show Tree") };
        out << s;
    }
    // 5. Running it, and the way back.
    {
        Step s;
        s.title = tr("Run the show from Run");
        s.text = tr("<b>GO</b> is %1 from any tab. To go back to the QLC+ tabs, choose "
                    "<b>View ▸ Workspace ▸ Classic QLC+</b>.")
                     .arg(QKeySequence(Qt::CTRL | Qt::Key_Return).toString(QKeySequence::NativeText));
        s.open = tr("Run");
        s.clear = QStringLiteral("crGo");   // it is about GO; and no second click may land there
        s.tabs = QStringList { tr("Run") };
        out << s;
    }
    return out;
}

/*****************************************************************************
 * Seen
 *****************************************************************************/

QString ConversionTour::seenKey()
{
    return QStringLiteral("qlcConversion/tourSeen");
}

bool ConversionTour::seen()
{
    return QSettings().value(seenKey(), false).toBool();
}

void ConversionTour::setSeen(bool on)
{
    QSettings().setValue(seenKey(), on);
}

/*****************************************************************************
 * On screen
 *****************************************************************************/

void ConversionTour::start(const QList<Step> &steps)
{
    if (steps.isEmpty() || m_tabs.isNull())
        return;
    // Asked for again halfway through: the first start's tab still holds.
    if (!isRunning())
        m_from = m_tabs->tabBar()->tabData(m_tabs->currentIndex()).toString();
    m_steps = steps;
    m_at = 0;
    showStep();
    show();
    raise();
    m_timer->start();
}

QString ConversionTour::openTab() const
{
    return m_at < m_steps.size() ? m_steps.at(m_at).open : QString();
}

void ConversionTour::open(const QString &tab)
{
    if (m_opener && !tab.isEmpty())
        m_opener(tab);
}

QStringList ConversionTour::markedTabs() const
{
    return m_at < m_steps.size() ? m_steps.at(m_at).tabs : QStringList();
}

QString ConversionTour::text() const
{
    return m_title->text() + QLatin1Char('\n') + m_text->text() + QLatin1Char('\n') + m_more->text();
}

void ConversionTour::showStep()
{
    // By value: opening a tab may put the steps away.
    const Step s = m_steps.at(m_at);
    open(s.open);
    if (!isRunning())
        return;
    m_count->setText(tr("%1 of %2").arg(m_at + 1).arg(m_steps.size()));
    m_title->setText(s.title);
    m_text->setText(s.text);
    m_icons->setVisible(!s.group.isEmpty());
    if (!s.group.isEmpty())
    {
        m_before->setPixmap(s.before.pixmap(QSize(32, 32), devicePixelRatioF()));
        m_after->setPixmap(s.after.pixmap(QSize(32, 32), devicePixelRatioF()));
        m_group->setText(s.group);
    }
    m_more->setText(s.more);
    m_more->setVisible(!s.more.isEmpty());
    m_moreIcon->setPixmap(s.moreIcon.pixmap(QSize(32, 32), devicePixelRatioF()));
    m_moreIcon->setVisible(!s.moreIcon.isNull());
    m_back->setVisible(m_at > 0);
    m_next->setText(m_at + 1 < m_steps.size() ? tr("Next") : tr("Done"));
    place();
    // Again once the tab just opened has laid itself out.
    QTimer::singleShot(0, this, [this]() {
        if (isRunning())
            place();
    });
}

void ConversionTour::place()
{
    if (m_tabs.isNull() || parentWidget() == nullptr)
        return;
    QTabBar *bar = m_tabs->tabBar();
    const int margin = 12;
    const int w = qMin(440, parentWidget()->width() - 2 * margin);
    layout()->activate();
    const int h = qMax(layout()->hasHeightForWidth() ? layout()->totalHeightForWidth(w) : 0,
                       layout()->totalMinimumSize().height());
    int bottom = bar->mapTo(parentWidget(), QPoint(0, 0)).y();
    if (m_at < m_steps.size() && !m_steps.at(m_at).clear.isEmpty() && m_tabs->currentWidget() != nullptr)
    {
        const QWidget *w = m_tabs->currentWidget()->findChild<QWidget *>(m_steps.at(m_at).clear);
        if (w != nullptr && w->isVisible())
            bottom = qMin(bottom, w->mapTo(parentWidget(), QPoint(0, 0)).y());
    }
    // Over the tab the step is about, as far as the window allows.
    int x = margin;
    for (int i = 0; i < bar->count(); ++i)
        if (!openTab().isEmpty() && bar->tabData(i).toString() == openTab())
            x = bar->mapTo(parentWidget(), bar->tabRect(i).topLeft()).x();
    x = qMax(margin, qMin(x, parentWidget()->width() - margin - w));
    setGeometry(x, qMax(margin, bottom - margin - h), w, h);
    raise();
    m_marks->setGeometry(bar->rect());
    m_marks->show();
    m_marks->raise();
    m_marks->update();
}

void ConversionTour::next()
{
    check();        // Operate since the last look: no tab is changed there
    if (!isRunning())
        return;
    if (m_at + 1 >= m_steps.size())
    {
        const QString from = m_from;
        finish();
        open(from);
        return;
    }
    ++m_at;
    showStep();
}

void ConversionTour::back()
{
    check();
    if (!isRunning() || m_at == 0)
        return;
    --m_at;
    showStep();
}

void ConversionTour::skip()
{
    if (isRunning())
        finish();
}

void ConversionTour::finish()
{
    setSeen(true);
    withdraw();
}

void ConversionTour::withdraw()
{
    m_timer->stop();
    m_steps.clear();
    m_at = 0;
    m_marks->hide();
    hide();
}

void ConversionTour::check()
{
    if (isRunning() && m_mayStay && !m_mayStay())
        withdraw();
}

bool ConversionTour::eventFilter(QObject *watched, QEvent *event)
{
    if (isRunning() && (event->type() == QEvent::Resize || event->type() == QEvent::Move
                        || event->type() == QEvent::LayoutRequest))
        place();
    return QFrame::eventFilter(watched, event);
}
