/*
  Q Light Controller Plus
  spotterstatus.cpp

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

#include <climits>

#include <QObject>

#include "spotterstatus.h"
#include "outputrulekeeper.h"

namespace
{
/* The Akai and Novation 128-colour palettes share these entries (the layout
   files' lampColours table). */
const uchar kOff = 0, kDimWhite = 2, kWhite = 3, kRed = 5, kAmber = 9, kYellow = 13, kGreen = 21;

/* The MIDI channel offsets of a board's lamp behaviours (the profile's
   "MidiChannel" is this plus the line's): Akai's 100% brightness, pulse
   (1/2 note) and blink (1/16 and 1/2 note) channels; Novation's static and
   pulse. */
const int kApcSteady = 6, kApcPulse = 10, kApcFast = 12, kApcBlink = 15;
const int kLpStatic = 0, kLpPulse = 2;
/* The APC40 mkII's solid lamp is its channel 0, the profile's own (the repo's profile gives its pads no MidiChannel). */
const int kApc40Steady = 0;

/* The MIDI plugin halves what it is sent, so a 7-bit velocity goes out doubled. */
uchar wire(uchar velocity)
{
    return velocity >= 127 ? UCHAR_MAX : uchar(velocity * 2);
}

/* The console's own steps, in ticks (SpotterStatus::TickMs each). */
int period(SpotterStatus::Pattern p)
{
    switch (p)
    {
        case SpotterStatus::Pulse: return 8;
        case SpotterStatus::Blink: return 4;
        case SpotterStatus::FastFlash: return 2;
        case SpotterStatus::Alternate: return 4;
        default: return 1;
    }
}

/* Whether step @p tick of the pattern is its "on" half. */
bool onHalf(SpotterStatus::Pattern p, int tick)
{
    const int n = period(p);
    const int t = ((tick % n) + n) % n;
    return t < n / 2;
}

bool nativeOn(SpotterStatus::Dialect d, SpotterStatus::Pattern p, int *channel)
{
    if (d == SpotterStatus::ApcRgb || d == SpotterStatus::Apc40Rgb)
    {
        switch (p)
        {
            case SpotterStatus::Pulse: *channel = kApcPulse; return true;
            case SpotterStatus::Blink: *channel = kApcBlink; return true;
            case SpotterStatus::FastFlash: *channel = kApcFast; return true;
            default: return false;
        }
    }
    if (d == SpotterStatus::LaunchpadRgb && p == SpotterStatus::Pulse)
    {
        *channel = kLpPulse;
        return true;
    }
    return false;
}

int steadyChannel(SpotterStatus::Dialect d)
{
    return d == SpotterStatus::ApcRgb ? kApcSteady : d == SpotterStatus::Apc40Rgb ? kApc40Steady
           : d == SpotterStatus::LaunchpadRgb ? kLpStatic : -1;
}
}

/*****************************************************************************
 * The state
 *****************************************************************************/

SpotterStatus::State SpotterStatus::of(const OutputRuleKeeper *k, quint32 id, bool *needed)
{
    if (needed != nullptr)
        *needed = false;
    if (k == nullptr)
        return NoPhone;
    /* The phone page's own reading of each hazard on their list (WebAccessSpotter::
       stateJson()): GO, REFUSED, CUT, READY, STANDBY, and the armed Running ones. */
    bool firing = false, refused = false, cut = false, ready = false, standby = false, armed = false;
    bool called = false;
    const QList<quint32> hazards = k->hazardsOf(id);
    for (quint32 hz : hazards)
    {
        if (!k->isBurstHazard(hz))
        {
            // On is on, whatever its kind: armed is only the leave for it.
            firing = firing || k->hazardLive(hz);
            armed = armed || k->isSpotterArmed(id);
            // One they must hold as well: armed and holding is their part of the GO.
            ready = ready || (k->mustHold(hz) && k->isSpotterArmed(id) && k->isSpotterHolding(id));
            continue;
        }
        called = called || k->hazardHoldCall(hz) != OutputRuleKeeper::NoCall;
        if (k->hazardLive(hz))
        {
            firing = true;
            continue;
        }
        // A dry run: their part is in, and stays in while they hold; nothing is out.
        if (k->hazardDryRunning(hz))
        {
            ready = true;
            continue;
        }
        switch (k->hazardHoldCallFor(hz, id))
        {
            case OutputRuleKeeper::CallRefused: refused = true; break;
            case OutputRuleKeeper::CallReady: ready = true; break;
            case OutputRuleKeeper::CallStandby: standby = true; break;
            case OutputRuleKeeper::NoCall:
                if (k->hazardResumable(hz) || k->hazardCutBySpotter(hz))
                    cut = true;
                break;
        }
    }
    if (firing)
        return Firing;
    if (!k->spotterPhoneHere(id))
    {
        // Nobody answers: a call out for them is what needs a hand.
        if (needed != nullptr)
            *needed = called;
        return NoPhone;
    }
    if (refused)
        return Refused;
    if (cut)
        return Cut;
    if (ready)
        return Ready;
    if (standby)
        return Standby;
    if (armed)
        return Armed;
    return Safe;
}

