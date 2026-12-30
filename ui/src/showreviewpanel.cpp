/*
  Q Light Controller Plus - qlcconsole
  showreviewpanel.cpp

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

#include <QDialogButtonBox>
#include <QInputDialog>
#include <QMessageBox>
#include <QStyledItemDelegate>
#include <QTreeWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QHeaderView>
#include <QShortcut>
#include <QComboBox>
#include <QLineEdit>
#include <QLabel>
#include <QMenu>
#include <QSet>
#include <algorithm>
#include "inputoutputmap.h"
#include <QApplication>
#include <QClipboard>
#include <QTimer>

#include "showreviewpanel.h"
#include <memory>
#include "outputrulekeeper.h"
#include "deskrecord.h"
#include "showtreecontroller.h"
#include "preshowcheck.h"
#include "monitorproperties.h"
#include "showreviewmarker.h"
#include "showtreeview.h"
#include "contextmenus.h"
#include "showstatus.h"
#include "monitor/monitor.h"
#include "fixture.h"
#include "doc.h"
#include "showlevel.h"
#include "showsettingsdialog.h"
#include "treefold.h"

/* A one-click finding Fix All Safe (or a Fix over several rows) may do: never
   a hazard or safety one, nor one that changes how a cue plays -- those are
   fixed one finding at a time. */
static bool bulkFixable(const ReviewFinding &f)
{
    return f.fixKind == ReviewFinding::OneClick && f.isOpen() && !ShowReview::fixesAlone(f.check);
}

namespace
{
    enum Roles
    {
        IndexRole = Qt::UserRole,   ///< the finding's index in m_findings (-1: none)
        FooterKeyRole,              ///< a footer row: its ShowStatus key
        FooterDataRole,             ///< and its items' data
        CheckRole,                  ///< a row's check id (a row under a heading doesn't repeat it)
        ThisComputerRole,           ///< the "This computer" section, and its rows (this computer's desk)
        JumpRole,                   ///< a "This computer" row: where it goes (its ids in FooterDataRole)
        HeadingRole,                ///< a heading over rows alike: which, to keep it folded
        CueRole                     ///< a cue's heading: the cue, where a double-click goes
    };
}

ShowReviewPanel::Jumper ShowReviewPanel::s_jumper;
QPointer<ShowReviewPanel> ShowReviewPanel::s_shared;
Doc *ShowReviewPanel::s_doc = nullptr;
QPointer<QWidget> ShowReviewPanel::s_parent;

namespace
{
/** A row as tall as its text wrapped to its column: a tree asks for the
 *  height without a width, so a long finding lost its last lines ("How to
 *  fix") to an ellipsis. */
class WrappedRow final : public QStyledItemDelegate
{
public:
    explicit WrappedRow(QTreeWidget *tree) : QStyledItemDelegate(tree), m_tree(tree) { }
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem o(option);
        // No height: Qt takes it as no width.
        if (index.column() == 1)
        {
            o.rect = QRect(0, 0, m_tree->columnWidth(1), 10000);
        }
        else if (index.column() == 0 && m_tree->isFirstColumnSpanned(index.row(), index.parent()))
        {
            // A heading has the whole width, less where it is indented to.
            int depth = 1;
            for (QModelIndex p = index.parent(); p.isValid(); p = p.parent())
                ++depth;
            o.rect = QRect(0, 0, m_tree->viewport()->width() - depth * m_tree->indentation(), 10000);
        }
        return QStyledItemDelegate::sizeHint(o, index);
    }

private:
    QTreeWidget *m_tree;
};
}

ShowReviewPanel::ShowReviewPanel(Doc *doc, QWidget *parent)
    : QDialog(parent)
    , m_doc(doc)
{
    setObjectName(QStringLiteral("showReviewPanel"));
    setWindowTitle(tr("Show Review"));
    setProperty("helpTopic", QStringLiteral("show-review.md"));
    QVBoxLayout *lay = new QVBoxLayout(this);

    QHBoxLayout *top = new QHBoxLayout;
    m_summary = new QLabel(this);
    m_summary->setObjectName(QStringLiteral("showReviewSummary"));
    top->addWidget(m_summary, 1);
    QPushButton *recheckButton = new QPushButton(tr("Re-check"), this);
    recheckButton->setObjectName(QStringLiteral("showReviewRecheck"));
    recheckButton->setToolTip(tr("Run every check again"));
    connect(recheckButton, &QPushButton::clicked, this, &ShowReviewPanel::recheck);
    top->addWidget(recheckButton);
    // The show's design is one part of being ready: the page before a show
    // has the rest (outputs, pads, this computer, autosave).
    QPushButton *preshow = new QPushButton(tr("Before the House Opens…"), this);
    preshow->setObjectName(QStringLiteral("showReviewPreshow"));
    preshow->setToolTip(tr("One page before a show: Show Review's blockers, every universe reaching its "
                           "node, the controllers, this computer, autosave, and the channel check"));
    connect(preshow, &QPushButton::clicked, this, [this]() { PreshowCheck::openFor(m_doc, this); });
    top->addWidget(preshow);
    lay->addLayout(top);

    QHBoxLayout *filters = new QHBoxLayout;
    m_filter = new QComboBox(this);
    m_filter->setObjectName(QStringLiteral("showReviewFilter"));
    m_filter->addItem(tr("Open"), OpenOnly);
    m_filter->addItem(tr("Not a Problem"), AcceptedOnly);
    m_filter->addItem(tr("All"), All);
    filters->addWidget(m_filter);
    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("showReviewSearch"));
    m_search->setPlaceholderText(tr("Search…"));
    m_search->setClearButtonEnabled(true);
    filters->addWidget(m_search, 1);
    lay->addLayout(filters);
    /* How the songs run (his ask 2026-12-23): what a look carried from one
       song into the next means. Only for a show with songs to ask it of. */
    m_songsRow = new QWidget(this);
    m_songsRow->setObjectName(QStringLiteral("showReviewSongsRow"));
    QHBoxLayout *songs = new QHBoxLayout(m_songsRow);
    songs->setContentsMargins(0, 0, 0, 0);
    QLabel *songsWord = new QLabel(tr("Songs:"), m_songsRow);
    m_songs = new QComboBox(m_songsRow);
    m_songs->setObjectName(QStringLiteral("showReviewSongs"));
    m_songs->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_songs->addItem(QString(), int(ShowReview::WorkItOut));        // named in rebuild(): what it worked out
    m_songs->addItem(tr("Flow into each other"), int(ShowReview::SongsFlow));
    m_songs->addItem(tr("Each starts clean"), int(ShowReview::SongsStartClean));
    m_songs->setToolTip(tr("Saved with the show.\n"
                           "Flow into each other: looks carry on from song to song, as in a show that never "
                           "stops. Only a light or an effect that played right through a whole song nobody "
                           "changed it in is listed.\n"
                           "Each starts clean: hard cuts, as in a band's set. Every look carried into the next "
                           "song is listed."));
    songsWord->setBuddy(m_songs);
    m_songsWhy = new QLabel(m_songsRow);
    m_songsWhy->setObjectName(QStringLiteral("showReviewSongsWhy"));
    songs->addWidget(songsWord);
    songs->addWidget(m_songs);
    songs->addWidget(m_songsWhy, 1);
    lay->addWidget(m_songsRow);
    connect(m_songs, QOverload<int>::of(&QComboBox::activated), this, [this]() {
        if (m_doc == nullptr)
            return;
        m_doc->showReview()->setSongFlow(ShowReview::SongFlow(m_songs->currentData().toInt()));
        recheck();
    });
    connect(m_filter, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ShowReviewPanel::rebuild);
    connect(m_search, &QLineEdit::textChanged, this, &ShowReviewPanel::rebuild);

    m_tree = new QTreeWidget(this);
    m_tree->setObjectName(QStringLiteral("showReviewTree"));
    m_tree->setColumnCount(3);
    m_tree->setHeaderLabels(QStringList() << tr("Check") << tr("Finding") << tr("Fix"));
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setWordWrap(true);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tree->setColumnWidth(0, 110);
    m_tree->setColumnWidth(2, 96);
    WrappedRow *wrapped = new WrappedRow(m_tree);
    m_tree->setItemDelegate(wrapped);
    // Another width wraps to other heights.
    connect(m_tree->header(), &QHeaderView::sectionResized, wrapped, [wrapped](int column) {
        if (column == 1)
            emit wrapped->sizeHintChanged(QModelIndex());       // the tree lays out again, later
    });
    lay->addWidget(m_tree, 1);
    filters->addWidget(new TreeFoldButtons(m_tree, this));
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, &ShowReviewPanel::updateButtons);
    // A heading folds; a cue's heading and a row go where they are fixed.
    m_tree->setExpandsOnDoubleClick(false);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item, int) {
        if (isRow(item) || item->data(0, CueRole).isValid())
            openOrFix();
        else if (item->childCount() > 0)
            item->setExpanded(!item->isExpanded());
    });
    // The keyboard's double-click (the dialog's own Return would press a button).
    for (int key : { Qt::Key_Return, Qt::Key_Enter })
    {
        QShortcut *go = new QShortcut(QKeySequence(key), m_tree);
        go->setContext(Qt::WidgetShortcut);
        connect(go, &QShortcut::activated, this, [this]() { openOrFix(); });
    }
    // Right-click a row: the same answers as a warning's mark (ShowReviewMarker).
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this, &ShowReviewPanel::slotContextMenu);

    QHBoxLayout *actions = new QHBoxLayout;
    m_fix = new QPushButton(tr("Fix ▸"), this);
    m_fix->setObjectName(QStringLiteral("showReviewFix"));
    m_fix->setToolTip(tr("Go to the place to fix it (or double-click the row, or press Return on it)"));
    connect(m_fix, &QPushButton::clicked, this, [this]() { fixOrSay(); });
    m_accept = new QPushButton(tr("Not a Problem…"), this);
    m_accept->setObjectName(QStringLiteral("showReviewAccept"));
    m_accept->setToolTip(tr("It doesn't matter here: say why. It is listed under Not a Problem; the note is "
                            "saved with the show, and the finding comes back if what it's about changes."));
    connect(m_accept, &QPushButton::clicked, this, &ShowReviewPanel::slotAccept);
    m_reopen = new QPushButton(tr("Reopen"), this);
    m_reopen->setObjectName(QStringLiteral("showReviewReopen"));
    connect(m_reopen, &QPushButton::clicked, this, [this]() { reopenSelected(); });
    m_cut = new QPushButton(tr("Apply This Cut"), this);
    m_cut->setObjectName(QStringLiteral("showReviewApplyCut"));
    m_cut->setToolTip(tr("Tape the bottom of the beam or scan window by the degrees suggested: it "
                         "goes in the fixture's Masking, and the finding is checked again"));
    connect(m_cut, &QPushButton::clicked, this, [this]() { applySuggestedCut(); });
    m_fixAll = new QPushButton(tr("Fix All Safe"), this);
    m_fixAll->setObjectName(QStringLiteral("showReviewFixAll"));
    m_fixAll->setToolTip(tr("Does every one-click Fix in view, as one undo step. Anything that changes how "
                            "the show behaves, and every safety finding, is left for you."));
    connect(m_fixAll, &QPushButton::clicked, this, [this]() { fixAllSafe(); });
    m_why = new QPushButton(tr("Why?"), this);
    m_why->setObjectName(QStringLiteral("showReviewWhy"));
    connect(m_why, &QPushButton::clicked, this, &ShowReviewPanel::slotWhy);
    m_off = new QPushButton(tr("Turn Check Off…"), this);
    m_off->setObjectName(QStringLiteral("showReviewOff"));
    m_off->setToolTip(tr("This check never applies to this show: turn it off for the show, with a note"));
    connect(m_off, &QPushButton::clicked, this, &ShowReviewPanel::slotTurnOff);
    actions->addWidget(m_fix);
    actions->addWidget(m_accept);
    actions->addWidget(m_cut);
    actions->addWidget(m_fixAll);
    actions->addWidget(m_reopen);
    actions->addWidget(m_why);
    actions->addWidget(m_off);
    actions->addStretch(1);
    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    actions->addWidget(box);
    lay->addLayout(actions);

    if (m_doc != nullptr)
    {
        connect(m_doc->showReview(), &ShowReview::reviewed, this, &ShowReviewPanel::rebuild);
        connect(m_doc->showReview(), &ShowReview::acceptancesChanged, this, &ShowReviewPanel::rebuild);
        // This computer: the desk's roles and whether they reach the program now.
        if (m_doc->deskRecord() != nullptr)
            connect(m_doc->deskRecord(), &DeskRecord::changed, this, &ShowReviewPanel::rebuild);
    }
    connect(ShowStatus::instance(), &ShowStatus::changed, this, &ShowReviewPanel::rebuild);
    // A fix button says the level its place needs: read again on a switch.
    connect(ShowLevel::instance(), &ShowLevel::changed, this, &ShowReviewPanel::rebuild);

    rebuild();
    resize(760, 480);
}

