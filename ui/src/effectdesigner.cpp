/*
  Q Light Controller Plus
  effectdesigner.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QApplication>
#include <QAbstractItemModel>
#include <QDialogButtonBox>
#include <QInputDialog>
#include <QMessageBox>
#include <QButtonGroup>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QToolButton>
#include <QComboBox>
#include <QSettings>
#include <QSplitter>
#include <QLabel>
#include <QMenu>
#include <QTimer>
#include <QPixmap>
#include <QXmlStreamWriter>
#include <QIcon>
#include <algorithm>

#include "apputil.h"
#include "effectdesigner.h"
#include "workbench.h"
#include "showtreeview.h"
#include "programmingmanager.h"
#include "functionselection.h"
#include "paletteops.h"
#include "palettenaming.h"
#include "programmingoutline.h"
#include "effectbrowser.h"
#include "shrinkablebar.h"
#include "lookeditor.h"
#include "showtreecontroller.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "effectpresetcache.h"
#include "functionparent.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

#define SETTINGS_TRYON  QStringLiteral("effectdesigner/tryOn")
#define SETTINGS_SPLIT  QStringLiteral("effectdesigner/split")

using namespace ShowTree;

namespace
{
    /** The browser's combo roles (lookeditor.cpp / effectbrowser.cpp). */
    const int KindRole = Qt::UserRole + 1;
    const int KindHeader = 0;
}

/****************************************************************************
 * Copying an effect
 ****************************************************************************/

void EffectDesigner::copyEffect(const QLCPalette *from, QLCPalette *to)
{
    if (from == nullptr || to == nullptr || from == to)
        return;
    to->setValues(from->values());
    to->setScriptPath(from->scriptPath());
    to->setPersistent(from->persistent());
    to->setEarlyGo(from->earlyGo());
    to->setEffectPreset(from->effectPreset());
    to->setWledEffect(from->wledEffect());
    to->setEffectInputBindings(from->effectInputBindings());
    for (const QString &slot : to->effectPaletteBindings().keys())
        to->clearEffectPaletteBinding(slot);
    const QMap<QString, quint32> pb = from->effectPaletteBindings();
    for (auto it = pb.constBegin(); it != pb.constEnd(); ++it)
        to->setEffectPaletteBinding(it.key(), it.value());
    for (const QString &slot : to->effectTargetBindings().keys())
        to->clearEffectTargetBinding(slot);
    const QMap<QString, quint32> tb = from->effectTargetBindings();
    for (auto it = tb.constBegin(); it != tb.constEnd(); ++it)
        to->setEffectTargetBinding(it.key(), it.value());
    to->setEffectParamValues(from->effectParamValues());     // clears the strings
    const QMap<QString, QString> sp = from->effectStringParams();
    for (auto it = sp.constBegin(); it != sp.constEnd(); ++it)
        to->setEffectStringParam(it.key(), it.value());
}

bool EffectDesigner::sameEffect(const QLCPalette *a, const QLCPalette *b)
{
    if (a == nullptr || b == nullptr)
        return a == b;
    return a->scriptPath() == b->scriptPath() && a->effectPreset() == b->effectPreset()
           && a->wledEffect() == b->wledEffect() && a->persistent() == b->persistent()
           && a->earlyGo() == b->earlyGo()
           && a->effectParamValues() == b->effectParamValues()
           && a->effectStringParams() == b->effectStringParams()
           && a->effectInputBindings() == b->effectInputBindings()
           && a->effectPaletteBindings() == b->effectPaletteBindings()
           && a->effectTargetBindings() == b->effectTargetBindings();
}

/****************************************************************************
 * The designer
 ****************************************************************************/

