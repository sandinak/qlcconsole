/*
  Q Light Controller Plus
  lookeditor.h

  Fork-owned inline editor for a single palette ("look"), shown at the
  bottom of the Programming tab's canvas when a look is selected. Controls
  adapt to the palette type:
    - Color   : color picker
    - Dimmer  : intensity slider
    - PanTilt : X/Y grid (the VC XY pad widget)
    - Beam    : 3 sliders (Focus, Frost, Iris)
    - Gobo/Shutter and other single-value types : slider + named-capability
      picker with gobo/effect image thumbnails and a live preview

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef LOOKEDITOR_H
#define LOOKEDITOR_H

#include <QWidget>
#include <QFormLayout>
#include <QPointer>
#include <QLabel>
#include <QColor>
#include <functional>
#include "qlcui_export.h"
#include "effectfit.h"
#include "effectscript.h"
#include "scene.h"

class QStackedWidget;
class QColorDialog;
class QScrollArea;
class QBoxLayout;
class VCXYPadArea;
class CapabilityBar;
class PathDrawWidget;
class GradientDirectionWidget;
class QSlider;
class QCheckBox;
class QDoubleSpinBox;
class LineSpreadPreview;
class LinePlanView;
class QComboBox;
class QPushButton;
class QLabel;
class QLineEdit;
class QToolButton;
class QLCChannel;
class QLCPalette;
class Scene;
class Doc;

/** @addtogroup ui_functions
 * @{
 */

class QLC_UI_EXPORT LookEditor final : public QWidget
{
    Q_OBJECT

public:
    LookEditor(Doc *doc, QWidget *parent = nullptr);
    ~LookEditor();

    /** The scene whose targets the edited palette applies to. Used to warn
     *  when e.g. a Gobo look has no target fixture that supports gobos. */
    void setContextScene(Scene *scene);

    /** The palette currently shown (invalidId() if none) — lets a caller that
     *  changed a palette's value from outside this widget (e.g. a control
     *  surface nudging pan/tilt directly on the engine side) ask for a
     *  redisplay via setPalette(paletteId()) without needing to track the
     *  id itself. */
    quint32 paletteId() const { return m_paletteId; }

    /** A line under the title saying where this palette is being shown, e.g.
     *  "trying it on <look>" when it isn't in the look on the canvas. Empty
     *  hides it. Set by the Programming tab, which owns the preview. */
    void setTrialNote(const QString &text);
    QString trialNote() const;

    /** The Used by line (docs/design/PROGRAMMING_ROLE_DESIGN.md P-D13): where the
     *  edited palette is used, rich text whose links the host follows
     *  (usedByLinkActivated). Empty hides it. Either tab may set it. */
    void setUsedBy(const QString &html);
    /** The line as plain text (tests). */
    QString usedByText() const;

    /** The other looks selected with the one shown (the Workbench's rows):
     *  those of the shown look's type are edited with it -- a colour pick or
     *  a level sets each of them, ONE undo step for all -- and a line says
     *  so, naming the selected looks of another type it leaves alone. A
     *  look shown afresh (another palette) edits alone again. */
    void setAlsoEditing(const QList<quint32> &paletteIds);
    /** The looks edited with the one shown (of its type, still there). */
    QList<quint32> alsoEditing() const;
    /** What the line says (empty: hidden). */
    QString alsoNote() const;