void ShowReviewPanel::setJumper(const Jumper &jumper)
{
    s_jumper = jumper;
}

void ShowReviewPanel::setShared(Doc *doc, QWidget *parent)
{
    s_doc = doc;
    s_parent = parent;
}

bool ShowReviewPanel::canOpenShared()
{
    return s_doc != nullptr;
}

ShowReviewPanel *ShowReviewPanel::shared()
{
    return s_shared.data();
}

ShowReviewPanel *ShowReviewPanel::openShared()
{
    if (s_doc == nullptr)
        return nullptr;
    if (s_shared.isNull())
    {
        s_shared = new ShowReviewPanel(s_doc, s_parent.data());
        s_shared->setAttribute(Qt::WA_DeleteOnClose);
    }
    // Opened: a fresh look, unless one ran a moment ago.
    const ShowReview::Result &last = s_doc->showReview()->lastResult();
    if (!last.ran || last.when.secsTo(QDateTime::currentDateTime()) > 2)
        s_doc->showReview()->run();
    s_shared->show();
    s_shared->raise();
    s_shared->activateWindow();
    return s_shared.data();
}

void ShowReviewPanel::setFilter(Filter filter)
{
    m_filter->setCurrentIndex(m_filter->findData(int(filter)));
}

void ShowReviewPanel::setSearch(const QString &text)
{
    m_search->setText(text);
}

void ShowReviewPanel::recheck()
{
    if (m_doc != nullptr)
        m_doc->showReview()->run();     // reviewed() redraws
}

static QString severityTitle(ReviewFinding::Severity s)
{
    switch (s)
    {
        case ReviewFinding::Blocker: return ShowReviewPanel::tr("Blockers");
        case ReviewFinding::Warning: return ShowReviewPanel::tr("Warnings");
        default: return ShowReviewPanel::tr("Notes");
    }
}

