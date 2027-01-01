/*
  Q Light Controller Plus
  lookeditor.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#include <QShowEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QCompleter>
#include <QStackedWidget>
#include <QColorDialog>
#include "apputil.h"
#include "stagecolourpicker.h"
#include <QCheckBox>
#include <QSignalBlocker>
#include <QScrollArea>
#include <QSplitter>
#include <QComboBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QSlider>
#include <QLabel>
#include <QTextDocument>
#include <QFrame>
#include <QStyle>
#include <QPixmap>
#include <QIcon>
#include <QSet>
#include <QToolButton>
#include <QKeyEvent>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QDataStream>
#include <QMenu>
#include <functional>
#include <algorithm>

#include <QTreeWidget>
#include <QDialogButtonBox>
#include <QShortcut>
#include <QTextBrowser>
#include <QDialog>
#include <QGridLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QImageReader>
#include <QPushButton>
#include <QPainter>
#include <QPaintEvent>
#include <QSignalBlocker>
#include <cmath>
#include "lookeditor.h"
#include "gelpicker.h"
#include "colourmatch.h"
#include "showlevel.h"
#include "effectrows.h"
#include "contextmenus.h"
#include "programmercontroller.h"
#include "treefold.h"
#include "venuecorrections.h"
#include "lengthspinbox.h"
#include "speedspinbox.h"
#include "measurementunits.h"
#include "palettenaming.h"
#include "paletteops.h"
#include "undogesture.h"
#include "effectorigin.h"
#include "effectruns.h"
#include "fadetimespin.h"
#include "effectbrowser.h"
#include "qlcfile.h"
#include "qlcfixturedefcache.h"
#include "wledfixture.h"
#include "effectinstance.h"
#include "wledpalettestrips.h"
#include "pathdrawwidget.h"
#include "gradientdirectionwidget.h"
#include "matriximage.h"
#include "virtualconsole/vcxypadarea.h"
#include <QTabWidget>
#include "capabilitybar.h"
#include "qlcpalette.h"

/* The block of one effect's settings, with the faint tint behind it that
   shows where it starts and finishes. Painted from the palette at every
   paint, so every app theme (and a theme change) is followed. */
namespace {
class EffectSettingsPane : public QWidget
{
public:
    explicit EffectSettingsPane(QWidget *parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("effectSettings"));
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(LookEditor::settingsTint(palette(), property("tintAlt").toBool()));
        p.drawRoundedRect(QRectF(rect()), 4, 4);
    }
};

/* The effect's settings column: it scrolls down, never sideways, so it asks
   for the width its rows need (with room for the scroll bar) instead of
   letting a splitter squeeze it under that and cut the rows' right ends --
   the value boxes, on Windows' fonts (CI, 2026-12-05). The page stack
   ignores its pages' minimums, so LookEditor::fitPageWidth() passes this
   one on; onRowsChanged tells it when the rows were rebuilt. */
class EffectDetailsScroll final : public QScrollArea
{
public:
    explicit EffectDetailsScroll(QWidget *parent) : QScrollArea(parent) {}

    std::function<void()> onRowsChanged;

    QSize minimumSizeHint() const override
    {
        QSize s = QScrollArea::minimumSizeHint();
        if (widget() != nullptr)
            s.setWidth(qMax(s.width(), widget()->minimumSizeHint().width()
                                       + style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, this)
                                       + 2 * frameWidth()));
        return s;
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        // Its rows were rebuilt: so may the width they need.
        if (o == widget() && e->type() == QEvent::LayoutRequest)
        {
            updateGeometry();
            if (onRowsChanged)
                onRowsChanged();
        }
        return QScrollArea::eventFilter(o, e);
    }
};
}

#include "monitorproperties.h"
#include "performerfill.h"
#include "gobolibrary.h"
#include "fixtureglass.h"
#include "stagetarget.h"
#include "linespread.h"
#include "linespreadpreview.h"
#include "aimsolver.h"
#include "lineplanview.h"
#include "areacover.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "fixturegroup.h"
#include "fixture.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "scene.h"
#include "doc.h"
#include "effectscriptrunner.h"
#include "effectscript.h"
#include "effectscriptcache.h"
#include "effectpresetcache.h"
#include "effectscripteditor.h"
#include <QStandardItemModel>
#include <QFileInfo>
#include <QFile>
#include <QDir>
#include <QFileDialog>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QDesktopServices>
#include <QUrl>
#include <QRegularExpression>
#include <QInputDialog>
#include <QMessageBox>
#include <QPushButton>
#include "inputpatch.h"
#include "inputoutputmap.h"
#include "qlcioplugin.h"
#include "qlceventpos.h"
#include "speedmasters.h"
#include "spreadlayer.h"
#include "wledconfigcheck.h"
#include "spreadpreview.h"
#include "formationeditor.h"
#include "fadeshape.h"
#include "itemicons.h"
#include "morefold.h"

namespace
{
// One name for a script parameter on every surface: the Show Tree's rows use
// the same EffectRows::paramLabel (UX-77).
QString paramRowLabel(const EffectScript::ParamDef &pd)
{
    return LookEditor::paramLabel(pd);
}
}

// VC XY pad works in DMX space [0..256); palette pan/tilt are degrees.
static const qreal XY_MAX = 256.0;
static const int PAN_DEG = 540;
static const int TILT_DEG = 270;

static const char *PALETTE_DROP_MIME = "application/x-qlcplus-palettes";

// Effect picker combo: each item is a category header, a raw engine script, or
// a preset. The kind is stored at EffectKindRole, the name at Qt::UserRole.
// A WLED item is one of WLED's own effects, run ON WLED fixtures by the device
// (QLCPalette::wledEffect()) and by its port, where there is one, elsewhere.
enum { EffectKindHeader = 0, EffectKindScript = 1, EffectKindPreset = 2, EffectKindWled = 3,
       EffectKindShow = 4 };    ///< one of the show's effect palettes ("show:<id>"): copied in
static const int EffectKindRole = Qt::UserRole + 1;

// The effect picker's tabs, and their order: EffectScriptCache::browserTab().

/** Drop zone widget for binding an effect palette slot.
 *  Accepts drag-drop from the palette tree AND click-to-pick (left-click
 *  opens a menu of all palettes whose type matches m_slotType).
 *  Right-click → Clear. */
class PaletteDropZone : public QLabel
{
public:
    PaletteDropZone(const QString &slotName, Doc *doc,
                    std::function<void(const QString&, quint32)> onChange,
                    QWidget *parent = nullptr)
        : QLabel(parent), m_slotName(slotName), m_doc(doc)
        , m_onChange(onChange), m_paletteId(QLCPalette::invalidId())
    {
        setAcceptDrops(true);
        setFrameShape(QFrame::StyledPanel);
        setLineWidth(1);
        setMargin(3);
        setMinimumHeight(24);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);
        setContextMenuPolicy(Qt::CustomContextMenu);
        connect(this, &QLabel::customContextMenuRequested, [this](const QPoint &pos) {
            QMenu menu;     // no parent: another look takes this slot away while it is open
            fillMenu(&menu);
            AppUtil::execMenuFor(&menu, this, mapToGlobal(pos));
        });
        updateDisplay();
    }

    /** Restrict the pick-menu to palettes of this type (QLCPalette type string). */
    void setSlotType(QLCPalette::PaletteType t) { m_slotType = t; }

    // suppressCallback: pass true when called programmatically during widget
    // construction so the onChange lambda isn't fired as if the user changed
    // the binding.
    void setPaletteId(quint32 pid, bool suppressCallback = false)
    {
        m_paletteId = pid;
        updateDisplay();
        if (!suppressCallback && m_onChange) m_onChange(m_slotName, pid);
    }

    quint32 paletteId() const { return m_paletteId; }

    /** The right-click (the canon, docs/design/CONTEXT_MENUS.md): this
     *  slot's Clear on top, then the palette's own menu, as everywhere. */
    void fillMenu(QMenu *out)
    {
        ContextMenu menu(out);
        menu.add(ContextMenu::Place, tr("Clear"), [this]() { setPaletteId(QLCPalette::invalidId()); },
                 QStringLiteral("dropZoneClear"))->setEnabled(m_paletteId != QLCPalette::invalidId());
        if (m_doc != nullptr && m_doc->palette(m_paletteId) != nullptr)
        {
            ContextMenus::PalettePlace place;
            place.parent = this;
            place.changed = [this]() { updateDisplay(); };
            ContextMenus::palette(menu, m_doc, { m_paletteId }, place);
        }
    }

protected:
    void mousePressEvent(QMouseEvent *ev) override
    {
        if (ev->button() != Qt::LeftButton) { QLabel::mousePressEvent(ev); return; }
        showPickMenu(qlcEventGlobalPos(ev));
    }

    void dragEnterEvent(QDragEnterEvent *ev) override
    {
        if (ev->mimeData()->hasFormat(QLatin1String(PALETTE_DROP_MIME)))
        {
            setStyleSheet("QLabel { border: 2px solid palette(highlight); padding: 2px; color: palette(text); }");
            ev->acceptProposedAction();
        }
        else ev->ignore();
    }

    void dragLeaveEvent(QDragLeaveEvent *) override { updateDisplay(); }

    void dropEvent(QDropEvent *ev) override
    {
        const QByteArray data = ev->mimeData()->data(QLatin1String(PALETTE_DROP_MIME));
        QDataStream stream(data);
        quint32 pid;
        stream >> pid;
        if (pid != QLCPalette::invalidId())
            setPaletteId(pid);
        ev->acceptProposedAction();
    }

private:
    void showPickMenu(const QPoint &globalPos)
    {
        QMenu menu;
        // Show all palettes matching the slot type (or all if type is Undefined)
        bool any = false;
        for (QLCPalette *p : m_doc->palettes())
        {
            if (!p) continue;
            if (m_slotType != QLCPalette::Undefined && p->type() != m_slotType) continue;
            QAction *act = menu.addAction(p->name());
            act->setData(p->id());
            if (p->id() == m_paletteId) { act->setCheckable(true); act->setChecked(true); }
            any = true;
        }
        if (!any)
            menu.addAction(tr("(no palettes available)"))->setEnabled(false);
        if (m_paletteId != QLCPalette::invalidId())
        {
            menu.addSeparator();
            QAction *clr = menu.addAction(tr("Clear"));
            clr->setData(QLCPalette::invalidId());
        }
        QAction *chosen = AppUtil::execMenuFor(&menu, this, globalPos);
        if (chosen && chosen->isEnabled())
            setPaletteId(chosen->data().toUInt());
    }

    void updateDisplay()
    {
        if (m_paletteId == QLCPalette::invalidId())
        {
            setText(tr("  click or drag palette here ▾"));
            setStyleSheet("QLabel { color: #888; border: 1px dashed #888; padding: 2px; }");
        }
        else
        {
            QLCPalette *pal = m_doc->palette(m_paletteId);
            setText(pal ? QString("  ") + pal->name() + QString("  ▾")
                        : tr("  (missing palette)"));
            setStyleSheet("QLabel { border: 1px solid #555; padding: 2px; color: palette(text); }");
        }
    }

    QString m_slotName;
    Doc *m_doc;
    std::function<void(const QString&, quint32)> m_onChange;
    quint32 m_paletteId = QLCPalette::invalidId();
    QLCPalette::PaletteType m_slotType = QLCPalette::Undefined;
};

