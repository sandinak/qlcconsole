# Simple for beginners, deep for experts: the depth plan (0.7)

Status: **adopted 2026-12-19** (owner, Q1 to Q5 as recommended). D1 and D2
built on `claude/project-thread-h3hhwy` (2026-12-20, PR #51). The owner's ask: "balance
advanced effects like those against usability .. how we make this tool
useful with simple work .. as well as for complex people."

## The rule (UX-86)

Every feature ships in three depths:

| Depth | What it is | Where it lives |
|---|---|---|
| **Use it** | one action with defaults that look right on a real rig | where the work happens, at every level the feature shows at |
| **Shape it** | at most five named choices (Smooth, Ease in, Warmer) | on the feature's page, above the fold |
| **Tune it** | every parameter, exact numbers | behind one **More … (N)** row (`MoreFold`), closed at Student and Standard; the page as built at Advanced; and on the command line |

A page shows at most seven main controls above the fold. Levels
([WORKSPACE_LEVELS.md](WORKSPACE_LEVELS.md)) decide whether a feature
shows; depth decides how much of it opens first. A new setting's default
reproduces today's behaviour (fades stay linear), so no show plays
differently after an update. Every candidate carries a depth line beside
its ROI line (STRATEGY.md guardrail 9).

## Pieces, in the decided order

1. **D1** the shared fold, `ui/src/morefold.{h,cpp}`; first user the cue
   page at Standard (built). **D2** a changed-from-default marker (●) and
   Reset to Default; the fold's count is "settings set here" (built).
2. **G2** palette step effects, **G1** gels and Kelvin (CONSOLE_PARITY.md),
   each built to the three depths.
3. **D3** depth rows in the level registry and the seven-control budget in
   the gate; **D4** a command for every Tune setting; **D5** one
   next-depth tip per feature (TIPS.md); **D6** the five tasks below as
   walker flows F-15 to F-19, their click budgets checked.
4. **G3** fade shapes and per-look delay (built), **G4** cue Link and Loop (built,
   [CUE_LINK_LOOP.md](CUE_LINK_LOOP.md)).

## The five tasks (walker flows and the user sessions)

1. Make the towers a warm white on cue 3.
2. Write three cues that fade in over 3 s each.
3. Make a colour chase across the risers from the show's palettes.
4. Make the pre-show cue repeat until GO.
5. Put a Lee 201 in the specials.

## The 2026-12-20 critical pass (next a42408ab)

An automated pass before real users: 1,350 walker screens, the level
shots, two persona agents (a student, an Eos/MA programmer) working from
the pictures alone, and a control count. No blockers. Tasks 3, 4 and 5 fail
or stall (palette chases exist in the engine but no screen says so; no
repeat until GO, and Auto-follow runs the show on; no gels). It found that
a show saved at Student opened with Standard's cue page (fixed with D1,
`Levels_Test::aShowSavedAtStudentOpensWithItsStudentPages`) and counted
about 13 main controls on the Standard cue page, 19 on the layer page and
21 in the Look Editor's Colour. Then: sessions with three students and two
programmers, asking first for tasks 4, 3 and adding lights in a Student
show.