void ShowReviewPanel::rebuild()
{
    if (m_doc == nullptr)
        return;
    QSet<QString> wasSelected;
    for (const ReviewFinding &f : selectedFindings())
        wasSelected.insert(f.key());
    // Rows opened to read what is inside them stay open through a re-check.
    QSet<QString> wasOpen;
    for (QTreeWidgetItemIterator open(m_tree); *open; ++open)
    {
        const int idx = (*open)->data(0, IndexRole).toInt();
        if ((*open)->isExpanded() && idx >= 0 && idx < m_findings.count())
            wasOpen.insert(m_findings.at(idx).key());
        const QString heading = (*open)->data(0, HeadingRole).toString();
        if (!heading.isEmpty() && (*open)->isExpanded())
            m_folded.remove(heading);
        else if (!heading.isEmpty())
            m_folded.insert(heading);
    }

    const ShowReview::Result &r = m_doc->showReview()->lastResult();
    m_findings = r.findings;
    const Filter filter = Filter(m_filter->currentData().toInt());
    const QString search = m_search->text().trimmed();

    // The footer's design entries no check reads yet (folded in by id).
    struct FooterRow { QString key, id, text, detail; ReviewFinding::Severity severity; QVariantList data; };
    QList<FooterRow> footer;
    for (const ShowStatus::Entry &e : ShowStatus::instance()->allEntries())
    {
        const QString id = ShowReview::footerCheckId(e.key);
        if (id.isEmpty() || ShowReview::check(id) != nullptr)
            continue;
        FooterRow row;
        row.key = e.key;
        row.id = id;
        row.text = e.summary.isEmpty() ? e.key : e.summary;
        row.detail = e.detail;
        row.severity = e.severity == ShowStatus::Error ? ReviewFinding::Blocker
                     : e.severity == ShowStatus::Warning ? ReviewFinding::Warning : ReviewFinding::Note;
        row.data = e.itemData;
        footer << row;
    }

    m_tree->blockSignals(true);
    const QSet<QString> shut = TreeFold::closed(m_tree);        // stay closed
    m_tree->clear();
    QTreeWidgetItem *groups[3] = { nullptr, nullptr, nullptr };
    QTreeWidgetItem *accepted = nullptr, *meantGroup = nullptr;
    QList<QPair<QTreeWidgetItem *, QString>> footerButtons;
    QList<QPair<QTreeWidgetItem *, int>> rowItems;      // rows that get a Fix button
    int counts[3] = { 0, 0, 0 }, acceptedCount = 0, meantCount = 0;
    auto groupFor = [&](ReviewFinding::Severity s) {
        if (groups[s] == nullptr)
        {
            groups[s] = new QTreeWidgetItem();
            groups[s]->setData(0, IndexRole, -1);
            groups[s]->setFlags(groups[s]->flags() & ~Qt::ItemIsSelectable);
            QFont f = groups[s]->font(0);
            f.setBold(true);
            groups[s]->setFont(0, f);
        }
        return groups[s];
    };
    auto matches = [&](const QString &a, const QString &b) {
        return search.isEmpty() || a.contains(search, Qt::CaseInsensitive) || b.contains(search, Qt::CaseInsensitive);
    };

    /* Rows alike under one heading (his ask 2026-12-23: "collect similar
       issues under the same heading by cue"): a check with several rows is
       named once, with how to fix it once where it is the same for all, and
       under it each cue that has several is named once too. */
    struct Alike { int rows = 0; QString how; bool sameHow = true; QHash<quint32, int> perCue; bool byCue = false; };
    QHash<QString, Alike> alike;
    auto groupKey = [](const ReviewFinding &f) {
        const QString part = f.intended ? QStringLiteral("meant")
                             : f.state == ReviewFinding::Accepted ? QStringLiteral("accepted")
                                                                  : QString::number(int(f.severity));
        return part + QLatin1Char('|') + f.check;
    };
    auto listed = [&](const ReviewFinding &f) {
        const bool isAccepted = f.state == ReviewFinding::Accepted;
        return !(filter == OpenOnly && isAccepted) && !(filter == AcceptedOnly && !isAccepted)
               && matches(f.check, f.message);
    };
    for (const ReviewFinding &f : std::as_const(m_findings))
    {
        if (!listed(f))
            continue;
        Alike &a = alike[groupKey(f)];
        if (a.rows++ == 0)
            a.how = f.howToFix;
        a.sameHow = a.sameHow && a.how == f.howToFix;
        if (const quint32 cue = cueOf(f); cue != ShowTree::invalidId())
            a.byCue = ++a.perCue[cue] > 1 || a.byCue;
    }
    QHash<QString, QTreeWidgetItem *> headings;
    auto headingUnder = [&](QTreeWidgetItem *under, const QString &key, const QString &text) {
        QTreeWidgetItem *&h = headings[key];
        if (h == nullptr)
        {
            h = new QTreeWidgetItem(under);
            h->setData(0, IndexRole, -1);
            h->setData(0, HeadingRole, key);
            h->setText(0, text);
        }
        return h;
    };

    for (int i = 0; i < m_findings.count(); ++i)
    {
        const ReviewFinding &f = m_findings.at(i);
        const bool isAccepted = f.state == ReviewFinding::Accepted;
        if (!listed(f))
            continue;
        QTreeWidgetItem *parentItem;
        if (f.intended)
        {
            if (meantGroup == nullptr)
            {
                meantGroup = new QTreeWidgetItem();
                meantGroup->setData(0, IndexRole, -1);
                meantGroup->setFlags(meantGroup->flags() & ~Qt::ItemIsSelectable);
                QFont font = meantGroup->font(0);
                font.setBold(true);
                meantGroup->setFont(0, font);
                meantGroup->setForeground(0, ShowTreeView::meantColour(palette().color(QPalette::Base)));
            }
            parentItem = meantGroup;
            ++meantCount;
        }
        else if (isAccepted)
        {
            if (accepted == nullptr)
            {
                accepted = new QTreeWidgetItem();
                accepted->setData(0, IndexRole, -1);
                accepted->setFlags(accepted->flags() & ~Qt::ItemIsSelectable);
                QFont font = accepted->font(0);
                font.setBold(true);
                accepted->setFont(0, font);
            }
            parentItem = accepted;
            ++acceptedCount;
        }
        else
        {
            parentItem = groupFor(f.severity);
            counts[f.severity]++;
        }
        const Alike &a = alike[groupKey(f)];
        const ShowReview::Check *c = ShowReview::check(f.check);
        const bool under = a.rows > 1;
        QString text = f.message;
        if (under)
        {
            const QString key = groupKey(f);
            QString title = QStringLiteral("%1 · %2 (%3)").arg(f.check, c != nullptr ? c->title : f.check).arg(a.rows);
            if (a.sameHow && !a.how.isEmpty())
                title += QStringLiteral("\n") + tr("How to fix: %1").arg(a.how);
            parentItem = headingUnder(parentItem, key, title);
            parentItem->setToolTip(0, c != nullptr ? c->why : QString());
            const quint32 cue = a.byCue ? cueOf(f) : ShowTree::invalidId();
            if (cue != ShowTree::invalidId())
            {
                parentItem = headingUnder(parentItem, key + QLatin1Char('|') + QString::number(cue), cueHeading(cue));
                parentItem->setData(0, CueRole, cue);
                parentItem->setToolTip(0, tr("Double-click to go to the cue"));
                text = f.brief.isEmpty() ? withoutCue(f.message, cue) : f.brief;
            }
        }
        QTreeWidgetItem *item = new QTreeWidgetItem(parentItem);
        item->setData(0, CheckRole, f.check);
        if (!under)
            item->setText(0, f.check);
        if (f.state == ReviewFinding::Changed)
            text = tr("↺ Changed since marked Not a Problem: %1").arg(text);
        if (f.intended)
        {
            QString who = f.acceptedBy.isEmpty() ? tr("Meant") : tr("Meant by %1").arg(f.acceptedBy);
            if (!f.acceptedWhen.isEmpty())
                who += QStringLiteral(" · ") + f.acceptedWhen.left(10);
            if (!f.acceptedNote.trimmed().isEmpty())
                who += QStringLiteral(" · “%1”").arg(f.acceptedNote);
            text += QStringLiteral("\n— ") + who + QStringLiteral(" · ") + tr("kept on its layer in the Show Tree");
        }
        else if (f.state != ReviewFinding::Open)
            text += QStringLiteral("\n— “%1” · %2 · %3").arg(f.acceptedNote, f.acceptedBy, f.acceptedWhen.left(10));
        if (!f.howToFix.isEmpty() && !(under && a.sameHow))
            text += QStringLiteral("\n") + tr("How to fix: %1").arg(f.howToFix);
        item->setText(1, text);
        item->setData(0, IndexRole, i);
        // What it covers (the single lights, the cues): inside the row, one answer for all.
        for (const QString &detail : f.details)
        {
            QTreeWidgetItem *inside = new QTreeWidgetItem(item);
            inside->setText(1, detail);
            inside->setData(0, IndexRole, -1);
            inside->setFlags(inside->flags() & ~Qt::ItemIsSelectable);
        }
        if (f.fixKind == ReviewFinding::OneClick)
            rowItems << qMakePair(item, i);
        // The check's id is the compact badge: its detail, as on every mark.
        item->setToolTip(0, ShowReviewMarker::tooltip(m_doc, { f }));
        if (c != nullptr)
        {
            item->setToolTip(1, QStringLiteral("<p><b>%1</b></p><p>%2</p>").arg(c->title.toHtmlEscaped(),
                                                                                c->why.toHtmlEscaped()));
        }
    }
    if (filter != AcceptedOnly)
    {
        for (const FooterRow &row : footer)
        {
            if (!matches(row.id, row.text))
                continue;
            QTreeWidgetItem *item = new QTreeWidgetItem(groupFor(row.severity));
            counts[row.severity]++;
            item->setText(0, row.id);
            item->setData(0, CheckRole, row.id);
            item->setText(1, row.text);
            if (!ShowStatus::instance()->actionLabel(row.key).isEmpty())
                footerButtons << qMakePair(item, row.key);
            item->setToolTip(1, row.detail);
            item->setData(0, IndexRole, -1);
            item->setData(0, FooterKeyRole, row.key);
            item->setData(0, FooterDataRole, row.data);
        }
    }

    for (int s = ReviewFinding::Blocker; s >= ReviewFinding::Note; --s)
    {
        if (groups[s] == nullptr)
            continue;
        groups[s]->setText(0, QStringLiteral("%1 (%2)").arg(severityTitle(ReviewFinding::Severity(s))).arg(counts[s]));
        groups[s]->setFirstColumnSpanned(true);
        m_tree->addTopLevelItem(groups[s]);
        groups[s]->setFirstColumnSpanned(true);
        groups[s]->setExpanded(true);
    }
    if (meantGroup != nullptr)
    {
        meantGroup->setText(0, tr("Meant (%1)").arg(meantCount));
        m_tree->addTopLevelItem(meantGroup);
        meantGroup->setFirstColumnSpanned(true);
        meantGroup->setExpanded(true);
    }
    if (accepted != nullptr)
    {
        accepted->setText(0, tr("Not a Problem (%1)").arg(acceptedCount));
        m_tree->addTopLevelItem(accepted);
        accepted->setFirstColumnSpanned(true);
        accepted->setExpanded(true);
    }

    /* A heading's text has the whole width, and is open unless it was
       folded here (once it is in the tree: neither holds before). */
    for (auto it = headings.constBegin(); it != headings.constEnd(); ++it)
    {
        it.value()->setFirstColumnSpanned(true);
        it.value()->setExpanded(!m_folded.contains(it.key()));
        if (it.value()->data(0, CueRole).isValid())
        {
            QFont font = it.value()->font(0);
            font.setBold(true);
            it.value()->setFont(0, font);
        }
    }

    /* This computer: its desk is never in the show, so the file's checks
       can't see it. Only what somebody can do something about, and each row
       goes there; nothing to do, no section (his ask 2026-12-23). */
    const DeskRecord *desk = m_doc->deskRecord();
    const QList<DeskRecord::ReviewIssue> issues = desk != nullptr && filter != AcceptedOnly
                                                  ? desk->reviewIssues() : QList<DeskRecord::ReviewIssue>();
    QTreeWidgetItem *computer = nullptr;
    int computerCount = 0;
    for (const DeskRecord::ReviewIssue &issue : issues)
    {
        if (!matches(issue.text, issue.howToFix))
            continue;
        if (computer == nullptr)
        {
            computer = new QTreeWidgetItem(m_tree);
            computer->setData(0, IndexRole, -1);
            computer->setData(0, ThisComputerRole, true);
            computer->setFlags(computer->flags() & ~Qt::ItemIsSelectable);
            computer->setToolTip(0, tr("About this computer and its boards, not the show: nothing here is saved with it."));
            QFont font = computer->font(0);
            font.setBold(true);
            computer->setFont(0, font);
        }
        QTreeWidgetItem *item = new QTreeWidgetItem(computer);
        item->setData(0, IndexRole, -1);
        item->setData(0, ThisComputerRole, true);
        item->setData(0, JumpRole, issue.jump);
        item->setData(0, FooterDataRole, issue.data);
        item->setText(0, issue.warns ? tr("⚠ Board") : tr("Board"));
        item->setText(1, issue.howToFix.isEmpty()
                             ? issue.text : issue.text + QLatin1Char('\n') + tr("How to fix: %1").arg(issue.howToFix));
        ++computerCount;
    }
    if (computer != nullptr)
    {
        computer->setText(0, tr("This computer (%1)").arg(computerCount));
        computer->setFirstColumnSpanned(true);
        computer->setExpanded(true);
    }

    // The fix on the row itself, only where a click does the fixing: a row
    // that has a place to go is a double-click away from it. A click
    // selects the row and fixes it (deferred: the fix redraws this tree).
    m_rowButtons.clear();
    auto rowButton = [this](QTreeWidgetItem *item, const QString &label, const QString &tip) {
        QPushButton *b = new QPushButton(label);
        b->setObjectName(QStringLiteral("showReviewRowFix"));
        b->setToolTip(tip);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QPushButton::clicked, this, [this, item]() {
            QTimer::singleShot(0, this, [this, item]() {
                m_tree->clearSelection();
                item->setSelected(true);
                m_tree->setCurrentItem(item);
                fixOrSay();
            });
        });
        m_tree->setItemWidget(item, 2, b);
        return b;
    };
    /* A fix whose place the level hides says the level on its face and in
       its tooltip; a click raises the notice with the switch (runJump()). */
    auto atLevel = [](QPushButton *b, const QString &levelKey) {
        if (levelKey.isEmpty() || ShowLevel::shown(levelKey))
            return;
        b->setText(tr("%1 · %2").arg(b->text(), ShowLevel::name(ShowLevel::levelOf(levelKey))));
        b->setToolTip(ShowLevel::whyHidden(levelKey));
        b->setProperty("levelKey", levelKey);
    };
    for (const QPair<QTreeWidgetItem *, int> &ri : rowItems)
    {
        m_rowButtons.insert(m_findings.at(ri.second).key(),
                            rowButton(ri.first, tr("Fix"),
                                      tr("Fix it now: one undo step, and this line says what it did")));
    }
    for (const QPair<QTreeWidgetItem *, QString> &fb : footerButtons)
        atLevel(rowButton(fb.first, tr("Fix"), ShowStatus::instance()->actionLabel(fb.second)),
                ShowStatus::instance()->actionLevel(fb.second));

    // No button, no column for them.
    m_tree->setColumnHidden(2, rowItems.isEmpty() && footerButtons.isEmpty());

    QTreeWidgetItemIterator it(m_tree);
    while (*it)
    {
        const int idx = (*it)->data(0, IndexRole).toInt();
        if (idx >= 0 && idx < m_findings.count() && wasSelected.contains(m_findings.at(idx).key()))
            (*it)->setSelected(true);
        if (idx >= 0 && idx < m_findings.count() && wasOpen.contains(m_findings.at(idx).key()))
            (*it)->setExpanded(true);
        ++it;
    }
    TreeFold::closeAgain(m_tree, shut);
    m_tree->blockSignals(false);

    const ShowReview::SongGuess &guess = r.songs;
    m_songsRow->setVisible(r.ran && guess.any);
    m_songs->setItemText(0, m_doc->showReview()->songFlow() != ShowReview::WorkItOut ? tr("Work it out from the show")
                            : guess.flow ? tr("Flow into each other (worked out)") : tr("Each starts clean (worked out)"));
    m_songs->setCurrentIndex(m_songs->findData(int(m_doc->showReview()->songFlow())));
    m_songsWhy->setText(guess.enough() ? tr("%1 of the %2 songs written start with nothing carried over.").arg(guess.clean).arg(guess.tops)
                                       : tr("Too few songs written to tell by."));

    if (!r.ran)
        m_summary->setText(tr("Not checked yet."));
    else
    {
        int meants = 0;
        for (const ReviewFinding &f : r.findings)
            meants += f.intended ? 1 : 0;
        const int accepts = r.accepted[0] + r.accepted[1] + r.accepted[2] - meants;
        QString s = tr("%n blocker(s)", "", r.open[ReviewFinding::Blocker]) + QStringLiteral(" · ")
                    + tr("%n warning(s)", "", r.open[ReviewFinding::Warning]) + QStringLiteral(" · ")
                    + tr("%n note(s) open", "", r.open[ReviewFinding::Note]);
        if (meants > 0)
            s += QStringLiteral(" · ") + tr("%1 meant").arg(meants);
        if (accepts > 0)
            s += QStringLiteral(" · ") + tr("%1 marked Not a Problem").arg(accepts);
        s += QStringLiteral(" — ") + tr("checked %1 (%2 ms)").arg(r.when.toString(QStringLiteral("HH:mm"))).arg(r.ms);
        m_summary->setText(s);
    }
    updateButtons();
}

