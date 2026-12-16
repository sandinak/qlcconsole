# Contributing to qlcconsole

[qlcconsole](https://github.com/sandinak/qlcconsole) is a theatre-style
console for small crews and schools, built on the QLC+ 4 engine. It is a
personal fork of [QLC+](https://github.com/mcallegari/qlcplus), and many of
the guidelines below began as QLC+'s own: the C++/Qt practice they describe
is what keeps both projects working. Issues and pull requests for qlcconsole
belong here. If your change is really about QLC+ itself rather than what
qlcconsole adds, it belongs
[upstream](https://github.com/mcallegari/qlcplus/blob/master/CONTRIBUTING.md),
and everyone gets it from there.

If you want to help improve qlcconsole, thank you!

This page says how to approach the project and what a change needs, so that
it lands cleanly and doesn't use up the one maintainer's limited time.

Keep these in mind:
- qlcconsole is a large C++/Qt 6 application.
- It runs on macOS, Windows and Linux. macOS is where it is tested most
  today (see [RELEASE.md](docs/dev/RELEASE.md)); Windows is what most
  schools have.
- It runs real shows and real classrooms, and the people using it range
  from first-day students to crews running a show night.

So the guidelines are:
- Every change comes in through GitHub, as an
  [issue](https://github.com/sandinak/qlcconsole/issues) or a pull request
  against [sandinak/qlcconsole](https://github.com/sandinak/qlcconsole). If
  you're new to git, read up on making a clean pull request first; there is
  plenty online.
- Open source doesn't mean any change will be taken. Before proposing a
  feature, read [the strategy](docs/project/STRATEGY.md): a feature
  attaches to an existing model (the Show Tree, Build and the Workbench,
  venues, focus calls, Show Status, controller schemes), ships with help and
  tests, and some asks (Ableton Link, NDI, an audio engine, QLC+ 5 parity)
  are a recorded no.
- Whether you are new to programming or expert in a language other than
  C++, spend some time with the existing code before proposing a change,
  especially the part you mean to change. There is a lot of it to learn
  from.
- Something you don't like doesn't necessarily need changing: other users,
  and their shows, may depend on it. QLC+ 4 habits stay first-class, and
  the Classic QLC+ view keeps QLC+'s own tabs.
- A change that works for you may not work on every platform qlcconsole
  runs on. This is especially true of platform code: audio and video,
  timers, plugins, UI details. Test on more than one platform if you can,
  Windows most of all.
- A change in one area can affect (and break) another. If you're unsure,
  ask in an issue before you start.
- Before adding an option, ask whether it is really needed: a new user
  faces every option at once. The number of menu items should stay the
  same or fall.
- New features and options are documented in the help, the guides in
  [docs/features/](docs/features/README.md) that **F1** opens in the app,
  with a line in [CHANGELOG.md](CHANGELOG.md). If you don't write it,
  someone else has to.
- qlcconsole uses Qt Test. Before opening a pull request, run `make check`
  (`./check-all.sh`) and make sure your change didn't break anything. If a
  test fails, fix your code first. A new feature or fix comes with its own
  test.
- Follow the coding style of the code around your change, which is
  QLC+'s: especially braces, parentheses and spaces.
- Changes to the engine classes or the VCWidget class **must be discussed
  first** in an issue.
- Take responsibility for your change. Don't send code without careful
  testing in the hope that someone else will test it better.

Every change is different. A change of a few lines is usually reviewed
quickly and likely to be merged. A change of dozens or hundreds of lines
gets everything above. The more you explain what you did and why, the
quicker the review.

### Images: no colour profiles in PNGs

Every PNG in the tree must be untagged -- no `iCCP`, `sRGB`, `gAMA`, `cHRM`
or `cICP` chunk. Qt turns those into a colour space on the loaded image, and
Qt 6.11.x on macOS frees that colour space too early when it converts the image
for AppKit (cursors, drag pixmaps, icons; QTBUG-147602), which crashes the app.
Image editors and macOS screenshots add a profile by default, so after adding
or replacing a picture run

    tools/png-colour-chunks.py --strip path/to/new.png

It drops only those chunks; the pixels are untouched, and the app never
colour-managed them anyway. `make check` (check-all.sh, which runs unittest.sh in each leg) and `tools/help-shots.sh` fail
if any PNG still carries one.