EffectDesigner::EffectDesigner(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_originalId(QLCPalette::invalidId())
    , m_draftId(QLCPalette::invalidId())
    , m_sceneId(Function::invalidId())
    , m_ownColour(QLCPalette::invalidId())
    , m_ownDimmer(QLCPalette::invalidId())
    , m_fromCue(ShowTree::invalidId())
    , m_fromScene(Function::invalidId())
{
    setObjectName(QStringLiteral("effectDesigner"));
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(6, 6, 6, 6);
    v->setSpacing(6);

    /* The header: what it designs, on what, and what's on the rig. Every
       row of controls here is a ShrinkableBar: the designer lives in the
       Workbench's editor pane now (board Q263), so no row of it may hold
       the window wider than the product's smallest -- a long title, the
       Try on groups' names or five buttons scroll sideways instead. */
    QWidget *headRow = new QWidget(this);
    QHBoxLayout *head = new QHBoxLayout(headRow);
    head->setContentsMargins(0, 0, 0, 0);
    m_title = new QLabel(this);
    m_title->setObjectName(QStringLiteral("edTitle"));
    m_title->setTextFormat(Qt::RichText);
    head->addWidget(m_title, 1);

    m_tryOnBtn = new QToolButton(this);
    m_tryOnBtn->setObjectName(QStringLiteral("edTryOn"));
    m_tryOnBtn->setPopupMode(QToolButton::InstantPopup);
    m_tryOnBtn->setToolTip(tr("The groups the bench plays the effect on, to see it on the rig"));
    QMenu *tryMenu = new QMenu(m_tryOnBtn);
    m_tryOnBtn->setMenu(tryMenu);
    connect(tryMenu, &QMenu::aboutToShow, this, &EffectDesigner::fillTryOnMenu);
    head->addWidget(m_tryOnBtn);

    m_contextRow = new QWidget(this);
    {
        QHBoxLayout *c = new QHBoxLayout(m_contextRow);
        c->setContentsMargins(0, 0, 0, 0);
        c->setSpacing(0);
        m_contextBtn = new QPushButton(tr("In Context"), m_contextRow);
        m_contextBtn->setObjectName(QStringLiteral("edInContext"));
        m_contextBtn->setToolTip(tr("The rest of the cue plays too, with this layer's effect over it"));
        m_soloBtn = new QPushButton(tr("Solo"), m_contextRow);
        m_soloBtn->setObjectName(QStringLiteral("edSolo"));
        m_soloBtn->setToolTip(tr("Only this layer plays -- its own colour and dimmer with this effect "
                                 "over them -- instead of the whole cue"));
        QButtonGroup *bg = new QButtonGroup(m_contextRow);
        for (QPushButton *b : { m_contextBtn, m_soloBtn })
        {
            b->setCheckable(true);
            bg->addButton(b);
            c->addWidget(b);
        }
        m_contextBtn->setChecked(true);
        connect(m_soloBtn, &QPushButton::toggled, this, [this](bool on) {
            if (on != m_solo)
            {
                m_solo = on;
                emit soloChanged(on);
            }
        });
    }
    m_contextRow->hide();
    v->addWidget(new ShrinkableBar(headRow, this));
    /* In Context / Solo on a line of their own (UX-34): beside the title and
       Try on they were a sliver at the pane's ~400 px. */
    QWidget *ctxLine = new QWidget(this);
    QHBoxLayout *ctxLay = new QHBoxLayout(ctxLine);
    ctxLay->setContentsMargins(0, 0, 0, 0);
    ctxLay->addWidget(m_contextRow);
    ctxLay->addStretch(1);
    v->addWidget(ctxLine);

    m_onRig = new QLabel(this);
    m_onRig->setObjectName(QStringLiteral("edOnRig"));
    AppUtil::setThemedText(m_onRig);
    v->addWidget(m_onRig);

    // The browser on the left, the settings on the right: at full height.
    QSplitter *split = new QSplitter(Qt::Horizontal, this);
    split->setObjectName(QStringLiteral("edSplit"));
    split->setChildrenCollapsible(false);

    m_look = new LookEditor(doc, split);
    m_look->setColourSetter([this](int slot, const QColor &c) { return setOwnColour(slot, c); });
    m_look->setObjectName(QStringLiteral("edSettings"));
    m_effectCombo = m_look->findChild<QComboBox *>(QStringLiteral("effectScriptCombo"));
    Q_ASSERT(m_effectCombo != nullptr);
    // The browser is here, at full height: the Look Editor's own picker
    // window would be a second one.
    // Its name, "used by", and Save as Effect are the designer's to say and
    // do (the draft is named when it is kept).
    for (const char *name : { "effectChange", "effectSaveAs", "lookName", "lookNameLabel", "lookTitle" })
        if (QWidget *w = m_look->findChild<QWidget *>(QLatin1String(name)))
            w->hide();

    m_browser = new EffectBrowser(doc, m_effectCombo, split);
    m_browser->setObjectName(QStringLiteral("edBrowser"));
    m_browser->setPickWhileBrowsing(true);
    /* Narrow enough that the browser and the effect's settings both fit
       the smallest window (1024x640) in the Workbench's pane; the settings
       keep the stretch, and the splitter is there to give the browser more
       room on a bigger screen. Its own rows scroll rather than cut. */
    m_browser->setMinimumWidth(160);

    QWidget *right = new QWidget(split);
    QVBoxLayout *rv = new QVBoxLayout(right);
    rv->setContentsMargins(0, 0, 0, 0);
    m_look->setParent(right);
    rv->addWidget(m_look, 1);

    // The effect's own colour and dimmer (inside that effect only).
    QWidget *ownRow = new QWidget(right);
    QGridLayout *own = new QGridLayout(ownRow);
    own->setContentsMargins(0, 0, 0, 0);
    /* One line a choice (UX-34), under the "Its own:" heading: the settings
       side is only ~250 px wide at the smallest window, and a combo of its
       full width beside its label is all that fits there. */
    QLabel *ownLabel = new QLabel(tr("Its own:"), right);
    ownLabel->setToolTip(tr("A colour or dimmer that belongs to this effect: it applies inside the "
                            "effect only, not to the rest of the layer"));
    own->addWidget(ownLabel, 0, 0, 1, 2);
    m_ownColourCombo = new QComboBox(right);
    m_ownColourCombo->setObjectName(QStringLiteral("edOwnColour"));
    m_ownDimmerCombo = new QComboBox(right);
    m_ownDimmerCombo->setObjectName(QStringLiteral("edOwnDimmer"));
    own->addWidget(new QLabel(tr("Colour"), right), 1, 0);
    own->addWidget(m_ownColourCombo, 1, 1);
    // The second own colour (the Behind of Front and Behind), once there is a first.
    m_ownColour2Combo = new QComboBox(right);
    m_ownColour2Combo->setObjectName(QStringLiteral("edOwnColour2"));
    m_ownColour2Combo->setToolTip(tr("The second colour of the effect (Front and Behind's Behind)"));
    m_ownColour2Label = new QLabel(tr("then"), right);
    own->addWidget(m_ownColour2Label, 2, 0);
    own->addWidget(m_ownColour2Combo, 2, 1);
    own->addWidget(new QLabel(tr("Dimmer"), right), 3, 0);
    own->addWidget(m_ownDimmerCombo, 3, 1);
    own->setColumnStretch(1, 1);
    /* UX-36: never cut mid-word ("the laye"). Each combo is at least as
       wide as its longest standing choice; the row scrolls instead of
       squeezing them. */
    for (QComboBox *c : { m_ownColourCombo, m_ownColour2Combo, m_ownDimmerCombo })
    {
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(12);
    }
    rv->addWidget(new ShrinkableBar(ownRow, right));
    auto ownPicked = [this]() {
        m_ownColour = m_ownColourCombo->currentData().toUInt();
        m_ownColour2 = m_ownColour == QLCPalette::invalidId() ? QLCPalette::invalidId()
                       : m_ownColour2Combo->currentData().toUInt();
        if (m_ownColour2 == m_ownColour)
            m_ownColour2 = QLCPalette::invalidId();
        m_ownDimmer = m_ownDimmerCombo->currentData().toUInt();
        QList<QColor> colours;
        if (const QLCPalette *c = m_doc ? m_doc->palette(m_ownColour) : nullptr)
            colours << c->rgbValue();
        m_browser->setPreviewColours(colours);
        rebuildScene();
        refreshPreview(false);
    };
    connect(m_ownColourCombo, QOverload<int>::of(&QComboBox::activated), this, ownPicked);
    connect(m_ownColour2Combo, QOverload<int>::of(&QComboBox::activated), this, ownPicked);
    connect(m_ownDimmerCombo, QOverload<int>::of(&QComboBox::activated), this, ownPicked);

    split->addWidget(m_browser);
    split->addWidget(right);
    split->setStretchFactor(0, 2);
    split->setStretchFactor(1, 3);
    {
        const QByteArray st = QSettings().value(SETTINGS_SPLIT).toByteArray();
        if (!st.isEmpty())
            split->restoreState(st);
        connect(split, &QSplitter::splitterMoved, this, [split]() {
            QSettings().setValue(SETTINGS_SPLIT, split->saveState());
        });
    }
    v->addWidget(split, 1);

    // The outcomes.
    QWidget *btnRow = new QWidget(this);
    QHBoxLayout *btns = new QHBoxLayout(btnRow);
    btns->setContentsMargins(0, 0, 0, 0);
    // No "Save as preset" (Q77): a palette is the effect kept; Export… in
    // the effect pane carries it to another show.
    btns->addStretch(1);
    m_cancelBtn = new QPushButton(tr("Cancel"), this);
    m_cancelBtn->setObjectName(QStringLiteral("edCancel"));
    m_cancelBtn->setToolTip(tr("Leave without changing anything"));
    btns->addWidget(m_cancelBtn);
    m_updateBtn = new QPushButton(this);
    m_updateBtn->setObjectName(QStringLiteral("edUpdate"));
    btns->addWidget(m_updateBtn);
    m_savePalBtn = new QPushButton(tr("Save in This Show…"), this);
    m_savePalBtn->setObjectName(QStringLiteral("edSavePalette"));
    m_savePalBtn->setToolTip(tr("Keep it in this show, with its effect palettes, to use anywhere in it"));
    btns->addWidget(m_savePalBtn);
    m_keepBtn = new QPushButton(tr("Keep on This Layer"), this);
    m_keepBtn->setObjectName(QStringLiteral("edKeep"));
    m_keepBtn->setToolTip(tr("A one-off for this layer, as a picked value is. "
                             "Make reusable later from its row if you want it elsewhere."));
    m_keepBtn->setDefault(true);
    m_keepBtn->hide();
    btns->addWidget(m_keepBtn);
    // The bench: what you tried it on, with it, as a layer of a cue or a
    // scene -- where you came from, else picked.
    m_makeLayerBtn = new QToolButton(this);
    m_makeLayerBtn->setObjectName(QStringLiteral("edMakeLayer"));
    m_makeLayerBtn->setText(tr("Make a Layer ▾"));
    m_makeLayerBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_makeLayerBtn->setPopupMode(QToolButton::InstantPopup);
    QMenu *layerMenu = new QMenu(m_makeLayerBtn);
    layerMenu->setObjectName(QStringLiteral("edMakeLayerMenu"));
    layerMenu->setToolTipsVisible(true);
    m_makeLayerBtn->setMenu(layerMenu);
    connect(layerMenu, &QMenu::aboutToShow, this, &EffectDesigner::fillMakeLayerMenu);
    connect(m_makeLayerBtn, &QToolButton::clicked, this, [this]() {
        // Its own part (where you came from): straight there.
        if (m_doc != nullptr && m_doc->showTree()->cue(m_fromCue) != nullptr)
            makeLayerInCue(m_fromCue);
        else if (m_doc != nullptr && qobject_cast<Scene *>(m_doc->function(m_fromScene)) != nullptr)
            makeLayerInScene(m_fromScene);
    });
    btns->addWidget(m_makeLayerBtn);
    v->addWidget(new ShrinkableBar(btnRow, this));

    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("edHint"));
    m_hint->setWordWrap(true);
    AppUtil::setThemedText(m_hint);
    // Two lines at the designer's narrowest: the window's minimum counts one
    // (a wrapped label's minimum is its widest), and the second came out of
    // the browser's list.
    m_hint->setMinimumHeight(2 * m_hint->fontMetrics().lineSpacing());
    v->addWidget(m_hint);

    connect(m_cancelBtn, &QPushButton::clicked, this, &EffectDesigner::cancel);
    connect(m_updateBtn, &QPushButton::clicked, this, &EffectDesigner::updateOriginal);
    connect(m_savePalBtn, &QPushButton::clicked, this, [this]() { saveAsPalette(); });
    connect(m_keepBtn, &QPushButton::clicked, this, &EffectDesigner::keepOneOff);
    // Kept (saved, updated, a layer): nothing to lose by leaving now.
    connect(this, &EffectDesigner::effectChosen, this, [this]() { markKept(); });
    connect(this, &EffectDesigner::layerMade, this, [this]() { markKept(); });
    connect(this, &EffectDesigner::presetSaved, this, [this]() { markKept(); });

    // An edit: the preview follows. A new effect re-takes the scene's
    // instances; a setting is pushed to the running one (as the
    // Programming tab does: recreating it would reset its state).
    connect(m_look, &LookEditor::paletteChanged, this, [this](quint32 pid) {
        if (pid != m_draftId)
            return;
        refreshPreview(false);
        updateHeader();
        updateButtons();
    });
    connect(m_look, &LookEditor::paletteValueChanged, this, [this](quint32 pid) {
        if (pid != m_draftId)
            return;
        refreshPreview(true);
        updateButtons();
    });
    // The Look Editor refills its combo (a preset saved, another palette
    // shown): the browser follows, once.
    connect(m_effectCombo->model(), &QAbstractItemModel::rowsInserted, this, &EffectDesigner::scheduleBrowserReload);
    connect(m_effectCombo->model(), &QAbstractItemModel::modelReset, this, &EffectDesigner::scheduleBrowserReload);

    if (doc != nullptr)
    {
        // RC8: GO takes the stage from the preview; an edit brings it back.
        connect(doc->showTree(), &ShowTreeController::stageTakenForRun, this, [this](QStringList *held) {
            if (!m_previewStarted)
                return;
            if (held != nullptr)
                held->append(tr("the Effect designer preview"));
            stopPreview();
            m_heldByRun = true;
            updateHeader();
        });
        connect(doc, &Doc::modeChanged, this, [this]() {
            if (m_doc != nullptr && m_doc->mode() == Doc::Design)
                startPreview();
            else
                stopPreview();
            updateHeader();
        });
        // Another show (or the Doc going): what we had goes with the old
        // one -- the Doc deletes it, not us (its timer may be gone).
        connect(doc, &Doc::clearing, this, [this]() {
            m_draftId = QLCPalette::invalidId();
            m_sceneId = Function::invalidId();
            m_previewStarted = false;
            m_originalId = QLCPalette::invalidId();
            m_groups.clear();
            m_fixtures.clear();
            m_tryOn.clear();
            m_base.clear();
            m_cleanAtStart = false;
            m_ownColour = m_ownColour2 = m_ownDimmer = QLCPalette::invalidId();
            m_fromCue = ShowTree::invalidId();
            m_fromScene = Function::invalidId();
            m_look->setContextScene(nullptr);
            m_look->setPalette(QLCPalette::invalidId());
            updateHeader();
            updateButtons();
        });
        connect(doc, &Doc::loaded, this, [this]() {
            if (m_tryOn.isEmpty())
                loadTryOn();
            updateHeader();
        });
        connect(doc, &Doc::paletteAdded, this, &EffectDesigner::fillOwnCombos);
        connect(doc, &Doc::paletteRemoved, this, &EffectDesigner::fillOwnCombos);
    }

    loadTryOn();
    fillOwnCombos();
    updateHeader();
    updateButtons();
}