    /** @name Encoder banks (EncoderBank: a MIDI controller's encoders)
     *  A turn sets the control the shown look's own page has for the
     *  attribute -- the same edit and the same undo step as a hand on it.
     *  @a bank / @a slot are EncoderBank's: Intensity for a Dimmer look,
     *  Colour (hue, saturation, R G B, W A UV) for a Colour look, Position
     *  (pan, tilt) for a Pan / tilt look, Beam (zoom, focus, iris, frost)
     *  and Gobo for the Beam, Zoom and Gobo looks. A Strobe look takes the
     *  Beam bank's Strobe (its rate), a Shutter look its Shutter (open,
     *  closed, strobe: range to range), and an Aim at a line takes Position's
     *  first encoder as its Spread (decided, can change). @{ */
    /** Whether the look shown has that control. */
    bool encoderHas(int bank, int slot) const;
    /** Turn it by @a detents (signed); false: the look has no such control. */
    bool encoderAdjust(int bank, int slot, int detents, bool fine);
    /** Back to its default. */
    bool encoderHome(int bank, int slot);
    /** Where it is, 0-1 (a hue is its place round the wheel). */
    bool encoderValue(int bank, int slot, float *norm) const;
    /** What the encoder is called on this look when it is not the bank's
     *  name ("Spread" for an Aim); empty: the bank's name. */
    QString encoderLabel(int bank, int slot) const;
    /** Why this look has nothing to turn on any bank (for the status line);
     *  empty when it has something, or nothing to say. */
    QString encoderHint() const;
    /** @} */

    /** A back button at the head of the editor ("↩ Back"), for a host
     *  that opened it over something else: clicked, backRequested().
     *  Empty hides it. Esc is the host's (it reaches it: the colour
     *  picker, a QColorDialog in here, doesn't take it). */
    void setBackText(const QString &text);
    QString backText() const;

public slots:
    /** Edit the given palette; invalidId() shows the empty page. */
    void setPalette(quint32 paletteId);
    /** The effect's parameter rows read again from the look: something
     *  outside the editor changed its values (Save Positions keeping the
     *  follow spot's pad size). */
    void refreshEffectParams();

signals:
    /** The edited palette's value changed (may affect name/icon — triggers full
     *  tree + canvas update in ProgrammingManager). */
    void paletteChanged(quint32 paletteId);
    /** Emitted when a palette is auto-renamed (e.g. an Effect renamed to its
     *  effect's name), so the source tree can re-reveal it at its new spot. */
    void paletteRenamed(quint32 paletteId);

    /** A live parameter value changed but the palette's name/icon are
     *  unaffected (e.g. effect script param slider). Only refreshes the DMX
     *  preview — does NOT rebuild the look list or palette tree. */
    void paletteValueChanged(quint32 paletteId);

    /** A link in the Used by line was clicked (see setUsedBy()). */
    void usedByLinkActivated(const QString &link);

    /** Emitted at the end of every setPalette() call — on a genuine focus
     *  change (a different look selected on screen) as well as a same-id
     *  redraw (e.g. after a control surface writes a new value into the
     *  currently-shown palette). invalidId() when nothing's shown. Lets an
     *  external listener (e.g. a control-surface overlay) recompute what's
     *  "in use right now" without polling. */
    void lookFocusChanged(quint32 paletteId);

    /** The back button (setBackText()) was clicked. */
    void backRequested();

private slots:
    void slotColorChanged(const QColor &c);
    /** "Wheel / ring" picked: the look names that slot (or none). */
    void slotColourMacroChanged(int index);
    /** The "Gel or K" field's text, or the book's pick, made this look's
     *  gel or white (QLCPalette::colourSource()). */
    void slotGelEntered();
    void slotGelBook();
    void slotRgbSliderChanged();  //!< numbered R/G/B sliders (1-3)
    void slotColorExtraChanged(); //!< White/Amber/UV sliders
    void slotDimmerChanged(int v);
    void slotPanTiltChanged(const QPointF &p);
    void slotAimTargetChanged(int index);
    /** A line target's Spread (and grouping) changed in the Aim page. */
    void slotLineSettingsChanged();
    void slotAimDimWhenBlocked(bool on);
    /** An area target's Point at the centre was ticked or unticked. */
    void slotAimCentreToggled(bool on);
    void slotSingleValueChanged(int v);
    void slotSingleCapabilityPicked(int index);
    /** "Wheel of" changed: list that fixture type's gobos/shutter states. */
    void slotSingleSourcePicked(int index);
    /** A Gobo look's name was typed: it matches by it on other types. */
    void slotGoboNameEdited();
    void slotBeamChanged(int);
    /** Per-look fade override (checkbox + seconds spin) changed. */
    void slotFadeTimeChanged();
    /** The delay or the curve, under More Fade Settings. */
    void slotFadeShapeChanged();

private:
    QSlider *encoderSlider(int bank, int slot) const;
    void setPanTilt(int pan, int tilt);
    /** An Aim at a line: its Spread (an encoder's turn: one param step per gesture). */
    void setSpread(double spread);
    void setColourHsv(float h, float s, float v);
    /** Whether any target fixture of the context scene has a channel in the
     *  given QLCChannel::Group. */
    bool targetsHaveChannelGroup(int group) const;
    /** The context scene has fixtures or groups to warn about */
    bool hasTargets() const;

