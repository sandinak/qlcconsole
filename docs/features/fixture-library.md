# Finding fixtures online

qlcconsole comes with QLC+'s fixture library: well over a thousand
definitions, written and checked by the QLC+ community over many years.
When the fixture you need isn't on your computer, **Search online** in the
Add Fixture dialog also looks in two libraries on the web:

- the **QLC+ fixture library**, newer than the copy your version came
  with (definitions added upstream since), and
- the **[Open Fixture Library](https://open-fixture-library.org/)**, a
  shared library that many lighting programs use, which writes its
  fixtures in QLC+'s format too.

## Getting a fixture

1. Open **Add Fixture…** (or **Add to Inventory…**) in the Fixture
   Manager.
2. Tick **Search online** beside the search box. It stays ticked until you
   untick it.
3. Type part of the maker or the model, for example `chauvet slimpar`.
   Matches on your computer are listed as always; matches from the web
   that you don't have yet are listed under **Online**, with where they
   come from. Hover one to see its modes.
4. Pick one. qlcconsole downloads it, checks it (below) and adds it to your
   Fixtures folder; the line under the list says so, and the fixture is
   selected, ready to patch.

From then on it is a definition like any other: it is in the list without
**Search online**, the Fixture Editor opens it, and **saving the show keeps
a copy of it inside the show**, so the show opens on another computer, or
at a venue with no network, with the same fixture.

If a newer version of that fixture is published later,
[Definition Updates](definition-updates.md) offers it, with its usual
check of what changes and a way back. Picking a fixture you already have
never overwrites your copy.

## How fixtures are checked

A definition passes four checks before it reaches a show:

| Check | Who runs it | What it looks at |
| --- | --- | --- |
| Review | QLC+'s maintainers; the Open Fixture Library's reviewers | Modes and channels against the manual, names, links |
| Their own tests | QLC+ and the Open Fixture Library, on every change | The file format, required fields, channel types, physical data |
| The index | qlcconsole, every night | The format again, every mode's channels are defined, QLC+'s own fixture tool, no duplicates; a file that fails is left out |
| Your computer | qlcconsole, when you pick it | The file is exactly the one the index lists (its checksum), it loads, and it is the fixture you picked |

A file that fails on your computer is not used, and the line under the list
says why. Your show and your Fixtures folder are left as they were.

## When it can't reach the web

The online list is kept for a day, so a search still works for a while
without a network. With no list at all, **Online** says the list isn't
available; everything on your computer works as before. Nothing is fetched
unless **Search online** is ticked, and nothing is sent about you or your
show: the requests ask for the list and for the file you picked.

## Where the fixtures come from, and thanks

- **QLC+ fixture library**: Apache-2.0, the same license as qlcconsole.
  Each file keeps its author.
- **Open Fixture Library**: MIT License, Copyright (c) 2017 Florian & Felix
  Edelmann. Each file says it came from the Open Fixture Library and which
  fixture page.

Both libraries grow because people add the fixtures they own. If you write
a definition for a fixture that isn't in either, please share it with them:
the [Open Fixture Library's editor](https://open-fixture-library.org/fixture-editor)
takes it without an account, and QLC+ takes it as a pull request to its
[fixture library](https://github.com/mcallegari/qlcplus/tree/master/resources/fixtures).
