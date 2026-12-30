# AI Assist

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

AI Assist answers questions about the show that is open, in plain words,
from the Show Tree's command line: *"? find address conflicts"*, *"? which
scenes does nothing use"*, *"? how many movers are patched"*. It works by
asking the console the same read-only questions you can type yourself, and
it shows you which ones, so you learn the command line as you go.

It can also **propose changes** to the Show Tree: *"? cue 5 towers blue at
50"*, *"? a new cue after this one called Bridge with the steps at 30"*.
Nothing changes until you apply the proposal, and then the whole of it is
one undo step. It is off until you turn it on, it works with a model
running on this computer (no internet needed), and it is never there in
Operate.

## Why it proposes, and you decide

A lighting console must do exactly what the operator tells it. A language
model can misread a request, so AI Assist never touches the show itself:
the model asks the console questions and proposes changes, the console
checks each proposed change and shows it to you as command-line text, and
only you apply it. One undo takes the whole change back.

## Turning it on

There are two ways to use AI on the show, each with its own switch in
**Settings ▸ AI Assist** (this computer's, not the show's). Use either, or
both:

- **Ask in qlcconsole.** Tick **Turn on AI Assist** and pick who answers.
  You type on the command line, and the model set there answers in
  qlcconsole.
- **Ask in Claude Code, Claude Desktop or another AI tool.** Tick **Let AI
  tools on this computer use the show**. You type in that tool's own window
  and its own model answers there. It needs no provider, model or key in
  qlcconsole, and AI Assist can be off.

