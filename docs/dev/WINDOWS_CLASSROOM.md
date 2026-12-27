# Windows classroom readiness

What a school running Windows needs before it gets qlcconsole, what is built,
and what is left for the bench. Written 2026-12-13 (board Q257 and
[STRATEGY.md](../project/STRATEGY.md) §2.4: "An installer that school IT will
allow; signing; a real Win11 check").

## 1. Running the show from Windows (built, for 0.7 / `next`)

Pad Run, MIDI Show Control in and MIDI timecode in were refused on Windows
for 0.5 and 0.6. Reading the code showed why, and that the refusal was
right:

| Problem | Effect on Windows | Fix |
|---|---|---|
| The Win32 MIDI input never gave the driver a SysEx buffer (MIM_DATA only) | No MSC message and no MTC full frame ever arrived; MTC worked from quarter frames alone | `Win32MidiInputDevice`: four 1 KB buffers, `MIM_LONGDATA` fed to the common `feedSysEx()` and re-queued; `midiInReset()` + unprepare on close |
| Xbox pads were read through winmm | LT and RT share ONE axis (pulled together they cancel), no D-pad, no Xbox button, right stick on the wrong channels: **the emergency stop LB + RB + LT + RT could not be made** | XInput (loaded at run time; `XInputGetStateEx` for the guide button) into the stock layout, `GamepadLayout::readXInput()`; polled every 8 ms |
| DualShock 4 / DualSense through winmm in raw HID order | Square read as A, triggers on the wrong axes | `GamepadLayout::readWinmmPlayStation()`: the HID order mapElement() already knew, POV hat as the D-pad |
| No hotplug in the HID plugin on Windows (the app's own monitor is off by default and USB-only) | A pad plugged in or switched on after start was not found | `HIDWinHotplug`: WM_DEVICECHANGE (DBT_DEVNODES_CHANGED) rescans, twice; an XInput pad that goes is stale and dropped |

`PadRun::padRunSupported()` is now true everywhere; the switch and its
refusal paths stay (tests force them with `PlatformRefused`).

**Before this rides a beta, the bench (§4) must pass.** CI builds and runs
the tests on Windows, but no runner has a game pad or a MIDI input.

## 2. Code signing (decision for the owner)

Since 2024 an EV certificate no longer skips SmartScreen: every option below
starts with a warning on the first downloads and builds reputation release
by release under one publisher identity. What signing buys a school is
mostly IT's side: a signed MSI for Intune / Group Policy, and publisher
rules in AppLocker / WDAC.

| Option | Cost | Publisher shown | CI fit | Catch |
|---|---|---|---|---|
| **Azure Artifact Signing** (was Trusted Signing) | about $9.99 / month (Basic) | your verified legal name (or a company) | GitHub Action `Azure/artifact-signing-action`; signs the EXEs, DLLs, the NSIS installer and the MSI in the `build-windows` job | individuals: USA and Canada only; identity check takes a few business days; needs an Azure subscription |
| Certum Open Source Code Signing (cloud, SimplySign) | EUR 49 first year | "Open Source Developer, your name" | poor: each session needs a code from the phone app, so signing is by hand on a Windows machine | cloud limit 5,000 signatures / month |
| SignPath Foundation (free for OSS) | free | "SignPath Foundation", not you | good (their GitHub integration, a manual approval per release) | OSI licence for every component and no proprietary ones: the installer ships FTDI's `ftd2xx64.dll`; needs reputation review |
| OV certificate from a CA | about $150-300 / year + a hardware token | your name | poor (the key must be on an HSM/token since 2023) | no SmartScreen advantage over the above |
| EV certificate | $400+ / year | your name | poor | same SmartScreen treatment as OV since 2024 |

**Decided 2026-12-13: wait for a real school** (the owner's choice; STRATEGY.md's
"price it when the first school on Windows appears" stands). The installer
stays unsigned until then; when a school asks, the pick is below.

**Recommendation then: Azure Artifact Signing**, signing every Windows build in CI
(the release check already reports the signature). The steps once it is
bought: create the Artifact Signing account and certificate profile in
Azure, add the app registration's federated credential for this repository,
store the account/profile names as repository variables, and add the sign
step to `build-windows` before `makensis` (the EXEs and DLLs) and after it
(the setup EXE, the uninstaller is signed by NSIS's `!uninstfinalize`), and
on the MSI. Not done until the owner chooses and pays.

Sources: [Microsoft: code signing options](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/code-signing-options),
[Artifact Signing action](https://github.com/Azure/artifact-signing-action),
[Certum open source](https://shop.certum.eu/open-source-code-signing-on-simplysign.html),
[SignPath Foundation terms](https://signpath.org/terms).

## 3. Windows 11 testing

The only Windows machine was a Windows 10 VM that is not reliable, and
Windows 10's support ended in October 2025, so schools are on Windows 11.

- **CI, every run (built):** the `win11-install-check` job takes the
  installer and the MSI that `build-windows` made and runs the full release
  check and an MSI install / `--version` / uninstall on GitHub's
  `windows-11-arm` runner (free for public repositories). It is Arm64: the
  x64 app runs under Windows 11's x64 emulation, which is also what an
  Arm laptop in a school does. Informational until it has been green for a
  while; `WIN11_CHECK_BLOCKING=true` makes it block.
- **Bench (decision):** a real x64 Windows 11 PC with USB, for game pads,
  MIDI interfaces and DMX dongles. A small N100/N150-class mini PC with
  Windows 11 Pro is about $150-250 (estimate) and is the kind of machine a
  school has. The alternative is Windows 11 in a VM on a Mac (Parallels, or
  UTM with the free 90-day Windows 11 Enterprise evaluation), which is Arm
  and emulated, and USB pass-through for pads is less trustworthy.

## 4. The Windows bench (before a beta)

Install the CI MSI on the Windows 11 bench PC, open a show with a cue list.

1. **Xbox pad, USB.** Controller test: A B X Y, LB RB, LT and RT on two
   separate axes, the D-pad, the Xbox button, both sticks the right way.
   Give it the Run role: LB + RB arms, GO runs the next cue, RT fires a hit.
   **LB + RB + LT + RT is the emergency stop**: everything off.
2. Unplug it mid-show and plug it back: found again within a few seconds,
   its patch and role still work. Switch a Bluetooth Xbox pad off (or let it
   time out) and on: the same.
3. **DualSense or DualShock 4, USB.** Start the app with
   `QLC_HID_RECORD=%USERPROFILE%\padtrace` and press every control once;
   check Cross = A, L2 / R2 the triggers, the D-pad, the sticks. Keep the
   trace (it confirms winmm's axis order for these pads).
4. **MSC.** QLab on a Mac to the Windows PC over network MIDI (rtpMIDI) or a
   USB MIDI interface; patch it as an input, turn on Answer MIDI Show
   Control. A QLab MIDI cue GO runs the cue; ALL OFF stops everything.
5. **MTC.** QLab sends timecode; choose that MIDI input as the timecode
   source: the timeline chases, and jumps when QLab locates (a full frame).
6. Change that MIDI input's patch away and back ten times while QLab is
   sending: no hang, MSC still arrives (the SysEx buffers' close path).
7. One hour of show playback with the pad patched: no late-tick warning
   and nothing changes in memory use that does not settle.

Write the results in the bench results file as for the Mac bench; a failure
goes on the board, and `PadRun::padRunSupported()` can be turned off for
Windows again in one place if a fix cannot make the beta.