LookEditor::LookEditor(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_contextScene(NULL)
    , m_paletteId(QLCPalette::invalidId())
    , m_loading(false)
{
    setProperty("helpTopic", QStringLiteral("build.md#the-inline-look-editor"));
    UndoGesture::watch();       // a drag is one undo step from the first press
    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);

    // Name row: "Name:" label + editable QLineEdit
    QHBoxLayout *nameRow = new QHBoxLayout();
    nameRow->setContentsMargins(0, 0, 0, 0);
    // ↩ Back: shown by a host that opened this over something (Esc too).
    m_backButton = new QToolButton(this);
    m_backButton->setObjectName(QStringLiteral("lookBack"));
    m_backButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    AppUtil::setThemedSheet(m_backButton, QStringLiteral("QToolButton { color: @ink:#e0b44a@; }"));
    m_backButton->hide();
    connect(m_backButton, &QToolButton::clicked, this, &LookEditor::backRequested);
    nameRow->addWidget(m_backButton);
    QLabel *nameLbl = new QLabel(tr("Name:"), this);
    nameLbl->setObjectName("lookNameLabel");
    nameLbl->setMinimumWidth(44);
    nameRow->addWidget(nameLbl);
    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setObjectName("lookName");
    m_nameEdit->setPlaceholderText(tr("palette name"));
    m_nameEdit->setEnabled(false);
    nameRow->addWidget(m_nameEdit, 1);
    root->addLayout(nameRow);
    connect(m_nameEdit, &QLineEdit::editingFinished, this, &LookEditor::slotNameEdited);
    /* This editor's own edits are what it shows; anything else that changes
       the palette's value or name (Undo, Redo on the shared stack) shows. */
    auto remember = [this](quint32 id) {
        if (id == m_paletteId)
            m_shownSignature = valueSignature(m_doc->palette(id));
    };
    connect(this, &LookEditor::paletteChanged, this, remember);
    connect(this, &LookEditor::paletteValueChanged, this, remember);
    if (PaletteOps *ops = m_doc->paletteOps())
        connect(ops, &PaletteOps::changed, this, [this]() {
            if (m_inValueEdit || m_loading)
                return;
            const QLCPalette *p = m_doc->palette(m_paletteId);
            if (p == NULL || valueSignature(p) == m_shownSignature)
                return;
            setPalette(m_paletteId);
            emit paletteChanged(m_paletteId);
        });

    // Info line: "used by N scene(s)" — updated when a palette is selected
    m_title = new QLabel(tr("Look editor"), this);
    m_title->setObjectName("lookTitle");
    AppUtil::setThemedText(m_title, QColor(), QStringLiteral("font-size: small;"));
    root->addWidget(m_title);

    m_warning = new QLabel(this);
    AppUtil::setThemedText(m_warning, QColor("#bb0000"), QStringLiteral("font-style: italic;"));
    m_warning->setWordWrap(true);
    m_warning->hide();
    root->addWidget(m_warning);

    m_trialNote = new QLabel(this);
    AppUtil::setThemedText(m_trialNote, QColor("#2a7ab8"), QStringLiteral("font-style: italic;"));
    m_trialNote->setWordWrap(true);
    m_trialNote->hide();
    root->addWidget(m_trialNote);

    // Several looks of one type selected: which ones a change sets.
    m_alsoNote = new QLabel(this);
    m_alsoNote->setObjectName(QStringLiteral("lookAlsoEditing"));
    AppUtil::setThemedText(m_alsoNote, QColor("#2a7ab8"), QStringLiteral("font-weight: bold;"));
    m_alsoNote->setWordWrap(true);
    m_alsoNote->hide();
    root->addWidget(m_alsoNote);

    m_usedBy = new QLabel(this);
    m_usedBy->setObjectName("lookEditorUsedBy");
    m_usedBy->setWordWrap(true);
    m_usedBy->setTextFormat(Qt::RichText);
    m_usedBy->hide();
    connect(m_usedBy, &QLabel::linkActivated, this, &LookEditor::usedByLinkActivated);
    root->addWidget(m_usedBy);

    // Per-look fade override row: "Fade in [ step ] s   out [ step ] s". Each
    // spin's minimum reads "step" — meaning fall back to the chaser step /
    // scene fade for that direction. Any value >= 0 overrides it for this look's
    // channels only, so colour can snap while movers glide (in) and a look can
    // release slower than it punches in (a "pulse": 0 in, slow out).
    m_fadeRow = new QWidget(this);
    QHBoxLayout *fadeLay = new QHBoxLayout(m_fadeRow);
    fadeLay->setContentsMargins(0, 0, 0, 0);
    m_fadeInLabel = new QLabel(tr("Fade in"), m_fadeRow);
    m_fadeInLabel->setToolTip(tr("This look's own fade, for its channels only. 0 snaps; "
                                 "\"scene\" (the lowest value) follows the scene's fade."));
    fadeLay->addWidget(m_fadeInLabel);
    // The one fade-time control (FadeTimeSpin); labels set per look.
    m_fadeInSpin = new FadeTimeSpin(m_fadeRow, tr("scene"));
    connect(m_fadeInSpin, &FadeTimeSpin::msChanged, this, &LookEditor::slotFadeTimeChanged);
    fadeLay->addWidget(m_fadeInSpin);
    fadeLay->addSpacing(8);
    m_fadeOutLabel = new QLabel(tr("out"), m_fadeRow);
    fadeLay->addWidget(m_fadeOutLabel);
    m_fadeOutSpin = new FadeTimeSpin(m_fadeRow, tr("scene"));
    connect(m_fadeOutSpin, &FadeTimeSpin::msChanged, this, &LookEditor::slotFadeTimeChanged);
    fadeLay->addWidget(m_fadeOutSpin);
    fadeLay->addStretch(1);
    root->addWidget(m_fadeRow);
    m_fadeRow->hide();

    // More Fade Settings (UX-86): what most looks never need -- a delay
    // before the fade in, and a curve of its own.
    m_fadeMore = new MoreFold(tr("Fade Settings"), QStringLiteral("lookFade"), m_fadeRow);
    m_fadeMore->setObjectName("lookFadeMore");
    m_fadeMore->setToolTip(tr("This look's delay before it starts, and the curve its fades follow."));
    fadeLay->addWidget(m_fadeMore);
    m_fadeMoreRow = new QWidget(this);
    QHBoxLayout *moreLay = new QHBoxLayout(m_fadeMoreRow);
    moreLay->setContentsMargins(0, 0, 0, 0);
    QLabel *delayLabel = new QLabel(tr("Delay"), m_fadeMoreRow);
    moreLay->addWidget(delayLabel);
    m_fadeDelay = new FadeTimeSpin(m_fadeMoreRow);
    m_fadeDelay->setObjectName("lookFadeDelay");
    m_fadeDelay->setToolTip(tr("How long this look waits before it starts to fade in."));
    delayLabel->setToolTip(m_fadeDelay->toolTip());
    connect(m_fadeDelay, &FadeTimeSpin::msChanged, this, &LookEditor::slotFadeShapeChanged);
    moreLay->addWidget(m_fadeDelay);
    moreLay->addSpacing(8);
    moreLay->addWidget(new QLabel(tr("Curve"), m_fadeMoreRow));
    m_fadeCurve = new QComboBox(m_fadeMoreRow);
    m_fadeCurve->setObjectName("lookFadeCurve");
    m_fadeCurve->setIconSize(QSize(20, 20));
    m_fadeCurve->addItem(ItemIcons::fadeCurveIcon(FadeShape::Inherit), tr("the cue's"), int(FadeShape::Inherit));
    m_fadeCurve->setItemData(0, tr("The curve of the cue that plays the scene; straight anywhere else."),
                             Qt::ToolTipRole);
    for (int shape = FadeShape::Linear; shape <= FadeShape::EaseOut; ++shape)
    {
        m_fadeCurve->addItem(ItemIcons::fadeCurveIcon(shape), FadeShape::label(shape), shape);
        m_fadeCurve->setItemData(m_fadeCurve->count() - 1, FadeShape::hint(shape), Qt::ToolTipRole);
    }
    connect(m_fadeCurve, QOverload<int>::of(&QComboBox::activated), this, &LookEditor::slotFadeShapeChanged);
    moreLay->addWidget(m_fadeCurve);
    moreLay->addStretch(1);
    root->addWidget(m_fadeMoreRow);
    m_fadeMoreRow->hide();
    connect(m_fadeMore, &QToolButton::toggled, this, &LookEditor::showFadeMore);

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName("lookPages");
    // QStackedWidget's minimumSizeHint() is the max over ALL pages, not just
    // the current one (a well-known Qt quirk — same one QTabWidget has at
    // the app-window level). The pan/tilt page's 200x200 XY pad
    // (setMinimumSize below) was the widest page, so it silently forced this
    // editor — and everything above it (canvas pane, Programming tab, the
    // whole main window) — to never shrink below that, even on the Color or
    // Dimmer page. Ignored + an explicit floor stops that from leaking out;
    // whichever page IS current still enforces its own real minimum size
    // normally within the space it's given.
    m_stack->setSizePolicy(QSizePolicy::Ignored, m_stack->sizePolicy().verticalPolicy());
    m_stack->setMinimumWidth(200);
    root->addWidget(m_stack);
    connect(m_stack, &QStackedWidget::currentChanged, this, [this](int) { fitPageWidth(); });

    // Empty page
    QWidget *empty = new QWidget(this);
    QVBoxLayout *el = new QVBoxLayout(empty);
    /* No label here. The title bar immediately above this already reads
       "Select a look to edit it", and the two said the same thing one line
       apart -- which is how an empty panel ends up carrying more text than a
       full one. */
    el->addStretch();
    m_pageEmpty = m_stack->addWidget(empty);

    // Color page: RGB picker on the LEFT, vertical numbered sliders (R G B,
    // then extra emitters White / Amber / UV) on the RIGHT — always visible
    // beside the (tall) colour dialog rather than scrolled off-screen above
    // or below it. Numbered 1-6 to match PMJOverlay::slotRoleActivated's
    // Level-role fader mapping (fader N controls the Nth slider here), so
    // it's visible on screen which physical fader does what.
    //
    // The page is a scroll area over a body that never shrinks below what
    // its layouts need: too narrow or short, it scrolls -- it never lays
    // the sliders over the picker or the button over the wheel row. Narrow
    // (the picker's own width + the sliders' don't fit side by side), the
    // sliders go in a row under the picker (colourFlow()).
    m_colourScroll = new QScrollArea(this);
    m_colourScroll->setObjectName("lookColourScroll");
    m_colourScroll->setFrameShape(QFrame::NoFrame);
    m_colourScroll->setWidgetResizable(true);
    QWidget *colorPage = new QWidget();
    colorPage->setObjectName("lookColourBody");
    m_colourScroll->setWidget(colorPage);
    m_colourScroll->viewport()->installEventFilter(this);
    m_colourBody = colorPage;
    QVBoxLayout *cv = new QVBoxLayout(colorPage);
    cv->setContentsMargins(0, 0, 0, 0);
    QBoxLayout *cl = new QBoxLayout(QBoxLayout::LeftToRight);
    m_colourFlow = cl;
    cl->setContentsMargins(0, 0, 0, 0);
    cv->addLayout(cl, 1);

    m_colorDialog = new QColorDialog(colorPage);
    m_colorDialog->setObjectName("lookColor");
    m_colorDialog->setOptions(QColorDialog::NoButtons
                              | QColorDialog::DontUseNativeDialog);
    m_colorDialog->setWindowFlags(Qt::Widget);
    // Embedded, a QDialog would take Esc to hide itself (reject()): the
    // picker gone, nothing to bring it back. Esc goes on to the host.
    m_colorDialog->installEventFilter(this);
    // The swatch grid is the stage colours, hover says which; see StageColourPicker.
    StageColourPicker::install(m_colorDialog);
    // The dialog keeps the size its own layout needs (squeezing it, as this
    // once did, left its swatches over its "Pick Screen Color" button).
    cl->addWidget(m_colorDialog, 0, Qt::AlignTop | Qt::AlignLeft);

    // One vertical slider (numbered label above) per channel.
    auto makeColorCol = [&](int number, const QString &name, QSlider *&slider,
                             const char *slotSignature) -> QWidget* {
        QWidget *col = new QWidget(colorPage);
        QVBoxLayout *vl = new QVBoxLayout(col);
        vl->setContentsMargins(2, 0, 2, 0);
        vl->addWidget(new QLabel(QStringLiteral("%1 %2").arg(number).arg(name), col),
                      0, Qt::AlignHCenter);
        slider = new QSlider(Qt::Vertical, col);
        slider->setRange(0, 255);
        slider->setMinimumHeight(230);   // a fader, as tall as the picker's field
        vl->addWidget(slider, 1, Qt::AlignHCenter);
        connect(slider, SIGNAL(valueChanged(int)), this, slotSignature);
        return col;
    };
    QWidget *extras = new QWidget(colorPage);
    QHBoxLayout *xl = new QHBoxLayout(extras);
    xl->setContentsMargins(0, 0, 0, 0);
    QWidget *redRow   = makeColorCol(1, tr("R"),  m_redSlider,   SLOT(slotRgbSliderChanged()));
    QWidget *greenRow = makeColorCol(2, tr("G"),  m_greenSlider, SLOT(slotRgbSliderChanged()));
    QWidget *blueRow  = makeColorCol(3, tr("B"),  m_blueSlider,  SLOT(slotRgbSliderChanged()));
    m_whiteRow = makeColorCol(4, tr("W"),  m_whiteSlider, SLOT(slotColorExtraChanged()));
    m_amberRow = makeColorCol(5, tr("A"),  m_amberSlider, SLOT(slotColorExtraChanged()));
    m_uvRow    = makeColorCol(6, tr("UV"), m_uvSlider,    SLOT(slotColorExtraChanged()));
    xl->addWidget(redRow);
    xl->addWidget(greenRow);
    xl->addWidget(blueRow);
    xl->addWidget(m_whiteRow);
    xl->addWidget(m_amberRow);
    xl->addWidget(m_uvRow);
    // Sliders as tall as the picker, not as the page: on a big screen a
    // 900 px slider is no fader. Anything left over is empty space at the end.
    extras->setMaximumHeight(420);
    cl->addWidget(extras, 0, Qt::AlignTop);
    cl->addStretch(1);

    /* Use it: a gel by its number or a white by its temperature, typed
       ("L201", "R80", "3200K") or picked in the swatch book. Each light
       makes it with its own LEDs (QLCPalette::colourSource()). */
    m_gelRow = new QWidget(colorPage);
    m_gelRow->setObjectName("lookColourGelRow");
    QHBoxLayout *gelLayout = new QHBoxLayout(m_gelRow);
    gelLayout->setContentsMargins(0, 0, 0, 0);
    QLabel *gelLabel = new QLabel(tr("Gel or K:"), m_gelRow);
    gelLayout->addWidget(gelLabel);
    m_gelEdit = new QLineEdit(m_gelRow);
    m_gelEdit->setObjectName("lookColourGel");
    m_gelEdit->setPlaceholderText(tr("L201, R80, G480 or 3200K"));
    m_gelEdit->setToolTip(tr("A gel by its number (Lee L201, Rosco R80, GAM G480, E-Colour+ E201) or "
                             "a white by its temperature (3200K). Each light makes it with its own "
                             "LEDs: an RGBW par uses its white, an RGBA its amber."));
    m_gelEdit->setClearButtonEnabled(true);
    m_gelEdit->setCompleter(GelPicker::makeCompleter(m_gelEdit));
    gelLabel->setBuddy(m_gelEdit);
    gelLayout->addWidget(m_gelEdit, 1);
    m_gelBook = new QToolButton(m_gelRow);
    m_gelBook->setObjectName("lookColourGelBook");
    m_gelBook->setText(tr("Swatch Book…"));
    m_gelBook->setToolTip(tr("Every gel and white as a swatch, by book."));
    gelLayout->addWidget(m_gelBook);
    cv->addWidget(m_gelRow, 0);
    m_gelNote = new QLabel(colorPage);
    m_gelNote->setObjectName("lookColourGelNote");
    m_gelNote->setWordWrap(true);
    m_gelNote->setVisible(false);
    cv->addWidget(m_gelNote, 0);
    connect(m_gelEdit, &QLineEdit::returnPressed, this, &LookEditor::slotGelEntered);
    connect(m_gelEdit->completer(), QOverload<const QString &>::of(&QCompleter::activated),
            this, [this](const QString &text) {
                m_gelEdit->setText(text);
                slotGelEntered();
            });
    connect(m_gelBook, &QToolButton::clicked, this, &LookEditor::slotGelBook);

    // A slot of the colour wheels / rings by name: a ring's chase is no
    // colour the picker can make.
    m_macroRow = new QWidget(colorPage);
    QHBoxLayout *ml = new QHBoxLayout(m_macroRow);
    ml->setContentsMargins(0, 0, 0, 0);
    QLabel *macroLabel = new QLabel(tr("Wheel / ring:"), m_macroRow);
    ml->addWidget(macroLabel);
    m_macroCombo = new QComboBox(m_macroRow);
    m_macroCombo->setObjectName("lookColourMacro");
    m_macroCombo->setToolTip(tr("What colour wheels and colour rings play. Nearest to the colour: "
                                "each its slot nearest the colour above (black is a ring's off). "
                                "A slot by name -- a ring's chase, say -- plays that slot where a "
                                "wheel or ring has it, and the colour everywhere else."));
    macroLabel->setBuddy(m_macroCombo);
    ml->addWidget(m_macroCombo, 1);
    cv->addWidget(m_macroRow, 0);
    m_macroRow->setVisible(false);
    connect(m_macroCombo, SIGNAL(activated(int)), this, SLOT(slotColourMacroChanged(int)));

    // The named colour nearest the picker's ("~ Flesh  #ffcdaa").
    m_colourName = new QLabel(colorPage);
    m_colourName->setObjectName("lookColourName");
    m_colourName->setToolTip(tr("The stage colour nearest this one."));
    cv->addWidget(m_colourName, 0);

    m_colorWarning = new QLabel(colorPage);
    m_colorWarning->setWordWrap(true);
    AppUtil::setThemedText(m_colorWarning, QColor("#e0a030"));
    m_colorWarning->setVisible(false);
    cv->addWidget(m_colorWarning, 0);

    m_pageColor = m_stack->addWidget(m_colourScroll);
    connect(m_colorDialog, SIGNAL(currentColorChanged(QColor)),
            this, SLOT(slotColorChanged(QColor)));

    // Dimmer page — gradient bar with capability (strobe) region marks.
    QWidget *dimmer = new QWidget(this);
    QVBoxLayout *dv = new QVBoxLayout(dimmer);
    QHBoxLayout *dtop = new QHBoxLayout();
    dv->addLayout(dtop);
    dtop->addWidget(new QLabel(tr("Intensity"), dimmer));
    dtop->addStretch();
    m_dimmerValue = new QLabel("0", dimmer);
    m_dimmerValue->setObjectName("lookDimmerValue");
    m_dimmerValue->setMinimumWidth(40);
    dtop->addWidget(m_dimmerValue);
    m_dimmerBar = new CapabilityBar(dimmer);
    m_dimmerBar->setObjectName("lookDimmer");
    dv->addWidget(m_dimmerBar);
    // Capability name at the current value on a representative fixture.
    m_dimmerCap = new QLabel(dimmer);
    AppUtil::setThemedText(m_dimmerCap, QColor(), QStringLiteral("font-style: italic;"));
    dv->addWidget(m_dimmerCap);
    m_pageDimmer = m_stack->addWidget(dimmer);
    connect(m_dimmerBar, SIGNAL(valueChanged(int)),
            this, SLOT(slotDimmerChanged(int)));

    // Strobe page — single 0-100 rate slider; DMX resolution is per-fixture.
    QWidget *strobePage = new QWidget(this);
    QVBoxLayout *stv = new QVBoxLayout(strobePage);
    QHBoxLayout *stop = new QHBoxLayout();
    stv->addLayout(stop);
    stop->addWidget(new QLabel(tr("Strobe rate"), strobePage));
    stop->addStretch();
    m_strobeValue = new QLabel("0%", strobePage);
    m_strobeValue->setMinimumWidth(40);
    stop->addWidget(m_strobeValue);
    m_strobeSlider = new QSlider(Qt::Horizontal, strobePage);
    m_strobeSlider->setRange(0, 100);
    m_strobeSlider->setValue(0);
    stv->addWidget(m_strobeSlider);
    stv->addStretch();
    m_pageStrobe = m_stack->addWidget(strobePage);
    connect(m_strobeSlider, SIGNAL(valueChanged(int)),
            this, SLOT(slotStrobeChanged(int)));

    // Pan/Tilt page (X/Y grid + named position presets + stage target)
    QWidget *pantilt = new QWidget(this);
    QVBoxLayout *ptv = new QVBoxLayout(pantilt);
    ptv->setContentsMargins(6, 6, 6, 6);
    ptv->setSpacing(6);

    // Top row: XY pad + preset buttons
    QHBoxLayout *pl = new QHBoxLayout();
    pl->setContentsMargins(0, 0, 0, 0);
    m_xyPad = new VCXYPadArea(pantilt);
    m_xyPad->setObjectName("lookPanTilt");
    m_xyPad->setMode(Doc::Operate); // interactive
    m_xyPad->setMinimumSize(200, 200);
    m_xyPad->setMaximumSize(280, 280); // keep the bottom look pane compact
    m_xyPad->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    pl->addWidget(m_xyPad, 0, Qt::AlignLeft | Qt::AlignTop);

    // Named position preset buttons (pan°, tilt°)
    // Degrees are in the palette's full-range convention:
    //   Pan  0-540°  (center = 270)
    //   Tilt 0-270°  (center = 135; up = low values, down = high)
    struct { const char *label; int pan; int tilt; } presets[] = {
        { "Home",   270, 135 },   // straight centre
        { "Down",   270, 270 },   // full tilt down
        { "Front",  270, 180 },   // ~45° forward tilt
        { "Left",     0, 135 },   // full pan left
        { "Right",  540, 135 },   // full pan right
    };
    QVBoxLayout *presetCol = new QVBoxLayout();
    presetCol->setSpacing(4);
    for (uint i = 0; i < sizeof(presets) / sizeof(presets[0]); i++)
    {
        QToolButton *btn = new QToolButton(pantilt);
        btn->setText(tr(presets[i].label));
        btn->setMinimumWidth(60);
        int pan = presets[i].pan, tilt = presets[i].tilt;
        connect(btn, &QToolButton::clicked, this, [this, pan, tilt]() {
            const QPointF pt(qreal(pan) / PAN_DEG * XY_MAX,
                             qreal(tilt) / TILT_DEG * XY_MAX);
            m_xyPad->blockSignals(true);
            m_xyPad->setPosition(pt);
            m_xyPad->blockSignals(false);
            m_xyPad->update();
            slotPanTiltChanged(pt);
        });
        presetCol->addWidget(btn);
    }
    presetCol->addStretch(1);
    pl->addLayout(presetCol);
    /* Where it lands: with lights in context, each head's beam solved
       forward from this position's DMX (as the rig view draws it), on a plan
       of the stage, and a line naming what it hits. */
    QVBoxLayout *landCol = new QVBoxLayout();
    landCol->setSpacing(2);
    m_ptLanding = new QLabel(pantilt);
    m_ptLanding->setObjectName(QStringLiteral("lookPanTiltLanding"));
    m_ptLanding->setWordWrap(true);
    m_ptLanding->setTextFormat(Qt::PlainText);
    landCol->addWidget(m_ptLanding);
    m_ptPlan = new LinePlanView(m_doc, pantilt);
    m_ptPlan->setObjectName(QStringLiteral("lookPanTiltPlan"));
    m_ptPlan->setPoppable(false);
    m_ptPlan->setAreaPlan(true);            // the show's areas, for where it lands
    // The pad and its buttons first: the plan takes what width is left.
    m_ptPlan->setMinimumSize(0, 140);
    m_ptPlan->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    m_ptLanding->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    landCol->addWidget(m_ptPlan, 1);
    pl->addLayout(landCol, 1);
    ptv->addLayout(pl);

    ptv->addStretch(1);

    m_pagePanTilt = m_stack->addWidget(pantilt);
    connect(m_xyPad, SIGNAL(positionChanged(QPointF)),
            this, SLOT(slotPanTiltChanged(QPointF)));

    // Aim page: target picker (no XY pad — position computed from rig geometry)
    QWidget *aim = new QWidget(this);
    QVBoxLayout *av = new QVBoxLayout(aim);
    av->setContentsMargins(6, 6, 6, 6);
    av->setSpacing(6);
    QHBoxLayout *aimRow = new QHBoxLayout();
    aimRow->setContentsMargins(0, 0, 0, 0);
    QLabel *aimLbl = new QLabel(tr("Aim at:"), aim);
    aimLbl->setMinimumWidth(60);
    aimRow->addWidget(aimLbl);
    m_aimTargetCombo = new QComboBox(aim);
    m_aimTargetCombo->setToolTip(tr("Stage target this palette aims at (rig geometry computes per-fixture pan/tilt)"));
    aimRow->addWidget(m_aimTargetCombo, 1);
    av->addLayout(aimRow);

    /* On a line: how far the lights spread along it. 0 puts them all on the
       centre, +5 evenly end to end, and below 0 across the centre -- the
       beams cross, fully at -5. */
    m_lineBox = new QWidget(aim);
    m_lineBox->setObjectName(QStringLiteral("lineControls"));
    QGridLayout *lg = new QGridLayout(m_lineBox);
    lg->setContentsMargins(0, 0, 0, 0);
    lg->setHorizontalSpacing(6);
    QLabel *spreadLbl = new QLabel(tr("Spread:"), m_lineBox);
    spreadLbl->setMinimumWidth(60);
    lg->addWidget(spreadLbl, 0, 0);
    QLabel *crossLbl = new QLabel(tr("cross"), m_lineBox);
    AppUtil::setThemedText(crossLbl);
    lg->addWidget(crossLbl, 0, 1);
    m_lineSpreadSlider = new QSlider(Qt::Horizontal, m_lineBox);
    m_lineSpreadSlider->setObjectName(QStringLiteral("lineSpreadSlider"));
    m_lineSpreadSlider->setRange(-50, 50);
    m_lineSpreadSlider->setTickPosition(QSlider::TicksBelow);
    m_lineSpreadSlider->setTickInterval(10);
    m_lineSpreadSlider->setMinimumWidth(90);
    m_lineSpreadSlider->setToolTip(tr("Right: the lights move out from the centre, to evenly "
                                      "end to end at +5. Left: they cross over the centre, "
                                      "fully crossed at -5. 0: all on the centre."));
    lg->addWidget(m_lineSpreadSlider, 0, 2);
    QLabel *outLbl = new QLabel(tr("spread"), m_lineBox);
    AppUtil::setThemedText(outLbl);
    lg->addWidget(outLbl, 0, 3);
    m_lineSpreadSpin = new QDoubleSpinBox(m_lineBox);
    m_lineSpreadSpin->setObjectName(QStringLiteral("lineSpread"));
    m_lineSpreadSpin->setRange(-LineSpread::maxSpread(), LineSpread::maxSpread());
    m_lineSpreadSpin->setSingleStep(0.1);
    m_lineSpreadSpin->setDecimals(1);
    lg->addWidget(m_lineSpreadSpin, 0, 4);
    /* Grouping: which lights move together. "1 2 3 cross 4 5 6" is halves
       whose groups swap sides; "1 and 2, then 3 and 4" is pairs, each pair
       a block. */
    QWidget *grow = new QWidget(m_lineBox);
    QHBoxLayout *gl = new QHBoxLayout(grow);
    gl->setContentsMargins(0, 0, 0, 0);
    m_lineGroupCombo = new QComboBox(grow);
    m_lineGroupCombo->setObjectName(QStringLiteral("lineGroup"));
    m_lineGroupCombo->addItem(tr("Each Light"), 1);
    m_lineGroupCombo->addItem(tr("Pairs"), 2);
    m_lineGroupCombo->addItem(tr("Threes"), 3);
    m_lineGroupCombo->addItem(tr("Fours"), 4);
    m_lineGroupCombo->addItem(tr("Halves"), LineSpread::Halves);
    m_lineGroupCombo->setToolTip(tr("Lights that move together, in order along the line. "
                                    "Halves: the first half and the second (an odd middle "
                                    "light stays on the centre)."));
    gl->addWidget(m_lineGroupCombo, 1);
    // Cross gets a row of its own: side by side, a narrow panel cut both combos.
    QWidget *crow = new QWidget(m_lineBox);
    QHBoxLayout *crossLay = new QHBoxLayout(crow);
    crossLay->setContentsMargins(0, 0, 0, 0);
    m_lineCrossCombo = new QComboBox(crow);
    m_lineCrossCombo->setObjectName(QStringLiteral("lineCross"));
    m_lineCrossCombo->addItem(tr("Groups Swap Sides"), int(LineSpread::SwapSides));
    m_lineCrossCombo->addItem(tr("Each Group Flips (mirror)"), int(LineSpread::Mirror));
    m_lineCrossCombo->setToolTip(tr("Below 0, what crosses: whole groups swap sides of the "
                                    "centre keeping their order (1 2 3 | 4 5 6 becomes "
                                    "4 5 6 | 1 2 3), or each group flips where it is "
                                    "(3 2 1 | 6 5 4)."));
    crossLay->addWidget(m_lineCrossCombo, 1);
    m_lineShareCheck = new QCheckBox(tr("Share a point"), grow);
    m_lineShareCheck->setObjectName(QStringLiteral("lineShare"));
    m_lineShareCheck->setToolTip(tr("A group's lights all land on one point, the groups "
                                    "spread end to end."));
    gl->addWidget(m_lineShareCheck);
    QLabel *groupLbl = new QLabel(tr("Group:"), m_lineBox);
    lg->addWidget(groupLbl, 1, 0);
    lg->addWidget(grow, 1, 1, 1, 4);
    lg->addWidget(new QLabel(tr("Cross:"), m_lineBox), 2, 0);
    lg->addWidget(crow, 2, 1, 1, 4);
    m_lineOrderCombo = new QComboBox(m_lineBox);
    m_lineOrderCombo->setObjectName(QStringLiteral("lineOrder"));
    m_lineOrderCombo->addItem(tr("Along the line, as they hang"), int(LineSpread::AlongLine));
    m_lineOrderCombo->addItem(tr("Look order"), int(LineSpread::LookOrder));
    m_lineOrderCombo->setToolTip(tr("Which light goes where: the one hanging nearest the "
                                    "line's start takes the start, or the order the look "
                                    "lists them in (its groups' head order, then its "
                                    "fixtures)."));
    lg->addWidget(new QLabel(tr("Order:"), m_lineBox), 4, 0);
    lg->addWidget(m_lineOrderCombo, 4, 1, 1, 4);
    for (QComboBox *cb : { m_lineGroupCombo, m_lineCrossCombo, m_lineOrderCombo })
        connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this](int) { slotLineSettingsChanged(); });
    connect(m_lineShareCheck, &QCheckBox::toggled, this, [this](bool) { slotLineSettingsChanged(); });
    m_linePreview = new LineSpreadPreview(m_doc, m_lineBox);
    lg->addWidget(m_linePreview, 3, 0, 1, 5);
    av->addWidget(m_lineBox);
    m_lineBox->hide();
    /* On an area (AREA_COVER.md): each light covers its own part of it,
       or, with Point at the centre, every light aims at its centre. The
       plan shows how much the lights in context light, as the Show Tree's
       layer page does. */
    m_areaBox = new QWidget(aim);
    m_areaBox->setObjectName(QStringLiteral("areaControls"));
    QVBoxLayout *areaLay = new QVBoxLayout(m_areaBox);
    areaLay->setContentsMargins(0, 0, 0, 0);
    areaLay->setSpacing(2);
    m_aimCentreCheck = new QCheckBox(tr("Point at the centre"), m_areaBox);
    m_aimCentreCheck->setObjectName(QStringLiteral("aimAreaCentre"));
    m_aimCentreCheck->setToolTip(tr("Every light aims at the area's centre, at head height above the "
                                    "deck there, instead of each covering its own part of the area."));
    areaLay->addWidget(m_aimCentreCheck);
    m_aimCover = new QLabel(m_areaBox);
    m_aimCover->setObjectName(QStringLiteral("lookAimCover"));
    m_aimCover->setWordWrap(true);
    m_aimCover->setTextFormat(Qt::PlainText);
    m_aimCover->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    areaLay->addWidget(m_aimCover);
    m_aimPlan = new LinePlanView(m_doc, m_areaBox);
    m_aimPlan->setObjectName(QStringLiteral("lookAimPlan"));
    m_aimPlan->setPoppable(false);
    m_aimPlan->setMinimumSize(0, 140);
    m_aimPlan->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    m_aimPlan->setToolTip(tr("The area from above: each light's part of it (dotted), its beam's footprint "
                             "at head height, and hatched what no beam reaches at the width its zoom has."));
    areaLay->addWidget(m_aimPlan, 1);
    av->addWidget(m_areaBox, 1);
    m_areaBox->hide();
    connect(m_aimCentreCheck, &QCheckBox::toggled, this, &LookEditor::slotAimCentreToggled);
    connect(m_lineSpreadSlider, &QSlider::valueChanged, this, [this](int v) {
        const QSignalBlocker b(m_lineSpreadSpin);
        m_lineSpreadSpin->setValue(v / 10.0);
        slotLineSettingsChanged();
    });
    connect(m_lineSpreadSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double v) {
        const QSignalBlocker b(m_lineSpreadSlider);
        m_lineSpreadSlider->setValue(int(std::lround(v * 10.0)));
        slotLineSettingsChanged();
    });
    /* Line of sight: off unless asked for, so an existing show never
       changes. On, a head with a drape, a wall or a riser between it and the
       target fades out while it is blocked and back when it is clear. */
    m_aimDimBlocked = new QCheckBox(tr("Dim lights that can't see the target"), aim);
    m_aimDimBlocked->setObjectName("aimDimWhenBlocked");
    m_aimDimBlocked->setToolTip(tr("Fade a head out while something solid on stage -- a closed "
                                   "drape, a wall, a riser, a tower -- stands between it and the "
                                   "target, and back up when the way is clear. Which features "
                                   "count is set in the Lighting Studio (Show > Line of sight)."));
    av->addWidget(m_aimDimBlocked);
    av->addStretch(1);
    m_pageAim = m_stack->addWidget(aim);
    connect(m_aimDimBlocked, SIGNAL(toggled(bool)),
            this, SLOT(slotAimDimWhenBlocked(bool)));
    /* Targets added, renamed or removed in the Lighting Studio while this
       look is open: the picker follows. */
    if (m_doc->monitorProperties() != nullptr)
        connect(m_doc->monitorProperties(), &MonitorProperties::stageTargetsChanged, this, [this]() {
            const QLCPalette *cur = m_doc->palette(m_paletteId);
            if (cur != nullptr && cur->type() == QLCPalette::Aim)
            {
                fillAimTargets(cur->stageTargetId());
                syncAreaControls();         // an area resized or made a point
            }
        });
    connect(m_aimTargetCombo, SIGNAL(currentIndexChanged(int)),
            this, SLOT(slotAimTargetChanged(int)));

    // Beam page: Focus / Frost / Iris sliders
    QWidget *beam = new QWidget(this);
    QVBoxLayout *bv = new QVBoxLayout(beam);
    bv->setContentsMargins(6, 6, 6, 6);
    auto makeBeamRow = [&](const QString &label, QSlider *&slider, QLabel *&val) {
        QHBoxLayout *row = new QHBoxLayout();
        bv->addLayout(row);
        QLabel *lbl = new QLabel(label, beam);
        lbl->setMinimumWidth(46);
        row->addWidget(lbl);
        slider = new QSlider(Qt::Horizontal, beam);
        slider->setRange(0, 255);
        row->addWidget(slider, 1);
        val = new QLabel("0", beam);
        val->setMinimumWidth(32);
        row->addWidget(val);
    };
    makeBeamRow(tr("Focus"), m_beamFocusSlider, m_beamFocusValue);
    makeBeamRow(tr("Frost"),  m_beamFrostSlider, m_beamFrostValue);
    makeBeamRow(tr("Iris"),   m_beamIrisSlider,  m_beamIrisValue);
    bv->addStretch(1);
    m_pageBeam = m_stack->addWidget(beam);
    connect(m_beamFocusSlider, &QSlider::valueChanged, this, &LookEditor::slotBeamChanged);
    connect(m_beamFrostSlider, &QSlider::valueChanged, this, &LookEditor::slotBeamChanged);
    connect(m_beamIrisSlider,  &QSlider::valueChanged, this, &LookEditor::slotBeamChanged);

    // Single-value page (gobo / shutter / pan / tilt / zoom)
    QWidget *single = new QWidget(this);
    QVBoxLayout *sv = new QVBoxLayout(single);
    // Named capabilities (gobo/shutter) from a representative fixture, with a
    // gobo image preview beside the picker.
    QHBoxLayout *sourceRow = new QHBoxLayout();
    sv->addLayout(sourceRow);
    m_singleSourceLabel = new QLabel(tr("Wheel of"), single);
    sourceRow->addWidget(m_singleSourceLabel);
    m_singleSourceCombo = new QComboBox(single);
    m_singleSourceCombo->setObjectName("singleSourceCombo");
    m_singleSourceCombo->setToolTip(tr("The look stores one DMX value; each fixture "
                                       "type has its own wheel. Pick the type whose "
                                       "gobos to choose from."));
    sourceRow->addWidget(m_singleSourceCombo, 1);
    m_singleSourceLabel->setVisible(false);
    m_singleSourceCombo->setVisible(false);
    connect(m_singleSourceCombo, SIGNAL(activated(int)),
            this, SLOT(slotSingleSourcePicked(int)));
    QHBoxLayout *pickRow = new QHBoxLayout();
    sv->addLayout(pickRow);
    m_singlePreview = new QLabel(single);
    m_singlePreview->setFixedSize(48, 48);
    m_singlePreview->setAlignment(Qt::AlignCenter);
    m_singlePreview->setFrameShape(QFrame::StyledPanel);
    m_singlePreview->setVisible(false);
    m_singleChannel = NULL;
    pickRow->addWidget(m_singlePreview);
    m_singleCombo = new QComboBox(single);
    m_singleCombo->setObjectName("singleCapabilityCombo");
    pickRow->addWidget(m_singleCombo, 1);
    QHBoxLayout *sl = new QHBoxLayout();
    sv->addLayout(sl);
    sl->addWidget(new QLabel(tr("Value"), single));
    m_singleSlider = new QSlider(Qt::Horizontal, single);
    m_singleSlider->setRange(0, 255);
    sl->addWidget(m_singleSlider, 1);
    m_singleValue = new QLabel("0", single);
    m_singleValue->setMinimumWidth(32);
    sl->addWidget(m_singleValue);
    // Gobo: one look, the same gobo on every type's own wheel, by name.
    m_goboNameRow = new QWidget(single);
    QHBoxLayout *gn = new QHBoxLayout(m_goboNameRow);
    gn->setContentsMargins(0, 0, 0, 0);
    gn->addWidget(new QLabel(tr("Gobo name"), m_goboNameRow));
    m_goboNameEdit = new QLineEdit(m_goboNameRow);
    m_goboNameEdit->setObjectName("goboNameEdit");
    m_goboNameEdit->setPlaceholderText(tr("(the same DMX value on every type)"));
    m_goboNameEdit->setToolTip(tr("Other fixture types play their own gobo of this name. A slot "
                                  "picked above is kept for that type and wins over the name."));
    gn->addWidget(m_goboNameEdit, 1);
    sv->addWidget(m_goboNameRow);
    m_goboMatches = new QLabel(single);
    m_goboMatches->setObjectName("goboMatches");
    m_goboMatches->setWordWrap(true);
    m_goboMatches->setTextFormat(Qt::PlainText);
    sv->addWidget(m_goboMatches);
    m_goboNameRow->setVisible(false);
    m_goboMatches->setVisible(false);
    connect(m_goboNameEdit, &QLineEdit::editingFinished, this, &LookEditor::slotGoboNameEdited);
    m_pageSingle = m_stack->addWidget(single);
    connect(m_singleSlider, SIGNAL(valueChanged(int)),
            this, SLOT(slotSingleValueChanged(int)));
    connect(m_singleCombo, SIGNAL(activated(int)),
            this, SLOT(slotSingleCapabilityPicked(int)));

    // Effect page
    QWidget *effectPage = new QWidget(this);
    QVBoxLayout *efv = new QVBoxLayout(effectPage);
    efv->setContentsMargins(6, 6, 6, 6);
    efv->setSpacing(4);

    // Effect picker row (Effects grouped by category, each over a Generator)
    QHBoxLayout *efScriptRow = new QHBoxLayout();
    QLabel *effectLabel = new QLabel(tr("Effect:"), effectPage);
    efScriptRow->addWidget(effectLabel);
    m_effectScriptCombo = new QComboBox(effectPage);
    m_effectScriptCombo->setObjectName(QStringLiteral("effectScriptCombo"));   // EffectDesigner mirrors it
    m_effectScriptCombo->setToolTip(tr("Pick an Effect (or a raw Generator) for this look"));
    /* Cap the popup and force it to scroll. Several styles (macOS among them)
       otherwise draw every item at once, and with categories, generators and
       every preset under each, the list grew taller than the screen -- so the
       ends of it simply could not be reached. "combobox-popup: 0" is the
       documented way to make Qt use a scrolling list view that honours
       maxVisibleItems. */
    m_effectScriptCombo->setMaxVisibleItems(20);
    m_effectScriptCombo->setStyleSheet(QStringLiteral("QComboBox { combobox-popup: 0; }"));
    efScriptRow->addWidget(m_effectScriptCombo, 1);

    /* A flat list is the wrong shape for data that is three levels deep, and no
       amount of scrolling fixes "I know it is a Chase, show me the chases". The
       Browse dialog presents the SAME items as a filterable tree; picking there
       just sets this combo, so the combo stays the single source of truth and
       nothing downstream has to know the dialog exists. */
    QPushButton *browseBtn = new QPushButton(tr("Browse…"), effectPage);
    browseBtn->setToolTip(tr("Pick from a searchable tree of categories, "
                             "generators and presets"));
    connect(browseBtn, &QPushButton::clicked, this, &LookEditor::slotBrowseEffects);
    efScriptRow->addWidget(browseBtn);

    // The scripts behind effects, for the few who write them: one Script ▾ (Q95).
    QToolButton *scriptBtn = new QToolButton(effectPage);
    scriptBtn->setObjectName(QStringLiteral("lookEditorScript"));
    scriptBtn->setText(tr("Script"));
    scriptBtn->setPopupMode(QToolButton::InstantPopup);
    scriptBtn->setToolTip(tr("The .js script behind an effect: a new one from a template, or this one's"));
    QMenu *scriptMenu = new QMenu(scriptBtn);
    scriptMenu->setToolTipsVisible(true);
    m_newScriptButton = scriptMenu->addAction(tr("New Script…"), this, &LookEditor::slotNewEffectScript);
    m_newScriptButton->setToolTip(tr("Create a new effect script from a template and open it in the editor"));
    m_editScriptButton = scriptMenu->addAction(tr("Edit Script…"), this, &LookEditor::slotEditEffectScript);
    m_editScriptButton->setToolTip(tr("Edit this Generator's underlying .js script"));
    /* Writing scripts is at the Advanced level (board Q343): below it, the
       menu is its "More at Advanced…" line, with the switch. */
    scriptMenu->setObjectName(QStringLiteral("lookEditorScriptMenu"));
    ShowLevel::instance()->bind(m_newScriptButton, QStringLiteral("effects.script"));
    ShowLevel::instance()->bind(m_editScriptButton, QStringLiteral("effects.script"));
    ShowLevel::instance()->addMoreLine(scriptMenu);
    scriptBtn->setMenu(scriptMenu);
    efScriptRow->addWidget(scriptBtn);

    efv->addLayout(efScriptRow);

    /* The picker itself: search, a tab per category, each effect with what it
       does and a strip of lights running it ("a better way than a drop down
       ... too long and too disjointed"). It mirrors the combo above, which
       stays the one source of truth but is no longer shown. */
    m_effectScriptCombo->hide();
    browseBtn->hide();
    effectLabel->hide();
    efScriptRow->insertStretch(0, 1);
    /* What the look runs, in one line over its settings, and a way to change
       it. The browser itself lives in a window of its own: side by side it
       took half the room while working WITH an effect ("can we windowshade
       that ... but we still need to be able to access it"). */
    QHBoxLayout *pickedRow = new QHBoxLayout();
    m_effectPickedLabel = new QLabel(effectPage);
    m_effectPickedLabel->setObjectName(QStringLiteral("effectPicked"));
    { QFont bf = m_effectPickedLabel->font(); bf.setBold(true); m_effectPickedLabel->setFont(bf); }
    pickedRow->addWidget(m_effectPickedLabel);
    // What it is and how to program it: on hover, and a window on a click
    // ("we can have a [?] button to mouse over or pop a window").
    m_effectInfoButton = new QToolButton(effectPage);
    m_effectInfoButton->setObjectName(QStringLiteral("effectInfo"));
    m_effectInfoButton->setText(QStringLiteral("?"));
    m_effectInfoButton->setAutoRaise(true);
    connect(m_effectInfoButton, &QToolButton::clicked, this, &LookEditor::showEffectDetails);
    pickedRow->addWidget(m_effectInfoButton);
    pickedRow->addStretch(1);
    m_effectChangeButton = new QPushButton(tr("Change Effect…"), effectPage);
    m_effectChangeButton->setObjectName(QStringLiteral("effectChange"));
    m_effectChangeButton->setToolTip(tr("Open the effect picker: every one you pick plays at "
                                        "once with its own settings; Cancel puts this one back."));
    connect(m_effectChangeButton, &QPushButton::clicked, this, &LookEditor::openEffectPicker);
    pickedRow->addWidget(m_effectChangeButton);
    efv->addLayout(pickedRow);
    m_effectBasedOnLabel = new QLabel(effectPage);
    m_effectBasedOnLabel->setObjectName(QStringLiteral("effectBasedOn"));
    AppUtil::setThemedText(m_effectBasedOnLabel);
    m_effectBasedOnLabel->hide();
    efv->addWidget(m_effectBasedOnLabel);
    connect(this, &LookEditor::paletteValueChanged, this, [this](quint32) { updateBasedOn(); });
    // A param that another one decides (activeWhen) greys or comes back.
    connect(this, &LookEditor::paletteValueChanged, this, [this](quint32) { updateEffectParamActivity(); refreshColourSource(); });
    if (m_doc->paletteOps() != nullptr)
        connect(m_doc->paletteOps(), &PaletteOps::changed, this, [this]() { refreshColourSwatches(); });

    EffectDetailsScroll *detailScroll = new EffectDetailsScroll(effectPage);
    detailScroll->onRowsChanged = [this]() {
        if (m_stack != nullptr && m_stack->currentIndex() == m_pageEffect)
            fitPageWidth();
    };
    detailScroll->setObjectName(QStringLiteral("effectDetails"));
    detailScroll->setWidgetResizable(true);
    detailScroll->setFrameShape(QFrame::NoFrame);
    detailScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);   // it fits the width
    QWidget *details = new QWidget(detailScroll);
    QVBoxLayout *detailCol = new QVBoxLayout(details);
    detailCol->setContentsMargins(6, 0, 6, 0);
    detailCol->setSpacing(4);
    detailScroll->setWidget(details);
    efv->addWidget(detailScroll, 1);

    /* The picker: the browser (search, a tab per category, each effect
       running on a strip of lights), Cancel and Done. */
    /* A non-modal dialog: Esc is Cancel and Enter is Done from anywhere in
       it, without depending on the window being the active one. */
    QDialog *pickerDialog = new QDialog(this, Qt::Tool);
    pickerDialog->setModal(false);
    m_effectPicker = pickerDialog;
    m_effectPicker->setObjectName(QStringLiteral("effectPicker"));
    m_effectPicker->setWindowTitle(tr("Pick an effect"));
    m_effectPicker->setAttribute(Qt::WA_DeleteOnClose, false);
    {
        QVBoxLayout *pv = new QVBoxLayout(m_effectPicker);
        /* The list on the left, what the one picked is on the right -- its
           description, what it works with, notes, every setting ("this
           window can be bigger .. and the description on the right side"). */
        QSplitter *ps = new QSplitter(Qt::Horizontal, m_effectPicker);
        ps->setObjectName(QStringLiteral("effectPickerSplit"));
        ps->setChildrenCollapsible(false);
        m_effectBrowser = new EffectBrowser(m_doc, m_effectScriptCombo, ps);
        m_effectBrowser->setPickWhileBrowsing(true);
        m_effectBrowser->setMinimumWidth(380);
        m_effectPickerInfo = new QTextBrowser(ps);
        m_effectPickerInfo->setObjectName(QStringLiteral("effectPickerInfo"));
        m_effectPickerInfo->setMinimumWidth(240);
        m_effectPickerInfo->setFrameShape(QFrame::NoFrame);
        ps->addWidget(m_effectBrowser);
        ps->addWidget(m_effectPickerInfo);
        ps->setStretchFactor(0, 3);
        ps->setStretchFactor(1, 2);
        pv->addWidget(ps, 1);
        QLabel *hint = new QLabel(tr("Each one you pick plays now, with its own settings. "
                                     "Arrow keys step through them."), m_effectPicker);
        hint->setWordWrap(true);
        AppUtil::setThemedText(hint);
        pv->addWidget(hint);
        QDialogButtonBox *pb = new QDialogButtonBox(m_effectPicker);
        QPushButton *cancel = pb->addButton(QDialogButtonBox::Cancel);
        cancel->setObjectName(QStringLiteral("effectPickerCancel"));
        cancel->setToolTip(tr("Put back the effect the look had"));
        QPushButton *done = pb->addButton(QDialogButtonBox::Ok);
        done->setText(tr("Done"));
        done->setObjectName(QStringLiteral("effectPickerDone"));
        connect(cancel, &QPushButton::clicked, this, [this]() { closeEffectPicker(false); });
        connect(done, &QPushButton::clicked, this, [this]() { closeEffectPicker(true); });
        pv->addWidget(pb);
        // Esc (QDialog::reject) puts the look's effect back.
        connect(pickerDialog, &QDialog::rejected, this, [this]() { closeEffectPicker(false); });
        m_effectPicker->resize(860, 600);
        m_effectPicker->setMinimumSize(660, 420);
        const QByteArray geo = QSettings().value(QStringLiteral("lookeditor/effectPickerWide")).toByteArray();
        if (!geo.isEmpty())
            m_effectPicker->restoreGeometry(geo);
        // Closing the window keeps what is picked, like Done.
        m_effectPicker->installEventFilter(this);
    }
    // From here, the details column.
    QVBoxLayout *efvPage = efv;
    efv = detailCol;
    QWidget *effectPageOuter = effectPage;
    effectPage = details;

    // Short description label (one line, shown below combo)
    m_effectDescLabel = new QLabel(effectPage);
    m_effectDescLabel->setWordWrap(true);
    AppUtil::setThemedText(m_effectDescLabel, QColor(), QStringLiteral("font-style: italic;"));
    m_effectDescLabel->hide();
    // Not in the settings column: what an effect IS shows in the picker and
    // behind the header's "?" (effectInfoHtml()), not over its settings.

    // Notes label (longer paragraph, shown below description)
    m_effectNotesLabel = new QLabel(effectPage);
    m_effectNotesLabel->setWordWrap(true);
    m_effectNotesLabel->setTextFormat(Qt::PlainText);
    m_effectNotesLabel->hide();

    // Fixture-types label (e.g. "Works with: Moving Head, RGB/LED")
    m_effectTypesLabel = new QLabel(effectPage);
    m_effectTypesLabel->setWordWrap(false);
    m_effectTypesLabel->hide();

    // Dynamic area (params + palette/target bindings) — show in full, no scrolling.
    m_effectDynWidget = new EffectSettingsPane(effectPage);
    efv->addWidget(m_effectDynWidget);

    // Keep the script's state across a scene change. Same idea (and the same
    // wording) as "Persist across restarts" on an RGB Matrix — see
    // QLCPalette::persistent().
    m_effectPersistentCb = new QCheckBox(tr("Persist across restarts"), effectPage);
    m_effectPersistentCb->setToolTip(
        tr("Keep this effect running where it left off when the scene using it stops "
           "and another scene with the SAME look starts, instead of restarting it from "
           "its first frame. Use for long, slowly-evolving effects that must survive a "
           "scene change. On a follow spot: the subject stays where the stick left it "
           "when the cue ends, instead of going back."));
    efv->addWidget(m_effectPersistentCb);
    connect(m_effectPersistentCb, &QCheckBox::clicked, this, [this](bool checked) {
        QLCPalette *p = m_doc->palette(m_paletteId);
        if (p == NULL || p->type() != QLCPalette::Effect)
            return;
        p->setPersistent(checked);
        m_doc->setModified();
    });

    // Save the current Generator + settings as a reusable named Effect.
    QHBoxLayout *efSaveRow = new QHBoxLayout();
    efSaveRow->addStretch(1);
    m_importEffectButton = new QPushButton(tr("Import…"), effectPage);
    m_importEffectButton->setToolTip(
        tr("Import a shared Effect file (.qxfx) — installs its script if you don't have it"));
    efSaveRow->addWidget(m_importEffectButton);
    connect(m_importEffectButton, &QPushButton::clicked, this, &LookEditor::slotImportEffect);

    m_exportEffectButton = new QPushButton(tr("Export…"), effectPage);
    m_exportEffectButton->setToolTip(
        tr("Export this Effect to a portable .qxfx file (script + settings) to share"));
    efSaveRow->addWidget(m_exportEffectButton);
    connect(m_exportEffectButton, &QPushButton::clicked, this, &LookEditor::slotExportEffect);

    m_saveAsEffectButton = new QPushButton(tr("Save to My Effects…"), effectPage);
    m_saveAsEffectButton->setObjectName(QStringLiteral("effectSaveAs"));
    m_saveAsEffectButton->setToolTip(
        tr("Keep this effect and its settings in My effects on this computer, for any show"));
    // On a row of its own: the column beside the list is narrow.
    QHBoxLayout *efSaveAsRow = new QHBoxLayout();
    efSaveAsRow->addStretch(1);
    efSaveAsRow->addWidget(m_saveAsEffectButton);
    efv->addLayout(efSaveRow);
    efv->addLayout(efSaveAsRow);
    connect(m_saveAsEffectButton, &QPushButton::clicked, this, &LookEditor::slotSaveAsEffect);

    efv->addStretch(1);
    efv = efvPage;
    effectPage = effectPageOuter;

    m_pageEffect = m_stack->addWidget(effectPage);
    connect(m_effectScriptCombo, SIGNAL(currentIndexChanged(int)),
            this, SLOT(slotEffectScriptChanged(int)));

    // Formation page (Q197): Spread / Grouping / Cross and a preview.
    m_formationEditor = new FormationEditor(m_doc, m_stack);
    /* In a scroll area: settings, the pick list, the strip and the plan are
       taller than a short panel, and squeezed they overdrew each other. */
    QScrollArea *formScroll = new QScrollArea(m_stack);
    formScroll->setObjectName(QStringLiteral("formationScroll"));
    formScroll->setFrameShape(QFrame::NoFrame);
    formScroll->setWidgetResizable(true);
    formScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    formScroll->setWidget(m_formationEditor);
    m_pageFormation = m_stack->addWidget(formScroll);
    connect(m_formationEditor, &FormationEditor::edited, this, [this](quint32 pid) {
        m_shownSignature = valueSignature(m_doc->palette(pid));
        emit paletteChanged(pid);
    });

    setPalette(QLCPalette::invalidId());
}

LookEditor::~LookEditor()
{
    /* Its children outlive this body: a Name field that still has focus loses
       it as they go and says "edited" -- into an editor already gone (a Qt
       assertion; a crash without one). */
    if (m_nameEdit != nullptr)
        m_nameEdit->disconnect(this);
}

void LookEditor::setTrialNote(const QString &text)
{
    m_trialNote->setText(text);
    m_trialNote->setVisible(!text.isEmpty());
}

void LookEditor::setUsedBy(const QString &html)
{
    m_usedBy->setText(html);
    m_usedBy->setVisible(!html.isEmpty());
}

QString LookEditor::usedByText() const
{
    if (m_usedBy->isHidden())
        return QString();
    QTextDocument doc;
    doc.setHtml(m_usedBy->text());
    return doc.toPlainText();
}

