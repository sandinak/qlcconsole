/*
  Q Light Controller Plus
  patchinventorydialog.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QSet>
#include <algorithm>
#include <climits>

#include <QComboBox>
#include <QSettings>
#include <QCheckBox>
#include <QStandardItemModel>
#include "patchlist.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "patchinventorydialog.h"
#include "statecolours.h"
#include "monitor.h"
#include "universecombo.h"
#include "networktopology.h"
#include "inputoutputmap.h"
#include "programmercontroller.h"
#include "venuecorrections.h"
#include "fixture.h"
#include "showsettingsdialog.h"
#include "monitorproperties.h"
#include "doc.h"

#define COL_NAME    0
#define COL_MODEL   1
#define COL_MODE    2
#define COL_CH      3
#define COL_CONN    4
#define COL_UNI     5
#define COL_ADDR    6
#define COL_VIA     7
#define COL_STATUS  8

// Per-row proximity proposal, kept on the Via cell.
#define ROLE_NODE     (Qt::UserRole)
#define ROLE_PORT     (Qt::UserRole + 1)
#define ROLE_CLAIMS   (Qt::UserRole + 2)
#define ROLE_DIST     (Qt::UserRole + 3)
#define ROLE_PLANUNI  (Qt::UserRole + 4)

// In takenByOthers(): a channel the applied venue keeps, not a fixture's.
#define VENUE_KEEPS   UINT_MAX

static bool isGenericDimmer(const Fixture *fx)
{
    return fx->fixtureDef() == NULL
        || (fx->fixtureDef()->manufacturer() == KXMLFixtureGeneric
            && fx->fixtureDef()->model() == KXMLFixtureGeneric);
}

PatchInventoryDialog::PatchInventoryDialog(Doc *doc, const QList<quint32> &fixtureIds, QWidget *parent)
    : QDialog(parent)
    , m_doc(doc)
    , m_proximity(NULL)
    , m_placeUni(NULL)
    , m_placeAddr(NULL)
    , m_placeHow(NULL)
    , m_filling(false)
{
    setProperty("helpTopic", QStringLiteral("fixture-manager.md#patching-the-patch-dialog"));
    resize(960, 560);

    foreach (quint32 id, fixtureIds)
        if (m_doc->fixture(id) != NULL && !m_ids.contains(id))
            m_ids << id;
    if (m_ids.isEmpty())
    {
        foreach (Fixture *fx, m_doc->fixtures())
            if (fx != NULL && !fx->isPatched())
                m_ids << fx->id();
    }
    bool anyPatched = false;
    foreach (quint32 id, m_ids)
        anyPatched = anyPatched || m_doc->fixture(id)->isPatched();
    setWindowTitle(anyPatched ? tr("Patch / Re-address") : tr("Patch Inventory"));

    QVBoxLayout *root = new QVBoxLayout(this);
    /* Short enough to be whole in the dialog's smallest size: the layout's
       smallest height for a wrapped label is a line or so under its text. */
    QLabel *intro = new QLabel(tr("Proposed homes for the staged fixtures. A DMX fixture on the plot goes to "
                                  "the nearest node port with room (Via); the rest fill the first free "
                                  "channels; each network fixture IP gets a universe of its own (unicast). "
                                  "Pick each mode (it sets the DMX footprint), edit any universe or address, "
                                  "then Apply. Fixtures already patched start where they are. Place moves "
                                  "the selected rows as a block."), this);
    intro->setObjectName(QStringLiteral("patchIntro"));
    intro->setWordWrap(true);
    root->addWidget(intro);

    // Only worth offering when some node port has somewhere to be.
    bool anyAnchor = false;
    foreach (const NetworkNode &n, m_doc->networkTopology()->nodes())
        foreach (const NetworkPort &p, n.ports)
        {
            double x, y;
            anyAnchor = anyAnchor || NetworkTopology::proximityAnchor(n, p, x, y);
        }
    m_proximity = new QCheckBox(tr("Place by nearest node"), this);
    m_proximity->setChecked(anyAnchor);
    m_proximity->setEnabled(anyAnchor);
    m_proximity->setToolTip(anyAnchor
        ? tr("A DMX fixture on the plot goes to the nearest node port (its receiver, for "
             "wireless) with room; a free port on that node takes a new universe")
        : tr("Place network nodes on the plot (Lighting Studio) to patch by proximity"));
    root->addWidget(m_proximity);

    // Place: the selected rows (or all of them) at one universe and address.
    QHBoxLayout *placeRow = new QHBoxLayout;
    placeRow->addWidget(new QLabel(tr("Place selected at universe"), this));
    m_placeUni = new UniverseCombo(m_doc, 1, this);
    placeRow->addWidget(m_placeUni);
    placeRow->addWidget(new QLabel(tr("address"), this));
    m_placeAddr = new QSpinBox(this);
    m_placeAddr->setRange(1, 512);
    placeRow->addWidget(m_placeAddr);
    m_placeHow = new QComboBox(this);
    m_placeHow->setObjectName(QStringLiteral("placeHow"));
    m_placeHow->addItem(tr("into the free space"));
    m_placeHow->addItem(tr("keeping their spacing"));
    m_placeHow->addItem(tr("packed together"));
    m_placeHow->addItem(tr("one universe each, counting up"));
    m_placeHow->setToolTip(tr("Into the free space arranges them around what is already in the "
                              "universe: the ones there that clash with nothing stay put, the rest "
                              "fill the gaps; any that have no room are flagged and left where they "
                              "were, with the choice to carry on into the next universe or fit by "
                              "changing modes. "
                              "Keeping their spacing moves the patched fixtures as one block, "
                              "gaps and all. Packed puts every fixture in the first free channels "
                              "from there on, around whatever else is in the universe, and "
                              "carries on into the next universe when one fills. One universe "
                              "each gives the first row that universe, the next the one after, "
                              "and so on -- each at that address (a row of lanterns, a node's "
                              "ports)."));
    /* How, in what order and Place on a line of their own: on one, the row
       was wider than a laptop's screen (UX-34). */
    QHBoxLayout *placeHowRow = new QHBoxLayout;
    placeHowRow->addWidget(m_placeHow);
    QPushButton *place = new QPushButton(tr("Place"), this);
    /* One addressing scheme, the same every time ("we need a clean way to
       set the addressing scheme consistent"): the rows show it, and Place
       addresses them in it. */
    placeHowRow->addSpacing(12);
    placeHowRow->addWidget(new QLabel(tr("in order"), this));
    m_order = new QComboBox(this);
    m_order->setObjectName(QStringLiteral("addressOrder"));
    m_order->addItem(tr("by name"), int(PatchPlanner::ByName));
    m_order->addItem(tr("movers first, then by kind"), int(PatchPlanner::ByKind));
    m_order->addItem(tr("as they hang"), int(PatchPlanner::AsTheyHang));
    m_order->setToolTip(tr("The order the fixtures are addressed in, and listed: by name (numbers "
                           "count as numbers); movers, then scanners, pixel bars, beam bars, washes, "
                           "strobes, dimmers, effects and atmospherics, each by name; or structure "
                           "by structure, in their order along it"));
    {
        QSettings settings;
        const int i = m_order->findData(settings.value(QStringLiteral("patch/addressOrder"),
                                                       int(PatchPlanner::ByName)).toInt());
        m_order->setCurrentIndex(qMax(0, i));
    }
    place->setToolTip(tr("Move the selected rows -- every row when none is selected"));
    placeHowRow->addWidget(m_order);
    placeHowRow->addWidget(place);
    placeHowRow->addStretch();
    placeRow->addStretch();
    root->addLayout(placeRow);
    root->addLayout(placeHowRow);

    /* Like structures patched alike ("the lights on T1, 2, 3, 4 .. should all
       be addressed the same in the single U"): offered when these fixtures
       hang on more than one structure. */
    QStringList structures;
    foreach (quint32 id, m_ids)
    {
        const QString key = PatchPlanner::mountKey(m_doc, id);
        if (!key.isEmpty() && !structures.contains(key))
            structures << key;
    }
    if (structures.size() > 1)
    {
        QHBoxLayout *matchRow = new QHBoxLayout;
        matchRow->addWidget(new QLabel(tr("Patch the others like"), this));
        m_matchPattern = new QComboBox(this);
        m_matchPattern->setObjectName(QStringLiteral("matchPattern"));
        foreach (const QString &key, structures)
            m_matchPattern->addItem(PatchPlanner::structureName(m_doc, key), key);
        m_matchPattern->setToolTip(tr("Every fixture on the other structures takes the address of "
                                      "the one in its place on this one -- paired by where they "
                                      "hang -- in its own structure's universe"));
        matchRow->addWidget(m_matchPattern);
        QPushButton *match = new QPushButton(tr("Match"), this);
        match->setObjectName(QStringLiteral("matchButton"));
        matchRow->addWidget(match);
        matchRow->addStretch();
        root->addLayout(matchRow);
        connect(match, &QPushButton::clicked, this, [this]() {
            matchStructures(m_matchPattern->currentData().toString());
        });
    }

    m_table = new QTableWidget(0, 9, this);
    m_table->setObjectName("patchTable");
    m_table->setHorizontalHeaderLabels({ tr("Fixture"), tr("Model"), tr("Mode"), tr("Ch"), tr("Connection"),
                                         tr("Universe"), tr("Address"), tr("Via"), tr("Status") });
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(COL_NAME, QHeaderView::Stretch);
    /* Every column but the name is as wide as its longest entry (the mode and
       universe are combo boxes), so no row reads "Effect (15ch" and the
       status is not cut. */
    for (int col : { COL_MODEL, COL_MODE, COL_CH, COL_CONN, COL_UNI, COL_ADDR, COL_VIA, COL_STATUS })
        m_table->horizontalHeader()->setSectionResizeMode(col, QHeaderView::ResizeToContents);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    root->addWidget(m_table, 1);

    m_summary = new QLabel(this);
    m_summary->setObjectName("patchSummary");
    root->addWidget(m_summary);
    /* Fixtures a fit found no room for ("flag if it goes over 1 U .. tho I
       want the option to continue that patch"). */
    m_fitBar = new QWidget(this);
    m_fitBar->setObjectName(QStringLiteral("fitBar"));
    QHBoxLayout *fitLay = new QHBoxLayout(m_fitBar);
    fitLay->setContentsMargins(0, 0, 0, 0);
    m_fitText = new QLabel(m_fitBar);
    m_fitText->setWordWrap(true);
    m_fitText->setStyleSheet(QStringLiteral("QLabel { color: #d08a2a; }"));
    fitLay->addWidget(m_fitText, 1);
    QPushButton *carryOn = new QPushButton(tr("Carry on into the Next Universe"), m_fitBar);
    carryOn->setObjectName(QStringLiteral("fitCarryOn"));
    carryOn->setToolTip(tr("Put the ones without room in the next universe(s), packed"));
    fitLay->addWidget(carryOn);
    m_fitModes = new QPushButton(tr("Fit by Changing Modes"), m_fitBar);
    m_fitModes->setObjectName(QStringLiteral("fitByModes"));
    m_fitModes->setToolTip(tr("Step the biggest fixtures down to smaller modes, one at a time, "
                              "until they all fit -- only to modes they can take. Apply changes "
                              "their modes."));
    fitLay->addWidget(m_fitModes);
    m_fitBar->hide();
    root->addWidget(m_fitBar);
    connect(carryOn, &QPushButton::clicked, this, [this]() {
        QList<int> rows;
        for (int r = 0; r < m_table->rowCount(); r++)
            if (QTableWidgetItem *name = m_table->item(r, COL_NAME))
                if (m_fitIds.contains(name->data(Qt::UserRole).toUInt()))
                    rows << r;
        fitRows(m_fitUniverse, m_fitAddress, true, rows);
    });
    connect(m_fitModes, &QPushButton::clicked, this, [this]() { fitByChangingModes(); });

    m_matchProblems = new QLabel(this);
    m_matchProblems->setWordWrap(true);
    m_matchProblems->setStyleSheet(QStringLiteral("QLabel { color: #d08a2a; }"));
    m_matchProblems->hide();
    root->addWidget(m_matchProblems);

    QHBoxLayout *btns = new QHBoxLayout;
    QPushButton *replan = new QPushButton(tr("Re-plan"), this);
    replan->setToolTip(tr("Discard your edits and propose again"));
    btns->addWidget(replan);
    /* Why Apply is off, next to it, and the quick way out: a greyed button
       that says nothing leaves you guessing ("unable to repatch this ..
       apply doesn't enable"). */
    m_whyNot = new QLabel(this);
    m_whyNot->setObjectName(QStringLiteral("patchWhyNot"));
    m_whyNot->setWordWrap(true);
    m_whyNot->setTextFormat(Qt::PlainText);
    m_whyNot->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_whyNot->setStyleSheet(StateColours::textStyle(StateColours::Warn));
    btns->addWidget(m_whyNot, 1);
    m_nextFree = new QPushButton(this);
    m_nextFree->setObjectName(QStringLiteral("patchNextFree"));
    m_nextFree->setAutoDefault(false);      // Enter in an address never moves it
    m_nextFree->setToolTip(tr("Move what is in conflict to the next address with room for it, "
                              "in the same universe. Nothing is patched until Apply."));
    btns->addWidget(m_nextFree);
    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_apply = bb->addButton(tr("Apply"), QDialogButtonBox::AcceptRole);
    m_apply->setObjectName("patchApply");
    btns->addWidget(bb);
    root->addLayout(btns);

    connect(replan, &QPushButton::clicked, this, &PatchInventoryDialog::slotReplan);
    connect(m_nextFree, &QPushButton::clicked, this, &PatchInventoryDialog::useNextFree);
    connect(m_proximity, &QCheckBox::toggled, this, &PatchInventoryDialog::slotReplan);
    connect(place, &QPushButton::clicked, this, &PatchInventoryDialog::slotPlace);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);

    fill(initialPlan());
    sortRows();
    connect(m_order, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        QSettings settings;
        settings.setValue(QStringLiteral("patch/addressOrder"), m_order->currentData().toInt());
        sortRows();
    });
}

