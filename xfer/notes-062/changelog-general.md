<!-- 0.6.2, for CHANGELOG.md and the release notes. Replaces the 13 lines from "What a DMX USB Pro receives
     is never sent out again" to "Smaller ones from the same review", in that order, and adds the line for
     10eae81d0 (Simple Desk). Same wording for next. What a person will notice is kept; how each fault was
     reached is not. -->
- **A review of every way data comes in and goes out** (safety, 2026-12-30): lighting inputs, MIDI, OSC, the web pages, show files and scripts were tested with damaged and hostile data, and the faults below fixed. If other people can reach your console's network, or you open shows from others, please update.
- **DMX USB Pro interfaces with inputs and outputs** keep the two apart, so what comes in can't change what goes out.
- **Scripts can't hold up the lights' output**, whatever they start.
- **Web pages can't hold up the lights' output**, whatever they ask of Simple Desk.
- **OSC and MSC** messages are checked before they are used.
- **OS2L (VirtualDJ)** messages are checked and have limits. Up to eight programs can be connected.
- **The web pages ask for the PIN again when it changes**, and when another show is opened. An account's open pages close when its password or level changes, or it is removed. After many wrong passwords there is a wait.
- **The web server has limits** on connections and sizes, and its accounts file can be read by its owner only.
- **Open the web pages by the console's address**, its **.local** name, or its name on your own network. Any other name is refused, and so is another site's page.
- **Art-Net and sACN are heard on the network you patched**, not on the computer's other ones. sACN's preview levels are not taken as levels.
- **RDM, MIDI, Enttec Wing and audio input** take odd answers from devices without stopping or closing the app.
- **WLED**: a fixture's address must be an address, and what a device answers has limits.
- **Names are shown as typed** in labels and tooltips. Bold and colors in a caption work as before.
- **A show from someone else opens less by itself**: a video that comes from the network waits for Operate, or for its first play, and a lesson's handout must be a web page (http or https).
- **Smaller ones from the same review**, in the update check, Import Connections, the spoken cues and MSC output.

<!-- What's new, one line: -->
Safer with other people's networks, devices and show files. The web pages may ask for the PIN once more.