QString LookEditor::trialNote() const
{
    return m_trialNote->isHidden() ? QString() : m_trialNote->text();
}

bool LookEditor::editsTogether(int type)
{
    return type != QLCPalette::Undefined && type != QLCPalette::Aim && type != QLCPalette::Effect
           && type != QLCPalette::Formation;
}

void LookEditor::setAlsoEditing(const QList<quint32> &paletteIds)
{
    m_alsoGiven.clear();
    for (quint32 id : paletteIds)
        if (id != m_paletteId && !m_alsoGiven.contains(id))
            m_alsoGiven << id;
    updateAlsoNote();
}

QList<quint32> LookEditor::alsoEditing() const
{
    QList<quint32> out;
    const QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == nullptr || !editsTogether(p->type()))
        return out;
    for (quint32 id : m_alsoGiven)
        if (const QLCPalette *o = m_doc->palette(id))
            if (o->type() == p->type() && id != m_paletteId)
                out << id;
    return out;
}

QString LookEditor::alsoNote() const
{
    return m_alsoNote->isHidden() ? QString() : m_alsoNote->text();
}

/* The word a person reads for a look's type ("Colour"), in the line. */
static QString lookTypeWord(int type)
{
    switch (type)
    {
    case QLCPalette::Dimmer:    return LookEditor::tr("Dimmer");
    case QLCPalette::Color:     return LookEditor::tr("Colour");
    case QLCPalette::Pan:       return LookEditor::tr("Pan");
    case QLCPalette::Tilt:      return LookEditor::tr("Tilt");
    case QLCPalette::PanTilt:   return LookEditor::tr("Position");
    case QLCPalette::Aim:       return LookEditor::tr("Aim");
    case QLCPalette::Shutter:   return LookEditor::tr("Shutter");
    case QLCPalette::Strobe:    return LookEditor::tr("Strobe");
    case QLCPalette::Gobo:      return LookEditor::tr("Gobo");
    case QLCPalette::Zoom:      return LookEditor::tr("Zoom");
    case QLCPalette::Beam:      return LookEditor::tr("Beam");
    case QLCPalette::Effect:    return LookEditor::tr("Effect");
    case QLCPalette::Formation: return LookEditor::tr("Formation");
    default:                    return LookEditor::tr("look");
    }
}

void LookEditor::updateAlsoNote()
{
    const QLCPalette *p = m_doc->palette(m_paletteId);
    QString text;
    if (p != nullptr)
    {
        const int together = int(alsoEditing().size());
        int others = 0;
        for (quint32 id : m_alsoGiven)
            if (m_doc->palette(id) != nullptr)
                ++others;
        others -= together;
        const QString what = lookTypeWord(p->type());
        if (together > 0 && others == 0)
            text = tr("Editing %n %1 looks together: a change here sets each of them, one Undo.", "",
                      together + 1).arg(what);
        else if (together > 0)
            text = tr("Editing %n %1 looks together (one Undo); the other looks selected are not %1 "
                      "and are left as they are.", "", together + 1).arg(what);
        else if (others > 0 && editsTogether(p->type()))
            text = tr("Editing this %1 look only: the other looks selected are not %1.").arg(what);
        else if (others > 0)
            text = tr("Editing this %1 look only: %1 looks are edited one at a time.").arg(what);
    }
    m_alsoNote->setText(text);
    m_alsoNote->setVisible(!text.isEmpty());
}

/*********************************************************************
 * The effect picker
 *********************************************************************/

EffectFit::Targets LookEditor::lookTargets() const
{
    EffectFit::Targets none;                // nothing known: list everything
    if (m_contextScene == nullptr)
        return none;
    QList<quint32> fids = m_contextScene->fixtures();
    foreach (quint32 gid, m_contextScene->fixtureGroups())
        if (FixtureGroup *g = m_doc->fixtureGroup(gid))
            fids << g->fixtureList();
    return EffectFit::targetsOf(m_doc, fids);
}

bool LookEditor::lookHasWledOverDmx() const
{
    if (m_contextScene == nullptr)
        return false;
    QList<quint32> fids = m_contextScene->fixtures();
    foreach (quint32 gid, m_contextScene->fixtureGroups())
        if (FixtureGroup *g = m_doc->fixtureGroup(gid))
            fids << g->fixtureList();
    for (quint32 fid : std::as_const(fids))
    {
        const Fixture *fx = m_doc->fixture(fid);
        if (WledFixture::runsEffects(fx) && !WledFixture::canFreeze(fx))
            return true;
    }
    return false;
}

bool LookEditor::lookHasWledTarget() const
{
    const EffectFit::Targets t = lookTargets();
    return !t.known() || t.anyWled();
}

bool LookEditor::effectPickerOpen() const
{
    return m_effectPicker != nullptr && m_effectPicker->isVisible();
}

void LookEditor::openEffectPicker()
{
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (m_effectPicker == nullptr || p == nullptr || p->type() != QLCPalette::Effect)
        return;
    // What to put back on Cancel: everything a pick changes.
    if (!effectPickerOpen())
    {
        m_pickerSnapshot.paletteId = m_paletteId;
        m_pickerSnapshot.name = p->name();
        m_pickerSnapshot.path = p->path();
        m_pickerSnapshot.script = p->scriptPath();
        m_pickerSnapshot.preset = p->effectPreset();
        m_pickerSnapshot.wled = p->wledEffect();
        m_pickerSnapshot.params = p->effectParamValues();
        m_pickerSnapshot.strings = p->effectStringParams();
        m_pickerSnapshot.bindings = p->effectInputBindings();
    }
    m_effectPicker->setWindowTitle(tr("Pick an effect — %1").arg(p->name()));
    if (!m_effectPicker->isVisible()
        && QSettings().value(QStringLiteral("lookeditor/effectPickerWide")).toByteArray().isEmpty())
    {
        // First time: beside the look editor, to its left where there's room.
        const QRect me(mapToGlobal(QPoint(0, 0)), size());
        QPoint at(me.left() - m_effectPicker->width() - 12, me.top() - 200);
        if (at.x() < 0)
            at.setX(me.left() + 20);
        m_effectPicker->move(at.x(), qMax(0, at.y()));
    }
    // Only the effects that fit the look's fixtures (WLED's where there's a device).
    m_effectBrowser->setTargets(lookTargets());
    m_effectPicker->show();
    m_effectPicker->raise();
    m_effectPicker->activateWindow();
    m_effectBrowser->search()->setFocus();
    /* Wide enough for every tab, whole ("so we can see the tab names at
       least"), whatever the font: a wider one (Linux's, a large system font)
       overflowed the 860 px it opens at. Once laid out, grow the window by
       what the tabs lack, and give it to the browser's side. */
    QTimer::singleShot(0, this, [this]() {
        if (m_effectPicker == nullptr || !m_effectPicker->isVisible())
            return;
        QTabBar *tabs = m_effectBrowser->tabs();
        const int lack = tabs->sizeHint().width() - tabs->width();
        if (lack <= 0)
            return;
        m_effectPicker->resize(m_effectPicker->width() + lack + 8, m_effectPicker->height());
        if (QSplitter *ps = m_effectPicker->findChild<QSplitter *>())
        {
            QList<int> sz = ps->sizes();
            if (sz.size() == 2)
            {
                sz[0] += lack + 8;
                ps->setSizes(sz);
            }
        }
    });
}

void LookEditor::closeEffectPicker(bool keep)
{
    if (m_effectPicker == nullptr)
        return;
    QSettings().setValue(QStringLiteral("lookeditor/effectPickerWide"), m_effectPicker->saveGeometry());
    m_effectPicker->removeEventFilter(this);       // hiding is not the user closing it
    m_effectPicker->hide();
    m_effectPicker->installEventFilter(this);

    QLCPalette *p = m_doc->palette(m_pickerSnapshot.paletteId);
    if (!keep && p != nullptr && p->type() == QLCPalette::Effect
        && (p->scriptPath() != m_pickerSnapshot.script || p->effectPreset() != m_pickerSnapshot.preset
            || p->wledEffect() != m_pickerSnapshot.wled || p->effectParamValues() != m_pickerSnapshot.params))
    {
        p->setName(m_pickerSnapshot.name);
        p->setPath(m_pickerSnapshot.path);
        p->setScriptPath(m_pickerSnapshot.script);
        p->setEffectPreset(m_pickerSnapshot.preset);
        p->setWledEffect(m_pickerSnapshot.wled);
        p->setEffectParamValues(m_pickerSnapshot.params);   // clears the strings too
        for (auto it = m_pickerSnapshot.strings.constBegin(); it != m_pickerSnapshot.strings.constEnd(); ++it)
            p->setEffectStringParam(it.key(), it.value());
        p->setEffectInputBindings(m_pickerSnapshot.bindings);
        m_doc->setModified();
        emit paletteChanged(p->id());
        emit paletteRenamed(p->id());
        if (p->id() == m_paletteId)
            setPalette(m_paletteId);                // the editor shows it again
    }
    m_pickerSnapshot = EffectSnapshot();
}

void LookEditor::showEffectDetails()
{
    if (m_effectDetailsHtml.isEmpty())
        return;
    if (m_effectDetails == nullptr)
    {
        m_effectDetails = new QDialog(this, Qt::Tool);
        m_effectDetails->setObjectName(QStringLiteral("effectDetailsWindow"));
        m_effectDetails->setModal(false);
        m_effectDetails->resize(480, 520);
        QVBoxLayout *v = new QVBoxLayout(m_effectDetails);
        QTextBrowser *text = new QTextBrowser(m_effectDetails);
        text->setObjectName(QStringLiteral("effectDetailsText"));
        text->setOpenExternalLinks(true);
        v->addWidget(text);
        QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Close, m_effectDetails);
        connect(bb, &QDialogButtonBox::rejected, m_effectDetails, &QDialog::hide);
        v->addWidget(bb);
    }
    m_effectDetails->setWindowTitle(tr("About %1").arg(m_effectScriptCombo->currentText().trimmed()));
    m_effectDetails->findChild<QTextBrowser *>(QStringLiteral("effectDetailsText"))->setHtml(m_effectDetailsHtml);
    m_effectDetails->show();
    m_effectDetails->raise();
}

void LookEditor::colourFlow()
{
    // Beside the picker when both fit, else under it.
    QWidget *extras = m_redSlider->parentWidget()->parentWidget();
    const int need = m_colorDialog->minimumSizeHint().width()
                     + extras->minimumSizeHint().width() + m_colourFlow->spacing();
    const QBoxLayout::Direction d = m_colourScroll->viewport()->width() >= need
        ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
    if (m_colourFlow->direction() != d)
        m_colourFlow->setDirection(d);
}

bool LookEditor::eventFilter(QObject *obj, QEvent *ev)
{
    if (m_colourScroll != NULL && obj == m_colourScroll->viewport() && ev->type() == QEvent::Resize)
        colourFlow();
    // Esc in the embedded colour picker: not its reject(); on up, ignored,
    // to whoever backs out (the Workbench, the Show Tree).
    if (obj == m_colorDialog && ev->type() == QEvent::KeyPress
        && static_cast<QKeyEvent *>(ev)->key() == Qt::Key_Escape)
    {
        ev->ignore();
        return true;
    }
    // The picker's own close button: keep what is picked, as Done does.
    if (obj == m_effectPicker && ev->type() == QEvent::Close)
    {
        closeEffectPicker(true);
        return false;
    }
    return QWidget::eventFilter(obj, ev);
}

void LookEditor::setBackText(const QString &text)
{
    m_backButton->setText(text);
    m_backButton->setToolTip(text.isEmpty() ? QString() : tr("Back to what was showing before (Esc)"));
    m_backButton->setVisible(!text.isEmpty());
}

QString LookEditor::backText() const
{
    return m_backButton->isHidden() ? QString() : m_backButton->text();
}

void LookEditor::updateEffectHeader()
{
    if (m_effectPickedLabel == nullptr)
        return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    const bool none = p == nullptr || p->type() != QLCPalette::Effect
                      || (p->scriptPath().isEmpty() && p->wledEffect().isEmpty());
    m_effectPickedLabel->setText(none ? tr("No effect yet")
                                      : m_effectScriptCombo->currentText().trimmed());
    m_effectChangeButton->setText(none ? tr("Pick an Effect…") : tr("Change Effect…"));
    updateBasedOn();
    if (none)
    {
        m_effectInfoButton->setVisible(false);
        m_effectDetailsHtml.clear();
        if (m_effectPickerInfo != nullptr)
            m_effectPickerInfo->clear();
    }
}

void LookEditor::updateBasedOn()
{
    if (m_effectBasedOnLabel == nullptr)
        return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    const QString base = EffectOrigin::baseName(m_doc, p);
    const QStringList diffs = base.isEmpty() ? QStringList() : EffectOrigin::differences(m_doc, p);
    /* Said only when it is something of its own: a changed copy, or one
       with a name of its own. A plain pick of Fire is just Fire. */
    const bool show = !base.isEmpty() && (!diffs.isEmpty() || p->name().compare(base, Qt::CaseInsensitive) != 0);
    m_effectBasedOnLabel->setText(show ? EffectOrigin::basedOnLine(base, diffs.size()) : QString());
    m_effectBasedOnLabel->setToolTip(show ? EffectOrigin::differencesTip(base, diffs) : QString());
    m_effectBasedOnLabel->setVisible(show);
}

/* The Aim at: picker, from the Studio's targets. Rebuilt only when the list
   (or a name) differs, so a drag in the Studio does not touch the combo. */
bool LookEditor::fillAimTargets(quint32 selected)
{
    QStringList names;
    QList<quint32> ids;
    names << tr("(none)");
    ids << StageTarget::invalidId();
    if (m_doc->monitorProperties())
    {
        for (StageTarget *t : PerformerFill::pickable(m_doc, selected))
        {
            names << (t->isLine() ? tr("Line: %1").arg(t->name()) : t->name());
            ids << t->id();
        }
    }
    bool same = m_aimTargetCombo->count() == names.count();
    for (int i = 0; same && i < names.count(); ++i)
        same = m_aimTargetCombo->itemText(i) == names.at(i) && m_aimTargetCombo->itemData(i).toUInt() == ids.at(i);
    if (!same)
    {
        QSignalBlocker block(m_aimTargetCombo);
        m_aimTargetCombo->clear();
        for (int i = 0; i < names.count(); ++i)
            m_aimTargetCombo->addItem(names.at(i), QVariant(ids.at(i)));
    }
    // Pre-select the palette's linked target
    const int sel = qMax(0, m_aimTargetCombo->findData(QVariant(selected)));
    if (m_aimTargetCombo->currentIndex() != sel)
    {
        QSignalBlocker block(m_aimTargetCombo);
        m_aimTargetCombo->setCurrentIndex(sel);
    }
    return !same;
}

void LookEditor::setPalette(quint32 paletteId)
{
    // Another look: the picker was for the one before -- it keeps its pick.
    if (effectPickerOpen() && paletteId != m_pickerSnapshot.paletteId)
        closeEffectPicker(true);
    // Another look edits alone, until its host says what else is selected.
    const bool another = paletteId != m_paletteId;
    m_paletteId = paletteId;
    if (another)
    {
        m_alsoGiven.clear();
        updateAlsoNote();
    }
    QLCPalette *p = m_doc->palette(paletteId);
    if (p == NULL)
    {
        m_nameEdit->clear();
        m_nameEdit->setEnabled(false);
        m_title->setText(tr("Select a look to edit it"));
        m_stack->setCurrentIndex(m_pageEmpty);
        if (m_fadeRow) m_fadeRow->hide();
        setMaximumHeight(340);
        emit lookFocusChanged(QLCPalette::invalidId());
        return;
    }

    m_loading = true;

    // Populate the name editor
    m_nameEdit->blockSignals(true);
    m_nameEdit->setText(p->name());
    m_nameEdit->setEnabled(true);
    m_nameEdit->blockSignals(false);

    // Show folder path + usage count as a small info line
    QString folder = p->path();
    if (folder.startsWith(QStringLiteral("Palettes/")))
        folder = folder.mid(9);
    else if (folder == QStringLiteral("Palettes"))
        folder.clear();
    if (folder.endsWith('/'))
        folder.chop(1);

    // Same "where is it used" as the delete question (ProgrammerController).
    QSet<quint32> usingScenes;
    if (ProgrammerController *pc = m_doc->programmer())
        for (const ProgrammerController::Usage &u : pc->paletteUsage(paletteId))
            if (u.kind == ProgrammerController::Usage::SceneLook)
                usingScenes.insert(u.ownerId);
    const int uses = usingScenes.size();
    QString info = folder.isEmpty() ? QString() : folder + "  •  ";
    info += tr("used by %n scene(s)", "", uses);
    m_title->setText(info);

    switch (p->type())
    {
    case QLCPalette::Formation:
    {
        m_formationEditor->setPalette(paletteId);
        m_stack->setCurrentIndex(m_pageFormation);
        setMaximumHeight(QWIDGETSIZE_MAX);
        updateGeometry();
        break;
    }
    case QLCPalette::Color:
    {
        const QColor rgb = p->rgbValue();
        m_colorDialog->setCurrentColor(rgb);
        m_redSlider->blockSignals(true); m_greenSlider->blockSignals(true); m_blueSlider->blockSignals(true);
        m_redSlider->setValue(rgb.red());
        m_greenSlider->setValue(rgb.green());
        m_blueSlider->setValue(rgb.blue());
        m_redSlider->blockSignals(false); m_greenSlider->blockSignals(false); m_blueSlider->blockSignals(false);

        // Extra emitters: load stored wauv, or default White to the additive
        // auto value (min of R,G,B) and Amber/UV to 0.
        const QColor wauv = p->wauvValue();
        const int autoW = qMin(rgb.red(), qMin(rgb.green(), rgb.blue()));
        m_whiteSlider->blockSignals(true); m_amberSlider->blockSignals(true); m_uvSlider->blockSignals(true);
        m_whiteSlider->setValue(wauv.isValid() ? wauv.red()   : autoW);
        m_amberSlider->setValue(wauv.isValid() ? wauv.green() : 0);
        m_uvSlider->setValue   (wauv.isValid() ? wauv.blue()  : 0);
        m_whiteSlider->blockSignals(false); m_amberSlider->blockSignals(false); m_uvSlider->blockSignals(false);
        updateColorWarning();

        // White is near-universal on LED fixtures and is the common request,
        // so always offer it; gate the rarer Amber/UV on actual presence (but
        // still show them if we can't determine the targets).
        const bool unknown = (m_contextScene == NULL);
        m_whiteRow->setVisible(true);
        m_amberRow->setVisible(unknown || targetsHaveColour(QLCChannel::Amber));
        m_uvRow->setVisible(unknown || targetsHaveColour(QLCChannel::UV));
        fillColourMacros(p);
        showColourSource(p);

        m_stack->setCurrentIndex(m_pageColor);
        setMaximumHeight(QWIDGETSIZE_MAX);
        colourFlow();
        break;
    }
    case QLCPalette::Dimmer:
    {
        const QLCChannel *ich = representativeChannel(QLCChannel::Intensity);
        QList<CapabilityBar::Region> regions;
        if (ich != NULL)
        {
            foreach (QLCCapability *cap, ich->capabilities())
                regions.append({ int(cap->min()), int(cap->max()), cap->name() });
        }
        m_dimmerBar->setRegions(regions);
        m_dimmerBar->setValue(p->intValue1());
        showDimmerLevel(p->intValue1());
        m_dimmerCap->setText(capabilityNameAt(ich, p->intValue1()));
        m_stack->setCurrentIndex(m_pageDimmer);
        setMaximumHeight(340);
        break;
    }
    case QLCPalette::PanTilt:
    {
        const qreal x = qreal(p->intValue1()) / PAN_DEG * XY_MAX;
        const qreal y = qreal(p->intValue2()) / TILT_DEG * XY_MAX;
        m_xyPad->setPosition(QPointF(x, y));
        m_xyPad->setEnabled(true);
        m_xyPad->update();
        m_stack->setCurrentIndex(m_pagePanTilt);
        setMaximumHeight(340);
        updatePanTiltPlan();
        break;
    }
    case QLCPalette::Aim:
    {
        fillAimTargets(p->stageTargetId());
        syncLineControls();
        syncAreaControls();
        {
            QSignalBlocker block(m_aimDimBlocked);
            m_aimDimBlocked->setChecked(p->dimWhenBlocked());
        }
        m_stack->setCurrentIndex(m_pageAim);
        setMaximumHeight(340);
        break;
    }
    case QLCPalette::Beam:
    {
        QVariantList bv = p->values();
        m_beamFocusSlider->setValue(bv.count() > 0 ? bv.at(0).toInt() : 0);
        m_beamFrostSlider->setValue(bv.count() > 1 ? bv.at(1).toInt() : 0);
        m_beamIrisSlider ->setValue(bv.count() > 2 ? bv.at(2).toInt() : 0);
        m_beamFocusValue->setText(QString::number(m_beamFocusSlider->value()));
        m_beamFrostValue->setText(QString::number(m_beamFrostSlider->value()));
        m_beamIrisValue ->setText(QString::number(m_beamIrisSlider->value()));
        m_stack->setCurrentIndex(m_pageBeam);
        setMaximumHeight(340);
        break;
    }
    case QLCPalette::Effect:
    {
        // Populate the picker with PRESETS + raw scripts, grouped by category.
        m_effectScriptCombo->blockSignals(true);
        populateEffectPicker(p);
        m_effectScriptCombo->blockSignals(false);

        rebuildEffectDynWidget();
        m_stack->setCurrentIndex(m_pageEffect);
        setMaximumHeight(QWIDGETSIZE_MAX);
        updateGeometry();
        break;
    }
    case QLCPalette::Strobe:
    {
        int pct = qRound(p->value().toFloat() * 100.0f);
        m_strobeSlider->blockSignals(true);
        m_strobeSlider->setValue(pct);
        m_strobeSlider->blockSignals(false);
        m_strobeValue->setText(QString("%1%").arg(pct));
        m_stack->setCurrentIndex(m_pageStrobe);
        setMaximumHeight(340);
        break;
    }
    default: // Gobo / Shutter / Pan / Tilt / Zoom
    {
        m_singleSlider->setValue(p->intValue1());
        m_singleValue->setText(QString::number(p->intValue1()));

        // Named capabilities for gobo/shutter, from the look's fixtures or,
        // with none that can, from any fixture type in the workspace.
        int chGroup = -1;
        if (p->type() == QLCPalette::Gobo)         chGroup = QLCChannel::Gobo;
        else if (p->type() == QLCPalette::Shutter) chGroup = QLCChannel::Shutter;

        m_singleSources = (chGroup >= 0) ? singleChannelSources(chGroup)
                                         : QList<ChannelSource>();
        m_singleSourceCombo->clear();
        int source = 0;
        for (int i = 0; i < m_singleSources.size(); i++)
        {
            m_singleSourceCombo->addItem(m_singleSources.at(i).label);
            if (m_singleSources.at(i).key == m_singleSourceKey)
                source = i;
        }
        m_singleSourceCombo->setCurrentIndex(source);
        const bool choose = m_singleSources.size() > 1;
        m_singleSourceLabel->setVisible(choose);
        m_singleSourceCombo->setVisible(choose);
        m_singleChannel = m_singleSources.isEmpty() ? NULL
                                                    : m_singleSources.at(source).channel;
        // A gobo by name shows the browsed type's own slot for it.
        int shown = p->intValue1();
        if (p->isGoboByName() && goboValueForSource(p) >= 0)
            shown = goboValueForSource(p);
        // A Shutter look with no value (or 0) opens: show the browsed
        // type's Open, not whatever sits at 0 there (often "Closed").
        if (p->type() == QLCPalette::Shutter && p->intValue1() <= 0 && m_singleChannel != NULL)
            shown = QLCPalette::shutterOpenValue(m_singleChannel, 0);
        if (shown != p->intValue1())
        {
            m_singleSlider->setValue(shown);
            m_singleValue->setText(QString::number(shown));
        }
        fillSingleCapabilities(shown);
        updateSinglePreview(shown);
        const bool gobo = p->type() == QLCPalette::Gobo;
        m_goboNameRow->setVisible(gobo);
        m_goboMatches->setVisible(gobo);
        if (gobo)
        {
            m_goboNameEdit->setText(p->goboName());
            updateGoboMatches();
        }
        m_stack->setCurrentIndex(m_pageSingle);
        setMaximumHeight(340);
        break;
    }
    }

    /* This look's own fades, with a context scene -- by the same rule as
       the canvas (LookFades): an effect has only its release (out), a
       colour feeding an effect has none, anything else both. */
    const bool fadeIn = LookFades::hasFadeIn(m_doc, m_contextScene, m_paletteId);
    const bool fadeOut = LookFades::hasFadeOut(m_doc, m_contextScene, m_paletteId);
    if (m_contextScene != NULL && (fadeIn || fadeOut))
    {
        m_fadeInLabel->setVisible(fadeIn);
        m_fadeInSpin->setVisible(fadeIn);
        m_fadeOutLabel->setVisible(fadeOut);
        m_fadeOutSpin->setVisible(fadeOut);
        m_fadeOutLabel->setText(fadeIn ? tr("out") : tr("Release"));
        m_fadeOutSpin->setSpecialValueText(LookFades::defaultLabel(m_doc, m_paletteId));
        m_fadeInSpin->setMs(m_contextScene->paletteFadeIn(m_paletteId));
        m_fadeOutSpin->setMs(m_contextScene->paletteFadeOut(m_paletteId));
        m_fadeRow->show();
    }
    else
    {
        m_fadeRow->hide();
    }
    showFadeMore();

    // Warn if this look's type can't be realised on any target fixture.
    m_warning->hide();
    if (m_contextScene != NULL)
    {
        if (p->type() == QLCPalette::Gobo
            && targetsHaveChannelGroup(QLCChannel::Gobo) == false)
        {
            m_warning->setText(tr("⚠ No target fixture has a gobo channel."));
            m_warning->show();
        }
        else if (p->type() == QLCPalette::Shutter
                 && targetsHaveChannelGroup(QLCChannel::Shutter) == false)
        {
            m_warning->setText(tr("⚠ No target fixture has a shutter channel."));
            m_warning->show();
        }
        else if (p->type() == QLCPalette::Strobe
                 && targetsHaveChannelGroup(QLCChannel::Shutter) == false)
        {
            m_warning->setText(tr("⚠ No target fixture has a strobe-capable shutter channel."));
            m_warning->show();
        }
        // A position on lights that can't move: said, not a look that
        // silently does nothing (an Aim on a group of pars).
        else if ((p->type() == QLCPalette::Pan || p->type() == QLCPalette::Tilt
                  || p->type() == QLCPalette::PanTilt || p->type() == QLCPalette::Aim)
                 && hasTargets()
                 && !targetsHaveChannelGroup(QLCChannel::Pan) && !targetsHaveChannelGroup(QLCChannel::Tilt))
        {
            m_warning->setText(tr("⚠ No target fixture can pan or tilt: this look moves nothing here."));
            m_warning->show();
        }
        else if (p->type() == QLCPalette::Zoom && hasTargets()
                 && targetsHaveChannelGroup(QLCChannel::Beam) == false)
        {
            m_warning->setText(tr("⚠ No target fixture has a zoom (beam) channel."));
            m_warning->show();
        }
    }

    m_loading = false;
    m_shownSignature = valueSignature(p);
    emit lookFocusChanged(paletteId);

    /* A new effect look, nothing picked yet: picking is the first thing to
       do, so the picker opens itself (queued: after the editor is shown) --
       or, the editor hidden, as it is shown (showEvent()). */
    if (isVisible())
        openPickerForNewEffect();
}

void LookEditor::openPickerForNewEffect()
{
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == nullptr || p->type() != QLCPalette::Effect || !p->scriptPath().isEmpty()
        || !p->wledEffect().isEmpty())
        return;
    QPointer<LookEditor> me(this);
    const quint32 id = m_paletteId;
    QTimer::singleShot(0, this, [me, id]() {
        if (me && me->isVisible() && me->paletteId() == id && !me->effectPickerOpen())
        {
            QLCPalette *pal = me->m_doc->palette(id);
            if (pal != nullptr && pal->scriptPath().isEmpty() && pal->wledEffect().isEmpty())
                me->openEffectPicker();
        }
    });
}

void LookEditor::showEvent(QShowEvent *ev)
{
    QWidget::showEvent(ev);
    if (!ev->spontaneous())
        openPickerForNewEffect();
}

QColor LookEditor::settingsTint(const QPalette &pal, bool alternate)
{
    const QColor base = pal.color(QPalette::Window);
    const QColor toward = pal.color(QPalette::Highlight);
    const int pc = alternate ? 12 : 6;
    return QColor((base.red() * (100 - pc) + toward.red() * pc) / 100,
                  (base.green() * (100 - pc) + toward.green() * pc) / 100,
                  (base.blue() * (100 - pc) + toward.blue() * pc) / 100);
}

QColor LookEditor::effectSettingsTint() const
{
    return settingsTint(m_effectDynWidget->palette(), m_effectDynWidget->property("tintAlt").toBool());
}

/* The Colour looks under the effect (until the next effect): its own
   colours, front first (QLCPalette::isEffectScoped(), the rule the scene
   paints by). */
QList<quint32> LookEditor::effectColourLooks() const
{
    QList<quint32> out;
    if (m_contextScene == nullptr)
        return out;
    bool under = false;
    for (quint32 pid : m_contextScene->palettes())
    {
        const QLCPalette *p = m_doc->palette(pid);
        if (p == nullptr)
            continue;
        if (p->type() == QLCPalette::Effect)
            under = (pid == m_paletteId);
        else if (under && p->type() == QLCPalette::Color)
            out << pid;
    }
    return out;
}

bool LookEditor::pickEffectColour(int slot, const QColor &colour)
{
    if (m_contextScene == nullptr || slot < 0 || slot > 1 || m_doc->paletteOps() == nullptr
        || !m_contextScene->palettes().contains(m_paletteId))
        return false;
    if (m_colourSetter)
    {
        const QList<quint32> had = effectColourLooks();
        if (slot > had.size())
            return false;
        QColor pick = colour;
        if (!pick.isValid())
        {
            const QColor initial = slot < had.size() && m_doc->palette(had.at(slot)) != nullptr
                                   ? m_doc->palette(had.at(slot))->colorValue() : QColor(Qt::white);
            const QString title = slot == 0 ? tr("Front colour") : tr("Behind colour");
            pick = m_colourAsker ? m_colourAsker(initial, title)
                                 : QColorDialog::getColor(initial, this, title, QColorDialog::DontUseNativeDialog);
        }
        if (!pick.isValid() || !m_colourSetter(slot, pick))
            return false;
        refreshColourSwatches();
        switchToFrontAndBehind();
        return true;
    }
    const QList<quint32> have = effectColourLooks();
    if (slot > have.size())
        return false;                       // behind needs a front first
    QColor c = colour;
    if (!c.isValid())
    {
        const QColor initial = slot < have.size() && m_doc->palette(have.at(slot)) != nullptr
                               ? m_doc->palette(have.at(slot))->colorValue() : QColor(Qt::white);
        const QString title = slot == 0 ? tr("Front colour") : tr("Behind colour");
        if (m_colourAsker)
            c = m_colourAsker(initial, title);
        else
            c = QColorDialog::getColor(initial, this, title, QColorDialog::DontUseNativeDialog);
    }
    if (!c.isValid())
        return false;
    PaletteOps *ops = m_doc->paletteOps();
    const QString what = slot == 0 ? tr("front") : tr("behind");
    const quint32 sid = m_contextScene->id();
    const QVariantList value = { QLCPalette::colorToString(c, QColor(Qt::black)) };
    bool ok = false;
    if (slot < have.size())
    {
        ok = ops->valueStep(tr("set the %1 colour of the effect").arg(what), have.at(slot),
                            [&]() {
            if (QLCPalette *p = m_doc->palette(have.at(slot)))
                p->setValues(value);
        });
    }
    else
    {
        // Under the effect: after its last colour, or right after it.
        ok = ops->sceneStepMaking(tr("add the %1 colour under the effect").arg(what), { sid },
                                  [&](QList<quint32> &made) {
            QLCPalette *np = new QLCPalette(QLCPalette::Color);
            np->setValues(value);
            np->setName(PaletteNaming::colourName(c));
            np->setPath(QString());
            if (!m_doc->addPalette(np))
            {
                delete np;
                return false;
            }
            made << np->id();
            QList<quint32> order = m_contextScene->palettes();
            m_contextScene->addPalette(np->id());       // appends
            order.removeAll(np->id());
            // After the effect's last colour, else after the effect itself
            // (before the next look under it, not after it: it is its own).
            const quint32 anchor = have.isEmpty() ? m_paletteId : have.last();
            order.insert(order.indexOf(anchor) + 1, np->id());
            m_contextScene->reorderPalettes(order);
            return true;
        });
    }
    if (!ok)
        return false;
    m_doc->notifyFunctionChanged(sid);
    refreshColourSwatches();
    switchToFrontAndBehind();
    return true;
}

void LookEditor::switchToFrontAndBehind()
{
    // A colour picked while Colours is Fire would not show: it is put on
    // Front and Behind, as if chosen in the list (its own undo step).
    if (m_effectDynWidget == nullptr)
        return;
    // The script's own value names (not translated), as the swatches' row
    // is found when the form is built. One combo; its change may rebuild
    // the form, so nothing is touched after it.
    const QList<QComboBox *> combos = m_effectDynWidget->findChildren<QComboBox *>();
    for (QComboBox *cb : combos)
        if (cb->count() == 2 && cb->itemText(1) == QLatin1String("Front and Behind"))
        {
            if (cb->currentIndex() == 0)
                cb->setCurrentIndex(1);
            return;
        }
}