EffectDesigner::~EffectDesigner()
{
    // Leaving without an answer leaves nothing behind.
    if (m_doc != nullptr)
        release(false);
}

void EffectDesigner::loadTryOn()
{
    // The bench's groups, as last time (by name: ids are per show).
    m_tryOn = savedTryOnGroups(m_doc);
}

QList<quint32> EffectDesigner::savedTryOnGroups(Doc *doc)
{
    QList<quint32> out;
    if (doc == nullptr)
        return out;
    const QStringList names = QSettings().value(SETTINGS_TRYON).toStringList();
    for (FixtureGroup *g : doc->fixtureGroups())
        if (names.contains(g->name()))
            out << g->id();
    if (out.isEmpty() && !doc->fixtureGroups().isEmpty())
        out << doc->fixtureGroups().first()->id();
    return out;
}

/* On a layer, kept or saved, the pane stays open on the effect it made: letting
   go of the draft left an empty pane with every button greyed. A moment later,
   once the host has put it on its layer and the draft's preview is gone. Not
   for the bench: Save opens the effect's name to type in the Library, and
   another draft in the show would close it. */
static void stayOnWhatWasKept(EffectDesigner *ed, Doc *doc)
{
    QObject::connect(ed, &EffectDesigner::effectChosen, ed, [ed, doc](quint32 pid, const QList<quint32> &own) {
        QTimer::singleShot(0, ed, [ed, doc, pid, own]() {
            const QLCPalette *p = doc->palette(pid);
            if (ed->draftId() == QLCPalette::invalidId() && p != nullptr && p->type() == QLCPalette::Effect)
                ed->setEffect(pid, own);
        });
    });
}

void EffectDesigner::plugIntoWorkbench()
{
    Workbench::setEffectPaneFactory([](Workbench *wb, const Workbench::EffectRequest &req, QWidget *parent)
                                        -> QWidget * {
        if (wb == nullptr || wb->doc() == nullptr)
            return nullptr;
        EffectDesigner *ed = new EffectDesigner(wb->doc(), parent);
        // In the pane there is no Cancel: the Workbench's ↩ (and Esc) leaves,
        // asking first when the effect hasn't been kept.
        ed->setCancelVisible(false);
        QPointer<Workbench> bench = wb;
        if (req.cueId != ShowTree::invalidId())
        {
            /* W4 for a cue layer (board Q263): the layer's heads, its other
               looks under the effect, Keep on This Layer offered, and the
               Workbench's own preview -- so In Context / Solo here is the
               cue's Solo, not a second one. */
            ed->setObjectName(QStringLiteral("workbenchLayerDesigner"));
            stayOnWhatWasKept(ed, wb->doc());
            new EffectLayerHost(wb->doc(), ed, req.cueId, req.layerId, req.target, req.key, ed);
            ed->setSolo(wb->isSolo());
            connect(ed, &EffectDesigner::soloChanged, wb, [bench](bool solo) {
                if (!bench.isNull())
                    bench->setSolo(solo);
            });
            return ed;
        }
        ed->setObjectName(QStringLiteral("workbenchEffectDesigner"));
        ed->setTargets(QList<quint32>(), QList<quint32>());
        // The caller may know better than the remembered groups (the Show
        // Tree's Library sends the cue's).
        if (!req.tryOn.isEmpty())
            ed->setTryOnGroups(req.tryOn);
        ed->setSaveFolder(req.folder);
        ed->setCameFrom(req.fromCue, req.fromScene);
        ed->setEffect(req.palette);
        connect(ed, &EffectDesigner::layerMade, wb,
                [bench](quint32 cueId, quint32 layerId, quint32 sceneId, quint32 paletteId) {
            if (!bench.isNull())
                revealLayer(bench->doc(), bench, cueId, layerId, sceneId, paletteId);
        });
        return ed;
    });
}

template <typename F> void EffectDesigner::quietly(F f)
{
    // The draft and its preview scene are ours, not the show's: making or
    // dropping them doesn't make the show "modified".
    const bool was = m_doc != nullptr && m_doc->isModified();
    f();
    if (m_doc != nullptr && !was && m_doc->isModified())
        m_doc->resetModified();
}

/****************************************************************************
 * Targets
 ****************************************************************************/

void EffectDesigner::setTargets(const QList<quint32> &groups, const QList<quint32> &fixtures,
                                const QString &label)
{
    m_groups = groups;
    m_fixtures = fixtures;
    m_targetLabel = label;
    rebuildScene();
    refreshPreview(false);
    updateHeader();
    updateMakeLayerButton();
}

void EffectDesigner::setTryOnGroups(const QList<quint32> &groups)
{
    m_tryOn = groups;
    QStringList names;
    if (m_doc != nullptr)
        for (quint32 gid : groups)
            if (const FixtureGroup *g = m_doc->fixtureGroup(gid))
                names << g->name();
    QSettings().setValue(SETTINGS_TRYON, names);
    if (isBench())
    {
        rebuildScene();
        refreshPreview(false);
    }
    updateHeader();
    updateMakeLayerButton();
}

void EffectDesigner::setBaseLooks(const QList<quint32> &paletteIds)
{
    m_base = paletteIds;
    rebuildScene();
    refreshPreview(false);
}

QList<quint32> EffectDesigner::previewFixtures() const
{
    QList<quint32> out;
    if (m_doc == nullptr)
        return out;
    const QList<quint32> groups = isBench() ? m_tryOn : m_groups;
    for (quint32 gid : groups)
        if (const FixtureGroup *g = m_doc->fixtureGroup(gid))
            for (quint32 f : g->fixtureList())
                if (!out.contains(f))
                    out << f;
    for (quint32 f : m_fixtures)
        if (!out.contains(f) && m_doc->fixture(f) != nullptr)
            out << f;
    return out;
}

void EffectDesigner::fillTryOnMenu()
{
    QMenu *menu = m_tryOnBtn->menu();
    menu->clear();
    if (m_doc == nullptr)
        return;
    QList<FixtureGroup *> groups = m_doc->fixtureGroups();
    std::sort(groups.begin(), groups.end(), [](const FixtureGroup *a, const FixtureGroup *b) {
        return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
    });
    for (FixtureGroup *g : groups)
    {
        QAction *a = menu->addAction(QStringLiteral("%1 (%2)").arg(g->name()).arg(g->fixtureList().count()));
        a->setCheckable(true);
        a->setChecked(m_tryOn.contains(g->id()));
        const quint32 gid = g->id();
        connect(a, &QAction::toggled, this, [this, gid](bool on) {
            QList<quint32> t = m_tryOn;
            if (on && !t.contains(gid))
                t << gid;
            else if (!on)
                t.removeAll(gid);
            setTryOnGroups(t);
        });
    }
    if (groups.isEmpty())
        menu->addAction(tr("No Groups in This Show"))->setEnabled(false);
}

/****************************************************************************
 * The draft
 ****************************************************************************/

QLCPalette *EffectDesigner::draft() const
{
    return m_doc == nullptr ? nullptr : m_doc->palette(m_draftId);
}

void EffectDesigner::ensureDraft()
{
    if (m_doc == nullptr)
        return;
    quietly([this]() {
        if (m_doc->palette(m_draftId) == nullptr)
        {
            m_cleanAtStart = !m_doc->isModified();
            // A one-off of the tree's: kept out of every palette list, and
            // kept alive by the preview scene that plays it until we say.
            m_draftId = m_doc->showTree()->createInlinePalette(QLCPalette::Effect, QVariantList(),
                                                               tr("New Effect"));
        }
        if (m_doc->function(m_sceneId) == nullptr)
        {
            Scene *s = new Scene(m_doc);
            s->setName(tr("Effect designer (preview)"));
            s->setVisible(false);
            if (m_doc->addFunction(s))
                m_sceneId = s->id();
            else
            {
                delete s;
                m_sceneId = Function::invalidId();
            }
        }
    });
    rebuildScene();
}

