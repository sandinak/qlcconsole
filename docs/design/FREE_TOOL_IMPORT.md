# Import from QLab and other free tools

Status: **PLAN ONLY** (2027-01-02), for 0.8. Nothing here is built. Limits and
formats were checked on 2027-01-02 from the sources at the end; a vendor's
free limit can change, so check it again before quoting one.

## What we found

- **Free QLab can't call our lights.** Its Network, MIDI and Timecode cues
  each "require a license of any kind". So for somebody on free QLab, linking
  the two programs that way isn't open to them, and bringing the show over is
  the useful route.
- **Free QLab is mostly sound.** Two audio outputs, one video output, and
  lights up to 16 DMX addresses (five RGB pars with no dimmer channel). Most
  free workspaces should hold songs and few or no light cues.
- **The workspace file can be read without QLab, on any computer.** A
  `.qlab5` or `.qlab4` file is Apple's binary property list, a keyed archive,
  with the cue lists as a second archive inside it. Another open-source
  project opens both versions this way. We read two of its test files with a
  short script of our own and got the lists, groups, cue types, numbers and
  names. Those test files were generated, not saved by QLab.
- **Not proven yet: light cues in the file.** That project has never met a
  real file holding them. QLab's own OSC reference does document the light
  commands (`front = 80`) and the whole light patch, read from a running QLab.

## What to build, in order

### Step 1: the cue list and the songs

**File ▸ Import ▸ QLab Workspace (.qlab5, .qlab4)…**

| In QLab | Here |
|---|---|
| A cue list | A cue list in the Show Tree |
| A group holding a song's cues | A song |
| An Audio cue's file, start and end | The song's file, trimmed the same, on the Timeline |
| A Light cue, or a cue that calls the lights | A cue: number, name, notes, fade time, empty until lit |
| Pre-wait, auto-continue, auto-follow | The cue's delay and follow, where the two agree; else a line in the report |
| Video, Mic, Script and other cues | A line in the report, nothing made |

- The importer shows what it will make before it makes it, with a tick by
  each list, and the import is one undo step.
- A song file is looked for beside the workspace, then asked for once. A
  missing file never stops the import.
- A number with letters (LX12) becomes its plain number. Two cues that end up
  with the same number are both kept, and the report names them.
- Nothing is guessed: what didn't come across is listed by QLab cue number.
- It works for a show with no lights in QLab at all, which is the common free
  case: the result is the songs, in order, ready to light.

It follows the Eos import's shape (EOS_IMPORT_DESIGN.md): a reader fills a
scratch Doc, then `ImportSelectionDialog` and the merge as they are. One more
row in `App::importSources()`. Qt has no reader for a binary property list,
so that is the new parser; it reads a file from outside, so it needs size and
depth limits, loop checks and a place in the file fuzz test.

### Step 2: the light levels

Only after a real workspace with light cues has been read.

- Light commands are names and values (`front = 80`, `cyc.red = 100`,
  `1 - 3 = 50`), so each name is matched once to a light or group here, on a
  page like the Eos wizard's.
- If the patch can be read from the file, lights come in with their addresses
  and the page is mostly filled in. If not, only the names are known and the
  person picks each light.
- QLab light cues change only what they name unless "Collate" is ticked. A
  tracking cue list does the same, so the list comes in as tracking.
- A level pulled from another cue, and a parameter we can't place, go in the
  report.

### Left out

- **Writing firing messages back into QLab.** It needs a QLab licence, and it
  changes somebody's sound show. The Coming from QLab page covers it by hand.
- **Reading from a running QLab over OSC.** The file does the same with no
  set-up, and works where QLab isn't installed. It stays as the fallback if
  the light patch can't be read from the file.

Effort: step 1 is small to medium, most of it the parser and its tests; step 2
is medium.

## The other free tools

Reach is our judgement for school, choir and community users, helped by four
teacher threads on the Educational Theatre Association's forum (2016 to 2025),
where QLab is named in all four and MultiPlay in all four. That is a handful
of people, not a survey.