    /** A representative target-fixture channel of the given group, or NULL.
     *  Used to surface capability (gobo/shutter/strobe) names. */
    const QLCChannel *representativeChannel(int group) const;

public:
    /** One fixture TYPE whose channel of a group can name a gobo/shutter
     *  value: what the "Wheel of" chooser lists. */
    struct ChannelSource
    {
        QString key;                //!< manufacturer/model/mode, for dedup + memory
        QString label;              //!< shown in the chooser
        const QLCChannel *channel;  //!< the channel the palette's value lands on
        quint32 channelIndex = 0;   //!< its index in the fixture
        QList<quint32> fixtures;    //!< the fixtures of this type considered
    };
    /** The fixture types that can show a @p group value: the look's own
     *  targets when it has any that can, otherwise every fixture in the
     *  workspace -- a gobo made from the palette list has no look yet, and
     *  still needs a wheel to pick from. One entry per fixture type, most
     *  numerous first. Uses the same channel the palette writes to
     *  (QLCPalette: the mode's first MSB channel of the group). */
    QList<ChannelSource> singleChannelSources(int group) const;

private:
    /** Fill the named-capability picker from m_singleChannel for value @p v. */
    void fillSingleCapabilities(int v);
    /** The picture in that slot: a unit's swapped glass (the first fixture
     *  of the browsed type that has one, its name in @p swapName), else the
     *  definition's. */
    QString slotPicture(class QLCCapability *cap, QString *swapName = nullptr) const;
    /** What @p cap's slot is called for the units of @p src: the glass they
     *  have loaded there under a name (FixtureGlass), "Dots — Moon loaded in
     *  1 of 3" when only some do, else the definition's name. @p loaded: the
     *  loaded glass's name, if any unit has one there. */
    QString slotLabel(const ChannelSource &src, const class QLCCapability *cap, QString *loaded = nullptr) const;
    /** The name a Gobo/Shutter look's value @p v goes by on the wheel being
     *  browsed: a loaded glass's name, else capabilityNameAt(). */
    QString singleSlotNameAt(int v) const;

    /** True if any target fixture has the given QLCChannel::PrimaryColour
     *  emitter channel (White/Amber/UV). */
    bool targetsHaveColour(int primaryColour) const;

    /** Store the Color palette from the picker + White/Amber/UV sliders. */
    void commitColor();
    /** This look is gel/temperature @p source ("" none): its colour the
     *  source's on-screen colour, each light making it with its own LEDs. */
    void applyColourSource(const QString &source);
    /** The gel row's field and note, from the shown look. */
    void showColourSource(const QLCPalette *p);
    /** Show or hide the "this colour is nearly dark" line for the current
     *  slider values (see darkColourWarning()). */
    void updateColorWarning();

public:
    /** The label of a script parameter's row: the same name the Show Tree's
     *  effect rows show (EffectRows::paramLabel), whether or not the script
     *  sets a `label`. */
    static QString paramLabel(const EffectScript::ParamDef &pd);

    /** What to tell the user about a colour look this dark, or an empty
     *  string when it is bright enough to need no comment. A colour look is a
     *  LEVEL on every fixture that mixes colour -- the dimmer scales it, it
     *  cannot raise it -- so "red" at 4% leaves RGB heads dark while a
     *  colour-wheel head, which only takes the hue, still shines. */
    static QString darkColourWarning(const QColor &rgb, const QColor &wauv);

