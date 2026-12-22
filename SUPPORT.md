# Support

[qlcconsole](https://github.com/sandinak/qlcconsole) is a fork of QLC+ 4,
maintained by one person and **not affiliated with the upstream QLC+
project**. Questions, bugs and requests about qlcconsole, including how
QLC+ 4 features behave in it, go to
[this repo's issues](https://github.com/sandinak/qlcconsole/issues), not to
the upstream forum: upstream's developers shouldn't have to answer for a
fork.

## What qlcconsole promises QLC+ 4 users

- **Your shows are safe here.** A show QLC+ 4.14 opens, qlcconsole opens,
  plays and saves without changing it unless you ask. Stock QLC+ 4.14 can
  open it again; it skips what only qlcconsole has (the Show Tree, venues,
  focus calls), and loses those if it saves the file; qlcconsole names what
  it would lose when you save a .qxw. Every build's test gate checks that
  QLC+ 4.14.4's own engine opens a .qxw saved here.
- **The Classic QLC+ view stays**: QLC+ 4's tabs, names and toolbars. New
  features never require leaving it to keep a show working.
- **Fixture definitions keep arriving**: definitions from QLC+ upstream are
  brought in every release, and upstream fixes are reviewed each release
  and logged in [docs/dev/UPSTREAM.md](docs/dev/UPSTREAM.md).
- **macOS, Windows and Linux builds**, on Qt 6, for as long as the project
  is maintained. Security fixes and fixes for OS updates that break the app
  come first. A Raspberry Pi 5 (64-bit) `.deb` is attached to most releases.
- **If maintenance stops, this page says so**, and the last release stays
  downloadable with its source.

QLC+ 4.x is in maintenance upstream; qlcconsole keeps its widgets UI going.
If you use QLC+ 5 and it works for you, keep using it.

## Where to get help

- **In the app:** **F1** opens the help page for whatever you are looking
  at; the same pages are the [user guide](docs/features/README.md). When
  something isn't doing what you expect, try
  [Troubleshooting](docs/features/troubleshooting.md) first.
- **qlcconsole:** [GitHub Issues](https://github.com/sandinak/qlcconsole/issues)
  for anything you hit in this app, the QLC+ 4 parts included. Search the
  issues first: someone may have asked already.
- **QLC+ reference:** the [QLC+ documentation](https://www.qlcplus.org/docs/)
  still describes the stock 4.x features (fixtures, DMX/Art-Net/sACN
  setup, virtual console widgets) well.
- **Professional support and training** for QLC+ (an upstream offering,
  not run by this fork): [book a session](https://qlcplus-merch.myshopify.com/products/1h-expert-qlc-consulting-session).

## Reporting a problem

Make sure you're on the latest release first: the app checks for updates
by itself, and its **About** box shows the version (such as 0.5.2) with
the build under it. Then open an
[issue](https://github.com/sandinak/qlcconsole/issues/new) with:

- **The version and build** from the About box
- **The computer:** macOS, Windows or Linux, and its version
- **The steps** that make it happen
- **What you expected**, and **what happened**
- **A show file or screenshot**, if you can share one

Please don't put a student's name or other personal details in an issue:
issues are public.

## Contributing

- To qlcconsole: open an issue or a pull request against
  [sandinak/qlcconsole](https://github.com/sandinak/qlcconsole); see
  [CONTRIBUTING.md](CONTRIBUTING.md).
- To QLC+ itself: contribute upstream at
  [mcallegari/qlcplus](https://github.com/mcallegari/qlcplus); fixes that
  matter to both go upstream too.

## Who runs this

qlcconsole is a personal fork maintained by one person in their spare
time, so response times vary. Where it is going is in
[the strategy](docs/project/STRATEGY.md). QLC+ itself is a much larger
open-source project maintained by volunteers; thank you for being part of
that community too.