| Rank | Tool | What is free | What people would want across | Can we read it? | Verdict |
|---|---|---|---|---|---|
| 1 | **QLab** (Mac): sound, cues | 2 audio outputs, 16 DMX addresses; no Network, MIDI or Timecode cues | Songs, cue numbers, names, notes | Yes, tried on generated files | **Build step 1**, then step 2 |
| 2 | **A cue sheet in a spreadsheet** | Everything | Numbers, names, notes, times | Yes, as CSV | **Worth adding after QLab**: it shares the second half of step 1 and serves every tool below that has no importer |
| 3 | **MultiPlay** (Windows): sound, cues | Everything | The same as QLab | Not checked | Next if a sample file turns up: it is the Windows answer to QLab |
| 4 | **ETC Eos / ETCnomad**: lights | Software free offline; output needs a paid key | Patch, groups, cues | Already imports | Done |
| 5 | **QLC+**: lights | Everything | The whole show | Already opens | Done |
| 6 | **Lightkey** (Mac): lights | 24 DMX channels, every feature | Patch, looks, cues | No published format found; not tried | Keep the page; look again if asked |
| 7 | **ChamSys MagicQ**: lights | 64 universes over the network; timecode, MIDI and OSC need their hardware | Patch, cues | Not as its own show file | Keep the page |
| 8 | **Obsidian ONYX** (Windows): lights | 1 universe over the network; MIDI, OSC and timecode on a short trial | Patch, cues | Not as its own show file | Keep the page |
| 9 | **ENTTEC EMU, Chauvet ShowXpress**: lights to music | EMU 1 universe; ShowXpress with their own interface | Little: aimed at DJs, not cue lists | Not checked | No |
| 10 | **ZasCue, Cuevivo, Endless Cues**: sound, cues | Everything | The same as QLab | Cuevivo and Endless Cues are open source | New in the last while; watch them |

Many schools use less than any of these: a media player, Audacity, or an app
such as Go Button. There is no show file there. Dropping the songs on the
Timeline is already the import.

## What our simplest level has to match

- **QLab:** open it, drop songs in, press Space. No account, no set-up page.
- **MultiPlay:** the same on an old Windows laptop.
- **Lightkey:** pick a light, see it on a picture, drag a colour. All features
  work at once; only the channel count is held back.
- **MagicQ, ONYX:** free output over the network with no dongle.
- **Media player:** a list of songs that plays in order.

We already beat the free limits (no channel or universe cap, no locked
timecode). What these tools win on is the first five minutes.

## Needed before building

1. A real QLab workspace from a show like ours, ideally one with light cues.
   It stays out of this public repository unless its owner agrees.
2. Whether typical free workspaces hold lights at all. If not, step 2 waits.

The open-source project we learned the format from is under the GPL and this
one is under Apache 2.0: write our reader from the format, never from its code.

## Sources

- QLab: [features by licence](https://qlab.app/docs/v5/general/features/),
  [Network cues](https://qlab.app/docs/v5/networking/network-cues/),
  [MIDI cues](https://qlab.app/docs/v5/networking/midi-cues/),
  [Timecode cues](https://qlab.app/docs/v5/networking/timecode-cues/),
  [Light patch](https://qlab.app/docs/v5/lighting/light-patch-editor/),
  [OSC dictionary](https://qlab.app/docs/v5/scripting/osc-dictionary-v5/)
- File format: [Endless Cues](https://endlesscues.com/)
- Teacher threads:
  [2016](https://community.schooltheatre.org/communities/community-home/digestviewer/viewthread?GroupId=133&MID=17458&CommunityKey=35d3756e-031c-447e-a020-14aeb57718f1&tab=digestviewer),
  [undated](https://community.schooltheatre.org/communities/community-home/digestviewer/viewthread?GroupId=133&MID=22743&CommunityKey=35d3756e-031c-447e-a020-14aeb57718f1&tab=digestviewer),
  [2024](https://community.schooltheatre.org/discussion/sound-cue-program),
  [2025](https://community.schooltheatre.org/discussion/software-for-running-music-tracks)
- MultiPlay and ZasCue: [ZasCue's comparison](https://zascue.com/en/guides/theatre-sound-cue-software-windows.html) (one of the makers)
- [Lightkey licences](https://lightkeyapp.com/en/help/license) ·
  [ONYX PC modes](https://support.obsidiancontrol.com/Content/License_Information/Onyx_PC_Modes.htm) ·
  [MagicQ range, a dealer's guide](https://stagesupply.co.uk/guides/lighting/chamsys-magicq-range-explained/) ·
  [Eos for educators](https://www.etcconnect.com/Products/Consoles/Eos-Family/Eos-for-Educators/Eos-for-Educators.aspx) ·
  [EMU](https://www.enttec.com/product/dmx-lighting-control-software/emu-sound-to-light-controller/) ·
  [Cuevivo](https://www.fantoma.it/cuevivo/) ·
  [ShowXpress, in a church software comparison](https://churchfront.com/2026/12/27/church-lighting-software/)