QString SpotterStatus::word(State state)
{
    switch (state)
    {
        case NoPhone: return QObject::tr("NO PHONE");
        case Safe: return QObject::tr("SAFE");
        case Standby: return QObject::tr("STANDBY");
        case Ready: return QObject::tr("READY");
        case Refused: return QObject::tr("REFUSED");
        case Firing: return QObject::tr("ACTIVE");
        case Cut: return QObject::tr("CUT");
        case Armed: return QObject::tr("ARMED");
        case StateCount: break;
    }
    return QString();
}

QString SpotterStatus::meaning(State state)
{
    switch (state)
    {
        case NoPhone: return QObject::tr("no phone is paired and answering for this spotter");
        case Safe: return QObject::tr("the phone is there; not holding, nothing called");
        case Standby: return QObject::tr("the call is out and they are not holding yet");
        case Ready: return QObject::tr("holding after the call: their part of the GO is in");
        case Refused: return QObject::tr("they were holding before the call: let go, then press again");
        case Firing: return QObject::tr("their hazard is out now");
        case Cut: return QObject::tr("they let go mid-cue, or the limit cut it");
        case Armed: return QObject::tr("their Running hazard is armed: it runs on its cues (a laser safety officer)");
        case StateCount: break;
    }
    return QString();
}

QList<SpotterStatus::State> SpotterStatus::allStates()
{
    return { NoPhone, Safe, Standby, Ready, Refused, Firing, Cut, Armed };
}

SpotterStatus::Look SpotterStatus::look(State state, bool urgent)
{
    Look l;
    l.state = state;
    l.word = word(state);
    l.urgent = urgent && state == NoPhone;
    auto set = [&l](uchar palette, const QString &name, const QColor &colour, Pattern p, const QString &pname) {
        l.palette = palette;
        l.colourName = name;
        l.colour = colour;
        l.pattern = p;
        l.patternName = pname;
    };
    switch (state)
    {
        case NoPhone:
            if (l.urgent)
                set(kRed, QObject::tr("red"), QColor(0xff, 0x00, 0x00), FastFlash, QObject::tr("fast flash"));
            else
                set(kOff, QObject::tr("off"), QColor(0x00, 0x00, 0x00), Dark, QObject::tr("dark"));
            break;
        case Safe:
            set(kGreen, QObject::tr("green"), QColor(0x00, 0xff, 0x00), Steady, QObject::tr("steady"));
            break;
        case Standby:
            set(kAmber, QObject::tr("amber"), QColor(0xff, 0x54, 0x00), Pulse, QObject::tr("slow pulse"));
            break;
        case Ready:
            set(kYellow, QObject::tr("yellow"), QColor(0xff, 0xff, 0x00), Steady, QObject::tr("steady"));
            break;
        case Refused:
            set(kRed, QObject::tr("red and white"), QColor(0xff, 0x00, 0x00), Alternate, QObject::tr("alternating"));
            l.altColour = QColor(0xff, 0xff, 0xff);
            l.paletteAlt = kWhite;
            break;
        case Firing:
            set(kRed, QObject::tr("red"), QColor(0xff, 0x00, 0x00), Steady, QObject::tr("steady"));
            break;
        case Cut:
            set(kDimWhite, QObject::tr("white"), QColor(0x7f, 0x7f, 0x7f), Dim, QObject::tr("dim"));
            break;
        case Armed:
            set(kYellow, QObject::tr("yellow"), QColor(0xff, 0xff, 0x00), Blink, QObject::tr("slow blink"));
            break;
        case StateCount:
            break;
    }
    return l;
}

QString SpotterStatus::lookText(const Look &look)
{
    if (look.pattern == Dark)
        return QObject::tr("dark");
    return QObject::tr("%1, %2").arg(look.colourName, look.patternName);
}

/*****************************************************************************
 * The board
 *****************************************************************************/

bool SpotterStatus::isStatusBoard(const QString &profileName)
{
    return dialectFor(profileName, true) != Plain;
}