void EffectDesigner::rebuildScene()
{
    Scene *s = m_doc == nullptr ? nullptr : qobject_cast<Scene *>(m_doc->function(m_sceneId));
    if (s == nullptr)
        return;
    quietly([this, s]() {
        for (quint32 g : s->fixtureGroups())
            s->removeFixtureGroup(g);
        for (quint32 f : s->fixtures())
            s->removeFixture(f);
        for (quint32 p : s->palettes())
            s->removePalette(p);
        for (quint32 g : isBench() ? m_tryOn : m_groups)
            if (m_doc->fixtureGroup(g) != nullptr)
                s->addFixtureGroup(g);
        if (!isBench())
            for (quint32 f : m_fixtures)
                if (m_doc->fixture(f) != nullptr)
                    s->addFixture(f);
        // The look stack: the base, then the effect with its own looks.
        for (quint32 p : m_base)
            if (m_doc->palette(p) != nullptr && p != m_draftId)
                s->addPalette(p);
        if (m_doc->palette(m_draftId) != nullptr)
            s->addPalette(m_draftId);
        for (quint32 p : ownLooks())
            s->addPalette(p);
    });
    m_look->setContextScene(s);
}

void EffectDesigner::setEffect(quint32 paletteId, const QList<quint32> &own)
{
    if (m_doc == nullptr)
        return;
    ensureDraft();
    QLCPalette *d = draft();
    if (d == nullptr)
        return;
    const QLCPalette *orig = m_doc->palette(paletteId);
    if (orig != nullptr && orig->type() != QLCPalette::Effect)
        orig = nullptr;
    restoreOriginal();          // another one opened: the last as it was
    m_originalId = orig == nullptr ? QLCPalette::invalidId() : paletteId;
    quietly([&]() {
        if (orig != nullptr)
        {
            copyEffect(orig, d);
            d->setName(orig->name());
        }
        else
        {
            const QLCPalette blank(QLCPalette::Effect);
            copyEffect(&blank, d);
            d->setName(tr("New Effect"));      // the Look Editor names it after the effect
        }
    });
    m_ownColour = m_ownColour2 = m_ownDimmer = QLCPalette::invalidId();
    for (quint32 p : own)
        if (const QLCPalette *op = m_doc->palette(p))
        {
            if (op->type() == QLCPalette::Color && m_ownColour == QLCPalette::invalidId())
                m_ownColour = p;
            else if (op->type() == QLCPalette::Color && m_ownColour2 == QLCPalette::invalidId())
                m_ownColour2 = p;
            else if (op->type() == QLCPalette::Dimmer && m_ownDimmer == QLCPalette::invalidId())
                m_ownDimmer = p;
        }
    fillOwnCombos();
    rebuildScene();
    // Out with the old instance: this is another effect.
    m_lastSignature.clear();
    quietly([this]() { m_look->setPalette(m_draftId); });
    m_browser->setTargets(m_look->lookTargets());
    refreshPreview(false);
    updateHeader();
    updateButtons();
    markKept();         // as opened: nothing to lose yet
}

QString EffectDesigner::draftSignature() const
{
    QLCPalette *d = draft();
    if (d == nullptr)
        return QString();
    QString out;
    {
        QXmlStreamWriter w(&out);
        d->saveXML(&w);
    }
    // Its own colour and dimmer are part of what was designed.
    out += QStringLiteral("|%1|%2|%3").arg(m_ownColour).arg(m_ownDimmer).arg(m_ownColour2);
    return out;
}

void EffectDesigner::markKept()
{
    m_keptSignature = draftSignature();
}

bool EffectDesigner::hasUnkeptChanges() const
{
    return draft() != nullptr && draftSignature() != m_keptSignature;
}

QList<quint32> EffectDesigner::ownLooks() const
{
    QList<quint32> out;
    if (m_doc == nullptr)
        return out;
    if (m_doc->palette(m_ownColour) != nullptr)
    {
        out << m_ownColour;
        if (m_doc->palette(m_ownColour2) != nullptr)
            out << m_ownColour2;
    }
    if (m_doc->palette(m_ownDimmer) != nullptr)
        out << m_ownDimmer;
    return out;
}

void EffectDesigner::setOwnLooks(const QList<quint32> &own)
{
    m_ownColour = m_ownColour2 = m_ownDimmer = QLCPalette::invalidId();
    for (quint32 p : own)
        if (const QLCPalette *op = m_doc ? m_doc->palette(p) : nullptr)
        {
            if (op->type() == QLCPalette::Color && m_ownColour == QLCPalette::invalidId())
                m_ownColour = p;
            else if (op->type() == QLCPalette::Color)
                m_ownColour2 = p;
            else if (op->type() == QLCPalette::Dimmer)
                m_ownDimmer = p;
        }
    fillOwnCombos();
    rebuildScene();
    refreshPreview(false);
}

bool EffectDesigner::setOwnColour(int slot, const QColor &colour)
{
    if (m_doc == nullptr || m_doc->paletteOps() == nullptr || !colour.isValid() || slot < 0 || slot > 1
        || (slot == 1 && m_doc->palette(m_ownColour) == nullptr))
        return false;
    quint32 &mine = slot == 0 ? m_ownColour : m_ownColour2;
    const QVariantList value = { QLCPalette::colorToString(colour, QColor(Qt::black)) };
    if (QLCPalette *p = m_doc->palette(mine))
    {
        m_doc->paletteOps()->valueStep(tr("set the %1 colour of the effect").arg(slot == 0 ? tr("front") : tr("behind")),
                                       mine, [&]() { p->setValues(value); });
    }
    else
    {
        const quint32 id = m_doc->paletteOps()->create(QLCPalette::Color, QString(), PaletteNaming::colourName(colour), value);
        if (m_doc->palette(id) == nullptr)
            return false;
        mine = id;
    }
    fillOwnCombos();
    rebuildScene();
    refreshPreview(false);
    updateButtons();
    return true;
}

void EffectDesigner::fillOwnCombos()
{
    if (m_doc == nullptr)
        return;
    auto fill = [this](QComboBox *combo, QLCPalette::PaletteType type, quint32 current) {
        QSignalBlocker block(combo);
        combo->clear();
        // None of its own: it plays in the layer's colour / dimmer (the
        // bench has none of either).
        combo->addItem(isBench() ? tr("none") : tr("the layer's"), QLCPalette::invalidId());
        QList<QLCPalette *> pals;
        for (QLCPalette *p : m_doc->palettes())
            if (p->type() == type && (!m_doc->showTree()->isInlinePalette(p->id()) || p->id() == current))
                pals << p;
        std::sort(pals.begin(), pals.end(), [](const QLCPalette *a, const QLCPalette *b) {
            return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
        });
        for (QLCPalette *p : pals)
        {
            if (type == QLCPalette::Color)
            {
                QPixmap px(12, 12);
                px.fill(p->rgbValue());
                combo->addItem(QIcon(px), p->name(), p->id());
            }
            else
            {
                combo->addItem(p->name(), p->id());
            }
        }
        const int at = combo->findData(current);
        combo->setCurrentIndex(at < 0 ? 0 : at);
    };
    fill(m_ownColourCombo, QLCPalette::Color, m_ownColour);
    fill(m_ownColour2Combo, QLCPalette::Color, m_ownColour2);
    m_ownColour2Combo->setItemText(0, tr("none"));
    m_ownColour2Combo->setVisible(m_ownColour != QLCPalette::invalidId());
    m_ownColour2Label->setVisible(m_ownColour != QLCPalette::invalidId());
    fill(m_ownDimmerCombo, QLCPalette::Dimmer, m_ownDimmer);
}

bool EffectDesigner::pickEffect(const QString &name)
{
    if (draft() == nullptr)
        setEffect(QLCPalette::invalidId());
    for (int i = 0; i < m_effectCombo->count(); ++i)
    {
        if (m_effectCombo->itemData(i, KindRole).toInt() == KindHeader)
            continue;
        if (m_effectCombo->itemData(i).toString() == name || m_effectCombo->itemText(i).trimmed() == name)
        {
            m_effectCombo->setCurrentIndex(i);
            return true;
        }
    }
    return false;
}

QString EffectDesigner::effectName() const
{
    const QLCPalette *d = draft();
    if (d == nullptr)
        return QString();
    if (!d->effectPreset().isEmpty())
        return d->effectPreset();
    if (!d->scriptPath().isEmpty())
    {
        EffectScriptRunner *runner = m_doc->effectScriptRunner();
        if (runner != nullptr)
        {
            const EffectScriptCache::ScriptMeta meta
                = runner->cache()->scriptMeta(EffectScriptCache::portableName(d->scriptPath()));
            if (!meta.displayName.isEmpty())
                return meta.displayName;
        }
        return EffectScriptCache::nameFromPath(d->scriptPath());
    }
    if (!d->wledEffect().isEmpty())
        return tr("WLED %1").arg(d->wledEffect());
    return QString();
}

