---
layout: student
title: "Install qlcconsole"
permalink: /class/install/
nav_exclude: true
search_exclude: true
today: "qlcconsole is free for Mac, Windows and Linux. No lighting hardware needed: the stage is a 3D model on screen."
---

## Download

Open the [qlcconsole Releases page](https://github.com/sandinak/qlcconsole/releases)
and take **qlcconsole 0.6.0**, or a newer release that isn't marked
*Pre-release*. The lessons are checked on 0.6.0. Under **Assets**, pick your file:

| Computer | File |
|---|---|
| Mac (macOS 12+) | `qlcconsole-…-universal-….dmg` |
| Windows 10/11 (64-bit) | `qlcconsole-…-win64-setup.exe` |
| Linux (64-bit Intel/AMD) | `qlcconsole-…-x86_64.AppImage` |

## Install

- **Mac:** open the `.dmg`, drag **qlcconsole** into **Applications**,
  open it from there.
- **Windows:** run the setup file (it needs no administrator). It isn't
  signed yet, so Windows may stop it once:
  - *"Windows protected your PC"*: click **More info → Run anyway**.
  - The browser says the file *isn't commonly downloaded*: choose **Keep**.
  - *"Smart App Control blocked…"*, with no **Run anyway**: this PC allows
    only signed apps. Ask a parent or teacher before you change it
    (**Windows Security → App & browser control → Smart App Control
    settings → Off**), or use another computer.
  - A PC in **S mode**, or a school laptop that blocks installs, can't run
    it: use another computer.
- **Linux:** make the file runnable (right-click → Properties → *Allow
  executing*, or `chmod +x qlcconsole-*.AppImage`), then double-click it.
  Ubuntu 22.04 or later and Fedora; RHEL, Rocky and Alma 9 or later from
  version 0.7.
- **Chromebook:** only with the Linux development environment on *and*
  an Intel or AMD chip; then follow the Linux steps in **Linux files**.
  Otherwise the browser does Lessons 0.1 to 1.1 on its own, and part of
  some others: see [Editing on a Chromebook](../chromebook/).

## Your shows

- Make one folder for the course: **Documents → qlcconsole** (Chromebook:
  **Linux files → qlcconsole**).
- Open a lesson's show with **File → Open**. Save your own work with
  **File → Save As** under a new name, like `Lesson01-yourname.qlcc`.
- To bring a show to class: USB stick, the school's cloud drive, or email
  it to yourself.

The course shows aren't connected to real lights, so the footer reads
**No outputs: preview only**. That's expected.