QList<quint32> PatchInventoryDialog::inAddressOrder(const QList<quint32> &ids) const
{
    return PatchPlanner::ordered(m_doc, ids, PatchPlanner::AddressOrder(
        m_order != nullptr ? m_order->currentData().toInt() : int(PatchPlanner::ByName)));
}

void PatchInventoryDialog::setAddressOrder(int order)
{
    const int i = m_order->findData(order);
    if (i >= 0)
        m_order->setCurrentIndex(i);
    sortRows();
}

void PatchInventoryDialog::sortRows()
{
    // The table in the addressing order, everything as edited kept.
    QList<PatchPlanner::Assignment> plan = currentPlan();
    QHash<quint32, PatchPlanner::Assignment> byId;
    QList<quint32> ids;
    QHash<quint32, QLCFixtureMode *> modes;
    QHash<quint32, quint32> dimmers;
    foreach (const PatchPlanner::Assignment &a, plan)
    {
        byId.insert(a.fixtureId, a);
        ids << a.fixtureId;
        if (a.mode != NULL)
            modes.insert(a.fixtureId, a.mode);
        if (a.dimmerChannels > 0)
            dimmers.insert(a.fixtureId, a.dimmerChannels);
    }
    const QList<quint32> order = inAddressOrder(ids);
    if (order == ids)
        return;
    QList<PatchPlanner::Assignment> sorted;
    foreach (quint32 id, order)
        sorted << byId.value(id);
    fill(sorted, modes, dimmers);
}