    /** The named slots a Colour look can name on the colour wheels and
     *  rings of the look's targets (else of every fixture in the show):
     *  "off", "Blue", "Red/Yellow-Chase"... each once, wheel order. With
     *  @p colours, each one's colour (invalid for a chase). */
    QStringList colourSlotNames(QList<QColor> *colours = nullptr) const;

private:

    /** Capability name covering value v on the channel, or empty. */
    QString capabilityNameAt(const QLCChannel *ch, int v) const;

    /** Refresh the gobo/shutter image preview for value v on m_singleChannel
     *  (hides the preview when there's no Picture-preset capability). */
    void updateSinglePreview(int v);

private:
    Doc *m_doc;
    /** Null once the scene is deleted (Build, an undo, the Show Tree): a
        host that did not hand over nullptr first leaves no dangling one. */
    QPointer<Scene> m_contextScene;
    quint32 m_paletteId;
    bool m_loading;
    //!< "<paletteId>|<scriptPath>" the effect param panel was last built for, so
    //!< a redundant rebuild (selection often emits twice) is skipped — rebuilding
    //!< in place left a ghost set of sliders painted under the live ones.
    QString m_effectBuildKey;
    /** The effect's parameter rows as built: each param's field, for
     *  greying one that doesn't count now (EffectScript activeWhen: the
     *  follow spot's Width on Subject under a Framing). */
    QList<EffectScript::ParamDef> m_shownParamDefs;
    QHash<QString, QPointer<QWidget>> m_paramFields;
    QPointer<QFormLayout> m_paramForm;
    QPointer<QWidget> m_colourField;              ///< the Front / Behind swatches
    QPointer<QPushButton> m_colourSwatch[2];
    std::function<QColor(const QColor &, const QString &)> m_colourAsker;
    std::function<bool(int, const QColor &)> m_colourSetter;
    /** Colours on Fire (Fire Spread's switch) put on Front and Behind:
     *  a colour picked on a swatch shows. */
    void switchToFrontAndBehind();
    void refreshColourSwatches();
    QPointer<QLabel> m_colourSource;              ///< "Colours: ..." which ones play
    void refreshColourSource();
public:
    /** One line: which colours the edited effect plays now -- the Colour
     *  looks under it, else the look's, else its own (the rule
     *  EffectInstance::sceneLookColours() reads by). Empty: it takes none. */
    QString colourSourceText() const;
    QLabel *colourSourceLabel() const { return m_colourSource; }
private:
public:
    /** Grey the parameter rows that don't count with the look's values
     *  now, each saying why ("Set by Framing: Waist Up"). */
    void updateEffectParamActivity();
    /** The speed the effect shown is on (SpeedMasters), as the page was built. */
    int m_effectSpeed = 0;

    /** The faint tint behind one effect's block of settings: the window
     *  colour a few percent toward the highlight (@a alternate: a little
     *  more, for the next effect's block). Every theme's own colours. */
    static QColor settingsTint(const QPalette &pal, bool alternate);
    /** For tests: the tint the settings block paints now, and its pane. */
    QColor effectSettingsTint() const;
    QWidget *effectSettingsPane() const { return m_effectDynWidget; }

    /** The Colour looks under the edited effect in the context scene, in
     *  order (front first): what Colours "Front and Behind" plays. */
    QList<quint32> effectColourLooks() const;
    /** Pick the colour of the @a slot-th (0 front, 1 behind) Colour look
     *  under the effect: edits it, or adds it under the effect, as one
     *  undo step. @a colour invalid: asks with the colour picker. */
    bool pickEffectColour(int slot, const QColor &colour = QColor());
    /** In place of the colour dialog (tests): false/invalid cancels. */
    typedef std::function<QColor(const QColor &initial, const QString &title)> ColourAsker;
    void setColourAsker(const ColourAsker &asker) { m_colourAsker = asker; }
    /** A host that owns the effect's colours itself (the Show Tree's effect
     *  designer, whose own colours are its draft's, not a scene's): the
     *  swatches hand it the colour for slot 0 (front) / 1 (behind) to make
     *  or change. Returns false if it refused. */
    typedef std::function<bool(int slot, const QColor &colour)> ColourSetter;
    void setColourSetter(const ColourSetter &setter) { m_colourSetter = setter; }
private:

    QLineEdit *m_nameEdit;   //!< editable palette name
    QLabel    *m_title;      //!< "used by N scene(s)" info line
    QLabel    *m_warning;
    QLabel    *m_trialNote;   //!< see setTrialNote()
    QLabel    *m_alsoNote = nullptr;   //!< see setAlsoEditing()
    /** setAlsoEditing()'s looks, as given (any type). */
    QList<quint32> m_alsoGiven;
    /** Whether looks of @a type are edited together (their page's every
     *  edit is editValue()'s): not an Aim, an effect or a Formation. */
    static bool editsTogether(int type);
    void updateAlsoNote();
    QLabel    *m_usedBy;      //!< see setUsedBy()

    // Per-look fade override row (per scene+palette; hidden when no context
    // scene or for Effect palettes, which the script runner fades itself).
    // Each spin's minimum is a special "step" value meaning "fall back to the
    // chaser step / scene fade" (independent in vs out — a pulse = 0 in, slow out).
    QWidget        *m_fadeRow = nullptr;
    /* Under More Fade Settings (UX-86): the look's delay and its curve. */
    class MoreFold *m_fadeMore = nullptr;
    QWidget        *m_fadeMoreRow = nullptr;
    class FadeTimeSpin *m_fadeDelay = nullptr;
    QComboBox      *m_fadeCurve = nullptr;
    void showFadeMore();
    class FadeTimeSpin *m_fadeInSpin = nullptr;
    class FadeTimeSpin *m_fadeOutSpin = nullptr;
    QLabel *m_fadeInLabel = nullptr;
    QLabel *m_fadeOutLabel = nullptr;
    QStackedWidget *m_stack;
    int m_pageFormation = -1;
    class FormationEditor *m_formationEditor = nullptr;
public:
    /** The Formation page's editor (tests). */
    FormationEditor *formationEditor() const { return m_formationEditor; }
private:
    int m_pageEmpty = -1, m_pageColor = -1, m_pageDimmer = -1, m_pagePanTilt = -1, m_pageAim = -1,
        m_pageBeam = -1, m_pageSingle = -1, m_pageStrobe = -1;