quint32 ShowReviewPanel::cueOf(const ReviewFinding &f)
{
    quint32 cue = ShowTree::invalidId();
    for (const QString &t : f.targets)
    {
        const qsizetype at = t.indexOf(QLatin1String("/cue:"));
        if (at < 0)
            continue;
        if (cue != ShowTree::invalidId())
            return ShowTree::invalidId();       // about several cues: no one cue's
        cue = t.mid(at + 5).toUInt();
    }
    return cue;
}

QString ShowReviewPanel::cueHeading(quint32 cueId) const
{
    const ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *list = st->listOfCue(cueId);
    if (list == nullptr)
        return tr("A cue that is gone");
    int lists = 0;
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
            lists += !l.looks && !l.isSubCues() ? 1 : 0;
    const QString cue = st->cueLabel(*list, list->indexOf(cueId));
    return lists > 1 ? tr("%1 (%2)").arg(cue, list->name) : cue;
}

/* A row under its cue's heading doesn't name the cue again: "cue 3.0.2 Witch
   (Main) puts Red on Wash" reads "Puts Red on Wash" there. */
QString ShowReviewPanel::withoutCue(const QString &message, quint32 cueId) const
{
    const ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *list = st->listOfCue(cueId);
    if (list == nullptr)
        return message;
    const QString named = tr("cue %1 (%2)").arg(st->cueLabel(*list, list->indexOf(cueId)), list->name) + QLatin1Char(' ');
    if (!message.startsWith(named, Qt::CaseInsensitive) || message.size() == named.size())
        return message;
    const QString rest = message.mid(named.size());
    return rest.left(1).toUpper() + rest.mid(1);
}

bool ShowReviewPanel::isRow(const QTreeWidgetItem *item)
{
    return item->data(0, IndexRole).toInt() >= 0 || !item->data(0, FooterKeyRole).toString().isEmpty()
           || !item->data(0, JumpRole).toString().isEmpty();
}

QList<QTreeWidgetItem *> ShowReviewPanel::selectedRows() const
{
    QList<QTreeWidgetItem *> out, todo = m_tree->selectedItems();
    QSet<QTreeWidgetItem *> seen;
    while (!todo.isEmpty())
    {
        QTreeWidgetItem *item = todo.takeFirst();
        if (seen.contains(item))
            continue;
        seen.insert(item);
        if (isRow(item))
        {
            out << item;
            continue;
        }
        for (int i = item->childCount() - 1; i >= 0; --i)
            todo.prepend(item->child(i));
    }
    return out;
}

QList<ReviewFinding> ShowReviewPanel::selectedFindings() const
{
    QList<ReviewFinding> out;
    for (QTreeWidgetItem *item : selectedRows())
    {
        const int idx = item->data(0, IndexRole).toInt();
        if (idx >= 0 && idx < m_findings.count())
            out << m_findings.at(idx);
    }
    return out;
}

bool ShowReviewPanel::selectCheck(const QString &checkId)
{
    QTreeWidgetItemIterator it(m_tree);
    while (*it)
    {
        if ((*it)->data(0, CheckRole).toString() == checkId)
        {
            m_tree->clearSelection();
            (*it)->setSelected(true);
            m_tree->setCurrentItem(*it);
            return true;
        }
        ++it;
    }
    return false;
}

