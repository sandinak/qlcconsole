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
 * While it moves, the effect playing it changes at once -- what is on stage
 * follows the handle, as in the designer -- without an undo step or a
 * rebuilt page. Let go (or stop turning the wheel / pressing keys for a
 * moment) and the value is put back and handed to the commit function,
 * which makes the change for real: one undo step, in the scope the page
 * chose (this cue's own, or everywhere). Taken away mid-move (the page
 * rebuilt under it), the effect is put back as it was.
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
    ~EffectParamSlider() override;

    /** The setting's value at slider position @p pos (0..steps()). */
    double valueAt(int pos) const;
    /** The slider position nearest @p value. */
    int positionOf(double value) const;
    static constexpr int steps() { return 1000; }

    /** Whether a value is playing that is not committed yet. */
    bool previewing() const { return m_previewing; }
    /** Commit what is playing now (tests; let go does it). */
    void commitNow();

    /** @p w takes the wheel only once it has focus (clicked or tabbed
     *  to): scrolling a page over it scrolls the page, never changes it. */
    static void wheelOnlyWhenFocused(QWidget *w);

protected:
    void wheelEvent(QWheelEvent *e) override;

private:
    void preview(double value);
    void restore();

private:
    QPointer<Doc> m_doc;
    quint32 m_paletteId;
    EffectScript::ParamDef m_def;
    std::function<void(double)> m_commit;
    std::function<void(double)> m_shown;
    QTimer *m_settle;
    bool m_previewing = false;
    bool m_had = false;         //!< the palette set it before the move
    double m_was = 0.0;
    double m_value = 0.0;
};

/** @} */

#endif