QList<PatchPlanner::Assignment> PatchInventoryDialog::initialPlan(
    const QHash<quint32, quint32> &channelOverride) const
{
    // Patched fixtures first, in address order, where they are now; then the
    // inventory, as planned.
    QList<Fixture *> patched;
    QList<quint32> staged;
    foreach (quint32 id, m_ids)
    {
        Fixture *fx = m_doc->fixture(id);
        if (fx == NULL)
            continue;
        if (fx->isPatched())
            patched << fx;
        else
            staged << id;
    }
    std::sort(patched.begin(), patched.end(), [](Fixture *a, Fixture *b) {
        return a->universeAddress() < b->universeAddress();
    });

    QList<PatchPlanner::Assignment> out;
    foreach (Fixture *fx, patched)
    {
        PatchPlanner::Assignment a;
        a.fixtureId = fx->id();
        a.universe = fx->universe();
        a.address = fx->address();
        out << a;
    }
    foreach (PatchPlanner::Assignment a, planner().plan(staged, channelOverride))
    {
        // Say where a clash wanted to be, and whose channels those are.
        Fixture *fx = m_doc->fixture(a.fixtureId);
        if (fx != NULL && fx->addressClash())
        {
            Fixture *owner = m_doc->fixture(m_doc->fixtureForAddress(fx->universeAddress()));
            const QString clash = owner != NULL
                ? tr("the show file has it at universe %1, address %2, over %3")
                      .arg(fx->universe() + 1).arg(fx->address() + 1).arg(owner->name())
                : tr("the show file has it at universe %1, address %2, over another fixture")
                      .arg(fx->universe() + 1).arg(fx->address() + 1);
            a.note = a.note.isEmpty() ? clash : clash + QStringLiteral("; ") + a.note;
        }
        out << a;
    }
    return out;
}

void PatchInventoryDialog::slotPlace()
{
    QList<int> rows;
    foreach (const QModelIndex &idx, m_table->selectionModel()->selectedRows())
        rows << idx.row();
    std::sort(rows.begin(), rows.end());
    const quint32 uni = m_placeUni->universe(), addr = quint32(m_placeAddr->value() - 1);
    switch (m_placeHow->currentIndex())
    {
        case 0: fitRows(uni, addr, false, rows); break;
        case 1: placeRows(uni, addr, true, rows); break;
        case 2: placeRows(uni, addr, false, rows); break;
        default: placeCountingUp(uni, addr, rows); break;
    }
}

int PatchInventoryDialog::fitRows(quint32 universe, quint32 address, bool carryOn, const QList<int> &rows)
{
    QList<int> which = rows;
    if (which.isEmpty())
        for (int r = 0; r < m_table->rowCount(); r++)
            which << r;
    QList<quint32> ids;
    foreach (int r, which)
        if (QTableWidgetItem *name = m_table->item(r, COL_NAME))
            ids << name->data(Qt::UserRole).toUInt();
    ids = inAddressOrder(ids);

    const QHash<quint32, quint32> overrides = channelOverrides();
    QHash<quint32, QPair<quint32, quint32> > elsewhere;
    foreach (const PatchPlanner::Assignment &a, currentPlan())
        if (!ids.contains(a.fixtureId))
            elsewhere.insert(a.fixtureId, qMakePair((a.universe << 9) | a.address,
                                                    overrides.value(a.fixtureId)));
    const QList<PatchPlanner::Assignment> plan =
        planner().fit(ids, universe, address, carryOn, overrides, elsewhere);
    setRowAddresses(plan);

    // Without room: say so, and offer the ways on.
    QStringList names;
    quint32 short_ = 0;
    foreach (const PatchPlanner::Assignment &a, plan)
        if (a.unfitted)
        {
            if (Fixture *fx = m_doc->fixture(a.fixtureId))
                names << fx->name();
            short_ += overrides.value(a.fixtureId);
        }
    m_fitUniverse = universe;
    m_fitAddress = address;
    m_fitIds = ids;
    if (names.isEmpty())
    {
        m_fitBar->hide();
        return 0;
    }
    m_fitText->setText(tr("%n fixture(s) have no room in %1 (%2 more channels): %3. They stay where "
                          "they were.", "", names.size())
                           .arg(PatchPlanner::universeNameFor(m_doc, universe))
                           .arg(short_).arg(names.join(QStringLiteral(", "))));
    m_fitBar->show();
    return names.size();
}