bool EffectDesigner::isModified() const
{
    const QLCPalette *d = draft();
    if (d == nullptr)
        return false;
    const QLCPalette *o = m_originalAtOpen != nullptr ? m_originalAtOpen : m_doc->palette(m_originalId);
    if (o == nullptr)
        return !effectName().isEmpty();
    return !sameEffect(d, o);
}

/****************************************************************************
 * Host options
 ****************************************************************************/

void EffectDesigner::setOneOffAllowed(bool allowed)
{
    m_oneOffAllowed = allowed;
    m_keepBtn->setVisible(allowed);
    updateButtons();
}

void EffectDesigner::setContextChoice(bool shown)
{
    m_contextRow->setVisible(shown);
}

void EffectDesigner::setSolo(bool solo)
{
    (solo ? m_soloBtn : m_contextBtn)->setChecked(true);
}

void EffectDesigner::setCancelVisible(bool visible)
{
    m_cancelBtn->setVisible(visible);
}

/****************************************************************************
 * Outcomes
 ****************************************************************************/

quint32 EffectDesigner::keepOneOff()
{
    QLCPalette *d = draft();
    if (d == nullptr || effectName().isEmpty())
        return QLCPalette::invalidId();
    QLCPalette *o = m_doc->palette(m_originalId);
    const QList<quint32> own = ownLooks();
    quint32 result = m_draftId;
    if (o != nullptr && m_doc->showTree()->isInlinePalette(o->id()))
    {
        // The layer's own one-off, edited: it takes the design, no new one.
        delete m_originalAtOpen;
        m_originalAtOpen = nullptr;
        copyEffect(d, o);
        o->setName(m_oneOffWhere.isEmpty() ? effectName()
                                           : QStringLiteral("%1 · %2").arg(effectName(), m_oneOffWhere));
        result = o->id();
        m_doc->setModified();
        emit effectChosen(result, own, OneOff);
        release(false);
        return result;
    }
    // Named as the tree names a picked value: "Matrix Fire · 0.0.3 Announcer AT-W-ALL".
    d->setName(m_oneOffWhere.isEmpty() ? effectName()
                                       : QStringLiteral("%1 · %2").arg(effectName(), m_oneOffWhere));
    // The host puts it on the layer while the preview still holds it, so
    // the tree's bake never sees an unused one-off.
    emit effectChosen(result, own, OneOff);
    release(true);
    return result;
}

quint32 EffectDesigner::saveAsPalette(const QString &name, const QString &folder)
{
    QLCPalette *d = draft();
    if (d == nullptr || effectName().isEmpty())
        return QLCPalette::invalidId();
    const ShowTreeByHand st = m_doc->showTree();
    QString n = name.trimmed();
    if (n.isEmpty())
    {
        // The effect's name, made unique among the show's effects.
        QString suggested = effectName();
        QStringList taken;
        for (const QLCPalette *p : m_doc->palettes())
            if (p->type() == QLCPalette::Effect && !st->isInlinePalette(p->id()))
                taken << p->name();
        for (int i = 2; taken.contains(suggested); ++i)
            suggested = QStringLiteral("%1 %2").arg(effectName()).arg(i);
        // No name box first: saved under that name, then named in place in
        // the list (Build ▸ Effects starts the rename), as + Palette does.
        n = suggested;
    }
    const QString asked = folder.isEmpty() ? m_saveFolder : folder;
    const QString path = asked.isEmpty() ? st->suggestPaletteFolder(QLCPalette::Effect) : asked;
    const quint32 pid = m_draftId;
    // One undo step in the tree's history (D22): undo makes it a one-off
    // again, which goes once nothing uses it.
    if (!st->makeReusable(pid, n, path))
        return QLCPalette::invalidId();
    const QList<quint32> own = ownLooks();
    emit effectChosen(pid, own, NewPalette);
    release(true);
    return pid;
}

bool EffectDesigner::updateOriginal()
{
    QLCPalette *d = draft();
    QLCPalette *o = m_doc == nullptr ? nullptr : m_doc->palette(m_originalId);
    if (d == nullptr || o == nullptr)
        return false;
    copyEffect(d, o);
    m_doc->setModified();
    // Kept: the live edits are the palette's now.
    delete m_originalAtOpen;
    m_originalAtOpen = nullptr;
    // Every scene playing it plays it as now designed.
    if (EffectScriptRunner *runner = m_doc->effectScriptRunner())
    {
        runner->updateEffectParams(o->id());
        for (Function *f : m_doc->functions())
        {
            Scene *s = qobject_cast<Scene *>(f);
            if (s != nullptr && f->id() != m_sceneId && s->palettes().contains(o->id()) && s->isRunning())
            {
                s->resetRuntime();
                runner->syncScene(s->id());
            }
        }
    }
    const QList<quint32> own = ownLooks();
    emit effectChosen(o->id(), own, UpdatedPalette);
    release(false);
    return true;
}

void EffectDesigner::cancel()
{
    release(false);
    emit cancelled();
}

void EffectDesigner::release(bool keepDraft)
{
    if (m_doc == nullptr)
        return;
    // Not kept into the original (Cancel, another effect opened, a one-off
    // or a new palette made of it): the original plays as it was again.
    restoreOriginal();
    stopPreview();
    m_look->setContextScene(nullptr);
    m_look->setPalette(QLCPalette::invalidId());
    const quint32 scene = m_sceneId;
    const quint32 draftId = m_draftId;
    m_sceneId = Function::invalidId();
    m_draftId = QLCPalette::invalidId();
    m_originalId = QLCPalette::invalidId();
    quietly([&]() {
        if (m_doc->function(scene) != nullptr)
            m_doc->deleteFunction(scene);
        if (!keepDraft && m_doc->palette(draftId) != nullptr && m_doc->showTree()->isInlinePalette(draftId))
            m_doc->deletePalette(draftId);
    });
    // Thrown away: the show is as it was, saved if it was (the draft's
    // edits were never the show's).
    if (!keepDraft && draftId != QLCPalette::invalidId() && m_cleanAtStart && m_doc->isModified())
        m_doc->resetModified();
    m_lastSignature.clear();
    updateHeader();
    updateButtons();
}

/****************************************************************************
 * Make a layer
 ****************************************************************************/

void EffectDesigner::setCameFrom(quint32 cueId, quint32 sceneId)
{
    m_fromCue = cueId;
    m_fromScene = sceneId;
    updateMakeLayerButton();
}

QString EffectDesigner::tryOnNames() const
{
    QStringList names;
    if (m_doc != nullptr)
        for (quint32 gid : m_tryOn)
            if (const FixtureGroup *g = m_doc->fixtureGroup(gid))
                names << g->name();
    return names.join(QStringLiteral(", "));
}

QString EffectDesigner::whyNoLayer() const
{
    if (m_doc == nullptr || !isBench())
        return tr("Only on the bench");
    if (draft() == nullptr || effectName().isEmpty())
        return tr("Pick an effect first");
    if (tryOnNames().isEmpty())
        return tr("Pick groups to Try on first: they are the layer's");
    return QString();
}

quint32 EffectDesigner::savedPaletteForLayer() const
{
    const QLCPalette *o = m_doc == nullptr ? nullptr : m_doc->palette(m_originalId);
    if (o == nullptr || m_doc->showTree()->isInlinePalette(o->id()) || isModified())
        return QLCPalette::invalidId();
    return o->id();
}

quint32 EffectDesigner::paletteForLayer(const QString &where, bool *made)
{
    *made = false;
    if (!whyNoLayer().isEmpty())
        return QLCPalette::invalidId();
    const quint32 saved = savedPaletteForLayer();
    if (saved != QLCPalette::invalidId())
        return saved;
    // A one-off, as Keep on this layer makes: a copy of the design, so the
    // bench goes on with its own.
    const ShowTreeByHand st = m_doc->showTree();
    const quint32 pid = st->createInlinePalette(QLCPalette::Effect, QVariantList(),
                                                QStringLiteral("%1 · %2").arg(effectName(), where));
    QLCPalette *p = m_doc->palette(pid);
    if (p == nullptr)
        return QLCPalette::invalidId();
    copyEffect(draft(), p);
    *made = true;
    return pid;
}

void EffectDesigner::dropOneOff(quint32 paletteId)
{
    if (m_doc != nullptr && m_doc->palette(paletteId) != nullptr && m_doc->showTree()->isInlinePalette(paletteId))
        m_doc->deletePalette(paletteId);
}