    QColorDialog *m_colorDialog;
    //!< Numbered (1-6) sliders mirroring the PMJ-style control surface fader
    //!< mapping (PMJOverlay::slotRoleActivated's Level case) so it's visible
    //!< on screen which physical fader does what.
    QSlider *m_redSlider, *m_greenSlider, *m_blueSlider; //!< 1, 2, 3
    QSlider *m_whiteSlider, *m_amberSlider, *m_uvSlider; //!< 4, 5, 6 — extra colour emitters
    QWidget *m_whiteRow, *m_amberRow, *m_uvRow;          //!< hidden when absent
    CapabilityBar *m_dimmerBar; //!< gradient + strobe region marks
    QScrollArea *m_colourScroll = NULL; //!< the colour page: scrolls rather than overlaps
    QWidget *m_colourBody = NULL;
    QBoxLayout *m_colourFlow = NULL;    //!< picker + sliders, side by side or stacked
    void colourFlow();
    bool m_swatchEmitters = false; //!< W/A/UV set by a stage swatch (Blacklight)
    QLabel *m_colourName;      //!< the stage colour nearest the picker's
    QLabel *m_colorWarning;    //!< "nearly dark" note under the colour page
    /* "Wheel / ring": a slot of the targets' colour wheels and rings by
       name -- a ring's chases are no colour, so only a name picks them. */
    QWidget   *m_macroRow = nullptr;
    QComboBox *m_macroCombo = nullptr;   //!< data: the slot name ("" nearest)
    QWidget   *m_gelRow = nullptr;      //!< Gel or K: a gel by number, a white by temperature
    QLineEdit *m_gelEdit = nullptr;
    QToolButton *m_gelBook = nullptr;   //!< the swatch book (GelPicker)
    QLabel    *m_gelNote = nullptr;     //!< "L201 Full C.T. Blue: each light makes it…"
    bool m_applyingSource = false;      //!< a source is being applied: keep it
    /** Fill the "Wheel / ring" chooser for @p p; hidden when no target has
     *  a colour wheel or ring. */
    void fillColourMacros(const QLCPalette *p);
    QLabel *m_dimmerValue;
    void showDimmerLevel(int v);
    QLabel *m_dimmerCap;       //!< capability name at current intensity (strobe etc.)
    VCXYPadArea *m_xyPad;
    QComboBox   *m_aimTargetCombo;  //!< stage target for Aim palettes
    /* A line target's controls (docs/design/LINE_TARGET_DESIGN.md), shown only when
       the look aims at a line. */
    QWidget *m_lineBox = nullptr;
    QSlider *m_lineSpreadSlider = nullptr;       //!< -50..50 = -5..+5
    QDoubleSpinBox *m_lineSpreadSpin = nullptr;
    QComboBox *m_lineGroupCombo = nullptr;       //!< data: LineSpread group
    QComboBox *m_lineCrossCombo = nullptr;       //!< data: LineSpread::Cross
    QCheckBox *m_lineShareCheck = nullptr;
    QComboBox *m_lineOrderCombo = nullptr;       //!< data: LineSpread::Order
    LineSpreadPreview *m_linePreview = nullptr;
    /** PanTilt page: where the position lands, with lights in context. */
    LinePlanView *m_ptPlan = nullptr;
    QLabel *m_ptLanding = nullptr;
    void updatePanTiltPlan();
    /* An area target's controls (docs/design/AREA_COVER.md), shown only
       when the look aims at an area with a size: Point at the centre, how
       much the lights in context cover, and the plan of it. */
    QWidget *m_areaBox = nullptr;
    QCheckBox *m_aimCentreCheck = nullptr;
    QLabel *m_aimCover = nullptr;           //!< the cover line, or why there is no plan
    LinePlanView *m_aimPlan = nullptr;
    /** Show the area controls for the look's target, filled from the look
     *  and the lights in context. */
    void syncAreaControls();
    /** An Aim look's line or area setting changed: scenes using it re-aim
     *  and the views are told. */
    void reaimScenesUsingLook();
    /** The stack's minimum width: the current page's, for the pages that
     *  need theirs (Aim, PanTilt, Formation); 200 otherwise. */
    void fitPageWidth();
    /** Show the line controls for the look's target, filled from the look. */
    void syncLineControls();
    bool fillAimTargets(quint32 selected);
    QCheckBox   *m_aimDimBlocked;   //!< Aim: dim heads that can't see the target
    QSlider *m_beamFocusSlider, *m_beamFrostSlider, *m_beamIrisSlider;
    QLabel *m_beamFocusValue, *m_beamFrostValue, *m_beamIrisValue;
    QSlider *m_singleSlider;
    QLabel *m_singleValue;
    QComboBox *m_singleCombo;  //!< named gobo/shutter capabilities
    QLabel *m_singlePreview;   //!< gobo/shutter image for the current value
    const QLCChannel *m_singleChannel; //!< representative chan for the single page
    QLabel *m_singleSourceLabel;       //!< "Wheel of"
    QComboBox *m_singleSourceCombo;    //!< which fixture type's wheel to browse
    QList<ChannelSource> m_singleSources;
    QString m_singleSourceKey;         //!< last type chosen, kept across palettes
    QWidget *m_goboNameRow;            //!< Gobo: "Name on other types"
    QLineEdit *m_goboNameEdit;
    QLabel *m_goboMatches;             //!< Gobo: what each type plays for it
    /** Gobo: the value the look plays on the browsed type (by name, or as
     *  picked for it); -1 when it doesn't apply to it. */
    int goboValueForSource(const QLCPalette *p) const;
    void updateGoboMatches();