SpotterStatus::Dialect SpotterStatus::dialectFor(const QString &profileName, bool rgbPad)
{
    const QString n = profileName.toLower();
    // The P1-M's screen says the words: its panels' LEDs need no colour (ControlMap::statusDialect() picks its panels).
    if (n == QLatin1String("icon p1-m"))
        return LabelledPanel;
    if (!rgbPad)
        return Plain;
    if (n.contains(QLatin1String("apc mini mk2")))
        return ApcRgb;
    if (n.contains(QLatin1String("apc40 mkii")))
        return Apc40Rgb;
    // The first Launchpad has red and green only, no palette.
    if (n.contains(QLatin1String("launchpad")) && n != QLatin1String("novation launchpad"))
        return LaunchpadRgb;
    return Plain;
}

SpotterStatus::Pattern SpotterStatus::plainPattern(State state, bool urgent)
{
    switch (state)
    {
        case NoPhone: return urgent ? FastFlash : Dark;
        case Safe: return Pulse;
        case Standby: return Blink;
        case Ready: return FastFlash;
        case Refused: return FastFlash;
        case Firing: return Steady;
        case Cut: return Pulse;
        case Armed: return Blink;
        case StateCount: break;
    }
    return Dark;
}

SpotterStatus::Pattern SpotterStatus::panelPattern(State state, bool urgent)
{
    switch (state)
    {
        case NoPhone: return urgent ? FastFlash : Dark;
        case Safe: return Dark;
        case Standby: return FastFlash;
        case Ready: return Steady;
        case Refused: return FastFlash;
        case Firing: return Steady;
        case Cut: return Dark;
        case Armed: return Steady;
        case StateCount: break;
    }
    return Dark;
}

bool SpotterStatus::needsTick(const Look &look, Dialect dialect)
{
    // The P1-M flashes its own LED.
    if (dialect == LabelledPanel)
        return false;
    const Pattern p = dialect == Plain ? plainPattern(look.state, look.urgent) : look.pattern;
    int channel = 0;
    switch (p)
    {
        case Pulse:
        case Blink:
        case FastFlash:
            return !nativeOn(dialect, p, &channel);
        case Alternate:
            return true;
        default:
            return false;
    }
}

SpotterStatus::PadLamp SpotterStatus::padLamp(const Look &look, Dialect dialect, int tick)
{
    PadLamp out;
    if (dialect == LabelledPanel)
    {
        // A Mackie LED: velocity 127 on, 1 the board's flash, 0 off (the plugin halves the value).
        switch (panelPattern(look.state, look.urgent))
        {
            case Steady: out.value = UCHAR_MAX; break;
            case FastFlash: out.value = wire(1); break;
            default: out.value = 0; break;
        }
        return out;
    }
    const int steady = steadyChannel(dialect);
    out.midiChannel = steady;
    const bool plain = dialect == Plain;
    const Pattern p = plain ? plainPattern(look.state, look.urgent) : look.pattern;
    const uchar lit = plain ? UCHAR_MAX : wire(look.palette);
    const uchar dark = 0;
    switch (p)
    {
        case Dark:
            out.value = dark;
            break;
        case Steady:
            out.value = lit;
            break;
        case Dim:
            out.value = plain ? 30 : wire(look.palette);
            break;
        case Alternate:
            if (plain)
                out.value = onHalf(p, tick) ? lit : uchar(30);
            else
                out.value = wire(onHalf(p, tick) ? look.palette : look.paletteAlt);
            break;
        case Pulse:
        case Blink:
        case FastFlash:
        {
            int channel = 0;
            if (nativeOn(dialect, p, &channel))
            {
                out.value = lit;
                out.midiChannel = channel;
            }
            else
            {
                out.value = onHalf(p, tick) ? lit : dark;
            }
            break;
        }
    }
    return out;
}

QList<SpotterStatus::PadLamp> SpotterStatus::cycle(const Look &look, Dialect dialect)
{
    QList<PadLamp> out;
    if (!needsTick(look, dialect))
    {
        out << padLamp(look, dialect, 0);
        return out;
    }
    const Pattern p = dialect == Plain ? plainPattern(look.state, look.urgent) : look.pattern;
    for (int t = 0; t < period(p); ++t)
        out << padLamp(look, dialect, t);
    return out;
}

QString SpotterStatus::dialectNote(Dialect dialect)
{
    switch (dialect)
    {
        case ApcRgb:
        case Apc40Rgb:
            return QObject::tr("The board pulses and blinks its own pads; a pad that alternates two colours is "
                               "stepped by the console.");
        case LaunchpadRgb:
            return QObject::tr("The board pulses its own pads; every other blink is stepped by the console.");
        case LabelledPanel:
            return QObject::tr("The P1-M's screen writes each spotter's name and state on the panel; its light is "
                               "off (nothing needed), flashing (needs a hand) or on (holding or out).");
        case Plain:
            break;
    }
    return QObject::tr("This lamp has no colours: the console steps its level and blink itself, so a few states share "
                       "a look. Press the pad to read its state in the footer.");
}