quint32 EffectDesigner::makeLayerInCue(quint32 cueId)
{
    if (m_doc == nullptr || !whyNoLayer().isEmpty())
        return ShowTree::invalidId();
    const ShowTreeByHand st = m_doc->showTree();
    const CueList *list = st->listOfCue(cueId);
    if (list == nullptr || st->cue(cueId) == nullptr)
        return ShowTree::invalidId();
    const QString cueText = st->cueLabel(*list, list->indexOf(cueId));
    Target target;
    for (quint32 gid : m_tryOn)
        if (m_doc->fixtureGroup(gid) != nullptr)
            target.groups << gid;

    bool made = false;
    const quint32 pid = paletteForLayer(QStringLiteral("%1 %2").arg(cueText, st->targetLabel(target)).trimmed(), &made);
    const QLCPalette *p = m_doc->palette(pid);
    if (p == nullptr)
        return ShowTree::invalidId();
    Look look;
    look.key = effectKey(st->effectKind(p));
    look.palettes << pid;
    look.own = ownLooks();

    // One step: the layer and its effect.
    st->beginBatch(tr("Make a layer: %1 on %2").arg(effectName(), st->targetLabel(target)));
    const quint32 layerId = st->addLayer(cueId, target);
    const bool ok = layerId != ShowTree::invalidId() && st->setLayerLook(cueId, layerId, look);
    st->endBatch(ok);
    if (!ok)
    {
        if (made)
            dropOneOff(pid);
        return ShowTree::invalidId();
    }
    emit layerMade(cueId, layerId, Function::invalidId(), pid);
    return layerId;
}

bool EffectDesigner::makeLayerInScene(quint32 sceneId)
{
    if (m_doc == nullptr || !whyNoLayer().isEmpty() || m_doc->paletteOps() == nullptr)
        return false;
    Scene *scene = qobject_cast<Scene *>(m_doc->function(sceneId));
    // The tree's own scenes are its to change (D13).
    if (scene == nullptr || sceneId == m_sceneId || m_doc->showTree()->isGenerated(sceneId))
        return false;
    bool made = false;
    const quint32 pid = paletteForLayer(scene->name(), &made);
    if (m_doc->palette(pid) == nullptr)
        return false;
    const QList<quint32> own = ownLooks();
    const bool ok = m_doc->paletteOps()->sceneStep(tr("make a layer: %1 on %2").arg(effectName(), tryOnNames()),
                                                   { sceneId }, [&]() {
        for (quint32 gid : m_tryOn)
            if (m_doc->fixtureGroup(gid) != nullptr && !scene->fixtureGroups().contains(gid))
                scene->addFixtureGroup(gid);
        // The look stack: the effect, then its own looks.
        if (!scene->palettes().contains(pid))
            scene->addPalette(pid);
        for (quint32 o : own)
            if (!scene->palettes().contains(o))
                scene->addPalette(o);
        return true;
    });
    if (!ok)
    {
        if (made)
            dropOneOff(pid);
        return false;
    }
    m_doc->notifyFunctionChanged(sceneId);
    emit layerMade(ShowTree::invalidId(), ShowTree::invalidId(), sceneId, pid);
    return true;
}

quint32 EffectDesigner::makeLayerInNewScene(const QString &name)
{
    if (m_doc == nullptr || !whyNoLayer().isEmpty() || m_doc->paletteOps() == nullptr)
        return Function::invalidId();
    QString n = name.trimmed();
    if (n.isEmpty())
    {
        bool ok = false;
        n = QInputDialog::getText(this, tr("Make a layer"), tr("New scene name:"), QLineEdit::Normal,
                                  QStringLiteral("%1 · %2").arg(effectName(), tryOnNames()), &ok).trimmed();
        if (!ok || n.isEmpty())
            return Function::invalidId();
    }
    bool made = false;
    const quint32 pid = paletteForLayer(n, &made);
    if (m_doc->palette(pid) == nullptr)
        return Function::invalidId();
    const QList<quint32> own = ownLooks();
    quint32 sceneId = Function::invalidId();
    const bool ok = m_doc->paletteOps()->functionStep(tr("new scene %1").arg(n), {}, [&](QList<quint32> &news) {
        Scene *s = new Scene(m_doc);
        s->setName(n);
        for (quint32 gid : m_tryOn)
            if (m_doc->fixtureGroup(gid) != nullptr)
                s->addFixtureGroup(gid);
        s->addPalette(pid);
        for (quint32 o : own)
            s->addPalette(o);
        if (!m_doc->addFunction(s))
        {
            delete s;
            return false;
        }
        sceneId = s->id();
        news << sceneId;
        return true;
    });
    if (!ok)
    {
        if (made)
            dropOneOff(pid);
        return Function::invalidId();
    }
    emit layerMade(ShowTree::invalidId(), ShowTree::invalidId(), sceneId, pid);
    return sceneId;
}

QMenu *EffectDesigner::makeLayerMenu()
{
    fillMakeLayerMenu();
    return m_makeLayerBtn->menu();
}

void EffectDesigner::fillMakeLayerMenu()
{
    QMenu *menu = m_makeLayerBtn->menu();
    menu->clear();
    if (m_doc == nullptr)
        return;
    const ShowTreeByHand st = m_doc->showTree();
    const QString why = whyNoLayer();
    const quint32 saved = savedPaletteForLayer();
    const QString plays = saved != QLCPalette::invalidId()
                              ? tr("It plays “%1”, the palette.").arg(m_doc->palette(saved)->name())
                              : tr("It plays a one-off of this design (Save in This Show first to use it "
                                   "by name).");
    auto cueText = [st](quint32 cueId) {
        const CueList *list = st->listOfCue(cueId);
        return list == nullptr ? QString() : st->cueLabel(*list, list->indexOf(cueId));
    };
    auto add = [&](const QString &text, const char *name, const QString &tip, const std::function<void()> &f) {
        QAction *a = menu->addAction(text, this, f);
        a->setObjectName(QLatin1String(name));
        a->setToolTip(why.isEmpty() ? tip + QLatin1Char(' ') + plays : why);
        a->setEnabled(why.isEmpty());
        return a;
    };

    // Where you came from first.
    const QString on = tryOnNames().isEmpty() ? tr("the Try on groups") : tryOnNames();
    if (st->cue(m_fromCue) != nullptr)
    {
        const quint32 cueId = m_fromCue;
        add(tr("Into cue %1 (where you came from)").arg(cueText(cueId)), "edLayerCameFrom",
            tr("A new layer of that cue on %1, with this effect.").arg(on),
            [this, cueId]() { makeLayerInCue(cueId); });
        menu->addSeparator();
    }
    else if (const Function *f = m_doc->function(m_fromScene))
    {
        const quint32 sceneId = m_fromScene;
        add(tr("Into scene “%1” (where you came from)").arg(f->name()), "edLayerCameFrom",
            tr("%1 and this effect added to that scene.").arg(on),
            [this, sceneId]() { makeLayerInScene(sceneId); });
        menu->addSeparator();
    }

    const ShowTreeView *tree = ShowTreeView::instance();
    const quint32 treeCue = tree == nullptr ? ShowTree::invalidId() : tree->currentCueId();
    if (st->cue(treeCue) != nullptr)
    {
        add(tr("Into the Show Tree's cue %1").arg(cueText(treeCue)), "edLayerTreeCue",
            tr("A new layer of the cue selected in the Show Tree, on %1, with this effect.").arg(on),
            [this, treeCue]() { makeLayerInCue(treeCue); });
    }
    else
    {
        QAction *a = menu->addAction(tr("Into the Show Tree's Cue (none selected)"));
        a->setObjectName(QStringLiteral("edLayerTreeCue"));
        a->setEnabled(false);
        a->setToolTip(tr("Select a cue in the Show Tree to make the layer there"));
    }
    add(tr("Into a Scene…"), "edLayerPickScene",
        tr("Pick a scene: %1 and this effect are added to it.").arg(on), [this]() {
        FunctionSelection fs(this, m_doc);
        fs.setMultiSelection(false);
        fs.setFilter(Function::SceneType, true);
        QList<quint32> locked;
        for (Function *f : m_doc->functions())
            if (f->id() == m_sceneId || m_doc->showTree()->isGenerated(f->id()))
                locked << f->id();
        fs.setDisabledFunctions(locked);
        if (fs.exec() != QDialog::Accepted || fs.selection().isEmpty())
            return;
        makeLayerInScene(fs.selection().first());
    });
    add(tr("Into a new scene…"), "edLayerNewScene",
        tr("A new scene on %1 with this effect.").arg(on), [this]() { makeLayerInNewScene(); });
}

void EffectDesigner::updateMakeLayerButton()
{
    if (m_makeLayerBtn == nullptr)
        return;
    m_makeLayerBtn->setVisible(isBench());
    const QString why = m_doc == nullptr ? QString() : whyNoLayer();
    m_makeLayerBtn->setEnabled(why.isEmpty());
    // Where you came from: the button goes there; its arrow, elsewhere.
    QString from;
    if (m_doc != nullptr)
    {
        const ShowTreeByHand st = m_doc->showTree();
        if (const CueList *list = st->cue(m_fromCue) != nullptr ? st->listOfCue(m_fromCue) : nullptr)
            from = tr("cue %1").arg(st->cueLabel(*list, list->indexOf(m_fromCue)));
        else if (const Function *f = qobject_cast<Scene *>(m_doc->function(m_fromScene)))
            from = tr("“%1”").arg(f->name());
    }
    if (from.isEmpty())
    {
        m_makeLayerBtn->setPopupMode(QToolButton::InstantPopup);
        m_makeLayerBtn->setText(tr("Make a Layer ▾"));
        m_makeLayerBtn->setToolTip(why.isEmpty()
                                       ? tr("The Try on groups and this effect as a new layer: in a Show Tree "
                                            "cue, a scene, or a new scene")
                                       : why);
    }
    else
    {
        m_makeLayerBtn->setPopupMode(QToolButton::MenuButtonPopup);
        m_makeLayerBtn->setText(tr("Make a Layer in %1").arg(from));
        m_makeLayerBtn->setToolTip(why.isEmpty()
                                       ? tr("The Try on groups and this effect as a new layer in %1, where you "
                                            "came from (the arrow: somewhere else)").arg(from)
                                       : why);
    }
}