| | What you need | What it costs | What leaves this computer |
|---|---|---|---|
| [A model on this computer](#a-model-on-this-computer-ollama) (Ollama) | A big download and a lot of memory | Nothing | Nothing |
| [Claude](#claude) | An API key | Billed by use, apart from a Claude plan | Your questions, and what the console answers them with, to Anthropic |
| [Another service or server](#another-service-or-server) | Its address, and its key if it wants one | As it charges | The same, to whoever runs it; nothing, if it runs here |
| [Claude Code or Claude Desktop](#outside-ai-tools-mcp) | The app, signed in | Part of your Claude plan | What you ask it, and what the console answers, to Anthropic |

*What the console answers with* is names and numbers: fixtures and their
addresses, groups, cues. The show file itself is never sent.

The first three answer in the command line. The last works the other way
round: you type in Claude's window, and it looks at the show that is open.
A Claude plan can't answer on qlcconsole's own line: Anthropic lets other
companies' apps use an API key, not your plan.

### A model on this computer (Ollama)

1. [Download Ollama](https://ollama.com/download), install it and open it.
   It has to be running whenever you ask; on a Mac its icon is in the menu
   bar.
2. In a terminal, get the model: `ollama pull qwen3.6:35b-a3b-mtp-q4_K_M`.
   It is a 23 GB download, and wants about 32 GB of memory.
3. In **Settings ▸ AI Assist**, **Provider** is **Ollama**. Press **Test
   connection**.

For a smaller computer, pick a smaller model from
[the ones that can call tools](https://ollama.com/search?c=tools) (AI Assist
needs that), pull it, and choose it in **Model**. A smaller model
misreads more.

### Claude

1. Sign in to the Claude Console and
   [create an API key](https://platform.claude.com/keys/api-keys). It is
   shown once: copy it.
2. A Max, Ultra or Team plan includes
   [monthly API credits](https://support.claude.com/en/articles/17154008-monthly-api-credits-for-max-ultra-and-team-plans).
   Link them in your claude.ai settings, under **Billing ▸ API credits**, and
   make the key in the organization you link. Otherwise,
   [buy credits](https://platform.claude.com/spending/billing). The API is
   billed by use, apart from the plan.
3. In **Settings ▸ AI Assist**, set **Provider** to **Claude (Anthropic,
   cloud)**, paste the key in **API key**, and press **Test connection**.

**Model** starts at Claude Opus 5.6 (`claude-opus-5-6`). Test connection
lists the others; a smaller one, such as Claude Haiku 5.5, costs less
([prices](https://platform.claude.com/docs/en/about-claude/pricing)).

#### What it has used

With Claude picked, the settings page says about how much this month's
questions have cost. qlcconsole works it out from the counts in each of
Claude's answers and the prices of December 2026.

- It counts what **this computer** asked. Another computer on the same key
  isn't in it, nor is a question you cancelled or that ran out of time,
  which may still be charged. The
  [Claude Console](https://platform.claude.com/) has the total.
- **Monthly limit** is in US dollars, and off until you set it. At 80% of it
  each answer says so. When it is used up nothing more is sent, even partway
  through a question, until you raise it or the next month starts. The last
  answer can take it a little over.
- A model newer than this qlcconsole has no price here. It is counted at the
  dearest price it knows, and the page says so.

Lower **Effort** and a smaller **Model** cost less. The instructions that
are the same for every question are kept at Anthropic for 5 minutes, so
questions asked close together cost less too.

With a Claude plan and no key, use
[Claude Code or Claude Desktop](#outside-ai-tools-mcp) on the show instead.
You type in their window then, not on qlcconsole's line.

### Another service or server

Set **Provider** to **OpenAI-compatible server**: LM Studio, llama.cpp, vLLM
and most local servers, and cloud services that offer the same. Put its
address in **Endpoint** (without `/v1/chat/completions`), its key in **API
key** if it wants one, press **Test connection** and pick a **Model** from
the list. The model has to be able to call tools.

### When something is missing

The command line looks for a model on this computer as you go to it, and
its hint offers plain words only when the model can answer. Type them
anyway, and the pane above the line says what is missing and the steps to
put it right, each with its link: Ollama not installed, installed but not
running, running without the model, no model chosen, nothing at the address, no API key, or
a key that was refused. **Settings ▸ AI Assist** shows the same steps.

### The settings

| Setting | What it does |
|---|---|
| **Turn on AI Assist** | Off by default. Off, nothing is made and nothing is sent anywhere, and the settings below it are hidden. |
| **Provider** | Who answers: **Ollama**, an **OpenAI-compatible server** or **Claude (Anthropic, cloud)**. |
| **Endpoint** | Where the model answers. Picking a **Provider** fills it in, with the **Model**: Ollama on this computer is `http://localhost:11434`, Claude is `https://api.anthropic.com`. What you type is kept for that provider. |
| **Model** | The model's name, as the server knows it. **Test connection** lists the ones it has; it uses what is on the page and says "no answer within 10 s" rather than waiting. |
| **Effort** | Claude only: how hard the model thinks, from **Low** to **Max**. It starts at the model's own level, which the list marks, and offers only the levels that model takes. More is slower and costs more, so **Give up after** goes up with it: 180 s at High, 300 s at Extra high, 600 s at Max. |
| **Monthly limit** | Claude only: what this computer's questions may cost in a month, in US dollars. **None** by default; see [What it has used](#what-it-has-used). |
| **API key** | Not for Ollama. Kept in the macOS keychain, never in the settings. On other systems set `QLC_AI_API_KEY` in the environment. |
| **Send with a question** | **A summary of the show** (fixture names, definitions and addresses, groups, counts) or **Nothing up front**. Never the show file. |
| **Give up after** | Seconds to wait for an answer (60 by default). |
| **Let AI tools on this computer use the show (MCP server)** | Off by default. Claude Code, Claude Desktop or a local agent can ask the console the same read-only questions; see [Outside AI tools (MCP)](#outside-ai-tools-mcp). It works with AI Assist on or off. |
| **…and propose changes** | Off by default. A change an outside tool asks for waits in the command line for you to apply, like AI Assist's own. |

When the model runs anywhere but this computer, the page says so in amber.

## Asking

There is one line, and it decides. Open the Show Tree's command line (`:`
from the tree) or Build's command bar and type. A command runs as you typed
it, and the model is never involved. A line that isn't a command is read
first, here on this computer, to tell a **typo** from **plain words**:

- **A typo** is the command line's own words and the show's names with a
  slip or two: `towrs colour blu`, `relase Towers`, `dimer 50`, `go 1.2.3`.
  It is put right in the line (*Did you mean `Towers colour Blue`?*): Enter
  runs the corrected line, **Esc** puts back what you typed. Nothing is sent
  anywhere. A line of the right words whose cue or name the show hasn't
  (`skip 9.9`, `Towers colour Purple`) just gets the command line's answer.
- **Plain words** read as language: a question (*why is FOH 3 on*, anything
  ending in `?`), small words the command line doesn't use (*the*, *for*,
  *with*, *please*…), or several words that are neither the command line's
  nor names of the show: *make the towers blue for the chorus*, *fade
  everything out over 5 seconds*. A line that starts as a command and goes
  on in words (*Towers colour the nice blue please*) counts too. These go to
  AI Assist, with the command line's error and the syntax.
- **In between** (one word nobody owns: *paint towers blue*) goes to AI
  Assist too when it is on; if the spell-check had a fix, it waits in the
  pane as a link (*Spell-check: did you mean …*) that puts it in the line.
  With AI Assist off or in Operate, the fix goes in the line as for a typo.

Plain words go to AI Assist only while it is on and the console is in
Design. The line says when they will: its grey hint ends *or ask in plain
words (AI Assist)*, unless the model is known not to be there. Start the line with `?`, a space and your question to
ask even when it could read as a command.

**While it thinks**, the line shows it: a spinner turns at the end of the
line and the message beside it says *Asking AI Assist (model)… Esc
cancels*, with the seconds once it has taken more than two. **Esc** in the
line, or a click on the spinner, cancels. The line stays yours meanwhile: a
command you type runs as usual (its message takes the place of the busy
one; the spinner keeps turning), and another line for AI Assist replaces the
one in flight -- the newest is what you meant. If a one-step answer comes
back while you are typing, it waits in the pane instead of taking over the
line. The spinner stops when the answer, an error or the time limit
(Settings ▸ AI Assist) comes; only the line that asked shows the answer.

What comes back is either a corrected command, shown as a change to apply
(see below, with the real syntax in the line), or an answer in words.

With AI Assist off, plain words get the command line's error and *To type
in plain words, turn on Settings ▸ AI Assist*. In Operate the model is
never asked: plain words get the error and *AI Assist takes plain words in
Design mode only*; typos still get their fix.

The answer appears in the pane above the line, with **Asked the console:**
and the commands it used (`conflicts`, `fixtures Spot`). Click one to put
it in the line: next time you can type it and skip the model.

An answer goes away by itself once you move on: with the next command that
runs, or when you select something else. **Close** beside the question, or
**Esc** in the line, takes it away at once. A change waiting for your yes
never goes by itself. The
[terminal](show-tree.md#the-line-as-a-terminal) keeps the answers with the
lines you typed.

`?` alone, and `?` with one word of the command line (`? spread`), are
still the command line's own help.

If the model can't be reached (Ollama not running, the wrong address), the
line shows the command line's own error and what is missing, and the pane
has [the steps to put it right](#when-something-is-missing). Then ask again.

## This cue, the washes, the spots

**This cue** is the one you have selected: AI Assist is told which it is
and what is in it, so you needn't say its number.

**These** are the lights you have picked on the plot or in the Rig Overview:
pick them, then type `? make these blue`.

**The washes**, **the spots**, **the beams** are kinds of light. Which of
the cue's layers they are is read from:

1. what you called them: a layer or a fixture group with *wash*, *spot* or
   *beam* in its name;
2. a fixture's **Stage Look**, where you have set one;
3. its definition: a PAR is a wash; a moving head with a gobo, a prism or
   an iris is a spot, and one that only mixes colour or zooms is a wash.

Type `lights` to see what it goes by for the selected cue, or `lights 1.0.2`
for another:

```
The washes (14 in all): "Washes", "AT-W-ALL"
The spots (4 in all): "Front Spots"
Layers:
  "Washes" (Truss) · 8 LED bars · Colour Blue, Dimmer Base
  ...
```

If it takes a layer for the wrong kind, name the layer or its group for
what it is (*Front Washes*), or set the fixtures' Stage Look.

## Changes: proposed, then applied by you

Ask for a change the same way: `? cue 3 towers blue at 50`, or
`? make all the washes in this cue blue`. The model
can't change anything itself. Its proposal appears in the pane above the
line as a checklist, each step the command-line text that does it and a
sentence saying what it does:

| | | |
|---|---|---|
| ☑ | `cue 3` | Go to cue 3 (made if it isn't there) |
| ☑ | `Towers colour Blue` | Towers: colour Blue |
| ☑ | `Towers dimmer 50` | Towers at 50% |

**Apply · Discard**

The heading says which cue it changes: *Proposed changes to cue 1.0.2
Verse*.

- **Enter** (on the empty line) or **Apply** makes the ticked steps, in
  order, as **one undo step** named *AI Assist: …*. Undo (⌘Z, or type
  `undo`) takes all of it back. The tree selects where the change left
  off, as a typed command does.
- Click a step's ☑ to leave it out (☐); click again to put it back.
- **Esc** or **Discard** drops the proposal, and so does asking a new
  question. Nothing has changed.
- Other commands run as usual while it waits, and it stays in the pane. It
  is for the cue you asked about, wherever you have gone since. If a
  command's help takes its place, **Enter** on the empty line or **Esc**
  brings it back first.
- A single step also goes straight into the line, as you could have typed
  it: Enter runs it. Start typing and your own command takes its place.
- **In Build's command bar** each step runs as a line of the bar, onto the
  scene loaded in the Workbench (as if you had typed it), so each is its
  own undo step there.

Each step runs where the one before left the selection, so `cue 3` then
`Towers colour Blue` sets the colour in cue 3. Before anything runs, every
step is checked: a value out of range, a word the step doesn't take or a
function the show doesn't have goes back to the model, and nothing is
proposed. If a step still can't be done when you apply (a group the show
doesn't have, no cue selected), the message says which step and why, and
**nothing** is applied: no part of the change is left behind.

What it can propose (each is a word of the command line; see `help`):

| Change | The command line it becomes |
|---|---|
| Go to or make a cue | `cue 3 "Bridge" block` |
| A new cue after the selected one | `cue + "Outro"` |
| Go to or make a cue list | `list "Encore"` |
| Looks on groups or fixtures | `Towers colour Blue dimmer 45`, `Towers, Steps gobo none` |
| A look for the whole cue | `cue look spread +5` |
| Intensity | `Movers dimmer 50` |
| An effect's fade in / out | `Steps effect Sinelon fade in 2 out 0.5`, `cue look effect Sinelon fade atonce` |
| The cue's mode | `block`, `track`, `cueonly`, `default` |
| Release on a layer | `release Towers` |
| Skip or put back cues | `skip 2, 4`, `unskip 2` |
| Record as new cue | `record selected` |
| Name the selected layer or cue | `name "Hero"` |
| Duplicate the cue | `dup` |
| Include a cue | `include 0.0.3` |
| A fixture group of groups | `set "All" Towers Steps` |
| Play a function as a layer | `function Haze` |

Palettes made, renamed or deleted, patching and configuration import are
not changes it can propose yet; a colour or level it sets reuses the
palette that plays exactly that, or makes one, as the command line does.

## The questions it can ask

These are command-line words too. Each one changes nothing:

| Type | Answers |
|---|---|
| `fixtures [text]` | The fixtures: name, definition and mode, universe and addresses. |
| `groups` | The fixture groups, with their folder, size and what kind of light they are. |
| `functions [type] [text]` | Scenes, chasers, EFX, collections... by folder. |
| `describe <function>` | One function: what is in it and what uses it. |
| `cues [production]` | The cue sheet: every cue in running order. |
| `lights [<cue>]` | What a cue or a sub-cue (`lights 4.S1`) lights, the selected one when you name none: which layers are the washes, the spots, the beams..., then each layer and its looks. |
| `why <fixture>` | What is setting that fixture right now (see *Why is this on?* in [Troubleshooting](troubleshooting.md)). |
| `conflicts` | Fixtures on the same channels, or past the end of the universe (Show Review's PAT-01 and PAT-02). |
| `unused` | Functions nothing plays: no chaser, collection, cue, Virtual Console widget or start-up uses them. |
| `review [warning]` | Show Review's open findings, worst first (see [Show Review](show-review.md)). |
| `summary` | A short summary of the show. |

A group or fixture with one of these names keeps it: `summary colour Red`
still works on a group called Summary.

Two more words play instead of asking, and AI Assist never proposes them
for you (they are not in its plans):

| Type | Does |
|---|---|
| `master <group> <0-100>` (or `full`, `off`) | Moves a [group master](show-tree.md#group-masters): `master Backs 50`, `master "Front Wash" 20%`. It works in Operate too and has no undo step, since it is playing, not editing. A group with no master is said, not guessed. |
| `override [on\|off]` | Makes the selected hit an [override hit](show-tree.md#hits-busking) (or a plain one again) as one undo step. Design mode only. Select a hit first. |

## Operate

Operate carries no AI at all. Going to Operate:

1. takes the plain-words hint off the line, stops any question in flight (it says
   *Cancelled: the console went to Operate*) and drops a proposal waiting
   to be applied: nothing of it is made;
2. closes every connection AI Assist had open;
3. if the model is an Ollama on this computer that answered a question this
   session, asks Ollama to unload it, so it gives back its memory;
4. checks that nothing of AI Assist is left running.

None of this delays the switch: Operate is immediate, always. If the check
finds something still running, or the model still loaded, the footer shows
**AI Assist resources still active in Operate mode** with the detail. It
stays until you go back to Design. It is a warning about memory, not a
reason to stop the show.

A question typed in Operate gets *AI Assist is unavailable in Operate
mode*, and nothing is sent. No change is ever applied in Operate.

The MCP server closes too, with every outside tool connected to it; each
is told why, and gets the same answer until the console is back in
Design, when it opens again by itself.

## Bring in a setup from another show

**File ▸ Import ▸ Universes and I/O Setup (.qxw)…** takes the wiring of
another show into this one. It needs no AI: AI Assist can read the file and
propose the same import, but the form and the command line do it on their
own.

What it takes, for the universes you tick:

- **Universe names** (and passthrough).
- **Outputs**: each patch with its plugin, line and plugin settings
  (Art-Net or sACN address and universe, transmit mode).
- **Inputs**, with the input profile they use.
- **Feedback**.

It does not take fixtures, groups or palettes: **File ▸ Import ▸ Workspace**
does, and the form says how many the file has.

**Mapping.** Each file universe goes on a universe here (file universe 3 on
universe 1). *Network addresses* swaps an address wherever it appears
(`2.0.0.50 = 2.0.0.60`). *Plugins* swaps a plugin the file used for one you
have.

**Choices it will not guess.** If a universe here already has a setup (a
name of its own, or any patch in what you are importing), choose to
**skip** it (keep yours), **replace** it, or **renumber** (the file's goes
on a new universe at the end). If the file uses a plugin that isn't
installed here (a USB interface that isn't plugged in), choose to **skip**
those patches or **keep** them offline, or map the plugin to one you have.
Until you choose, **Import** stays grey and the preview says why. If
anything is in the way, nothing at all is imported.

**Networks.** A patch keeps the network it needs (its address and
network) exactly as the file has it, and waits, kept, until that network is
there, as a show opened away from its network does. So you can import at
your desk. The preview warns, and never stops you:

- *not currently routable* (expected when the show network isn't
  connected);
- *would leave by the DEFAULT route*: the address is only reachable through
  the house or Wi-Fi gateway, which usually means the show network card is
  down and output would go out the wrong network.

The preview shows each universe: what it has now and what it will have.
**Import** makes it as one undo step (Ctrl+Z puts the universes back
exactly; Redo again). Design mode only.

On the command line:

    config evo26.qxw
    import config evo26.qxw universes 2 map 2=1 address 2.0.0.50=2.0.0.60 missing keep
    import config evo26.qxw universes 2 map 2=1 address 2.0.0.50=2.0.0.60 missing keep apply

`config` lists the file's universes and patches. `import config …` shows
the preview; add `apply` to make it. Other words: `sections
universes,outputs,inputs,feedback`, `plugin Old=New`, `collision
skip|replace|renumber`.

With AI Assist on, `? take universe 2 and the Art-Net setup from
evo26.qxw, put it on 1` makes the assistant read the file and propose the
import as a step in the checklist; it is applied, like any step, only when
you confirm.

## Outside AI tools (MCP)

An AI tool that runs outside qlcconsole on this computer, such as Claude
Code, Claude Desktop or a local agent, can work with the show that is open
through the Model Context Protocol (MCP). It gets the same operations AI
Assist uses, with the same names, descriptions and arguments: list the
fixtures, find address conflicts, describe a function, say why a fixture is
on, and so on.

It answers with its own model, on its own account: Claude Code and Claude
Desktop use your Claude plan, and need no API key here. What they ask the
console, and its answers, go to Anthropic with the rest of your chat.

### Turning it on

In **Settings ▸ AI Assist**. **Turn on AI Assist** can be on or off; it is
about the model that answers in qlcconsole.

- **Let AI tools on this computer use the show (MCP server)** lets a tool
  ask questions. Questions change nothing.
- **…and propose changes** also lets it propose changes. A proposed change
  is never applied by the tool. It appears in the Show Tree's command line
  as a checklist, as AI Assist's own proposals do, and the footer shows
  *An AI tool proposes N change(s)* wherever you are. **Enter** (or
  **Apply**) applies every ticked step as one undo step; **Esc** discards
  them. Each further change the tool sends adds a step to the same
  checklist.

Both are off by default. Under the boxes the page says whether it is ready
and how many tools are connected, then has the steps below for each tool,
with a **copy** beside each thing to type or paste.

### Connecting a tool

The tool starts `qlcconsole --mcp`. That opens no window and loads no show:
it passes the tool's messages to the qlcconsole that is running. Use the
path the settings page shows. For the app in Applications:

**Claude Code**: type this once in a terminal, then start Claude Code. With
`--scope user` it works from any folder; without it, only from the one you
typed it in.

```
claude mcp add --scope user qlcconsole -- /Applications/qlcconsole.app/Contents/MacOS/qlcconsole --mcp
```

**Claude Desktop**: in the menu bar, **Claude ▸ Settings…**, then
**Developer ▸ Edit Config**. Put this in the file it shows
(`claude_desktop_config.json`), save it, quit Claude and open it again. If
the file already lists other servers, add only the `qlcconsole` part:

```json
{
  "mcpServers": {
    "qlcconsole": {
      "command": "/Applications/qlcconsole.app/Contents/MacOS/qlcconsole",
      "args": ["--mcp"]
    }
  }
}
```

Any other MCP client that starts a "stdio" server is set up the same way:
the command with `--mcp`.

Open the show in qlcconsole, stay in Design, and ask the tool something
like *"list the fixtures in qlcconsole and check for address conflicts"*.
The tool works on the show that is open, not on a file. To work on another
show, open that show in qlcconsole.

### What keeps it safe

- **This computer only.** The tool reaches qlcconsole through a local
  socket (a named pipe on Windows), never a network port, and only your
  user account can open it.
- **You decide.** Questions run when asked. Changes are only proposals until
  you apply them, always as one undo step. The tool can't send a raw
  command line.
- **Never in Operate.** Going to Operate closes the server. A tool that asks
  then is told *AI Assist is unavailable in Operate mode*, and nothing
  runs.
- **Off means off.** With the box unticked nothing listens. The tool gets
  *qlcconsole isn't taking MCP requests* with what to check. Fix that and
  reconnect (in Claude Code: `/mcp`).

Only one qlcconsole on a computer can have the server. A second one says
so on its settings page.

## Not in this version

AI Assist will never touch playback, timing or live output.