QString LookEditor::colourSourceText() const
{
    const QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == nullptr || p->type() != QLCPalette::Effect || m_contextScene == nullptr
        || !QLCPalette::effectUsesLookColours(p))
        return QString();
    const QMap<QString, double> v = p->effectParamValues();
    const bool frontBehind = m_colourField != nullptr;
    // A Throw's are the ball's, wherever they stand in the look.
    if (QLCPalette::effectOwnsLook(p))
    {
        // Those under it, else those over every effect (EffectInstance::ballLook()).
        QStringList under, names;
        for (quint32 pid : effectColourLooks())
            under << m_doc->palette(pid)->name();
        for (quint32 pid : m_contextScene->palettes())
        {
            const QLCPalette *c = m_doc->palette(pid);
            if (c != nullptr && c->type() == QLCPalette::Effect)
                break;
            if (c != nullptr && c->type() == QLCPalette::Color)
                names << c->name();
        }
        if (!under.isEmpty())
            names = under;
        if (names.isEmpty())
            return tr("Colours: a fire's own (no Colour look here). The first Colour look you add is the light, "
                      "the second its landing.");
        if (names.count() == 1)
            return tr("Colours: %1 is the light and its landing. A second Colour look is the landing's own.")
                   .arg(names.at(0));
        return tr("Colours: %1 is the light, %2 its landing.").arg(names.at(0), names.at(1));
    }
    // Fire Spread's Fire mode ignores every colour look: Firelight's own.
    if (frontBehind && v.value(QStringLiteral("colours"), 0.0) < 0.5)
        return tr("Colours: its own (Firelight's fire colours). Colour looks are not used.");
    const QList<quint32> pals = m_contextScene->palettes();
    const int own = effectColourLooks().size();
    if (own > 0)
        return own == 1 ? tr("Colours: the 1 Colour look under this effect.")
                        : tr("Colours: the %1 Colour looks under this effect.").arg(own);
    int base = 0;
    for (quint32 pid : pals)
    {
        const QLCPalette *c = m_doc->palette(pid);
        if (c != nullptr && c->type() == QLCPalette::Color && !QLCPalette::isEffectScoped(m_doc, pals, pid))
            ++base;
    }
    if (base > 0)
        return base == 1 ? tr("Colours: the look's own 1 colour (no Colour look under this effect).")
                         : tr("Colours: the look's own %1 colours (no Colour look under this effect).").arg(base);
    return frontBehind ? tr("Colours: none set (no Colour look under this effect or in the look), so plain Fire.")
                       : tr("Colours: its own (no Colour look under this effect or in the look).");
}

void LookEditor::refreshColourSource()
{
    if (m_colourSource.isNull())
        return;
    const QString t = colourSourceText();
    m_colourSource->setText(t);
    m_colourSource->setVisible(!t.isEmpty());
}

void LookEditor::refreshColourSwatches()
{
    refreshColourSource();
    if (m_colourField.isNull())
        return;
    const QList<quint32> have = effectColourLooks();
    static const char *names[2] = { "Front", "Behind" };
    for (int i = 0; i < 2; ++i)
    {
        QPushButton *b = m_colourSwatch[i];
        if (b == nullptr)
            continue;
        const QLCPalette *p = i < have.size() ? m_doc->palette(have.at(i)) : nullptr;
        const QColor c = p != nullptr ? p->colorValue() : QColor();
        QString where = tr("It is the %1 Colour look under this effect in the look's list.")
                        .arg(i == 0 ? tr("first") : tr("second"));
        if (p != nullptr && m_doc->paletteOps() != nullptr)
        {
            // Changing it changes every place that plays it: said before it is.
            QList<PaletteOps::Use> others;
            for (const PaletteOps::Use &u : m_doc->paletteOps()->usage(p->id()))
                if (!(u.kind == PaletteOps::Use::Scene && m_contextScene != nullptr
                      && u.owner == m_contextScene->id()))
                    others << u;
            if (!others.isEmpty())
                where += QLatin1Char(' ') + tr("Also used in %1: changing it changes those too.")
                                                .arg(PaletteOps::usageSummary(others));
        }
        b->setEnabled(i <= have.size() && m_contextScene != nullptr);
        if (c.isValid())
        {
            QPixmap pm(18, 18);
            pm.fill(c);
            b->setIcon(QIcon(pm));
            b->setText(tr(names[i]));
            b->setToolTip(tr("%1 colour: %2. Click to change it.").arg(tr(names[i]), c.name()) + QLatin1Char(' ') + where);
        }
        else
        {
            b->setIcon(QIcon());
            b->setText(QStringLiteral("+ ") + tr(names[i]));
            b->setToolTip(i == 1 && have.isEmpty()
                              ? tr("Pick the Front colour first: the Behind colour is the second Colour look under the effect.")
                              : tr("Click to pick the %1 colour. %2").arg(tr(names[i]).toLower(), where));
        }
        b->setProperty("colour", c.isValid() ? c.name() : QString());
    }
}

void LookEditor::setContextScene(Scene *scene)
{
    m_contextScene = scene;
    refreshColourSwatches();
    // Re-evaluate the applicability warning for the current look.
    if (m_paletteId != QLCPalette::invalidId())
        setPalette(m_paletteId);
}

bool LookEditor::hasTargets() const
{
    return m_contextScene != NULL
           && (!m_contextScene->fixtures().isEmpty() || !m_contextScene->fixtureGroups().isEmpty());
}

bool LookEditor::targetsHaveChannelGroup(int group) const
{
    if (m_contextScene == NULL)
        return true; // unknown context -> don't warn

    QSet<quint32> fixtures;
    foreach (quint32 fid, m_contextScene->fixtures())
        fixtures.insert(fid);
    foreach (quint32 gid, m_contextScene->fixtureGroups())
    {
        FixtureGroup *g = m_doc->fixtureGroup(gid);
        if (g != NULL)
        {
            foreach (quint32 fid, g->fixtureList())
                fixtures.insert(fid);
        }
    }

    foreach (quint32 fid, fixtures)
    {
        Fixture *f = m_doc->fixture(fid);
        if (f == NULL)
            continue;
        for (quint32 i = 0; i < f->channels(); i++)
        {
            const QLCChannel *ch = f->channel(i);
            if (ch != NULL && int(ch->group()) == group)
                return true;
        }
    }
    return false;
}

void LookEditor::maybeAutoName(QLCPalette *p)
{
    if (!p) return;
    // Only overwrite factory-default name ("New Color", "New Dimmer 2"...)
    if (!PaletteNaming::isFactoryName(p->name(), QLCPalette::typeToString(p->type())))
        return;

    /* Its siblings -- the same type in the same folder -- may share a way of
       naming ("Act2 Red", "Act2 Blue"): a new one is named their way. */
    auto siblings = [this, p]() {
        QStringList names;
        const QString folder = PaletteOps::folderOf(p);
        for (const QLCPalette *o : m_doc->palettes())
            if (o != p && o->type() == p->type() && PaletteOps::folderOf(o) == folder)
                names << o->name();
        return names;
    };

    QString autoName;
    switch (p->type())
    {
    case QLCPalette::Color:
    {
        QString gel;
        if (!p->colourSource().isEmpty()
            && ColourMatch::parseSource(p->colourSource(), nullptr, &gel).isValid())
        {
            autoName = gel;                     // "L201 Full C.T. Blue", "3200 K"
            break;
        }
        if (!p->colourMacro().isEmpty())
        {
            autoName = p->colourMacro();        // the ring's slot it plays
            break;
        }
        const QString colour = PaletteNaming::colourName(p->rgbValue(), p->wauvValue());
        autoName = PaletteNaming::withConvention(colour, siblings(), true);
        if (autoName.isEmpty())
            autoName = colour;
        break;
    }
    case QLCPalette::Dimmer:
    {
        const int v = p->intValue1();
        autoName = PaletteNaming::dimmerName(v);
        if (v > 0 && v < 255)
        {
            const QString pct = QStringLiteral("%1%").arg(qBound(1, qRound(v * 100.0 / 255.0), 99));
            const QString conv = PaletteNaming::withConvention(pct, siblings(), false);
            if (!conv.isEmpty())
                autoName = conv;
        }
        break;
    }
    case QLCPalette::Strobe:
        autoName = PaletteNaming::strobeName(qRound(p->value().toFloat() * 100.0f));
        break;
    case QLCPalette::Gobo:
    case QLCPalette::Shutter:
        autoName = singleSlotNameAt(p->intValue1());
        break;
    case QLCPalette::Effect:
    {
        // Prefer the preset's name ("Breathe") over the engine basename.
        if (!p->effectPreset().isEmpty()) { autoName = p->effectPreset(); break; }
        if (!p->wledEffect().isEmpty()) { autoName = tr("WLED %1").arg(p->wledEffect()); break; }
        const QString path = p->scriptPath();
        if (!path.isEmpty() && m_doc->effectScriptRunner())
        {
            const EffectScriptCache *cache = m_doc->effectScriptRunner()->cache();
            // Its name as listed ("Fire", "Plasma (RGB Matrix)"), else its file's.
            QString n = cache->scriptMeta(EffectScriptCache::portableName(path)).displayName;
            if (n.isEmpty())
                n = cache->nameFromPath(path);
            if (!n.isEmpty()) autoName = n;
        }
        break;
    }
    default: return;
    }

    if (autoName.isEmpty()) return;
    if (p->name() == autoName) return;      // no change → nothing to reveal
    p->setName(autoName);
    if (p->id() == m_paletteId)     // not a look edited with it (setAlsoEditing())
    {
        m_nameEdit->blockSignals(true);
        m_nameEdit->setText(autoName);
        m_nameEdit->blockSignals(false);
    }
    emit paletteRenamed(p->id());
}

QString LookEditor::valueSignature(const QLCPalette *p)
{
    if (p == NULL)
        return QString();
    QStringList parts;
    parts << p->name() << p->colourMacro() << p->goboName();
    for (const QVariant &v : p->values())
        parts << v.toString();
    if (p->type() == QLCPalette::Formation)
    {
        const QMap<QString, double> params = p->effectParamValues();
        for (auto it = params.constBegin(); it != params.constEnd(); ++it)
            parts << it.key() + QLatin1Char('=') + QString::number(it.value());
    }
    return parts.join(QLatin1Char('\x1f'));
}

LookEditor::ValueBefore LookEditor::valueBefore(const QLCPalette *p) const
{
    ValueBefore b;
    if (p == NULL)
        return b;
    b.name = p->name();
    if (p->type() == QLCPalette::Color)
    {
        b.rgb = p->rgbValue();
        b.wauv = p->wauvValue();
        b.macro = p->colourMacro();
        b.source = p->colourSource();
    }
    else if (p->type() == QLCPalette::Strobe)
        b.strobe = qRound(p->value().toFloat() * 100.0f);
    else if (!p->values().isEmpty())
        b.value = p->intValue1();
    if (p->type() == QLCPalette::Gobo || p->type() == QLCPalette::Shutter)
        b.capability = singleSlotNameAt(b.value);
    return b;
}

void LookEditor::followName(QLCPalette *p, const ValueBefore &before, bool shown)
{
    if (p == NULL)
        return;
    if (PaletteNaming::isFactoryName(p->name(), QLCPalette::typeToString(p->type())))
    {
        maybeAutoName(p);
        return;
    }
    QString name;
    switch (p->type())
    {
    case QLCPalette::Color:
    {
        // A gel's name follows the gel ("L201 Full C.T. Blue" -> "L202 …").
        QString was, gel;
        if (!before.source.isEmpty())
            ColourMatch::parseSource(before.source, nullptr, &was);
        if (!p->colourSource().isEmpty())
            ColourMatch::parseSource(p->colourSource(), nullptr, &gel);
        if (!was.isEmpty() && p->name().contains(was))
        {
            const QString now = !gel.isEmpty() ? gel
                              : !p->colourMacro().isEmpty() ? p->colourMacro()
                              : PaletteNaming::colourName(p->rgbValue(), p->wauvValue());
            name = QString(p->name()).replace(was, now);
            break;
        }
        if (!gel.isEmpty())
        {
            name = PaletteNaming::followColour(p->name(), before.rgb, before.wauv, before.macro, gel);
            break;
        }
        const QString now = !p->colourMacro().isEmpty()
                            ? p->colourMacro()
                            : PaletteNaming::colourName(p->rgbValue(), p->wauvValue());
        name = PaletteNaming::followColour(p->name(), before.rgb, before.wauv, before.macro, now);
        break;
    }
    case QLCPalette::Dimmer:
        name = PaletteNaming::followDimmer(p->name(), before.value, p->intValue1());
        break;
    case QLCPalette::Strobe:
        name = PaletteNaming::followStrobe(p->name(), before.strobe, qRound(p->value().toFloat() * 100.0f));
        break;
    case QLCPalette::Gobo:
    case QLCPalette::Shutter:
        name = PaletteNaming::followPart(p->name(), before.capability,
                                         singleSlotNameAt(p->intValue1()));
        break;
    default:
        return;
    }
    if (name.isEmpty() || name == p->name())
        return;
    // Only the name: the folder (the path) is never touched.
    p->setName(name);
    if (shown)
    {
        QSignalBlocker block(m_nameEdit);
        m_nameEdit->setText(name);
    }
    emit paletteRenamed(p->id());
}

void LookEditor::editValue(const std::function<void(QLCPalette *)> &change)
{
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL)
        return;
    // The shown look first, then the others selected of its type.
    QList<QLCPalette *> looks = { p };
    for (quint32 id : alsoEditing())
        looks << m_doc->palette(id);
    if (m_inValueEdit)
    {
        for (QLCPalette *look : looks)
            change(look);       // the outer edit names them and keeps the step
        return;
    }
    QList<ValueBefore> before;
    QList<quint32> ids;
    QStringList key;
    for (const QLCPalette *look : looks)
    {
        before << valueBefore(look);
        ids << look->id();
        key << QString::number(look->id());
    }
    auto run = [&]() {
        for (int i = 0; i < looks.size(); ++i)
        {
            change(looks.at(i));
            followName(looks.at(i), before.at(i), i == 0);
        }
    };
    m_inValueEdit = true;
    if (PaletteOps *ops = m_doc->paletteOps())
        ops->valueStep(looks.size() == 1 ? tr("Edit %1").arg(before.first().name)
                                         : tr("Edit %n looks", "", int(looks.size())),
                       ids, run, UndoGesture::key(QStringLiteral("lookvalue:%1").arg(key.join(QLatin1Char(',')))),
                       UndoGesture::held());
    else
        run();
    m_inValueEdit = false;
    m_shownSignature = valueSignature(p);
    // The others show nowhere here: the host hears each one changed (its
    // preview, its rows); the caller tells it the shown one.
    for (int i = 1; i < looks.size(); ++i)
        emit paletteChanged(looks.at(i)->id());
}

void LookEditor::slotNameEdited()
{
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (!p)
        return;
    const QString newName = m_nameEdit->text().trimmed();
    if (newName.isEmpty() || newName == p->name())
        return;
    p->setName(newName);
    m_doc->setModified();
    emit paletteChanged(m_paletteId);
}

void LookEditor::showFadeMore()
{
    const bool row = m_contextScene != NULL && !m_fadeRow->isHidden();
    m_fadeMoreRow->setVisible(row && m_fadeMore->isOpen());
    if (!row)
        return;
    const Scene::PaletteFade timing = m_contextScene->paletteFade(m_paletteId);
    m_fadeDelay->setMs(int(timing.delayMs));
    m_fadeCurve->setCurrentIndex(qMax(0, m_fadeCurve->findData(timing.shape)));
    m_fadeMore->setCount((timing.delayMs > 0 ? 1 : 0) + (timing.shape != FadeShape::Inherit ? 1 : 0));
}

void LookEditor::slotFadeShapeChanged()
{
    if (m_loading || m_contextScene == NULL || m_paletteId == QLCPalette::invalidId())
        return;
    Scene::PaletteFade timing = m_contextScene->paletteFade(m_paletteId);
    timing.delayMs = uint(m_fadeDelay->ms());
    timing.shape = m_fadeCurve->currentData().toInt();
    if (timing == m_contextScene->paletteFade(m_paletteId))
        return;
    m_contextScene->setPaletteFade(m_paletteId, timing);
    m_doc->setModified();
    showFadeMore();
    emit paletteChanged(m_paletteId);
}

void LookEditor::slotFadeTimeChanged()
{
    if (m_loading || m_contextScene == NULL || m_paletteId == QLCPalette::invalidId())
        return;

    // -1 is the default (the scene's fade; for an effect's release, snap).
    const int inMs  = !m_fadeInSpin->isHidden() ? m_fadeInSpin->ms() : -1;   // an effect has none
    const int outMs = m_fadeOutSpin->ms();
    m_contextScene->setPaletteFade(m_paletteId, inMs, outMs);
    m_doc->setModified();
    // Re-run the preview so the new transition time takes effect, and refresh
    // the look list label (fade indicator).
    emit paletteChanged(m_paletteId);
}

void LookEditor::slotColorChanged(const QColor &c)
{
    if (m_loading)
        return;
    // Keep the numbered R/G/B sliders (fader 1-3 on a mapped control
    // surface) in sync with the dialog's own picker.
    m_redSlider->blockSignals(true); m_greenSlider->blockSignals(true); m_blueSlider->blockSignals(true);
    m_redSlider->setValue(c.red());
    m_greenSlider->setValue(c.green());
    m_blueSlider->setValue(c.blue());
    m_redSlider->blockSignals(false); m_greenSlider->blockSignals(false); m_blueSlider->blockSignals(false);

    // Auto-derive White additively (W = min(R,G,B), RGB kept) on colour change.
    const int autoW = qMin(c.red(), qMin(c.green(), c.blue()));
    m_whiteSlider->blockSignals(true);
    m_whiteSlider->setValue(autoW);
    m_whiteSlider->blockSignals(false);
    // A swatch that needs the extra emitters (Blacklight: UV) sets them.
    const QColor emitters = StageColourPicker::emittersFor(c);
    if (emitters.isValid() || m_swatchEmitters)
    {
        // ... and leaving that swatch puts them back.
        const QColor set = emitters.isValid() ? emitters : QColor(autoW, 0, 0);
        m_swatchEmitters = emitters.isValid();
        const QSignalBlocker bw(m_whiteSlider), ba(m_amberSlider), bu(m_uvSlider);
        m_whiteSlider->setValue(set.red());
        m_amberSlider->setValue(set.green());
        m_uvSlider->setValue(set.blue());
    }
    commitColor();
}

void LookEditor::slotRgbSliderChanged()
{
    if (m_loading)
        return;
    // Keep the dialog's picker in sync with the numbered sliders (e.g. driven
    // by a control-surface fader) without re-triggering slotColorChanged().
    const QColor c(m_redSlider->value(), m_greenSlider->value(), m_blueSlider->value());
    m_colorDialog->blockSignals(true);
    m_colorDialog->setCurrentColor(c);
    m_colorDialog->blockSignals(false);
    commitColor();
}

void LookEditor::slotColorExtraChanged()
{
    if (m_loading)
        return;
    commitColor();
}

void LookEditor::commitColor()
{
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL || p->type() != QLCPalette::Color)
        return;
    const QColor rgb(m_redSlider->value(), m_greenSlider->value(), m_blueSlider->value());
    // wauv encodes White=red, Amber=green, UV=blue (see QLCPalette::Color).
    const QColor wauv(m_whiteSlider->value(), m_amberSlider->value(), m_uvSlider->value());
    const bool keepSource = m_applyingSource;
    editValue([&](QLCPalette *pal) {
        pal->setValue(QLCPalette::colorToString(rgb, wauv));
        // A colour picked by hand is that colour, no longer the gel.
        if (!keepSource)
            pal->setColourSource(QString());
    });
    if (!keepSource)
        showColourSource(p);
    updateColorWarning();
    m_doc->setModified();
    emit paletteChanged(m_paletteId);
}

QString LookEditor::darkColourWarning(const QColor &rgb, const QColor &wauv)
{
    int level = qMax(rgb.red(), qMax(rgb.green(), rgb.blue()));
    if (wauv.isValid())
        level = qMax(level, qMax(wauv.red(), qMax(wauv.green(), wauv.blue())));
    // A fifth of full is dim but deliberate; below that it reads as "off".
    if (level >= 51)
        return QString();
    if (level == 0)
        return tr("This colour is black: fixtures that mix colour (RGB, RGBW) "
                  "will be dark whatever their dimmer is set to.");
    return tr("This colour is at %1% brightness: fixtures that mix colour (RGB, "
              "RGBW) will be nearly dark -- their dimmer scales the colour, it "
              "cannot raise it. Raise the picker's brightness (Val) or the "
              "sliders. Colour-wheel fixtures only take the hue and still shine.")
               .arg(qMax(1, qRound(level * 100.0 / 255.0)));
}

void LookEditor::updateColorWarning()
{
    m_colourName->setText(StageColourPicker::describe(
        QColor(m_redSlider->value(), m_greenSlider->value(), m_blueSlider->value())));
    const QString text = darkColourWarning(
        QColor(m_redSlider->value(), m_greenSlider->value(), m_blueSlider->value()),
        QColor(m_whiteSlider->value(), m_amberSlider->value(), m_uvSlider->value()));
    m_colorWarning->setText(text);
    m_colorWarning->setVisible(!text.isEmpty());
}

QStringList LookEditor::colourSlotNames(QList<QColor> *colours) const
{
    QList<quint32> ids;
    if (m_contextScene != NULL)
    {
        foreach (quint32 fid, m_contextScene->fixtures())
            ids << fid;
        foreach (quint32 gid, m_contextScene->fixtureGroups())
        {
            FixtureGroup *g = m_doc->fixtureGroup(gid);
            if (g == NULL)
                continue;
            foreach (quint32 fid, g->fixtureList())
            {
                if (!ids.contains(fid))
                    ids << fid;
            }
        }
    }
    auto collect = [this, colours](const QList<quint32> &fids) {
        QStringList out;
        QSet<const QLCChannel *> seen;
        for (quint32 fid : fids)
        {
            const Fixture *f = m_doc->fixture(fid);
            const QLCFixtureMode *mode = f != NULL ? f->fixtureMode() : NULL;
            if (mode == NULL)
                continue;
            QList<quint32> chans;
            for (int h = 0; h < f->heads(); ++h)
                chans << QLCPalette::colourSlotChannels(f, h);
            chans << QLCPalette::colourSlotChannels(f, -1);
            for (quint32 c : chans)
            {
                const QLCChannel *ch = mode->channel(c);
                if (ch == NULL || seen.contains(ch))
                    continue;
                seen.insert(ch);
                for (const QLCCapability *cap : ch->capabilities())
                {
                    const QString n = cap->name().trimmed();
                    bool have = n.isEmpty();
                    for (const QString &o : out)
                        if (QLCPalette::sameGoboName(o, n))
                            have = true;
                    if (have)
                        continue;
                    out << n;
                    if (colours != NULL)
                        *colours << QLCPalette::capabilityColour(cap);
                }
            }
        }
        return out;
    };
    QStringList out = collect(ids);
    if (out.isEmpty())
    {
        // A colour made from the palette list has no look yet: the show's.
        if (colours != NULL)
            colours->clear();
        QList<quint32> all;
        foreach (Fixture *f, m_doc->fixtures())
            all << f->id();
        out = collect(all);
    }
    return out;
}

void LookEditor::fillColourMacros(const QLCPalette *p)
{
    if (m_macroCombo == NULL)
        return;
    QList<QColor> colours;
    const QStringList names = colourSlotNames(&colours);
    QSignalBlocker block(m_macroCombo);
    m_macroCombo->clear();
    m_macroCombo->addItem(tr("Nearest to the colour"), QString());
    int at = 0;
    for (int i = 0; i < names.count(); ++i)
    {
        const QColor c = colours.value(i);
        QIcon icon;
        if (c.isValid())
        {
            QPixmap px(12, 12);
            px.fill(c);
            icon = QIcon(px);
        }
        m_macroCombo->addItem(icon, names.at(i), names.at(i));
        if (p != NULL && QLCPalette::sameGoboName(p->colourMacro(), names.at(i)))
            at = m_macroCombo->count() - 1;
    }
    // A name no target has (the show's rings changed): keep it, say so.
    if (p != NULL && !p->colourMacro().isEmpty() && at == 0)
    {
        m_macroCombo->addItem(tr("%1 (not on these)").arg(p->colourMacro()), p->colourMacro());
        at = m_macroCombo->count() - 1;
    }
    m_macroCombo->setCurrentIndex(at);
    m_macroRow->setVisible(!names.isEmpty() || at > 0);
}

void LookEditor::slotColourMacroChanged(int index)
{
    if (m_loading)
        return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL || p->type() != QLCPalette::Color)
        return;
    const QString name = m_macroCombo->itemData(index).toString();
    if (name == p->colourMacro())
        return;
    bool committed = false;
    editValue([&](QLCPalette *pal) {
        pal->setColourMacro(name);
        // A slot of one colour: the picker shows it too (and RGB fixtures play it).
        QList<QColor> colours;
        const QStringList names = colourSlotNames(&colours);
        const int i = names.indexOf(name);
        const QColor c = i >= 0 ? colours.value(i) : QColor();
        if (!name.isEmpty() && c.isValid() && c != Qt::black && c.rgb() != m_colorDialog->currentColor().rgb())
        {
            m_colorDialog->setCurrentColor(c);  // commits, as a pick does
            committed = true;
        }
    });
    if (committed)
        return;
    m_doc->setModified();
    emit paletteChanged(m_paletteId);
}

void LookEditor::slotGelEntered()
{
    if (m_loading || m_gelEdit == nullptr)
        return;
    const QString text = m_gelEdit->text().trimmed();
    if (text.isEmpty())
    {
        applyColourSource(QString());
        return;
    }
    const QString source = GelPicker::sourceFromText(text);
    if (source.isEmpty())
    {
        m_gelNote->setText(tr("No gel or temperature “%1”. Try L201, R80, G480, E201 or 3200K, "
                              "or open the Swatch Book.").arg(text));
        m_gelNote->setVisible(true);
        return;
    }
    applyColourSource(source);
}

void LookEditor::slotGelBook()
{
    const QLCPalette *p = m_doc->palette(m_paletteId);
    GelPicker picker(this, p != nullptr ? p->colourSource() : QString());
    if (picker.exec() != QDialog::Accepted || picker.source().isEmpty())
        return;
    applyColourSource(picker.source());
}

void LookEditor::applyColourSource(const QString &source)
{
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == nullptr || p->type() != QLCPalette::Color)
        return;
    if (source.isEmpty())
    {
        if (p->colourSource().isEmpty())
        {
            showColourSource(p);
            return;
        }
        editValue([](QLCPalette *pal) { pal->setColourSource(QString()); });
        showColourSource(p);
        m_doc->setModified();
        emit paletteChanged(m_paletteId);
        return;
    }
    const QColor rgb = ColourMatch::xyToRgb(ColourMatch::parseSource(source));
    if (!rgb.isValid())
        return;
    m_applyingSource = true;
    // One step: the source and its on-screen colour together. Its emitters
    // are the match's own (black wauv: no hand-set white, amber or UV).
    editValue([&](QLCPalette *pal) {
        pal->setValue(QLCPalette::colorToString(rgb, QColor(Qt::black)));
        pal->setColourSource(source);
    });
    m_applyingSource = false;
    // The picker and sliders show its colour, without a second step.
    {
        const QSignalBlocker bd(m_colorDialog), br(m_redSlider), bg(m_greenSlider), bb(m_blueSlider),
                             bw(m_whiteSlider), ba(m_amberSlider), bu(m_uvSlider);
        m_colorDialog->setCurrentColor(rgb);
        m_redSlider->setValue(rgb.red());
        m_greenSlider->setValue(rgb.green());
        m_blueSlider->setValue(rgb.blue());
        m_whiteSlider->setValue(0);
        m_amberSlider->setValue(0);
        m_uvSlider->setValue(0);
    }
    showColourSource(p);
    updateColorWarning();
    m_doc->setModified();
    emit paletteChanged(m_paletteId);
}

void LookEditor::showColourSource(const QLCPalette *p)
{
    if (m_gelEdit == nullptr)
        return;
    const QString source = p != nullptr ? p->colourSource() : QString();
    QString label;
    const ColourMatch::XY xy = source.isEmpty() ? ColourMatch::XY()
                                                : ColourMatch::parseSource(source, nullptr, &label);
    {
        const QSignalBlocker b(m_gelEdit);
        m_gelEdit->setText(xy.isValid() ? label : QString());
    }
    if (!xy.isValid())
    {
        m_gelNote->setVisible(false);
        return;
    }
    const int k = ColourMatch::xyToKelvin(xy);
    const QString whiteNote = (!ColourMatch::isKelvin(source) && k >= 1700 && k <= 12000
                               && qAbs(xy.y - ColourMatch::kelvinToXy(k).y) < 0.02)
                              ? tr(" (a white, about %1 K)").arg(k) : QString();
    m_gelNote->setText(tr("%1%2: each light makes it with its own LEDs; a colour wheel takes its "
                          "nearest slot. Picking a colour by hand leaves the gel.").arg(label, whiteNote));
    m_gelNote->setVisible(true);
}

bool LookEditor::targetsHaveColour(int primaryColour) const
{
    if (m_contextScene == NULL)
        return false;

    QSet<quint32> fixtures;
    foreach (quint32 fid, m_contextScene->fixtures())
        fixtures.insert(fid);
    foreach (quint32 gid, m_contextScene->fixtureGroups())
    {
        FixtureGroup *g = m_doc->fixtureGroup(gid);
        if (g != NULL)
        {
            foreach (quint32 fid, g->fixtureList())
                fixtures.insert(fid);
        }
    }

    foreach (quint32 fid, fixtures)
    {
        Fixture *f = m_doc->fixture(fid);
        if (f != NULL
            && f->channelNumber(primaryColour, QLCChannel::MSB) != QLCChannel::invalid())
            return true;
    }
    return false;
}

void LookEditor::slotStrobeChanged(int pct)
{
    m_strobeValue->setText(QString("%1%").arg(pct));
    if (m_loading)
        return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL || p->type() != QLCPalette::Strobe)
        return;
    editValue([pct](QLCPalette *pal) { pal->setValue(float(pct) / 100.0f); });
    m_doc->setModified();
    emit paletteChanged(m_paletteId);
}

/* A level reads in percent, as in the tree and typed; 0 to 255 on hover. */
void LookEditor::showDimmerLevel(int v)
{
    m_dimmerValue->setText(QStringLiteral("%1%").arg(PaletteNaming::dimmerPercent(v)));
    m_dimmerValue->setToolTip(tr("DMX %1 of 255").arg(v));
    m_dimmerBar->setToolTip(m_dimmerValue->toolTip());
}

void LookEditor::slotDimmerChanged(int v)
{
    showDimmerLevel(v);
    m_dimmerCap->setText(capabilityNameAt(
        representativeChannel(QLCChannel::Intensity), v));
    if (m_loading)
        return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL)
        return;
    editValue([v](QLCPalette *pal) { pal->setValue(v); });
    m_doc->setModified();
    emit paletteChanged(m_paletteId);
}

void LookEditor::slotPanTiltChanged(const QPointF &pos)
{
    if (m_loading)
        return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL || p->type() != QLCPalette::PanTilt)
        return;
    const int pan = int(pos.x() / XY_MAX * PAN_DEG);
    const int tilt = int(pos.y() / XY_MAX * TILT_DEG);
    // One undo step for a drag (and for an encoder's turn), as every other look value.
    editValue([pan, tilt](QLCPalette *pal) { pal->setValue(pan, tilt); });
    m_doc->setModified();
    updatePanTiltPlan();
    emit paletteChanged(m_paletteId);
}

void LookEditor::fitPageWidth()
{
    /* The stack ignores its pages' minimums (see above), so a page drawn
       narrower than it needs is squeezed: combos cut, captions over the
       slider. The pages with line and plan views ask for their own width
       while they show. */
    const int i = m_stack->currentIndex();
    int w = 200;
    if (i == m_pageFormation && m_formationEditor != nullptr)
        w = qMax(200, m_formationEditor->minimumSizeHint().width()
                      + style()->pixelMetric(QStyle::PM_ScrollBarExtent));
    else if (i == m_pageAim || i == m_pagePanTilt || i == m_pageEffect)
        if (QWidget *page = m_stack->currentWidget())
            w = qMax(200, page->minimumSizeHint().width());
    m_stack->setMinimumWidth(w);
}

void LookEditor::updatePanTiltPlan()
{
    const QLCPalette *p = m_doc->palette(m_paletteId);
    QList<QList<quint32>> heads;
    if (m_contextScene != nullptr)
    {
        // The context's groups, each a colour, then its own fixtures.
        QList<quint32> seen;
        for (quint32 gid : m_contextScene->fixtureGroups())
            if (const FixtureGroup *g = m_doc->fixtureGroup(gid))
            {
                QList<quint32> h;
                for (quint32 fid : AimSolver::aimable(m_doc, g->fixtureList()))
                    if (!seen.contains(fid))
                    {
                        seen << fid;
                        h << fid;
                    }
                if (!h.isEmpty())
                    heads << h;
            }
        QList<quint32> own;
        for (quint32 fid : AimSolver::aimable(m_doc, m_contextScene->fixtures()))
            if (!seen.contains(fid))
            {
                seen << fid;
                own << fid;
            }
        if (!own.isEmpty())
            heads << own;
    }
    if (p == nullptr || heads.isEmpty())
    {
        m_ptPlan->hide();
        m_ptLanding->hide();
        return;
    }
    m_ptPlan->setPositions(heads, { p });
    m_ptLanding->setText(m_ptPlan->formation().landingSummary());
    m_ptPlan->show();
    m_ptLanding->show();
}

void LookEditor::slotAimTargetChanged(int index)
{
    if (m_loading)
        return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL || p->type() != QLCPalette::Aim)
        return;
    p->setStageTargetId(m_aimTargetCombo->itemData(index).toUInt());
    m_doc->setModified();
    syncLineControls();
    syncAreaControls();
    emit paletteChanged(m_paletteId);
}