void EffectDesigner::revealLayer(Doc *doc, Workbench *workbench, quint32 cueId, quint32 layerId,
                                 quint32 sceneId, quint32 paletteId)
{
    QPointer<Doc> d = doc;
    QPointer<Workbench> wb = workbench;
    // Later: showing it may replace the designer that made it.
    QTimer::singleShot(0, [d, wb, cueId, layerId, sceneId, paletteId]() {
        if (d.isNull())
            return;
        if (d->showTree()->cue(cueId) != nullptr)
        {
            ShowTreeView *tree = ShowTreeView::instance();
            if (tree == nullptr)
                return;
            if (!wb.isNull() && tree->dockedWorkbench() == wb)
            {
                tree->openInWorkbench(cueId, layerId);
                return;
            }
            tree->selectNode(layerId, cueId);
            tree->bringForward();
            return;
        }
        if (qobject_cast<Scene *>(d->function(sceneId)) == nullptr)
            return;
        Workbench *bench = wb.data();
        ProgrammingManager *pm = ProgrammingManager::instance();
        if (pm != nullptr && (bench == nullptr || bench == pm->workbench()))
        {
            if (bench == nullptr)
                ProgrammingManager::openFunction(sceneId);
            else
                pm->showFunction(sceneId);
            bench = pm->workbench();
        }
        else if (bench != nullptr && bench->loadedFunction() != sceneId)
        {
            bench->load(sceneId);
        }
        if (bench == nullptr)
            return;
        // The effect's look row, so it is what you see.
        ProgrammingOutline::Row row;
        row.kind = ProgrammingOutline::PaletteRow;
        row.scene = sceneId;
        row.id = paletteId;
        if (!bench->selectRow(row))
        {
            row.kind = ProgrammingOutline::SceneRow;
            row.id = sceneId;
            bench->selectRow(row);
        }
    });
}

/****************************************************************************
 * Preview
 ****************************************************************************/

bool EffectDesigner::isPreviewing() const
{
    // Asked of the timer (it runs it from its next tick).
    return m_previewStarted && m_doc != nullptr && m_doc->function(m_sceneId) != nullptr;
}

/* Its own preview parent: GO can hold it alone, and stopping it never
   stops what something else started (a Master parent would). */
static FunctionParent designerParent()
{
    return FunctionParent::preview(0x9);
}

void EffectDesigner::startPreview()
{
    if (m_doc == nullptr || m_doc->mode() != Doc::Design || !isVisible())
        return;
    // Docked in the Show Tree on Screens only: the stage keeps what it has.
    if (m_offStage && m_offStage())
        return;
    // Held by a GO while the show runs; with none running, it plays again.
    if (m_heldByRun && !m_doc->showTree()->listsRunning().isEmpty())
        return;
    m_heldByRun = false;
    Function *f = m_doc->function(m_sceneId);
    if (f == nullptr || m_previewStarted)
        return;
    f->start(m_doc->masterTimer(), designerParent());
    m_previewStarted = true;
    m_lastSignature.clear();
    updateHeader();
}

void EffectDesigner::previewWhereChanged()
{
    if (m_offStage && m_offStage())
        stopPreview();
    else if (m_doc != nullptr && !m_doc->showTree()->stopHeld())
        startPreview();
    updateHeader();
}

void EffectDesigner::stopPreview()
{
    Function *f = m_doc == nullptr ? nullptr : m_doc->function(m_sceneId);
    if (f != nullptr && m_previewStarted)
        f->stop(designerParent());
    m_previewStarted = false;
    updateHeader();
}

QList<quint32> EffectDesigner::scenesPlayingOriginal() const
{
    QList<quint32> out;
    if (m_doc == nullptr || m_doc->palette(m_originalId) == nullptr)
        return out;
    for (Function *f : m_doc->functions())
    {
        const Scene *s = qobject_cast<const Scene *>(f);
        if (s != nullptr && f->id() != m_sceneId && s->isRunning() && s->palettes().contains(m_originalId))
            out << f->id();
    }
    return out;
}

static QString effectIdentity(const QLCPalette *p)
{
    return p == nullptr ? QString() : p->scriptPath() + QLatin1Char('|') + p->effectPreset()
                                      + QLatin1Char('|') + p->wledEffect();
}

void EffectDesigner::mirrorToOriginal()
{
    QLCPalette *d = draft();
    QLCPalette *o = m_doc == nullptr ? nullptr : m_doc->palette(m_originalId);
    if (d == nullptr || o == nullptr || o == d)
        return;
    const QList<quint32> playing = scenesPlayingOriginal();
    // Only once something plays it; from then on until let go.
    if (m_originalAtOpen == nullptr && playing.isEmpty())
        return;
    if (sameEffect(d, o))
        return;
    if (m_originalAtOpen == nullptr)
    {
        m_originalAtOpen = new QLCPalette(QLCPalette::Effect, this);
        copyEffect(o, m_originalAtOpen);
    }
    const QString before = effectIdentity(o);
    copyEffect(d, o);
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    if (runner == nullptr)
        return;
    // Its values on the next tick; the engine made again only when the
    // effect itself changed (no restart, no jump, for a value).
    runner->updateEffectParams(o->id());
    const bool another = before != effectIdentity(o);
    for (quint32 sid : playing)
        if (Scene *s = qobject_cast<Scene *>(m_doc->function(sid)))
        {
            s->requestPaletteRefresh();
            if (another)
                runner->syncScene(sid);
        }
}

void EffectDesigner::restoreOriginal()
{
    if (m_originalAtOpen == nullptr)
        return;
    QLCPalette *o = m_doc == nullptr ? nullptr : m_doc->palette(m_originalId);
    if (o != nullptr)
    {
        const QString before = effectIdentity(o);
        copyEffect(m_originalAtOpen, o);
        if (EffectScriptRunner *runner = m_doc->effectScriptRunner())
        {
            runner->updateEffectParams(o->id());
            for (quint32 sid : scenesPlayingOriginal())
                if (before != effectIdentity(o))
                    runner->syncScene(sid);
        }
    }
    delete m_originalAtOpen;
    m_originalAtOpen = nullptr;
}

void EffectDesigner::refreshPreview(bool params)
{
    mirrorToOriginal();
    Scene *s = m_doc == nullptr ? nullptr : qobject_cast<Scene *>(m_doc->function(m_sceneId));
    if (s == nullptr)
        return;
    if (!m_previewStarted)
    {
        m_heldByRun = false;          // an edit asks to see it (RC8)
        startPreview();
        return;
    }
    // No stop/start: that races the timer thread. Re-take the values, and
    // the effect's instance only when the effect itself changed.
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    if (params && runner != nullptr)
        runner->updateEffectParams(m_draftId);
    s->resetRuntime();
    QStringList sig;
    for (quint32 pid : s->palettes())
        if (const QLCPalette *p = m_doc->palette(pid))
            if (p->type() == QLCPalette::Effect)
                sig << QStringLiteral("%1|%2|%3|%4").arg(pid).arg(p->scriptPath(), p->effectPreset(), p->wledEffect());
    sig << QStringLiteral("targets:%1").arg(previewFixtures().count());
    if (sig != m_lastSignature && runner != nullptr)
    {
        m_lastSignature = sig;
        runner->syncScene(s->id());
    }
}

void EffectDesigner::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    startPreview();
}

void EffectDesigner::hideEvent(QHideEvent *e)
{
    stopPreview();
    QWidget::hideEvent(e);
}

QString EffectDesigner::previewText() const
{
    if (m_doc == nullptr || draft() == nullptr)
        return QString();
    const int heads = previewFixtures().count();
    if (m_doc->mode() != Doc::Design)
        return tr("Live: nothing previews (Design mode to see it on the rig)");
    if (heads == 0)
        return isBench() ? tr("Pick groups to Try on, to see it on the rig") : tr("No fixtures to play on");
    if (effectName().isEmpty())
        return tr("Pick an effect: it plays at once on %n fixture(s)", "", heads);
    if (!isPreviewing() && m_offStage && m_offStage())
        return tr("Screens only: not on the rig. On stage, above, plays it.");
    if (!isPreviewing() && m_heldByRun)
        return tr("■ Held — GO took the stage. An edit previews it over the show.");
    if (!isPreviewing())
        return tr("Not playing (shows when this is on screen)");
    return tr("▶ On the rig: %1 on %n fixture(s)", "", heads).arg(effectName());
}

