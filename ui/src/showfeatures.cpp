/*
  Q Light Controller Plus - qlcconsole
  showfeatures.cpp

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

#include <QGlobalStatic>
#include <QStringList>

#include "showfeatures.h"
#include "blockingview.h"

Q_GLOBAL_STATIC(ShowFeatures, s_features)

ShowFeatures::ShowFeatures(QObject *parent)
    : QObject(parent)
{
}

ShowFeatures *ShowFeatures::instance()
{
    return s_features();
}

bool ShowFeatures::isOn(Feature f)
{
    // At exit the holder may be gone: everything is on then.
    return s_features.isDestroyed() || s_features()->on(f);
}

bool ShowFeatures::on(Feature f) const
{
    return !m_off.contains(int(f));
}

void ShowFeatures::setOn(Feature f, bool on)
{
    if (f < 0 || f >= FeatureCount || this->on(f) == on)
        return;
    if (on)
        m_off.remove(int(f));
    else
        m_off.insert(int(f));
    emit changed();
}

void ShowFeatures::reset()
{
    start(QSet<int>(), QSet<int>());
}

/* Told of when only what the show starts without moves, too: that is what
   makes a workspace Custom, and a Settings row off its default. */
void ShowFeatures::start(const QSet<int> &without, const QSet<int> &off)
{
    const bool moved = m_startsOff != without;
    m_startsOff = without;
    if (m_off != off)
        setOffSet(off);
    else if (moved)
        emit changed();
}

QSet<int> ShowFeatures::startsOff(Doc *doc)
{
    return BlockingView::usedByShow(doc) ? QSet<int>() : QSet<int>{ int(Blocking) };
}

void ShowFeatures::restoreDefaults(Doc *doc)
{
    const QSet<int> without = startsOff(doc);
    start(without, without);
}

void ShowFeatures::setOffSet(const QSet<int> &off)
{
    QSet<int> clean;
    for (int f : off)
        if (f >= 0 && f < FeatureCount)
            clean.insert(f);
    if (clean == m_off)
        return;
    m_off = clean;
    emit changed();
}

QString ShowFeatures::key(Feature f)
{
    switch (f)
    {
    case Venues:          return QStringLiteral("Venues");
    case Power:           return QStringLiteral("Power");
    case GrandMaster:     return QStringLiteral("GrandMaster");
    case SpeedMasters:    return QStringLiteral("SpeedMasters");
    case EngineLoad:      return QStringLiteral("EngineLoad");
    case Review:          return QStringLiteral("Review");
    case ControlSurfaces: return QStringLiteral("ControlSurfaces");
    case FocusCalls:      return QStringLiteral("FocusCalls");
    case Blocking:        return QStringLiteral("Blocking");
    default:              return QString();
    }
}

QString ShowFeatures::label(Feature f)
{
    switch (f)
    {
    case Venues:          return tr("Venues");
    case Power:           return tr("Power Estimate");
    case GrandMaster:     return tr("Grand Master");
    case SpeedMasters:    return tr("Speed Masters");
    case EngineLoad:      return tr("Engine Load");
    case Review:          return tr("Show Review");
    case ControlSurfaces: return tr("Control Surfaces");
    case FocusCalls:      return tr("Focus Calls");
    case Blocking:        return tr("Blocking");
    default:              return QString();
    }
}

QString ShowFeatures::description(Feature f)
{
    switch (f)
    {
    case Venues:
        return tr("The venue chip, View ▸ Venue…, and the Lighting Studio's Focus ▸ Venues and "
                  "Focus Report…. A venue applied is still said in the footer");
    case Power:
        return tr("The footer's power estimate, the Fixtures tab's Power folder and its right-click "
                  "Power menu, and the plot's Power overlay");
    case GrandMaster:
        return tr("The footer's Grand Master fader. The Grand Master still works, and while it is below "
                  "full the footer still says so");
    case SpeedMasters:
        return tr("The footer's speed masters. What follows them still does, and a master away from "
                  "its tempo is still said in the footer");
    case EngineLoad:
        return tr("The footer's engine load");
    case Review:
        return tr("Show Review's footer chip, its marks on cues, its re-check after each change, "
                  "and the readiness dialog's Show Review… button");
    case ControlSurfaces:
        return tr("The Control Map's triggers and encoder bank, Assign to Control…, and the Run tab's "
                  "Pad button while the pad has nothing to say. The emergency stop always stays");
    case FocusCalls:
        return tr("Venue Focus…, Edit Focus Calls… and a venue focus cue, in the Lighting Studio, "
                  "the Show Tree and the Run tab");
    case Blocking:
        return tr("Named sets of where the performers stand, chosen cue by cue: the cue page's Blocking "
                  "row, the Lighting Studio's Blocking button and the Library's Blocking folder. Cues "
                  "that use one still do, and Record Moves in Cue stays");
    default:
        return QString();
    }
}

QString ShowFeatures::toAttribute(const QSet<int> &features)
{
    QStringList out;
    for (int f = 0; f < FeatureCount; ++f)
        if (features.contains(f))
            out << key(Feature(f));
    return out.join(QLatin1Char('|'));
}

QSet<int> ShowFeatures::fromAttribute(const QString &attr)
{
    QSet<int> out;
    const QStringList keys = attr.split(QLatin1Char('|'), Qt::SkipEmptyParts);
    for (int f = 0; f < FeatureCount; ++f)
        if (keys.contains(key(Feature(f))))
            out.insert(f);
    return out;
}

/* Asked of the show as it is saved, not as it was opened: a show that has
   come to use blocking with the switch off says so, or it would open on. */
QString ShowFeatures::offAttribute(Doc *doc) const
{
    return toAttribute(QSet<int>(m_off).subtract(startsOff(doc)));
}

QString ShowFeatures::onAttribute(Doc *doc) const
{
    return toAttribute(startsOff(doc).subtract(m_off));
}

void ShowFeatures::setFromAttributes(const QString &off, const QString &on)
{
    m_saidOn = fromAttribute(on);
    start(QSet<int>(), fromAttribute(off));
}

void ShowFeatures::loaded(Doc *doc)
{
    const QSet<int> without = startsOff(doc);
    const QSet<int> off = QSet<int>(m_off).unite(QSet<int>(without).subtract(m_saidOn));
    m_saidOn.clear();
    start(without, off);
}
