# Running qlcconsole in a Windows lab

For the people who set up a room of Windows PCs: how to install qlcconsole
without administrator rights, how IT can push it, where each student's
settings and files live, and what to know about MIDI controllers. Keys on a
Windows PC are the Ctrl and Alt ones: **Ctrl+S** saves, **Ctrl+Shift+Backspace**
is Stop All (see [Keyboard and mouse](shortcuts.md)).

## Two ways to install

| | Per user (the setup program) | Per machine (the MSI) |
|---|---|---|
| File | `qlcconsole-<version>-win64-setup.exe` | `qlcconsole-<version>-win64.msi` |
| Needs admin | **No** | Yes (or a push running as the system) |
| Goes in | `%LOCALAPPDATA%\Programs\qlcconsole` | `C:\Program Files\qlcconsole` |
| Start menu, .qlcc/.qxw/.qxf | that user only | every user |
| Update checks | on (the app installs its own updates) | **off** (IT pushes the next MSI) |
| Good for | a student's own login, a lab with no IT push | Intune, SCCM, a group-policy software install, a lab image |

Both come from the CI run's artifacts and the release page; check the
download against `SHA256SUMS`. Neither is code-signed yet, so Windows
SmartScreen warns on a first run of the setup program ("More info", "Run
anyway"); a pushed MSI is not stopped by it. An IT team that allow-lists by
hash should use the `SHA256SUMS` value.

### Per user, no admin

Double-click the setup program, or install silently:

```text
qlcconsole-<version>-win64-setup.exe /S
```

That installs into `%LOCALAPPDATA%\Programs\qlcconsole`, adds a Start menu
folder (qlcconsole, Fixture Definition Editor, Uninstall), associates
**.qlcc**, **.qxw** and **.qxf** for that user and adds an entry to **Apps &
features**. It writes only under the user's profile and `HKCU`; it asks for no
elevation. Choose another folder with `/D=` (it must be the last argument,
with no quotes): `... /S /D=D:\Apps\qlcconsole`.

- A second install into a different folder on the same account is refused
  silently (exit code 3): one qlcconsole per user, so the file associations
  and the Apps & features entry do not move without asking. An install over
  the same folder is an update.
- Uninstall silently with `"%LOCALAPPDATA%\Programs\qlcconsole\uninstall.exe" /S`
  (it returns at once and finishes in the background; wait a few seconds). It
  removes what the installer put there, the shortcuts, the associations and
  the app's settings key; it leaves the student's shows and
  `%USERPROFILE%\qlcconsole` alone.
- An older install in `C:\qlcconsole` keeps working and updates in place; the
  new default only applies to a computer with no qlcconsole yet.
- For a shared PC (every login should see qlcconsole), use the MSI: a per-user
  install belongs to the account that ran it.

### Per machine, the MSI

```text
msiexec /i qlcconsole-<version>-win64.msi /qn
```

Installs into `C:\Program Files\qlcconsole`, with the Start menu folder and the
file associations for every user, and turns **update checks off** for the
whole computer (`HKLM\Software\qlcplus\qlcconsole\updates`, value
`disabled` = `true`; see [Software updates](updates.md#for-it-turning-it-off)).
Options:

| Property | Does |
|---|---|
| `UPDATES=1` | leaves the update check on (the default is off) |
| `/l*v install.log` | an install log, as for any MSI |

Update by installing the newer MSI over the old one (a major upgrade replaces
it); remove with `msiexec /x qlcconsole-<version>-win64.msi /qn`. A per-user
copy on the same PC is a separate install; remove one of the two so a person
is not offered both.

Windows Defender Firewall asks the first time qlcconsole opens a network port
(Art-Net on UDP 6454, sACN on UDP 5568, the web interface on TCP 9999 when
it is on). A standard user cannot say yes: have IT add an inbound rule for
`qlcconsole.exe` on the private network profile, or the lights on the network
will not answer.

## Where things live

| What | Where |
|---|---|
| The program | the install folder above |
| Settings (window layout, views, MIDI roles, recent shows) | the registry, `HKEY_CURRENT_USER\Software\qlcplus\qlcconsole`, one per login |
| Fixture definitions, effect scripts, RGB scripts, head layouts the user made | `%USERPROFILE%\qlcconsole` (`Fixtures`, `EffectScripts`, `RGBScripts`, `HeadLayouts`...) |
| Shows | wherever the person saved them (**Save As**); an autosave sits beside the show as *Show*.qlcc.*computer*.autosave, one for each computer |
| The show debug log | `%USERPROFILE%\qlcconsole\showdebug.log` |
| A log of the app's own messages | start it as `qlcconsole --log`: it appends to `%USERPROFILE%\qlcconsole.log` |

The user folder is under `%USERPROFILE%`, not `AppData`, so a roaming or
redirected profile that carries `AppData` only does not carry it: if students
move between PCs, redirect or copy `%USERPROFILE%\qlcconsole` (or keep the
shows and any custom definitions on a network drive and **Open** them from
there). Settings are in `HKCU`, which a roaming profile carries.

To start in a prepared state, copy a ready show to each login and make a
shortcut: `qlcconsole.exe -o "S:\Class\starter.qlcc"`. Always pass the show
with **-o**; a bare file name is not opened (see
[Troubleshooting](troubleshooting.md#files-and-fixtures)).

## MIDI controllers on Windows

qlcconsole talks to Windows' own MIDI (WinMM). A class-compliant controller
(a Behringer X-Touch Mini, an APC, a Launchpad) needs no driver; it shows
up in **Connections ▸ Devices** under the name its driver gives. On Windows
that is often the model name, sometimes twice (for instance *X-TOUCH
(X-TOUCH)*), and Windows cuts a name at 31 characters.

- **The same name on every PC**: qlcconsole remembers a controller's role by
  its port name ([Control surfaces](control-surfaces.md)), so a lab where every
  PC has the same model gets the same name. A second unit of one model gets
  `2-` in front (*2-X-TOUCH (X-TOUCH)*); a unit moved to another USB port can
  change its name on Windows, so give each seat its own controller on the
  same port.
- **One program at a time.** A MIDI port opened by another program (a DAW,
  another copy of qlcconsole, a browser page using Web MIDI) is busy for the
  next one; close it, or unplug and replug the controller.
- Control-map presses, the encoder bank and Virtual Console inputs work on
  Windows; a pad's arm and MIDI timecode in are not offered there.
- The Windows MIDI side has not been checked against a real X-Touch on
  hardware yet. When you do, note what Windows calls it in
  **Connections ▸ Devices** and whether a press lands in the Control Map.

## Checklist for a new lab PC

1. Install (per user or the MSI); open qlcconsole once from the Start menu.
2. **File ▸ Open** the starter show; confirm its universes are on the lab's
   network adapter (**Connections ▸ Devices**).
3. Plug the controller in; it appears under its port name in the same list.
4. Windows Defender Firewall: allow `qlcconsole.exe` on the private profile.
5. Press **Ctrl+Shift+Backspace**: Stop All answers in the footer.