void ShowReviewPanel::updateButtons()
{
    const QList<ReviewFinding> sel = selectedFindings();
    bool anyOpen = false, anyAccepted = false;
    for (const ReviewFinding &f : sel)
    {
        if (f.state == ReviewFinding::Accepted && !f.checkOff)
            anyAccepted = true;
        if (f.state != ReviewFinding::Accepted || f.intended)
            anyOpen = true;     // open, or meant (not a problem is still an answer)
    }
    bool footerRow = false;
    for (QTreeWidgetItem *item : selectedRows())
        footerRow = footerRow || item->data(0, IndexRole).toInt() < 0;     // the footer's, or this computer's
    // Several MOV-14 rows are one fix (one undo step for all their heads).
    bool allPanSeam = !sel.isEmpty();
    for (const ReviewFinding &f : sel)
        allPanSeam = allPanSeam && f.check == QLatin1String("MOV-14");
    // Several rows: Fix does every one that fixes in place (a pan turn, a
    // suggested cut, the footer's own fix); the rest want a visit each.
    const int rows = int(selectedRows().count());
    const int direct = directFixCount();
    m_fix->setEnabled((rows == 1 && ((sel.count() == 1 && !sel.first().jump.isEmpty()) || footerRow))
                      || allPanSeam || (rows > 1 && direct > 0) || cueHeadingAlone());
    m_accept->setEnabled(anyOpen);
    /* PWR-12 (light on the cyc): Accept is "I meant it", kept on the layer
       that lights it rather than as a note; Reopen takes that back; Fix
       shows the layer. */
    const bool meantRows = allMeantRows(sel, true), unmeantRows = allMeantRows(sel, false);
    bool backwash = !sel.isEmpty();
    for (const ReviewFinding &f : sel)
        backwash = backwash && f.check == QLatin1String("PWR-12");
    // MOV-14: the fix is the action itself (it says what changes first).
    bool panSeam = !sel.isEmpty();
    for (const ReviewFinding &f : sel)
        panSeam = panSeam && f.check == QLatin1String("MOV-14");
    const bool several = rows > 1 && !panSeam && !(direct == 0 && cueHeadingAlone());
    m_fix->setText(backwash && !several ? tr("Show Me ▸")
                   : panSeam ? (sel.count() > 1 ? tr("Centre Their Pans on Stage…") : tr("Centre the Pan on Stage…"))
                   : several ? tr("Fix Selected (%1)").arg(direct)
                             : tr("Fix ▸"));
    m_fix->setToolTip(panSeam ? tr("Each head takes the turn of its pan that keeps the seam off the stage. "
                                   "It says what changes first; one undo step.")
                      : several ? tr("Fixes every selected row that can be fixed here (pan turns, suggested "
                                     "cuts, the footer's own fixes); rows that need you to go to the place "
                                     "stay selected, one visit each")
                              : tr("Go to the place to fix it (or double-click the row, or press Return on it)"));
    m_accept->setText(meantRows ? tr("I Meant It") : tr("Not a Problem…"));
    m_accept->setToolTip(meantRows ? tr("This light on the cyc is on purpose: kept on the layer that lights "
                                        "it (one undo step), so the warning goes away and stays away")
                                   : tr("It doesn't matter here: say why. It is listed under Not a Problem; the "
                                        "note is saved with the show, and the finding comes back if what "
                                        "it's about changes."));
    m_reopen->setText(unmeantRows ? tr("Not Meant") : tr("Reopen"));
    m_reopen->setEnabled(anyAccepted || (sel.count() == 1 && sel.first().checkOff));
    m_cut->setVisible(sel.count() == 1 && !sel.first().fixMask.isEmpty());
    const int safe = safeCount();
    m_fixAll->setVisible(safe > 0);
    m_fixAll->setText(tr("Fix All Safe (%1)").arg(safe));
    if (sel.count() == 1 && rows == 1 && sel.first().fixKind == ReviewFinding::OneClick
        && !backwash && !panSeam)
    {
        m_fix->setText(tr("Fix"));
        m_fix->setToolTip(tr("Fix it now: %1").arg(sel.first().howToFix));
    }
    else if (sel.count() == 1 && rows == 1 && !backwash && !panSeam && !actionOf(sel.first()).isEmpty())
        m_fix->setToolTip(tr("%1 (or double-click the row, or press Return on it)").arg(actionOf(sel.first())));
    m_why->setEnabled(sel.count() == 1);
    m_off->setEnabled(sel.count() == 1);
}

bool ShowReviewPanel::allMeantRows(const QList<ReviewFinding> &findings, bool meant)
{
    if (findings.isEmpty())
        return false;
    for (const ReviewFinding &f : findings)
        if (!ShowReview::canMarkMeant(f, meant))
            return false;
    return true;
}

bool ShowReviewPanel::markMeantSelected(bool meant)
{
    if (m_doc == nullptr)
        return false;
    bool any = false;
    for (const ReviewFinding &f : selectedFindings())
        if (ShowReview::canMarkMeant(f, meant))
            any = ShowReview::setLightMeant(m_doc, f, meant) || any;
    if (any)
        recheck();
    return any;
}

bool ShowReviewPanel::selectFinding(const QString &key)
{
    QTreeWidgetItemIterator it(m_tree);
    while (*it)
    {
        const int idx = (*it)->data(0, IndexRole).toInt();
        if (idx >= 0 && idx < m_findings.count() && m_findings.at(idx).key() == key)
        {
            m_tree->clearSelection();
            (*it)->setSelected(true);
            m_tree->setCurrentItem(*it);
            m_tree->scrollToItem(*it);
            return true;
        }
        ++it;
    }
    return false;
}

bool ShowReviewPanel::acceptSelected(const QString &note, const QString &by)
{
    if (m_doc == nullptr || note.trimmed().isEmpty())
        return false;
    bool any = false;
    for (const ReviewFinding &f : selectedFindings())
        if (f.state != ReviewFinding::Accepted || f.intended)
            any = ShowReviewMarker::notAProblem(m_doc, f, nullptr, note, by) || any;
    return any;
}

bool ShowReviewPanel::reopenSelected()
{
    if (m_doc == nullptr)
        return false;
    bool any = false;
    bool marks = false;
    for (const ReviewFinding &f : selectedFindings())
    {
        if (f.intended)
        {
            marks = ShowReview::setLightMeant(m_doc, f, false) || marks;
            continue;
        }
        if (f.checkOff)
            any = m_doc->showReview()->turnOn(f.check) || any;
        else
            any = m_doc->showReview()->reopen(f) || any;
    }
    if (marks)
        recheck();
    return any || marks;
}

/* A row's fix in place, if it has one: the footer's own action ("status:"
   with an action), a pan turn (MOV-14), a suggested cut. */
ShowReviewPanel::DirectFix ShowReviewPanel::directFixOf(QTreeWidgetItem *item) const
{
    DirectFix d;
    QString jump;
    const QString footerKey = item->data(0, FooterKeyRole).toString();
    if (!footerKey.isEmpty())
    {
        jump = QStringLiteral("status:") + footerKey;
        d.data = item->data(0, FooterDataRole).toList();
    }
    else
    {
        const int idx = item->data(0, IndexRole).toInt();
        if (idx < 0 || idx >= m_findings.count())
            return d;
        const ReviewFinding &f = m_findings.at(idx);
        if (f.check == QLatin1String("MOV-14"))
        {
            d.kind = DirectFix::PanTurn;
            d.data = f.jumpData;
            return d;
        }
        if (!f.fixMask.isEmpty())
        {
            d.kind = DirectFix::Cut;
            d.data = f.fixMask;
            return d;
        }
        jump = f.jump;
        d.data = f.jumpData;
    }
    if (jump.startsWith(QStringLiteral("status:"))
        && !ShowStatus::instance()->actionLabel(jump.mid(7)).isEmpty())
    {
        d.kind = DirectFix::Footer;
        d.key = jump.mid(7);
    }
    return d;
}

int ShowReviewPanel::directFixCount() const
{
    int n = 0;
    for (QTreeWidgetItem *item : selectedRows())
        n += directFixOf(item).kind != DirectFix::None ? 1 : 0;
    return n;
}

void ShowReviewPanel::applyCut(const QVariantList &fix)
{
    applyCuts({ fix });
}

void ShowReviewPanel::applyCuts(const QList<QVariantList> &cuts)
{
    MonitorProperties *mp = m_doc != nullptr ? m_doc->monitorProperties() : nullptr;
    if (mp == nullptr)
        return;
    /* PWR-11 is found per cue AND zone, so two findings can ask for the same
       head's cut. What the beam needs is the worst of them, taped off ONCE:
       adding them up cut twice as much off as the spill needed (one at a time
       was safe because recheck() recomputed the cut in between). */
    QHash<quint32, float> worst;
    for (const QVariantList &fix : cuts)
        for (int i = 0; i + 1 < fix.size(); i += 2)
        {
            const quint32 fid = fix.at(i).toUInt();
            worst[fid] = qMax(worst.value(fid, 0.0f), fix.at(i + 1).toFloat());
        }
    for (auto it = worst.constBegin(); it != worst.constEnd(); ++it)
    {
        FixtureRigProps rp = mp->fixtureRigProps(it.key());
        rp.maskBottom += it.value();
        mp->setFixtureRigProps(it.key(), rp);
    }
}

namespace {
/* The turn and Facing of each head, to tell what a pan fix moved from what
   it left: the jump reports "handled" whether it wrote, was cancelled, or
   had nothing it could do. Per head, so a row is counted by its own heads. */
QHash<quint32, QByteArray> headRigStates(Doc *doc, const QVariantList &heads)
{
    QHash<quint32, QByteArray> out;
    MonitorProperties *mp = doc != nullptr ? doc->monitorProperties() : nullptr;
    if (mp == nullptr)
        return out;
    for (const QVariant &v : heads)
    {
        const quint32 fid = v.toUInt();
        const FixtureRigProps rp = mp->fixtureRigProps(fid);
        out.insert(fid, QByteArray::number(rp.panTurn) + ':'
                            + QByteArray::number(double(rp.panZeroDir), 'f', 3));
    }
    return out;
}
} // namespace

