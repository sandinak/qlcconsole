---
slug: computers
title: Computers and operating systems
menu_order: 1
parent: hardware
toc: yes
---
qlcconsole runs on a Mac, a Windows PC or a Linux PC, and it can run on a
Raspberry Pi 5. A Mac is where it is built first and what our own shows run
on, so that is what we'd pick. Any of them has the power for a school show.

| System | What you need | Download | How well tested |
|---|---|---|---|
| **Mac** | macOS 12 or later, Apple silicon or Intel | One app for both, signed and checked by Apple | Best: our shows run on it |
| **Windows** | 64-bit Windows 10 or 11 | An installer, no administrator needed | Good, measured less: not yet used on a show of ours |
| **Linux** | A 64-bit Intel or AMD PC, Ubuntu 22.04 or newer | One AppImage file | Very good: hours of a real show |
| **Raspberry Pi** | A Pi 5 with 64-bit Debian 13 | None: you build it from source | Good for a small fixed rig |

[Download qlcconsole](/download/)

## Mac

The same download runs on Apple silicon and Intel Macs. Our own Macs run
macOS 26 and 27. We've checked the download on a clean Intel Mac with
macOS 13. On an Intel Mac with macOS 12 we've used 0.6.1, and 0.6.3 passes our
release checks. The full test suite runs on a
Mac before every release.

An Intel Mac sends DMX well, but its 3D Rig Overview is about four times
slower, so keep that closed during the show.

## Windows

The installer puts qlcconsole in your own user folder, so a student can
install it without an administrator. It isn't code-signed yet, so Windows
warns the first time: choose **More info**, then **Run anyway**.

We've installed and used it on Windows 10, and the tests run on Windows with
every update to the main code. We haven't run it on a Windows 11 computer of our own yet, or
measured its DMX timing on a show computer.

**Not on Windows yet:** Pad Run, the game controller's focus, walk and follow
spot, MSC in and MIDI timecode in. The game controller's emergency stop works on Windows too.

Setting up a room of PCs? See [Running qlcconsole in a Windows lab](../../../docs/features/windows-lab.md).

## Linux

The download is an AppImage: make the file executable and run it, with
nothing to install. We check it on clean copies of Ubuntu 22.04 and 24.04,
and run the full test suite on Debian 13.

Give the DMX timer real-time priority. **Settings ▸ Performance** shows the
commands to copy.

## Raspberry Pi

A Raspberry Pi 5 can run a small fixed rig. It needs the 64-bit Raspberry Pi
OS based on Debian 13. There is no ready-made download, so someone has to
[build it on the Pi](../../../docs/dev/RASPI.md), which takes about 35 minutes.

We've only run the console on a Pi 5. An older Pi 3 makes a good
[OLA bridge](/features/ola/) to the lights.

## Phones and tablets

A phone or tablet doesn't run the console, but it works beside it over Wi-Fi,
in its web browser with no app to install:

- **Spotters** hold flame, CO₂ and other hazards from their own phones. If a
  phone drops off the Wi-Fi, the hazard cuts within about a second.
- **Crew** such as the house curtain and fly rail get their standby and GO calls.
- **The operator** can call GO from a phone or tablet.

[Spotters and hazards](/features/spotters-and-hazards/) covers the phones and
[setting up their Wi-Fi](/features/spotters-and-hazards/#setting-up-the-wi-fi).

## Chromebooks

The app doesn't run on a Chromebook. The [web editor](/edit/) opens a show
file in the browser to change its patch and cues, but it doesn't run a show.

## How big a show each one runs

A real show is light work. Our 240-fixture show uses about a quarter of one
processor core on an M4 Mac or an Intel i7 Linux PC, and about half a core on
a Pi 5. These are the limits, on a test load much heavier than a real show:

| Computer | Universes the engine keeps smooth |
|---|---|
| Apple M4 Max Mac | 900 |
| Intel i7 Linux PC (2019) | 256 |
| Raspberry Pi 5 | about 100, or about 130 with real-time priority |
| Windows PC | Not measured yet |

That is the engine working out the frames. On a small computer, sending can
run out first when every channel changes every frame: a Pi 5 sent 32
universes of Art-Net at the full 50 frames a second that way, and the i7 64.
A universe that isn't changing costs almost nothing to send.

**Memory:** a real show used 100 to 200 MB in runs of 4 to 12 hours. For a
Mac we'd buy 16 GB, because the rest of the computer needs room too.

[Performance](/features/performance/) has the charts, what we'd buy, and how
to set a computer up for a show.