int PatchInventoryDialog::fitByChangingModes()
{
    // The modes as chosen so far, and the rows not being fitted, as they are.
    QHash<quint32, QLCFixtureMode *> current;
    foreach (const PatchPlanner::Assignment &a, currentPlan())
        if (a.mode != NULL)
            current.insert(a.fixtureId, a.mode);
    const QHash<quint32, quint32> overrides = channelOverrides();
    QHash<quint32, QPair<quint32, quint32> > elsewhere;
    foreach (const PatchPlanner::Assignment &a, currentPlan())
        if (!m_fitIds.contains(a.fixtureId))
            elsewhere.insert(a.fixtureId, qMakePair((a.universe << 9) | a.address,
                                                    overrides.value(a.fixtureId)));
    bool allFit = false;
    const QHash<quint32, QLCFixtureMode *> modes =
        planner().modesToFit(m_fitIds, m_fitUniverse, m_fitAddress, current, overrides, elsewhere, &allFit);
    for (int r = 0; r < m_table->rowCount(); r++)
    {
        QTableWidgetItem *name = m_table->item(r, COL_NAME);
        QComboBox *cb = qobject_cast<QComboBox *>(m_table->cellWidget(r, COL_MODE));
        if (name == NULL || cb == NULL || !modes.contains(name->data(Qt::UserRole).toUInt()))
            continue;
        QLCFixtureMode *want = modes.value(name->data(Qt::UserRole).toUInt());
        for (int i = 0; i < cb->count(); i++)
            if (cb->itemData(i, Qt::UserRole).value<void *>() == want)
                cb->setCurrentIndex(i);     // slotModeChanged() sets the row's channels
    }
    QList<int> rows;
    for (int r = 0; r < m_table->rowCount(); r++)
        if (QTableWidgetItem *name = m_table->item(r, COL_NAME))
            if (m_fitIds.contains(name->data(Qt::UserRole).toUInt()))
                rows << r;
    const int left = fitRows(m_fitUniverse, m_fitAddress, false, rows);
    if (left > 0)
        m_fitText->setText(m_fitText->text() + QLatin1Char(' ')
                           + tr("Even their smallest modes don't fit."));
    return left;
}

void PatchInventoryDialog::placeCountingUp(quint32 universe, quint32 address, const QList<int> &rows)
{
    QList<int> which = rows;
    if (which.isEmpty())
        for (int r = 0; r < m_table->rowCount(); r++)
            which << r;
    const quint32 existing = m_doc->inputOutputMap()->universesCount();
    QList<PatchPlanner::Assignment> plan;
    quint32 next = universe;
    foreach (int r, which)
    {
        QTableWidgetItem *name = m_table->item(r, COL_NAME);
        if (name == NULL)
            continue;
        PatchPlanner::Assignment a;
        a.fixtureId = name->data(Qt::UserRole).toUInt();
        a.universe = next++;
        a.address = address;
        a.newUniverse = (a.universe >= existing);
        plan << a;
    }
    setRowAddresses(plan);
}

void PatchInventoryDialog::placeRows(quint32 universe, quint32 address, bool keepSpacing,
                                     const QList<int> &rows)
{
    QList<int> which = rows;
    if (which.isEmpty())
        for (int r = 0; r < m_table->rowCount(); r++)
            which << r;
    QList<quint32> ids;
    foreach (int r, which)
        if (QTableWidgetItem *name = m_table->item(r, COL_NAME))
            ids << name->data(Qt::UserRole).toUInt();

    if (!keepSpacing)
        ids = inAddressOrder(ids);              // packed: in the addressing order

    // The rows NOT being placed stay where the table has them, so the
    // planner must not hand their channels out.
    const QHash<quint32, quint32> overrides = channelOverrides();
    QHash<quint32, QPair<quint32, quint32> > elsewhere;
    foreach (const PatchPlanner::Assignment &a, currentPlan())
        if (!ids.contains(a.fixtureId))
            elsewhere.insert(a.fixtureId, qMakePair((a.universe << 9) | a.address,
                                                    overrides.value(a.fixtureId)));
    setRowAddresses(planner().place(ids, universe, address, keepSpacing, overrides, elsewhere));
}

void PatchInventoryDialog::setRowAddresses(const QList<PatchPlanner::Assignment> &plan)
{
    QHash<quint32, PatchPlanner::Assignment> byId;
    foreach (const PatchPlanner::Assignment &a, plan)
        byId.insert(a.fixtureId, a);

    m_filling = true;
    for (int r = 0; r < m_table->rowCount(); r++)
    {
        QTableWidgetItem *name = m_table->item(r, COL_NAME);
        if (name == NULL || !byId.contains(name->data(Qt::UserRole).toUInt()))
            continue;
        const PatchPlanner::Assignment a = byId.value(name->data(Qt::UserRole).toUInt());
        if (!a.unfitted)            // no room: left as it was, only the note
        {
            if (UniverseCombo *uni = qobject_cast<UniverseCombo *>(m_table->cellWidget(r, COL_UNI)))
                uni->setUniverse(a.universe);
            if (QSpinBox *addr = qobject_cast<QSpinBox *>(m_table->cellWidget(r, COL_ADDR)))
                addr->setValue(int(a.address) + 1);
            // Placed by hand: the nearest-node proposal no longer applies.
            if (QTableWidgetItem *via = m_table->item(r, COL_VIA))
                via->setData(ROLE_NODE, -1);
        }
        if (QTableWidgetItem *st = m_table->item(r, COL_STATUS))
            st->setData(Qt::UserRole + 1, a.note);
    }
    m_filling = false;
    refreshConflicts();
}

void PatchInventoryDialog::slotReplan()
{
    // Re-plan around the modes as chosen: "propose again" should not throw away
    // the footprint decisions, only the address edits.
    QHash<quint32, QLCFixtureMode *> modes;
    QHash<quint32, quint32> dimmers;
    foreach (const PatchPlanner::Assignment &a, currentPlan())
    {
        if (a.mode != NULL)
            modes.insert(a.fixtureId, a.mode);
        if (a.dimmerChannels > 0)
            dimmers.insert(a.fixtureId, a.dimmerChannels);
    }
    fill(initialPlan(channelOverrides()), modes, dimmers);
}

PatchPlanner PatchInventoryDialog::planner() const
{
    PatchPlanner pp(m_doc);
    pp.setUseProximity(m_proximity != NULL && m_proximity->isChecked());
    return pp;
}