bool ShowReviewPanel::fixSelected()
{
    const QList<QTreeWidgetItem *> items = selectedRows();
    /* Several rows: every one that fixes in place, in one go -- the pan
       turns of all their heads together (one step, said first), the
       suggested cuts, the footer's own fixes. A row that only goes to its
       place is left for a visit of its own (m_left). */
    if (items.count() > 1)
    {
        m_fixed = 0;
        m_left = 0;
        m_stayed = 0;
        QVariantList heads;
        QList<DirectFix> rest, panFixes;
        for (QTreeWidgetItem *item : items)
        {
            const DirectFix d = directFixOf(item);
            if (d.kind == DirectFix::PanTurn)
            {
                heads += d.data;
                panFixes << d;
            }
            else if (d.kind == DirectFix::None)
                ++m_left;
            else
                rest << d;
        }
        if (heads.isEmpty() && rest.isEmpty())
            return false;
        /* The pan turns first, all their heads in one step. Its dialog
           answers for itself and reports "handled" whichever way it went --
           turns written, Cancel, or nothing it could do -- so each row is
           counted by what actually moved: a row whose heads all sit where
           they were is still open and waits for a visit. The rest of the
           batch (the cuts, the footer's own fixes) is the user's other
           findings and goes ahead either way. */
        if (!heads.isEmpty())
        {
            const QHash<quint32, QByteArray> before = headRigStates(m_doc, heads);
            if (!runJump(this, QStringLiteral("panturn"), heads))
                return false;
            const QHash<quint32, QByteArray> after = headRigStates(m_doc, heads);
            for (const DirectFix &d : panFixes)
            {
                bool moved = false;
                for (const QVariant &v : d.data)
                {
                    const quint32 fid = v.toUInt();
                    moved = moved || after.value(fid) != before.value(fid);
                }
                if (moved)
                    ++m_fixed;
                else
                    ++m_stayed;     // a no, or nothing it could do: it is still here
            }
        }
        QList<QVariantList> cuts;
        for (const DirectFix &d : rest)
        {
            if (d.kind == DirectFix::Cut)
            {
                cuts << d.data;
                ++m_fixed;
            }
            else if (ShowStatus::instance()->runAction(d.key, this, d.data))
                ++m_fixed;
        }
        const bool cut = !cuts.isEmpty();
        applyCuts(cuts);
        if (cut && m_doc != nullptr)
        {
            m_doc->setModified();
            recheck();
        }
        return m_fixed > 0;
    }
    if (items.count() != 1)
        return false;
    QTreeWidgetItem *item = items.first();
    const QString footerKey = item->data(0, FooterKeyRole).toString();
    QString jump;
    QVariantList data;
    if (const QString desk = item->data(0, JumpRole).toString(); !desk.isEmpty())
    {
        jump = desk;            // "This computer": not the show's
        data = item->data(0, FooterDataRole).toList();
    }
    else if (!footerKey.isEmpty())
    {
        jump = QStringLiteral("status:") + footerKey;
        data = item->data(0, FooterDataRole).toList();
    }
    else
    {
        const int idx = item->data(0, IndexRole).toInt();
        if (idx < 0 || idx >= m_findings.count())
            return false;
        jump = m_findings.at(idx).jump;
        data = m_findings.at(idx).jumpData;
    }
    // A cue deleted since the check: say so, rather than go nowhere.
    m_gone = gonePlace(m_doc, jump, data);
    if (!m_gone.isEmpty())
        return false;
    return runJump(this, jump, data);
}

QString ShowReviewPanel::gonePlace(Doc *doc, const QString &jump, const QVariantList &data)
{
    if (doc == nullptr || data.isEmpty())
        return QString();
    bool ok = false;
    const quint32 id = data.first().toUInt(&ok);
    if (!ok)
        return QString();
    if (jump == QLatin1String("cue") && doc->showTree()->listOfCue(id) == nullptr)
    {
        // A cue's place, or one of its layers' (PWR-12 goes to the layer).
        for (const ShowTree::Production &p : doc->showTree()->productions())
            for (const ShowTree::CueList &list : p.lists)
                for (const ShowTree::Cue &cue : list.cues)
                    for (const ShowTree::Layer &layer : cue.layers)
                        if (layer.id == id)
                            return QString();
        return tr("That cue is gone: it was deleted after the check.");
    }
    if (jump == QLatin1String("list") && doc->showTree()->cueList(id) == nullptr)
        return tr("That cue list is gone: it was deleted after the check.");
    if (jump == QLatin1String("function") && doc->function(id) == nullptr)
        return tr("That scene or effect is gone: it was deleted after the check.");
    if (jump == QLatin1String("palette") && doc->palette(id) == nullptr)
        return tr("That palette is gone: it was deleted after the check.");
    return QString();
}

void ShowReviewPanel::openOrFix()
{
    // A Fix that changes how a cue plays is a press of Fix, never of the row.
    const QList<ReviewFinding> sel = selectedFindings();
    if (sel.count() != 1 || selectedRows().count() != 1 || !ShowReview::changesHowItPlays(sel.first().check))
    {
        fixOrSay();
        return;
    }
    m_gone = gonePlace(m_doc, sel.first().jump, sel.first().jumpData);
    if (!m_gone.isEmpty() || !runJump(this, sel.first().jump, sel.first().jumpData))
        sayCouldNotGo();
}

void ShowReviewPanel::fixOrSay()
{
    // Never a click that does nothing: the finding's place may be gone.
    m_gone.clear();
    // A cue's heading: the cue, unless its rows are fixed right here.
    if (cueHeadingAlone() && directFixCount() == 0)
    {
        const QVariantList cue { m_tree->selectedItems().first()->data(0, CueRole) };
        m_gone = gonePlace(m_doc, QStringLiteral("cue"), cue);
        if (!m_gone.isEmpty() || !runJump(this, QStringLiteral("cue"), cue))
            sayCouldNotGo();
        return;
    }
    QList<ReviewFinding> oneClicks;
    {
        // One-click rows are fixed here, together, as one undo step; any
        // other selected row is left for a visit of its own.
        QList<ReviewFinding> ones;
        int others = 0;
        // A hazard's one-click Fix only when its row is the one selected.
        const bool alone = selectedRows().count() == 1;
        for (QTreeWidgetItem *item : selectedRows())
        {
            const int idx = item->data(0, IndexRole).toInt();
            if (idx >= 0 && idx < m_findings.count()
                && (alone ? m_findings.at(idx).fixKind == ReviewFinding::OneClick && m_findings.at(idx).isOpen()
                          : bulkFixable(m_findings.at(idx))))
                ones << m_findings.at(idx);
            else
                ++others;
        }
        if (!ones.isEmpty() && others == 0)
        {
            applyOneClick(ones);
            return;
        }
        oneClicks = ones;
    }
    const int n = int(selectedRows().count());
    if (n > 1)
    {
        const bool any = fixSelected();
        if (!oneClicks.isEmpty())
        {
            // The one-click rows were counted as waiting for a visit: they are fixed here.
            const int one = applyOneClick(oneClicks);
            m_fixed += one;
            m_left = qMax(0, m_left - oneClicks.count());
        }
        QStringList said;
        if (m_fixed > 0)
            said << tr("Fixed %1.").arg(m_fixed);
        else
            // Say it, rather than leave the last click's line up.
            said << tr("Nothing fixed here.");
        if (m_left > 0)
            said << tr("%1 more need you at their place: select one and Fix ▸.").arg(m_left);
        /* Left where they are: the fix for those IS here (a no to it, or
           nothing it could do), so they are not sent anywhere. */
        if (m_stayed > 0)
            said << (m_stayed > 1 ? tr("%1 were left as they were.").arg(m_stayed)
                                  : tr("1 was left as it was."));
        if (!any && m_left == 0 && m_stayed == 0)
            said << tr("Re-check to see what is left.");
        if (!oneClicks.isEmpty() && !m_said.isEmpty())
            said << m_said;
        m_summary->setText(said.join(QLatin1Char(' ')));
        return;
    }
    if (n != 1 || fixSelected())
        return;
    // Fixed outside the app, or by hand: its words, not a place that is not there.
    const QList<ReviewFinding> sel = selectedFindings();
    if (sel.count() == 1 && sel.first().jump.isEmpty())
        m_summary->setText(sel.first().howToFix);
    else
        sayCouldNotGo();
}

void ShowReviewPanel::sayCouldNotGo()
{
    m_summary->setText(m_gone.isEmpty()
                       ? tr("⚠ Couldn't go there: it changed or is gone. Re-check.")
                       : QStringLiteral("⚠ ") + m_gone + QLatin1Char(' ') + tr("Re-check to clear it."));
}

bool ShowReviewPanel::cueHeadingAlone() const
{
    const QList<QTreeWidgetItem *> sel = m_tree->selectedItems();
    return sel.count() == 1 && sel.first()->data(0, CueRole).isValid();
}

QString ShowReviewPanel::actionOf(const ReviewFinding &finding)
{
    return finding.jump.startsWith(QLatin1String("status:"))
        ? ShowStatus::instance()->actionLabel(finding.jump.mid(7)) : QString();
}

QString ShowReviewPanel::levelKeyOfJump(const QString &jump)
{
    if (jump.startsWith(QStringLiteral("status:")))
        return ShowStatus::instance()->actionLevel(jump.mid(7));
    if (jump == QLatin1String("hazardkeys") || jump == QLatin1String("deskroles")
        || jump == QLatin1String("board") || jump == QLatin1String("estop"))
        return QStringLiteral("surfaces.setup");
    if (jump == QLatin1String("gobowheels"))
        return QStringLiteral("fixtures.rules");
    return QString();
}

