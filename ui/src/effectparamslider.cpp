/*
  Q Light Controller Plus
  effectparamslider.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QCoreApplication>
#include <QWheelEvent>
#include <QTimer>
#include <cmath>

#include "effectscriptrunner.h"
#include "effectparamslider.h"
#include "qlcpalette.h"
#include "doc.h"

EffectParamSlider::EffectParamSlider(Doc *doc, quint32 paletteId, const EffectScript::ParamDef &def,
                                     double value, const std::function<void(double)> &commit,
                                     const std::function<void(double)> &shown, QWidget *parent)
    : QSlider(Qt::Horizontal, parent)
    , m_doc(doc)
    , m_paletteId(paletteId)
    , m_def(def)
    , m_commit(commit)
    , m_shown(shown)
    , m_settle(new QTimer(this))
{
    setRange(0, steps());
    setPageStep(steps() / 20);
    setMinimumWidth(80);
    setFocusPolicy(Qt::StrongFocus);
    // Painted from its own value, not the shared native cell (the Look
    // Editor's sliders, for the same reason: on macOS a dragged native
    // slider shows its value in every sibling while the page repaints).
    setStyleSheet(
        "QSlider::groove:horizontal{height:4px;background:#4a4a4a;border-radius:2px;}"
        "QSlider::sub-page:horizontal{background:#2f7fd1;border-radius:2px;}"
        "QSlider::add-page:horizontal{background:#4a4a4a;border-radius:2px;}"
        "QSlider::handle:horizontal{width:13px;margin:-6px 0;border-radius:6px;background:#e0e0e0;}");
    setValue(positionOf(value));
    m_value = value;

    // A key or the wheel: committed once it rests a moment.
    m_settle->setSingleShot(true);
    m_settle->setInterval(450);
    connect(m_settle, &QTimer::timeout, this, &EffectParamSlider::commitNow);
    connect(this, &QSlider::valueChanged, this, [this](int pos) {
        preview(valueAt(pos));
        if (!isSliderDown())
            m_settle->start();
    });
    connect(this, &QSlider::sliderReleased, this, &EffectParamSlider::commitNow);
}

EffectParamSlider::~EffectParamSlider()
{
    // Taken away mid-move: the effect as it was, never a half-made change.
    restore();
}

void EffectParamSlider::wheelEvent(QWheelEvent *e)
{
    // Over a page being scrolled: the page's, not a setting's change.
    if (!hasFocus())
    {
        e->ignore();
        return;
    }
    QSlider::wheelEvent(e);
}

namespace
{
/* Passes a wheel on to the parent while the widget has no focus. */
class WheelGuard final : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        QWidget *w = qobject_cast<QWidget *>(watched);
        if (event->type() == QEvent::Wheel && w != nullptr && !w->hasFocus())
        {
            if (w->parentWidget() != nullptr)
                QCoreApplication::sendEvent(w->parentWidget(), event);
            return true;
        }
        return QObject::eventFilter(watched, event);
    }
};
}

void EffectParamSlider::wheelOnlyWhenFocused(QWidget *w)
{
    if (w == nullptr)
        return;
    w->setFocusPolicy(Qt::StrongFocus);
    w->installEventFilter(new WheelGuard(w));
}

double EffectParamSlider::valueAt(int pos) const
{
    if (m_def.max <= m_def.min)
        return m_def.defaultValue;
    double v = m_def.min + (m_def.max - m_def.min) * double(pos) / steps();
    // A setting in whole steps (a seed, a count over a wide range) stays whole.
    if (m_def.max - m_def.min >= 20.0 && m_def.unit.isEmpty())
        v = std::round(v * 10.0) / 10.0;
    return qBound(double(m_def.min), v, double(m_def.max));
}

int EffectParamSlider::positionOf(double value) const
{
    if (m_def.max <= m_def.min)
        return 0;
    return qBound(0, int(std::lround((value - m_def.min) / (m_def.max - m_def.min) * steps())), steps());
}

void EffectParamSlider::preview(double value)
{
    QLCPalette *p = m_doc.isNull() ? nullptr : m_doc->palette(m_paletteId);
    if (p == nullptr)
        return;
    if (!m_previewing)
    {
        m_had = p->effectParamValues().contains(m_def.name);
        m_was = p->effectParamValues().value(m_def.name);
        m_previewing = true;
    }
    m_value = value;
    p->setEffectParamValue(m_def.name, value);
    if (m_doc->effectScriptRunner() != nullptr)
        m_doc->effectScriptRunner()->updateEffectParams(m_paletteId);
    if (m_shown)
        m_shown(value);
}

void EffectParamSlider::restore()
{
    if (!m_previewing)
        return;
    m_previewing = false;
    QLCPalette *p = m_doc.isNull() ? nullptr : m_doc->palette(m_paletteId);
    if (p == nullptr)
        return;
    if (m_had)
        p->setEffectParamValue(m_def.name, m_was);
    else
        p->removeEffectParamValue(m_def.name);
    if (m_doc->effectScriptRunner() != nullptr)
        m_doc->effectScriptRunner()->updateEffectParams(m_paletteId);
}

void EffectParamSlider::commitNow()
{
    m_settle->stop();
    if (!m_previewing)
        return;
    const double v = m_value;
    // Put back first: the commit makes the change (and its undo step) from
    // the effect as it was. It may rebuild the page, this slider with it.
    restore();
    if (m_commit)
        m_commit(v);
}