void LookEditor::syncAreaControls()
{
    const QLCPalette *p = m_doc->palette(m_paletteId);
    const MonitorProperties *props = m_doc->monitorProperties();
    const StageTarget *t = (p != nullptr && p->type() == QLCPalette::Aim && props != nullptr)
            ? props->stageTarget(p->stageTargetId()) : nullptr;
    const bool area = AreaCover::covers(t);
    m_areaBox->setVisible(area);
    if (!area)
        return;
    {
        const QSignalBlocker b(m_aimCentreCheck);
        m_aimCentreCheck->setChecked(AreaCover::pointsAtCentre(p));
    }
    // No lights to show it on: say how to get them, rather than a blank plan.
    if (m_contextScene == nullptr || AimSolver::aimMembers(m_doc, m_contextScene, p->id()).isEmpty())
    {
        m_aimPlan->setFormation(nullptr, nullptr);
        m_aimPlan->hide();
        m_aimCover->setText(tr("Open this look from a scene or a Show Tree layer with moving heads "
                               "to see how they cover %1.").arg(t->name()));
        return;
    }
    m_aimPlan->setFormation(m_contextScene, p);
    m_aimCover->setText(m_aimPlan->caption());
    m_aimPlan->show();
}

void LookEditor::slotAimCentreToggled(bool on)
{
    if (m_loading)
        return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == nullptr || p->type() != QLCPalette::Aim || AreaCover::pointsAtCentre(p) == on)
        return;
    AreaCover::setPointsAtCentre(p, on);
    m_doc->setModified();
    syncAreaControls();
    reaimScenesUsingLook();
}

void LookEditor::syncLineControls()
{
    QLCPalette *p = m_doc->palette(m_paletteId);
    MonitorProperties *props = m_doc->monitorProperties();
    const StageTarget *t = (p != nullptr && p->type() == QLCPalette::Aim && props != nullptr)
            ? props->stageTarget(p->stageTargetId()) : nullptr;
    const bool line = (t != nullptr && t->isLine());
    m_lineBox->setVisible(line);
    fitPageWidth();
    if (!line)
        return;
    const LineSpread::Settings s = LineSpread::fromParams(p->effectParamValues());
    {
        const QSignalBlocker b1(m_lineSpreadSlider), b2(m_lineSpreadSpin);
        m_lineSpreadSlider->setValue(int(std::lround(s.spread * 10.0)));
        m_lineSpreadSpin->setValue(s.spread);
        const QSignalBlocker b3(m_lineGroupCombo), b4(m_lineCrossCombo),
                             b5(m_lineShareCheck), b6(m_lineOrderCombo);
        int gi = m_lineGroupCombo->findData(s.group);
        if (gi < 0)
        {
            // A group size the list does not offer (set elsewhere): show it.
            m_lineGroupCombo->addItem(tr("Groups of %1").arg(s.group), s.group);
            gi = m_lineGroupCombo->count() - 1;
        }
        m_lineGroupCombo->setCurrentIndex(gi);
        m_lineCrossCombo->setCurrentIndex(qMax(0, m_lineCrossCombo->findData(int(s.cross))));
        m_lineShareCheck->setChecked(s.share);
        m_lineOrderCombo->setCurrentIndex(qMax(0, m_lineOrderCombo->findData(int(s.order))));
    }
    // Each light on its own has nothing to choose between: both cross it all.
    m_lineCrossCombo->setEnabled(s.group != 1 && !s.share);
    m_linePreview->setLook(m_contextScene, p);
}

void LookEditor::slotLineSettingsChanged()
{
    if (m_loading)
        return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL || p->type() != QLCPalette::Aim)
        return;

    LineSpread::Settings s = LineSpread::fromParams(p->effectParamValues());
    s.spread = m_lineSpreadSpin->value();
    s.group = m_lineGroupCombo->currentData().toInt();
    s.cross = LineSpread::Cross(m_lineCrossCombo->currentData().toInt());
    s.share = m_lineShareCheck->isChecked();
    s.order = LineSpread::Order(m_lineOrderCombo->currentData().toInt());
    m_lineCrossCombo->setEnabled(s.group != 1 && !s.share);

    /* Each setting is its own param, and one at its default is taken out,
       so the look carries only what it changes. */
    QMap<QString, double> params = p->effectParamValues();
    LineSpread::toParams(s, params);
    for (const char *what : { "Spread", "Group", "Cross", "Share", "Order" })
    {
        const QString key = LineSpread::paramName(what);
        if (params.contains(key))
            p->setEffectParamValue(key, params.value(key));
        else
            p->removeEffectParamValue(key);
    }
    m_linePreview->setLook(m_contextScene, p);
    m_doc->setModified();
    reaimScenesUsingLook();
}

void LookEditor::reaimScenesUsingLook()
{
    /* Live: the Programming tab's preview re-resolves (paletteValueChanged,
       which leaves the look list alone, so the slider is not rebuilt under
       the mouse), running scenes using the look re-aim, and the studio and
       rig view are told their scene changed. */
    emit paletteValueChanged(m_paletteId);
    foreach (Function *f, m_doc->functions())
    {
        Scene *sc = qobject_cast<Scene *>(f);
        if (sc == nullptr || !(sc->palettes().contains(m_paletteId) || sc->trialPalette() == m_paletteId))
            continue;
        if (sc->isRunning())
            sc->requestReaim();
        m_doc->notifyFunctionChanged(sc->id());
    }
}

void LookEditor::slotAimDimWhenBlocked(bool on)
{
    if (m_loading)
        return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL || p->type() != QLCPalette::Aim || p->dimWhenBlocked() == on)
        return;
    p->setDimWhenBlocked(on);
    m_doc->setModified();
    emit paletteChanged(m_paletteId);
}

void LookEditor::slotSingleValueChanged(int v)
{
    m_singleValue->setText(QString::number(v));
    updateSinglePreview(v);
    if (m_loading)
        return;
    if (m_doc->palette(m_paletteId) == NULL)
        return;
    editValue([&](QLCPalette *p) {
        int stored = v;
        /* 0 in a Shutter look means "open" (what every one made before
           Closed could be picked holds): a Closed at 0 is kept as 1, the
           same capability, so the look closes. */
        if (p->type() == QLCPalette::Shutter && v == 0 && m_singleChannel != NULL)
        {
            const QLCCapability *cap = m_singleChannel->searchCapability(0);
            if (cap != NULL && cap->max() >= 1
                && QLCPalette::capabilityShutterIntent(cap) != QLCPalette::ShutterIntentOpen)
                stored = 1;
        }
        p->setValue(stored);
        if (p->type() == QLCPalette::Gobo)
        {
            // The slot is picked for the type being browsed; the look is named
            // after it (first pick, or changing this type's own pick), so the
            // other types play their gobo of that name.
            const int src = m_singleSourceCombo->currentIndex();
            const Fixture *fxi = (src >= 0 && src < m_singleSources.size() && !m_singleSources.at(src).fixtures.isEmpty())
                                 ? m_doc->fixture(m_singleSources.at(src).fixtures.first()) : NULL;
            const QString def = QLCPalette::definitionKey(fxi);
            auto capName = [this](int value) {
                if (m_singleChannel == NULL || value < 0)
                    return QString();
                for (const QLCCapability *cap : m_singleChannel->capabilities())
                    if (value >= cap->min() && value <= cap->max())
                        return cap->name();
                return QString();
            };
            // Glass the units have loaded there under a name ("Moon"): the
            // look is named after it, and each unit finds its own slot.
            QString loaded;
            if (src >= 0 && src < m_singleSources.size() && m_singleChannel != NULL)
                slotLabel(m_singleSources.at(src), m_singleChannel->searchCapability(uchar(qBound(0, v, 255))), &loaded);
            if (!def.isEmpty() && !loaded.isEmpty())
            {
                p->setGoboName(loaded);
                m_goboNameEdit->setText(loaded);
                p->removeGoboValue(def);
            }
            else if (!def.isEmpty())
            {
                const QString was = capName(p->goboValues().value(def, -1));
                const QString now = capName(v);
                if (!now.isEmpty() && (p->goboName().isEmpty() || QLCPalette::sameGoboName(p->goboName(), was)))
                {
                    p->setGoboName(now);
                    m_goboNameEdit->setText(now);
                }
                p->setGoboValue(def, v);
            }
            updateGoboMatches();
        }
    });
    m_doc->setModified();
    emit paletteChanged(m_paletteId);
}

int LookEditor::goboValueForSource(const QLCPalette *p) const
{
    const int src = m_singleSourceCombo->currentIndex();
    if (p == NULL || src < 0 || src >= m_singleSources.size() || m_singleSources.at(src).fixtures.isEmpty())
        return -1;
    return p->goboValueFor(m_doc->fixture(m_singleSources.at(src).fixtures.first()));
}

void LookEditor::slotGoboNameEdited()
{
    if (m_loading)
        return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL || p->type() != QLCPalette::Gobo)
        return;
    const QString name = m_goboNameEdit->text().trimmed();
    if (name == p->goboName())
        return;
    // Every Gobo look selected with this one takes the name: one undo step.
    editValue([&name](QLCPalette *pal) { pal->setGoboName(name); });
    updateGoboMatches();
    m_doc->setModified();
    emit paletteChanged(m_paletteId);
}

void LookEditor::updateGoboMatches()
{
    // What each fixture type plays for this look: "Sharpy: Breakup (picked)",
    // "XL-450: no gobo of that name -- ignores it".
    const QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL || p->type() != QLCPalette::Gobo || !p->isGoboByName() || m_singleSources.isEmpty())
    {
        m_goboMatches->clear();
        return;
    }
    QStringList lines;
    for (const ChannelSource &src : m_singleSources)
    {
        const Fixture *fxi = src.fixtures.isEmpty() ? NULL : m_doc->fixture(src.fixtures.first());
        const QLCPalette::GoboResolution r = p->resolveGobo(fxi);
        const int v = r.value;
        QString what;
        if (r.how == QLCPalette::GoboAmbiguous)
            what = tr("ambiguous (%1): ignores it; pick one on its wheel")
                   .arg(r.candidates.join(QStringLiteral(" / ")));
        else if (v < 0)
            what = tr("no gobo of that name: ignores it");
        else
        {
            QString cap;
            for (const QLCCapability *c : src.channel->capabilities())
                if (v >= c->min() && v <= c->max())
                    cap = slotLabel(src, c);
            switch (r.how)
            {
                case QLCPalette::GoboLoaded: what = tr("%1 (the glass loaded in it)").arg(cap); break;
                case QLCPalette::GoboPicked: what = tr("%1 (picked for this type)").arg(cap); break;
                case QLCPalette::GoboSingular: what = tr("%1 (by name, singular/plural)").arg(cap); break;
                case QLCPalette::GoboPartial: what = tr("%1 (closest name)").arg(cap); break;
                default: what = tr("%1 (by name)").arg(cap); break;
            }
        }
        lines << tr("%1: %2").arg(src.label, what);
    }
    m_goboMatches->setText(lines.join(QLatin1Char('\n')));
}

QString LookEditor::slotPicture(QLCCapability *cap, QString *swapName) const
{
    if (cap == NULL)
        return QString();
    // The fixtures of the type being browsed, for their own swapped glass.
    MonitorProperties *props = m_doc->monitorProperties();
    for (const ChannelSource &src : m_singleSources)
    {
        if (src.channel != m_singleChannel || props == NULL)
            continue;
        for (quint32 fid : src.fixtures)
        {
            const QString swap = props->goboSwap(fid, src.channelIndex, cap->min());
            const QString path = swap.isEmpty() ? QString() : GoboLibrary::resolve(swap);
            if (path.isEmpty())
                continue;
            if (swapName != NULL)
                *swapName = QFileInfo(swap).completeBaseName();
            return path;
        }
    }
    return cap->presetType() == QLCCapability::Picture ? cap->resource(0).toString() : QString();
}

QString LookEditor::slotLabel(const ChannelSource &src, const QLCCapability *cap, QString *loaded) const
{
    if (loaded != NULL)
        loaded->clear();
    if (cap == NULL)
        return QString();
    QString first;
    int carrying = 0;
    bool same = true;
    for (quint32 fid : src.fixtures)
    {
        const QString n = FixtureGlass::loadedName(m_doc, fid, src.channelIndex, cap);
        if (n.isEmpty())
            continue;
        if (first.isEmpty())
            first = n;
        else if (!QLCPalette::sameGoboName(first, n))
            same = false;
        ++carrying;
    }
    if (carrying == 0)
        return cap->name();
    if (loaded != NULL)
        *loaded = first;
    if (same && carrying == src.fixtures.size())
        return first;
    return tr("%1 — %2 loaded in %3 of %4").arg(cap->name(), first).arg(carrying).arg(src.fixtures.size());
}

void LookEditor::updateSinglePreview(int v)
{
    // Find the Picture-preset capability covering v and show its image.
    QPixmap px;
    if (m_singleChannel != NULL)
    {
        foreach (QLCCapability *cap, m_singleChannel->capabilities())
        {
            if (v >= cap->min() && v <= cap->max())
            {
                const QString picture = slotPicture(cap);
                if (!picture.isEmpty())
                    px = QPixmap(picture);
                break;
            }
        }
    }

    if (px.isNull())
    {
        m_singlePreview->clear();
        m_singlePreview->setVisible(false);
    }
    else
    {
        m_singlePreview->setPixmap(px.scaled(m_singlePreview->size(),
                                             Qt::KeepAspectRatio, Qt::SmoothTransformation));
        m_singlePreview->setVisible(true);
    }
}

void LookEditor::slotSingleCapabilityPicked(int index)
{
    if (index < 0)
        return;
    // Set the slider to the picked capability's mid value; that drives the
    // palette update via slotSingleValueChanged().
    m_singleSlider->setValue(m_singleCombo->itemData(index).toInt());
}

void LookEditor::slotSingleSourcePicked(int index)
{
    if (index < 0 || index >= m_singleSources.size())
        return;
    m_singleSourceKey = m_singleSources.at(index).key;
    m_singleChannel = m_singleSources.at(index).channel;
    // A gobo by name: show this type's own slot for it.
    const QLCPalette *p = m_doc->palette(m_paletteId);
    if (p != NULL && p->isGoboByName() && goboValueForSource(p) >= 0)
    {
        const bool was = m_loading;
        m_loading = true;
        m_singleSlider->setValue(goboValueForSource(p));
        m_loading = was;
    }
    // An open Shutter look (no value): this type's own Open.
    if (p != NULL && p->type() == QLCPalette::Shutter && p->intValue1() <= 0 && m_singleChannel != NULL)
    {
        const bool was = m_loading;
        m_loading = true;
        m_singleSlider->setValue(QLCPalette::shutterOpenValue(m_singleChannel, 0));
        m_loading = was;
    }
    fillSingleCapabilities(m_singleSlider->value());
    updateSinglePreview(m_singleSlider->value());
}

void LookEditor::fillSingleCapabilities(int v)
{
    m_singleCombo->clear();
    if (m_singleChannel == NULL)
    {
        m_singleCombo->setVisible(false);
        return;
    }
    int sel = -1, idx = 0;
    foreach (QLCCapability *cap, m_singleChannel->capabilities())
    {
        /* Show a gobo/effect thumbnail next to each named capability -- the
           glass actually fitted: a slot a unit has swapped (Gobo Wheels…)
           shows that picture, and says so. */
        QString swapName, loaded;
        const QString picture = slotPicture(cap, &swapName);
        const int src = m_singleSourceCombo->currentIndex();
        const QString label = (src >= 0 && src < m_singleSources.size()
                               && m_singleSources.at(src).channel == m_singleChannel)
            ? slotLabel(m_singleSources.at(src), cap, &loaded) : cap->name();
        // A named glass is its own name; a picture alone says what it is.
        const QString name = (swapName.isEmpty() || !loaded.isEmpty()) ? label
                                                : tr("%1 — %2").arg(label, swapName);
        QIcon icon;
        if (!picture.isEmpty())
        {
            const QPixmap px(picture);
            if (px.isNull() == false)
                icon = QIcon(px);
        }
        m_singleCombo->addItem(icon, name,
                               (int(cap->min()) + int(cap->max())) / 2);
        if (v >= cap->min() && v <= cap->max())
            sel = idx;
        idx++;
    }
    if (sel >= 0)
        m_singleCombo->setCurrentIndex(sel);
    m_singleCombo->setIconSize(QSize(32, 32));
    m_singleCombo->setVisible(true);
}

QList<LookEditor::ChannelSource> LookEditor::singleChannelSources(int group) const
{
    // The look's own targets first; a look with none that can (or no look at
    // all) falls back to the whole workspace.
    QList<quint32> ids;
    if (m_contextScene != NULL)
    {
        QSet<quint32> seen;
        foreach (quint32 fid, m_contextScene->fixtures())
            if (!seen.contains(fid)) { seen.insert(fid); ids << fid; }
        foreach (quint32 gid, m_contextScene->fixtureGroups())
        {
            FixtureGroup *g = m_doc->fixtureGroup(gid);
            if (g == NULL)
                continue;
            foreach (quint32 fid, g->fixtureList())
            {
                if (!seen.contains(fid)) { seen.insert(fid); ids << fid; }
            }
        }
    }

    auto gather = [this, group](const QList<quint32> &fids) {
        QList<ChannelSource> out;
        QHash<QString, int> count;
        foreach (quint32 fid, fids)
        {
            Fixture *f = m_doc->fixture(fid);
            if (f == NULL)
                continue;
            // The channel QLCPalette writes the value to (per fixture mode).
            const quint32 chn = f->fixtureMode() == NULL ? QLCChannel::invalid()
                : f->fixtureMode()->channelNumber(QLCChannel::Group(group), QLCChannel::MSB);
            const QLCChannel *ch = (chn == QLCChannel::invalid()) ? NULL : f->channel(chn);
            if (ch == NULL)
                continue;
            /* A strobe-only shutter (0 open, the rest strobe) has no Open or
               Closed to pick, and a Shutter look's value is not read on it
               (QLCPalette::shutterIntent()): its strobe is a Strobe look's. */
            if (group == QLCChannel::Shutter
                && (ch->preset() == QLCChannel::ShutterStrobeSlowFast
                    || ch->preset() == QLCChannel::ShutterStrobeFastSlow))
                continue;
            QString key, label;
            if (f->fixtureDef() != NULL)
            {
                label = QString("%1 %2").arg(f->fixtureDef()->manufacturer(),
                                             f->fixtureDef()->model());
                key = label;
                if (f->fixtureMode() != NULL)
                    key += QLatin1Char('/') + f->fixtureMode()->name();
            }
            else
            {
                label = key = f->name();
            }
            if (!count.contains(key))
            {
                ChannelSource src;
                src.key = key;
                src.label = label;
                src.channel = ch;
                src.channelIndex = chn;
                out << src;
            }
            for (ChannelSource &src : out)
                if (src.key == key)
                    src.fixtures << fid;
            count[key]++;
        }
        std::stable_sort(out.begin(), out.end(),
                         [&count](const ChannelSource &a, const ChannelSource &b) {
            return count.value(a.key) > count.value(b.key);
        });
        for (int i = 0; i < out.size(); i++)
        {
            const int n = count.value(out.at(i).key);
            out[i].label = n > 1 ? tr("%1 (%2 fixtures)").arg(out.at(i).label).arg(n)
                                 : out.at(i).label;
        }
        return out;
    };

    QList<ChannelSource> sources = gather(ids);
    if (sources.isEmpty())
    {
        QList<quint32> all;
        foreach (Fixture *f, m_doc->fixtures())
            all << f->id();
        sources = gather(all);
    }
    return sources;
}

void LookEditor::slotBeamChanged(int)
{
    if (m_loading)
        return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL)
        return;

    int focus = m_beamFocusSlider->value();
    int frost  = m_beamFrostSlider->value();
    int iris   = m_beamIrisSlider->value();
    m_beamFocusValue->setText(QString::number(focus));
    m_beamFrostValue->setText(QString::number(frost));
    m_beamIrisValue ->setText(QString::number(iris));

    QVariantList vals;
    vals << focus << frost << iris;
    // The slider moved sets that value; the others edited with this look
    // keep their own two.
    const QObject *from = sender();
    const int which = from == m_beamFocusSlider ? 0 : from == m_beamFrostSlider ? 1
                    : from == m_beamIrisSlider ? 2 : -1;
    editValue([vals, which](QLCPalette *pal) {
        if (which < 0)
        {
            pal->setValues(vals);
            return;
        }
        QVariantList own = pal->values();
        while (own.size() < 3)
            own << 0;
        own[which] = vals.at(which);
        pal->setValues(own);
    });
    m_doc->setModified();
    emit paletteChanged(m_paletteId);
}

const QLCChannel *LookEditor::representativeChannel(int group) const
{
    if (m_contextScene == NULL)
        return NULL;

    QSet<quint32> fixtures;
    foreach (quint32 fid, m_contextScene->fixtures())
        fixtures.insert(fid);
    foreach (quint32 gid, m_contextScene->fixtureGroups())
    {
        FixtureGroup *g = m_doc->fixtureGroup(gid);
        if (g != NULL)
        {
            foreach (quint32 fid, g->fixtureList())
                fixtures.insert(fid);
        }
    }

    foreach (quint32 fid, fixtures)
    {
        Fixture *f = m_doc->fixture(fid);
        if (f == NULL)
            continue;
        for (quint32 i = 0; i < f->channels(); i++)
        {
            const QLCChannel *ch = f->channel(i);
            if (ch != NULL && int(ch->group()) == group)
                return ch;
        }
    }
    return NULL;
}

QString LookEditor::singleSlotNameAt(int v) const
{
    // A gobo slot goes by the glass the units have loaded in it, if named.
    if (m_singleChannel != NULL && m_singleChannel->group() == QLCChannel::Gobo)
    {
        const int src = m_singleSourceCombo->currentIndex();
        if (src >= 0 && src < m_singleSources.size() && m_singleSources.at(src).channel == m_singleChannel)
        {
            QString loaded;
            slotLabel(m_singleSources.at(src), m_singleChannel->searchCapability(uchar(qBound(0, v, 255))), &loaded);
            if (!loaded.isEmpty())
                return loaded;
        }
    }
    return capabilityNameAt(m_singleChannel, v);
}

QString LookEditor::capabilityNameAt(const QLCChannel *ch, int v) const
{
    if (ch == NULL)
        return QString();
    foreach (QLCCapability *cap, ch->capabilities())
        if (v >= cap->min() && v <= cap->max())
            return cap->name();
    return QString();
}

// ---------------------------------------------------------------------------
// Effect page
// ---------------------------------------------------------------------------

void LookEditor::updateEffectParamActivity()
{
    const QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == nullptr || m_paramForm.isNull())
        return;
    const QMap<QString, double> values = p->effectParamValues();
    if (!m_colourField.isNull() && m_paramForm != nullptr)
    {
        // The swatches show whichever way Colours is set (no hunting for
        // Front and Behind first): picking one on Fire switches it over.
        m_colourField->setVisible(true);
        if (QWidget *lab = m_paramForm->labelForField(m_colourField))
            lab->setVisible(true);
        refreshColourSwatches();
    }
    for (const EffectScript::ParamDef &pd : m_shownParamDefs)
    {
        if (!pd.warning.isEmpty() && m_effectDynWidget != nullptr)
            if (QLabel *warn = m_effectDynWidget->findChild<QLabel *>(QStringLiteral("effectWarn_") + pd.name))
                warn->setVisible(!pd.warningFor(m_doc->speedMasters()->perSecond(
                    values.value(pd.name, pd.defaultValue), m_effectSpeed,
                    values.value(QStringLiteral("__ownRate"), 1.0),
                    EffectRuns::resolve(values, false, false).runs)).isEmpty());
        if (pd.activeWhen.isEmpty())
            continue;
        QWidget *field = m_paramFields.value(pd.name);
        if (field == nullptr)
            continue;
        const QString why = EffectScript::inactiveReason(m_shownParamDefs, pd, values,
                                                         [](const EffectScript::ParamDef &d, double v) {
                                                             return EffectRows::valueText(d, v);
                                                         });
        field->setEnabled(why.isEmpty());
        QWidget *label = m_paramForm->labelForField(field);
        if (label != nullptr)
            label->setEnabled(why.isEmpty());
        const QString tip = why.isEmpty() ? pd.description : why + QStringLiteral("\n") + pd.description;
        field->setToolTip(tip);
        for (QWidget *w : field->findChildren<QWidget *>())
            w->setToolTip(tip);
        if (label != nullptr)
            label->setToolTip(tip);
    }
}

void LookEditor::refreshEffectParams()
{
    m_effectBuildKey.clear();
    rebuildEffectDynWidget();
}

/* The effect panel's tab (0 Shape, 1 Timing), kept for the session. */
static int s_effectTab = 0;