QString PatchInventoryDialog::viaText(int row, quint32 universe) const
{
    const NetworkTopology *nt = m_doc->networkTopology();
    QTableWidgetItem *via = m_table->item(row, COL_VIA);
    // As proposed: that port, how far, and whether it is being given the universe.
    if (via != NULL && via->data(ROLE_NODE).toInt() >= 0
        && via->data(ROLE_PLANUNI).toUInt() == universe)
    {
        const int ni = via->data(ROLE_NODE).toInt();
        if (ni < nt->nodes().size())
        {
            // How far, in Settings > Units: 12' 6" or 3.8 m.
            QString t = tr("%1 · port %2 · %3").arg(nt->nodes().at(ni).name)
                            .arg(via->data(ROLE_PORT).toInt() + 1)
                            .arg(MonitorProperties::formatStageDistance(
                                float(via->data(ROLE_DIST).toDouble())));
            if (via->data(ROLE_CLAIMS).toBool())
                t += tr(" (assigns the port)");
            return t;
        }
    }
    // Edited by hand: whichever port already carries that universe, if any.
    int ni = -1, pi = -1;
    nt->portForUniverse(universe, ni, pi);
    if (ni >= 0)
        return tr("%1 · port %2").arg(nt->nodes().at(ni).name).arg(pi + 1);
    return QStringLiteral("\u2014");
}

quint32 PatchInventoryDialog::rowChannels(int row) const
{
    QTableWidgetItem *ch = m_table->item(row, COL_CH);
    return ch != NULL ? ch->data(Qt::UserRole).toUInt() : 0;
}

QHash<quint32, quint32> PatchInventoryDialog::channelOverrides() const
{
    QHash<quint32, quint32> out;
    for (int r = 0; r < m_table->rowCount(); r++)
        if (QTableWidgetItem *name = m_table->item(r, COL_NAME))
            out.insert(name->data(Qt::UserRole).toUInt(), rowChannels(r));
    return out;
}

void PatchInventoryDialog::slotModeChanged()
{
    if (m_filling)
        return;
    QObject *who = sender();
    for (int r = 0; r < m_table->rowCount(); r++)
    {
        if (m_table->cellWidget(r, COL_MODE) != who)
            continue;
        quint32 chans = rowChannels(r);
        if (QSpinBox *sp = qobject_cast<QSpinBox *>(who))
            chans = quint32(sp->value());
        else if (QComboBox *cb = qobject_cast<QComboBox *>(who))
            if (QLCFixtureMode *m = static_cast<QLCFixtureMode *>(cb->currentData(Qt::UserRole).value<void *>()))
                chans = quint32(m->channels().size());
        if (QTableWidgetItem *ch = m_table->item(r, COL_CH))
        {
            ch->setData(Qt::UserRole, chans);
            ch->setText(QString::number(chans));
        }
        break;
    }
    refreshConflicts();
}

void PatchInventoryDialog::fill(const QList<PatchPlanner::Assignment> &plan,
                                const QHash<quint32, QLCFixtureMode *> &modes,
                                const QHash<quint32, quint32> &dimmerChannels)
{
    m_filling = true;
    m_table->setRowCount(0);
    m_table->setRowCount(plan.size());
    // Each row's universe list offers the new ones the plan opens, and one more.
    const quint32 existing = m_doc->inputOutputMap()->universesCount();
    quint32 past = existing;
    foreach (const PatchPlanner::Assignment &a, plan)
        past = qMax(past, a.universe + 1);
    const int newOnes = int(past - existing) + 1;
    for (int r = 0; r < plan.size(); r++)
    {
        const PatchPlanner::Assignment &a = plan.at(r);
        Fixture *fx = m_doc->fixture(a.fixtureId);
        if (fx == NULL)
            continue;

        QTableWidgetItem *name = new QTableWidgetItem(fx->name());
        name->setData(Qt::UserRole, a.fixtureId);
        name->setToolTip(a.note);
        name->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_table->setItem(r, COL_NAME, name);

        QString model = fx->fixtureDef() ? fx->fixtureDef()->model() : tr("Generic");
        QTableWidgetItem *mi = new QTableWidgetItem(model);
        mi->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_table->setItem(r, COL_MODEL, mi);

        // Mode: it decides the DMX footprint, so it is chosen here, at patch
        // time. Modes a fixture cannot move to (a scene sets its channels
        // directly, or the head count differs) are shown but disabled, with why.
        quint32 chans = fx->channels();
        QString why;
        /* Patched or not, the mode is offered here: re-addressing a group
           often means a smaller mode to fit ("I want to be able to change
           the mode to accommodate"). Modes it can't take are shown disabled,
           with why; Apply changes it, and one undo puts it back. */
        if (isGenericDimmer(fx))
        {
            QSpinBox *sp = new QSpinBox(m_table);
            sp->setRange(1, 512);
            sp->setSuffix(tr(" ch"));
            sp->setValue(int(dimmerChannels.value(a.fixtureId, fx->channels())));
            if (!m_doc->canChangeFixtureMode(a.fixtureId, NULL, &why))
            {
                sp->setEnabled(false);
                sp->setToolTip(tr("Fixed: %1").arg(why));
            }
            chans = quint32(sp->value());
            connect(sp, QOverload<int>::of(&QSpinBox::valueChanged), this, &PatchInventoryDialog::slotModeChanged);
            m_table->setCellWidget(r, COL_MODE, sp);
        }
        else if (fx->fixtureDef() != NULL && fx->fixtureDef()->modes().size() > 1)
        {
            QComboBox *cb = new QComboBox(m_table);
            QStandardItemModel *cm = new QStandardItemModel(cb);
            cb->setModel(cm);
            QLCFixtureMode *want = modes.value(a.fixtureId, fx->fixtureMode());
            int wantIdx = 0;
            foreach (QLCFixtureMode *m, fx->fixtureDef()->modes())
            {
                QStandardItem *it = new QStandardItem(QStringLiteral("%1 (%2 ch)")
                                                          .arg(m->name()).arg(m->channels().size()));
                it->setData(QVariant::fromValue<void *>(m), Qt::UserRole);
                if (m != fx->fixtureMode() && !m_doc->canChangeFixtureMode(a.fixtureId, m, &why))
                {
                    it->setEnabled(false);
                    it->setToolTip(why);
                }
                if (m == want)
                    wantIdx = cm->rowCount();
                cm->appendRow(it);
            }
            cb->setCurrentIndex(wantIdx);
            if (want != NULL)
                chans = quint32(want->channels().size());
            connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PatchInventoryDialog::slotModeChanged);
            m_table->setCellWidget(r, COL_MODE, cb);
        }
        else
        {
            QTableWidgetItem *mo = new QTableWidgetItem(fx->fixtureMode() ? fx->fixtureMode()->name() : QString());
            mo->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            m_table->setItem(r, COL_MODE, mo);
        }

        QTableWidgetItem *ch = new QTableWidgetItem(QString::number(chans));
        ch->setData(Qt::UserRole, chans);
        ch->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        ch->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(r, COL_CH, ch);

        QString conn = fx->connection() == Fixture::Network
                           ? (fx->ipAddress().isEmpty() ? tr("Network") : tr("Network %1").arg(fx->ipAddress()))
                           : tr("DMX");
        QTableWidgetItem *ci = new QTableWidgetItem(conn);
        ci->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_table->setItem(r, COL_CONN, ci);

        UniverseCombo *uni = new UniverseCombo(m_doc, newOnes, m_table);
        uni->setUniverse(a.universe);
        connect(uni, &UniverseCombo::universeChanged, this, &PatchInventoryDialog::slotCellEdited);
        m_table->setCellWidget(r, COL_UNI, uni);

        QSpinBox *addr = new QSpinBox(m_table);
        addr->setRange(1, 512);
        addr->setValue(int(a.address) + 1);
        connect(addr, QOverload<int>::of(&QSpinBox::valueChanged), this, &PatchInventoryDialog::slotCellEdited);
        m_table->setCellWidget(r, COL_ADDR, addr);

        QTableWidgetItem *via = new QTableWidgetItem;
        via->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        via->setData(ROLE_NODE, a.nodeIndex);
        via->setData(ROLE_PORT, a.portIndex);
        via->setData(ROLE_CLAIMS, a.claimsPort);
        via->setData(ROLE_DIST, a.distanceMetres);
        via->setData(ROLE_PLANUNI, a.universe);
        m_table->setItem(r, COL_VIA, via);

        QTableWidgetItem *st = new QTableWidgetItem;
        st->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        st->setData(Qt::UserRole + 1, a.note);
        st->setData(Qt::UserRole + 2, a.newUniverse);
        m_table->setItem(r, COL_STATUS, st);
    }
    m_filling = false;
    refreshConflicts();
}

