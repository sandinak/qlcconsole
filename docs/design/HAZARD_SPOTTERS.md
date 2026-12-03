# Hazard spotters on phones (board Q403 A)

Built on the standby call (Q402) and the Burst limit (Q404). Help:
[fixture-manager.md, Spotters on phones](../features/fixture-manager.md#spotters-on-phones).

## The model

- **Holds.** `OutputRuleKeeper` keeps `kHolds` = 16 holds: hold 0 is this
  computer's **Hazard hold** (the desk role, its input-thread let-go in
  `HazardFastPath`), holds 1..15 are spotters'. Each `HoldLine` has its own
  held flag, let-go count, needs-release flag, phone lease, its own Burst
  fire layer and its own `FaderGate` (flag = its held flag, the shared step
  epoch / grant, the shared Burst-limit deadline, and for a spotter its
  lease).
- **Who holds what.** `setSpotterOf(fixture, name)` gives a Burst hazard a
  spotter by name (saved in `OutputRuleSettings` as `<Spotter Fixture=""
  Name=""/>`). The names, sorted, number the holds; a change of the list
  resets every spotter hold (let go, presses spent) and any change disarms.
  `Hazard::hold` is read under `m_hazardMutex` everywhere a hold was read
  before: `spotterDown()`, `pressStands()`, a step's `Reach` (each hold's
  flag and let-go count, the let-go counts read first), `grantHazards()`,
  `updateHazardCall()`, `holdPressed/holdLetGo(hold)`, the Burst clocks.
  Nothing else changed: the call, REFUSED, the span, Spotter may resume and
  the Burst limit are per hazard already, now each against its own hold.
- **Fail-safe.** A phone's down opens a lease (`kSpotterLeaseMs`, 1 s); the
  page beats every `kSpotterBeatMs` (250 ms). The output thread's gate is
  shut once the lease runs out, with no main thread; the main thread's
  `checkLeases()` then lets the hold go and wants an up before the next
  down. A renewal or a down that finds the lease already run out is a lapse
  first, never a revival. Kill and disarm leave a down phone needing an up.
- **The page.** `WebAccessSpotter` (webaccess) serves `/spotter` and the
  `QLC+SPOT|hello|pick|hold|beat` words; one phone (connection) holds a
  spotter at a time, others watch; a closed connection lets go; the show's
  PIN (the Run page's) gates a down. It keeps no hazard state.

## Next slice

1. **Crew calls (house curtain, house lights, follow spots).** Not built.
   The model that fits: a crew role is a name, like a spotter, given to
   non-hazard fixtures (stage machinery, a house circuit) or to a cue's
   note; the same page lists a role's calls -- STANDBY when the cue GO
   plays next moves one of the role's fixtures (`hazardStepLevels()` works
   for any fixture), GO when it is reached -- with an **acknowledge**
   (Standing by) instead of a hold, shown on the Run tab beside the cue
   (who acknowledged, who has not). No hold-to-fire: nothing waits on it.
   Needs: the role list in `OutputRuleSettings` (or the Show Tree, if a
   call is per cue), the ack state in a small engine class next to the
   keeper (not in it: nothing safety-critical), the Run tab's column, and a
   page section. Board question before building: does an un-acknowledged
   standby hold the GO (a "crew not ready" interlock) or only show?
2. **A spotter's own physical key.** A spotter may want a button box
   instead of a phone: a desk role per spotter (DeskRecord roles are fixed
   today), learned like the Hazard hold, with the fast path keyed per hold
   (`HazardFastPath` takes one hold key now; it would take a small table of
   key -> hold).
3. **The deadline backstop per hold.** The Burst limit's output-thread
   backstop is one deadline for every hold, as before (help says so); a
   deadline per hold would keep one late main thread from darkening another
   spotter's burst for a moment.