void LookEditor::rebuildEffectDynWidget()
{
    updateEffectHeader();
    // Skip a redundant rebuild for the SAME palette + script. Selecting a look
    // can emit lookSelected twice (selectionChanged + doubleClicked), which used
    // to build the param panel twice — the first set of sliders was torn down but
    // left ghost pixels painted under the live set (handles appeared to "move" and
    // some snapped back to the original values). A real script change keys a
    // different path, so it still rebuilds.
    {
        QLCPalette *gp = m_doc->palette(m_paletteId);
        // What the look plays, from the look itself: a preset or a WLED
        // effect has no script name in the picker, so keying on the picker
        // kept one preset's (or the placeholder's) settings up after picking
        // another ("sometimes it doesn't apply on selection").
        QString gScriptPath;
        if (gp && gp->type() == QLCPalette::Effect)
            gScriptPath = gp->scriptPath() + QLatin1Char('|') + gp->effectPreset()
                          + QLatin1Char('|') + gp->wledEffect();
        // The speed choice too: on a master the rate reads "per beat".
        const int speedKey = gp ? int(gp->effectParamValues().value(QStringLiteral("__speedMaster"),
                                                                    SpeedMasters::Inherit))
                                : int(SpeedMasters::Inherit);
        // ...and whether the host spread is on: it hides the script's own.
        const bool spreadKey = gp && SpreadLayer::fromParams(gp->effectParamValues()).isActive();
        const QString buildKey = QString::number(m_paletteId) + QLatin1Char('|') + gScriptPath
                                 + QLatin1Char('|') + QString::number(speedKey)
                                 + QLatin1Char('|') + QString::number(int(spreadKey))
                                 // a WLED over DMX among its fixtures: the Hold note
                                 + QLatin1Char('|') + QString::number(int(gp && !gp->wledEffect().isEmpty()
                                                                         && lookHasWledOverDmx()));
        qDebug() << "[LE-DIAG] buildKey=" << buildKey
                 << "cached=" << m_effectBuildKey
                 << "hasLayout=" << (m_effectDynWidget->layout() != nullptr);
        if (buildKey == m_effectBuildKey && m_effectDynWidget->layout() != nullptr)
        {
            qDebug() << "[LE-DIAG] early-return (stale key)";
            return;
        }
        m_effectBuildKey = buildKey;
    }

    // Block slider valueChanged → slotEffectParamChanged during the entire
    // rebuild, including any re-entrant emission paths.
    m_loading = true;

    // Clear existing layout and ALL child widgets.  Nested QFormLayouts added
    // via dv->addLayout(pform) leave their row widgets as direct children of
    // m_effectDynWidget; iterating only top-level layout items misses them and
    // they repaint as ghost text on top of the new content.
    if (QLayout *old = m_effectDynWidget->layout())
    {
        QLayoutItem *item;
        while ((item = old->takeAt(0)) != nullptr)
        {
            if (item->widget()) delete item->widget();
            delete item;
        }
        delete old;
    }
    // Delete any widgets left behind by nested layouts.
    const auto orphans = m_effectDynWidget->findChildren<QWidget*>(
        QString(), Qt::FindDirectChildrenOnly);
    for (QWidget *w : orphans) delete w;

    // The Learn-range widgets (if any) were just deleted — abort any capture in
    // progress and drop the dangling pointers before we (maybe) rebuild them.
    if (m_learning)
        stopLearnRange(false);
    m_learnRangeButton = nullptr;
    m_learnRangeStatus = nullptr;

    QVBoxLayout *dv = new QVBoxLayout(m_effectDynWidget);
    QVBoxLayout *outerLayout = dv;          // dv moves onto each tab's page below
    dv->setContentsMargins(8, 8, 8, 8);     // room inside the tint
    dv->setSpacing(6);
    {
        // Several effects stacked in a look: neighbours alternate the tint.
        int nth = 0;
        if (m_contextScene != nullptr)
            for (quint32 pid : m_contextScene->palettes())
            {
                if (pid == m_paletteId)
                    break;
                const QLCPalette *o = m_doc->palette(pid);
                if (o != nullptr && o->type() == QLCPalette::Effect)
                    ++nth;
            }
        m_effectDynWidget->setProperty("tintAlt", nth % 2 == 1);
        m_effectDynWidget->update();
    }

    QLCPalette *p = m_doc->palette(m_paletteId);
    if (!p || p->type() != QLCPalette::Effect)
    {
        m_loading = false;
        return;
    }

    // The engine script comes from the PALETTE (a preset stamps it there); the
    // combo's current data may be a preset NAME, which is not a script name.
    QString scriptPath = p->scriptPath();
    qDebug() << "[LE-DIAG] palette scriptPath=" << scriptPath;
    if (!scriptPath.isEmpty() && !QFileInfo::exists(scriptPath)
        && m_doc->effectScriptRunner())
        scriptPath = m_doc->effectScriptRunner()->cache()->scriptPath(
            QFileInfo(scriptPath).completeBaseName());
    qDebug() << "[LE-DIAG] resolved scriptPath=" << scriptPath
             << "exists=" << QFileInfo::exists(scriptPath);

    if (scriptPath.isEmpty())
    {
        qDebug() << "[LE-DIAG] no scriptPath → showing placeholder";
        m_effectDescLabel->hide();
        m_effectNotesLabel->hide();
        m_effectTypesLabel->hide();
        dv->addWidget(new QLabel(tr("(pick an effect from the list to set it up)"), m_effectDynWidget));
        dv->addStretch(1);
        m_loading = false;
        return;
    }

    // Load the script to get meta (params, inputs, palettes)
    EffectScript tmpScript;
    const bool loaded = tmpScript.load(scriptPath);
    qDebug() << "[LE-DIAG] tmpScript.load(" << scriptPath << ") =" << loaded;
    if (!loaded)
    {
        m_effectDescLabel->hide();
        m_effectNotesLabel->hide();
        m_effectTypesLabel->hide();
        dv->addWidget(new QLabel(tr("Error loading generator — check the .js file."), m_effectDynWidget));
        dv->addStretch(1);
        m_effectBuildKey.clear();  // don't cache a failed build — retry on next selection
        m_loading = false;
        return;
    }

    /* What the effect IS -- its description, what it works with, its notes,
       which generator does the work, and what each setting means. Shown in
       the picker (where you choose) and behind the header's "?" (hover, or a
       window on a click), not over the settings while working WITH it. */
    {
        const QString desc  = tmpScript.description();
        const QString notes = tmpScript.notes();
        QMap<QString, QString> ftLabels;
        ftLabels["moving"]  = tr("Moving Head");
        ftLabels["rgb"]     = tr("RGB/LED Wash");
        ftLabels["dimmer"]  = tr("Dimmer");
        ftLabels["shutter"] = tr("Strobe/Shutter");
        ftLabels["matrix"]  = tr("Pixel matrix");
        ftLabels["floor"]   = tr("Floor lights under the subject");
        ftLabels["light"]   = tr("Any light, moving or fixed");
        QStringList human;
        for (const QString &t : tmpScript.fixtureTypes())
            human << ftLabels.value(t, t);
        const QString engine = tmpScript.name().isEmpty()
            ? QFileInfo(scriptPath).completeBaseName() : tmpScript.name();
        const QString preset = p->effectPreset();

        QString summary;
        if (!desc.isEmpty())
            summary += QStringLiteral("<p><i>%1</i></p>").arg(desc.toHtmlEscaped());
        if (!human.isEmpty())
            summary += tr("<p><b>Works with:</b> %1</p>").arg(human.join(", ").toHtmlEscaped());
        const QString generator = preset.isEmpty()
            ? tr("<p>Generator: <b>%1</b></p>").arg(engine.toHtmlEscaped())
            : tr("<p>Effect <b>%1</b> &nbsp;·&nbsp; generator: <b>%2</b></p>")
                  .arg(preset.toHtmlEscaped(), engine.toHtmlEscaped());
        const QString notesHtml = notes.isEmpty() ? QString()
            : QStringLiteral("<p>%1</p>").arg(notes.toHtmlEscaped().replace('\n', QLatin1String("<br>")));

        QString settings;
        for (const EffectScript::ParamDef &pd : tmpScript.paramDefs())
        {
            QString range;
            if (!pd.enumValues.isEmpty())
                range = pd.enumValues.join(QStringLiteral(" / "));
            else if (pd.type == QLatin1String("text"))
                range = tr("words (\"%1\")").arg(pd.defaultText);
            else if (pd.type == QLatin1String("image"))
                range = tr("a picture or animated GIF, kept in the show");
            else if (pd.type == QLatin1String("path"))
                range = tr("a drawn path");
            else
                range = tr("%1 to %2, default %3").arg(pd.min).arg(pd.max).arg(pd.defaultValue);
            settings += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td><td>%3</td></tr>")
                            .arg(pd.name.toHtmlEscaped(), pd.description.toHtmlEscaped(),
                                 range.toHtmlEscaped());
        }
        if (!settings.isEmpty())
            settings = tr("<p><b>Settings</b></p>") + QStringLiteral(
                "<table cellspacing=\"0\" cellpadding=\"3\">%1</table>").arg(settings);

        const QString name = m_effectScriptCombo->currentText().trimmed();
        m_effectSummaryHtml = summary + notesHtml;
        m_effectDetailsHtml = QStringLiteral("<h3>%1</h3>").arg(name.toHtmlEscaped())
                              + summary + generator + notesHtml + settings;
        m_effectInfoButton->setToolTip(QStringLiteral("<b>%1</b>").arg(name.toHtmlEscaped())
                                       + summary + generator
                                       + tr("<p><i>Click for every setting.</i></p>"));
        m_effectInfoButton->setVisible(true);
        if (m_effectPickerInfo != nullptr)
            m_effectPickerInfo->setHtml(m_effectDetailsHtml);
        if (m_effectDetails != nullptr && m_effectDetails->isVisible())
            showEffectDetails();                  // follow a new pick
    }

    /* Two tabs: Shape (what it looks like: colours, the script's own
       settings, spread) and Timing (how it runs: speed, Runs, At the end,
       Length), so Runs is not found by scrolling on a small screen. The
       tab kept is this session's, not the show's. */
    QTabWidget *effectTabs = new QTabWidget(m_effectDynWidget);
    effectTabs->setObjectName(QStringLiteral("effectTabs"));
    /* No document mode: macOS draws that kind of tab bar in its own colours,
       with #111111 words whatever the theme (QMacStyle::polish()). */
    QWidget *shapePage = new QWidget(effectTabs);
    shapePage->setObjectName(QStringLiteral("effectShapePage"));
    QWidget *timingPage = new QWidget(effectTabs);
    timingPage->setObjectName(QStringLiteral("effectTimingPage"));
    QVBoxLayout *shapeLayout = new QVBoxLayout(shapePage);
    shapeLayout->setContentsMargins(0, 6, 0, 0);
    shapeLayout->setSpacing(6);
    QVBoxLayout *timingLayout = new QVBoxLayout(timingPage);
    timingLayout->setContentsMargins(0, 6, 0, 0);
    timingLayout->setSpacing(6);
    effectTabs->addTab(shapePage, tr("Shape"));
    effectTabs->addTab(timingPage, tr("Timing"));
    effectTabs->setTabToolTip(0, tr("What it looks like: colours, the effect's own settings, spread."));
    effectTabs->setTabToolTip(1, tr("How it runs: speed, Runs (Loop, Once, N times), At the end, Length."));
    outerLayout->addWidget(effectTabs);
    effectTabs->setCurrentIndex(qBound(0, s_effectTab, 1));
    connect(effectTabs, &QTabWidget::currentChanged, this, [](int i) { s_effectTab = i; });
    dv = shapeLayout;

    // --- Palette bindings ---
    const QList<EffectScript::PaletteDef> &paldefs = tmpScript.paletteDefs();
    if (!paldefs.isEmpty())
    {
        QLabel *hdrP = new QLabel(tr("Palette Bindings"), m_effectDynWidget);
        { QFont bf = hdrP->font(); bf.setBold(true); hdrP->setFont(bf); }
        dv->addWidget(hdrP);

        // Explain the fallthrough behaviour so the programmer knows what unbound slots do.
        QLabel *hintP = new QLabel(
            tr("Drag color palettes from the palette list. "
               "Unbound slots fall through to the look's active palette set — "
               "colors are then distributed across fixtures automatically."),
            m_effectDynWidget);
        hintP->setWordWrap(true);
        AppUtil::setThemedText(hintP, QColor(), QStringLiteral("font-size: 10px;"));
        dv->addWidget(hintP);

        QFormLayout *pform = new QFormLayout();
        pform->setContentsMargins(0, 0, 0, 0);
        pform->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        const QMap<QString, quint32> &palBinds = p->effectPaletteBindings();

        for (const EffectScript::PaletteDef &pd : paldefs)
        {
            quint32 bound = palBinds.value(pd.name, QLCPalette::invalidId());

            // Slot name + type as the row label; description goes on the tooltip
            const QString rowLabel = pd.name;

            auto *zone = new PaletteDropZone(
                pd.name, m_doc,
                [this](const QString &slot, quint32 pid) {
                    QLCPalette *pal = m_doc->palette(m_paletteId);
                    if (!pal || pal->type() != QLCPalette::Effect) return;
                    if (pid == QLCPalette::invalidId())
                        pal->clearEffectPaletteBinding(slot);
                    else
                        pal->setEffectPaletteBinding(slot, pid);
                    m_doc->setModified();
                    emit paletteValueChanged(m_paletteId);
                },
                m_effectDynWidget);
            zone->setSlotType(QLCPalette::stringToType(pd.type));
            zone->setPaletteId(bound, /*suppressCallback=*/true);
            const QString tip = pd.description.isEmpty()
                                ? tr("Type: %1").arg(pd.type)
                                : QString("%1 (type: %2)").arg(pd.description).arg(pd.type);
            zone->setToolTip(tip);
            pform->addRow(rowLabel, zone);
        }
        dv->addLayout(pform);
    }

    // --- Follow spot: is it on, and is it following? ---
    if (ProgrammerController::isFollowSpotPalette(p) && m_doc->programmer() != nullptr)
    {
        QWidget *fsRow = new QWidget(m_effectDynWidget);
        fsRow->setObjectName(QStringLiteral("followSpotStatus"));
        QHBoxLayout *fsl = new QHBoxLayout(fsRow);
        fsl->setContentsMargins(0, 2, 0, 2);
        QLabel *dot = new QLabel(QStringLiteral("●"), fsRow);
        dot->setObjectName(QStringLiteral("followSpotLight"));
        QLabel *say = new QLabel(fsRow);
        say->setObjectName(QStringLiteral("followSpotText"));
        say->setWordWrap(true);
        fsl->addWidget(dot, 0, Qt::AlignTop);
        fsl->addWidget(say, 1);
        dv->addWidget(fsRow);
        ProgrammerController *pc = m_doc->programmer();
        const quint32 me = p->id();
        auto show = [pc, me, dot, say]() {
            const ProgrammerController::FollowSpotStatus st = pc->followSpotStatus();
            const bool mine = st.paletteId == me && st.state != ProgrammerController::FollowSpotStatus::Off;
            QString colour = QStringLiteral("#777");
            if (mine && st.state == ProgrammerController::FollowSpotStatus::Moving)
                colour = QStringLiteral("#3ec46d");
            else if (mine && st.state == ProgrammerController::FollowSpotStatus::Holding)
                colour = QStringLiteral("#e0a820");
            else if (mine)
                colour = QStringLiteral("#d9534f");
            dot->setStyleSheet(QStringLiteral("color: %1;").arg(colour));
            dot->setProperty("state", mine ? int(st.state) : int(ProgrammerController::FollowSpotStatus::Off));
            say->setText(mine ? pc->followSpotStatusText()
                              : LookEditor::tr("Not playing. Play this look, or the cue it is in, and move "
                                               "the stick to follow."));
        };
        show();
        connect(pc, &ProgrammerController::followSpotStatusChanged, say, show);
        connect(pc, &ProgrammerController::followSpotOperatorChanged, say, show);

        /* Where the operator stands (one setting, its presets): the stick
           is turned to it, so pushed up the subject goes the way they face.
           The controller's and the venue's, not this look's. */
        QWidget *opRow = new QWidget(m_effectDynWidget);
        opRow->setObjectName(QStringLiteral("followSpotOperator"));
        QFormLayout *opl = new QFormLayout(opRow);
        opl->setContentsMargins(0, 2, 0, 2);
        opl->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        opl->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        QLabel *opLabel = new QLabel(LookEditor::tr("Operator:"), opRow);
        QComboBox *where = new QComboBox(opRow);
        where->setObjectName(QStringLiteral("followSpotOperatorPreset"));
        for (FollowSpotOperator::Preset pr : FollowSpotOperator::presets())
            where->addItem(FollowSpotOperator::presetName(pr), int(pr));
        where->setToolTip(LookEditor::tr("Where the follow-spot operator stands. The stick is turned to "
                                         "face the way they do: pushed up, the subject goes away from "
                                         "them; right is their right."));
        QComboBox *facing = new QComboBox(opRow);
        facing->setObjectName(QStringLiteral("followSpotOperatorFacing"));
        for (int f = 0; f < 360; f += FollowSpotOperator::kStep)
            facing->addItem(FollowSpotOperator::facingName(f), f);
        facing->setToolTip(LookEditor::tr("Which way they face, seen from above. On the pad: hold the left "
                                          "stick click and push toward centre stage."));
        LengthSpinBox *eye = new LengthSpinBox(1.0, opRow);      // millimetres
        eye->setObjectName(QStringLiteral("followSpotOperatorEye"));
        eye->setRange(0.0, 30000.0);
        eye->setSingleStep(100.0);
        eye->setToolTip(LookEditor::tr("Their eye height above the stage floor: where the rig view's "
                                       "Operator view looks from.\n%1")
                            .arg(MeasurementUnits::lengthHelp(eye->unit())));
        QLabel *forWho = new QLabel(opRow);
        forWho->setObjectName(QStringLiteral("followSpotOperatorFor"));
        AppUtil::setThemedText(forWho);
        /* A row each, the fields as narrow as the pane: the editor pane is
           a third of a 1024-wide window. The lists show the whole names. */
        for (QComboBox *cb : { where, facing })
        {
            cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            cb->setMinimumContentsLength(6);
        }
        eye->setSizePolicy(QSizePolicy::Ignored, eye->sizePolicy().verticalPolicy());
        eye->setMinimumWidth(eye->fontMetrics().horizontalAdvance(QStringLiteral("00' 00 1/2\"")) + 30);
        forWho->setWordWrap(true);
        /* Which pad steers it is its jobs' (docs/design/CONTROLLER_JOBS.md):
           said here, with where they are set, and when no pad has it. */
        QLabel *jobs = new QLabel(opRow);
        jobs->setObjectName(QStringLiteral("followSpotJobs"));
        jobs->setWordWrap(true);
        AppUtil::setThemedText(jobs);
        opl->addRow(opLabel, where);
        opl->addRow(LookEditor::tr("Facing:"), facing);
        opl->addRow(LookEditor::tr("Eye:"), eye);
        opl->addRow(forWho);
        opl->addRow(jobs);
        dv->addWidget(opRow);

        auto fill = [pc, where, facing, eye, forWho, jobs]() {
            const FollowSpotOperator op = pc->followSpotOperator();
            const QSignalBlocker b1(where), b2(facing), b3(eye);
            where->setCurrentIndex(qMax(0, where->findData(int(op.preset))));
            facing->setCurrentIndex(qMax(0, facing->findData(op.facing)));
            eye->setValue(op.eyeMm);
            // A pad asleep or unplugged keeps its own (followSpotOperatorStick()).
            const QString stick = pc->followSpotOperatorStick();
            const QString venue = pc->venueCorrections() != nullptr ? pc->venueCorrections()->activeVenue()
                                                                    : QString();
            QString text = stick.isEmpty() ? LookEditor::tr("Any controller") : stick;
            if (!stick.isEmpty() && pc->followSpotStickName().isEmpty())
                text = LookEditor::tr("%1 (not connected)").arg(stick);
            if (!venue.isEmpty())
                text = LookEditor::tr("%1 in %2").arg(text, venue);
            forWho->setText(LookEditor::tr("For %1").arg(text));
            const QString pointer = LookEditor::tr("Which controller steers it: Connections \u25B8 right-click "
                                                 "the controller \u25B8 Test Controller and Jobs\u2026");
            const QString note = pc->followSpotJobNote();
            jobs->setText(note.isEmpty() ? pointer : note + QLatin1Char(' ') + pointer);
            // No pad has it: a quiet pointer; one that has: in full.
            if (note.isEmpty())
                AppUtil::setThemedText(jobs);
            else
                AppUtil::setThemedSheet(jobs, QString());
        };
        fill();
        connect(pc, &ProgrammerController::followSpotOperatorChanged, opRow, fill);
        connect(pc, &ProgrammerController::axisBindingChanged, opRow, fill);
        connect(where, QOverload<int>::of(&QComboBox::currentIndexChanged), opRow, [pc, where]() {
            // A preset is its place, its facing and a typical eye height.
            pc->setFollowSpotOperator(FollowSpotOperator::fromPreset(
                FollowSpotOperator::Preset(where->currentData().toInt())));
        });
        connect(facing, QOverload<int>::of(&QComboBox::currentIndexChanged), opRow, [pc, facing]() {
            FollowSpotOperator op = pc->followSpotOperator();
            op.facing = facing->currentData().toInt();
            pc->setFollowSpotOperator(op);
        });
        connect(eye, &QDoubleSpinBox::editingFinished, opRow, [pc, eye]() {
            FollowSpotOperator op = pc->followSpotOperator();
            op.eyeMm = int(std::lround(eye->value()));
            pc->setFollowSpotOperator(op);
        });
    }

    // --- Target bindings ---
    const QList<EffectScript::TargetDef> &tgtdefs = tmpScript.targetDefs();
    if (!tgtdefs.isEmpty())
    {
        const MonitorProperties *mp = m_doc->monitorProperties();
        QLabel *hdrT = new QLabel(tr("Target Bindings"), m_effectDynWidget);
        { QFont bf = hdrT->font(); bf.setBold(true); hdrT->setFont(bf); }
        dv->addWidget(hdrT);

        QFormLayout *tform = new QFormLayout();
        tform->setContentsMargins(0, 0, 0, 0);
        const QMap<QString, quint32> &tgtBinds = p->effectTargetBindings();

        for (const EffectScript::TargetDef &td : tgtdefs)
        {
            QComboBox *cb = new QComboBox(m_effectDynWidget);
            cb->addItem(td.none.isEmpty() ? tr("(none)") : td.none, QVariant(StageTarget::invalidId()));

            int selIdx = 0;
            quint32 bound = tgtBinds.value(td.name, StageTarget::invalidId());
            if (mp)
            {
                for (StageTarget *tgt : PerformerFill::pickable(m_doc, bound))
                {
                    cb->addItem(tgt->name(), tgt->id());
                    if (tgt->id() == bound) selIdx = cb->count() - 1;
                }
            }
            cb->setCurrentIndex(selIdx);
            cb->setToolTip(td.description);
            cb->setProperty("targetSlot", td.name);
            connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
                    this, &LookEditor::slotEffectTargetBindingChanged);
            tform->addRow(td.label.isEmpty() ? td.name : td.label, cb);
        }
        dv->addLayout(tform);
    }

    // On a speed master (its own choice, else its look's), the effect's time
    // counts the master's beats: "speed"/"rate" read as cycles per beat.
    int speedChoice = int(p->effectParamValues().value(QStringLiteral("__speedMaster"),
                                                       SpeedMasters::Inherit));
    const int lookSpeed = m_contextScene != nullptr ? m_contextScene->speedMaster()
                                                    : int(SpeedMasters::Inherit);
    const int effectiveSpeed = speedChoice != SpeedMasters::Inherit ? speedChoice : lookSpeed;
    m_effectSpeed = effectiveSpeed;
    const bool onMaster = SpeedMasters::isMaster(effectiveSpeed)
                          || effectiveSpeed == SpeedMasters::MainClock;

    // The host spread, when on, stands in for the script's own spread params.
    const SpreadLayer::Settings hostSpread = SpreadLayer::fromParams(p->effectParamValues());
    const QStringList supersededBySpread = tmpScript.takesHostSpread() && hostSpread.isActive()
                                           ? tmpScript.hostSpreadParams() : QStringList();

    m_colourSource = new QLabel(m_effectDynWidget);
    m_colourSource->setObjectName(QStringLiteral("effectColourSource"));
    m_colourSource->setWordWrap(true);
    m_colourSource->setToolTip(tr("Which colours this effect plays: the Colour looks under it, else the look's own, else its own."));
    dv->addWidget(m_colourSource);
    refreshColourSource();

    // --- Parameters ---
    const QList<EffectScript::ParamDef> &pdefs = tmpScript.paramDefs();
    if (!pdefs.isEmpty())
    {
        QLabel *hdr = new QLabel(tr("Parameters"), m_effectDynWidget);
        { QFont bf = hdr->font(); bf.setBold(true); hdr->setFont(bf); }
        dv->addWidget(hdr);

        QFormLayout *form = new QFormLayout();
        form->setContentsMargins(0, 0, 0, 0);
        /* The pane beside the list is narrow (UX-34): a row that doesn't fit
           beside its name goes under it, never off the side. */
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        for (const EffectScript::ParamDef &pd : pdefs)
        {
            if (supersededBySpread.contains(pd.name))
                continue;
            double cur = p->effectParamValues().value(pd.name, pd.defaultValue);

            if (pd.type == QLatin1String("path"))
            {
                // XY drawn path param → PathDrawWidget
                PathDrawWidget *pdw = new PathDrawWidget(m_effectDynWidget);
                const QString existing = p->effectStringParam(pd.name);
                if (!existing.isEmpty())
                    pdw->setPath(existing);
                const QString paramName = pd.name;
                connect(pdw, &PathDrawWidget::pathChanged,
                        this, [this, paramName](const QString &json) {
                    QLCPalette *pp = m_doc->palette(m_paletteId);
                    if (!pp) return;
                    pp->setEffectStringParam(paramName, json);
                    m_doc->setModified();
                    emit paletteValueChanged(m_paletteId);
                });
                form->addRow(paramRowLabel(pd), pdw);
            }
            else if (pd.type == QLatin1String("text"))
            {
                // Words for the effect to show → a line to type them in; taken
                // as they are typed, so the rig shows them as they are.
                QLineEdit *le = new QLineEdit(m_effectDynWidget);
                const QString existing = p->effectStringParams().contains(pd.name)
                                         ? p->effectStringParam(pd.name) : pd.defaultText;
                le->setText(existing);
                le->setToolTip(pd.description);
                le->setObjectName(QStringLiteral("effectText_") + pd.name);
                const QString paramName = pd.name;
                connect(le, &QLineEdit::textChanged,
                        this, [this, paramName](const QString &text) {
                    QLCPalette *pp = m_doc->palette(m_paletteId);
                    if (!pp) return;
                    pp->setEffectStringParam(paramName, text);
                    m_doc->setModified();
                    emit paletteValueChanged(m_paletteId);
                });
                form->addRow(paramRowLabel(pd), le);
            }
            else if (pd.type == QLatin1String("image"))
            {
                // A picture or GIF, kept in the show (MatrixImage): what it
                // is, and buttons to choose one or let it go.
                QWidget *row = new QWidget(m_effectDynWidget);
                row->setObjectName(QStringLiteral("effectImage_") + pd.name);
                QVBoxLayout *rv = new QVBoxLayout(row);
                rv->setContentsMargins(0, 0, 0, 0);
                rv->setSpacing(2);
                QLabel *what = new QLabel(row);
                what->setObjectName(QStringLiteral("effectImageLabel_") + pd.name);
                what->setWordWrap(true);
                what->setToolTip(pd.description);
                QHBoxLayout *bh = new QHBoxLayout();
                bh->setContentsMargins(0, 0, 0, 0);
                QPushButton *choose = new QPushButton(tr("Choose…"), row);
                choose->setObjectName(QStringLiteral("effectImageChoose_") + pd.name);
                choose->setToolTip(tr("A picture or animated GIF, up to %1 KB; it is kept in the show")
                                       .arg(MatrixImage::kMaxFileBytes / 1024));
                QPushButton *clear = new QPushButton(tr("Clear"), row);
                clear->setObjectName(QStringLiteral("effectImageClear_") + pd.name);
                bh->addWidget(choose);
                bh->addWidget(clear);
                bh->addStretch(1);
                rv->addWidget(what);
                rv->addLayout(bh);

                const QString paramName = pd.name;
                auto show = [what, clear](const QString &value) {
                    const QString line = MatrixImage::describe(value);
                    what->setText(line.isEmpty()
                                  ? tr("No picture yet: it shows a beating heart in the look's colour.")
                                  : line);
                    clear->setEnabled(!line.isEmpty());
                };
                show(p->effectStringParam(pd.name));
                auto store = [this, paramName, show](const QString &value) {
                    QLCPalette *pp = m_doc->palette(m_paletteId);
                    if (!pp) return;
                    pp->setEffectStringParam(paramName, value);
                    m_doc->setModified();
                    emit paletteValueChanged(m_paletteId);
                    show(value);
                };
                connect(clear, &QPushButton::clicked, this, [store]() { store(QString()); });
                connect(choose, &QPushButton::clicked, this, [this, store]() {
                    QStringList globs;
                    for (const QByteArray &fmt : QImageReader::supportedImageFormats())
                        globs << QStringLiteral("*.") + QString::fromLatin1(fmt);
                    const QString path = QFileDialog::getOpenFileName(
                        this, tr("Choose a picture or GIF"), QString(),
                        tr("Pictures (%1);;All files (*)").arg(globs.join(QLatin1Char(' '))));
                    if (path.isEmpty())
                        return;
                    QString why;
                    const QString value = MatrixImage::fromFile(path, &why);
                    if (value.isEmpty())
                    {
                        QMessageBox::warning(this, tr("Choose a picture"), why);
                        return;
                    }
                    store(value);
                });
                form->addRow(paramRowLabel(pd), row);
            }
            else if (pd.type == QLatin1String("direction"))
            {
                // Gradient-direction param → visual compass that previews the
                // look's two colours along the chosen angle.
                GradientDirectionWidget *gdw = new GradientDirectionWidget(m_effectDynWidget);
                gdw->setAngle(cur);

                // Resolve ALL the look's Colour palettes (precedence order) so
                // the preview shows the real multi-stop gradient.
                QList<QColor> stops;
                if (m_contextScene != NULL)
                {
                    foreach (quint32 pid, m_contextScene->palettes())
                    {
                        QLCPalette *lp = m_doc->palette(pid);
                        if (lp != NULL && lp->type() == QLCPalette::Color)
                            stops << lp->colorValue();
                    }
                }
                if (stops.size() >= 2)
                    gdw->setStops(stops);
                else
                    gdw->setColors(QColor(255, 0, 0), QColor(0, 0, 255));

                const QString paramName = pd.name;
                connect(gdw, &GradientDirectionWidget::angleChanged,
                        this, [this, paramName](double deg) {
                    QLCPalette *pp = m_doc->palette(m_paletteId);
                    if (!pp) return;
                    pp->setEffectParamValue(paramName, deg);
                    m_doc->setModified();
                    emit paletteValueChanged(m_paletteId);
                });
                form->addRow(paramRowLabel(pd), gdw);
            }
            else if (pd.name == QLatin1String("midiSource"))
            {
                // MIDI source → a dropdown of the ACTUAL patched input devices by
                // name (not an opaque universe number). Value stored = the 1-based
                // universe the effect reads via data.midi.universes[n]; 0 = any.
                QComboBox *cb = new QComboBox(m_effectDynWidget);
                cb->addItem(tr("Any MIDI source (merged)"), 0);
                InputOutputMap *iom = m_doc->inputOutputMap();
                if (iom != NULL)
                {
                    for (quint32 u = 0; u < iom->universesCount(); u++)
                    {
                        InputPatch *ip = iom->inputPatch(u);
                        if (ip == NULL || ip->inputName().isEmpty())
                            continue;
                        // e.g. "Universe 9 — Launchkey MK4 49"
                        cb->addItem(tr("Universe %1 — %2").arg(u + 1).arg(ip->inputName()),
                                    int(u + 1));
                    }
                }
                const int want = int(cur);
                int sel = cb->findData(want);
                if (sel < 0)   // stored universe no longer patched → keep the number visible
                {
                    if (want > 0)
                        cb->addItem(tr("Universe %1 (not connected)").arg(want), want);
                    sel = qMax(0, cb->findData(want));
                }
                cb->setCurrentIndex(sel);
                cb->setToolTip(pd.description);
                const QString paramName = pd.name;
                connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
                        this, [this, cb, paramName](int) {
                    if (m_loading) return;
                    QLCPalette *pp = m_doc->palette(m_paletteId);
                    if (!pp || pp->type() != QLCPalette::Effect) return;
                    pp->setEffectParamValue(paramName, double(cb->currentData().toInt()));
                    m_doc->setModified();
                    emit paletteValueChanged(m_paletteId);
                });
                form->addRow(paramRowLabel(pd), cb);
            }
            else if (pd.name == QLatin1String("palette")
                     && pd.description.startsWith(QLatin1String("Palette (WLED")))
            {
                /* A WLED colour palette: its name with the strip of colours it
                   would use, from the device's own (kept) or WLED's built-ins.
                   Palettes that read the effect's colours 1-3 show the look's. */
                QList<quint32> fids;
                if (m_contextScene != nullptr)
                {
                    fids = m_contextScene->fixtures();
                    foreach (quint32 gid, m_contextScene->fixtureGroups())
                        if (FixtureGroup *g = m_doc->fixtureGroup(gid))
                        {
                            fids << g->fixtureList();
                        }
                }
                QRgb slot[3] = { qRgb(0xFF, 0xAA, 0x00), qRgb(0, 0, 0), qRgb(0, 0, 0) };   // WLED's own
                if (m_contextScene != nullptr)
                {
                    QList<QColor> use;
                    double dim = 1.0;
                    EffectInstance::sceneLookColours(m_doc, m_contextScene->id(), m_paletteId, use, dim);
                    for (int k = 0; k < 3 && k < use.size(); ++k)
                        slot[k] = use.at(k).rgb();
                }
                QComboBox *cb = new QComboBox(m_effectDynWidget);
                cb->setObjectName(QStringLiteral("effectParam_") + pd.name);
                cb->setMaxVisibleItems(16);
                WledPaletteStrips::fill(cb, WledPaletteStrips::forFixtures(m_doc, fids),
                                        slot[0], slot[1], slot[2]);
                cb->setCurrentIndex(qBound(0, int(cur), cb->count() - 1));
                cb->setToolTip(pd.description);
                cb->setProperty("paramName", pd.name);
                connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
                        this, &LookEditor::slotEffectEnumParamChanged);
                form->addRow(paramRowLabel(pd), cb);
            }
            else if (!pd.enumValues.isEmpty())
            {
                // Enum param → dropdown
                QComboBox *cb = new QComboBox(m_effectDynWidget);
                cb->setObjectName(QStringLiteral("effectParam_") + pd.name);
                cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
                cb->setMinimumContentsLength(10);
                for (const QString &v : pd.enumValues)
                    cb->addItem(v);
                int idx = qBound(0, int(cur), cb->count() - 1);
                cb->setCurrentIndex(idx);
                cb->setToolTip(pd.description);
                cb->setProperty("paramName", pd.name);
                connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
                        this, &LookEditor::slotEffectEnumParamChanged);
                form->addRow(paramRowLabel(pd), cb);
                if (pd.enumValues.size() == 2 && pd.enumValues.at(1) == QLatin1String("Front and Behind"))
                {
                    /* Front and Behind plays the Colour looks under the effect,
                       first then second: said here, with a swatch for each. */
                    QWidget *sw = new QWidget(m_effectDynWidget);
                    sw->setObjectName(QStringLiteral("effectColourSwatches"));
                    QHBoxLayout *sl = new QHBoxLayout(sw);
                    sl->setContentsMargins(0, 0, 0, 0);
                    for (int i = 0; i < 2; ++i)
                    {
                        QPushButton *b = new QPushButton(sw);
                        b->setObjectName(i == 0 ? QStringLiteral("effectColourFront")
                                                : QStringLiteral("effectColourBehind"));
                        b->setFlat(false);
                        connect(b, &QPushButton::clicked, this, [this, i]() { pickEffectColour(i); });
                        sl->addWidget(b);
                        m_colourSwatch[i] = b;
                    }
                    sl->addStretch(1);
                    m_colourField = sw;
                    form->addRow(tr("Colours from"), sw);
                    refreshColourSwatches();
                }
            }
            else
            {
                // Scalar param → slider
                QWidget *row = new QWidget(m_effectDynWidget);
                QHBoxLayout *rl = new QHBoxLayout(row);
                rl->setContentsMargins(0, 0, 0, 0);

                QSlider *sl = new QSlider(Qt::Horizontal, row);
                sl->setRange(0, 1000);
                // Render NON-natively (Qt stylesheet, not QMacStyle). On macOS the
                // native QSlider draws through a single shared NSSlider cell; while
                // one slider is dragged and the panel repaints rapidly, the sibling
                // sliders redraw from that shared cell and show the DRAGGED value —
                // every handle (and fill) tracks the slider being moved even though
                // their own values never change. A stylesheet forces each slider to
                // paint from its own value, eliminating the shared-cell artifact.
                sl->setStyleSheet(
                    "QSlider::groove:horizontal{height:4px;background:#4a4a4a;border-radius:2px;}"
                    "QSlider::sub-page:horizontal{background:#2f7fd1;border-radius:2px;}"
                    "QSlider::add-page:horizontal{background:#4a4a4a;border-radius:2px;}"
                    "QSlider::handle:horizontal{width:13px;margin:-6px 0;border-radius:6px;background:#e0e0e0;}");
                int slVal = (pd.max > pd.min)
                            ? int((cur - pd.min) / (pd.max - pd.min) * 1000) : 0;
                sl->setValue(qBound(0, slVal, 1000));
                sl->setProperty("paramName", pd.name);
                sl->setProperty("paramMin",  pd.min);
                sl->setProperty("paramMax",  pd.max);
                sl->setToolTip(pd.description);
                rl->addWidget(sl, 1);

                /* The number beside it is a field: click it and type an exact
                   value, in the param's own units and range (the slider only
                   gets as close as its thousand steps). FIXED width (not
                   minimum): the number changes width as it's dragged ("6.90"
                   -> "11.30"); with only a minimum width that relayouts the
                   row's QFormLayout every tick and repaints the sibling
                   sliders -- on macOS those then render a stale handle. */
                /* A length ("unit": "cm") shows and takes the unit Settings ->
                   Units picks -- 5' 7" with feet -- and is kept in cm. */
                const bool isLength = pd.unit == QLatin1String("cm");   // units-ok: a script's declared unit
                /* A speed ("unit": "cm/s", the follow spot's Top Speed): a
                   length a second in the same unit -- 6 ft/s with feet. */
                const bool isSpeed = pd.unit == QLatin1String("cm/s");  // units-ok: a script's declared unit
                QDoubleSpinBox *val = isLength ? new LengthSpinBox(10.0, row)
                                    : isSpeed ? new SpeedSpinBox(0.01, row) : new QDoubleSpinBox(row);
                val->setObjectName(QStringLiteral("effectParam_") + pd.name);
                val->setButtonSymbols(QAbstractSpinBox::NoButtons);
                val->setKeyboardTracking(false);     // on Enter / leaving it, not per key
                val->setDecimals(isLength || isSpeed ? 2 : pd.max - pd.min <= 2.0 ? 3 : 2);
                if (pd.max > pd.min)
                    val->setRange(pd.min, pd.max);
                else
                    val->setRange(-1.0e6, 1.0e6);
                val->setValue(cur);
                val->setFixedWidth(isLength || isSpeed ? 78 : 64);
                if (pd.unit == QLatin1String("%"))
                {
                    val->setDecimals(0);
                    val->setSuffix(QStringLiteral("%"));
                }
                else if (pd.unit == QString(QChar(0x00B0)))    // an angle (the follow spot's Beam Angle)
                {
                    val->setDecimals(1);
                    val->setSuffix(QString(QChar(0x00B0)));
                }
                val->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
                if (isLength)
                {
                    const MeasurementUnits::LengthUnit u = static_cast<LengthSpinBox *>(val)->unit();
                    val->setToolTip(tr("%1 -- from %2 to %3. %4")
                                        .arg(pd.description,
                                             MeasurementUnits::formatLength(pd.min * 10.0, u),
                                             MeasurementUnits::formatLength(pd.max * 10.0, u),
                                             MeasurementUnits::lengthHelp(u)));
                }
                else if (isSpeed)
                {
                    const MeasurementUnits::LengthUnit u = static_cast<SpeedSpinBox *>(val)->unit();
                    val->setToolTip(tr("%1 -- from %2 to %3.")
                                        .arg(pd.description,
                                             MeasurementUnits::formatSpeed(pd.min / 100.0, u),
                                             MeasurementUnits::formatSpeed(pd.max / 100.0, u)));
                }
                else
                    val->setToolTip(pd.max > pd.min
                                    ? tr("%1 -- type a value from %2 to %3")
                                          .arg(pd.description, QString::number(pd.min), QString::number(pd.max))
                                    : pd.description);
                sl->setProperty("valueLabel", QVariant::fromValue((QObject*)val));
                rl->addWidget(val);
                const QString valName = pd.name;
                connect(val, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                        this, [this, valName](double v) {
                    if (m_loading) return;
                    QLCPalette *pp = m_doc->palette(m_paletteId);
                    if (!pp || pp->type() != QLCPalette::Effect) return;
                    pp->setEffectParamValue(valName, v);
                    syncEffectParamWidgets(valName, v);
                    m_doc->setModified();
                    emit paletteValueChanged(m_paletteId);
                });

                connect(sl, SIGNAL(valueChanged(int)), this, SLOT(slotEffectParamChanged(int)));
                const bool perBeat = onMaster && (pd.name == QLatin1String("speed")
                                                  || pd.name == QLatin1String("rate"));
                if (perBeat)
                    sl->setToolTip(tr("Cycles per beat of %1: 1 = one a beat, 0.25 = one a bar.")
                                       .arg(m_doc->speedMasters()->assignmentName(effectiveSpeed)));
                const QString label = paramRowLabel(pd);
                form->addRow(perBeat ? tr("%1 (per beat)").arg(label) : label, row);
                if (!pd.warning.isEmpty())
                {
                    QLabel *warn = new QLabel(pd.warning, m_effectDynWidget);
                    warn->setObjectName(QStringLiteral("effectWarn_") + pd.name);
                    warn->setWordWrap(true);
                    form->addRow(QString(), warn);
                }
            }
        }
        // A narrow pane: the slider and its number go under the label, not past the edge.
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        dv->addLayout(form);
        // Each row's field by its param (its own or its child's objectName,
        // "effectParam_<name>"), for updateEffectParamActivity().
        m_shownParamDefs = pdefs;
        m_paramFields.clear();
        m_paramForm = form;
        for (int r = 0; r < form->rowCount(); ++r)
        {
            QLayoutItem *item = form->itemAt(r, QFormLayout::FieldRole);
            QWidget *field = item != nullptr ? item->widget() : nullptr;
            if (field == nullptr)
                continue;
            QString name = field->objectName();
            if (!name.startsWith(QLatin1String("effectParam_")))
            {
                const QList<QWidget *> inner = field->findChildren<QWidget *>(QRegularExpression(QStringLiteral("^effectParam_")));
                if (!inner.isEmpty())
                    name = inner.first()->objectName();
            }
            if (name.startsWith(QLatin1String("effectParam_")))
                m_paramFields.insert(name.mid(12), field);
        }
        updateEffectParamActivity();
        refreshColourSource();

        // "Learn range" — offered when the script has both note-range params.
        // Plays live: click, play your lowest & highest key, click again to lock.
        // Writes noteLow/noteHigh into the palette (persisted) and switches
        // autoRange to Manual so the learned range is actually used.
        bool hasLo = false, hasHi = false, hasAuto = false;
        for (const EffectScript::ParamDef &pd : pdefs)
        {
            if (pd.name == QLatin1String("noteLow"))  hasLo = true;
            if (pd.name == QLatin1String("noteHigh")) hasHi = true;
            if (pd.name == QLatin1String("autoRange")) hasAuto = true;
        }
        if (hasLo && hasHi)
        {
            m_learnLoParam = QStringLiteral("noteLow");
            m_learnHiParam = QStringLiteral("noteHigh");
            m_learnHasAutoRange = hasAuto;

            QWidget *lrow = new QWidget(m_effectDynWidget);
            QHBoxLayout *ll = new QHBoxLayout(lrow);
            ll->setContentsMargins(0, 2, 0, 0);
            m_learnRangeButton = new QPushButton(tr("Learn Range…"), lrow);
            m_learnRangeButton->setToolTip(
                tr("Click, then play your lowest and highest key on the controller; "
                   "click again to lock the range in. Uses the selected MIDI source."));
            connect(m_learnRangeButton, &QPushButton::clicked,
                    this, &LookEditor::slotLearnRangeClicked);
            ll->addWidget(m_learnRangeButton);
            m_learnRangeStatus = new QLabel(lrow);
            AppUtil::setThemedText(m_learnRangeStatus, QColor(), QStringLiteral("font-style: italic;"));
            ll->addWidget(m_learnRangeStatus, 1);
            dv->addWidget(lrow);
        }
        else
        {
            m_learnLoParam.clear();
            m_learnHiParam.clear();
        }
    }

    // --- Spread (per look) ---
    // How the effect's cycle is spread across its heads, worked out by the host
    // (docs/design/SPEED_SPREAD_DESIGN.md, S3) for any effect that takes it.
    if (tmpScript.takesHostSpread())
    {
        QLabel *hdr = new QLabel(tr("Spread"), m_effectDynWidget);
        { QFont bf = hdr->font(); bf.setBold(true); hdr->setFont(bf); }
        dv->addWidget(hdr);
        QWidget *row = new QWidget(m_effectDynWidget);
        row->setObjectName(QStringLiteral("effectSpread"));
        QHBoxLayout *rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 0, 0);

        QDoubleSpinBox *amount = new QDoubleSpinBox(row);
        amount->setObjectName(QStringLiteral("spreadAmount"));
        amount->setRange(0.0, 8.0);
        amount->setSingleStep(0.25);
        amount->setDecimals(2);
        amount->setSuffix(tr(" cycles"));
        amount->setSpecialValueText(tr("its own"));
        amount->setValue(hostSpread.amount);
        amount->setToolTip(tr("How far the effect's cycle runs across its heads: 1 = one full "
                              "wave across them, 0.5 = half, 0 = the effect's own spread."));
        QComboBox *axis = new QComboBox(row);
        axis->setObjectName(QStringLiteral("spreadAxis"));
        axis->addItems({ tr("In look order"), tr("Across columns"), tr("Down rows"),
                         tr("Stage left to right"), tr("Front to back"), tr("By height"),
                         tr("Out from the target"), tr("Around the target") });
        axis->setCurrentIndex(int(hostSpread.axis));
        axis->setToolTip(tr("What the heads are put in order by: the look's list, the head "
                            "layout's columns or rows, where they stand on stage, or how far "
                            "out from / which way round the look's Aim target (a ripple, a "
                            "sweep). Heads at the same place share a phase."));
        QComboBox *dir = new QComboBox(row);
        dir->setObjectName(QStringLiteral("spreadDirection"));
        dir->addItems({ tr("Forward"), tr("Reverse"), tr("Centre out"), tr("Ends in") });
        /* The names are the way the wave is seen to run; what a show stores
           is the way the phases are dealt, which most scripts play from the
           other end (SpreadLayer::turned()). A spread that was never set
           starts Forward. */
        const SpreadLayer::Leads leads = tmpScript.spreadLeads();
        const bool neverSet = !hostSpread.isActive()
            && !p->effectParamValues().contains(SpreadLayer::paramName("Direction"));
        dir->setCurrentIndex(int(neverSet ? SpreadLayer::Forward
                                          : SpreadLayer::turned(hostSpread.direction, hostSpread.axis,
                                                                hostSpread.wings, leads)));
        dir->setToolTip(tr("Which way the effect runs across the heads. Forward is the way the "
                           "order beside it is named: the first head to the last, stage left to "
                           "right, from the top down, out from the target. Centre out starts in "
                           "the middle, Ends in at both ends."));
        QSpinBox *wings = new QSpinBox(row);
        wings->setObjectName(QStringLiteral("spreadWings"));
        wings->setRange(1, 8);
        wings->setPrefix(tr("wings "));
        wings->setValue(hostSpread.wings);
        wings->setToolTip(tr("Split the heads into mirrored parts, each running the spread"));
        QSpinBox *blocks = new QSpinBox(row);
        blocks->setObjectName(QStringLiteral("spreadBlocks"));
        blocks->setRange(1, 32);
        blocks->setPrefix(tr("blocks of "));
        blocks->setValue(hostSpread.blocks);
        blocks->setToolTip(tr("Neighbouring heads that share a phase"));
        for (QWidget *w : { (QWidget *)axis, (QWidget *)dir, (QWidget *)wings, (QWidget *)blocks })
            w->setEnabled(hostSpread.isActive());

        auto store = [this, amount, axis, dir, wings, blocks, leads]() {
            if (m_loading) return;
            QLCPalette *pp = m_doc->palette(m_paletteId);
            if (!pp || pp->type() != QLCPalette::Effect) return;
            const bool wasOn = SpreadLayer::fromParams(pp->effectParamValues()).isActive();
            pp->setEffectParamValue(SpreadLayer::paramName("Amount"), amount->value());
            pp->setEffectParamValue(SpreadLayer::paramName("Axis"), axis->currentIndex());
            pp->setEffectParamValue(SpreadLayer::paramName("Direction"),
                                    SpreadLayer::turned(SpreadLayer::Direction(dir->currentIndex()),
                                                        SpreadLayer::Axis(axis->currentIndex()),
                                                        wings->value(), leads));
            pp->setEffectParamValue(SpreadLayer::paramName("Wings"), wings->value());
            pp->setEffectParamValue(SpreadLayer::paramName("Blocks"), blocks->value());
            m_doc->setModified();
            emit paletteValueChanged(m_paletteId);
            // Turned on or off: the script's own spread shows or hides.
            if (wasOn != (amount->value() != 0))
                QTimer::singleShot(0, this, &LookEditor::rebuildEffectDynWidget);
        };
        connect(amount, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [store](double) { store(); });
        connect(axis, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [store](int) { store(); });
        connect(dir, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [store](int) { store(); });
        connect(wings, QOverload<int>::of(&QSpinBox::valueChanged), this, [store](int) { store(); });
        connect(blocks, QOverload<int>::of(&QSpinBox::valueChanged), this, [store](int) { store(); });
        rl->addWidget(amount);
        rl->addWidget(axis);
        rl->addWidget(dir);
        rl->addWidget(wings);
        rl->addWidget(blocks);
        rl->addStretch(1);
        dv->addWidget(row);

        // The spread, seen: the look's heads coloured by phase.
        if (m_contextScene != nullptr)
        {
            SpreadPreview *preview = new SpreadPreview(m_doc, m_contextScene->id(), m_paletteId,
                                                       m_effectDynWidget);
            preview->setVisible(hostSpread.isActive());
            dv->addWidget(preview);
            connect(this, &LookEditor::paletteValueChanged, preview, [preview](quint32) {
                preview->refresh();
            });
            connect(amount, QOverload<double>::of(&QDoubleSpinBox::valueChanged), preview,
                    [preview](double v) { preview->setVisible(v != 0); });
        }
    }

    dv = timingLayout;

    // --- Speed master (per look) ---
    // What the effect's time runs on (docs/design/SPEED_SPREAD_DESIGN.md, S2): the look's
    // choice (which a chase step, chase or collection may hand down), its own
    // speed, the main beat clock, or a speed master.
    {
        /* Speed over Own speed, each with its name beside it: side by side
           they ran off a narrow pane (UX-34). */
        QWidget *row = new QWidget(m_effectDynWidget);
        QGridLayout *rl = new QGridLayout(row);
        rl->setContentsMargins(0, 6, 0, 0);
        rl->addWidget(new QLabel(tr("Speed:"), row), 0, 0);
        QComboBox *cb = new QComboBox(row);
        cb->setObjectName(QStringLiteral("effectSpeedMaster"));
        cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        cb->setMinimumContentsLength(12);
        SpeedMasters *sm = m_doc->speedMasters();
        /* UX-36: short enough to read on the row, whatever width it gets;
           the whole sentence is on hover. */
        cb->addItem(lookSpeed == SpeedMasters::Inherit
                        ? tr("As the look")
                        : tr("As the look (%1)").arg(sm->assignmentName(lookSpeed)),
                    int(SpeedMasters::Inherit));
        cb->setItemData(0, lookSpeed == SpeedMasters::Inherit
                               ? tr("As the look: its own speed, unless a chase sets one")
                               : tr("As the look: %1").arg(sm->assignmentName(lookSpeed)),
                        Qt::ToolTipRole);
        cb->addItem(sm->assignmentName(SpeedMasters::Free), int(SpeedMasters::Free));
        cb->addItem(sm->assignmentName(SpeedMasters::MainClock), int(SpeedMasters::MainClock));
        for (int i = 0; i < m_doc->speedMasters()->count(); ++i)
            cb->addItem(sm->name(i), SpeedMasters::Master1 + i);
        cb->setCurrentIndex(qMax(0, cb->findData(speedChoice)));
        cb->setToolTip(tr("What this effect's speed follows. On the main clock or a speed "
                          "master its speed counts in cycles per beat and it stays on the beat; "
                          "a master's tap, rate and pause move it."));
        connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this, cb](int) {
            if (m_loading) return;
            QLCPalette *pp = m_doc->palette(m_paletteId);
            if (!pp || pp->type() != QLCPalette::Effect) return;
            pp->setEffectParamValue(QStringLiteral("__speedMaster"), cb->currentData().toInt());
            m_doc->setModified();
            emit paletteValueChanged(m_paletteId);
            // Relabel the speed for beats or seconds (not from inside the
            // combo's own signal: the rebuild deletes it).
            QTimer::singleShot(0, this, &LookEditor::rebuildEffectDynWidget);
        });
        rl->addWidget(cb, 0, 1);
        rl->setColumnStretch(1, 1);
        // Own speed (off a master): how fast the effect runs, ×1 as made.
        // Every effect has one, also those with no speed setting of their
        // own ("when selecting own speed on an effect there should be a
        // setting for it").
        if (!onMaster)
        {
            QLabel *ownLabel = new QLabel(tr("Own speed:"), row);
            QDoubleSpinBox *own = new QDoubleSpinBox(row);
            own->setObjectName(QStringLiteral("effectOwnRate"));
            own->setRange(0.05, 20.0);
            own->setDecimals(2);
            own->setSingleStep(0.1);
            own->setPrefix(QStringLiteral("×"));
            own->setValue(p->effectParamValues().value(QStringLiteral("__ownRate"), 1.0));
            own->setToolTip(tr("How fast this effect runs on its own speed: ×1 as made, ×2 twice "
                               "as fast, ×0.5 half. It multiplies the effect's own speed setting, "
                               "if it has one. On the main clock or a speed master, the master "
                               "sets the pace instead."));
            ownLabel->setBuddy(own);
            connect(own, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                    this, [this](double v) {
                if (m_loading) return;
                QLCPalette *pp = m_doc->palette(m_paletteId);
                if (!pp || pp->type() != QLCPalette::Effect) return;
                pp->setEffectParamValue(QStringLiteral("__ownRate"), v);
                syncEffectCycleLength();
                m_doc->setModified();
                emit paletteValueChanged(m_paletteId);
            });
            rl->addWidget(ownLabel, 1, 0);
            rl->addWidget(own, 1, 1, Qt::AlignLeft);
        }
        dv->addWidget(row);
    }

    // --- How it runs: Loop | Once | N times, and what it leaves at the end ---
    // Any effect, not only a script that declares itself a one-shot (that one
    // just starts on Once). One run lasts the cue / chase step (auto) or a set
    // time. Kept on the look (EffectRuns), so it is per effect, per look.
    {
        const QMap<QString, double> pv = p->effectParamValues();
        const EffectRuns::Settings rs = EffectRuns::resolve(pv, tmpScript.isOneShot(),
                                                            tmpScript.onFinish() == QLatin1String("release"));
        QWidget *row = new QWidget(m_effectDynWidget);
        row->setObjectName(QStringLiteral("effectRunsRow"));
        QGridLayout *rl = new QGridLayout(row);
        rl->setContentsMargins(0, 6, 0, 0);
        rl->addWidget(new QLabel(tr("Runs:"), row), 0, 0);
        QComboBox *runs = new QComboBox(row);
        runs->setObjectName(QStringLiteral("effectRuns"));
        runs->addItem(tr("Loop"));
        runs->addItem(tr("Once"));
        runs->addItem(tr("N times"));
        runs->setToolTip(tr("Loop: it plays for as long as the look does. Once, or a number of times: "
                            "it plays that many runs, then holds its last frame or lets go."));
        QSpinBox *count = new QSpinBox(row);
        count->setObjectName(QStringLiteral("effectRunsCount"));
        count->setRange(2, EffectRuns::kMaxRuns);
        count->setSuffix(tr(" times"));
        count->setValue(qMax(2, rs.runs));
        runs->setCurrentIndex(rs.loops() ? 0 : rs.runs == 1 ? 1 : 2);
        count->setVisible(rs.runs >= 2);
        QHBoxLayout *runsBox = new QHBoxLayout;
        runsBox->addWidget(runs);
        runsBox->addWidget(count);
        runsBox->addStretch(1);
        rl->addLayout(runsBox, 0, 1);

        QLabel *endLabel = new QLabel(tr("At the end:"), row);
        QComboBox *atEnd = new QComboBox(row);
        atEnd->setObjectName(QStringLiteral("effectAtEnd"));
        atEnd->addItem(tr("Hold"));
        atEnd->addItem(tr("Release"));
        atEnd->setToolTip(tr("Hold keeps its last frame on the rig; Release lets go, and the look's own "
                             "values (or what is under it) come back."));
        atEnd->setCurrentIndex(rs.release ? 1 : 0);
        QLabel *lenLabel = new QLabel(tr("Length:"), row);
        QDoubleSpinBox *len = new SecondsSpinBox(row);
        len->setObjectName(QStringLiteral("effectRunLength"));
        len->setRange(0.0, 600.0);
        len->setSingleStep(0.1);
        len->setDecimals(1);
        len->setSuffix(tr(" s"));
        len->setSpecialValueText(tr("auto"));   // 0 → follow the cue / chase step
        /* A script that ends when it is done (Fire Spread: once the fire
           has reached everything): auto is that, not the cue's time. */
        len->setToolTip(tmpScript.endsWhenDone()
            ? tr("How long one run lasts. auto = until the effect has finished (%1: the fire has "
                 "reached every light); set a time to cut it there.").arg(tmpScript.name())
            : tmpScript.runSteps().isValid() && !tmpScript.isOneShot()
            ? tr("How long one run lasts. auto = one zip or flash, as long as its speed or the beat "
                 "makes it; set a time and it repeats until then.")
            : tr("How long one run lasts. auto = the cue or chase step's time (else the "
                 "effect's own); set a time to fix it."));
        len->setValue(rs.lengthMs / 1000.0);
        /* A wave (its script names a cycleParam): Once is one whole cycle,
           so its Length is the cycle's -- one breath of a Breathe. Typed or
           dragged here, it is kept as the wave's rate (1 / length), which
           the rate slider above shows too. */
        const QString cyc = tmpScript.isOneShot() ? QString() : tmpScript.cycleParam();
        EffectScript::ParamDef cycDef;
        bool hasCycle = false;
        for (const EffectScript::ParamDef &pd : tmpScript.paramDefs())
            if (!cyc.isEmpty() && pd.name == cyc && pd.enumValues.isEmpty())
            {
                cycDef = pd;
                hasCycle = true;
            }
        if (hasCycle)
        {
            const double own = onMaster ? 1.0 : pv.value(QStringLiteral("__ownRate"), 1.0);
            len->setProperty("cycleParam", cyc);
            len->setProperty("cycleDefault", cycDef.defaultValue);
            len->setProperty("perBeat", onMaster);
            len->setSpecialValueText(QString());
            const double fastest = cycDef.max > 0.0 ? 1.0 / (cycDef.max * own) : 0.05;
            const double slowest = cycDef.min > 0.0 ? 1.0 / (cycDef.min * own) : 600.0;
            len->setDecimals(2);
            len->setRange(qMax(0.01, fastest), qMin(600.0, slowest));
            len->setSuffix(onMaster ? tr(" beats") : tr(" s"));
            lenLabel->setText(tr("Length:"));
            len->setToolTip(onMaster
                ? tr("One cycle of the wave, in beats of its speed master: Once plays one and "
                     "ends where it began (a Breathe on its floor). It sets the %1 (1 / length).").arg(cyc)
                : tr("One cycle of the wave -- one breath of a Breathe: Once plays one and ends "
                     "where it began, on its floor. It sets the %1 (1 / length).").arg(cyc));
            syncEffectCycleLength();
        }
        QHBoxLayout *endBox = new QHBoxLayout;
        endBox->addWidget(atEnd);
        endBox->addSpacing(8);
        endBox->addWidget(lenLabel);
        endBox->addWidget(len);
        endBox->addStretch(1);
        rl->addWidget(endLabel, 1, 0);
        rl->addLayout(endBox, 1, 1);
        /* A WLED's own effect on a WLED over DMX: Hold can only keep its
           settings there (WLED's DMX has no freeze), so it says so. */
        QLabel *holdNote = new QLabel(tr("Hold can't freeze a WLED over DMX; it keeps running. "
                                         "Use Release, or connect it as Network (WLED)."), row);
        holdNote->setObjectName(QStringLiteral("effectAtEndNote"));
        holdNote->setWordWrap(true);
        AppUtil::setThemedText(holdNote, QColor(), QStringLiteral("font-style: italic;"));
        rl->addWidget(holdNote, 2, 1);
        const bool wledOverDmx = !p->wledEffect().isEmpty() && lookHasWledOverDmx();
        /* A wave has an end to get to: a GO before that lets the waves on
           their way finish, or not (QLCPalette::earlyGo()). */
        QLabel *goLabel = new QLabel(tr("On the next GO:"), row);
        QComboBox *earlyGo = new QComboBox(row);
        earlyGo->setObjectName(QStringLiteral("effectEarlyGo"));
        earlyGo->addItem(QString(), int(QLCPalette::EarlyGoStartOver));
        earlyGo->addItem(tr("Finish the wave"), int(QLCPalette::EarlyGoFinish));
        goLabel->setBuddy(earlyGo);
        goLabel->setVisible(hasCycle);
        earlyGo->setVisible(hasCycle);
        rl->addWidget(goLabel, 3, 0);
        rl->addWidget(earlyGo, 3, 1, Qt::AlignLeft);
        auto showEarlyGo = [this, runs, earlyGo]() {
            const bool loop = runs->currentIndex() == 0;
            const QLCPalette *pp = m_doc->palette(m_paletteId);
            const QSignalBlocker block(earlyGo);
            earlyGo->setItemText(0, loop ? tr("Stop with the cue") : tr("Start over"));
            earlyGo->setCurrentIndex(pp != nullptr && pp->finishesEarlyGo(loop) ? 1 : 0);
            earlyGo->setToolTip(loop
                ? tr("What the wave does when a GO leaves its cue. Finish the wave: the waves already "
                     "on their way run out to the last light while the next cue plays, and no new one "
                     "starts. Stop with the cue: it goes with the cue's fade.")
                : tr("What the wave does when a GO comes before it has reached the last light. Finish "
                     "the wave: it runs out while the next cue's starts on time. Start over: it is cut "
                     "there and starts again with the next cue's."));
        };
        showEarlyGo();
        connect(earlyGo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, earlyGo]() {
            QLCPalette *pp = m_doc->palette(m_paletteId);
            if (m_loading || !pp || pp->type() != QLCPalette::Effect)
                return;
            pp->setEarlyGo(QLCPalette::EarlyGo(earlyGo->currentData().toInt()));
            m_doc->setModified();
            emit paletteValueChanged(m_paletteId);
        });
        rl->setColumnStretch(1, 1);
        auto showEnd = [endLabel, atEnd, lenLabel, len, count, runs, holdNote, wledOverDmx, showEarlyGo]() {
            showEarlyGo();
            const bool once = runs->currentIndex() != 0;
            for (QWidget *w : std::initializer_list<QWidget *>{ endLabel, atEnd, lenLabel, len })
                w->setVisible(once);
            count->setVisible(runs->currentIndex() == 2);
            holdNote->setVisible(once && wledOverDmx && atEnd->currentIndex() == 0);
        };
        showEnd();
        auto write = [this, runs, count, atEnd, len, showEnd]() {
            showEnd();
            if (m_loading)
                return;
            QLCPalette *pp = m_doc->palette(m_paletteId);
            if (!pp || pp->type() != QLCPalette::Effect)
                return;
            const int n = runs->currentIndex() == 0 ? 0 : runs->currentIndex() == 1 ? 1 : count->value();
            pp->setEffectParamValue(EffectRuns::runsKey(), n);
            pp->setEffectParamValue(EffectRuns::atEndKey(), atEnd->currentIndex() == 1 ? 1.0 : 0.0);
            if (len->property("cycleParam").toString().isEmpty())   // a wave's is its rate
                pp->setEffectParamValue(EffectRuns::lengthKey(), len->value() * 1000.0);  // 0 = auto
            m_doc->setModified();
            emit paletteValueChanged(m_paletteId);
        };
        connect(runs, QOverload<int>::of(&QComboBox::currentIndexChanged), this, write);
        connect(count, QOverload<int>::of(&QSpinBox::valueChanged), this, write);
        connect(atEnd, QOverload<int>::of(&QComboBox::currentIndexChanged), this, write);
        if (!hasCycle)
            connect(len, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, write);
        else
            connect(len, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
                    [this, len, cyc, cycDef](double v) {
                if (m_loading || v <= 0.0) return;
                QLCPalette *pp = m_doc->palette(m_paletteId);
                if (!pp || pp->type() != QLCPalette::Effect) return;
                const double own = len->property("perBeat").toBool()
                                   ? 1.0 : pp->effectParamValues().value(QStringLiteral("__ownRate"), 1.0);
                double rate = 1.0 / (v * qMax(0.0001, own));
                if (cycDef.max > cycDef.min)
                    rate = qBound(cycDef.min, rate, cycDef.max);
                pp->setEffectParamValue(cyc, rate);
                // the rate's slider and number follow, not this box
                if (m_effectDynWidget != nullptr)
                    for (QSlider *sl : m_effectDynWidget->findChildren<QSlider *>())
                        if (sl->property("paramName").toString() == cyc)
                        {
                            const QSignalBlocker b1(sl);
                            if (cycDef.max > cycDef.min)
                                sl->setValue(qBound(0, int(qRound((rate - cycDef.min) / (cycDef.max - cycDef.min) * 1000.0)), 1000));
                            if (QDoubleSpinBox *num = qobject_cast<QDoubleSpinBox*>(sl->property("valueLabel").value<QObject*>()))
                            {
                                const QSignalBlocker b2(num);
                                num->setValue(rate);
                            }
                        }
                m_doc->setModified();
                emit paletteValueChanged(m_paletteId);
            });
        dv->addWidget(row);
    }

    dv = shapeLayout;

    // --- Input bindings ---
    // Hide manual bindings when the script subscribes to the system "joystick"
    // data channel — the programmer controller auto-routes the HID/profile axes.
    const bool systemBound = tmpScript.dataChannelKeys().contains(
                                 QLatin1String("joystick"));
    const QList<EffectScript::InputDef> &idefs = tmpScript.inputDefs();
    if (!idefs.isEmpty() && !systemBound)
    {
        QLabel *hdr2 = new QLabel(tr("Input bindings"), m_effectDynWidget);
        { QFont bf = hdr2->font(); bf.setBold(true); hdr2->setFont(bf); }
        dv->addWidget(hdr2);
        dv->addWidget(new QLabel(
            tr("Connect a MIDI/OSC/HID input channel to each slot.\n"
               "Click Bind then move the control to capture it."),
            m_effectDynWidget));

        QFormLayout *iform = new QFormLayout();
        iform->setContentsMargins(0, 0, 0, 0);
        const QMap<QString, QPair<quint32,quint32>> &binds = p->effectInputBindings();
        for (const EffectScript::InputDef &id : idefs)
        {
            QWidget *row = new QWidget(m_effectDynWidget);
            QHBoxLayout *rl = new QHBoxLayout(row);
            rl->setContentsMargins(0, 0, 0, 0);

            const bool bound = binds.contains(id.name);
            QString bindText = tr("(unbound)");
            if (bound)
            {
                const quint32 bUniverse = binds.value(id.name).first;
                const quint32 bChannel  = binds.value(id.name).second;
                bindText = tr("Univ %1 Ch %2").arg(bUniverse + 1).arg(bChannel + 1);
                if (m_doc->inputOutputMap())
                {
                    InputPatch *ip = m_doc->inputOutputMap()->inputPatch(bUniverse);
                    if (ip && ip->plugin())
                    {
                        const QString chanName = ip->plugin()->inputChannelName(ip->input(), bChannel);
                        const QString devName  = ip->inputName();
                        if (!chanName.isEmpty() && !devName.isEmpty())
                            bindText = QString("%1 — %2").arg(devName).arg(chanName);
                        else if (!chanName.isEmpty())
                            bindText = chanName;
                        else if (!devName.isEmpty())
                            bindText = QString("%1  axis %2").arg(devName).arg(bChannel + 1);
                    }
                }
            }

            QLabel *info = new QLabel(bindText, row);
            info->setMinimumWidth(100);
            rl->addWidget(info, 1);

            QToolButton *bindBtn = new QToolButton(row);
            bindBtn->setText(tr("Bind"));
            bindBtn->setProperty("inputSlot",   id.name);
            bindBtn->setProperty("bindLabel",    QVariant::fromValue((QObject*)info));
            bindBtn->setToolTip(id.description);
            rl->addWidget(bindBtn);

            connect(bindBtn, SIGNAL(clicked()), this, SLOT(slotEffectBindInput()));

            iform->addRow(id.name, row);
        }
        dv->addLayout(iform);
    }

    shapeLayout->addStretch(1);
    timingLayout->addStretch(1);

    m_effectDynWidget->setFocusPolicy(Qt::ClickFocus);
    m_effectDynWidget->setFocus(Qt::OtherFocusReason);
    m_effectDynWidget->updateGeometry();
    m_loading = false;
}