/****************************************************************************
 * Header and buttons
 ****************************************************************************/

void EffectDesigner::updateHeader()
{
    QString on;
    if (isBench())
    {
        QStringList names;
        if (m_doc != nullptr)
            for (quint32 gid : m_tryOn)
                if (const FixtureGroup *g = m_doc->fixtureGroup(gid))
                    names << g->name();
        on = tr("the bench");
        m_tryOnBtn->setText(names.isEmpty() ? tr("Try on: (none) ▾")
                                            : tr("Try on: %1 ▾").arg(names.join(QStringLiteral(", "))));
        m_tryOnBtn->show();
    }
    else
    {
        on = m_targetLabel.isEmpty() ? tr("%n fixture(s)", "", previewFixtures().count()) : m_targetLabel;
        m_tryOnBtn->hide();
    }
    const QLCPalette *o = m_doc == nullptr ? nullptr : m_doc->palette(m_originalId);
    QString what = tr("New effect");
    if (o != nullptr)
        what = m_doc->showTree()->isInlinePalette(o->id()) ? tr("This layer's effect") : o->name();
    m_title->setText(tr("<b>Effect designer</b> &nbsp;%1 <span style=\"color:%3\">on %2</span>")
                     .arg(what.toHtmlEscaped(), on.toHtmlEscaped(),
                          AppUtil::quietTextColor(QApplication::palette()).name()));
    m_onRig->setText(previewText());
}

void EffectDesigner::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    // The title's quiet words carry their colour in the text.
    if (event->type() == QEvent::PaletteChange && m_title != nullptr && m_onRig != nullptr)
        updateHeader();
}

void EffectDesigner::updateButtons()
{
    const bool picked = !effectName().isEmpty();
    const QLCPalette *o = m_doc == nullptr ? nullptr : m_doc->palette(m_originalId);
    const bool named = o != nullptr && !m_doc->showTree()->isInlinePalette(o->id());
    m_keepBtn->setEnabled(picked);
    m_savePalBtn->setEnabled(picked);
    m_updateBtn->setVisible(named);
    m_updateBtn->setEnabled(named && isModified());
    updateMakeLayerButton();
    if (named)
    {
        m_updateBtn->setText(tr("Update “%1”").arg(o->name()));
        m_updateBtn->setToolTip(tr("Change the palette itself: everywhere it plays plays this"));
    }
    if (m_oneOffAllowed)
        m_hint->setText(tr("Keep on This Layer makes a one-off, as a picked value is. Save in This Show names it "
                           "and files it for the whole show. Nothing changes until you choose."));
    else if (named)
        m_hint->setText(tr("A copy is being designed: Update changes “%1” everywhere it plays; "
                           "Save in This Show makes a new one beside it.").arg(o->name()));
    else
        m_hint->setText(tr("Pick an effect and shape it on the bench. Save in This Show keeps it for the show; "
                           "Make a layer puts it on the Try on groups in a cue or a scene; "
                           "Export… takes it to another show."));
}

void EffectDesigner::scheduleBrowserReload()
{
    if (m_reloadQueued)
        return;
    m_reloadQueued = true;
    QTimer::singleShot(0, this, [this]() {
        m_reloadQueued = false;
        m_browser->reload();
    });
}

/****************************************************************************
 * EffectLayerHost: a cue layer's half of the designer (board Q263)
 ****************************************************************************/

EffectLayerHost::EffectLayerHost(Doc *doc, EffectDesigner *designer, quint32 cueId, quint32 layerId,
                                 const Target &target, const QString &key, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_cueId(cueId)
    , m_layerId(layerId)
    , m_target(target)
    , m_designer(designer)
{
    setObjectName(QStringLiteral("effectLayerHost"));
    if (m_doc == nullptr || m_designer.isNull() || m_doc->showTree() == nullptr)
        return;
    const ShowTreeByHand st = m_doc->showTree();
    const CueList *list = st->listOfCue(cueId);
    // Opened on one effect's row: a pick of another kind replaces it. From
    // the layer, or its Effect row, another kind goes beside the others.
    m_replacesOtherKind = isEffectKey(key) && key != QLatin1String("Effect.");
    const Cue *cue = st->cue(cueId);
    const Layer *own = cue == nullptr ? nullptr : cue->layer(layerId);
    if (own != nullptr && m_target.isEmpty())
        m_target = own->target;

    // What the layer plays now: its effect (the row's, else its first),
    // and the rest as the preview's base.
    QList<quint32> base;
    if (list != nullptr)
    {
        const QList<ResolvedCue> rcs = st->resolved(*list);
        const int index = list->indexOf(cueId);
        const ResolvedLayer *rl = index >= 0 && index < rcs.count() ? rcs.at(index).layer(m_target) : nullptr;
        if (rl != nullptr)
        {
            for (auto it = rl->values.constBegin(); it != rl->values.constEnd(); ++it)
            {
                if (it.value().look.none)
                    continue;
                if (isEffectKey(it.key()))
                {
                    // The row's effect, to edit. From the layer ("Design
                    // effect…") it starts fresh: a new effect goes beside
                    // the ones there ("both a position and an intensity
                    // effect"), one of the same kind is replaced.
                    const bool row = isEffectKey(key) && key != QLatin1String("Effect.");
                    const bool wanted = row ? it.key() == key
                                            : key.isEmpty() && m_previous.key.isEmpty();
                    if (wanted)
                    {
                        m_previous = it.value().look;
                        m_previousOwn = it.value().origin == Origin::Own;
                    }
                }
                else if (!isLineParamKey(it.key()))
                {
                    base << it.value().look.palettes;
                }
            }
        }
    }

    const QString where = own != nullptr && !own->name.isEmpty() ? own->name : st->targetLabel(m_target);
    const QString cueText = list == nullptr ? QString() : st->cueLabel(*list, list->indexOf(cueId));
    m_where = cueText.isEmpty() ? where : tr("%1 · %2").arg(cueText, where);

    QList<quint32> groups = m_target.groups, fixtures = m_target.fixtures;
    for (quint32 set : m_target.sets)
        if (const GroupSet *gs = st->groupSet(set))
        {
            groups << gs->groups;
            fixtures << gs->fixtures;
        }
    m_designer->setTargets(groups, fixtures, tr("%1 — %n fixture(s)", "", st->targetFixtures(m_target).count())
                                                 .arg(st->targetLabel(m_target)));
    m_designer->setBaseLooks(base);
    m_designer->setOneOffAllowed(true);
    m_designer->setOneOffLabel(QStringLiteral("%1 %2").arg(cueText, where).trimmed());
    m_designer->setContextChoice(true);
    m_designer->setEffect(m_previous.palettes.value(0, QLCPalette::invalidId()), m_previous.own);

    connect(m_designer.data(), &EffectDesigner::effectChosen, this,
            [this](quint32 pid, const QList<quint32> &own, EffectDesigner::Outcome outcome) {
        if (outcome == EffectDesigner::UpdatedPalette && m_previous.palettes.value(0) == pid
            && m_previous.own == own)
        {
            m_applied = true;           // the layer already plays it
            emit kept(pid);
            return;
        }
        if (apply(pid, own))
            emit kept(pid);
    });
}

EffectLayerHost::~EffectLayerHost()
{
}

bool EffectLayerHost::apply(quint32 paletteId, const QList<quint32> &own)
{
    if (m_doc == nullptr || m_doc->showTree() == nullptr)
        return false;
    const ShowTreeByHand st = m_doc->showTree();
    const QLCPalette *p = m_doc->palette(paletteId);
    if (p == nullptr)
        return false;
    const QString key = effectKey(st->effectKind(p));
    auto set = [this, st](const Look &look) {
        return m_layerId != ShowTree::invalidId() && st->cue(m_cueId) != nullptr
                       && st->cue(m_cueId)->layer(m_layerId) != nullptr
                   ? st->setLayerLook(m_cueId, m_layerId, look)
                   : st->setTargetLook(m_cueId, m_target, look);
    };
    st->beginBatch(tr("Design effect on %1").arg(st->targetLabel(m_target)));
    bool any = false;
    // Opened on one effect's row and given another kind: that row's
    // effect is replaced. Opened on the layer, a new kind goes beside the
    // others (a movement and an intensity effect together); the same kind
    // is replaced by setting its key.
    if (m_replacesOtherKind && !m_previous.key.isEmpty() && m_previous.key != key)
    {
        Look gone;
        gone.key = m_previous.key;
        gone.none = !m_previousOwn;     // tracked in: off from here; its own: cleared
        any |= set(gone);
    }
    Look look;
    look.key = key;
    look.palettes << paletteId;
    look.own = own;
    any |= set(look);
    st->endBatch(any);
    m_applied = m_applied || any;
    // The next keep edits what this one left (a one-off edited in place), as
    // from its row: given another kind it is replaced, never listed twice.
    if (any)
    {
        m_replacesOtherKind = true;
        m_previous = look;
        m_previousOwn = true;
    }
    return any;
}