QList<PatchPlanner::Assignment> PatchInventoryDialog::currentPlan() const
{
    QList<PatchPlanner::Assignment> out;
    const quint32 existing = m_doc->inputOutputMap()->universesCount();
    for (int r = 0; r < m_table->rowCount(); r++)
    {
        QTableWidgetItem *name = m_table->item(r, COL_NAME);
        UniverseCombo *uni = qobject_cast<UniverseCombo *>(m_table->cellWidget(r, COL_UNI));
        QSpinBox *addr = qobject_cast<QSpinBox *>(m_table->cellWidget(r, COL_ADDR));
        if (name == NULL || uni == NULL || addr == NULL)
            continue;
        PatchPlanner::Assignment a;
        a.fixtureId = name->data(Qt::UserRole).toUInt();
        a.universe = uni->universe();
        a.address = quint32(addr->value() - 1);
        a.newUniverse = (a.universe >= existing);
        if (QTableWidgetItem *st = m_table->item(r, COL_STATUS))
            a.note = st->data(Qt::UserRole + 1).toString();
        // The proposed port only stands while the row keeps the proposed universe.
        if (QTableWidgetItem *via = m_table->item(r, COL_VIA))
        {
            if (via->data(ROLE_NODE).toInt() >= 0 && via->data(ROLE_PLANUNI).toUInt() == a.universe)
            {
                a.nodeIndex = via->data(ROLE_NODE).toInt();
                a.portIndex = via->data(ROLE_PORT).toInt();
                a.claimsPort = via->data(ROLE_CLAIMS).toBool();
                a.distanceMetres = via->data(ROLE_DIST).toDouble();
            }
        }
        if (QComboBox *cb = qobject_cast<QComboBox *>(m_table->cellWidget(r, COL_MODE)))
            a.mode = static_cast<QLCFixtureMode *>(cb->currentData(Qt::UserRole).value<void *>());
        else if (QSpinBox *sp = qobject_cast<QSpinBox *>(m_table->cellWidget(r, COL_MODE)))
            a.dimmerChannels = quint32(sp->value());
        out << a;
    }
    return out;
}

void PatchInventoryDialog::slotCellEdited()
{
    if (!m_filling)
        refreshConflicts();
}

QHash<quint32, quint32> PatchInventoryDialog::takenByOthers() const
{
    QHash<quint32, quint32> taken;
    const QSet<quint32> mine(m_ids.begin(), m_ids.end());   // these are the ones moving
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx == NULL || !fx->isPatched() || mine.contains(fx->id()))
            continue;
        for (quint32 i = 0; i < fx->channels(); i++)
            taken.insert(fx->universeAddress() + i, fx->id());
    }
    /* Channels the venue applied keeps for itself (docs/design/VENUES.md section 5):
       nothing of ours goes there, so a row there is a conflict. */
    VenueCorrections *venues = m_doc->programmer()->venueCorrections();
    if (venues->isActive())
    {
        foreach (const VenueRig::NotOurs &n, venues->notOurs(venues->activeVenue()))
        {
            const int from = n.whole() ? 0 : n.from;
            const int to = n.whole() ? 511 : n.to;
            for (int c = from; c <= to; c++)
                taken.insert((n.universe << 9) | quint32(c), VENUE_KEEPS);
        }
    }
    return taken;
}

QString PatchInventoryDialog::conflictReason(const PatchPlanner::Assignment &a, quint32 channels,
                                             const QHash<quint32, quint32> &taken) const
{
    const quint32 base = (a.universe << 9) | a.address;
    int first = -1;
    quint32 owner = 0;
    QSet<quint32> owners;
    for (quint32 i = 0; i < channels && a.address + i < 512; i++)
    {
        const auto it = taken.constFind(base + i);
        if (it == taken.constEnd())
            continue;
        if (first < 0)
        {
            first = int(a.address + i) + 1;
            owner = it.value();
        }
        owners.insert(it.value());
    }
    if (first < 0)
        return channels <= 512 ? tr("runs past 512 (%1 channels, so %2 at most)").arg(channels).arg(513 - channels)
                               : tr("runs past 512 (%1 channels)").arg(channels);

    QString text;
    if (owner == VENUE_KEEPS)
        text = tr("%1 is reserved by the venue %2").arg(first)
                   .arg(m_doc->programmer()->venueCorrections()->activeVenue());
    else
    {
        const Fixture *fx = m_doc->fixture(owner);
        text = tr("%1 is used by %2").arg(first).arg(fx != NULL ? fx->name() : tr("another fixture"));
    }
    if (owners.size() > 1)
        text += tr(" (and %1 more)").arg(owners.size() - 1);
    return text;
}