void LookEditor::populateEffectPicker(QLCPalette *p)
{
    // Reflect the look's persistence flag (blockSignals: this is a programmatic
    // update, not a user click, and the clicked() handler would dirty the Doc).
    if (m_effectPersistentCb != nullptr)
    {
        m_effectPersistentCb->blockSignals(true);
        m_effectPersistentCb->setChecked(p != NULL && p->persistent());
        m_effectPersistentCb->blockSignals(false);
    }

    m_effectScriptCombo->clear();
    m_effectScriptCombo->addItem(tr("(none)"), QString());
    m_effectScriptCombo->setItemData(0, EffectKindScript, EffectKindRole);

    if (!m_doc->effectScriptRunner())
        return;

    EffectScriptCache *scache = m_doc->effectScriptRunner()->cache();
    EffectPresetCache *pcache = m_doc->effectScriptRunner()->presetCache();

    // One engine script + the presets that are backed by it.
    struct ScriptNode {
        QString display;      // effect.name ("Dimmer Phaser")
        QString basename;     // file basename ("dimmer-phaser")
        QString category;
        QString tooltip;
        QList<EffectPresetCache::Preset> presets;
    };
    QList<ScriptNode> nodes;
    QMap<QString, int> byBasename;
    for (const QString &n : scache->scriptNames())
    {
        const EffectScriptCache::ScriptMeta m = scache->scriptMeta(n);
        ScriptNode node;
        node.display  = n;
        node.basename = EffectScriptCache::portableName(scache->scriptPath(n));
        node.category = EffectScriptCache::browserTab(m);
        node.tooltip  = m.description;
        byBasename.insert(node.basename, nodes.size());
        nodes.append(node);
    }
    // Attach each preset under its engine script.
    for (const EffectPresetCache::Preset &pr : pcache->presets())
        if (!pr.hidden && byBasename.contains(pr.script))
            nodes[byBasename.value(pr.script)].presets.append(pr);
    /* The show's own effect palettes, under the script they run: picking one
       copies it into this look ("This show" in the browser). Not the look
       itself, nor a WLED device effect (it has no script of its own here). */
    QMap<QString, QList<QLCPalette *>> showByScript;
    for (QLCPalette *sp : m_doc->palettes())
        if (sp != nullptr && sp->type() == QLCPalette::Effect && sp->id() != m_paletteId
            && !sp->scriptPath().isEmpty() && sp->wledEffect().isEmpty()
            && m_doc->paletteOps()->isManaged(sp->id()))
            showByScript[EffectScriptCache::portableName(sp->scriptPath())] << sp;

    // Group script-nodes by category.
    QMap<QString, QList<int>> byCat;
    for (int i = 0; i < nodes.size(); i++)
        byCat[nodes[i].category].append(i);

    QStringList cats;
    for (const QString &c : EffectScriptCache::browserTabOrder())
        if (byCat.contains(c)) cats << c;
    for (const QString &c : byCat.keys())
        if (!cats.contains(c)) cats << c;

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(m_effectScriptCombo->model());
    const QString curPreset = p ? p->effectPreset() : QString();
    const QString curPath   = p ? p->scriptPath()   : QString();
    int selectIdx = 0;

    auto addHeader = [&](const QString &text) {
        m_effectScriptCombo->addItem(text);
        const int hi = m_effectScriptCombo->count() - 1;
        m_effectScriptCombo->setItemData(hi, EffectKindHeader, EffectKindRole);
        if (model && model->item(hi))
        {
            QStandardItem *it = model->item(hi);
            it->setFlags(it->flags() & ~Qt::ItemIsSelectable & ~Qt::ItemIsEnabled);
            QFont f = it->font(); f.setBold(true); it->setFont(f);
        }
    };

    for (const QString &cat : cats)
    {
        addHeader(cat);                                    // ── Category ──

        QList<int> idxs = byCat.value(cat);
        std::sort(idxs.begin(), idxs.end(), [&](int a, int b) {
            return nodes[a].display.compare(nodes[b].display, Qt::CaseInsensitive) < 0; });

        for (int ni : idxs)
        {
            ScriptNode &node = nodes[ni];

            // The engine script — selectable (start from scratch). Indent 1.
            m_effectScriptCombo->addItem(QStringLiteral("  ") + node.display, node.display);
            const int sidx = m_effectScriptCombo->count() - 1;
            m_effectScriptCombo->setItemData(sidx, EffectKindScript, EffectKindRole);
            if (!node.tooltip.isEmpty())
                m_effectScriptCombo->setItemData(sidx, node.tooltip, Qt::ToolTipRole);
            if (curPreset.isEmpty() && selectIdx == 0
                && !curPath.isEmpty() && scache->scriptPath(node.display) == curPath)
                selectIdx = sidx;

            // Its presets — nested under it. Indent 2.
            std::sort(node.presets.begin(), node.presets.end(),
                      [](const EffectPresetCache::Preset &a, const EffectPresetCache::Preset &b) {
                          return a.name.compare(b.name, Qt::CaseInsensitive) < 0; });
            for (const EffectPresetCache::Preset &pr : node.presets)
            {
                m_effectScriptCombo->addItem(QStringLiteral("      • ") + pr.name, pr.name);
                const int pidx = m_effectScriptCombo->count() - 1;
                m_effectScriptCombo->setItemData(pidx, EffectKindPreset, EffectKindRole);
                if (!pr.description.isEmpty())
                    m_effectScriptCombo->setItemData(pidx, pr.description, Qt::ToolTipRole);
                const bool mine = EffectOrigin::isMinePath(pr.path);
                m_effectScriptCombo->setItemData(pidx, mine ? EffectOrigin::Mine : EffectOrigin::BuiltIn,
                                                 EffectOrigin::OriginRole);
                if (mine)
                {
                    const QStringList diffs = EffectOrigin::presetDifferences(m_doc, pr.name);
                    m_effectScriptCombo->setItemData(pidx, EffectOrigin::basedOnLine(node.display, diffs.size()),
                                                     EffectOrigin::BasedOnRole);
                    m_effectScriptCombo->setItemData(pidx, EffectOrigin::differencesTip(node.display, diffs),
                                                     EffectOrigin::DiffTipRole);
                }
                if (!curPreset.isEmpty() && pr.name == curPreset)
                    selectIdx = pidx;
            }

            // The show's effect palettes made from it. Indent 2, as presets.
            QList<QLCPalette *> shows = showByScript.value(node.basename);
            std::sort(shows.begin(), shows.end(), [](QLCPalette *a, QLCPalette *b) {
                return a->name().compare(b->name(), Qt::CaseInsensitive) < 0; });
            for (QLCPalette *sp : shows)
            {
                m_effectScriptCombo->addItem(QStringLiteral("      ◆ ") + sp->name(),
                                             QStringLiteral("show:%1").arg(sp->id()));
                const int vidx = m_effectScriptCombo->count() - 1;
                m_effectScriptCombo->setItemData(vidx, EffectKindShow, EffectKindRole);
                m_effectScriptCombo->setItemData(vidx, EffectOrigin::ThisShow, EffectOrigin::OriginRole);
                const QString base = EffectOrigin::baseName(m_doc, sp);
                const QStringList diffs = EffectOrigin::differences(m_doc, sp);
                m_effectScriptCombo->setItemData(vidx, EffectOrigin::basedOnLine(base, diffs.size()),
                                                 EffectOrigin::BasedOnRole);
                m_effectScriptCombo->setItemData(vidx, EffectOrigin::differencesTip(base, diffs),
                                                 EffectOrigin::DiffTipRole);
                m_effectScriptCombo->setItemData(vidx, tr("“%1”, this show's effect palette: picking it copies "
                                                          "it into this look").arg(sp->name()), Qt::ToolTipRole);
            }
        }
    }

    /* WLED's own effects, where the show has WLED fixtures or the WLED
       definitions are installed: run by the device on WLED fixtures, by their
       port (if any) on everything else. */
    const QStringList wled = wledEffectNames();
    if (!wled.isEmpty())
    {
        addHeader(QStringLiteral("WLED"));
        const QString curWled = p ? p->wledEffect() : QString();
        for (const QString &fx : wled)
        {
            m_effectScriptCombo->addItem(QStringLiteral("  ") + fx, fx);
            const int widx = m_effectScriptCombo->count() - 1;
            m_effectScriptCombo->setItemData(widx, EffectKindWled, EffectKindRole);
            const bool ported = !scache->scriptPathForWled(fx).isEmpty();
            m_effectScriptCombo->setItemData(widx, ported
                ? tr("WLED's %1, run by WLED fixtures themselves; others run its port").arg(fx)
                : tr("WLED's %1, run by WLED fixtures themselves (no port yet: "
                     "other fixtures are left as the look sets them)").arg(fx), Qt::ToolTipRole);
            if (!curWled.isEmpty() && fx.compare(curWled, Qt::CaseInsensitive) == 0)
                selectIdx = widx;
        }
    }

    m_effectScriptCombo->setCurrentIndex(selectIdx);
    if (m_effectBrowser != nullptr)
        m_effectBrowser->setTargets(lookTargets());
}