bool ShowReviewPanel::runJump(QWidget *parent, const QString &jumpTo, const QVariantList &jumpData)
{
    QString jump = jumpTo;
    QVariantList data = jumpData;
    /* A fix whose place the level hides says so, with the switch: it is
       not a way round the level, and not a click that does nothing. */
    const QString levelKey = levelKeyOfJump(jump);
    if (!levelKey.isEmpty() && !ShowLevel::shown(levelKey))
    {
        ShowLevel::instance()->offer(levelKey);
        return true;
    }
    if (jump.startsWith(QStringLiteral("status:")))
    {
        // The footer's own fix for it (Patch…, Re-patch…, Open Connections).
        const QString key = jump.mid(7);
        if (!ShowStatus::instance()->actionLabel(key).isEmpty())
            return ShowStatus::instance()->runAction(key, parent, data);
        // The tab alone: what the data names may not be a light.
        jump = QStringLiteral("fixtures");
        data.clear();
    }
    return s_jumper ? s_jumper(parent, jump, data) : false;
}

void ShowReviewPanel::applySuggestedCut()
{
    const QList<ReviewFinding> sel = selectedFindings();
    MonitorProperties *mp = m_doc != nullptr ? m_doc->monitorProperties() : nullptr;
    if (sel.count() != 1 || mp == nullptr)
        return;
    applyCut(sel.first().fixMask);
    m_doc->setModified();
    recheck();
}

void ShowReviewPanel::slotAccept()
{
    const QList<ReviewFinding> sel = selectedFindings();
    if (sel.isEmpty())
        return;
    if (allMeantRows(sel, true))
    {
        markMeantSelected(true);        // no note: the mark is the answer
        return;
    }
    QString note, by;
    if (askAcceptNote(this, sel, &note, &by))
        acceptSelected(note, by);
}

bool ShowReviewPanel::askAcceptNote(QWidget *parent, const QList<ReviewFinding> &sel,
                                    QString *noteOut, QString *byOut)
{
    if (sel.isEmpty())
        return false;
    QDialog dlg(parent);
    dlg.setWindowTitle(tr("Not a Problem"));
    QFormLayout *form = new QFormLayout(&dlg);
    QLabel *what = new QLabel(sel.count() == 1 ? sel.first().message
                                               : tr("%n finding(s)", "", sel.count()), &dlg);
    what->setWordWrap(true);
    form->addRow(what);
    QLineEdit *note = new QLineEdit(&dlg);
    note->setObjectName(QStringLiteral("showReviewNote"));
    note->setPlaceholderText(tr("Why it isn't a problem here (saved with the show)"));
    if (sel.count() == 1 && sel.first().state == ReviewFinding::Changed)
        note->setText(sel.first().acceptedNote);
    form->addRow(tr("Note:"), note);
    QLineEdit *by = new QLineEdit(ShowReview::defaultName(), &dlg);
    by->setObjectName(QStringLiteral("showReviewBy"));
    form->addRow(tr("Your name:"), by);
    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    box->button(QDialogButtonBox::Ok)->setText(tr("Not a Problem"));
    box->button(QDialogButtonBox::Ok)->setEnabled(!note->text().trimmed().isEmpty());
    connect(note, &QLineEdit::textChanged, box, [box](const QString &t) {
        box->button(QDialogButtonBox::Ok)->setEnabled(!t.trimmed().isEmpty());
    });
    connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(box);
    dlg.resize(480, dlg.sizeHint().height());
    if (dlg.exec() != QDialog::Accepted)
        return false;
    if (by->text().trimmed() != ShowReview::defaultName())
        ShowReview::setDefaultName(by->text());
    if (noteOut != nullptr)
        *noteOut = note->text();
    if (byOut != nullptr)
        *byOut = by->text();
    return true;
}

void ShowReviewPanel::slotContextMenu(const QPoint &pos)
{
    QTreeWidgetItem *item = m_tree->itemAt(pos);
    if (item == nullptr || m_doc == nullptr)
        return;
    if (!item->isSelected())
    {
        m_tree->clearSelection();
        item->setSelected(true);
    }
    const QList<ReviewFinding> sel = selectedFindings();
    if (sel.isEmpty())
        return;
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("showReviewRowMenu"));
    menu.setToolTipsVisible(true);
    fillRowMenu(&menu, sel);
    // Several rows: their fixes in place, in one go (as the Fix button).
    const int direct = selectedRows().count() > 1 ? directFixCount() : 0;
    if (direct > 0)
    {
        QAction *all = menu.addAction(tr("Fix Selected (%1)").arg(direct));
        all->setObjectName(QStringLiteral("reviewFixSelected"));
        all->setToolTip(m_fix->toolTip());
        connect(all, &QAction::triggered, this, [this]() { fixOrSay(); });
        menu.addSeparator();
    }
    {
        ContextMenu cm(&menu);
        ShowReviewMarker::fillMenu(cm, m_doc, sel, this, 10, false);
    }
    if (!menu.isEmpty())
        menu.exec(m_tree->viewport()->mapToGlobal(pos));
}

QMenu *ShowReviewPanel::buildRowMenu(QWidget *parent)
{
    QMenu *menu = new QMenu(parent);
    menu->setObjectName(QStringLiteral("showReviewRowMenu"));
    menu->setToolTipsVisible(true);
    fillRowMenu(menu, selectedFindings());
    return menu;
}

/* The fix first (what the row's button does), then How to Fix and Copy;
   Accept / Un-accept come after from ShowReviewMarker::fillMenu. */
void ShowReviewPanel::fillRowMenu(QMenu *menu, const QList<ReviewFinding> &sel)
{
    if (sel.isEmpty())
        return;
    int ones = 0;
    for (const ReviewFinding &f : sel)
        ones += bulkFixable(f) ? 1 : 0;
    const ReviewFinding first = sel.first();
    if (sel.count() == 1 && first.fixKind != ReviewFinding::Manual)
    {
        const QString does = actionOf(first);
        QAction *a = menu->addAction(first.fixKind == ReviewFinding::OneClick ? tr("Fix")
                                     : does.isEmpty() ? tr("Go There") : does);
        a->setObjectName(QStringLiteral("reviewRowFix"));
        a->setToolTip(first.howToFix);
        connect(a, &QAction::triggered, this, [this]() { fixOrSay(); });
    }
    else if (sel.count() > 1 && ones > 0)
    {
        QAction *a = menu->addAction(tr("Fix %1 One-Click Findings").arg(ones));
        a->setObjectName(QStringLiteral("reviewRowFix"));
        connect(a, &QAction::triggered, this, [this]() { fixOrSay(); });
    }
    if (sel.count() == 1)
    {
        QAction *how = menu->addAction(tr("How to Fix…"));
        how->setObjectName(QStringLiteral("reviewRowHow"));
        connect(how, &QAction::triggered, this, [this, first]() { showHowToFix(first); });
    }
    QAction *copy = menu->addAction(tr("Copy"));
    copy->setObjectName(QStringLiteral("reviewRowCopy"));
    connect(copy, &QAction::triggered, this, [sel]() {
        QStringList lines;
        for (const ReviewFinding &f : sel)
            lines << QStringLiteral("%1  %2\n%3").arg(f.check, f.message,
                                                     tr("How to fix: %1").arg(f.howToFix));
        QApplication::clipboard()->setText(lines.join(QStringLiteral("\n\n")));
    });
    menu->addSeparator();
}

void ShowReviewPanel::showHowToFix(const ReviewFinding &f)
{
    QString kind;
    switch (f.fixKind)
    {
        case ReviewFinding::OneClick: kind = tr("One click: Fix does this and says what it did; one undo step."); break;
        case ReviewFinding::GoThere:
            kind = actionOf(f).isEmpty() ? tr("Go There opens the place with the item selected; the change is yours.")
                                         : tr("Fix ▸ here is the footer's own: %1.").arg(actionOf(f));
            break;
        default: kind = tr("By hand: it needs a decision or work that can't be done for you."); break;
    }
    QMessageBox::information(this, tr("How to Fix %1").arg(f.check),
                             QStringLiteral("%1\n\n%2\n\n%3").arg(f.message, f.howToFix, kind));
}

QPushButton *ShowReviewPanel::rowButton(const QString &key) const
{
    return m_rowButtons.value(key).data();
}

int ShowReviewPanel::safeCount() const
{
    // In view: the rows the filter and search leave listed.
    int n = 0;
    QTreeWidgetItemIterator it(m_tree);
    while (*it)
    {
        const int idx = (*it)->data(0, IndexRole).toInt();
        if (idx >= 0 && idx < m_findings.count() && bulkFixable(m_findings.at(idx)))
            ++n;
        ++it;
    }
    return n;
}

int ShowReviewPanel::fixAllSafe()
{
    QList<ReviewFinding> ones;
    QTreeWidgetItemIterator it(m_tree);
    while (*it)
    {
        const int idx = (*it)->data(0, IndexRole).toInt();
        if (idx >= 0 && idx < m_findings.count() && bulkFixable(m_findings.at(idx)))
            ones << m_findings.at(idx);
        ++it;
    }
    if (ones.isEmpty())
        return 0;
    const int n = applyOneClick(ones);
    return n;
}

void ShowReviewPanel::slotWhy()
{
    const QList<ReviewFinding> sel = selectedFindings();
    if (sel.count() != 1)
        return;
    const ShowReview::Check *c = ShowReview::check(sel.first().check);
    if (c == nullptr)
        return;
    QMessageBox::information(this, QStringLiteral("%1 %2").arg(c->id, c->title), c->why);
}