QHash<int, quint32> PatchInventoryDialog::nextFree(const QList<PatchPlanner::Assignment> &plan,
                                                   const QList<int> &rows) const
{
    // Around the show, the venue's own channels and the rows that are fine.
    QHash<quint32, quint32> taken = takenByOthers();
    for (int r = 0; r < plan.size(); r++)
        if (!rows.contains(r))
            for (quint32 i = 0; i < rowChannels(r); i++)
                taken.insert(((plan.at(r).universe << 9) | plan.at(r).address) + i, plan.at(r).fixtureId);

    QHash<int, quint32> out;
    foreach (int r, rows)
    {
        const quint32 uni = plan.at(r).universe << 9, n = rowChannels(r);
        if (n == 0 || n > 512)
            continue;
        const quint32 starts = 513 - n;     // addresses it can start at
        // From where it is to the end of the universe, then from the top.
        const quint32 from = plan.at(r).address < starts ? plan.at(r).address : 0;
        for (quint32 k = 0; k < starts; k++)
        {
            const quint32 at = (from + k) % starts;
            quint32 i = 0;
            while (i < n && !taken.contains(uni | (at + i)))
                i++;
            if (i < n)
                continue;
            for (i = 0; i < n; i++)
                taken.insert(uni | (at + i), plan.at(r).fixtureId);
            out.insert(r, at);
            break;
        }
    }
    return out;
}

void PatchInventoryDialog::useNextFree()
{
    m_filling = true;
    for (auto it = m_nextFreeAt.constBegin(); it != m_nextFreeAt.constEnd(); ++it)
        if (QSpinBox *addr = qobject_cast<QSpinBox *>(m_table->cellWidget(it.key(), COL_ADDR)))
            addr->setValue(int(it.value()) + 1);
    m_filling = false;
    refreshConflicts();
}

void PatchInventoryDialog::refreshWhyNot(const QList<PatchPlanner::Assignment> &plan,
                                         const QMap<int, QString> &bad)
{
    m_nextFreeAt = nextFree(plan, bad.keys());
    QString why;
    if (!bad.isEmpty())
    {
        const int r = bad.firstKey();
        const Fixture *fx = m_doc->fixture(plan.at(r).fixtureId);
        const UniverseCombo *uni = qobject_cast<UniverseCombo *>(m_table->cellWidget(r, COL_UNI));
        why = tr("Apply is off. %1 in %2: %3.").arg(fx != NULL ? fx->name() : QString(),
                                                    uni != NULL ? uni->currentText() : QString(),
                                                    bad.first());
        if (bad.size() > 1)
            why += QLatin1Char(' ') + tr("%1 more in conflict.").arg(bad.size() - 1);
        if (m_nextFreeAt.isEmpty())
            why += QLatin1Char(' ') + tr("No room left for it in that universe.");
    }
    else if (!m_apply->isEnabled())
        why = tr("Apply is off: nothing has changed yet.");
    m_whyNot->setText(why);

    m_nextFree->setVisible(!m_nextFreeAt.isEmpty());
    if (m_nextFreeAt.size() == 1)
        m_nextFree->setText(tr("Use Next Free: %1").arg(m_nextFreeAt.constBegin().value() + 1));
    else
        m_nextFree->setText(tr("Use Next Free for %1").arg(m_nextFreeAt.size()));
}

