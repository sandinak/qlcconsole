<!-- 0.6.3, for CHANGELOG.md, the release notes and docs/features/whats-new.md. Part 1 replaces every line
     the 0.6.3 main train has in its CHANGELOG section. What a person will notice is kept; how each fault was
     reached is not, and there are no test names (docs/dev/TEST_MAP.md has them). -->

<!-- ===== Part 1: CHANGELOG.md, above "## [0.6.2]". The date is the day it goes out. ===== -->

## [0.6.3] - 2027-01-02

0.6.3 is a fix release for shows in use. If you only read one line: if your
spotters use phones, **set a PIN in Show Settings**, because a phone now holds
or arms a hazard only in a show that has one. And editing a show while it
plays, unplugging a board and opening another show are safer. Update before
your next show.

Shows open as they did in 0.6.2, with nothing to convert.

### Known issues

- On Windows, Pad Run, the pad's focus, walk and follow spot, MSC in and
  MIDI timecode in are off for now; the emergency stop works on every pad.

### Changed

- **A phone holds or arms a hazard only in a show with a PIN** (safety). **If your spotters use phones, set a PIN in Show Settings before your next show**, and give it to them. Without one a spotter's phone reads **NO PIN SET**, and Show Review lists the hazard as an error, since it can't fire. **KILL** on the phone always works.

### Fixed

- **Editing a show while it plays is safe at every moment.** An edit can no longer crash the app, or reach the lights half made.
- **A timeline plays on, on time, when something it uses is deleted.**
- **OSC in and MIDI Show Control in can be turned on in Connections.** Their boxes stayed greyed. The page's buttons that lead to other tabs work too, and so does a **Set Up…** in **Control ▸ Control Surfaces…** that leads to Connections.
- **On Linux, MIDI Time Code and MIDI Show Control come in**, and a pad's pressure no longer counts as another press of it.
- **MIDI boards and game controllers can be unplugged at any time** without risking a crash, also while their input profile or **Key Labels** window is open.
- **Mackie Control and OpenDeck boards can't hold the console up.** On Linux, MIDI going out to two boards at once no longer mixes.
- **The audio input reads any device right**, whatever rate and channels it has. The beat, LTC timecode, audio effects and **Audio Triggers** could hear rubbish.
- **Choosing another audio input no longer silences what listens to it.** LTC timecode, audio effects and **Audio Triggers** go on with the new one.
- **Audio Triggers and Audio Spectrum:** deleting one **Audio Triggers** widget no longer stops another, its bars also start what is on a Virtual Console page you haven't opened yet, and an **Audio Spectrum** matrix follows its group when lights are added or taken out.
- **The tempo stays as it was when the computer is busy**, with the beat from a MIDI clock or the audio input.
- **A damaged show opens, and can't hold up the app or the lights.** Before you save it, look in Show Status for **problems loading the show**.
- **An effect whose script can't be used says so.** And the script editor no longer offers **Save** for a file it couldn't read, which left an empty script in its place.
- **Remap Fixtures no longer crashes** in a show with cues on groups that share a light.
- **Quitting no longer crashes** with Focus Mode on, or with Run in a window of its own.
- **Opening another show:** a big one opens as fast as it should with the **DMX Monitor** window open, **Connections** lists the right universes, and a page in a window of its own no longer leaves an empty window behind.
- **A light given another mode is drawn by its new mode at once** on the plot, not after the show is opened again.
- **A turned plot no longer keeps the computer busy** for as long as it is on screen.
- **Right-click menus and Simple Desk:** two more crashes fixed.
- **The web page says so when a file is too big for it.** The browser could show a broken connection instead.

<!-- ===== Part 2: docs/features/whats-new.md, above "## 0.6.2 (December 2026)" ===== -->

## 0.6.3 (January 2027)

A fix release: update before your next show. **If your spotters use phones, set
a PIN in Show Settings first:** a phone holds or arms a hazard only in a show
with a PIN (safety). OSC in and MIDI Show Control in can be turned on in
Connections, and editing a show while it plays, unplugging a board and
opening another show no longer risk a crash.