void ShowReviewPanel::slotTurnOff()
{
    const QList<ReviewFinding> sel = selectedFindings();
    if (sel.count() != 1 || m_doc == nullptr)
        return;
    const ShowReview::Check *c = ShowReview::check(sel.first().check);
    bool ok = false;
    const QString note = QInputDialog::getText(this, tr("Turn Check Off"),
        tr("Turn %1 (%2) off for this show. Why doesn't it apply here?")
            .arg(sel.first().check, c != nullptr ? c->title : QString()),
        QLineEdit::Normal, QString(), &ok);
    if (ok && !note.trimmed().isEmpty())
        m_doc->showReview()->turnOff(sel.first().check, note, ShowReview::defaultName());
}


/****************************************************************************
 * One-click fixes
 ****************************************************************************/

namespace {

struct OneFix
{
    bool ok = false;
    QString said;
    std::function<void()> undo;
};

/* The first address in @a fx's universe (then the others) where it fits
   without touching another fixture or the venue's kept channels. */
bool freeHome(Doc *doc, Fixture *fx, quint32 *universe, quint32 *address)
{
    const quint32 unis = doc->inputOutputMap()->universesCount();
    QList<quint32> order;
    order << fx->universe();
    for (quint32 u = 0; u < unis; ++u)
        if (u != fx->universe())
            order << u;
    for (quint32 u : order)
        for (quint32 a = 0; a + fx->channels() <= 512; ++a)
        {
            if (u == fx->universe() && a == fx->address() && fx->isPatched())
                continue;
            if (doc->canPatchFixtures({ { fx->id(), u, a } }))
            {
                *universe = u;
                *address = a;
                return true;
            }
        }
    return false;
}

OneFix movedToFree(Doc *doc, const ReviewFinding &f, QSet<quint32> *moved)
{
    OneFix r;
    QList<Fixture *> fxs;
    for (const QString &t : f.targets)
        if (t.startsWith(QLatin1String("fx:")))
            if (Fixture *fx = doc->fixture(t.mid(3).toUInt()))
                fxs << fx;
    if (fxs.isEmpty())
        return r;
    // The one that moves: a fixture the file put on another's channels, else
    // the later of the two (the first stays where it was).
    Fixture *mv = fxs.first();
    for (Fixture *fx : fxs)
    {
        if (fx->addressClash() && !mv->addressClash())
            mv = fx;
        else if (fx->addressClash() == mv->addressClash()
                 && (fx->universe() << 9 | fx->address()) > (mv->universe() << 9 | mv->address()))
            mv = fx;
    }
    if (moved->contains(mv->id()))
        return r;           // an earlier finding in this batch already moved it
    quint32 u = 0, a = 0;
    if (!freeHome(doc, mv, &u, &a))
    {
        r.said = ShowReviewPanel::tr("No free address fits %1: patch it by hand.").arg(mv->name());
        return r;
    }
    const quint32 fid = mv->id(), ou = mv->universe(), oa = mv->address();
    const bool wasClash = mv->addressClash(), wasPatched = mv->isPatched();
    const QString was = QStringLiteral("%1/%2").arg(ou + 1).arg(oa + 1);
    if (!doc->patchFixtures({ { fid, u, a } }))
        return r;
    moved->insert(fid);
    r.ok = true;
    r.said = ShowReviewPanel::tr("Moved %1 from %2 to %3/%4 (first free fit).")
                 .arg(mv->name(), was).arg(u + 1).arg(a + 1);
    QPointer<Doc> d(doc);
    r.undo = [d, fid, ou, oa, wasClash, wasPatched]() {
        if (d.isNull())
            return;
        if (wasPatched && d->canPatchFixtures({ { fid, ou, oa } }))
            d->patchFixtures({ { fid, ou, oa } });
        else if (Fixture *fx = d->fixture(fid))
        {
            d->unpatchFixture(fid);
            fx->setUniverse(ou);
            fx->setAddress(oa);
            fx->setAddressClash(wasClash);
        }
    };
    return r;
}

/* FIX-29: an old show's hazard type row moved onto its fixtures. Undone,
   the row is back beside them; what they were given they keep (only ever
   tighter). */
OneFix movedType(Doc *doc, const ReviewFinding &f)
{
    OneFix r;
    OutputRuleKeeper *k = doc->outputRuleKeeper();
    const QString key = f.jumpData.isEmpty() ? QString() : f.jumpData.first().toString();
    if (k == nullptr)
        return r;
    OutputRuleKeeper::HazardType row;
    for (const OutputRuleKeeper::HazardType &t : k->hazardTypes())
        if (t.key() == key)
            row = t;
    if (!k->moveTypeToFixtures(key, &r.said))
        return r;
    r.ok = true;
    r.said = ShowReviewPanel::tr("%1's hazard type is now on its fixtures. Every hazard was disarmed.")
                 .arg(OutputRuleKeeper::typeName(row));
    QPointer<Doc> d(doc);
    auto spent = std::make_shared<bool>(false);     // the panel's undo and the Monitor's share this step
    r.undo = [d, row, spent]() {
        if (*spent || d.isNull() || d->outputRuleKeeper() == nullptr || d->mode() == Doc::Operate)
            return;
        *spent = true;
        QList<OutputRuleKeeper::HazardType> rows = d->outputRuleKeeper()->hazardTypes();
        rows << row;
        d->outputRuleKeeper()->setHazardTypes(rows, d->outputRuleKeeper()->hazardTypesGeneration());
    };
    return r;
}

/* CUE-18: every use of the reusable takes the first use's fades, a step of
   the Show Tree's own undo. */
OneFix sharedFades(Doc *doc, const ReviewFinding &f)
{
    OneFix r;
    ShowTreeController *st = doc->showTree();
    const quint32 cue = f.jumpData.value(0).toUInt();
    const quint32 reusable = f.jumpData.value(1).toUInt();
    if (!st->shareReusableFades(reusable))
    {
        r.said = ShowReviewPanel::tr("Nothing to change: the uses have the same fades now.");
        return r;
    }
    r.ok = true;
    const ShowTree::CueList *list = st->listOfCue(cue);
    r.said = ShowReviewPanel::tr("Every use of '%1' now has the fades it has in %2.")
                 .arg(st->reusableName(reusable), list != nullptr ? st->cueLabel(*list, list->indexOf(cue))
                                                                  : ShowReviewPanel::tr("its first use"));
    return r;
}

} // namespace

bool ShowReviewPanel::undoLast()
{
    if (!m_undoLast)
        return false;
    const std::function<void()> undo = m_undoLast;
    m_undoLast = nullptr;
    undo();
    recheck();
    return true;
}

int ShowReviewPanel::applyOneClick(const QList<ReviewFinding> &findings)
{
    if (m_doc == nullptr)
        return 0;
    /* Q358: a fix that edits the patch follows the Operate lock -- the
       Design button (and its questions), never done from here. */
    const bool patches = std::any_of(findings.constBegin(), findings.constEnd(), [](const ReviewFinding &f) {
        return f.check == QLatin1String("PAT-01") || f.check == QLatin1String("PAT-02")
               || f.check == QLatin1String("FIX-29");
    });
    if (m_doc->mode() == Doc::Operate)
    {
        m_said = !patches ? (m_doc->isRehearsalMode() ? tr("The show is in Rehearsal: press Design, then Fix.")
                                                      : tr("The show is in Operate: press Design, then Fix."))
            : m_doc->isRehearsalMode()
            ? tr("The show is in Rehearsal and its patch is locked: press Design, then Fix.")
            : tr("The show is in Operate and its patch is locked: press Design, then Fix.");
        m_summary->setText(m_said);
        return 0;
    }
    if (patches && !ShowSettingsDialog::confirmPatchUnlock(m_doc, this, tr("Fix the patch")))
        return 0;
    QStringList said;
    QList<std::function<void()>> undos;
    int fixed = 0;
    QSet<quint32> movedIds;
    for (const ReviewFinding &f : findings)
    {
        OneFix r;
        if (f.check == QLatin1String("PAT-01") || f.check == QLatin1String("PAT-02"))
            r = movedToFree(m_doc, f, &movedIds);
        else if (f.check == QLatin1String("FIX-29"))
            r = movedType(m_doc, f);
        else if (f.check == QLatin1String("CUE-18"))
            r = sharedFades(m_doc, f);
        if (!r.said.isEmpty())
            said << r.said;
        if (!r.ok)
            continue;
        ++fixed;
        if (r.undo)
            undos << r.undo;
    }
    if (fixed > 0 && undos.isEmpty())
        m_doc->setModified();       // its undo step is the Show Tree's own
    else if (fixed > 0)
    {
        m_doc->setModified();
        QPointer<Doc> d(m_doc);
        const QList<std::function<void()>> list = undos;
        m_undoLast = [list]() {
            for (int i = list.count() - 1; i >= 0; --i)
                list.at(i)();
        };
        if (Monitor *mon = Monitor::instance())
            mon->pushUndoCallback(m_undoLast);
        if (fixed > 1)
            said.prepend(tr("Fixed %1 findings (one undo step).").arg(fixed));
    }
    m_said = said.isEmpty() ? tr("Nothing to fix here.") : said.join(QLatin1Char(' '));
    recheck();
    m_summary->setText(m_said);
    return fixed;
}
