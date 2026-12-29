---
title: Install qlcconsole
nav_order: 3
---

# Install qlcconsole

qlcconsole is free and runs on **Mac**, **Windows** and **Linux**. You
don't need any lighting hardware: the course stage is a 3D model on
screen.

**Download qlcconsole 0.6.0 (or later) from the
[qlcconsole Releases page](https://github.com/sandinak/qlcconsole/releases).**
The lessons are checked against 0.6.0. Take the newest one without a
*Pre-release* badge. Under its **Assets**, pick the file for your computer:

| Your computer | File to download | Ends in |
|---|---|---|
| Mac (macOS 12 or later; Apple or Intel chip) | `qlcconsole-…-universal-….dmg` | `.dmg` |
| Windows 10 or 11 (64-bit) | `qlcconsole-…-win64-setup.exe` | `.exe` |
| Linux (64-bit Intel/AMD) | `qlcconsole-…-x86_64.AppImage` | `.AppImage` |
| Chromebook | see below | |

## Mac

1. Open the `.dmg` you downloaded.
2. Drag **qlcconsole** into **Applications**.
3. Open it from Applications. (It is signed by its developer, so macOS lets
   it open. If macOS still asks, click **Open**.)

## Windows

1. Run the `…-win64-setup.exe` you downloaded.
2. Windows may say **"Windows protected your PC"** (the installer isn't
   signed yet). Click **More info → Run anyway**. If the browser says the
   file *isn't commonly downloaded*, choose **Keep**.
3. Follow the installer (it needs no administrator), then open
   **qlcconsole** from the Start menu.

**No "Run anyway"?** On many Windows 11 PCs **Smart App Control** allows
only signed apps, and it can't make an exception for one. It can be turned
off in **Windows Security → App & browser control → Smart App Control
settings**; that lowers the whole PC's protection, so the PC's owner
decides ([Microsoft's page about
it](https://support.microsoft.com/windows/smart-app-control-faq-285ea03d-fa88-4d56-882e-6698afdb7003)).
Otherwise use another computer. A PC in **S mode** can't run it either.

School-managed laptops often block installing programs; if yours does,
ask your teacher.

## Linux

1. Make the file runnable: right-click it → Properties → *Allow executing*,
   or in a terminal `chmod +x qlcconsole-*.AppImage`.
2. Double-click it (or run `./qlcconsole-*.AppImage`).

It runs on Ubuntu 22.04 or later and on Fedora. From version 0.7 it also runs
on RHEL, Rocky and Alma 9 or later.

## Chromebook

A Chromebook can run it only if **both** are true:

- its **Linux development environment** is turned on (Settings → Advanced →
  Developers). Many school Chromebooks don't allow this;
- it has an **Intel or AMD** chip (Settings → About ChromeOS → Additional
  details). The Linux version doesn't run on ARM Chromebooks.

If both are true, download the `.AppImage`, move it into **Linux files**
and follow the Linux steps in the Linux terminal. If not, the browser does
Lessons 0.1 to 1.1 on its own; from Lesson 1.2 on you need a Mac or PC with
the app to see and play your work ([Editing on a
Chromebook](class/chromebook/)).

## Get the course files

Each lesson links its show files (`.qlcc`). On GitHub: click the file,
then the **Download raw file** button (↓). In qlcconsole: **File → Open**
and pick it.

Save your own work with **File → Save As** under a new name, so the
course file stays unchanged.

## Saving your work

Save your shows **on your own computer**. qlcconsole has no shows folder
of its own: the first time, the Save dialog opens in your computer's
default location, and after that it remembers the last folder you used.
Make one folder for the course and always save there:

| Computer | Make this folder |
|---|---|
| Mac | **Documents → qlcconsole** (in Finder: Documents, then File → New Folder) |
| Windows | **Documents\\qlcconsole** (`C:\Users\yourname\Documents\qlcconsole`) |
| Linux | `~/Documents/qlcconsole` |
| Chromebook (Linux on) | **Linux files → qlcconsole** |

Name files like `Lesson01-yourname.qlcc`. A `.qlcc` file carries
everything the show needs, so it opens on any computer.

**Bringing a show to class:** copy the `.qlcc` to a USB stick, upload it to
the school's cloud drive (Google Drive / OneDrive), or email it to
yourself. In class, download it and **File → Open** it.

## Real lights and the network

The course shows aren't connected to any real lights and send nothing
on the network. That's why the footer reads **No outputs: preview only**,
in grey.