QStringList LookEditor::wledEffectNames() const
{
    // A WLED fixture in the show says what its firmware's list is...
    foreach (Fixture *fx, m_doc->fixtures())
        if (WledFixture::runsEffects(fx))
            return WledFixture::effectNames(fx);
    // ...else the installed WLED definition's.
    QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef(QStringLiteral("WLED"),
                                                             QStringLiteral("Lantern"));
    if (def == nullptr)
        def = m_doc->fixtureDefCache()->fixtureDef(QStringLiteral("WLED"), QStringLiteral("Effect Mode"));
    QStringList out;
    if (def != nullptr)
    {
        foreach (QLCChannel *ch, def->channels())
        {
            if (ch->name() == QLatin1String("Effect"))
            {
                foreach (QLCCapability *cap, ch->capabilities())
                    out << cap->name();
            }
        }
    }
    return out;
}

void LookEditor::slotEffectScriptChanged(int /*index*/)
{
    if (m_loading)
        return;

    QLCPalette *p = m_doc->palette(m_paletteId);
    if (!p || p->type() != QLCPalette::Effect)
        return;

    if (!m_doc->effectScriptRunner())
        return;

    EffectScriptCache *scache = m_doc->effectScriptRunner()->cache();
    const int     kind = m_effectScriptCombo->currentData(EffectKindRole).toInt();
    const QString name = m_effectScriptCombo->currentData().toString();

    // Remember the outgoing settings so shared params (note range, MIDI source,
    // axis, autoRange, speed…) carry across an effect swap instead of resetting.
    const QMap<QString, double>  prevParams = p->effectParamValues();
    const QMap<QString, QString> prevStr    = p->effectStringParams();

    // Copy the params that ALSO exist in @p newScriptPath (by name or a declared
    // alias), clamped to the new script's range/enum, onto palette @p pp.
    auto carryOverParams = [&](QLCPalette *pp, const QString &newScriptPath) {
        if (newScriptPath.isEmpty())
            return;
        EffectScript ns;
        if (!ns.load(newScriptPath))
            return;
        for (const EffectScript::ParamDef &d : ns.paramDefs())
        {
            // Find the old value under this name or any of its former names.
            bool have = prevParams.contains(d.name);
            double v = have ? prevParams.value(d.name) : 0.0;
            if (!have)
                for (const QString &a : d.aliases)
                    if (prevParams.contains(a)) { v = prevParams.value(a); have = true; break; }
            if (have)
            {
                if (!d.enumValues.isEmpty())
                    v = qBound(0.0, v, double(d.enumValues.size() - 1));
                else if (d.type != QLatin1String("path"))
                    v = qBound(double(d.min), v, double(d.max));
                pp->setEffectParamValue(d.name, v);
            }
            // String/path params (e.g. a drawn path) carry over verbatim by name.
            if (prevStr.contains(d.name))
                pp->setEffectStringParam(d.name, prevStr.value(d.name));
        }
    };

    if (kind == EffectKindWled)
    {
        /* One of WLED's own: WLED fixtures run it (QLCPalette::wledEffect());
           everything else runs its port, or -- with none yet -- the stand-in
           that only gives the look WLED's controls. */
        QString path = scache->scriptPathForWled(name);
        if (path.isEmpty())
            path = scache->scriptPath(QStringLiteral("WLED device effect"));
        p->setScriptPath(path);
        p->setEffectPreset(QString());
        p->setWledEffect(name);
        p->clearEffectParamValues();
        carryOverParams(p, path);
    }
    else if (kind == EffectKindShow)
    {
        /* One of the show's effect palettes: this look gets a copy of it --
           its effect and every setting -- based on what that one was. */
        const QLCPalette *src = m_doc->palette(name.mid(5).toUInt());
        if (src == nullptr || src->type() != QLCPalette::Effect)
            return;
        p->setScriptPath(src->scriptPath());
        p->setEffectPreset(src->effectPreset());
        p->setWledEffect(src->wledEffect());
        p->setEffectParamValues(src->effectParamValues());
        const QMap<QString, QString> strs = src->effectStringParams();
        for (auto it = strs.constBegin(); it != strs.constEnd(); ++it)
            p->setEffectStringParam(it.key(), it.value());
    }
    else if (kind == EffectKindPreset)
    {
        // Stamp the preset: engine script + pinned param values + identity. The
        // preset's own values win; shared params it doesn't pin still carry over.
        const EffectPresetCache::Preset pr =
            m_doc->effectScriptRunner()->presetCache()->preset(name);
        const QString path = scache->scriptPath(pr.script);
        p->setScriptPath(path);
        p->setEffectPreset(pr.name);
        p->setWledEffect(QString());
        p->clearEffectParamValues();
        carryOverParams(p, path);
        for (auto it = pr.params.constBegin(); it != pr.params.constEnd(); ++it)
            p->setEffectParamValue(it.key(), it.value());
    }
    else
    {
        // Raw script (or "(none)"): clear preset identity, then re-apply the
        // shared params the new script also declares.
        const QString path = name.isEmpty() ? QString() : scache->scriptPath(name);
        p->setScriptPath(path);
        p->setEffectPreset(QString());
        p->setWledEffect(QString());
        p->clearEffectParamValues();
        carryOverParams(p, path);
    }
    /* What the look keeps time with and how it spreads are the look's, not
       the effect's: no script declares them, so carryOverParams() never
       does, and trying another effect in the picker put the look back on
       "As the look" with no spread ("when I set something on the speed
       masters .. and then double click on the icon it resets those"). A
       preset that pins one of them still wins. How it runs (Runs, At the
       end, Length) stays with the effect it was set for. */
    for (auto it = prevParams.constBegin(); it != prevParams.constEnd(); ++it)
    {
        const bool lookLevel = it.key() == QLatin1String("__speedMaster")
                               || it.key() == QLatin1String("__ownRate")
                               || it.key().startsWith(SpreadLayer::paramName(""));
        if (lookLevel && !p->effectParamValues().contains(it.key()))
            p->setEffectParamValue(it.key(), it.value());
    }
    // Wipe old input bindings since the effect changed.
    p->clearEffectInputBindings();
    maybeAutoName(p);


    m_doc->setModified();
    emit paletteChanged(m_paletteId);

    rebuildEffectDynWidget();
}

void LookEditor::slotSaveAsEffect()
{
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (!p || p->type() != QLCPalette::Effect || !m_doc->effectScriptRunner())
        return;
    if (p->scriptPath().isEmpty())
    {
        QMessageBox::information(this, tr("Save to My effects"),
            tr("Pick a Generator first, then save it as an Effect."));
        return;
    }

    EffectScriptCache *scache = m_doc->effectScriptRunner()->cache();
    EffectPresetCache *pcache = m_doc->effectScriptRunner()->presetCache();

    // Default the name to the look's current name / preset name.
    const QString suggested = !p->effectPreset().isEmpty() ? p->effectPreset()
                            : (p->name().isEmpty() ? tr("My Effect") : p->name());
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Save to My effects"),
        tr("Effect name:"), QLineEdit::Normal, suggested, &ok).trimmed();
    if (!ok || name.isEmpty())
        return;

    if (pcache->contains(name))
    {
        if (QMessageBox::question(this, tr("Save to My effects"),
                tr("An Effect named \"%1\" already exists. Replace it?").arg(name),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
    }

    const QString base = EffectScriptCache::portableName(p->scriptPath());
    const EffectScriptCache::ScriptMeta meta = scache->scriptMeta(base);

    EffectPresetCache::Preset preset;
    preset.name        = name;
    preset.script      = base;
    preset.category    = EffectScriptCache::categoryForTypes(meta.fixtureTypes);
    preset.description = meta.description;   // start from the Generator's blurb
    preset.params      = p->effectParamValues();

    if (!pcache->savePreset(preset))
    {
        QMessageBox::warning(this, tr("Save to My effects"),
            tr("Could not write the Effect file. Check folder permissions."));
        return;
    }

    // The look IS this Effect now — adopt its identity and reselect it.
    p->setEffectPreset(name);
    m_doc->setModified();
    m_effectScriptCombo->blockSignals(true);
    populateEffectPicker(p);
    m_effectScriptCombo->blockSignals(false);
    emit paletteChanged(m_paletteId);
}

void LookEditor::slotExportEffect()
{
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (!p || p->type() != QLCPalette::Effect || !m_doc->effectScriptRunner())
        return;
    if (p->scriptPath().isEmpty())
    {
        QMessageBox::information(this, tr("Export Effect"),
            tr("Pick a Generator first, then export it."));
        return;
    }

    EffectScriptCache *scache = m_doc->effectScriptRunner()->cache();
    const QString base = EffectScriptCache::portableName(p->scriptPath());
    const EffectScriptCache::ScriptMeta meta = scache->scriptMeta(base);

    // Read the script source so the file is portable (a recipient who lacks the
    // script gets it on import).
    QString source;
    QFile sf(scache->scriptPath(base));
    if (sf.open(QIODevice::ReadOnly | QIODevice::Text))
        source = QString::fromUtf8(sf.readAll());

    QJsonObject obj;
    obj["qlcplusEffect"] = 1;
    obj["name"] = p->effectPreset().isEmpty() ? (p->name().isEmpty() ? base : p->name())
                                              : p->effectPreset();
    obj["script"] = base;
    obj["category"] = EffectScriptCache::categoryForTypes(meta.fixtureTypes);
    obj["description"] = meta.description;
    obj["scriptSource"] = source;
    QJsonObject params;
    const QMap<QString, double> pv = p->effectParamValues();
    for (auto it = pv.constBegin(); it != pv.constEnd(); ++it)
        params[it.key()] = it.value();
    obj["params"] = params;
    QJsonObject strs;
    const QMap<QString, QString> sp = p->effectStringParams();
    for (auto it = sp.constBegin(); it != sp.constEnd(); ++it)
        strs[it.key()] = it.value();
    obj["stringParams"] = strs;

    const QString suggested = obj["name"].toString() + ".qxfx";
    QString path = QFileDialog::getSaveFileName(this, tr("Export Effect"),
        QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath(suggested),
        tr("QLC+ Effect (*.qxfx)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(".qxfx"))
        path += ".qxfx";

    QString why;
    if (QLCFile::writeWhole(path, QJsonDocument(obj).toJson(QJsonDocument::Indented), &why) != QFile::NoError)
    {
        QMessageBox::warning(this, tr("Export Effect"), tr("Could not write \"%1\": %2.").arg(path, why));
        return;
    }
    QMessageBox::information(this, tr("Export Effect"),
        tr("Exported to \"%1\".").arg(QFileInfo(path).fileName()));
}

void LookEditor::slotImportEffect()
{
    if (!m_doc->effectScriptRunner())
        return;

    QString path = QFileDialog::getOpenFileName(this, tr("Import Effect"),
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        tr("QLC+ Effect (*.qxfx);;All files (*)"));
    if (path.isEmpty())
        return;

    QFile in(path);
    if (!in.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        QMessageBox::warning(this, tr("Import Effect"), tr("Could not read the file."));
        return;
    }
    QJsonParseError perr;
    QJsonDocument doc = QJsonDocument::fromJson(in.readAll(), &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject())
    {
        QMessageBox::warning(this, tr("Import Effect"), tr("Not a valid Effect file."));
        return;
    }
    QJsonObject obj = doc.object();
    // SANITIZE the script basename before it's ever used as a file name — a
    // crafted .qxfx could otherwise set "script" to "../../foo" or an absolute
    // path and make the install write escape the user scripts dir with
    // attacker-controlled content. Mirror the New-script / savePreset sanitizing.
    QString base = obj["script"].toString();
    base.replace(QRegularExpression("[^A-Za-z0-9_-]"), "-");
    const QString name = obj["name"].toString();
    if (base.isEmpty() || name.isEmpty())
    {
        QMessageBox::warning(this, tr("Import Effect"), tr("The file is missing a script or name."));
        return;
    }

    EffectScriptCache *scache = m_doc->effectScriptRunner()->cache();
    EffectPresetCache *pcache = m_doc->effectScriptRunner()->presetCache();

    // Install the embedded script if we don't already have one by that name.
    if (scache->scriptPath(base).isEmpty())
    {
        const QString source = obj["scriptSource"].toString();
        if (source.isEmpty())
        {
            QMessageBox::warning(this, tr("Import Effect"),
                tr("This Effect needs the script \"%1\", which you don't have and the "
                   "file doesn't include.").arg(base));
            return;
        }
        QDir udir = EffectScriptCache::userScriptsDirectory();
        udir.mkpath(".");
        QString why;
        if (QLCFile::writeWhole(udir.filePath(base + ".js"), source.toUtf8(), &why) != QFile::NoError)
        {
            QMessageBox::warning(this, tr("Import Effect"), tr("Could not install the script: %1.").arg(why));
            return;
        }
        scache->rescan();
    }

    EffectPresetCache::Preset preset;
    preset.name        = name;
    preset.script      = base;
    preset.category    = obj["category"].toString();
    preset.description = obj["description"].toString();
    const QJsonObject params = obj["params"].toObject();
    for (auto it = params.constBegin(); it != params.constEnd(); ++it)
        preset.params[it.key()] = it.value().toDouble();

    if (pcache->contains(name) &&
        QMessageBox::question(this, tr("Import Effect"),
            tr("An Effect named \"%1\" already exists. Replace it?").arg(name),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;

    if (!pcache->savePreset(preset))
    {
        QMessageBox::warning(this, tr("Import Effect"), tr("Could not save the imported Effect."));
        return;
    }

    // Reflect the new script/preset in the picker.
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p != nullptr && p->type() == QLCPalette::Effect)
    {
        m_effectScriptCombo->blockSignals(true);
        populateEffectPicker(p);
        m_effectScriptCombo->blockSignals(false);
    }
    QMessageBox::information(this, tr("Import Effect"),
        tr("Imported \"%1\". It's now in the Effect picker.").arg(name));
}

void LookEditor::openScriptInEditor(const QString &filePath)
{
    if (filePath.isEmpty())
        return;
    const QString mode = QSettings().value(QStringLiteral("effectscript/editor"),
                                           QStringLiteral("internal")).toString();
    if (mode == QLatin1String("external"))
    {
        QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
        return;
    }
    EffectScriptEditor dlg(filePath, m_doc, this);
    dlg.exec();
    // The editor rescans on save; refresh the picker in case a name changed.
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p != nullptr && p->type() == QLCPalette::Effect)
    {
        m_effectScriptCombo->blockSignals(true);
        populateEffectPicker(p);
        m_effectScriptCombo->blockSignals(false);
    }
}

/** Pick an effect from a filterable tree instead of a screen-tall dropdown.
 *
 *  Built by walking the combo rather than re-reading the caches: the combo is
 *  already the assembled, sorted, correctly-grouped list, and rebuilding it
 *  here would be a second copy of that logic to keep in step. Each row carries
 *  its combo index, so choosing one is just setCurrentIndex() and every
 *  existing handler fires exactly as it would have.
 */
void LookEditor::slotBrowseEffects()
{
    if (m_effectScriptCombo == nullptr)
        return;

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Choose an effect"));
    QVBoxLayout *lay = new QVBoxLayout(&dlg);

    QLineEdit *filter = new QLineEdit(&dlg);
    filter->setPlaceholderText(tr("Type to filter…"));
    filter->setClearButtonEnabled(true);
    QHBoxLayout *filterRow = new QHBoxLayout;
    filterRow->addWidget(filter, 1);
    lay->addLayout(filterRow);

    QTreeWidget *tree = new QTreeWidget(&dlg);
    filterRow->addWidget(new TreeFoldButtons(tree, &dlg));
    tree->setHeaderHidden(true);
    tree->setUniformRowHeights(true);
    lay->addWidget(tree, 1);

    const int kIndexRole = Qt::UserRole + 1;

    QTreeWidgetItem *category = nullptr;   // current header
    QTreeWidgetItem *script   = nullptr;   // current generator, presets nest under it
    for (int i = 0; i < m_effectScriptCombo->count(); i++)
    {
        const int kind = m_effectScriptCombo->itemData(i, EffectKindRole).toInt();
        // The combo indents with spaces and bullets for visual nesting; the
        // tree provides real nesting, so strip that decoration back off.
        QString text = m_effectScriptCombo->itemText(i);
        text.remove(QStringLiteral("•"));
        text.remove(QStringLiteral("◆"));
        text = text.trimmed();

        QTreeWidgetItem *item = nullptr;
        if (kind == EffectKindHeader)
        {
            category = new QTreeWidgetItem(tree);
            category->setText(0, text);
            QFont f = category->font(0); f.setBold(true); category->setFont(0, f);
            category->setFlags(category->flags() & ~Qt::ItemIsSelectable);
            script = nullptr;
            continue;
        }
        if ((kind == EffectKindPreset || kind == EffectKindShow) && script != nullptr)
            item = new QTreeWidgetItem(script);
        else if (category != nullptr)
            { item = new QTreeWidgetItem(category); script = item; }
        else
            { item = new QTreeWidgetItem(tree); script = item; }

        item->setText(0, text);
        item->setToolTip(0, m_effectScriptCombo->itemData(i, Qt::ToolTipRole).toString());
        item->setData(0, kIndexRole, i);
        if (i == m_effectScriptCombo->currentIndex())
        {
            tree->setCurrentItem(item);
            item->setSelected(true);
        }
    }
    tree->expandAll();

    /* Filtering hides non-matching leaves and any category left with nothing
       under it, so the tree collapses down to what was asked for rather than
       leaving empty headings behind. */
    connect(filter, &QLineEdit::textChanged, &dlg, [tree](const QString &needle) {
        for (int c = 0; c < tree->topLevelItemCount(); c++)
        {
            QTreeWidgetItem *cat = tree->topLevelItem(c);
            int visible = 0;
            for (int s = 0; s < cat->childCount(); s++)
            {
                QTreeWidgetItem *sc = cat->child(s);
                int subVisible = 0;
                for (int pr = 0; pr < sc->childCount(); pr++)
                {
                    QTreeWidgetItem *pi = sc->child(pr);
                    const bool m = needle.isEmpty()
                        || pi->text(0).contains(needle, Qt::CaseInsensitive);
                    pi->setHidden(!m);
                    if (m) subVisible++;
                }
                const bool selfMatch = needle.isEmpty()
                    || sc->text(0).contains(needle, Qt::CaseInsensitive);
                sc->setHidden(!selfMatch && subVisible == 0);
                if (!sc->isHidden()) visible++;
            }
            cat->setHidden(visible == 0);
        }
    });

    QDialogButtonBox *bb = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(bb);

    // Double-click picks and closes, which is what everyone tries first.
    connect(tree, &QTreeWidget::itemDoubleClicked, &dlg,
            [&dlg](QTreeWidgetItem *it, int) {
        if (it != nullptr && it->data(0, Qt::UserRole + 1).isValid())
            dlg.accept();
    });

    dlg.resize(460, 520);
    if (dlg.exec() != QDialog::Accepted)
        return;

    QTreeWidgetItem *chosen = tree->currentItem();
    if (chosen == nullptr)
        return;
    const QVariant idx = chosen->data(0, kIndexRole);
    if (idx.isValid())
        m_effectScriptCombo->setCurrentIndex(idx.toInt());
}

void LookEditor::slotNewEffectScript()
{
    if (!m_doc->effectScriptRunner())
        return;

    bool ok = false;
    QString name = QInputDialog::getText(this, tr("New Effect Script"),
        tr("Script name (letters, numbers, hyphens):"), QLineEdit::Normal,
        tr("my-effect"), &ok).trimmed();
    if (!ok || name.isEmpty())
        return;
    // Sanitize to a safe basename.
    name.replace(QRegularExpression("[^A-Za-z0-9_-]"), "-");

    EffectScriptCache *scache = m_doc->effectScriptRunner()->cache();
    if (!scache->scriptPath(name).isEmpty())
    {
        QMessageBox::information(this, tr("New Effect Script"),
            tr("A script named \"%1\" already exists.").arg(name));
        return;
    }

    QDir udir = EffectScriptCache::userScriptsDirectory();
    udir.mkpath(".");
    const QString path = udir.filePath(name + ".js");

    // A minimal, commented, valid template the user fills in.
    const QString tmpl = QString(
        "/*\n"
        "  QLC+ Effect Script: %1\n"
        "  Return per-fixture intents each tick (pan/tilt degrees, r/g/b 0-255,\n"
        "  dimmer 0-1). Only the keys you set are written (Override), so the\n"
        "  scene's other palettes fall through on channels you omit.\n"
        "*/\n"
        "(function() {\n"
        "    var effect = new Object;\n"
        "    effect.apiVersion   = 1;\n"
        "    effect.name         = \"%1\";\n"
        "    effect.description  = \"Describe your effect\";\n"
        "    effect.author       = \"You\";\n"
        "    effect.fixtureTypes = [\"moving\"];   // or [\"wash\"], [] = all\n"
        "\n"
        "    effect.parameters = [\n"
        "        { name: \"speed\", description: \"Cycles per second\", min: -3.0, max: 3.0, defaultValue: 0.3 }\n"
        "    ];\n"
        "\n"
        "    effect.tick = function(fixtures, inputs, palettes, params, state) {\n"
        "        var t     = inputs._time !== undefined ? inputs._time : 0;\n"
        "        var speed = params.speed !== undefined ? params.speed : 0.3;\n"
        "        return fixtures.map(function(f, i) {\n"
        "            if (!f.hasPanTilt) return {};\n"
        "            var phase = t * speed * 2 * Math.PI + i;\n"
        "            return {\n"
        "                pan:  (0.5 + 0.2 * Math.sin(phase)) * f.panRange,\n"
        "                tilt: (0.5 + 0.15 * Math.cos(phase)) * f.tiltRange\n"
        "            };\n"
        "        });\n"
        "    };\n"
        "\n"
        "    return effect;\n"
        "})()\n").arg(name);

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        QMessageBox::warning(this, tr("New Effect Script"),
            tr("Could not create the script. Check folder permissions."));
        return;
    }
    f.write(tmpl.toUtf8());
    f.close();
    scache->rescan();
    openScriptInEditor(path);
}

void LookEditor::slotEditEffectScript()
{
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (!p || p->type() != QLCPalette::Effect || p->scriptPath().isEmpty())
    {
        QMessageBox::information(this, tr("Edit Effect Script"),
            tr("Pick a Generator first, then edit its script."));
        return;
    }
    openScriptInEditor(p->scriptPath());
}

void LookEditor::slotEffectParamChanged(int value)
{
    if (m_loading)
        return;

    QLCPalette *p = m_doc->palette(m_paletteId);
    if (!p || p->type() != QLCPalette::Effect)
        return;

    QSlider *sl = qobject_cast<QSlider*>(sender());
    if (!sl) return;

    const QString name   = sl->property("paramName").toString();
    const double  pmin   = sl->property("paramMin").toDouble();
    const double  pmax   = sl->property("paramMax").toDouble();
    const double  actual = pmin + (value / 1000.0) * (pmax - pmin);

    p->setEffectParamValue(name, actual);

    // The number beside it (and a wave's Length) follow
    if (QDoubleSpinBox *num = qobject_cast<QDoubleSpinBox*>(sl->property("valueLabel").value<QObject*>()))
    {
        const QSignalBlocker block(num);
        num->setValue(actual);
    }
    syncEffectCycleLength();

    m_doc->setModified();
    emit paletteValueChanged(m_paletteId);
}

void LookEditor::syncEffectParamWidgets(const QString &name, double value)
{
    if (m_effectDynWidget == nullptr)
        return;
    for (QSlider *sl : m_effectDynWidget->findChildren<QSlider *>())
    {
        if (sl->property("paramName").toString() != name)
            continue;
        const double pmin = sl->property("paramMin").toDouble();
        const double pmax = sl->property("paramMax").toDouble();
        if (pmax > pmin)
        {
            const QSignalBlocker block(sl);
            sl->setValue(qBound(0, int(qRound((value - pmin) / (pmax - pmin) * 1000.0)), 1000));
        }
        if (QDoubleSpinBox *num = qobject_cast<QDoubleSpinBox*>(sl->property("valueLabel").value<QObject*>()))
        {
            const QSignalBlocker block(num);
            num->setValue(value);
        }
    }
    syncEffectCycleLength();
}

void LookEditor::syncEffectCycleLength()
{
    if (m_effectDynWidget == nullptr)
        return;
    QDoubleSpinBox *len = m_effectDynWidget->findChild<QDoubleSpinBox *>(QStringLiteral("effectRunLength"));
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (len == nullptr || p == nullptr)
        return;
    const QString cyc = len->property("cycleParam").toString();
    if (cyc.isEmpty())
        return;
    const QMap<QString, double> pv = p->effectParamValues();
    const double rate = pv.value(cyc, len->property("cycleDefault").toDouble());
    const double own = len->property("perBeat").toBool() ? 1.0 : pv.value(QStringLiteral("__ownRate"), 1.0);
    if (rate <= 0.0 || own <= 0.0)
        return;
    const QSignalBlocker block(len);
    len->setValue(1.0 / (rate * own));
}

void LookEditor::slotEffectEnumParamChanged(int index)
{
    if (m_loading) return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (!p || p->type() != QLCPalette::Effect) return;
    QComboBox *cb = qobject_cast<QComboBox*>(sender());
    if (!cb) return;
    const QString name = cb->property("paramName").toString();
    p->setEffectParamValue(name, double(index));
    m_doc->setModified();
    emit paletteValueChanged(m_paletteId);
}

// --- Learn range ------------------------------------------------------------
// Human note name using the user's Roland-style convention (C2 = MIDI 48), so
// the readout matches the labels printed on their keyboard.
static QString midiNoteLabel(int note)
{
    static const char *names[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
    if (note < 0 || note > 127) return QStringLiteral("--");
    return QString::fromLatin1(names[note % 12]) + QString::number(note / 12 - 2);
}

void LookEditor::slotLearnRangeClicked()
{
    if (m_learning)
        stopLearnRange(true);       // second click → lock it in
    else
        startLearnRange();
}

void LookEditor::startLearnRange()
{
    if (m_learnLoParam.isEmpty() || m_learnHiParam.isEmpty())
        return;
    m_learning = true;
    m_learnLo  = 127;
    m_learnHi  = 0;
    if (m_doc->inputOutputMap() != NULL)
        connect(m_doc->inputOutputMap(),
                SIGNAL(inputValueChanged(quint32,quint32,uchar,const QString&)),
                this, SLOT(slotLearnMidiInput(quint32,quint32,uchar,const QString&)),
                Qt::UniqueConnection);
    if (m_learnRangeButton)
        m_learnRangeButton->setText(tr("Stop && Lock"));
    if (m_learnRangeStatus)
        m_learnRangeStatus->setText(tr("Play your lowest, then highest key…"));
}

void LookEditor::stopLearnRange(bool commit)
{
    if (m_doc->inputOutputMap() != NULL)
        disconnect(m_doc->inputOutputMap(),
                   SIGNAL(inputValueChanged(quint32,quint32,uchar,const QString&)),
                   this, SLOT(slotLearnMidiInput(quint32,quint32,uchar,const QString&)));
    m_learning = false;

    if (m_learnRangeButton)
        m_learnRangeButton->setText(tr("Learn Range…"));

    if (!commit || m_learnHi <= m_learnLo)
    {
        if (commit && m_learnRangeStatus)
            m_learnRangeStatus->setText(tr("No range captured — play two keys."));
        return;
    }

    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p == NULL || p->type() != QLCPalette::Effect)
        return;
    p->setEffectParamValue(m_learnLoParam, double(m_learnLo));
    p->setEffectParamValue(m_learnHiParam, double(m_learnHi));
    if (m_learnHasAutoRange)
        p->setEffectParamValue(QStringLiteral("autoRange"), 0.0);   // → Manual
    m_doc->setModified();
    emit paletteValueChanged(m_paletteId);

    // Rebuild the panel so the noteLow/noteHigh sliders (and the autoRange combo)
    // show the locked-in values. Clear the build key or the rebuild early-returns.
    m_effectBuildKey.clear();
    rebuildEffectDynWidget();
    if (m_learnRangeStatus)   // recreated by the rebuild
        m_learnRangeStatus->setText(tr("Locked: %1–%2")
            .arg(midiNoteLabel(m_learnLo)).arg(midiNoteLabel(m_learnHi)));
}

void LookEditor::slotLearnMidiInput(quint32 universe, quint32 channel,
                                    uchar value, const QString &key)
{
    Q_UNUSED(key)
    if (!m_learning || value == 0)
        return;
    // Notes arrive on input channels 128-255 (note = channel - 128).
    if (channel < 128 || channel > 255)
        return;
    // Honour the effect's selected MIDI source: if it targets one universe
    // (midiSource = 1-based), ignore notes from any other device.
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (p != NULL)
    {
        const int src = int(p->effectParamValues().value(QStringLiteral("midiSource"), 0.0));
        if (src > 0 && quint32(src) != universe + 1)
            return;
    }
    const int note = int(channel) - 128;
    if (note < m_learnLo) m_learnLo = note;
    if (note > m_learnHi) m_learnHi = note;
    if (m_learnRangeStatus)
        m_learnRangeStatus->setText(tr("Low %1 · High %2")
            .arg(midiNoteLabel(m_learnLo)).arg(midiNoteLabel(m_learnHi)));
}

void LookEditor::slotEffectPaletteBindingChanged(int /*index*/)
{
    if (m_loading) return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (!p || p->type() != QLCPalette::Effect) return;
    QComboBox *cb = qobject_cast<QComboBox*>(sender());
    if (!cb) return;
    const QString slot = cb->property("paletteSlot").toString();
    quint32 pid = cb->currentData().toUInt();
    if (pid == QLCPalette::invalidId())
        p->clearEffectPaletteBinding(slot);
    else
        p->setEffectPaletteBinding(slot, pid);
    m_doc->setModified();
    emit paletteValueChanged(m_paletteId);
}

void LookEditor::slotEffectTargetBindingChanged(int /*index*/)
{
    if (m_loading) return;
    QLCPalette *p = m_doc->palette(m_paletteId);
    if (!p || p->type() != QLCPalette::Effect) return;
    QComboBox *cb = qobject_cast<QComboBox*>(sender());
    if (!cb) return;
    const QString slot = cb->property("targetSlot").toString();
    quint32 tid = cb->currentData().toUInt();
    if (tid == StageTarget::invalidId())
        p->clearEffectTargetBinding(slot);
    else
        p->setEffectTargetBinding(slot, tid);
    m_doc->setModified();
    emit paletteValueChanged(m_paletteId);
}

void LookEditor::slotEffectBindInput()
{
    // Minimal implementation: show a message for now.
    // Full input-learn requires subscribing to InputOutputMap events.
    // TODO: implement learn mode like VCWidget::slotInputValueChanged
    QToolButton *btn = qobject_cast<QToolButton*>(sender());
    if (!btn) return;
    btn->setText(tr("(waiting for input…)"));
    // Actual binding stored when input event arrives — wired in full implementation.
}

QString LookEditor::paramLabel(const EffectScript::ParamDef &pd)
{
    return EffectRows::paramLabel(pd);
}
