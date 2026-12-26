/*
  Q Light Controller Plus
  effectparamslider.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef EFFECTPARAMSLIDER_H
#define EFFECTPARAMSLIDER_H

#include <QPointer>
#include <QSlider>
#include <functional>

#include "effectscript.h"

class QTimer;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * A live slider for one setting of an effect, on a Show Tree layer page's
 * effect row (the designer's slider, where the cue is).
 *
 * While it moves, the effect changes at once -- what is on stage follows the
 * handle, as in the designer -- without a rebuilt page. Before the first
 * change it asks begin() which palette to play the change on: the one
 * playing (this cue's own one-off, or a shared palette changed Everywhere)
 * or a copy for this cue made there and then, so a shared palette's other
 * cues never follow a This cue change. Let go (or stop turning the wheel /
 * pressing keys for a moment), or have the page taken away, and the value
 * goes to commit(), which keeps it: one undo step.
 */
class EffectParamSlider final : public QSlider
{
    Q_OBJECT

public:
    /** @p paletteId: the effect palette playing it now (what moves while
     *  the handle does). @p commit: the change for real. @p shown: told
     *  each value while it moves (the row's text). */
    EffectParamSlider(Doc *doc, quint32 paletteId, const EffectScript::ParamDef &def, double value,
                      const std::function<void(double)> &commit,
                      const std::function<void(double)> &shown = nullptr, QWidget *parent = nullptr);
    /** @p begin: the palette a change plays on (invalid: none, the move
     *  does nothing); unset, @p paletteId's own. @p context: what a commit
     *  queued as the slider goes needs alive (the page's view). */
    void setBegin(const std::function<quint32()> &begin, QObject *context);
    /** The palette the move plays on now (a copy once begin() made one). */
    quint32 paletteId() const { return m_paletteId; }
    ~EffectParamSlider() override;

    /** The setting's value at slider position @p pos (0..steps()). */
    double valueAt(int pos) const;
    /** The slider position nearest @p value. */
    int positionOf(double value) const;
    static constexpr int steps() { return 1000; }

    /** Whether a value is playing that is not committed yet. */
    bool previewing() const { return m_previewing; }
    /** Set from elsewhere (a board's fader): the handle goes to @p value and
     *  nothing plays or is kept. Not while it is being moved here. */
    void follow(double value);
    /** Commit what is playing now (tests; let go does it). */
    void commitNow();

    /** @p w takes the wheel only once it has focus (clicked or tabbed
     *  to): scrolling a page over it scrolls the page, never changes it. */
    static void wheelOnlyWhenFocused(QWidget *w);

protected:
    void wheelEvent(QWheelEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    void preview(double value);
    void restore();
    /** Taken away mid-move: kept, by commit() once the page is done. */
    void commitLater();

private:
    QPointer<Doc> m_doc;
    quint32 m_paletteId;
    EffectScript::ParamDef m_def;
    std::function<void(double)> m_commit;
    std::function<void(double)> m_shown;
    std::function<quint32()> m_begin;
    QPointer<QObject> m_context;
    QTimer *m_settle;
    bool m_previewing = false;
    bool m_forked = false;      //!< begin() made a copy: the move is kept there
    bool m_had = false;         //!< the palette set it before the move
    double m_was = 0.0;
    double m_value = 0.0;
};

/** @} */

#endif