    // Strobe page
    QSlider *m_strobeSlider;   //!< 0-100 → rate 0.0-1.0
    QLabel  *m_strobeValue;

    // Effect page
    int m_pageEffect = -1;
    class EffectBrowser *m_effectBrowser = nullptr;   ///< the picker over m_effectScriptCombo
    /** The picker's own window: the browser lives there, out of the way of
     *  the settings once an effect is picked ("taking up too much space when
     *  working WITH an effect"). Every pick applies at once; Cancel puts back
     *  what the look had when it opened. */
    QWidget     *m_effectPicker = nullptr;
    QLabel      *m_effectBasedOnLabel = nullptr;  ///< "based on Fire", grey, under it
    QLabel      *m_effectPickedLabel = nullptr;   ///< what the look runs, over its settings
    QPushButton *m_effectChangeButton = nullptr;  ///< opens the picker
    class QToolButton *m_effectInfoButton = nullptr; ///< "?": what it is, on hover; every setting on a click
    class QTextBrowser *m_effectPickerInfo = nullptr; ///< the picker's account of the one picked
    class QDialog *m_effectDetails = nullptr;     ///< the "?" window
    QString      m_effectSummaryHtml;             ///< description, works with, notes
    QString      m_effectDetailsHtml;             ///< ...and the generator and every setting
    struct EffectSnapshot
    {
        quint32 paletteId = 0xFFFFFFFF;
        QString name, path, script, preset, wled;
        QMap<QString, double> params;
        QMap<QString, QString> strings;
        QMap<QString, QPair<quint32, quint32>> bindings;
    } m_pickerSnapshot;
public:
    /** Open the effect picker over the look being edited. */
    void openEffectPicker();
    /** Close it: keep what was picked, or put back what was there. */
    void closeEffectPicker(bool keep);
    bool effectPickerOpen() const;
    /** The "?" window: what the effect is and what each setting does. */
    void showEffectDetails();
    /** The look's targets include a WLED device (or there's no scene to
     *  tell: then true). */
    bool lookHasWledTarget() const;
    /** A WLED that runs effects among the look's fixtures, driven over
     *  Art-Net / E1.31 rather than WLED's own API: Hold cannot freeze it. */
    bool lookHasWledOverDmx() const;
    /** The fixtures the look is worked on (none known: the picker lists every effect). */
    EffectFit::Targets lookTargets() const;
private:
    void updateEffectHeader();
    /** The grey "based on Fire · 2 changes" under the effect's name, with
     *  what differs on hover (EffectOrigin). */
    void updateBasedOn();
public:
    /** For tests: the "based on" line under the effect's name. */
    QLabel *basedOnLabel() const { return m_effectBasedOnLabel; }
private:
protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;
    void showEvent(QShowEvent *ev) override;
private:
    /** A new effect look shown while the editor was hidden: the picker
     *  opens when it appears (the Show Tree sets the look, then shows). */
    void openPickerForNewEffect();
    QToolButton *m_backButton = nullptr;
    QComboBox   *m_effectScriptCombo;
    QLabel      *m_effectDescLabel;   //!< one-line description below combo
    QLabel      *m_effectNotesLabel;  //!< longer paragraph in edit panel
    QLabel      *m_effectTypesLabel;  //!< "Works with: …" fixture-type chips
    QWidget     *m_effectDynWidget;   //!< rebuilt when script selection changes
    QCheckBox   *m_effectPersistentCb = nullptr; //!< QLCPalette::persistent()
    QPushButton *m_saveAsEffectButton = nullptr;
    QPushButton *m_exportEffectButton = nullptr;
    QPushButton *m_importEffectButton = nullptr;
    /** Script ▾ (Q95): New script… and Edit script… in one button. */
    QAction *m_newScriptButton = nullptr;
    QAction *m_editScriptButton = nullptr;