void PatchInventoryDialog::refreshConflicts()
{
    // A row collides if its channels overlap a patched fixture OR another row.
    QHash<quint32, quint32> taken = takenByOthers();
    VenueCorrections *venues = m_doc->programmer()->venueCorrections();
    const QList<PatchPlanner::Assignment> plan = currentPlan();
    QMap<int, QString> bad;                   // row -> what is in the way
    for (int r = 0; r < plan.size(); r++)
    {
        Fixture *fx = m_doc->fixture(plan.at(r).fixtureId);
        if (fx == NULL)
            continue;
        const quint32 base = (plan.at(r).universe << 9) | plan.at(r).address;
        const quint32 nch = rowChannels(r);
        /* A WLED as its LEDs by DDP runs on over universes of its own from
           channel 1 (PatchPlanner::ddpUniverses()); anything else stays in one. */
        const bool spans = PatchPlanner::ddpUniverses(fx) > 0 && plan.at(r).address == 0;
        bool over = !spans && plan.at(r).address + nch > 512;
        for (quint32 i = 0; i < nch && !over; i++)
            if (taken.contains(base + i))
                over = true;
        if (over)
            bad.insert(r, conflictReason(plan.at(r), nch, taken));
        for (quint32 i = 0; i < nch; i++)
            if (!taken.contains(base + i))      // the first one there keeps the name
                taken.insert(base + i, plan.at(r).fixtureId);
    }

    int newUnis = 0;
    int changes = 0;
    QSet<quint32> seenNew;
    for (int r = 0; r < plan.size(); r++)
    {
        if (QTableWidgetItem *via = m_table->item(r, COL_VIA))
            via->setText(viaText(r, plan.at(r).universe));
        QTableWidgetItem *st = m_table->item(r, COL_STATUS);
        if (st == NULL)
            continue;
        QString text;
        Fixture *fx = m_doc->fixture(plan.at(r).fixtureId);
        const bool moved = fx != NULL && fx->isPatched()
                           && (fx->universe() != plan.at(r).universe || fx->address() != plan.at(r).address);
        const bool remode = fx != NULL && fx->isPatched()
                            && ((plan.at(r).mode != NULL && plan.at(r).mode != fx->fixtureMode())
                                || (plan.at(r).dimmerChannels > 0 && plan.at(r).dimmerChannels != fx->channels()));
        if (fx != NULL && (!fx->isPatched() || moved || remode))
            changes++;
        if (bad.contains(r))
            text = tr("CONFLICT: %1").arg(bad.value(r));
        else if (fx != NULL && fx->isPatched() && !moved)
            text = remode ? tr("mode changes") : tr("unchanged");
        else if (moved)
            text = remode ? tr("moves from %1, mode changes").arg(PatchList::dmxAddress(fx->universe(), fx->address() + 1))
                          : tr("moves from %1").arg(PatchList::dmxAddress(fx->universe(), fx->address() + 1));
        else if (plan.at(r).newUniverse)
            text = tr("new universe");
        else
            text = tr("ok");
        if (moved && plan.at(r).newUniverse && !bad.contains(r))
            text += tr(" (new universe)");
        const QString note = st->data(Qt::UserRole + 1).toString();
        if (!note.isEmpty() && !bad.contains(r))
            text += tr(" -- %1").arg(note);
        st->setText(text);
        st->setToolTip(text);
        st->setForeground(bad.contains(r) ? QBrush(Qt::red) : QBrush());
        if (plan.at(r).newUniverse && !seenNew.contains(plan.at(r).universe))
        {
            seenNew.insert(plan.at(r).universe);
            newUnis++;
        }
    }
    QString summary = tr("%1 to patch or move, %2, %3.")
                          .arg(tr("%n fixture(s)", "", changes), tr("%n new universe(s)", "", newUnis),
                               tr("%n conflict(s)", "", int(bad.size())));
    /* Where each universe goes when this is applied: out to a network
       fixture's own IP or to its plot node (the plot's network is not
       decoration), or nowhere yet and why, said here and not found in the
       footer afterwards. Worked out as Apply does it, by the same call
       (PatchPlanner::outputPlans()): what is said here is what is done. */
    int outputsToSet = 0;
    {
        PatchPlanner pp(m_doc);
        QList<PatchPlanner::Assignment> sound;
        for (int r = 0; r < plan.size(); r++)
            if (!bad.contains(r))
                sound << plan.at(r);
        QStringList sets, notes, nowhere;
        const QList<PatchPlanner::NodeOutputPlan> outs = pp.outputPlans(sound);
        for (const PatchPlanner::NodeOutputPlan &out : outs)
        {
            if (out.what == PatchPlanner::NodeOutputSets)
            {
                sets << tr("universe %1 → %2 (%3, %4)").arg(out.universe + 1).arg(out.ip, out.node, out.numbering);
                if (!out.note.isEmpty())
                    notes << out.note;
            }
            else if (!out.problem.isEmpty())
                nowhere << out.problem;
        }
        /* A DDP WLED's universes go out through the DDP output to it, each
           at its place in the run (apply() -> routeWledPixels()). */
        for (const PatchPlanner::Assignment &a : std::as_const(sound))
        {
            Fixture *fx = m_doc->fixture(a.fixtureId);
            const int k = PatchPlanner::ddpUniverses(fx);
            if (k == 0 || fx->ipAddress().isEmpty())
                continue;
            sets << (k > 1 ? tr("universes %1-%2 → %3 as DDP (%4)").arg(a.universe + 1).arg(a.universe + k)
                                 .arg(fx->ipAddress(), fx->name())
                           : tr("universe %1 → %2 as DDP (%3)").arg(a.universe + 1).arg(fx->ipAddress(), fx->name()));
        }
        outputsToSet = sets.size();
        if (!sets.isEmpty())
        {
            summary += QStringLiteral("\n") + tr("Outputs set: %1.").arg(sets.join(QStringLiteral("; ")));
            if (m_doc->mode() == Doc::Operate)
                summary += QStringLiteral("\n") + tr("The show is in Operate: these nodes get live values the "
                                                     "moment you press Apply.");
        }
        for (const QString &n : std::as_const(notes))
            summary += QStringLiteral("\n") + n + QLatin1Char('.');
        for (const QString &n : std::as_const(nowhere))
            summary += QStringLiteral("\n") + n + QLatin1Char('.');
    }
    // The venue's clashes with the show (docs/design/VENUES.md section 6), as they are now.
    if (venues->isActive())
    {
        const QList<VenueRig::Clash> clashes = venues->clashes(venues->activeVenue());
        if (!clashes.isEmpty())
        {
            QStringList lines;
            foreach (const VenueRig::Clash &c, clashes.mid(0, 4))
                lines << c.text;
            summary += QStringLiteral("\n") + tr("%1 clashes with the show: %2%3")
                           .arg(venues->activeVenue(), lines.join(QStringLiteral("; ")),
                                clashes.size() > 4 ? tr(" ... (%1 in all)").arg(clashes.size()) : QString());
        }
    }
    m_summary->setText(summary);
    // Nothing to patch but an output to set is still something to Apply.
    m_apply->setEnabled(bad.isEmpty() && (changes > 0 || outputsToSet > 0));
    refreshWhyNot(plan, bad);
}

void PatchInventoryDialog::accept()
{
    // A Teaching show asks before its patch changes
    if (!ShowSettingsDialog::confirmPatchChange(m_doc, this, tr("Patch or re-address these fixtures")))
        return;
    /* Undoable (⌘Z on the plot or the Fixtures tab), wherever this was
       opened from: one rig undo step for the whole patch. */
    Monitor *mon = Monitor::instance();
    const QByteArray before = mon != nullptr ? mon->rigSnapshot() : QByteArray();
    PatchPlanner pp(m_doc);
    QStringList problems;
    const int done = pp.apply(currentPlan(), &problems);
    const int outputs = pp.nodeOutputsSet();
    if (mon != nullptr && outputs > 0)
    {
        /* One step: every output it set or re-aimed goes back (one
           PatchUndo), then the rig as it was -- one ⌘Z, as for the patch
           alone. */
        const std::function<void()> outputsUndo = pp.nodeOutputsUndo();
        const bool rigChanged = mon->rigSnapshot() != before;
        mon->pushUndoCallback([outputsUndo, before, rigChanged]() {
            if (outputsUndo)
                outputsUndo();
            Monitor *m = Monitor::instance();
            if (rigChanged && m != nullptr)
                m->restoreRig(before);
        });
    }
    else if (done > 0 && mon != nullptr)
        mon->pushRigUndo(before);
    if (done == 0 && outputs == 0 && !problems.isEmpty())
    {
        // Nothing changed: stay open, so the plan can be fixed and tried again.
        QMessageBox::warning(this, windowTitle(), problems.join("\n"));
        refreshConflicts();
        return;
    }
    if (!problems.isEmpty())
    {
        QMessageBox::warning(this, windowTitle(),
            tr("Patched %n fixture(s). Things to look at:\n\n%1", "", done).arg(problems.join("\n")));
    }
    QDialog::accept();
}

int PatchInventoryDialog::matchStructures(const QString &pattern)
{
    QStringList others;
    foreach (quint32 id, m_ids)
    {
        const QString key = PatchPlanner::mountKey(m_doc, id);
        if (!key.isEmpty() && key != pattern && !others.contains(key))
            others << key;
    }
    QStringList problems;
    QList<PatchPlanner::Assignment> plan = planner().matchLike(pattern, others, &problems);
    // Only the fixtures in this view.
    for (int i = plan.size() - 1; i >= 0; --i)
        if (!m_ids.contains(plan.at(i).fixtureId))
            plan.removeAt(i);
    if (m_matchPattern != nullptr)
    {
        const int at = m_matchPattern->findData(pattern);
        if (at >= 0)
            m_matchPattern->setCurrentIndex(at);
    }
    setRowAddresses(plan);
    m_matchProblems->setText(problems.join(QStringLiteral("\n")));
    m_matchProblems->setVisible(!problems.isEmpty());
    return plan.size();
}