    // "Learn range" — capture a MIDI controller's lowest/highest played note and
    // write them into this effect's noteLow/noteHigh params (persisted in the
    // palette, so it "locks in" and survives restarts, unlike a script-side
    // learn that lives only in transient JS state).
    QPushButton *m_learnRangeButton = nullptr;
    QLabel      *m_learnRangeStatus = nullptr;
    bool         m_learning = false;
    int          m_learnLo = 127;
    int          m_learnHi = 0;
    QString      m_learnLoParam, m_learnHiParam;
    bool         m_learnHasAutoRange = false;   //!< flip autoRange→Manual on lock
    void startLearnRange();
    void stopLearnRange(bool commit);

    /** Open @p filePath in the in-app or OS editor per the app preference. */
    void openScriptInEditor(const QString &filePath);

private slots:
    void slotNameEdited();
    void slotStrobeChanged(int value);
    void slotEffectScriptChanged(int index);
    /** Save the current Generator + settings as a named Effect (preset). */
    void slotSaveAsEffect();
    /** Export the current Effect to a portable .qxfx (script source + settings). */
    void slotExportEffect();
    /** Import a .qxfx: install its script (if missing) + save the preset. */
    void slotImportEffect();
    /** Create a new effect script from a template and open it in the editor. */
    void slotNewEffectScript();
    /** Pick an effect from a filterable tree rather than a screen-tall list. */
    void slotBrowseEffects();
    /** Open the current Generator's .js in the editor. */
    void slotEditEffectScript();
    void slotEffectParamChanged(int value);
    void slotEffectEnumParamChanged(int index);
    void slotEffectPaletteBindingChanged(int index);
    void slotEffectTargetBindingChanged(int index);
    void slotEffectBindInput();
    /** Toggle Learn-range capture on/off (button click). */
    void slotLearnRangeClicked();
    /** Live MIDI while learning: track lowest/highest note played. */
    void slotLearnMidiInput(quint32 universe, quint32 channel, uchar value,
                            const QString &key);

private:
    void rebuildEffectDynWidget();
    /** Param @p name now @p value: its slider and number follow (no edit
     *  signals), and a wave's Length when it is the cycle param. */
    void syncEffectParamWidgets(const QString &name, double value);
    /** A wave's Length (one cycle, Runs Once / N times) from its rate. */
    void syncEffectCycleLength();

    /** Fill the effect picker combo with presets + raw scripts grouped by
     *  category, and select the entry matching palette @p p. */
    /** WLED's effects by name: a WLED fixture's in the show (its firmware's
     *  list), else the installed WLED definition's. Empty when neither. */
    QStringList wledEffectNames() const;
    void populateEffectPicker(QLCPalette *p);

    /** Auto-set palette name from its value when it still has the factory
     *  default name ("New Color", "New Dimmer", "New Effect"), in the
     *  convention its siblings in the folder share ("Act2 Red"...). */
    void maybeAutoName(QLCPalette *p);

public:
    /** What a palette's value said before an edit, for followName(). */
    struct ValueBefore
    {
        QString name;
        QColor rgb, wauv;
        QString macro;
        QString source;         //!< colour: its gel or temperature
        int value = 0;          //!< intValue1(): dimmer, gobo, shutter
        int strobe = 0;         //!< strobe rate, percent
        QString capability;     //!< gobo / shutter: the slot's name
    };
private:
    ValueBefore valueBefore(const QLCPalette *p) const;
    /** The name follows the value (PaletteNaming): only the part that said
     *  the old value is rewritten; a name of the user's own stays. */
    void followName(QLCPalette *p, const ValueBefore &before, bool shown = true);
    /** Change the shown palette's value with @a change as one undo step on
     *  the palette stack, the name following it in the same step (a drag
     *  -- one press of the mouse, UndoGesture -- is one step). The looks
     *  edited with it (setAlsoEditing()) take the same @a change in that
     *  step. Nested: the outer call keeps the step. */
    void editValue(const std::function<void(QLCPalette *)> &change);
    bool m_inValueEdit = false;
    /** The palette's value and name as this editor last showed or set
     *  them: anything else changing them (Undo) redisplays it. */
    QString m_shownSignature;
    static QString valueSignature(const QLCPalette *p);

};

/** @} */

#endif
