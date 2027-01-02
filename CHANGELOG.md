# Changelog

All notable user-facing changes to qlcconsole are documented here. Format
loosely follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

This is the fork's own changelog — for the detailed development log (with
per-feature build notes and deferred follow-ups), see [DONE.md](docs/project/DONE.md) and
active work in [TODO.md](docs/project/TODO.md).

Versions here are independent of the QLC+ base version embedded in the
in-app build string (see [RELEASE.md](docs/dev/RELEASE.md) for how the two relate).

## [Unreleased]

- **0.7: on the X-Touch's second bank, a cue with fewer layers shows its strips** (the bench walk, 2027-01-02). Picked with the mouse, its eight strips stayed blank until **BANK ◀**, as if the board had died. The board goes back to the first bank by itself now, and its Board Log says so; the chip counts hits and target moves too (*layers 9-10*, not *9-8*). `SurfaceSim_Test::aCueWithFewerStripsComesBackToItsFirstBank`.
- **0.7: right after a show opens, a layer's strip no longer sits at 0% under a lit light** (the bench walk). The first cue picked in a big show can reach the stage after the board has read it; the board looks again until it has. `SurfaceSim_Test::aStripFollowsALookThatComesUpLate`.
- **0.7: SOLO and MUTE on the X-Touch no longer leave faders at 0%** (the bench walk). When a layer was heard again, its strip was read before its lights were back: it said 0% and its motor went down and stayed there, under a lit layer. The same after a hit's **SOLO**. A quiet layer's fader keeps its place now. `SurfaceSim_Test::aMutedLayersFaderKeepsItsPlace`.
- **0.7: the X-Touch's chip names the layer whose colour is on the faders** (the bench walk): one **▼** further than its lights, it read *Show Tree ·  · colour*, with no name. `SurfaceSim_Test::theXTouchMixesALayersColourOnItsFaders`.
- **0.7: a quick first move of a group master's motor fader is taken** (the bench walk, run for the X-Touch video 2027-01-02). In Cues mode, a strip just given its group, or back from Show Tree mode, could refuse a quick pull with *move it to 100% to take over*, and the lights stayed up: its first report was further off than the pick-up allows. The app put the motor there, so it follows from there now, as a layer's fader does; a strip fader for the effects' speed or size too. A fader that isn't where the app put it still waits. `SurfaceSim_Test::aQuickPullOfAGroupMastersFaderIsTaken`.
- **0.7: pixels an effect alone lights can be ridden from their strip** (the bench walk). On a layer with an effect and no colour or Dimmer of its own, on lights with no dimmer (pixels, RGB bars), the X-Touch's strip said 0% while its meter moved, and the first touch of its fader put the lights out, at any level. It starts at the level the effect plays at now (100% with no Dimmer look), the effect goes on at the fader's level, and **ENTER** stores that as a Dimmer look. `HitRuns_Test::pixelsAnEffectAloneLightsRideFromItsLevel`.
- **0.7: a hit muted on its strip says so when its key is pressed**: *1.0.1.H1 is muted on its strip: nothing plays*, where the footer said it was on. A hit with no name is called *H1* in the board's messages, not *H1 H1*. `SurfaceSim_Test::aMutedHitsKeySaysSo`.
- **0.7: STAGE on a cue's page follows each GO and Back** (the bench walk). With another cue selected in Operate it went on naming the cue that was live when the page was last drawn. `ShowTreeView_Test::theContextBarSaysWhatIsInEditAndOnStage`.
- **0.7: Back goes past cues that follow on by themselves** (the bench walk, 2027-01-02). Back landed on the last of them, which ran straight on to the cue Back was pressed on, so you could never get further back. Back now undoes the last **GO**: it goes to the nearest cue before that waits for one (or the loop that runs until GO). The line that says what Back moves says what this one does. Show Tree lists only; a plain chaser steps back one at a time, as in QLC+. `ShowTreePlay_Test::backGoesPastCuesThatFollowOn`, `TrackBack_Test::aJumpSaysWhichCurtainItMoves`.
- **0.7: Remap Fixtures no longer crashes in a show with a cue on two groups that share a light** (the crash hunt, 2027-01-01; in 0.6 too): that cue was made again while the remap went through the show, and the one it replaced was deleted under it. It is made once now, when all is remapped. `Crashes_Test::remapWithACueOnAGroup`.
- **0.7: an effect you give to somebody arrives whole** (in 0.6 too). **Import…** dropped its words, drawn path and picture, and so did **Save to My Effects…**. If the other computer had a different script of the same name (two people's "my-effect"), it ran that one without a word; now yours goes beside it. A file or script made for a newer qlcconsole is refused and says so, where it loaded and lit nothing. `EffectFile_Test` (engine/test/effectfile).
- **0.7: two scripts called the same are both there** (in 0.6 too). With a copy of one of our effects in your own scripts folder, every look on ours stayed dark. Both are listed now, ours as *(built-in)*, and a show always gets the one it names. `EffectFile_Test::aCopyWithTheSameNameHidesNothing`, `twoScriptsWithOneName`.
- **0.7: Save to My Effects… keeps a script that only the open show has**, so the effect plays in your other shows too. `EffectFile_Test::aScriptOnlyTheShowHas`.
- **0.7: Edit Script… on an effect that comes with qlcconsole offers a copy of your own to edit.** It wrote into the app itself, and the next update took your changes away. `EffectFile_Test::aCopyToEdit`.
- **0.7: what an effect promises is checked before every release**: no effect, setting, default or option that shipped goes away or moves, so effects made with 0.7 play the same in the versions after it. `EffectFile_Test::whatIsReleasedStays`.
- **0.7: a board pulled out while its Key Labels window is open no longer crashes the app** (the crash hunt; in 0.6 too), nor does a new job, a page set or another board plugged in meanwhile. The board's drawing is made again once what was opened from it is shut. `SurfaceMap_Test::aBoardPulledAsItsKeyLabelsAreOpen`.
- **0.7: Undo pressed twice in a row on the plot, at a change from before the patch was locked, undoes one step** (the crash hunt). The second press asked again under the first question and took its step away, and answering the first then crashed when none was left. `Monitor_Test::undoPressedAgainAsItAsksUndoesOnce`.
- **0.7: a turned plot no longer keeps a processor busy** (the crash hunt; in 0.6 too). With the Lighting Studio's plot turned (**⟳**) and a truss, riser or tower on it, each paint turned their names back upright and so asked for the next one: about a thousand paints a second for as long as it was on screen. `PlotAlignment_Test::aTurnedPlotComesToRest`.
- **0.7: a light given another mode is drawn by its new mode at once** (the crash hunt; in 0.6 too). The plot kept the heads, colours and channels of the old mode until the show was opened again, and read past the light's values when the new mode has fewer channels. A shutter channel whose definition leaves values out is drawn right as well. `MonitorFixtureItem_Test::aNewModeIsDrawnByItsOwnChannels`, `aShutterWithValuesLeftOut`.
- **0.7: a page in a window of its own is in one window only** (the crash hunt; in 0.6 too). Opening a show that remembers a page in its own window, with that page in one already, left the first window up and empty, and closing it, or quitting, crashed. `AppViews_Test::aPageInItsOwnWindowIsInOneWindow`.
- **0.7: a speed dial with no speed no longer runs its tap light a thousand times a second** (the crash hunt; in 0.6 too, with a recent Qt). An EFX whose fades had no time of their own did it for as long as its editor was open. `SpeedDial_Test::aSpeedOfNoLengthDoesNotTick`.
- **0.7: a look, chaser or effect deleted at the very moment a timeline starts or ends no longer risks a crash** (the crash hunt, ThreadSanitizer; in 0.6 too). The timeline's run was told of the deletion on the screen's thread while the output timer could be deleting the run. Now the timeline tells it, and holds it meanwhile. `ShowRunner_Test::aLookDeletedAsItsClipPlays`.
- **0.7: a cue or layer picked in the Show Tree no longer keeps a processor busy** (the crash hunt, 2026-12-31). Since 12-25 the bar on top of its page asked for a new layout each time it was laid out, so the app was never done with the page: 99% of a core for as long as a cue or layer was picked, about 1% now, and once in a while a freeze. 0.6 never had it. `ShowTreeView_Test::aPageAtRestIsNotLaidOutAgain`, and `AppViews_Test::everyTabComesToRest` for every tab.
- **0.7: a right-click menu shuts when what it is for goes away** (the crash hunt; in 0.6 too): a Simple Desk channel as another page or view came up, or a line's picture on a cue's page as a GO on a board moved on. The app crashed. `ContextMenus_Test::aMenuShutsWhenWhatItIsForGoes`.
- **0.7: long freezes with a big rig are gone** (the crash hunt, 2026-12-31: the whole app driven by random hands, with a memory checker and a timing checker in it). Each did its whole work again for every light: **Expand All** in Fixtures and in a console fader's channel list (the columns were fitted once a row), **Add RGB Panel** with a big panel, many lights added at once (Build's list of groups), and a big show opened with the **DMX Monitor** window open (minutes). `Crashes_Test::expandAllInABigFixtureList`, `::aBigRgbPanel`, `::manyLightsAtOnce`, `::aBigShowWithTheDmxMonitorOpen`.
- **0.7: the Rig View no longer waits for the Timeline's songs to be read** (the crash hunt). With no graphics chip to draw on, a frame shared its light among the threads that read new songs, and the app stood still until they were through. `Crashes_Test::theRigIsDrawnWhileSongsAreRead`.
- **0.7: a device plugged in or pulled while its input profile is open in the editor no longer crashes on OK** (the crash hunt; in 0.6 too). `ConnectionsTree_Test::inputProfilesCanBeMadeAndDeleted`.
- **0.7: the output timer and the screen share what they share safely** (ThreadSanitizer on the whole app). Opening a show could move the list of universes just as the timer copied it, and a move of the **Grand Master** could go unsaid, the fader on screen left behind the output. The Rig View's drawing threads, the beat's source, a Simple Desk cue stack, a console fader's kind and three on/off marks of the output are read safely too. `InputOutputMap_Test::loadingNeverWritesTheUniverseListUnclaimed`, `::aMovedGrandMasterIsAlwaysSaid`.
- **0.7: editing the show while it plays is safe at every moment** (the crash hunt: the engine driven alone, thousands of typed lines, GOs, look, group, light and stage edits a minute, under ThreadSanitizer). The output timer reads the show on a thread of its own, and a colour dragged, a look typed or deleted, a light put in a group, given another mode or moved on the plot could change it under the frame that was reading it: once in a very long while that crashed the app, or lit a frame from a half-made edit. Such an edit now waits for the frame under way, a few milliseconds at most (`BetweenFrames`, engine/src/betweenframes.h). So does a level a console fader moves while a cue takes or gives back its hold on the same function, and Pause on a cue as it starts. In 0.6 too.
- **0.7: `dup` with a cue selected that was deleted since no longer crashes** (the crash hunt), and a time typed as `nan`, or longer than a day, is refused instead of becoming a fade of a random length.
- **0.7: a playing look, chaser or effect deleted just as something starts it again no longer crashes the app** (the crash hunt). It is stopped and taken from the output timer before it goes, but a phrase deck or a board button that answers its stop could start it again in that moment, and the timer then ran an effect that was gone. `MasterTimer_Test::aDeletedFunctionStartedAgainAsItStops`.
- **0.7: the audio input reads any device at its own rate and channels** (the crash hunt; in 0.6 too). With a device that won't do the rate and channels chosen in Settings in 16 bits, the app took the device's own format but kept the buffer it had: with more channels than that every block was read past its end, floating point sound was taken for 16-bit noise, and the beat, LTC timecode, audio effects and **Audio Triggers** heard rubbish. The buffers now follow the device, and 8, 16 and 32 bits and floating point all read right. `AudioInput_Test::whatTheDeviceGives`, `::samplesOfEveryKind`.
- **0.7: choosing another audio input no longer silences what listens to it** (the crash hunt; in 0.6 too). LTC timecode, audio effects and a running **Audio Triggers** stayed with the input that was gone until they were switched off and on, or the app was started again; they now go on with the new one, as the beat did. An input that wasn't plugged in when first asked for is tried again when the next thing asks. `AudioInput_Test::anotherInputChosen`, `::theDeviceComesLater`, `VCAudioTriggers_Test::anotherInputChosen`.
- **0.7: Audio Triggers and Audio Spectrum, three faults** (the crash hunt; in 0.6 too). Deleting an **Audio Triggers** widget that was switched off could stop another that was on. The bars started nothing on a Virtual Console page that hadn't been opened yet, since their levels were counted in the pixels drawn. And taking lights out of a group while an **Audio Spectrum** matrix played on it wrote past the end of its picture, which could crash the app; the matrix now follows the group, and a group wider than 32 lights shows it too. `VCAudioTriggers_Test::anIdleOneGoes`, `::onAPageNeverOpened`, `AudioInput_Test::theGroupChangesUnderTheSpectrum`.
- **0.7: Pause, a fader and the output share a song's sound card output safely** (the crash hunt), and a song given another file while it plays stops. `AudioOutputs_Test::anotherFileWhileItSounds`.
- **0.7: clips and their looks can be deleted, and scripts edited, while they play** (the crash hunt; in 0.6 too): typing in a script's editor as it ran changed its lines under the output, and a look deleted from the show (in Build or Functions) while a timeline with clips of it played left the timeline reading those clips after they were gone. `ShowRunner_Test::clipsDeletedAsItPlays`, `BetweenFrames_Test::anEditWaitsForTheFrame`.
- **0.7: a name still being typed in the Show Tree's row is saved, and Close asks about it** (the crash hunt): the tree took it a moment after Save had written the file, and closing the app right after typing it lost it, unasked, when nothing else had changed. `FooterSave_Test::closeAsksAboutANameTypedInTheTree`.
- **0.7: show notes and a focus report saved as PDF say when they could not be written** (the crash hunt): over something that can't be replaced, or on a full disk, they said nothing, or kept half a file. `ShowNotes_Test::exportMakesMarkdownAndPdf`, `FocusCallsUi_Test::theFocusReportIsExported`.
- **0.7: a script stopped and started again between two frames runs from its beginning** (the crash hunt; in 0.6 too): one that was at its last line ended the new run before it began. `Script_Test::startedAgainAtItsLastLine`.
- **0.7: a board's UNDO waits for an open window** (the crash hunt; in 0.6 too): with Fixture Properties open on a light just added, UNDO on the X-Touch took the light away, and OK then wrote to it, which could crash. UNDO now says which window to close first, as Undo on the keyboard already waits for it. A fader change not stored yet is still let go at once. `SurfaceSim_Test::undoWaitsForAnOpenWindow`, `Crashes_Test::aBoardsUndoWaitsForAnOpenWindow`.
- **0.7: a length or a deck that is no number no longer stops the plot** (the crash hunt; in 0.6 too): in a damaged show, a truss's height, a platform's place or a light's that reads as no number, or as millions of kilometres, is drawn and labelled somehow. A Qt with its checks on stopped the app as the show opened; without them the label showed a made-up length. So with the floor of the rig view under a truss a hundred thousand kilometres off. `MeasurementUnits_Test::aDamagedLengthIsStillShown`, `ShowReview_Test::aLightOfADamagedShowIsInNoDeck`, `Crashes_Test::aPieceFarOffTheStage`.
- **0.7: a damaged Virtual Console position** (the crash hunt; in 0.6 too): a widget whose place or size in the show file is a number no window can have is kept in reach. It was past what a whole number can count, and a Qt with its checks on stopped the app as the show opened. `VCWidget_Test::aDamagedPositionStaysInReach`.
- **0.7: a question is about the row it named** (the crash hunt; in 0.6 too): the jog on a board moves the Show Tree's selection while "In Operate: delete …?" is open, and Delete then took the target's move out of the cue the jog was on, or did nothing for a layer. A new section with free numbers starts at the cue that was selected as its name was asked. `ShowTreeView_Test::aQuestionIsAboutTheRowItNamed`.
- **0.7: on Linux and the Pi, MIDI Time Code and MIDI Show Control come in** (the crash hunt; in 0.6 too): neither was ever passed on, and a pad's pressure came in as another press of its note, or as a release at 0; it has a channel of its own now, as on a Mac and Windows. A board unpatched the moment it was patched no longer freezes the app. `AlsaMidi_Test` (over a pretend ALSA, the flood that crashed the app too).
- **0.7: a MIDI board pulled out in the middle of a message, or the app quit then, no longer risks a crash on a Mac** (the crash hunt; in 0.6 too), and the beat of a MIDI clock that was running before the board was patched is counted from the first one. On Windows a board is let go of when the list of boards is read again, so it can be opened again, and a game controller pulled out while it is read stops reading before it goes. `Midi_Test::aDeviceClosesOnceTheDriversCallIsDone`.
- **0.7: an RGB Matrix over a group with a light saved off its grid no longer crashes the output** (the crash hunt; in 0.6 too): only a damaged or hand-edited show has one. The light takes the group's first free cell. And a matrix in such a show whose colour has a number past any list no longer runs the app out of memory. `FixtureGroup_Test::aLightOffTheGridTakesAFreeCell`, `RGBMatrix_Test::aColourNumberPastTheLimitIsLeftOut`.
- **0.7: beats that come in together leave the tempo as it was** (the crash hunt; in 0.6 too): the beats of a MIDI clock or the audio input wait while the app is busy, opening a show say, and two at the same instant were a tempo of two billion. `InputOutputMap_Test::beatsThatComeInTogetherLeaveTheTempo`.
- **0.7: a playback selected in Simple Desk, then a narrower window, no longer crashes** (the crash hunt; in 0.6 too): Simple Desk shows as many playbacks as fit. With one selected that no longer fitted, the next playback selected or the next show opened used a slider that was gone. The last one left is selected now, and one always stays. `Crashes_Test::aPlaybackSelectedThenANarrowerWindow`.
- **0.7: a new frame rate waits for the next start, whatever is opened meanwhile** (the crash hunt). Settings ▸ Performance ▸ Engine says "From the next start", but Remap Fixtures, or taking parts from another show, made the running app count its frames by the new rate at once, and every fade ran at half or twice its time until the app was closed.
- **0.7: Upgrade This Show in Operate, then Cancel at "change the show's cues?", no longer crashes the app** (the crash hunt; in 0.6 too). Nothing is changed, and the window says so. The same for a scene captured into palettes, which left new palettes behind and said it was done. `ShowTreeView_Test::upgradeRefusedInOperateChangesNothing`.
- **0.7: a show with fewer universes opened while Connections is up** (the crash hunt; in 0.6 too) no longer makes a page for each universe that went. And where a show skips universe numbers, each row of the list is its own universe's from the start. `Crashes_Test::aShowWithFewerUniversesUnderConnections`.
- **0.7: Space after Read Segments no longer asks to write them** (the crash hunt; in 0.6 too): Read Segments, on a WLED light string's properties, greys itself as it is clicked, and the keyboard went on to Write Segments beside it. `Monitor_Test::spaceAfterReadSegmentsIsNotWriteSegments`.
- **Dev: the pool watchdog no longer calls a Mac full when macOS can free the space.** It read the disk's free space alone, so brm showed 40 GB and drew a nearly-full ask, though macOS had about 163 GB for a build once it dropped its own caches. On a Mac it now counts what macOS calls available for important use, as Finder does.
- **OSC in and MIDI Show Control in can be turned on in Connections**: their boxes stayed greyed in the running app, because the page was made after what it switches on. The same went for the page's buttons that lead to other tabs, and for a Set Up… in Control ▸ Control Surfaces… that leads to Connections. `AppViews_Test::connectionsTurnsOnWhatListens`.
- **A trip to Operate at the Student level greys nothing for good**: what the level had greyed in Connections and Fixtures stayed grey after Operate and back, at Standard too, until the app was opened again. `Levels_Test::operateAtStudentGreysNothingForGood`.
- **Dev: a Mac crash report names its build.** The copy of Info.plist built into the program (so a bare dev build can ask for the microphone) was the raw file, and crash reports read the version from it: ender's two said `__QLC_VERSION__` and `__QLC_BUILD__`. It is filled in at configure time now, as the bundle's is, and `release-check.sh` fails a program that still carries the placeholders.
- **0.7: a ⌘ key held down does its job once, everywhere** (keyboard fuzz test, 2026-12-31): **⌘1** held a moment too long in the **Functions** tab made a scene for every repeat of the key, and the keys that add to the Virtual Console and the lock on the Timeline did the same. Undo, Redo and the zooms still go on while held. `AppViews_Test::aHeldKeySwitchesOnce`.
- **0.7: Undo takes back a rename in Build's palette list** (keyboard fuzz test, 2026-12-31): a palette or a folder renamed there with **F2**, a folder deleted there, and palettes or a folder dragged into another folder weren't steps, so **⌘Z** took back the edit before them instead. Each is one step now, as in the Show Tree's Library. `ProgrammingManager_Test::anEditInThePaletteListIsUndone`.
- **0.7: Return in a group's Width or Height with nothing typed is no edit** (keyboard fuzz test, 2026-12-31): the show was marked as changed, and asked to be saved. `FixtureManager_Test::returnInAGroupsSizeIsNoEdit`.
- **0.7: the web page says so when a file is too big for it** (GitHub's Windows check, 2027-01-01). Such a file was refused, but the console hung up while the browser was still sending it, so the browser could show a broken connection instead. The console now hears the rest out, for half a minute at most, and keeps none of it. `WebAccess_Test::aRefusedUploadHearsWhy`.
- **0.7: a phone holds or arms a hazard only in a show with a PIN** (safety, the review of every way in, 2026-12-31). With no PIN a spotter's phone reads **NO PIN SET**; its **KILL** still works. Show Review lists such a hazard as an error, since it never fires, not a warning. **If your spotters use phones, set a PIN** in **Settings ▸ Operate & PIN**. `WebAccess_Test::noPinNoPhoneHoldsOrArms`, `PageScript_Test::theSpotterPageOfAShowWithNoPin`.
- **0.7: Kill and Blackout never wait for a fixture that doesn't answer RDM** (safety, review of every way in, 2026-12-31): a DMX USB Pro asked such a light five times before it sent the next levels, about three seconds. Levels go out between the tries now. `DMXUSB_Test::theLightsDontWaitForAnRdmAnswer`.
- **0.7: control surfaces can't hold the console up** (the same review): what a Mackie Control or OpenDeck board sends has limits, and MIDI going out on Linux to two boards at once no longer mixes. `SurfaceSim_Test::aSlowBoardIsNotWaitedForForever`.
- **0.7: ⌘ with a letter is never a Virtual Console button's letter** (keyboard fuzz test, 2026-12-30): with the console in front in Operate, **⌘X** ran the Stop All on **X**, and ⌘R, ⌘T, ⌘L or ⌘J the widgets on those letters (Ctrl on Windows and Linux). A widget's key never has ⌘ in it, so a press with it is now the app's alone. `VCButton_Test::commandAndALetterIsNotTheLetter`.
- **0.7: in Operate, Space and Return keep the cue** (keyboard fuzz test, 2026-12-30): **Delete** in the Show Tree asks while the show runs, but with its yes under Return and Space, so a hand going back to GO deleted the cue (or the list, or the production). **Cancel** has the keyboard there now, on every such question in the Show Tree in Operate; in Design and Rehearsal nothing changes. `ShowTreeView_Test::whileTheShowRunsTheQuestionDefaultsToCancel`.
- **0.7: ⌘V or ⌘D held a moment too long makes one copy** (keyboard fuzz test, 2026-12-30), not one for every repeat of the key: in the Show Tree, Build and every list with the edit keys; Delete, Cut and ⌥⌘F12 (Rehearsal) act once too. `ShowTreeView_Test::aHeldKeyEditsOnce`.
- **Dev: the pool watchdog asks for a restart days ahead.** It warned only when a Mac's memory climbed fast enough to reach the pool's line within six hours, so a slow climb went unseen until the Mac dropped out. From two thirds of the line (lost memory or swap) it now asks for a restart in the next few days and says whether the Mac comes back by itself or someone may have to unlock it. `poolwatch.py --self-test`.
- **0.7: saving a fixture definition no longer cuts it off from a synced folder.** Where the definitions folder holds links (into a Syncthing, Dropbox or iCloud folder, say), Save in the Fixture Editor put a separate file in the link's place, so the edit stayed on that computer. It now writes the file the link points at; a link into the app's own definitions still becomes a file of its own. `QLCFixtureDef_Test::saveKeepsALink`.
- **0.7: a stop that worked no longer leaves "STOP held. Press it again." in the footer.** On a board whose stop is two keys (X-Touch One, iCON P1-M, PMJ) or Shift and STOP, the key that goes down first right after a GO is held by the double-GO guard and said so. The second key stopped everything, and that line stayed in amber beside it, on the Run tab and the phone's page for a few seconds too. It now goes as soon as everything has stopped, by the board, the keyboard or a phone, and so do *cue list released* and *Shift + STOP stops*; *stopped. Shift + Play releases the stop* goes once it is released. `XTouchOne_Test::aStopThatWorkedTakesItsWordsDown`, `FooterBar_Test::aProblemAnsweredGoesByItself`.
- **0.7: printed label strips for the MaizeDMX, iCON P1-M and nanoKONTROL2**: Print Key Labels has a strip for the MaizeDMX's 1 to 10 and ◁ rows, the P1-M's channel, bank and Flip keys, and the nanoKONTROL2's S, R and transport rows. Their names are on the keys, so each strip goes above or below its keys and the dialog says which. **6 mm TZe tape** is new, for the narrow gaps. One label a key on tape now prints only the keys that do another job than their printed name, on a board whose keys come named. A row whose spacing isn't measured (the MaizeDMX's) can be printed but is never offered on connect. `KeyLabels_Test::theOtherBoardsHaveTheirStrips`, `::aSixMillimetreTapeIsReadable`.
- **0.7: the KORG nanoKONTROL2 has a drawing** in Control Surfaces, at its real size. Like every drawn board it now takes GO (Play), Back (Rewind) and the Grand Master (Slider 8) by itself when first plugged in, each only where no other board has it; it takes no STOP, because its Stop key sits next to Play. `SurfaceSim_Test::theNanoKontrol2IsFoundAndOffersItsRoles`.
- **0.7: a PIN no longer holds the show in Operate** (his report 2026-12-25: "this latest build won't come out of operate", "it was locked on a pin", "should not be default"): setting a PIN, for the spotters' phones say, also made going back to Design ask for it. **Going back to Design asks for the PIN** (File ▸ Show Settings) is now off until you tick it, and shows already saved with a PIN open with it off. When it is on, the prompt says so and where to turn it off. The web page's Design / Operate toggle still asks for the show's PIN. `AppViews_Test::aPinAloneNeverHoldsTheShowInOperate`.

### Changed
- **0.7: changes AI Assist proposes wait while you run other commands** (the owner's ask 2026-12-30: "when running ai commands can I keep typing for other commands?"): they stay in the pane until you apply them, press **Esc** or ask something else; before, the next command threw them away, and applying them after deleting the cue they were for could quit the app. `AiAssist_Test::aProposalWaitsWhileYouWork`. [AI Assist](docs/features/ai-assist.md).
- **0.7: Return in a field gives the keyboard back to the tree** (from the review of 0.7's workflow, 2026-12-30): it stayed in the field, so after **+ Cue**, a name and Return, `Steps colour Red` made the name *Verse 1Steps colour Red*, and after a fade `cue 4.0.2` was a fade of 4.02 s, in Operate too. The same for a time, a note and the page of several cues; `dup` typed leaves it in the command line. `TypeOrClick_Test::returnInAFieldGivesTheKeyboardBack`. [Show Tree](docs/features/show-tree.md#one-keyboard-for-the-tree-and-the-line).
- **0.7: `fade 2`, `undo` and `help` leave you on the layer you were on.** They went up to its cue, and the next look typed went on every light in it. A look on the whole cue now says so: *dimmer 50 on the whole cue*. `TypeOrClick_Test::aLayerIsKept`.
- **0.7: a command that didn't run is out of the way of the next.** It stays in the line, selected: what you type takes its place, where it used to go on its end, and a click selects a cue again. **⇧↑** brings it back later. In Build's line too. `TypeOrClick_Test::aLineThatFailedIsNotInTheWay`, `::norIsItInBuild`.
- **0.7: `cue + after 1.0.4` and `before`** make the new cue there, as `copy` and `move` do; it made a cue called *after 1.0.4* somewhere else. `CommandPath_Test::aNewCueGoesWhereItSays`, `::aNewCueSaysWhyNot`.
- **0.7: `cd Towers` in a cue that only carries Towers in says where it comes from** and stays: it went to a cue list of that name in another production, with the same prompt. Leaving a cue list by a name alone now answers with the whole path. `CommandPath_Test::aTrackedLayerIsNoOtherList`.
- **0.7: `speed` is every effect's own speed**, also where its row says *Cycles per second* or *Flicker rate*: `effect speed 2`, as the help has it, answered *Did you mean spread?*. A setting an effect hasn't gets the list of those it has, `Towers off` offers `Towers out` and `Towers blue` offers `Towers colour Blue`. `ShowTreeView_Test::anEffectsSpeedTyped`, `CommandPath_Test::whatIsWrongIsSaid`.
- **0.7: `dup` typed just makes the copy**, with no window (the owner's pick, 2026-12-30). Where a new cue would track the same, the answer says so: *cue + makes one that tracks instead*. ⌘D and the menu still ask, or go by **Settings ▸ Editing ▸ Duplicate in a tracking list**. `CopyCues_Test::dupSaysCuePlusTracks`, `ShowTreeView_Test::duplicateInATrackingListOffersAddCue`.
- **0.7: STAGE AT RISK lists causes, not every universe they stop** (the owner's report 2026-12-30: "listing alot of the same error given we're off the show network", "off show network is 1 error that covers all the other per U network issues"). Off the show's network is now one line, *Off the show's network (172.18.2.0/24): 37 universes are waiting for it*, with the universes, the WLEDs that don't answer and the web pages under it to open. An unplugged interface, a plugin that isn't installed, Teaching, Send DMX off and a switch nothing answers behind are one line each the same way. A fault with a cause of its own is still a line of its own. The footer, Show readiness, Before the House Opens, the Run tab's badge and the phone page all count it once. When the network or interface is back, its line goes and the footer says what sends again and what is left. `OutputCauses_Test`. [One cause, one line](docs/features/other-improvements.md#one-cause-one-line).
- **0.7: Show readiness wraps its advice** instead of cutting it off at the edge of a narrow window: *Join it, or plug its cable in. Connected now: …* is there in full at any width. `OutputCauses_Test::theAdviceWrapsToTheWindow`
- **0.7: AI Assist knows which lights you have picked**: pick lights on the plot or in the Rig Overview and ask `? make these blue`; the change it proposes is on those lights, in the selected cue. `AiAssist_Test::thesePickedLights`.
- **0.7: Settings ▸ AI Assist sets out how to connect an outside AI tool** (the owner's ask 2026-12-30: "this needs to be alittle clearer"): the command, the state and where questions go ran together in one paragraph. Now it says first whether it is ready and how many tools are connected, then the steps for **Claude Code**, **Claude Desktop** and another tool, each with a **copy**, then what leaves the computer. The Claude Code command works from any folder; it worked only from the one it was typed in. `McpServer_Test::settingsPage`. [Connecting a tool](docs/features/ai-assist.md#connecting-a-tool).
- **0.7: asking in qlcconsole and connecting an outside AI tool have a switch each** (the owner's report 2026-12-30: "when I connect via mcp the other ollama and claude api settings are still there and confusing"): an outside tool needed **Turn on AI Assist** too, with its provider, model and key on show. Now it works with AI Assist off, and each way's settings show only when it is on. If AI Assist was off, outside tools stay off after the update. `McpServer_Test::offByDefault`, `::changeIsProposedNotAppliedUntilConfirmed`, `::settingsPage`. [Turning it on](docs/features/ai-assist.md#turning-it-on).
- **0.7: picking Claude in Settings ▸ AI Assist brings Claude's address and model** (the owner's report 2026-12-30: "it shoudl default to it when I pick claude"): an address typed for another provider stayed. Each provider now keeps its own endpoint and model, so Ollama's come back when you pick it again, and Claude saved with a plain http address is put right. The steps say how to use the API credits a Max, Ultra or Team plan includes. `AiAssist_Test::settingsPage`. [Claude](docs/features/ai-assist.md#claude).
- **0.7: AI Assist says what Claude has cost this month, with a limit if you want one** (the owner's ask 2026-12-30: "how do we track usage from qlcconsole so we don't use them up"): Settings ▸ AI Assist shows an estimate for this computer; **Monthly limit** warns at 80% and then sends nothing more until it is raised. The tools sent with every question are cached at Anthropic, so follow-up rounds and questions cost less. `AiAssist_Test::claudeUsage`. [What it has used](docs/features/ai-assist.md#what-it-has-used).
- **0.7: Settings ▸ AI Assist shows and sets Claude's effort** (the owner's ask 2026-12-30: "how do I know effort for those"): it was never sent, and nothing said the model worked at its own level. **Effort** under **Model** shows the level in use and offers what the model takes; the longest answer and the time limit grow with it. `AiAssist_Test::claudeEffort`. [The settings](docs/features/ai-assist.md#the-settings).
- **0.7: model names can be read in Settings ▸ AI Assist** (the owner's report 2026-12-30: "models are unreadable"): on a Mac the box kept the width it was made with. It fills the page now, and its list is as wide as the longest name. `AiAssist_Test::modelNamesFit`.
- **0.7: AI Assist says when no model is chosen** (the owner's report 2026-12-30: "model is required"): the question went out without a model's name and the server's bare error came back. Now it isn't sent, and the pane says how to pick one. The steps for Claude without a key say you type in Claude Code's or Claude Desktop's own window, not on qlcconsole's line. `AiAssist_Test::noModelIsSaidNotSent`. [When something is missing](docs/features/ai-assist.md#when-something-is-missing).
- **0.7: the keyboard is on the page in front, never in the footer** (found in the 2026-12-30 workflow review): when a show opened, and on the first Go to Operate, the footer's **Grand Master** could have it, so **↓** dimmed the whole rig and **Home** took it to nothing (on a Mac only with macOS's *Keyboard navigation* on; 0.6.1 does it too). The footer's Grand Master now moves with the mouse, the wheel and boards only. After a show opens, on every change of mode and when a tab comes to the front, the page you see has the keyboard, unless you had put it somewhere on it: the first time, its list or tree, not its first button (on Run that was the box for what the list follows, which ↓ then changed). Going to Operate no longer gives it to a Virtual Console that isn't showing: the console's own keys work when its tab (or window) comes to the front, with no click first. `AppViews_Test::thePageInFrontHasTheKeyboard`. [Keyboard shortcuts](docs/features/shortcuts.md)
- **0.7: a venue focus cue with nothing to begin says so, and GO goes on** (the same review; the Feb show has one): **⌘↩** stayed on the cue for good and **Start Venue Focus** did nothing, with the reason only spoken. The cue's page now says it before the show runs, and on the cue the Run tab, its page and the footer say *Venue focus: the show's focus calls have no lights. GO for the next cue*, with the whole reason in the tooltip. ⌘↩ is GO there, and Start Venue Focus is away. A start refused for any other reason says why on the Run tab and the page too, until it begins. `FocusCallsUi_Test::aFocusCueWithNothingToBeginSaysWhy`, `AppViews_Test::aVenueFocusCueWithNothingToBeginGoesOn`. [A venue focus cue](docs/features/focus-calls.md#a-venue-focus-cue-pre-show)
- **0.7: what you have left behind doesn't stay on the screen** (the same review): a palette that undo took away was still open to edit, under every cue you went to; its page closes, in the Show Tree and in the Workbench. The Show Tree's command line kept its last answer over it after you had clicked another cue; it goes when the selection moves on by mouse or arrows (it is in the record, in the terminal view). The line's own move keeps its answer, and a question still waits for its y or n. `ShowTreeView_Test::aPaletteUndoneClosesItsPage`, `::anAnswerGoesWhenTheSelectionMovesOn`, `Workbench_Test::aPaletteUndoneGoesBackToTheScene`. [The command line](docs/features/show-tree.md#the-command-line)
- **0.7: a palette's page closes when you go to another cue** (the same review, the owner's choice): opened with ✎ or from the Library, the Look Editor stayed under the page of every cue you went to after, took half of it, and a change made there for the cue in front changed every cue that uses the palette. It closes on the way to another cue or hit, by a click, the arrows or a typed cue; what you changed stays, and another layer of the same cue keeps it open. `ShowTreeView_Test::aPalettesPageClosesOnAnotherCue`, `ShowTreeWorkbench_Test::aPaletteClosesOnAnotherCue`. [The Show Tree](docs/features/show-tree.md)
- **0.7: a show changed in 0.6.1 keeps every sub-cue when 0.7 opens it again.** 0.6.1 drops what says that GO plays a cue's own look, so 0.7 took the show for an older one: the first sub-cue replaced the cue's look and was gone (5 sub-cues became 3). A show saved from now on says it in a way 0.6.1 keeps. In 0.6.1 itself, play a 0.7 show but don't change it: after any change there, GO skips the look of a cue with sub-cues. `SubCueMigrate_Test::savedAgainBy061KeepsEverySubCue`. [Sub-cues](docs/features/show-tree.md#sub-cues).
- **0.7: after a stop, timecode waits for a GO by hand** (the owner's pick, 2026-12-30): a list that follows timecode lit the stage again at its next timed cue after **STOP ALL**, **Fade and stop** or **Stop List**, with nobody pressing GO. Now it plays nothing until you press **GO** (after Stop List, on that list), and the Run tab says so under the list: *waits for GO*. Follow timecode switched on again does the same. A timeline on Follow MTC isn't started by timecode coming back either, and a count-in ends with Fade and stop as it does with STOP ALL. A stop made in Design or Rehearsal is forgotten on entering Operate. `TimecodeCues_Test::aStopWaitsForAGoByHand`, `ShowControl_Test::timecodeWaitsUntilAGoByHand`, `TimelineCues_Test::aStoppedListWaitsWhileTheTimelinePlays`, `ShowManager_Test::timecodeStartsNothingAfterAStopUntilAGo`.
- **0.7: Fade and stop offers your place back** (the owner's pick, 2026-12-30): in Operate the Run tab says *Stopped everything at 12 …* with **Load 12 as Standby**, as after STOP ALL; it said nothing, and GO played cue 1. A crash after it no longer offers to resume a cue that had been stopped. `CueRunner_Test::fadeAndStopOffersTheCueBack`, `ShowControl_Test::fadeAndStopIsToldAsStopAllIs`.
- **0.7: a finished production lets go when the next one starts** (the owner's pick, 2026-12-30): production A on its last cue stayed at full under production B, and Run showed only B. B's first GO now lets go of it, over its cue's own Out, and the footer names it. A list with a cue or a sub-cue still to go to plays on. `EffectEnds_Test::aFinishedProductionLetsGo`.
- **0.7: the first cue you add to a new song is its first cue** (the owner's pick 2026-12-30): **+ Section** made an empty cue, the cue added next came after it, and the song opened on a GO that changed nothing. **+ Cue**, ⌘N and `cue +` now use that empty cue, `cue 2.1.1` gives it that number, and the message says so. One with anything in it, a layer, a name, a note, a time, a call, a sub-cue or a hit, stays, and the new cue comes after it. Pasted or dragged cues still come after it. `ShowTreeSections_Test::theFirstCueAddedToASongIsItsEmptyOne`, `ShowTreeSectionsUi_Test::plusCueStartsANewSongWithItsEmptyCue`.
- **0.7: Delete works on a song** (the owner's pick 2026-12-30): its menu offered Delete and nothing happened. ⌫ on the song's row, **Delete Song…** and `delete song 3` ask *Delete song 3 “Finale” and its 5 cues?*, say what goes with it and what stays, and are one undo step. Several songs selected go together. `ShowTreeSectionsUi_Test::deleteOnASongAsksAndIsOneStep`, `ShowTreeSections_Test::typedDeleteSongAsksFirst`.
- **0.7: `lights 4.S1` says what a sub-cue lights** on the command line and to AI Assist, as `lights 4` does for a cue; before, it said there was no such cue. `OperationRegistry_Test::describeCue`. [AI Assist](docs/features/ai-assist.md).
- **0.7: on a Mac, the outline of the section picked in Settings no longer runs through its title** (found in the check of the 2026-12-29 train): it goes round the box under it. `SettingsWindow_Test::theOutlineLeavesTheTitleBe`.
- **0.7: AI Assist says what is missing, and how to put it right** (the owner's ask 2026-12-29: "we need to give instructions if it's not installed", "or not running", and "nice to just connect this to claude or others as well .. that should be clear in the instructions"). It said only *Can't reach http://localhost:11434*. Now the command line's pane and **Settings ▸ AI Assist** tell apart Ollama not installed, installed but not running, running without the model, nothing at the address, no API key and a refused key, each with numbered steps, links, and a **copy** beside a command to type. The line's hint offers plain words only when the model can answer: it looks for a model on this computer as you go to the line, and sends nothing about the show. The help page compares the ways in (a model here, Claude, another service, Claude Code or Claude Desktop), with what each costs and what leaves the computer.
- **0.7: Claude works as AI Assist's provider without looking up a model name.** Picking it left Ollama's model name in place, which Claude doesn't have; it now starts at Claude Opus 5.6. Claude's thinking goes back with its tool calls, as the API asks, and an answer cut off or declined says so. **Test connection**'s list no longer changes the model that is set.
- **0.7: AI Assist knows what is in the cue you are on, and a wash from a spot** (the owner's report 2026-12-29, "make all the washes in this cue blue": "we had context to know which cue .. and it should know what a wash is vs a spot ?"): it is told the selected cue's layers, tracked ones too, and which are the washes, the spots, the beams and the LED bars, from their names, the Stage Look and the definition, so it proposes the change instead of asking. The proposal says which cue it changes. Type `lights` to see what a cue lights by kind, `lights 1.0.2` for another. `OperationRegistry_Test::describeCue`, `AiAssist_Test::thisCueAndItsWashes`.
- **0.7: an AI Assist answer goes away when you move on** (the owner's report 2026-12-29: "all the error from the ai work didn't go away"): with the next command that runs, another selection, **Close** or **Esc**. So does what the line says when a question can't be sent (*No API key for Claude*). A change waiting to be applied stays. `AiAssist_Test::anAnswerGoesWhenYouMoveOn`, `::claudeWithoutAKey`, `ShowTreeView_Test::anAiAnswerGoesWhenYouMoveOn`.
- **0.7: a moving head whose definition gives its colours without presets has the moving wash icon**, not the plain moving head's, as one with presets has.
- **0.7: a command that is refused changes nothing in the show.** In a show saved before sub-cues had an S, the first typed line, even one with a mistake, renamed what plays its sub-cues ("4.1-Stomp" to "4.S1-Stomp") with nothing said. Those names now follow with the first change you make. `ShowTree_Test::aRefusedLineLeavesTheNamesAsSaved`.
- **0.7: a sub-cue is numbered with an S, 1.1.1.S1, as a hit is with an H** (the owner's question 2026-12-29: "you could have a sub cue of 1.1.1.11 right?"): 1.1.1.5 is now always a cue between two others, 1.1.1.S5 always a sub-cue, in the Show Tree, the Run tab, cue sheets, phone pages and boards. Typed with an S or without, both find it. The show file and other gear (OSC, MSC) keep the number without the S. The calling script's cue menu and the list of hazard cues show each sub-cue under its cue too, not after every other cue. `ShowTree_Test::subCuesAreNumberedWithAnS`, `CallingScriptView_Test::theCueMenuHasSubCuesUnderTheirCue`, `ShowControl_Test::otherGearKeepsTheOldSubCueNumbers`, `SubCues_Test::theTenthIsNotTheFirst`. [Sub-cues](docs/features/show-tree.md#sub-cues).
- **0.7: a cue can be changed in Operate, every way the same, after one question** (his yes 2026-12-29 to the review of 0.7): dragging, the menu and typed `move` worked, **⌘↑ ⌘↓** and an effect's typed fade refused, and **Crew Calls** was read only in its window but not typed. Now the first change by hand asks *In Operate: change the show's cues?*, yes holds until you leave Operate, and no changes nothing. Deletes and what GO plays still ask each time; Rehearsal doesn't ask; boards, AI Assist and the web never wait on the question. `CommandPath_Test::editsInOperateAskOnce`, `::oneYesIsForAllOfOperate`, `CommandPrompt_Test::editsInOperateAskOnceEveryWay`, `CrewCallsWindow_Test::operateAsksFirst`.
- **0.7: in Design a letter typed in the Show Tree always starts a command**, even when a hit in reach has it as its key (his yes 2026-12-29): `copy 1.0.2` used to fire the hit on C and leave `opy 1.0.2`. F keys and boards still fire there, and nothing changes in Operate. `CommandPrompt_Test::aLetterStartsACommandNotAHit`.
- **0.7: an effect of the library can be typed before the show has used it** (from the review of 0.7): `Towers effect Strobe` was refused until the show had one, and `palette effect "Strobe"` made one that played nothing. Now both make it, Tab lists the library's effects, and an effect palette with any other name says it plays nothing yet. `ShowTreeCues_Test::anEffectOfTheLibrary`.
- **0.7: typed lines that said ✓ and did something else** (from the review of 0.7): `delete 1.0.1.S4` offered to delete S1; `delete` on a grey, carried-in layer or on a target's move deleted the whole cue; `release Towers 1.0.5` dropped the number; `release` didn't say which way it went; and with several cues selected `release`, `untrack` and `function` did one of them, `name`, `link`, `record` and others too. Now a number is never put right, a word left over is refused, those three do every cue selected, and the one-cue words say so. `ShowTreeCues_Test::aNumberIsNeverPutRight`, `::aRowThatIsNotTheCues`, `::releaseSaysWhichWay`, `::nothingDroppedFromTheLine`, `::layerWordsActOnEveryCueSelected`, `::oneCueWordsRefuseSeveral`, `CommandPrompt_Test::deleteOnAGreyLayer`.
- **0.7: typing asks where the menu asks**: `detach list`, `starthere`, and `renumber song` and `level` while OSC or MSC is on (`anyway` skips it). **A cue's name works wherever its number does**: `skip Verse`, `delete Verse`, `wb Verse`. `ShowTreeCues_Test::renumberAsksWhileListening`, `::bringAndStartHereTyped`, `::aCueByItsNameInEveryCommand`.
- **0.7: words from other desks and from a shell on the command line** (the owner's pick 2026-12-29): `Towers at 50`, `full`, `out`, `+10` (stored as a plain level) and `fade 3/5` run; `time`, `label`, `rm`, `cp`, `mv`, `goto` and `dir` put our line in for you to run. `CommandPath_Test::levelsAsOnOtherDesks`, `::levelsUpOverARange`, `::wordsOfOtherSystems`.
- **0.7: paste several lines into the Show Tree's command line**: Enter runs them in order, one Undo takes them back, and they stop at one that doesn't work or asks. `CommandPrompt_Test::severalLinesPasted`, `::aPastedLineThatFails`, `::aPastedLineThatAsks`.
- **0.7: in Operate, a delete and a change to what GO plays ask first** (the owner's pick 2026-12-29, "Bugs and all five", from the command line's review), typed or with ⌫ and the menus: `delete`, `main`, `production current` and `none`, and a palette's delete. y does it, n leaves it, `anyway` skips the question. In Design nothing asks; Undo has it. `CommandPath_Test::operateAsksFirst`, `CommandPrompt_Test::aDeleteInOperateAsks`.
- **0.7: a typed command for one cue goes after its number or its name**: `cue 1.0.2 fade 3`, `cue Verse Towers colour Blue`, as it did for several cues. **A cue's name now changes only with `rename` or quotes**: `cue 1.0.2 Hero` used to rename the cue there, and now puts `cue 1.0.2 rename Hero` in the line for you to run. `CommandPath_Test::aCommandForOneCue`, `::aCueKeepsItsName`, `::aCueByItsName`.
- **0.7: the command line says when it made something new** (*New cue 1.0.22*, a list, a production), and asks first when a new song, list or production has nearly the name of one you have: `song Thriler`. In quotes it is taken as typed. `CommandPath_Test::whatIsNewIsSaid`, `::aSlipOfANameAsks`.
- **0.7: `undo 3` takes back three changes** (`redo 3` too); the number was ignored, and so was any other word after `undo`. `CommandPath_Test::undoSeveral`.
- **0.7: lights picked on the plot or in the Rig Overview are in the command line's prompt** (the owner's asks 2026-12-29: "had the rig view up .. would it be reasonable to show selected things"): `1.2.1 · USTs>`. A line that starts with a look (`colour Blue`, `full`, `effect`), and `release`, goes on them in that cue as one layer; any other line is the cue's. `delete` asks which of the two. **Esc** or `deselect` lets go of them. `CommandLights_Test`, `PickedLights_Test`.
- **0.7: lights that are all of a group's go on a cue as that group**, picked on the plot or typed one by one (`LM70 1, … LM70 6 colour Blue` made six layers): what changes in the group later follows. The line says so, and one click has just the lights instead. Of two groups with the same lights it asks which. `CommandLights_Test::namedOneByOne`, `::twoGroupsOfTheSameLights`.
- **0.7: right-click ▸ Use in Cue says when lights go in as their group** (the owner's ask 2026-12-29: "we just need to be honest with what happens when the conversion from 8USTs -> USTs group happens"), in the command line's words: *New layer in Cue 12: USTs. These 6 lights are that group, so changes to it will follow.* **Use Just the 6 Lights** beside it has those lights instead, in the same one Undo. The reason is said once in a session and which of two equal groups is asked once, between the menu and the command line; the menu used to pick one of the two without a word. `PickedLights_Test::useInCueSaysIt`, `::whichGroupIsAskedOnceBetweenThem`, `::useInTheOpenCue`. [One selection](docs/features/build.md#one-selection).
- **0.7: picked lights are no longer taken for a group that has only some of their cells.** In the owner's show the truss bars have a group for their RGB cells and one for the white ones: picking the bars called them *TrussC-RGB*, and a colour from Use in Cue or the command line missed their white cells. They are now the bars themselves, all of them; a layer on such a group isn't taken for a layer on the bars either. `CommandLights_Test::aGroupOfSomeOfTheirCellsIsNotThem`.
- **0.7: the Show Tree's command line opens to a terminal** (the owner's asks 2026-12-29: "open the prompt window up to make it more terminal like vs a single line", "a feature that's selectable", "an arrow .. and then resize it once it's popped up"): **▴** at the end of the line opens it under the Library and the tree, ten lines high, with what was typed and answered over the same line, a scroll bar, and the whole path in its title, each part to click. **▾** folds it. **⋯** puts it under the page or in a window of its own instead; the top edge drags; place, height and open or folded are kept on this computer. A click on an earlier line has it in the line again and never runs it, and Esc puts back what the line had. What went wrong is red with a **✕**, and AI Assist's answers are kept there too. **Settings ▸ Editing ▸ Command Line** has how many lines it opens to and its colours: the theme's, **Green on black** or **Amber on black**; Red Shift stays red. The single line is as it was. `CommandTerminal_Test`. [The line as a terminal](docs/features/show-tree.md#the-line-as-a-terminal).
- **0.7: the command line's prompt is the last part of the path** (the owner's ask 2026-12-29: "perhaps .. just the last part? I think either makes sense based on users pref"): `1.0.2>` or `Towers>`, where it was `/Fall/Set 1/Thriller/1.0.2>`. Pointing at it says all of it. **Settings ▸ Editing ▸ Command Line ▸ Prompt shows** has the whole path back. `CommandTerminal_Test::thePromptSaysTheLastPartOrAll`.
- **0.7: earlier commands are kept when the app quits**: **⌥↑**, ⌃R and vi's `k` find the last 300 of them the next time, the Show Tree's and Build's each their own. `CommandTerminal_Test::earlierLinesAreKept`.
- **0.7: `clear` on the command line** (the owner's ask 2026-12-29: "clear in the cli should clear visible like it does in shell"), in the Show Tree and in Build: it takes away the answer and the help, and nothing else. The show, the earlier commands and a question waiting for its answer stay. `cls` does the same, and so does **⌃L** with the Emacs keys, keeping what is typed. `TypeOrClick_Test::clearEmptiesWhatTheLineShows`.
- **0.7: a place typed on the Show Tree's command line is in the middle of the tree** (the owner's ask 2026-12-29: "when cd to a target it should be middle of view in tree if possible"): `cd`, `cue 1.0.25`, `song`, `open` and any line that ends on another row scroll the tree to have it there; it was at the very edge. A row that is about in the middle already stays where it is, and clicks and arrow keys move the tree no more than they did. `CommandPrompt_Test::whatIsGoneToIsInTheMiddle`.
- **0.7: the Show Tree and its command line share one keyboard** (the owner's asks 2026-12-29: "if I select a cue .. and press down arrow .. it won't move the hilighted selector", "typing after selection in the tree moves the cursor based on letters ... but types in cli if I happen to be there", "we probably need a way to know what has authority or a way to share it"): **↑ ↓** move the tree's selection from the command line too, with a command half typed as well, and a letter or number typed in the tree or the Library goes in the line. Jumping to a row by its first letters is gone: `cd` and the start of a name, then **Tab**, or **⌘F**. Whichever part has **Return** and **⌫** is outlined. In Operate letters stay out of the line, so a hit's key always fires. In Build's line **↑ ↓** move Build's list. Earlier commands are on **⌥↑ ⌥↓**, ⌃P ⌃N, ⌃R and vi's `k` `j`, and with the keyboard in the line on **⇧↑ ⇧↓** too (the owner's ask 2026-12-30: "can we use shift up for history as well?"); in the tree **⇧** still selects several. **←** in the empty line folds the cue you are on and stops there, so its look stays in the rig views; it went on up to the song ("it moved out of the cue .. that's weird", 2026-12-30). `TypeOrClick_Test::theTreeAndTheLineShareTheKeyboard`. [One keyboard](docs/features/show-tree.md#one-keyboard-for-the-tree-and-the-line).
- **0.7: Emacs and vi keys at the same time** (the owner's ask 2026-12-29: "we should be able to use vi and emacs at same time"): **Settings ▸ Editing ▸ Command Line** has a tick for each, in place of one or the other. Who had picked vi has both. `SettingsWindow_Test::theCommandLinesKeys`.
- **0.7: nothing under the command line, and its answers in a row of their own** (the owner's report 2026-12-29: "all the stuff below the cue is superfluous", "no one is gonna read all that"): the five lines of words are gone, and what a command did is over the line, all the width of the window, where it was squeezed in at the end and wrapped. The **?** button, **?** typed first and **F1** open the help, with examples to click. `ShowTreeView_Test::commandHelpIsThereWhenAskedFor`.
- **0.7: the Library stays put while you drag from it** (the owner's yes 2026-12-30): **Recent**, **In this song** and **In this cue list** keep their order, and the view its place, until you pick another cue. They re-sorted at every drop and jumped under the mouse. `ShowTreeView_Test::theLibraryStaysPutWhileDragging`. [The Library](docs/features/show-tree.md#the-library).
- **0.7: levels read in percent everywhere** (the owner's yes 2026-12-30): in a level's editor, the palette dialog and list and the Virtual Console's Grand Master, as in the tree and typed; hover for the 0 to 255. A level opened and closed is not rounded. A gobo or shutter position keeps its DMX number: it is a slot, not a level. `LookEditor_Test::aLevelReadsInPercent`.
- **0.7: the Show Tree says "follow spot"** under Flags where it said "follow", which on Run and typed means the next cue playing by itself (the owner's yes 2026-12-30). `ShowTreeView_Test::followSpotFlagInTheTree`.
- **0.7: Move in Black is once on the Show Tree** (the owner's yes 2026-12-30): **MIB** in the header, with its lead time. The programmer strip's drop-down, which also marks lights by hand, stays in Build. `MainBar_Test::moveInBlackIsOneSettingInThreePlaces`.
- **0.7: the Library can be hidden** (the owner's ask 2026-12-29: "we might also wanna < on the library to hide/show it as it's not used unless mouse is in play"): **‹** at its top left, or **⇧⌘L**, folds it to a thin strip beside the Show Tree, and the tree and the page take the room; **›** brings it back as wide as it was. In Build, where it is under the lists, it folds down to a line. Each tab stays as you left it on this computer. **/**, a group clicked on a layer's page and the rest that go to the Library open it, and Esc folds it again. `LibraryBuild_Test::theLibraryFoldsToAStripAndBack`.
- **0.7: what is picked shows on the plot and in the Rig Overview** (the owner's asks 2026-12-29: "would it be reasonable to show selected things in the rig view ?", "rig and/or studio"): lights picked on the plot or in the Rig Overview have a white outline in both while you design, and their group's name once (*T-Spots · 8*). What is selected in the Show Tree, by a click or by typing, in a list or on a board has none (the owner, 2026-12-30: "I didn't select anything in the rig view?", "prob no outline .. just when selecting in the rig"), and a ⌘-click, a right-click or Esc in the view is about the outlined lights only. On the plot a blue count with picked lights behind it has a white ring and says how many (*3/4*); before, a group behind the counts showed nothing there. The light itself is left as it is lit, where the Rig Overview used to paint it green and name every one. Operate looks as it did. `SelectionSync_Test::aCountSaysHowManyArePicked`, `::thePlotMarksAPickInDesignOnly`, `::onlyAPickInAViewIsMarked`, `RigRoomLight_Test::aPickIsOutlinedAndNotTinted`. [One selection](docs/features/build.md#one-selection).
- **0.7: a lasso on the plot picks every light it touches** (the owner's question 2026-12-29: "what if somene uses lasso .. do all those get selected?"): the lights behind a blue count and on a locked layer too, which it left out without a word (it took 17 of a 221-light rig). It never moves them: a locked light stays where it hangs. A right-click on one of the picked lights is about all of them, **Esc** on the plot lets go of lights picked anywhere, and Focus Mode starts with everything the lasso picked. `SelectionSync_Test::aLassoPicksEveryLightInIt`, `::theMenuOnAPickedLightIsForAllOfThem`, `::escLetsGoOfEveryPick`. [Selecting on the plot](docs/features/lighting-studio.md#selecting-and-undo-on-the-plot).
- **0.7: an undo in the Show Tree keeps your place** (found walking build 8468, 2026-12-29): undoing a copied or new cue selects the cue you had before it, undoing a new layer selects its cue, and a cue deleted with ⌫ comes back selected. Nothing was selected after any of them, so the next line typed had no cue to act on. After STOP ALL it only moves the selection; nothing plays. `TypeOrClick_Test::anUndoGoesBackToTheCueBefore`. [Undo](docs/features/show-tree.md#undo).
- **0.7: ⌘Z in an empty command line undoes the show's last change** (found walking build 8458, 2026-12-29), in the Show Tree and in Build: it did nothing there, so a command just run could not be taken back without typing `undo` or leaving the line. A line half typed still undoes its typing first, holding the key down stops at the end of the typing, and the message says what went (*Undid: …*). **⇧⌘Z** redoes the same way. `CommandKeys_Test::undoInAnEmptyLineIsTheShows`, `TypeOrClick_Test::undoInTheEmptyLineIsTheShows`. [Editing the line](docs/features/show-tree.md#editing-the-line).
- **0.7: an edit no longer lists every cue it changed in the top bar** (the owner's ask 2026-12-30: "what's this top line about changed", "that can be in the terminal or response space"): *Changed: 1.0.2.1.S1 Second Ahhs, … +17 more* is now *Also changed 22 other cues*, over the command line or in its terminal, before the line you could have typed. It counts only cues you didn't edit yourself; one is named, the rest are on the mouseover. An edit that reaches none says nothing, and it is never put over a question. `TypeOrClick_Test::anEditSaysHowManyOthersItReached`. [The Show Tree](docs/features/show-tree.md#how-far-an-edit-went).
- **0.7: the words over the command line are never black on a dark theme**: after a theme was picked, *Or type: …* stayed black until a line was typed. `LayoutSanity_Test::theCommandLinesAnswerReads`.
- **0.7: less to read on the Show Tree's pages** (the owner's ask 2026-12-29: "all the stuff below the cue is superfluous", "no one is gonna read all that"): the paragraph under a layer's rows, the title that repeated the bar over it, what *Make Reusable…* is for and what the lights can't do are off the page, and so is the paragraph on the cue list, song, production and Hits pages. They are on the **ⓘ** at the top and on mouseovers. A carried-in layer says just where it comes from (*Tracked from 1.0.0 Pose*), which on a sub-cue it had left blank, and a child layer's page has no gap under *Contains*. Settings, notes and warnings stay. `LayoutSanity_Test::theShowTreePagesDontExplain`, `ShowTreeView_Test::theLayerPageSaysOnlyWhatTheBarDoesNot`. [Design](docs/design/CUE_PAGE_ROWS.md#less-to-read).
- **0.7: a cue's layers are one line beside the Show Tree, which has them** (the owner's question 2026-12-28: "why do we list layers .. it's literally in the show tree next to it?"): the cue page says *4 layers here, 4 tracked in ▸*, and a click opens the list, with every value and the order they play in. The Workbench docked in the Show Tree has the same line in place of its rows, so it stands where the page stood, at its width, with a header of two rows; **+ Scene** and **+ Effect** are on the line, and the tree picks the layer. Each stays open or closed as you leave it; at Student the page's starts open. In Build nothing changes. `ShowTreeView_Test::theCuePagesLayersAreOneLine`, `ShowTreeWorkbench_Test::theLayersAreOneLineBesideTheTree`. [Design](docs/design/CUE_PAGE_ROWS.md#the-layers-are-one-line).
- **0.7: what belongs together on the cue page is together** (the owner's ask 2026-12-28: "things that should be together together.. like cue and cueing"): **Cue**, then **Cueing**, which now has the cue's **Calls…**, then **Fades** and **Links**; under a thin line, what the cue plays: **Blocking**, **Layers**, **Cue looks**. `ShowTreeView_Test::theCuePageKeepsLikeWithLike`.
- **0.7: notes are along the bottom of every tab** (the owner's ask 2026-12-28: "we can keep notes in the bottom across all tabs"), of the cue page and the Workbench: the cue's own note and **Needs work**, then the notes left on it. The Notes tab is gone; its venue focus and **Focus This Cue…** are in **Focus ▾** over the page, where they already were, and the page of a venue focus cue says it is one. `ShowTreeView_Test::notesAreAlongTheBottomOfEveryTab`.
- **0.7: with several cues selected, a typed word acts on all of them**, as the right-click menu does (it took only the last one): `skip`, `block`, `fade 3`, `hold 4`, `curve`, `copy`, `delete`, `dup` and the rest. A word that can only mean one cue says so. `ShowTreeCues_Test::bareWordsActOnEveryCueSelected`.
- **0.7: Duplicate on a layer duplicates its cue**, by the menu, ⌘D or `dup`, and all three offer **+ Cue** in a tracking list. The menu's *Duplicate* on a layer did nothing (a cue has one layer on a group) while saying it had pasted one. `ShowTreeView_Test::duplicateOnALayerIsItsCue`.
- **0.7: the cue's Edit page is in rows** (the owner's ask 2026-12-27: "can we organize things in horizontal rows more", "blocking can be it's own area", "fade can be it's own .. with in out curve", "cuing can be it's own"): **Cue**, **Fades** (In, Out, Curve), **Cueing** (Next cue plays on, Then), **Blocking** and **Links** are a row each, their fields side by side, in one order at every level, with **Layers** right under them. A narrow window wraps a row, a field and its name together; nothing is cut and nothing scrolls sideways. `ShowTreeView_Test::theCuePageFitsWholeAtEverySizeAndLevel`, `FieldRow_Test`. [Design](docs/design/CUE_PAGE_ROWS.md).
- **0.7: a layer's page shows only what its lights can do** (his question 2026-12-27: "if I have a par can .. it's aim is fixed .. that might be useful .. but it's not editable .. it also probably doesn't have a gobo"): what none of the lights has is on the page's **ⓘ** (*These lights have no gobo, zoom, focus, frost or iris.*), not empty rows. Pars and profiles say where they point, with **Show on the Plot**. A row only some of the lights answer says whose it is, *Spots only*, not *applies to 8 of 12*, and an effect that moves lights says the ones that can't *hold still and keep the colour and level*. A value set here or tracked in keeps its row, so it can be cleared. Under a stored position one line says where the beams land, and there is no plan when there is nothing to draw on it. Several layers selected together read the same way. What plays is the same. `ShowTreeView_Test::whatNoLightHasFoldsAndWhatIsSetStays`, `::fixedLightsSayWhereTheyPoint`, `LayerReach_Test`. [Design](docs/design/LAYER_PAGE_ROWS.md).
- **0.7: no Shutter row and no new Strobe palettes** (his rule 2026-12-27: "it was interpreted by intent .. vs discrtely set"): a shutter opens by itself on a lit light, and strobing is the **Strobe** effect, on any light. What a show already sets keeps its row and plays as it did; a **Shutter** palette can still be dropped on a layer to close one. `ShowTreeView_Test::noStrobePaletteToMake`, `ShowTree_Test::paletteCommands`.
- **0.7: what is Advanced is in teal** (his asks 2026-12-27: "we should note what is advanced in the view somehow", "can we have a mouseover?", "can we use color to denote ?"): the names of the settings only the Advanced level shows unfolded, and **More Cue Settings** that holds them; the mouseover says what each is for and where the level is changed. In Settings, the names of the three boxes only Advanced opens (**Engine**, **Effect Scripts**, **Scripts**). `ShowTreeView_Test::theCuePageSaysWhatIsAdvanced`, `SettingsWindow_Test::whatIsAdvancedSaysSo`.
- **0.7: every setting in one window, under whose it is** (the owner's asks 2026-12-27: "general is really crowded now", "needs to be intuitive and not something we chase", "one window handles it better"). **Settings…** has a tree on the left with three tops: **qlcconsole** (how you like it, in every show), **This Computer**, with its name, and **This Show**, with its file's name. A top is a page of its own, its other pages are under it, A to Z, and a page's parts under the page (the owner's asks 2026-12-28: "we should have subs tree entries for subsets", "aren't selectable .. so it's more tree like"); **⊞** and **⊟** unfold and fold it all. File ▸ **Show Settings…** opens the same window at the show's pages, in Operate too, to read. General, Advanced and the Show Settings window's own boxes are gone; Tips are under Appearance. A search finds a setting on any page by its name, its choices or what it does. What is off its default has a small **↺** (point at it for the default, click to go back), its page counts it, and **Changed Only** gathers them all. Changes apply as you make them. Hazards and crew stations keep their window, **Hazards & Crew**, because they are taken together. The Locate flash's colour, brightness and number of flashes can be set again (Editing). Help: [Settings](docs/features/settings.md). `SettingsWindow_Test`.
- **0.7: Settings ▸ Network draws what goes where** (the owner's asks 2026-12-27: "might be a good thing to show actual routing and such graphically", and 2026-12-28: "just the networks .. not the devices in connections"): a card for each network this computer is on, whose it is, and whether DMX is sent, held or has no way out there, in words as well as colour, as it is now. A click on a row goes to the setting that decides it. On a network that isn't the show's, **Allow DMX on …** adds it, after asking. `SettingsWindow_Test::thePictureSaysWhereEverythingGoes`, `::thePictureSaysWhatIsHeldAndAllowsIt`, `::thePictureSaysWhatHasNoWayOut`.
- **0.7: Settings ▸ Web Pages, under This Show** (the owner's asks 2026-12-29: "seems like connections is not a great place to look", "what happens if it moves between shows and was in computer .. would a user be upset?"): whether this show starts web pages, who can open them, logins and the port, all in one place and saved with the show, as they always were. They were in Connections. **Phones join** is there too, from Show Settings ▸ Crew: it picks the one network every QR code opens on. The Wi-Fi's name and password stay with the computer (Settings ▸ Network ▸ Phones' Wi-Fi). It can be changed in Operate, for a phone that can't reach its page. The first time a show turns its web pages on on a computer, the footer says so and who can reach them, with **Turn Off**; a show saved there with them on says nothing. `SettingsWindow_Test::theWebPagesAreTheShows`, `::aShowThatBringsWebPagesSaysSoOnce`, `::phonesJoinOneNetwork`.
- **0.7: Send DMX, on or off for each connection of a computer** (the owner's pick 2026-12-28, to "should we just enable output per computer interface and then set the network in the showfile?"): **Settings ▸ Network ▸ Send DMX on** has a tick for the Ethernet, the Wi-Fi and the rest, all on at first. One that is off never carries DMX, whatever show is open, and nothing lifts that but its own tick; the footer and Connections say so. The show keeps its list of networks, as before. *Only send on the show's network* is gone, so a computer that had it off now follows the show's list too: add its network to the show, or **Send Anyway…** until the app quits. `InputOutputMap_Test::aConnectionThatIsOffSendsNothing`, `SettingsWindow_Test::eachConnectionSendsOrDoesNot`.
- **0.7: the double-GO guard is saved in the show** (the owner's ask 2026-12-28: "should be per instance .. or arguably show file?"): **Settings ▸ This Show ▸ Double-GO guard**, so GO feels the same on every computer. A show saved before this uses the one this computer had until it is changed. QLC+ 4 ignores it. `GoGuard_Test::theShowKeepsItsOwn`.
- **0.7: a phone sheet has a code that joins the Wi-Fi** (the owner's ask 2026-12-27: "SSID and Password so you can print a single page with both the wifi qr .. and then the service qr"): give the Wi-Fi's name and password once in Settings ▸ Network and every crew and spotter sheet has code 1, the Wi-Fi, and code 2, their page. The password stays on this computer, never in the show file and never printed in words. A warning shows when the lights are on that Wi-Fi too. `SettingsWindow_Test::theWifiIsKeptOnThisComputer`, `::theSheetsCarryTheWifisCode`.
- **0.7: View ▸ Workspace has Custom…, ticked once you change the tabs** (the owner's report 2026-12-27: "when we set tabs .. everything was still checked .. should be Custom... that opens this window and is selected to show that you've altered"). **Custom…** takes the place of *Tabs & Features…*, opens the same window, and is the ticked one once you change the show's tabs or features. Picking **qlcconsole** or **Everything** now gives that view as it comes, where it did nothing over tabs of your own; **Back to Custom** in the line at the top brings yours back, and Custom… opens on them, until the show is closed. Jumping to a tab your set leaves out no longer changes the view under it, so Restore Defaults goes back to the view you started from. A bug report says *(Custom)* too. `AppViews_Test::customIsTickedOnceTheWorkspaceIsChanged`, `::pickingAViewPutsCustomAwayAndBack`.
- **0.7: a fade curve is drawn beside its name** (his ask 2026-12-27: "can we show it as well as say it"): Straight, Smooth, Ease in and Ease out show their shape on the cue page, in a look's **Fade In / Out ▸ Fade Curve** and in the Look Editor. `ItemIcons_Test::aFadeCurveShowsItsShape`.
- **0.7: no drop box on the cue page; what you drag to lights up** (his asks 2026-12-27: "I don't think we need the target space anymore", "would be good to hilight the target when we get to it"): drop groups, fixtures, palettes and functions anywhere on the page or on a layer's row; the page, the row and the cue or layer in the tree light up as you reach them. A cue with no layers says so in one line. `ShowTreeView_Test::aDragLightsUpWhatItLandsOn`, `::dropsOnTheCuePage`.
- **0.7: the buttons over the cue and layer pages start at the left** when a narrow window puts them on a line of their own (his note 2026-12-27: "why are the buttons at the top right justified"). `ShowTreeView_Test::theBarsButtonsStartAtTheLeftOnALineOfTheirOwn`.
- **0.7: Power Estimate off really stops it**: switched off in Tabs & Features, its sums stop too (it was hidden and still counting). `ProgrammingManager_Test::powerEstimateOffStopsEstimating`.
- **0.7: the Linux download runs on RHEL, Rocky and Alma 9** (the owner's question 2026-12-27: "how do we handle RHEL variants?"): the AppImage needed a newer system library than they have, so 0.6.1 does not start there. It is now built on a RHEL 9 base and brings two libraries their desktops can lack; one file covers them, Fedora and Ubuntu 22.04 and later. CI opens it in a window on Rocky 9 and 10, Fedora, and Ubuntu 22.04 and 24.04. MP3 files need the system's libsndfile 1.1 or later, which RHEL 9 and Ubuntu 22.04 don't have.
- **0.7: Lightning Spread's burst takes less of the computer**: on 6,144 pixels its script takes 4.0 ms a tick where it took 7.0, and it looks exactly the same. What a light shows between its strikes is kept, not worked out again every tick.
- **0.7: the Fixture Editor has its own icon** (asked 2026-12-27: "opens as a sep app which is fine .. but same logo which is not"): the console's moving head as a drawing on blue paper, with a pencil, in the Mac's Dock and app switcher, where it wore qlcconsole's, and in place of the old ruler and scissors on Windows and Linux.
- **0.7: the Window menu lists every open window** (asked 2026-12-27: "when we open a sub window .. that should be listed under windows"): Control Surfaces, the DMX Monitor, the help and the rest, under Rig Overview, the one in front ticked; choosing one brings it forward, also when it is minimized. Each definition open in the Fixture Editor is there too, though it is a program of its own. [Window menu](docs/features/other-improvements.md#window-menu). `AppViews_Test::theWindowMenuListsEveryOpenWindow`, `::theWindowMenuListsTheFixtureEditorsDefinitions`.
- **Tab strips are centred everywhere** (the owner's ask, 2026-12-23: "those tabs should be centered .. consistent so they're not mistaken as buttons"): the effect designer's categories and Shape | Timing, the Show Tree's cue page, Control Surfaces, and every window with tabs, on a Mac, Windows and Linux alike. A strip with more tabs than fit takes the whole width and scrolls. `EffectDesigner_Test::tabStripsAreCentred`.
- **0.7: BLIND is said only while Blind is on** (the owner's report 2026-12-25: "says editing in blind .. but not in blind mode?"). The Show Tree's badge read EDITING · BLIND any time the console was in Operate. With Blind off it now says **NOT ON STAGE**, **SCREENS ONLY** or, for the live cue, **SHOWS ON NEXT GO**, in grey; the Workbench's line and band do the same, and its *Back to Blind* is **Take Off Stage**. The value picker's **Everywhere** says *changes the stage now* when the live cue plays that palette: it always did, without saying so. `ShowTreeView_Test::blindIsSaidOnlyWhileBlindIsOn`, `::whatAnEditInOperateReaches`.
- **0.7: on a board's drawing, keys that do something stand out from free ones** (the owner's note 2026-12-25: "buttons you can't read it doesn't look like they're used"): in Control Surfaces a used key is a solid, bright-edged cap with its job in white, a free one is hollow with a thin outline. The board's own keys are no longer dashed grey, and a board that isn't plugged in is drawn as bright as one that is.
- **0.7: a name in the Control Map is never cut beside a long board list** (found 2026-12-25 by the train's tests): with little room, *Its light* wraps its words more and *Fires* keeps its names whole. `ControlMapUi_Test::theFiresColumnNeverCutsAName`.
- **0.7: DualSense, PS4 and Xbox controllers are in Control Surfaces before you connect one** (the owner's note 2026-12-25: "doesn't show the controller unless connected?"): each is drawn with what every button does (*GO or hit H1* on ✕), with **How to Connect…** beside it. A connected pad has the same drawing, and it follows the jobs you tick for it.
- **0.7: each game controller is drawn as the real one** (the owner's note 2026-12-25: "the xbox and ps4 controllers have different layouts"): the Xbox, DualShock 4 and DualSense pictures have their own shape, with every stick, button and touchpad where it is on the pad, in Control Surfaces, Test This Controller and Quick focus. The line from a label no longer crosses another control, or another line in a narrow panel, and a PlayStation pad's hits say *R2 held*, not *RT held*.

### Added
- **0.7: Ring, a new effect, with Stomp and Heartbeat** (the owner's ask 2026-12-31: "followspot with RING would be amazing", "I can see heartbeat be amazing"): a ring of light runs out across the lights from a person, or in to them, over whatever is lit, and leaves it as it was. **Stomp** is one hard ring, **Heartbeat** a soft pair again and again. It starts from the layer's target, so with a follow spot on the same target it comes from wherever that person has walked to; a ring on its way keeps the place it set out from. On the 96 step bars it costs no more than Fire Spread does. `SpreadEffects_Test::ring*`, `::theTargetIsWhereTheFollowSpotHasIt`.
- **0.7: a ring over a bar of pixels lights only the pixels it is on.** On a bar with one dimmer for all its pixels, a Ring with a colour of its own brought that dimmer up and every other pixel lit in the cue's colour. Each pixel now gives the light it did in the cue, unless the ring is on it: on stage, in the Blind view and through Fade and stop. Ring's moving preview in the list of effects, which was blank, shows its ring going out. `SpreadEffects_Test::ringOnABarWithOneDimmer`, `EffectInstance_Test::aRingOnCellsWithOneDimmerKeepsTheLightOfTheRest`, `BlindEffects_Test::aRingOnABarWithOneDimmerBlind`, `EffectFit_Test::ringPreviewsItsRingGoingOut`.
- **0.7: the layer page says what goes with a follow spot** (the same ask: "any effect tied to a target in a layer .. and followspot can be tied to the target as well"): **Starts from** names the targets a follow spot in the cue is on and says *moves with the follow spot (Spots)*; the follow spot's page lists the effects on its target under **Goes with it**. True of Fire, Spell and Lightning Spread and Catch's person too. `ShowTreeView_Test::aRingStartsWhereTheFollowSpotIs`.
- **0.7: an effect script can go part way over what is under it** (`mix`), and measure from a start that walks (`effect.startPoint`), see [Effect Script API](docs/dev/EFFECTSCRIPT_API.md). `EffectInstance_Test::anAnswerWithMix*`.
- **0.7: `try` on the Show Tree's command line shows a change without recording it** (the owner's ask 2026-12-29: "can we create a try command that would let you change of view without recording it?"): `try Towers colour Blue` plays the selected cue with it, on stage or on the screens only, and the cue, the file and Undo stay as they were. Another `try` adds to it. A strip says what you are trying, with **Keep** and **Let Go**; `keep` records it, and Esc, `try off`, Undo, another cue, a GO or STOP ALL lets it go. `CommandTry_Test`, `TryBar_Test`. [Try a change](docs/features/show-tree.md#try-a-change).
- **0.7: `copy … after` and `copy … before` put cues where you say, and ask before another cue's number changes** (the owner's asks 2026-12-29: "this should have worked and didn't", "it should renumber them when it places them .. handled gracefully", "are you or should we prompt", "if they don't renumber .. insert a decimal to make it fit?"): `copy 1.2.1-1.2.2 after 1.3.1` copies one cue, a list, a run or what is selected to right there, and `dup`, `paste` and `move` end the same way. With room there nothing is asked. With none, the line names both results: `y` makes room (only the cues that have to, only in that part of the song, with everything that points at them), `n` takes point numbers (1.3.1.5) and changes no other cue, Esc does nothing at all. `anyway` and `points` at the end answer it beforehand, and Tab says what each gives. ⌘V and ⌘D ask the same in a window. `CopyCues_Test`, `CommandPrompt_Test::aPasteAsksWhenOthersMustMove`. [Putting cues in between](docs/features/show-tree.md#putting-cues-in-between).
- **0.7: a dash between two cue numbers is `thru`** (the same ask), wherever cues are named: `fade 3 1.0.5-1.0.8`, `skip 1.2.1-1.2.4`, the *Copy … to Cues* field. A name with a dash in it stays a name. `CopyCues_Test::aDashIsThru`, `::aDashInANameStays`.
- **0.7: several cues copy to a number no cue has** (`copy 1.2.1 thru 1.2.2 to 1.4.1` makes 1.4.1 and 1.4.2), cues go by their names in a list or a run (`copy Verse thru Chorus after 1.3.1`), and a copy that can't be done says what to type instead. `CopyCues_Test::everyWayOfNamingThem`, `::whatCannotBeSaysWhatToType`.
- **0.7: `.` in the Show Tree's command line opens what you are on** (the owner's asks 2026-12-29: "is there a way to open the list of layers from cli ?", "perhaps . open or a .", "at a production . would open what's below it"): a production shows its cue lists, a list its songs, a song its cues, and a cue its layers, in the tree and on its page. `open` is the same word written out, `. 1.0.2` or `open Thriller` goes there and opens it, and `close` shuts it again. On its own it opens a row and nothing on stage changes; going to another cue selects it, so in Design the preview follows, and after STOP ALL the stage stays off. `CommandPath_Test::openAndClose`, `CommandPrompt_Test::openShowsWhatIsBelow`, `::openShowsACuesLayers`, `::openAfterStopAllPlaysNothing`. [Where the line is](docs/features/show-tree.md#where-the-line-is).
- **0.7: a cue goes by its name in `cd`, `ls`, `.` and `open`** (found trying them on a Mac, 2026-12-29: the help said so, and only its number worked): `cd Verse` is this song's Verse, else this cue list's, else any. A song or a list of that name comes first, two cues of a name are both listed to choose from, a slip is put right (*Did you mean cd Verse?*), and **Tab** after `cd Ver` finds it. `CommandPath_Test::cdGoesToACue`, `::aNameThatIsntThere`, `::tabListsPlaces`. [Where the line is](docs/features/show-tree.md#where-the-line-is).
- **0.7: the command line's prompt says where you are, as a shell's does** (the owner's asks 2026-12-28: "when editing can you set context of a production, set and song", "like a directory on the prompt .. kinda like a unix shell", "if I click into a cue . that sets the path right"): `/Fall/Set 1/Thriller/1.0.2>`. It is what is selected in the tree, down to the cue, its layer (`…/1.0.2/Towers`), a hit (`1.0.2.H1`) or several cues (`1.0.2 thru 1.0.4`): click a row and the prompt follows, type `cd Thriller`, `cd 1.0.2`, `cd ..`, `cd /` or `cd -` and the tree does. `ls` lists what is there with links to click, `pwd` says the whole path, and Tab lists the places after `cd `. "Or type: …" after a mouse action has cue numbers that read the same wherever the prompt is. In a song a cue's short number is that song's: `cue 2.3` is 1.2.3, `delete 3` its only 3; a number it doesn't have, or has twice, is refused and never taken from another song, and new cues go there. `song Thriller` now goes to that song when there is one, instead of making a second. `CommandPath_Test`, `CommandPrompt_Test`.
- **0.7: `copy to` copies where you are, and a copy goes to a name** (the owner's ask 2026-12-28: "so in context .. it's just copy to right ? if out of context can still say copy 1.2.3 to bar right ?"): `copy to 1.0.5` copies what the prompt ends in, in a song too (`copy to Finale` makes that song's copy, where it copied the whole cue list), and `copy 1.2.3 to bar` works from anywhere, without the word `cue`. *bar* can be a song or a cue list (a new cue at its end), a cue (it asks before it replaces anything) or a path (`../Finale`). A name two things have is never guessed: the line says what to type for each. One that nothing has asks whether to make a new cue of that name. Tab lists the songs and cue lists after `to`. `CommandPath_Test::copyFromWhereItIs`, `::aCopyWithANewNameAsks`, `::tabWhereACopyGoes`, `CommandPrompt_Test::aCopyFromTheRowClicked`. [Copying](docs/features/show-tree.md#record-and-duplicate).
- **0.7: edit the command line as in a terminal** (the owner's ask 2026-12-28: "ctrl u should clear that line", "we should allow both emacs (ctrl-a, ctrl-e .. and vi cli editing"), in the Show Tree and in Build. **⌃U** clears the line and **⌃Y** puts it back; **⌃A ⌃E ⌃B ⌃F ⌃W ⌃K ⌃H ⌃D ⌃T ⌃P ⌃N** do what they do in a shell, and **⌃R** finds an earlier command with what you typed in it. On from the start on a Mac. **vi** is a choice in **Settings ▸ Editing ▸ Command Line**: Esc makes letters commands, a block and *vi: normal* beside the line say so. Windows and Linux start with their own keys (Ctrl+A is Select All there). Going **↑** with a line half typed no longer loses it: **↓** has it back. `CommandKeys_Test`, `TypeOrClick_Test::aShellsKeysInBothLines`, `::viAndWhatEscIsForOnTheScreen`, `SettingsWindow_Test::theCommandLinesKeys`. [Editing the line](docs/features/show-tree.md#editing-the-line).
- **0.7: copy one thing onto another in the Show Tree's command line** (his ask 2026-12-27: "copy cue to cue should work .. if it's an overwrite it's a gut check", "copy prod to prod .. copy layer from cue to another cue"): `copy cue 1.0.2 to 1.0.5 thru 1.0.8`, `copy layer Towers to 1.0.5`, `copy Towers colour to 1.0.5`, `copy Towers to Steps`, `copy list "Act 1" to "Act 2"`, `copy production "Fall" to "Spring"`. When something is already there the line says what would go and waits for `y` or `n` (Esc is no); a line ending in `anyway` doesn't ask. Something not there yet is made. By mouse: **Copy Colour to Cues…** on a look's right-click menu, with the same question. New word `replace`: `replace Blue with Navy 1.0.1 thru 1.0.9` (or `list`) puts another palette wherever one is used. Also a song (`copy song "Opener" to "Finale"`, or `to list "Act 2"`), a hit (`copy 1.1.2.H1 to 1.1.4`) and only the fades and hold (`copy times 1.0.2 to 1.0.5`); `move layer Towers to 1.0.5`; and `swap 1.0.2 1.0.5` or `swap Towers Steps [list]`, where two cues or two groups trade places and nothing is lost. Each is one Undo step, and Tab offers them. Help: show-tree.md "Record and duplicate". `ShowTreeCopy_Test`, `ShowTreeView_Test::aCopyOverSomethingAsksInTheLine`, `::copyLookToCuesFromTheMenu`.
- **0.7: one line changes a run of cues** (the owner's asks 2026-12-27: "cli will distinctly be easier", "we want to be as comprehensive in this fix as we can"): `cue 1.0.5 thru 1.0.8 Towers dimmer 50` sets that look in each of them, in one undo step, and only where a cue wouldn't track it anyway. `cue 1.0.5 thru 1.0.8` alone selects them, and `fade 3`, `block`, `skip`, `delete` and the other words then act on all of them. `ShowTreeCues_Test::aLookOnARunOfCues`, `::aRunOfCuesIsSelected`. [Several cues at once](docs/features/show-tree.md#several-cues-at-once).
- **0.7: the rest of the cue page and the layer menu, typed** (the owner's ask 2026-12-27: "we want to be as comprehensive in this fix as we can"), on the cues selected or the ones named: `blocking Apron number`, `fast`, `mix`, `venuefocus`, `anchor`, `call House go "House half"`; `bring Towers`, `starthere Towers`, `split`, `merge`, `cut`, `tidy`, `replay`; for hits `override` and `subgo off`. `ShowTreeCues_Test::pageSettingsTyped`.
- **0.7: the list's, the song's and the production's settings, typed too** (the same ask): `track list` or `block list`, `timecode follow`, `note list "Keep it dark"`, `note song "Cold open"`, `production rename "Spring Gala"`, `numbering hundreds`, `renumber level from 10 step 5`, `renumber hits`, and `hit folder "Stings"` (new, `rename`, `delete`). `ShowTreeCues_Test::listAndProductionSettingsTyped`, `::levelsAndHitsRenumberedTyped`, `::hitFoldersTyped`.
- **0.7: an effect's settings, typed**: `Steps effect speed 2` changes it for this cue, `palette Sinelon speed 2 runs once` in every cue that plays it. Tab lists the settings the effect has. `ShowTreeView_Test::anEffectsSettingsTyped`.
- **0.7: one page for several cues** selected together: their fades and curve, GO or Auto-follow, Mode, Skip, and one look on a group in all of them. A field they don't agree on reads *mixed*. Hits have one too. `TypeOrClick_Test::severalCuesShareOnePage`, `::oneLookOnAGroupInAllOfThem`. [Several cues at once](docs/features/show-tree.md#several-cues-at-once).
- **0.7: click, or press SELECT, into a half-typed command** (the owner's yes to the mock-up 2026-12-27: "that's almost the eos method where buttons are expressed on cli as you assemble the command"): type `skip `, click cues in the tree; ⇧-click is `thru`, ⌘-click adds one. Groups, palettes and the rest click in from the Library, a strip's **SEL** puts its layer, hit or group in, the X-Touch's jog steps the cue number. What can't go there next is faint and says what does. Design only; with nothing typed all of it works as before. `TypeOrClick_Test::aClickGoesIntoAHalfTypedLine`, `SurfaceSim_Test::selectAndTheJogGoIntoAHalfTypedCommand`. [Clicks into a half-typed command](docs/features/show-tree.md#clicks-into-a-half-typed-command).
- **0.7: the command line shows the line for what the mouse did** (UX-92, the owner's yes 2026-12-27): *Or type: skip 1.0.5 thru 1.0.7* after a menu action, a drag or a field on a page; a click puts it in the line. `ShowTreeCues_Test::whatTheMouseDidHasItsLine` runs each such line and checks that it makes the same show.
- **0.7: Update Cue, typed**: `update Towers dimmer 50` changes the value in the cue that set it, as the menu's **Update Cue 1.0.2** does, and says which cue that was. `ShowTreeCues_Test::updateChangesItWhereItWasSet`.
- **0.7: Blocking can be switched off for a show** (the owner's ask 2026-12-27: "probably should be a global on/off somewhence .. if someone doesnt' need it it doesn't need to appear"): it is a feature in **View ▸ Workspace ▸ Custom…**, off in a new show and on in one that already uses it. Off, it is nowhere to be seen; a cue that names a blocking still plays it. `AppViews_Test::aNewShowStartsWithoutBlocking`, `ShowTreeView_Test::blockingOffIsAwayButStillPlays`.
- **0.7: the stage manager's view, on a phone or an iPad** (the owner's ask 2026-12-28: "would be useful for the SM to have a visual set of calls and cues as they come up .. like a phone interface or ipad interface"): the cue on stage and what it called, the next one with everybody's **Standing by**, and what is coming, with the calling script or every cue beside them on an iPad. Hazard spotters are in it too. It follows the console and only looks: no GO on it. Its QR is in **Window ▸ Crew Calls… ▸ Stage Manager's View…** and on the printed phone sheets; the crew PIN lets it in. Help: [The stage manager's view](docs/features/show-control.md#the-stage-managers-view). `WebAccess_Test::theStageManagerSeesEveryCallAsItComesUp`, `PageScript_Test::theCallsPageShowsWhoStandsByAndWhatComes`, `DeskSetup_Test::theStageManagersQrIsWithTheCrews`.
- **0.7: every crew call in one window: Window ▸ Crew Calls…** (the owner's ask 2026-12-28: "we should have a window or menu item for calls if we're gonna manage them.. having that buried in the cue stack makes it really hard to find"): one table of the whole cue list, a row per call with its cue, station, standby and GO words, typed in place, Tab to the next. Pick one station and every cue has a row for its words. Calls a hand-pulled curtain makes show there too. Each edit is one undo step, the window follows the show, and in Operate it only shows. The cue page's **Calls…** opens it at that cue, in place of the old one-cue dialog. `CrewCallsWindow_Test`, `AppViews_Test::theWindowMenuOpensCrewCalls`.
- **0.7: right-click a light and its menu says what it is** (his ask 2026-12-28, on the rig view: "can we put the name/universe/dmx channels/tour vs house.. etc. anything else useful in the top of the right click menu"): over the menu, the name in large letters, then its model and mode, universe and channels, where that universe goes out, tour, house or rental, what it hangs on and how high, and its groups. Not patched, an address another fixture has and a universe that goes nowhere are in amber. Several lights are added up. It is the same on every tab a light has a menu. `ContextMenus_Test::aLightsMenuStartsWithWhatItIs`, `::severalLightsAreAddedUpOverTheirMenu`.
- **0.7: a selected light's name can be read in the rig view** (same note: "a small font name somewhat adjacent but not very readable even when zoomed"): it is over the app's own text size, bold on a dark plate, and grows as you zoom in; it was 8 points at any zoom. Names go to the free side of their light, never over each other, and off the other lights picked where they can be; with many selected they are smaller. The same in the flat views and a structure's editor. `RigRoomLight_Test::aSelectedNameIsLargeAndBesideItsLight`, `::selectedNamesNeverOverlap`.
- **0.7: drop a layer onto a layer to merge them** (his report 2026-12-29: "dropping in a layer didn't hilight or combine them"): over the middle of a layer's row, in the tree, the cue page's Layers or the Workbench, the row lights up and the two become one layer, in one undo step; by its top or bottom edge the drag still changes the order. When they can't merge (one sets Dimmer to Full, the other to Half) it says why. Until now a drag only reordered, and merging was on the menu. `ShowTreeView_Test::aLayerDroppedOntoALayerMerges`, `ShowTreeWorkbench_Test::aLayerRowDroppedOntoAnotherMerges`.
- **0.7: drag a cue's layers into order on its page**, as in the tree: a line shows where the layer lands, ⌥ copies it. `ShowTreeView_Test::theCuePagesLayersAreReorderedByDragging`.
- **0.7: Catch: lights that can't point answer the ones that can** (asked 2026-12-27: "how would our engine handle moving heads that are sweeping .. and pars .. in the same layer", "can we leverage the followspot code to generalize it"): put **Catch** on a layer with moving lights and pars, step bars or uplights, and each one comes up, or ducks, as a beam sweeps through its light, and goes back over a **Trail**; a step bar answers cell by cell. **Catches** is the beams of the same layer, any moving beam, or a person (whoever the layer's Aim or a follow spot follows). **Color Catch** gives them the beam's colour. A light counts from where its own light lands, only lit beams count, at the speed the head really turns, and a closed curtain or a wall stops one. Never brighter than the layer; lasers, flames, hazers and curtains never take part, and a show without a Catch plays as it did. Help: [Catch](docs/features/effects.md#catch). `LightCatch_Test`, `EffectFit_Test::catchRunsOnLightsThatCannotPoint`, `ShowTreeView_Test::aCatchSaysWhoItCatchesAndWhatItRunsOn`.
- **0.7: Tab on the command line lists what can come next** (owner's ask 2026-12-27: "tab complete will need to be fairly intelligent and useful for cli to really become awesome"): press **Tab** and a list opens over the line, in the Show Tree and in Build, with only what fits there, likeliest first (the cue's own layers, the palettes picked lately, cues from the selected one on), each with its icon and what it means: a palette's colour, a cue's name and song, what a layer plays now. It stays with the line as you type; **Tab** and **⇧Tab** step through it, **↑ ↓** mark one and **Tab** takes it, a click takes one, **Esc** puts back what you typed, and **Enter** always runs the line as it stands. Any part of a name finds it (`wash` finds *Truss Wash*, `cue scream` that song's cues) and so does one with a slip; under the choices it says what else can be typed and how the command goes on. `colour …` with layers selected completes too, which it never did. What a command takes is read from the text `help` shows for it, so a new command completes by itself, and a test fails when one doesn't; about 700 lines written for one command each are gone. On a big show a Tab took 145 ms (up to 377) and now takes 7 (up to 17), in a debug build. `CommandTab_Test` (engine/test/commandtab), `CommandList_Test` (ui/test/commandlist); help in [Show Tree](docs/features/show-tree.md#tab-completion).
- **0.7: a fixture definition has a version** (the owner's ask 2026-12-27: "we just need a version in the file to compare to .. version can have date"): the Fixture Editor gives it one more with every save, with the date, in the file itself. **Fixtures ▸ Fixture Definitions…** and the footer's **Review…** say "This computer's is newer: version 3, the show has 2", where they went by which app saved each copy and by file times, which a sync changes; two copies edited apart are said to be. It is on the editor's General tab, in the Fixture Manager's info and in Definition Updates. A definition without one compares as before, and QLC+ and 0.6 still open one that has it. `QLCFixtureDef_Test::everySaveIsTheNextVersion`, `FixtureDefUpdates_Test::aDefinitionsOwnVersionDecides`, `ShowDifferences_Test::theVersionsAreSaidSideBySide`.
- **0.7: Tab lists the cues whatever is selected** (the owner's report 2026-12-28: "when I copy cue {tab} I get no expansion for existing cues"): `copy cue ` and Tab offered only *to* unless a cue or its list was selected. Now every cue is there with nothing, a production or a hit selected too, sub-cues among them, after `copy`, `copy times`, `copy layer … from`, `move`, `dup`, `swap`, `replace … with …`, `delete` and `cue`, before and after `to`, and the line runs from there. After `to` or `with` the one being copied, moved or swapped is left out, for lists, productions, songs and hits as well; `swap ` has the cues before the lights; what is selected needs no name, and Tab goes on with it too (`copy times to`, `copy list to`, `copy song to`, `move cue after`); `swap 1.0.1 with 1.0.5` and `move cue 1.0.1 after cue 1.0.5` are read. A list with nothing in it says why. A cue deleted by its number with no cue selected leaves none selected (the first cue was, and the next line typed changed it). `CommandTab_Test::cuesWhateverIsSelected`, `::fromAndToOfACopy`. [Tab completion](docs/features/show-tree.md#tab-completion).
- **0.7: What Wins, on the Help menu** (asked 2026-12-23: "document .. precedence thru the entire workflow .. that's a good thing to learn"): one page, [What wins](docs/features/what-wins.md), with one chart: the Simple Desk at the top, then Park and the focus tools, override hits and effects, the cues, and what is left over; what the Grand Master, Blackout, Blind and STOP ALL do to the winner; and what may reach a light, a curtain, a laser, a flame or a cannon in Design, Rehearsal and Operate. **Why is this on?** links to it, and Lesson 3.9 has the short version. `Precedence_Test` plays every source against every other on one light and holds the page to it.
- **0.7: another app on the X-Touch is named in the footer, and the board comes back when it quits** (his ask 2026-12-23: Logic Pro opened and closed "impacted the xtouch .. we should flag in the footer"): the yellow surfaces chip names the app (*⚠ X-Touch · Logic Pro*), where only its tooltip did. When Logic really connects to the board, not only runs, a line says so. When it quits, the board's lights, names and motor faders are sent again by themselves (it was **Send to Board Again** by hand). Help: control-surfaces.md "A DAW on the same computer". `SurfaceSim_Test::anotherAppTakingTheXTouchIsSeenAndUndone`, `::anUnknownAppOnTheXTouchIsSaidOnce`, `InputDeviceNotices_Test::anotherAppOnABoardIsSaid`, `SurfaceMap_Test::aDawRunningTurnsTheChipYellow`.
- **0.7: something locked on the plot still opens, with Edit Anyway** (his ask 2026-12-23: "even if locked .. I can select it .. and the editor should open"): a click selects a thing on a locked layer (or a locked light) and a double-click opens its editor, where before both went through it to what was under. The editor greys its position, turn and size (for a light, only where it hangs), says above **OK** what holds it (its own lock, its layer's by name, or the whole plot's), and **Edit Anyway…** asks, then frees them in that window only; every lock stays as it was. The same for trusses, booms, stands, towers, decks, scenery, hangers, images, targets, stage lines and Fixture Properties. Dragging on the plot is held as before. Fixture Properties, and every editor under a layer's or the plot's lock, used to change a locked thing without a word. Help: lighting-studio.md "Locks". `Monitor_Test::aLockedThingIsPickedAndOpens`, `::aLockedEditorSaysSoAndEditsAnyway`, `::aLockedLightAndStageLineEditAnyway`.
- **0.7: a lock holds where a light hangs, never its focus** (his rule 2026-12-23: "I think we'd then have to unlock to focus .. that's what i want to be flexible"): a head locked on its own, by its layer or by the plot still turns by its facing arrow, Alt-drag, **]** and **[**, the studio's turn knob and Fixture Properties (orientation, angle, tilt, front of device, the dial). In Operate a locked one is left alone. Turn and Align leave anything locked where it is. `BoxFacing_Test::theHandleIsOnlyTheHeadAndOnlyWhenItCanTurn`, `Monitor_Test::turnAndAlignLeaveWhatIsLocked`.
- **0.7: unlocking a layer unlocks everything on it** (his report 2026-12-23: "if I unlock fountains .. the base wall and inter wall don't unlock"): things locked on their own on it too, as unlocking a Stage Group does. It says how many, and one **Undo** locks them again. The layer's lock button draws a closed or an open padlock instead of two emoji that looked alike. `Monitor_Test::unlockingALayerUnlocksEverythingOnIt`.
- **0.7: padlocks in one column in Plot Layers** (his asks 2026-12-23: "the lock symbol next to everything seems like alot", "might be nice if they were inline in the column vs adjacent the title"): a row's padlock stands under the layers' lock buttons, not after its name. It is bright when the thing is locked on its own, muted when its layer's lock holds it (it was ↑🔒); the tooltip says *Locked by layer “Trusses”*. The apron's eye and lock line up with the layers' too. `Monitor_Test::padlocksAreInTheLockColumn`.
- **0.7: the plot shows what you can move** (his report 2026-12-23: "the fountains are outlined in red .. when locked they're a subtly different shade of red", then "showing what's selectable is valuable in the plot"): what a lock holds fades back in its own colour, where it had a red outline, and is drawn in full while selected. What a drag would move lights up under the pointer, a fountain whole. Lights never fade and always light up: a locked one can still be focused. `Monitor_Test::whatCanBeMovedLightsUpUnderThePointer`, `::anObjectAndItsLayerEachHaveALock`.
- **0.7: Strobe, one effect for any light** (his ask 2026-12-23: strobe as "it's own configurable setting per cue ( or an effect probably better )" that "takes advantage of any strobing feature per fixture"): **Speed** (flashes a second, from 3), **Flash Length** and **Use**: each light's own strobe where it has one, by level where it has none, or every light by level and in step. **Runs: Once** is a single flash and **N times** a set number, on every light, ending dark. Over 3 a second the effect says to post a strobe warning, and Show Review's **PWR-05** now reads effects (it saw only levels and strobe looks). Lasers are left out unless **Lasers** says otherwise, and are never turned on; curtains, relays, flames and hazers never strobe. A light's own strobe stops at once when the effect goes, where its channel kept the last speed. It takes the place of *Native Strobe*, its presets and the *Strobe* preset in the lists; looks that use those still play. A 0.6 build plays a look that uses it without the effect. Help: effects.md "Dimmer". `EffectInstance_Test::strobeUsesEachLightsOwn`, `::strobeFlashesACountedNumberOfTimes`, `::strobeStopsWhenTheEffectGoes`, `::strobeRangeReadsTheDefinition`, `ShowReview_Test::pwr05Effects`, `LookEditor_Test::aFastStrobeSaysToPostAWarning`.
- **0.7: labels print straight to a P-touch CUBE Plus on a Mac** (his ask 2026-12-22: "looks for a printer .. for a ptouch that I can't set up because there's no macos driver"): **Print…** in Print Key Labels (tape) and in Fixture Labels (the Brother PT-P710BT stock) sends the labels to the printer over its USB cable, or over Bluetooth once it is paired with the Mac, with no driver or print queue, cut after each; strips that take two tapes print one tape at a time, the next asked for; it says how much tape first, and why when it can't (wrong tape, none, cover open, unplugged). With none found it says how to connect it, or saves the labels for Brother's P-touch Editor. Saved PNGs now carry their real size (they came into other programs over twice too long). The help no longer speaks of a Brother Mac driver: there is none. Not yet tried on a real printer. `KeyLabels_Test::aPTouchPageIsWhatThePrinterTakes`, `::thePTouchPrintsAPageAtATime`, `::thePTouchSaysWhyItCantPrint`, `::aPTouchThatMisbehavesEndsThePrint`, `::printAsksThenPrintsOrSaysHowToConnect`, `::aSavedPictureCarriesItsRealSize`, `PatchListDialog_Test::aPTouchOnUsbNeedsNoQueue`, `PTouchWalk_Test::printALabel`, `SurfaceMap_Test::thePTouchPrintsStripsATapeAtATime`.
- **0.7: Plot layers lists only what is on the plot** (his ask 2026-12-23: "FGs and Not on plot .. would think those should be on the other side in inventory?"): the loose **Fixture Groups** section, the groups with lights on more than one layer, is now in the Lighting Studio's **Inventory**, under the fixtures waiting to be placed, and *Not on the plot* is gone, as the Inventory already listed those. A group there does what it did: click to pick its lights, the same right-click menu, rename in place, drop a light on it, drag it onto a layer. The search in Plot layers says what it finds in the Inventory, with **Show**. And a fixture dragged from the Inventory onto Plot layers no longer moves whatever was selected there. `Monitor_Test::aFixtureGroupAcrossLayersIsInTheInventory`, `::theSideListNamesEveryFixture`.
- **0.7: ⊞ ⊟ on every tree** (the owner's ask 2026-12-23: "need collapse and open buttons here like we have on the studio .. basically any tree should have this"): **Expand all** and **Collapse all**, the Lighting Studio's two buttons, are beside the search on the Show Tree's **Library** and the Show Tree itself, Build's lists and the Workbench's layers, Fixtures, Connections, Power, the Timeline's functions, the Run tab's cues, Show Review, the Inventory and every dialog with a tree in it. On the Show Tree ⊟ folds to the songs and leaves what is selected in sight; on the Run tab it leaves what plays and what is next. A row closed by hand now stays closed when its list is built again: the Library's **Recent** and **In this song** opened by themselves after every change. `TreeFold_Test`.
- **0.7: Show Review lists what you can act on, and a double-click takes you there** (his ask 2026-12-23): findings alike share one heading, by cue (four CUE-01 lines about one layer are one line now); the **Go There** button is gone, double-click or **Return** goes there; **Songs** says whether they flow into each other or each starts clean, worked out from the show, and where they flow CUE-01 lists only light left on through a whole song (songs not written yet don't count) and CUE-02 nothing; **This computer** lists only what needs doing (no "reachable now" lines, no keys on the X-Touch's EXT sockets). A board this computer keeps console keys for has a page in Control Surfaces even when it is neither plugged in nor in the show, with its keys and **Forget This Board…**. `ShowReview_Test::songsFlowOrStartClean`, `ShowReviewPanel_Test::alikeRowsShareAHeadingByCue`, `SurfaceMap_Test::aBoardKeptForItsConsoleKeysHasItsPage`.
- **0.7: the Behringer X-Touch One runs the show** (owner's ask 2026-12-24): plug it in, in its MC Std mode, and it sets itself up. **PLAY** is GO, **◀◀** Back, **STOP** with **▶▶** the emergency stop (STOP alone only releases the cue lists), the motor fader the Grand Master, **MARKER** to **DROP** the cue's hits H1 to H4, **F1** to **F6** the console keys. Its little screen shows the number and name of the next cue, and its amber display the cue that is on. Every other key does nothing, and pressing **BANK**, **CHANNEL**, **MASTER** or **SELECT** by accident changes nothing. In its other mode the footer says so and how to change it. Drawn and tested from Behringer's documents on a simulated board; not tried on a real one yet. `XTouchOne_Test`.
- **0.7: the Control Surfaces window is cleaned up** (the owner's asks 2026-12-24: "those separate tabs probably all need to be cleaned up", "the idea of the surfaces on the left and then when selected options on the right"): your surfaces are on the left, and the one you pick is on the right with its own **Keys** (the drawing; click a key to change its job), **Key List** (the same as a list you can search) and **Options** (what is saved with the show, and what is only on this computer). **All Surfaces** has this computer's GO, STOP and hazard keys and every trigger; **Computer Keyboard** has its own page. The six old tabs are gone and every setting is kept.
- **0.7: program a board without having it plugged in** (the owner's ask 2026-12-24: "I think the boards should be visible here to program w/o the board being present"): a board of the show that is not here is drawn, and its keys take jobs, hits and names by clicking them. **Add…** puts in a board you never had here; the jobs are its own when it is plugged in. **Remove** takes any board out of the show, with Undo, and boards plugged in that the show does not use have a section of their own, **Connected, Not Configured**.
- **0.7: a key that fires something you deleted says so**: *⚠ Nothing: it fired a hit you deleted* in the Key List and the Control Map, and **Remove It** clears every one. It used to say *(gone)*.
- **0.7: every hit has its own button, and it never moves** (the owner's asks 2026-12-24: "an assigned set of hit buttons", "static buttons that are consistent", "default layouts per board type that just identify the hits as well as the other buttons"): each board type's default layout has hit keys beside its GO, Back and STOP, drawn on its map in **Control ▸ Control Surfaces…**. On the X-Touch **MARKER**, **NUDGE**, **CYCLE** and **DROP** are the cue's H1 to H4; the MaizeDMX's keys 1-10 and ◁ keys and the nanoKONTROL2's **S** and **R** keys play them too. With the game controller armed, hold **RT** and press **A**, **B**, **X** or **Y** for H1 to H4, or the D-pad for the show's own hits. A cue with no hit of that number plays nothing, never another hit. Click a key on the drawing to give it another hit or job (**All Hit Keys Back to Default** undoes them all); printed label strips say the same. RT alone no longer fires anything, and a hit put on RT in an earlier 0.7 build is taken off when the show opens. `HitButtons_Test`, `SurfaceMap_Test::aHitKeyIsChangedOnTheDrawing`.
- **0.7: the PMJ has hit keys** (the owner's ask 2026-12-27: "PMJ for sure given its layout"): the PMJ Blackout X1's bottom row beside Go, **1-Down** to **10-Down**, had no job. It now plays the cue's H1 to H10, like the MaizeDMX's keys 1-10. A key you had already learned keeps your job. `PmjSim_Test::theDownRowPlaysTheCuesHits`.
- **0.7: run the show on one board and play another live** (the owner's ask 2026-12-24: "busking vs show console?"): each board in **Control ▸ Control Surfaces… ▸ Boards** is **Show console** (its usual jobs) or **Busking** (every key free for the Virtual Console and your own triggers; STOP and the hazard keys keep working). Saved with the show.
- **0.7: Control Surfaces only talks about boards you have** (the owner's ask 2026-12-24: "why is PMJ1 in controller board options?"): the PMJ's row shows with a PMJ, and the old-profile warning is only for a board the show uses.
- **0.7: find a control by name** (the owner's ask 2026-12-23: "can we have a search in the virtual console as well to find a feature by it's name and jump to that set of controls?", in "both" the console and the boards, and "if I know the U and Channel"): **Search this console…** in the Virtual Console's tools (⌘F, in Operate too, where only the search is left there) finds a control by its name, what it plays, its key or board control, the fixture it moves (*curtain*) or a DMX address (*3.45*), then opens its frame and page, scrolls to it and rings it. **Search the boards' jobs…** in **Control ▸ Control Surfaces…** finds the key that does a job in any of a board's modes, picks its board and the key on the drawing, plugged in or not, and says what it takes (*hold SHIFT*, *Show Tree mode: press AUDIO TRACK first*). Both only look: nothing is pressed, played or changed, and no typed key reaches a button or GO. Help: other-improvements.md "Finding a control by name", control-surfaces.md "Finding a job on a board". `ControlSearch_Test`.
- **0.7: a problem in the footer stays until you have seen it** (the owner's ask 2026-12-23: "I lost an error line I missed"): a refused press, a hazard's reason, a device gone stands in amber beside later messages, never replaced by them; after a minute (20 s in Operate) it folds into **⚠ 1** at the right until it is clicked. **Recent messages**, in the window the status chip opens, lists what was said with its time, also kept on disk beside the boards' logs. A board that drops off USB twice in ten minutes is said with a count, even when it is back (*dropped off USB twice in 2 minutes and is back … Check its cable and the USB hub it is on*), naming what went with it; one that comes back silent stands in the readiness footer until it sends something. `FooterBar_Test::aProblemStaysBesideLaterMessages`, `InputDeviceNotices_Test::aSecondDropIsCountedAndNamesTheHub`, `AppViews_Test::aProblemOutlivesABoardComingBack`. A long message no longer squeezes **Stage:** to its icon in a narrow window, nor leaves **Next** as one.
- **0.7: the Run tab, organized, with every hazard and spotter in view** (the owner's ask, 2026-12-23: "run tab is getting crowded .. has plenty of realestate .. needs organization", "we want all spotters and hazards visual on run page"): a column under STOP ALL and Blackout has a row for every hazard and every spotter, then the crew with their Ready Check, the remotes on one line and what is parked; the boxes under the cue list are gone. Under NEXT a line says what the next cue does with the hazards and whom it waits for, and the Calls column names the spotters a cue needs. On a big window the live stage picture stands beside the list (**Stage Picture** turns it off).
- **0.7: GO keeps its size and place through the whole list.** Sub GO and Sub Back came up with the first cue that had a hit, and GO shrank and moved; now a list where any cue's hits are on Sub GO has them from the start. A long NEXT line ends in "…" instead of mid-word.
- **0.7: Run and the footer agree when a show has no outputs.** The Run tab said a red STAGE AT RISK while the footer said a grey *No outputs: preview only*. Both now say the grey line, and count what is to check from one source; red is kept for a show with outputs.
- **0.7: each hazard's row on the Run tab says when it was last sent today.** *Sent 7:02 PM* beside its badge (the time or a ✓ where there is less room), *Not sent today* under a hazard at rest, and the cue, the mode and who cleared it on hover. A hazard set to **Must Hold** says so once it is armed. `HazardArmingShow_Test::everyHazardAndSpotterIsInView`.
- **0.7: a Hazards widget for the Virtual Console** (the owner's ask, 2026-12-23): Add ▸ **New Hazards** shows the same rows, and Lock Out Hazards. It never arms, fires or unlocks a hazard.
- **0.7: a Hazards line in Before the House Opens, and one set of hazard words** (the owner's asks, 2026-12-23): the page that opens before Operate now says whether every spotter's phone is here, whether Hazard kill can be pressed, whether hazards are locked out and whether the node each hazard is on has answered (*no answer yet from 172.18.2.7*, said only for a hazard), names what is missing and opens the place to fix it. It never blocks Operate: a hazard nobody has cleared stays off and the show goes on. On the Run tab and in the footer a hazard at rest reads **SAFE** (was *DISARMED*), a held button **HOLD DOWN** (was *HELD*), the footer says **ACTIVE** while something is coming out, and one with nobody ticked reads **NO SPOTTER**. Green now only ever means nothing can come out; ARMED and READY are yellow. Help: dress-rehearsal.md, fixture-manager.md "Hazards and arming". `PreshowCheck_Test::hazardsReady`, `HazardViz_Test::oneColourAWord`.
- **0.7: the Run tab's DESIGN / LIVE chip is a button, and BLIND shows there** (the owner's ask 2026-12-23: "can't click on design there .. it's blue which implies blind and it's not .. and blind doesn't show on that page"): a click on the chip switches the mode as the top bar's button does, with the same questions. DESIGN is outlined instead of in the theme's highlight; blue is Blind's alone. While Blind is on, a blue chip says **BLIND RIG MUTED** (Design: GO moves the list on, the lights hold) or **BLIND GO IS LIVE** (Operate: GO still changes the stage), in Run's own window too; click it to turn Blind off. The Cue Runner on the Virtual Console has both. `CueRunner_Test::goInBlindOnTheWire`, `::theModeAndBlindChipsAreButtons`, `MainBar_Test::runsOwnWindowHasTheModeAndBlindChips`.
- **0.7: the Run tab's buttons say the game controller's keys** (the owner's ask 2026-12-23: "the pad buttons that do the things under their titles like we have 'space' under GO"): with a controller connected, GO, Back, Sub GO, Sub Back and STOP ALL show its keys under their word as printed on that pad (*LT + A*, or *L2 + ✕* on a PlayStation one). The cue keys go while the pad is in Tools or a tool has it, and when it is unplugged. Help: show-tree.md. `PadRunRulesUi_Test::theRunButtonsSayThePadsKeys`.
- **0.7: Ready Check on the Run tab** (the owner's ask 2026-12-23): one press asks every crew station's and hazard spotter's phone *are you ready?*, and Run says who's in place, who hasn't answered, who has no phone and whose phone has gone. Tick somebody on a radio by hand. It never holds GO and never arms a hazard ([Ready check](docs/features/show-control.md#ready-check-are-you-ready)).
- **0.7: How to Connect… on a missing pad's line** (the owner's ask 2026-12-23: "when a dual sense isn't connected .. can we have a how to button on the error line that walks thru bluetooth pairing"): the amber *not connected* line and the footer's list have **How to Connect…** for a DualSense, DualShock 4 or Xbox pad. It opens that pad's own steps for this computer, with the buttons to hold lit on a picture of it, **Open Bluetooth Settings**, and a bar that turns green when the pad is here; a different pad that turns up gets **Use It**. At every level, and the show runs on. `InputDeviceNotices_Test::aMissingPadOffersHowToConnect`, `RunTabStable_Test::aLostPadsLineHasHowToConnect`.
- **0.7: six more stages in File ▸ New from Template** (the owner's ask, 2026-12-24: "we need more templates to open .. dj stage .. rock stage.. theatre stage"): **Theatre stage**, **Rock band stage**, **DJ stage**, **Dance stage**, **Band and choir concert** and **Assembly or talk**, beside the show-choir classroom. Each is a drawn stage with 20 to 49 lights hung, patched and grouped, stage targets, and the stock colours and levels; no cues, and nothing patched to an output. `tools/make-show-templates.py` writes them from a plain description in feet. Help: getting-started.md "Show files". `AppViews_Test::everyTemplateOpensSafeAndComplete`.
- **0.7: a cue's right-click menu is shorter** (menu pass, 2026-12-25): it had 19 items or more. *Skip Cue*, *Don't Move in Black into This Cue*, *Blocking* and *Mode* are now in **Skip, Blocking & Mode ▸**, and *Move Up* and *Move Down* in **Move Up or Down ▸** (a hit's too). On a list that follows timecode, *Renumber This Level…* and *Ripple Timecode…* share a submenu. **⌘↑** and **⌘↓** in the tree now move the selected cues or hits, in Design (the owner's ask, 2026-12-25: "move up and down should be also shortcut keys"). `ContextMenus_Test::aCuesMenuFoldsHowItPlays`, `::keysMoveACueUpOrDown`.
- **0.7: a camera tag says what the rig view is showing** (the owner's ask, 2026-12-23: "we have the cue at the first .. but the view is something else"): a small camera in the corner of the Rig Overview and the plot names it: **PREVIEW · 1.1.2 Solo Start**, a soloed layer, **LIVE** and the running cue or the Timeline, **BLIND**, or *Nothing playing*. In Design the footer's **Next:** goes grey while the pictures show another cue, and says which on mouse-over; in Operate it never does. The Student stage's line says LIVE only when that is what it shows, and the footer's stage chip no longer says LIVE under a Workbench Solo. `ShowTreeWorkbench_Test::theCameraTagSaysWhatIsOnView`, `MainBar_Test::theFootersNextIsGreyWhenAnotherCueIsOnView`.
- **0.7: heads leave a movement effect on the next position's own timing** (the owner's question, 2026-12-23: "that'd use the fade timing for the movement?"): when a cue replaces a movement effect with a position, the effect lets go as that position comes in -- on the look's own fade, delay and curve where it has them, else the cue's fade in. It let go on the cue's fade alone (its fade out, for a pan or tilt that goes down), so with a slower position the head swung back toward where the effect began before it set off.
- **0.7: a wave finishes when the next GO comes early** (the owner's ask 2026-12-23: "my expectation is the tail of the first one would complete and the second one would start on time"): a Breathe going out from the centre, cut short by the next cue's, started over instead. A wave effect's **Timing** tab now has **On the next GO:** **Finish the wave** (the waves on their way run out to the last light while the next cue's starts on time; of N times, the ones not begun are dropped) or **Start over**; on Loop, **Finish the wave** or **Stop with the cue**. Where both waves are on a light the brighter shows, and it keeps the first one's colour till the second gets there. A next cue with another look on those lights takes them on its own fade; stopping the list stops the wave. New wave effects that run Once or N times finish and loops stop with the cue; one saved before says nothing and starts over as it did, until switched. It is for the effects that come in waves (Breathe / Dimmer Phaser, Colour Phaser, the amber, UV, iris and zoom pulses, Warm / Cool), never one that points its heads. 0.6 ignores it.
- **0.7: behind on cues? Keep pressing GO** (the owner's ask 2026-12-24: "what happens if someone gets behind and the delay between cues holds them back"): the double-GO guard still holds a quick second GO, but a third press right after it goes, and so does each one after it, one cue a press, until the pressing stops for half a second. Counted per source, so three people's one GO each still play one cue; a Back or Stop ends it, and it stops at the last cue. `GoGuard_Test::pressingOnCatchesUp`, `::onlyPressingOnCatchesUp`, `::pressingOnStopsAtTheLastCue`.
- **0.7: the X-Touch's level meters show each layer's output** (the owner's ask, 2026-12-25: "can we use that to show active settings per layer?"): in Show Tree and Build mode each strip's meter is what its layer puts out now, the brightest of its lights, so a chase, an effect, a fade or a hit moves it while the fader holds still; with **AUX** up, the colour its lower line names; inside a layer each light's own; a hit's strip only while it plays. A hazard's layer, machinery, a target's move, a muted layer and Cues, Timeline and Speed mode show nothing. The iCON P1-M's meters work the same, and the Connections map draws them lit, with the motor faders where their motors were sent (they were drawn where a hand last left them). The meters read the output twenty times a second without ever waiting for it (0.03 ms a reading on a copy of the February show, 0.2 ms on its pixel cues, in a debug build), and stay out of the Board Log. A held meter is sent again each time, and a level that reads 0 % is dark: on the owner's X-Touch the top light of each lit meter blinked, all in step, and a colour at 0 still lit the bottom one (2026-12-26). On a Mac a meter message went out as three bytes, the third clearing strip 1's meter: two now.
- **0.7: a hit's X-Touch meter lasts as long as its lights** (the owner on the real board, 2026-12-26: "the level meeter on the hit doesn't appear to match timing"): it went dark the moment the hit ended, while its lights were still fading out. It now reads them down through the fade out, frame by frame as the stage has them (checked each frame of a hit's fade in, hold and fade out). `SurfaceSim_Test::aHitsMeterLastsAsLongAsItsLights`.
- **0.7: the hit a Fire Hit key fires next is named** (the owner, 2026-12-26: "we might need to hilight which it is about to go on next drop? is there a way to have a dim button"): a key given **Fire Hit ▸ The cue's hits in turn** names the hit it fires next on the X-Touch, its strip saying the key's name in place of the level and the display *ALT H2* on any page, and the Show Tree outlines that hit's button, its tip naming the key. A Mackie key can't be dimmed, so the name stands in. **DROP** itself is the cue's **H4** (**MARKER** to **DROP** are H1 to H4), so it never takes turns. `SurfaceSim_Test::theHitFireHitTakesNextIsNamedOnItsStripAndTheDisplay`, `ShowTreeView_Test::theHitFireHitTakesNextIsOutlined`.
- **0.7: a cue's target moves on the X-Touch** (the owner's OK, 2026-12-24): in Show Tree mode, after a cue's layers and hits, a strip for each target the cue moves (cyan, its name over where it goes; a move tracked in from an earlier cue blue). The fader sets how far the target goes, from where it comes from to where the cue has it, shown in the preview until **ENTER** records it; **MUTE** leaves it where it comes from, **SOLO** plays only the lights aimed at it, **REC** turns Record Moves in Cue on for that cue.
- **0.7: at the cue's layers each X-Touch V-Pot turns its own layer, the whole of it** (the owner's yes, 2026-12-24): in Show Tree and Build mode, before you go into a layer, a strip's V-Pot pans the strip's layer (a push: tilt), turns its colour after **AUX** and its zoom, focus and gobo after **BUSES**, as a light's V-Pot does inside it. Every light moves by the same amount, so a fan stays a fan; it is pending (green) until **ENTER**. A hazard's layer is never turned, a curtain or lift says only a run moves it. Before, the V-Pots turned only the layer opened from the tree, and **AUX** / **BUSES** went into it.
- **0.7: see, drag and type a target's move** (the owner's asks 2026-12-24: "can we show an image with the tracks", "why not make it where you can edit in the workbench", points for "key things", "should be target {name} to {position}"): pick a move's row in the Show Tree and the stage from above shows each moved target's track. Drag the end to change where it goes (lights follow, one undo step); it snaps to a stage area (DSC, SL, USR…) or one of the show's marks. The row, its menu (**Target Announcer To ▸**) and the command line say it the same way: `target Announcer to DSC`, also `to home` and `to off stage`. Each move's row names the layers whose lights follow it, or says *no lights follow* when it only changes the stage, and a follow spot's layer says where its subject goes (the owner, 2026-12-27: "movements that matter to lighting .. and position changes for stage features .. that don't .. how are we separating those ideas"). A mark dragged on the plot takes the moves to it along and says which cues changed.
- **0.7: a target moves in a cue only when you record it** (the owner's ask 2026-12-24: "we need to make sure target movement is on purpose and not because we happen to be in a specific state"): dragging a target on the plot while a cue was open changed that cue and every cue sharing its blocking. A drag now moves the target's **home**, whichever cue is open. **Record Moves in Cue** on the Lighting Studio's toolbar records it in the cue instead; an orange bar names the cue and how many change, never one before it, and it turns off with **Done**, another cue, another tab or Operate. If the open cue already moves the target, a drag changes nothing and asks which you meant. Each move is a row under its cue in the Show Tree, grey where it tracks, with **Move on the Plot…**, **Send Home in This Cue** and **Delete Move**. The stick on an Aim look in Design follows the same switch. Moves already in a show play as they did. (docs/design/BLOCKING.md "Moves in a cue")
- **0.7: the X-Touch is drawn true to scale** (his ask 2026-12-23: "having more realistic layouts in the boards page will make it easier for users to assume that it's right"): on its map in Control Surfaces every key, knob, fader, meter and screen is where it is on the board and its real size, from distances measured on one, and the keys right of the faders are in the board's own rows (GLOBAL VIEW beside MIDI to USER, F1 to F8 under them, FADER BANK and CHANNEL over the arrows). A small key's job is written under it, where the board prints its name; clicking that picks the key too. Help: control-surfaces.md. `SurfaceMap_Test::theXTouchIsDrawnToScale`.
- **0.7: the iCON P1-M is drawn true to scale too** (his ask 2026-12-23): its map in Control Surfaces has every key, knob, fader, meter and screen panel where it is on the board, from a photo of one and distances measured on it: round Sel, DAW, layer, Move and Zoom keys, meters right of the faders, Master under strip 8. A strip key's job is written under it. Help: control-surfaces.md. `SurfaceSim_Test::theIconP1mIsDrawnWithEightFadersAndItsRightHandSection`, `SurfaceMap_Test::theP1mIsDrawnAsTheRealBoard`.
- **0.7: the PMJ is drawn true to scale, and is called the PMJ Blackout X1** (his note 2026-12-24 that this is the board PMJ sells under that name): its map in Control Surfaces has every key, knob and fader where it is on the board's control plate, read off the maker's picture at the key pitch measured on ours. Go and Back are ordinary keys on the lower rows, the Master and the ten faders are the same length, and the four knobs stand clear above the number keys. Only the name on screen changed: its input profile and saved shows keep **PMJ Black 1**, so an old show still finds its board. Help: control-surfaces.md. `SurfaceSim_Test::theBoardsAreDrawnToTheirMakersFigures`, `SurfaceSim_Test::thePmjIsShownByItsMakersNameAndKeepsItsProfile`.
- **Selecting a hit in Design keeps its cue up** (his bug, 2026-12-23: "the tracked things revert .. including the curtain"): the cue the hit lives under stays up with everything it tracks, and the hit comes over it when you fire it. A hit that isn't under a cue leaves the cue you had selected last. It used to play alone, and the Rig Overview and the plot drew the curtain as if nothing had opened it; the real curtain does not move for a selection. A sub-cue now draws the curtain where its cue has it too. An empty hit shows its cue, not a dark stage. `ShowTree_Test::aPickedHitShowsOverItsCue`, `TrackBack_Test::aHitOrSubCuePickedKeepsTheCurtainWhereItsCueHasIt`.
- **0.7 (safety): a late GO from the phone's Run page is not played**: a GO held up
  by a stalled Wi-Fi for more than 2 seconds is refused, and the page says so. With no answer from the console
  for 2 seconds the page says NO LINK and its GO is off; it reconnects by itself. STOP is always tried.
- **0.7: a hazard's spotters and Dry or Live, per mode** (his ask 2026-12-23): Show Settings ▸ Hazards has a line for Operate and one for Rehearsal on each hazard, with what it starts as and who must clear it. Rehearsal is the same as Operate until it is given a list of its own; a mode change then disarms everyone, and never lights the cue that is up. Show Review: Dry in Operate and nobody in Rehearsal are errors, a shorter Rehearsal list and a Burst Live in Rehearsal are warnings. `HazardArming_Test::rehearsalHasAListOfItsOwn`, `theRehearsalListIsSavedOnlyWhenItDiffers`, `showReviewSaysWhatIsOddAboutAMode`.
- **0.7: when each hazard was last sent today**: the time, the cue, the mode and who cleared it, and the later cue that left it out and why ("not armed"). Counted only once a frame with it on went to an output, so not in Blind, a Blackout or with no output patched. Kept through a restart the same day; a unit patched somewhere else starts again. In Show Settings ▸ Hazards, point at the line under a hazard's spotters. `HazardArming_Test::lastSentTodayIsWhatWentOut`.
- **0.7: Arm Once or Must Hold, for each hazard** (his ask 2026-12-24: "I'd almost want hold to work for hazards regardless.. or at least an option to require"): in Show Settings ▸ Hazards a laser, haze or anything else that isn't a Burst starts on **Arm Once**, as before. On **Must Hold** every spotter arms and also holds as the GO goes; one letting go, or a phone lost, turns it off at once until the next GO. The phone shows HOLD only where it counts. Saved with the show; 0.6 reads it as Arm Once. `HazardArming_Test::aMustHoldHazardNeedsArmAndHold`, `mustHoldIsSavedAndArmOnceStaysAsItWas`.
- **0.7: a phone finds the console again by itself** (mid-show review, 2026-12-23): when the Wi-Fi drops without closing the page's connection, a spotter's or crew phone gives up on it after three quiet seconds and connects again, instead of staying on NO LINK until reloaded. A PIN the phone keeps is no longer forgotten when the console is locked by too many tries: it is sent again half a minute later. `PageScript_Test::aDeadLinkIsTriedAgainAndARightPinIsKept`.
- **0.7: a record of every hazard, on file** (2026-12-23): who armed, held, fired or killed what, with the date, the mode and the cue, one file for each run of the app; **Open Hazard Record** in Show Settings ▸ Hazards opens the folder. Show Review now fails a hazard with **NO SPOTTER** even when no cue uses it yet, and the page's two sections look different: a square ⚠ chip is a hazard, a round one a person. `HazardArming_Test::theRecordIsKeptInAFile`, `ShowReview_Test::fix22SpotterLists`.
- **0.7: a spotter's phone and the footer say what a hazard is really doing** (his first test with a phone, 2026-12-23): a hazard that is on says **ACTIVE** in red in the footer, the Run tab and on the phone. Armed after its GO, it says it missed this cue; waiting for another spotter, it names them. A laser's or haze's spotter has no HOLD on their page (it did nothing for them), **ARM** takes one tap even after the show's spotters changed, and ARM, KILL and HOLD fit any phone's screen. ARMED and READY are yellow everywhere; green only means SAFE. `HazardArming_Test::aRunningHazardArmedByAPhoneSpotter`, `WebAccess_Test::aRunningHazardsPhoneSaysWhatItIsDoing`, `WebAccess_Test::armAfterASpotterChangeIsOneTap`, `PageScript_Test::theSpotterPageArmsAndKills`.
- **0.7: hazard types leave Show Settings; hazards come from the fixture definition** (his ask 2026-12-23: "It should be fixture definition predicated in all cases"): the **Hazard types** list under Show Settings ▸ Hazards is gone. An older show's types still count as they did, and Show Review's new **FIX-29** has a **Fix** for each that puts its kind, Burst limit, laser safety officer, clearance and notes on its fixtures, at every venue too, so nothing gets less protected. FIX-23's **Confirm** is gone with it: settle a guess in the definition's **Hazard** tab. A Burst limit, **Needs a laser safety officer**, how far to **Keep clear** and notes are set in **Fixture Properties ▸ Hazard limits ▸ Edit Limits…**, for several fixtures at once; making one looser asks the show's PIN. `DeskSetup_Test::aHazardsLimitsAreEditedInFixtureProperties`, `HazardArming_Test::aUnitsLimitsAreSetByHand`. `HazardArming_Test::anOldHazardTypeMovesOntoItsFixtures`, `ShowReviewPanel_Test::fix29MovesAnOldHazardType`.
- **0.7: a dry run for hazards** (his ask, 2026-12-23: "some things when they fire in rehearsal are expensive ( confetti cannon )"): each hazard is **Dry** or **Live** in each mode. Dry, its cue, its standby call and its spotters all work, the rig views draw it tagged **DRY RUN**, and the real unit stays off. Design is always dry; in Rehearsal confetti, CO₂, flames and sparks start dry and lasers and haze Live; in Operate everything starts Live. **Dry or Live** in the Run tab's Hazards box switches one until the mode changes, and asks before it fires for real; the cue that is up never fires it, and its spotters still have to clear it. **FIRES FOR REAL** in Rehearsal and **DRY RUN** in Operate stay on the Run tab, in the footer and on that hazard's spotters' phones for as long as they are true. In Rehearsal, working a Burst hazard by hand on the Simple Desk now needs it switched to fire for real first. Spotters who armed for the dry run stay armed, so the question before one fires for real names them, and their phones say FIRES FOR REAL at once.
- **0.7 (safety): no hazard fires in Design, and the rig views show what it would do** (his ask, 2026-12-23: "in design .. all the steps work but we only see it on rig"): a GO in Design used to fire a hazard its spotters had cleared. Now nothing does; the plot, the Rig Overview, the Lighting Studio and the stage picture draw the laser, plume or haze its cue sets, marked **SAFE, preview only**, and the footer says **Hazards: SAFE (Design)**. In **Rehearsal** a hazard whose cue fired without its spotters is outlined and tagged **SKIPPED**. A hazard with nobody on its spotter list is tagged **NO SPOTTER** in red, in every mode. **Going into Operate, from Design or Rehearsal, disarms every hazard** and turns off what is out: spotters arm again for the show. Help: *Hazards and arming*. `HazardArming_Test::aRunInDesignFiresNothing`, `::rehearsalShowsWhatWasHeld`, `::nobodyOnItsListNeverFires`, `::intoOperateDisarms`, `HazardViz_Test::designDrawsTheCueMarkedSafe`, `::rehearsalOutlinesWhatWasHeld`, `::nobodyOnItsListIsSaid`.
- **0.7: A dim laser stays in the Rig Overview**: a star or beam laser of few lumens (a 100 lm sky laser) was not drawn at all below about a third of its Intensity, while the plot showed it and the real one was on. It is now drawn at any level above off. `StudioWins_Test::aDimLaserIsDrawnInTheRigOverview`.
- **0.7: a printed sheet for each phone user** (owner's ask, 2026-12-24: "a printable sheet for each .. with QR .. PIN .. description of what they're spotting or doing .. and cues"): **Show Settings ▸ Crew** or **Hazards ▸ Print Sheets…** makes a page for each crew station and spotter with their QR, the crew PIN, what they do (in your words, kept with the show) and their cues in running order: what happens, how it comes, the cue before it and what else is in it. **QR Codes Only…** is the one sheet of codes that Print QR Codes… was. `DeskSetup_Test::eachPhoneUserGetsASheet`, `HazardArming_Test::aPhoneUsersSheetListsTheirCues`.
- **0.7: spotters type the crew PIN** instead of the show's, once their phone has scanned their QR: the show's PIN also works GO from a phone and opens Design, so it is no longer handed to every spotter (it still works). `WebAccess_Test::theCrewPinLetsASpottersPhoneInAndNoFurther`.
- **0.7: Return on a cue with no name yet no longer selects its number** (the owner, 2026-12-23): in the Show Tree the cursor goes after the number with nothing selected, so typing names the cue. A named cue still opens with just its name selected; backspace or click to reach the number. `ShowTreeView_Test::renameLeavesAnUnnamedCuesNumber`.
- **0.7: save, or save and quit, from another computer** (the owner's ask 2026-12-24: "a Linux signal will force a save so we can save and exit remotely safely?"): `pkill -USR1 -x qlcconsole` saves the show and keeps running, `pkill -USR2 -x qlcconsole` saves and quits, with nothing asked; a plain `kill`, Ctrl+C or a dropped terminal does what USR2 does (each ended the app with nothing saved). In Operate and Rehearsal none of them quits: the unsaved changes go to the recovery copy and the show runs on. A save that fails keeps the app open, a show another computer changed since is never written over and the answer says so, and an open dialog is cancelled, never answered. What happened is one line in `last-signal.txt` in the user folder. Mac and Linux. Help: getting-started.md "Save and quit from another computer". `SignalSave_Test`.
- **0.7: + Layer in a cue's right-click menu, + Hit in the Show Tree toolbar's More**: right-click a cue ▸ **New ▸ + Layer** puts what is selected in the Library in the cue, and is greyed with the reason while nothing is. **More ▾** has **+ Hit** beside **+ Sub-cue**. `ContextMenus_Test::whatTheTreeMakesIsInBothMenus`.
- **0.7: delete an effect, a colour or any other look from its row** (the owner's show 2026-12-24: "no delete effect", on an effect in a hit): the row's menu in the Show Tree and the Workbench ends with **Delete Dimmer Effect from This Layer**, **Delete Colour from This Layer** and so on, for every kind of look, Spread, Grouping and Cross included; with several layers selected, **… from 3 Layers**. One undo step, and a Library palette stays in the show. It does what **Clear (inherit)** does. On a value from another cue it is greyed and says which cue. `ContextMenus_Test::aLookRowHasADelete`.
- **0.7: which groups a light is in** (the owner's ask 2026-12-23: "is there a way to see which groups it's in?"): **Group ▸** starts with **In 3 Groups ▸**, only the groups the selected lights are in, of both kinds, on every tab; choosing one goes to it. A group that holds some of them says **(2 of 6)**, there and in **Add to Fixture Group ▸**. The Fixtures tab and the Patch List have a **Groups** count, with the names when you point at it, and a light in Build, Plot Layers and the Library shows them the same way. `ContextMenus_Test::whichGroupsTheLightsAreIn`, `FixtureManager_Test::theGroupsColumnCountsTheGroupsALightIsIn`.
- **0.7: the rows inside editors have the same right-click menus** (menu pass, second part, 2026-12-23; docs/design/CONTEXT_MENUS.md §6.6): lights in the **Patch List** and the **Head Layout** grid have the menu lights have on every tab, and a collection's members and a chaser's steps have the function menu, with taking them out at the bottom. The Head Layout moves every fixture picked as one block and greys a way that is blocked. The Patch List stays open beside the app and keeps up with the show. `ContextMenus_Test::stepsAndMembersHaveTheFunctionMenu`, `::theHeadLayoutMovesWhatIsPicked`.
- **0.7: a Timeline clip's menu acts on every clip picked**: Duplicate, Move to Track, Lock, Change Colour and Delete, in one undo, saying how many. A sequence's clip has the whole menu now; it had only its cues' items. While the show is locked, Align to Cursor and Lock Clip are greyed. `ShowManager_Test::aClipsMenuActsOnEveryClipPicked`.
- **0.7: lights and groups have the same right-click menu everywhere** (the owner's ask 2026-12-23: "these menus should look the same in every context where it makes sense"; docs/design/CONTEXT_MENUS.md §6): Fixtures, the Lighting Studio, Build and the Show Tree's Library offer the same items, in the same order, for lights, Fixture Groups and Stage Groups, and the words follow what is selected (**Fixture ▸**, **6 Fixtures ▸**, **Its 12 Fixtures ▸**). **Group ▸** makes either kind of group from any of them. **Fixture ▸** says what the lights are; **Model & Mode in This Show…** and **Definition for All Shows…** replace *Definition & Mode…*, *Change Definition…* and *Edit Fixture Definition…*, and are greyed on several types. **Select ▸** only selects. **Use in Cue ▸** takes the cue that is open, a recent one, or any cue found by number, name or song (**Choose a Cue…**). `ContextMenus_Test::theSameSelectionHasTheSameMenuEverywhere`, `SelectionSync_Test::useInACueThatIsNotOpen`.
- **0.7: one group makes a new group** (the owner's show 2026-12-23: "right click on an existing group doesn't let me add to a new one?"): **Fixture Group “US1f” ▸** and **Stage Group “Band” ▸** start with **New Fixture Group (Light Together)…** and **New Stage Group (Move Together)**, as on several groups. A new Stage Group goes around the one picked. What is greyed in a group submenu has the reason under it, and a locked plot layer no longer hides that a Fixture Group can still be made. `ContextMenus_Test::oneGroupMakesANewGroup`.
- **0.7: a Stage Group has a Delete** (the owner's show 2026-12-23: "no delete", on an empty group whose menu said **Ungroup**): **Delete Stage Group** is last in its menu in Plot Layers, the Show Tree and on the plot (Ctrl/⌘+Shift+G). With things in the group it reads **Delete Stage Group (Keep What's in It)**: they stay where they are, one level up. One undo step from the keyboard too, and not while the group is locked. `StudioEdit_Test`.
- **0.7: Unlock from the right-click menu** (the owner's show 2026-12-23: "should be an unlock there.."): whatever holds the selection has its Unlock in the menu, by name: **Unlock Plot Layer “Stage”**, **Unlock Stage Group “Band”**, **Unlock “Fountain 26”** or **Unlock Position**, in **Unlock ▸** when there are several, the same in Fixtures, the Lighting Studio, Build and the Show Tree. A light's menu never had its plot layer's. Lights mounted on something say so: **Mounted on “Fountain 26”: Edit…** opens the editor they move in. `ContextMenus_Test::whatHoldsItHasItsUnlockEverywhere`.
- **0.7: a layer says which kind it is**: **Move to Plot Layer**, **New Plot Layer** and **Lock Plot Layer “Rig”** on the plot; **New Cue Layer** and **Add to Cue Layer “Towers”** in **Use in Cue ▸** (the owner's ask 2026-12-23: "so we're not confusing with Cue Layer").
- **0.7: what takes something away is at the bottom of the menu, in red** (the owner's ask 2026-12-23), and **Colour menu sections** (Settings ▸ Appearance, off by default) puts the shared part of a menu on a dim shade of the theme's selection colour, the tab's own part on grey and removals on dim red. `ContextMenus_Test::removalsAreAtTheBottomInRed`.
- **0.7: Matrix Zips and Matrix Strobe on Runs Once play once** (the owner's report 2026-12-24, hit 3.0.3.H3: "I have zip set to run once and it goes 4 times"): Once was a length of time, the cue's or 2 s without one, so at 2 zips a second it zipped four times. With Length on auto, Once is now one zip or flash and N times is that many, free or on the beat, from the press, ending dark; boxes staggered each get theirs whole. A set Length still plays for that long. Scripts: `effect.runSteps` (EFFECTSCRIPT_API.md). Test: `EffectInstance_Test::aRunOnceZipZipsOnce`.
- **0.7: Edge Match on Fire Spread and Spell Spread** (the owner's ask 2026-12-24: "shouldn't the flame wave effect hit both at once?", then "yes on the ragged edge .. matching makes sense"): with **Left and Right**, lights that mirror each other either side of the target catch at the same moment however ragged the Edge, even when the two sides aren't placed quite the same. Off by default, so saved effects play as they did. Help: effects.md. `EffectInstance_Test::fireSpreadEdgeMatchesLeftAndRight`, `::mirrorPairsFindTheHeadAcrossTheLine`.
- **0.7: a cue's fades have columns in the Show Tree** (the owner's ask, 2026-12-24): **In**, **Hold** and **Out**, in seconds, between Mode and Flags; Hold is for hits, and an auto-follow stays **↧ N s** in Flags. The column beside the names, which had no title, is **Info**. Right-click the header to hide any; in a narrow pane the times fold away first. `ShowTreeView_Test::theTimesHaveColumns`.
### Changed
- **Dev: the AWS Linux host starts only when it is needed** (2026-12-24): a gate starts it once no other Linux host has been usable for 5 minutes, or the gate has waited 45, not as soon as the home ones are busy. With no home host up, ssh goes straight to it.
- **0.7: a computer says which boards it uses** (the owner's report, 2026-12-24: "I am still being pinged for missing board on ender", the X-Touch): a board missing here can be marked **Not Used on This Computer**, on its *not connected* line in the footer's details, its surfaces chip's menu or its row in **Control ▸ Control Surfaces… ▸ Boards**. It is kept in this computer's settings, the show keeps the board for the desk that uses it, nothing here warns of it again, and plugged in here again it is used again by itself. A board not plugged in here for 30 days is not missing either. Hazard keys on such a board are said once, with **Open Hazards…**; Show Review and the Run tab still name them, and **while this computer's Hazard kill can't be pressed the Board operator's hazards don't arm**. Help: control-surfaces.md "Unplugged boards". `SurfaceSim_Test::aBoardNotUsedHereIsNotMissing`, `::aBoardGoneForAMonthIsNotMissing`, `HazardArming_Test::aKillOnABoardNotUsedHereRefusesArming`.
- **Dev: Spotlight no longer offers an old build** (the owner's ask, 2026-12-26: "spotlight keeps catching them"): `make rc`, `make bench-rc`, `make dmg` and `package-local.sh` keep the app they replace in `qlcconsole-prev.noindex/`, named by its build, instead of a `.prev` beside it. Spotlight skips a `.noindex` folder. Still one generation, and the older one goes only once the new app is in place.
- **Dev: a quick check no longer misses the plot's tests** (2026-12-26): `--quick` and `--strict` pick a test by the headers it includes, and passed over one written with its folder, as in `#include "monitor/monitorlayerspanel.h"`; a change of the Plot Layers panel ran without `plotorder_test`. `platforms/linux/quick-tests.sh --self-test` covers it, and the gate runs that.
- **Dev: the gate checks the pool watchdog and the AWS start and stop** (2026-12-25): `check-all.sh` runs `tools/poolwatch/poolwatch.py --self-test` and `platforms/macos/gate-ec2.sh --self-test` with the other process tools, so a change to either can no longer pass a gate untested.
- **0.7: the Simple Desk is over everything but safety** (his ask, 2026-12-23: "Simple desk should be the highest precedence"): with a cue picked in Design, the curtain on U4:1 set to full on the Simple Desk moved neither the output nor the Rig Overview, because the pick's hold on machinery sat over it and the pictures drew the cue. A channel held there now beats cues, effects, previews, Park and the curtain hold until it is let go of, on stage and in the plot, the Rig Overview and the Lighting Studio; the Grand Master and Blackout still work on it, and STOP ALL lets go of all of it (pan and tilt too, left where they point) and stops the desk's playbacks. **In Operate it shows what goes out and takes no changes**; going into Operate lets go of all it held and says how many. The footer says **Simple Desk Holds N**, lists them and lets go in one click; a curtain let go of stays where it is unless a cue is running it; another show starts with nothing held. **A hazard says where it stands** beside each fader and the fixture's name (**SAFE** in green with hashes, **ARMED** or **HOLD DOWN** in amber, **ACTIVE** in red). Its faders work by hand only in Rehearsal and only while it is armed (a burst: while its Hazard hold is down), after a warning that the real unit will fire; anything that closes it takes the level away for good, and **Off** turns one off until a GO fires it again. A laser with no class in its definition is locked like the rest. Fixture Properties' **Laser class** list says that 3a and IIIa, as on older US labels, are 3R. The desk opens in the **fixture view** (whole fixtures side by side; the pages by address are one click away, and the choice is kept), with a scroll bar that stays on screen: macOS hid it, so nothing said there was more to the right. Help: *Simple Desk wins*.
- **0.7: a curtain pulled by hand** (the owner, 2026-12-23: the main drape is moved "by hand for most cases"): Fixture Properties' **Moved by** says a motor or a person at a crew station. By a person, the cue that moves it calls the move by itself (*Main drape: pull open*) on that station's phone and the Run tab, and it reads *called open* until somebody presses **Done** on either; GO never waits. Show Review's **FIX-31** names one with nobody to call. A held curtain moved in a sub-cue now names that sub-cue. Help: fixture-manager.md "A curtain pulled by hand". `TrackBack_Test::aCurtainPulledByHandIsCalledUntilDone`, `CueRunner_Test::aCurtainPulledByHandHasADoneButton`, `WebAccess_Test::aCrewPhoneSaysTheCurtainIsDone`. On a small crew phone **Standing by** stays on the screen however many moves wait for their Done. The printed sheet for a crew station's phone lists its pulls too, and like the cue sheet it has the whole show whatever cue is on.
- **0.7: Lock Out Hazards, a master switch at the board** (his ask, 2026-12-23): in the Run tab's Hazards box and on a key of its own (Control Surfaces ▸ Hazards, **Hazard lockout**). Every hazard goes off, and nothing arms, holds or fires one, a cue, a phone, a board or the Simple Desk, until it is unlocked here; it stays on over a restart, and unlocked everything is disarmed. Help: *Hazards and arming*.
- **0.7 (safety): Blind no longer keeps a hazard on.** Blind freezes the last frame on the rig, and a hazard its cue had on stayed on in it, where Hazard kill, disarming or letting go of the hold could not stop it. It now goes off as Blind begins.
- **0.7: hazards are marked in the fixture definition, by channel and value** (his ask 2026-12-23: "designation of hazardous fixtures in the FD based on CHANNEL+ RANGE"; docs/design/HAZARD_MARKS.md): the Fixture Editor's new **Hazard** tab says what the fixture is, its laser class, and for each channel the values at which it can cause output: drag the red range, right-click for another, type exact numbers, answer whether it is off at 0, **Confirm All**. A channel nobody has confirmed counts as dangerous at every value. The definition decides: **Behaves as** in Fixture Properties can only make a unit more hazardous, and **a laser whose definition gives no class is a hazard**, dark until armed (all the bundled ones, until their class is set; class 1 to 2M in the definition stays a light). A hazard takes only its cue's own levels, so an effect, **Laser Pattern Chase** included, no longer drives a laser with no class, armed or not. A show's own copy of a definition and this computer's: the stricter counts. A stop, a kill and a disarmed hazard send each channel the value its definition says is off, 0 as before when it doesn't say. Show Review: **FIX-21** is now a unit set to less than its definition allows, **FIX-27** channels nobody has marked, **FIX-28** a hazard with no known off value. 0.6 opens a marked definition and keeps a show's hazards as hazards. Help: fixture-manager.md "Marking what is dangerous". `HazardMarks_Test`, `HazardArming_Test::offIsWhatItsDefinitionSays`, `ShowEmbedding_Test::theStricterCopyOfAHazardCounts`, `FixtureEditorCheck_Test::theHazardTabAsksAndConfirms`, `::theHazardBarIsDragged`.
- **0.7: cues and layers that fire a hazard say so on their row** (his ask 2026-12-23: "how is that indicated on the cue?"): a red **H** and the spotters it needs (*H Spotter 1 + Spotter 2*), or *H no spotter* when it can never fire; the tooltip names the hazard and the reason. `ShowTreeView_Test::aHazardsCueAndLayerNameItsSpotters`.
- **0.7: every other remote's status on the Run tab** (his ask 2026-12-23: "and any other remote control status as well during the run"): a **Remotes** row under the hazards with a chip for each control surface, game controller and crew station, the phone Run page (with Companion) and the focus remote: **HERE**, **STANDING BY**, **NOT HERE** or **DROPPED** (red for a surface or controller, amber for a phone). Hidden while the show has none; it never holds GO. `InputDeviceNotices_Test::theRunTabsRemotesSayWhatDropped`, `HazardArmingShow_Test::theRunTabShowsTheStandbyCall`.
- **0.7: each spotter's status on the Run tab** (his ask 2026-12-23: "run tab SHOULD show spotter status"): one row in the Hazards box with a chip a spotter (**SAFE**, **ARMED**, **ACTIVE**, **NO PHONE**, and **DROPPED** in red when a phone that was there goes), and a hazard one of two has armed reads *DISARMED — Spotter 1 armed, waiting for Spotter 2*. What the next cue can't fire, and whom it waits for, is said before the GO. A hazard that is out reads **ACTIVE** (was *OUT NOW*). `HazardArmingShow_Test::theRunTabShowsTheStandbyCall`.
- **0.7: Show Settings ▸ Hazards is two sections, Spotters and Hazards** (his ask 2026-12-23: "a spotters section .. and a hazards section that assigns spotters"): each spotter's row shows their hazards and gives or takes one there, with their phone, **QR**, **Rename** and **Remove** beside it; each hazard's row ticks its spotters. Hazard types fold away until one is set. **Show Settings opens within the screen on every page** (on his Mac it was taller than the screen, its title bar off the top). `DeskSetup_Test::theShowSettingsHazardsTabGivesEachHazardItsSpotters`, `::showSettingsOpensWithinTheScreen`.
- **0.7: play the hits of the cue you're viewing from its page or a board key** (the owner's ask 2026-12-23: "do we have standard buttons to fire the hits?", "potentially drop ?"): a new board job, **Fire Hit**, held for H1, the next press H2, over the cue as a preview in Design (no machinery, no hazards) and for real after a GO and in Operate. Any board can have it from its map (the X-Touch's DROP has a hit of its own: see the hit buttons above). A cue's page has a **HITS** row in Design, a button per hit, held to play.
- **0.7: Show Review names fixtures on an older definition, and what updating changes** (the owner's question 2026-12-23, about the owner's LM70s: "Is this flagged somewhere so that I'll see it?"): **FIX-03** says which fixtures, which channels change in plain words ("Speed: now slow to fast, was fast to slow"; "Intensity: full is now 134, was 255"), and which channel modifier isn't needed any more. Definition Updates and the show's differences no longer call an update safe when a channel's direction or ranges change: they list the channel and the cues that use it, and ask first. `FixtureDefUpdates_Test::aChannelThatMeansSomethingElseIsSaidFirst`, `::showReviewNamesAnOlderDefinitionInUse`.
- **0.7: dropping groups in Plot Layers** (the owner's ask 2026-12-23: "if I drag F1-Leds on to F1 .. it doesn't do anything"): what is already on a locked layer can be filed into that layer's groups; lights mounted on a riser stay in the group they are dropped on, still mounted, and after the show is opened again; a drop that is refused says why where it was dropped, and undo takes the filing back. A light dragged out from under a fixture group leaves that group (asking first, with the cues named, when any use it), and the group stays listed where most of its lights are. The collapse button on each layer is gone: **Option-click** the arrow opens or closes everything in a row. Help: lighting-studio.md. `Monitor_Test::mountedLightsAreFiledInAGroup`, `::aLightDraggedOutOfAFixtureGroupLeavesIt`, `::anAltClickOnTheArrowOpensTheWholeBranch`.
- **0.7: the order in Plot Layers decides what the plot draws on top** (the owner's ask 2026-12-23: "the ordering of plot layers .. and then the ordering in the layer .. all should count"): seen from above, the top of the list is on top, for the layers and for the groups and things in each, and a click takes what is on top. Drag a row to the line between two others (in a locked layer too), or use the arrows for a layer; one undo step. What hangs on something draws over it, and what nobody ordered goes by kind, lights over trusses over decks. A selected light comes to the front while it is selected. Front, Side and the Rig Overview draw as before. A show from before opens looking the same, with **Draw the Plot in This Order** above the list; that or any drag starts it, with the layers in the order they were left. 0.6 opens the show and drops the order when it saves (`<DrawOrder>`). Dropping a light on the line beside a truss's row no longer hangs it on the truss, and a dragged layer goes where it is dropped instead of trading places. Help: lighting-studio.md "What draws on top". `PlotOrder_Test`.
- **0.7: a line between two rows in Plot Layers always means between them** (the owner's "goes into the group even when the line is between the group and tw1" and "I can't move TW1 down", 2026-12-23): beside a closed fixture group too, inside a fountain and in a locked layer. Only a drop on the group's own row adds to it. A folder you drag stays closed, and an open group stays open.
- **0.7: ⌘Z takes back any group change** (the owner's "moving a fixture into a group can't be undone with cmd z", 2026-12-23): lights put in or taken out of a fixture group or a Stage Group, by a drag in Plot Layers or from a menu, are one undo step each, and ⌘Z and ⇧⌘Z work with the keys in Plot Layers or the Inventory as well as on the plot. Groups made as a show opens are numbered in a fixed order, so trusses nobody ordered keep their place. `PlotOrder_Test::oneUndoPerGroupChange`.
- **0.7: a hit set to run once plays to its end on a tap** of a Momentary key (his yes 2026-12-23). A hit that reaches a hazard, a laser, fog or machinery still stops the moment you let go.
- **0.7: a cue's hits have numbers, 1.1.2.H1** (his ask 2026-12-23: "we need nomenclature for this .. 1.1.2.A .. or H1 or something", then "we can remove Hits as a submenu"): a hit under a cue is **1.1.2.H1**, the next **H2**, and sits straight under its cue in the Show Tree with no Hits row between. The Run tab's buttons, Sub GO, the pad, the phone page and the cue sheet say *H1 Ahhh*. A number stays with its hit when others are deleted or the order changes (his pick); **Renumber Hits** on a hit's right-click closes the gaps. Typed: `1.1.2.H1`, `hit H1`, `delete H2`, `renumber 1.1.2.H3 to H1`. A list's hits sit straight under the list; hits outside a cue go by their names. The numbers are saved in the show; 0.6 plays such a show the same and drops them when it saves. Help: show-tree.md "Hits". `ShowTree_Test::aCuesHitsAreNumbered`, `::hitNumbersAreSavedAndRead`, `::hitsByNumberOnTheCommandLine`, `ShowTreeView_Test::hitsLiveUnderTheirPlace`.
- **0.7: list only the cues that need work in the Show Tree** (the owner's ask 2026-12-23: "we do need a filter for the tree that shows cue's in that state"): **Needs Work**, beside Search this tree, has the number of tagged cues and lists only those, under their songs, with an orange-edged bar that says so, **▲ ▼** to step through them and **Show All**. A cue whose tag you clear stays in its place until the filter goes off; a search looks in the tagged cues only. `ShowTreeSearch_Test::needsWorkListsOnlyTaggedCues`.
- **0.7: Show Review warns of a colour ring left on in the dark** (the owner's ask 2026-12-23: "should be a warning that needs to be accepted in the check"): **MOV-15** names lights whose dimmer is down in a cue while the ring round the lens still glows, which also keeps move in black from moving them. One warning per kind of light ("8 LED Movinghead+Circle"), with the single lights and the dark cues inside the row; fix it, or mark it **Not a Problem** once for all of them. It comes back when a light, the ring's colour or the cue that turns it on changes. A long finding's row shows all of its text, **How to fix** included, where the end was cut off. The course shows left the four truss spots' rings on in 1.0.6 Dance Break and Slow Dance: their ring channel is now HTP with Can fade off in every course show (and in `derive-classroom-rig.py`), so the rings go out, and 1.0.8 Button's ring goes straight from white to red. **Before the House Opens** now says to fix each open warning or mark it Not a Problem. Help: show-review.md. `ShowReview_Test::mov15`, `::mov15Held`, `ShowReviewPanel_Test::aKindIsOneWarningWithItsLightsInside`.
- **0.7: two kinds of group, and no more Sets** (his pick 2026-12-22: "should all 3 of these groups exist .. or is there reason to collapse?"): a **Stage Group** says where things are and a cue can pick it (its lights only, never a flame, hazer, relay or motor beside them, following the plot); a **fixture group** is every other lighting pick, and one made of other groups keeps up with them (**Keep up with changes to SL, SR**, on by default). The Library lists **Fixture Groups** and **Stage Groups** apart; *Make Set…* is **New Fixture Group from Selection…**, and older shows' sets play as they did and **Turn into a Fixture Group**. **Layer Tools ▸ Make This Layer One Fixture Group** collapses a layer of separate picks. On the plot, **Group ▸** offers **New Stage Group (Move Together)** and **New Fixture Group (Light Together)…**, greying the first with the reason when the lights are in different places. A plot edit that would change a cue asks first: change the cues, keep their old lights, or cancel. *Studio Groups* are Stage Groups too: **Edit in Studio…** on one, and lights join or leave it without moving. Taking lights out of a fixture group asks first and names the cues; adding some says which change, with **Undo**. **Effects run across** on a fixture group: *The stage, from the front*, *The stage, from above* or *This group's own grid*. `StudioEdit_Test::aStageGroupIsEditedInTheStudio`, `ContextMenus_Test::editingAGroupSaysWhichCuesChange`, `::effectsRunAcrossTheStageOrItsGrid`, `ShowTree_Test::aStageGroupInACueIsItsLightsOnly`, `StudioEdit_Test::theGroupMenuOffersTheRightKind`, `StudioEdit_Test::aPlotEditAsksBeforeItChangesACue`, `ShowTreeView_Test::anOldSetAndALayerBecomeAFixtureGroup`.
- **0.7: the Patch dialog patches a WLED driven by DDP** (leftover of DDP, 2026-12-23): it gives a DDP pixel WLED a run of free universes of its own from channel 1, however many its LEDs take (no CONFLICT for a run past 512), says where they go ("universes 4-6 → 10.0.0.53 as DDP") and Apply aims each through the DDP output at its place in the run, one undo with the rest. Connections no longer calls a DDP device "not heard from" (DDP is one way: it can't answer), nor counts it as silent. `WledPixels_Test::thePatchDialogGivesADdpWledItsOwnRunOfUniversesOutAsDdp`.
- **0.7: cues you fire yourself show on the Timeline** (his ask 2026-12-22: "how do I denote cue'd things on timeline vs things that fire because of the timeline"): on a cue list's clip a cue with no time is a rounded **GO** pill (*GO 1.0.3 Bows*) between its neighbours in cue order, where only a count said it was there; timed cues keep their ticks. Close together they share one (*GO ×3*). The pill has no time and fires nothing. `CueListClip_Test::goCuesStandBetweenTheirNeighbours`.
- **0.7: View ▾ on the Timeline** (his ask, 2026-12-22: the Rig button at the far right of the viewer's bar went unseen on a wide window; "a view menu on the timeline that lets you pick video, rig, etc."): **View** beside **Edit** on the Timeline's toolbar ticks and turns on or off **Video** (the viewer, also on a show with no video), **Rig** (the rig beside it) and **Functions List** (the list left of the tracks; kept per computer). Help: shows.md "The View menu". `TimelineViewer_Test::theViewMenuTurnsEachPartOnAndOff`.
- **0.7: a layer its fader can't move is lit on the X-Touch, and says why** (his ask 2026-12-22: a curtain layer's strip was dark, "I don't want users to think something is broke"): in Show Tree and Build mode such a layer's scribble strip is magenta, so its name reads, with the reason under it: *NoDim* (no dimmer or colour, as a curtain), *NoFdr* (a scene's or an effect's row in Build) or *LetGo* (released in this cue), on every Mackie display. It was off with *--*; only a strip with no layer is dark now. Help: control-surfaces.md "What a strip's colour and lower line say". `SurfaceSim_Test::aLayerWithNothingToRideIsLitAndSaysWhy`.
- **0.7: a QLC+ show saved as .qlcc says what changed** (his ask 2026-12-22: "let the user know .. perhaps even a onetime walk thru"; docs/design/QLC_CONVERSION.md): in Classic QLC+, saving a .qxw as a .qlcc says the .qxw stays as it was and offers **Switch to the qlcconsole View**. The first switch on a computer shows five short steps, each opening the tab it is about: the show and the fixture definitions the file carries, the renamed tabs, the fixture group's new icon beside the old one, where cue lists live, and Run. **Skip** ends them; **Show What Changed** on the Help's Coming from QLC+ 4 page brings them back. `AppViews_Test::savingAQlcShowAsQlccOffersTheConsoleView`, `::theConversionTourShowsOnce`.
- **0.7: Locked and Mounted, one rule for the whole Lighting Studio** (his ask 2026-12-22: "locking is inconsistent"): **Locked** means it can't move, **Mounted** means it goes where its feature goes. A mounted light isn't dragged off on the plot; it is moved in its feature's editor (which works while the feature is locked) or let go with **Unmount**, for any kind of mount. A group's **Lock** / **Unlock** is on its right-click menu in Plot layers and locks or unlocks everything in it, at every level; its row shows a padlock, or *1 of 2 locked*. A 0.6 show's locked group opens with each thing in it locked. Help: lighting-studio.md "Locks". `MonitorProperties_Test::aGroupsLockIsItsMembers`, `Monitor_Test::aFountainsFlameUnlocksWhereItShowsLocked`, `::studioTrussDragWorksWhileTheTrussIsLocked`.
- **0.7: a fixture group mounts on a feature in one step**: **Mount on ▸** (now with **Fountain**) on its row in Plot layers, or on several picked lights; lights already on something else ask first. The row says *· on Fountain SR*. `Monitor_Test::aFixtureGroupMountsLocksAndCopiesAsOne`.
- **0.7: copy and paste brings the lights** on decks, towers, booms and whole fountains too, not only trusses, with the fixture groups they make up; one undo. **Align** and **Distribute** slide mounted lights along what they are on, and name one that can't reach. `Monitor_Test::mountedLightsAlignAlongTheirOwnFeature`.
- **0.7: Stage Groups** (his pick 2026-12-22): the groups made in Plot layers have a name and an icon of their own, a teal folder with what is in it (a truss, tower, boom, scenery or fountain; the riser when mixed). A fixture group looks the same everywhere: a yellow folder with its kind of light on it, or QLC+'s own box in the Classic QLC+ view.
- **0.7: lock a show's connections and fixtures** (his ask 2026-12-22: "want to prevent mistake edits"): **Lock** in the Fixtures toolbar and at the top right of Connections holds both tabs in Design as Operate does, with an **Unlock** button in the bar (the show's PIN, if it has one). A patch change that starts anywhere else (the Lighting Studio, Show Review, an import) asks **Unlock and Change** first; the web page's connection settings are refused. Cues, positions, playback, output and boards reconnecting are not held, and Fixture Properties, Test, Reset, Export, Locate and Rescan still work. Saved in the show (`<Operate LockPatch="1"/>`), handouts included; an older build opens it unlocked. Help: fixture-manager.md "Lock". `ShowOperate_Test::thePatchLockIsSavedOnlyWhenOn`, `ConfigImport_Test::aLockedShowRefusesIt`, `FixtureManager_Test::theShowsLockHoldsInDesign`, `ConnectionsTree_Test::theShowsLockHoldsInDesign`, `AppViews_Test::aLockedShowAsksBeforePatchChanges`, `Monitor_Test::undoingPastTheShowsLockAsks`.
- **0.7: the stage's lines are in Show ▸ Stage Lines, and a number line can be added to the stage** (his ask, 2026-12-22: "the layers are what we add .. the Show is what we already have for any stage"): the plot's footer **Show ▸ Stage Lines ▸** holds the centre cross (was *Stage Centre Lines*), centre line, curtain line, number line and upstage line, and the Rig Overview's **Show** has the same lines. None of them is on a layer any more: no layer's eye or lock touches them, and each keeps its own lock. The **apron** is real deck, so it stays in Plot Layers, on the main deck's layer. A show from 0.6 opens looking the same, one with its lines filed under a layer of its own ("Fly") included; the old Stage layer goes if nothing else is on it. **Add ▸ Add Scenery ▸ Number Line…** lays a real number line on the floor, for a show choir: an object on the layer you pick, with its length, how far apart its marks are, and where it is; the Rig Overview draws it on the deck. **In 0.6** such a show opens and plays, without the added number line, and saving it there drops the line; the stage's own lines come back on a layer 0.6 makes for them. Help: lighting-studio.md "Stage marks", "A number line on the floor". **In the Rig Overview what stands in front of a stage line covers it now** (his ask: "stage lines are visible thru features"): a tower, scenery or a curtain hides it, the covered part drawn faint and its labels still readable; **Show ▸ Stage Lines ▸ Show Through Towers and Scenery** has them over everything, as before. An added number line is covered like anything else on the floor. **The number line on Auto is never at or behind the curtain line or a proscenium** (his show: risers behind the drape were taken for the stage): it goes 1' in front of them, and one placed by hand stays put. Where a target stands is read from that line, so its US/DS distance changes with it in such a show (Soloist DS in the course's: "DS 1' 1"" is now "US 3' 3""). `MonitorProperties_Test::theAutoNumberLineIsInFrontOfTheCurtain`, `Monitor_Test::theRigCoversTheStageLines`, `MonitorProperties_Test::stageLinesAreOnNoLayer`, `::stagePiecesComeOffTheirOldLayer`, `::aNumberLineCanBeAdded`, `Monitor_Test::stagePiecesAreObjectsOnThePlot`, `::aNumberLineIsAddedToTheStage`.
- **0.7: Link and Loop: a cue can go on to another cue, or play some cues again** (console parity G4, his OK 2026-12-21; docs/design/CUE_LINK_LOOP.md): under **Next cue plays on** a cue has **Then**: *Next cue*, **Go to cue** (a link, as an Eos cue's Link) or **Loop from cue**, the cues from there to this one **N times** or **until GO**. A pre-show loop goes round by itself on Auto-follow, and one GO at any of its cues starts the show. Typed: `link 12`, `loop 3`, `loop 1 thru 5`, `loop off`. Back returns to the cue a link came from; the tree marks **→ 12** and **↺ from 1 until GO**, and the Run tab says which time round it is. A hazard in a loop fires the first time through only. Show Review's **CUE-19** names a cue that stops a loop by waiting for GO. The Eos import brings a cue's Link. Folded in **More Cue Settings** at Student and Standard. An older build plays the list straight through
- **0.7: fade curves, and a delay for one look** (console parity G3, his yes 2026-12-21; docs/design/PLAYBACK_TIMING_DESIGN.md P2): a cue's **Fade curve** (Straight, Smooth, Ease in, Ease out) shapes its fade in and out; it is under **More Cue Settings** at Standard. Any look's row, not only an effect's, has **⋯ ▸ Fade In / Out**: With the Cue's Fades, At Once, **Own Times…**, **Delay…** (how long it waits after GO: the light, then the colour) and **Fade Curve ▸**; the row says what is set, it stays when the palette is changed and tracks with the look. In Build, a look's **More Fade Settings** has the delay and the curve. Typed: `curve smooth`, `Towers colour Blue fade 4 delay 2 curve smooth`, `Towers colour delay 0`. Every existing show fades straight with no delay, as before, and saves the same file. Help: show-tree.md "Fade curves and delays", build.md. `FadeChannel_Test::aCurveShapesTheFadeAndLandsOnItsLevel`, `GenericFader_Test::aFadeOutFollowsItsCurve`, `Scene_Test::aLookWaitsThenFadesOnItsCurve`, `EffectInstance_Test::anEffectWaitsThenComesInOnItsCurve`, `ShowTree_Test::aLookHasItsOwnDelayAndCurve`, `OperationRegistry_Test::lookTimingByWords`, `ShowTreeView_Test::aLooksDelayAndCurveFromItsMenu`, `LookEditor_Test::fadeSettingsAreBehindTheirFold`.
- **0.7: Step Between, a chase through colour palettes** (console parity G2, the depth plan): select two or more colour palettes in the Library ▸ right-click **Step Between**, and the layer selected in the tree steps through them in order, a second each, each light a step on from the next (a new **Palette Steps** effect, any number of colours). Dropping a second colour on a layer that has one offers **Step between Red and Blue?** in the hint. Typed: `Towers step Red Blue Amber [fade | wave] [time 2] [spread 0]`. On the layer page the effect shows **How** (Step, Fade, Wave), **Step Time** and **Spread**; **Fade**, **Order** (As Placed, Back and Forth, Shuffle) and **Direction** wait under **More Effect Settings (N) ▸** at Student and Standard (open at Advanced), the first use of the fold for effects: an effect script marks such a setting `tune: true`. Help: effects.md "Step Between". `EffectInstance_Test::paletteStepsStepThroughEveryColour`, `ShowTree_Test::commandLineStepsBetweenColours`, `ShowTreeView_Test::stepBetweenFromTheLibraryAndTheDropOffer`.
- **0.7: seven more things to type in the Show Tree** (his ask 2026-12-21, after song rename: "start an agent for any similar gaps"): `delete` (the selected layer or cue, `delete 3 thru 5`, `delete layer Towers`), `renumber 3 to 5` and `move 3 after 7`, `fade 3 2 thru 6` (and `hold`, `track`, `block`, `cueonly`, `default` with cues named after them), `note Wait for the bow` and `needswork`, `add USTs to Towers` and `remove USTs from Towers` for a layer's groups, `renumber song`, and `timecode 00:01:23:10` and `called at 1:02.5`. Each is one undo step and does what the mouse does; Tab completes them and `help` has examples. Help: show-tree.md "The command line".
- **0.7: rename a song by typing, and names without quotes** (his asks 2026-12-21: "how does one rename a song?", "quotes should be optional unless needed"): in the Show Tree's command line `section rename New name` renames the song selected (its row, or a cue in it) and `section Old rename New` any song of the list; `list … rename …` does the same for a cue list, `cue 2 rename …` for a cue, and `rename …` (or `name …`) for whatever is selected. Names with spaces need no quotes in any command (`cue + Big chorus block`, `sub Slow sweep follow 0.5`, `hit Side slam in Stings`, `palette colour Amber 2 #ffb000`, `set Side towers SL SR`); where the words could be more than a name (`cue 2 dup`, `hit Cut in the dark`) nothing runs and the line says what to type in quotes. Lines typed with quotes do what they did.
- **0.7: a show moves between desks without warnings** (his ask, 2026-12-21: "files are portable between desks that have different configs locally"): a board, game controller or MIDI device kept in the show that this computer has never had is the other desk's, not missing here: no *not connected* notice, no footer entry, no red surfaces chip, whatever the show gives it. **Control ▸ Control Surfaces… ▸ Boards** lists it as *Not plugged in here* and Connections ▸ Devices says *another desk's or venue's — not used here, kept for it*; the show keeps its patch unchanged for that desk. Once it has been connected here it is missing when it is gone, as before. A touring computer: a board it has only had while one venue was applied is that venue's own, missing there and not at another venue or with none; one it has had with no venue or at two venues goes everywhere with it. Which devices a computer has had, and at which venues, is kept in its settings. And a board is known by its USB vendor and product ID (saved with its patch), so on a computer whose system names its port otherwise (macOS *APC40 mkII*, Linux *APC40 mkII MIDI 1*, Windows *2- APC40 mkII*) it takes the universe the show kept for it, triggers and all; with no USB ID on one side, a drawn board by its model. Help: control-surfaces.md "Unplugged boards", connections.md "Controllers and MIDI devices coming and going". `SurfaceSim_Test::anotherDesksBoardIsNotMissingHere`, `::anyDevicePatchedHereIsSeenHere`, `::aVenuesOwnBoardIsNotMissingAtAnotherVenue`, `::aBoardIsKnownByItsUsbIdUnderAnotherPortName`, `Midi_Test::usbIdText`, `InputDeviceNotices_Test::anotherDesksDeviceIsNotSaid`.
- **0.7: gels and whites by temperature** (console parity G1, his yes 2026-12-21): the colour page's new **Gel or K** field takes a gel number or a white (`L201`, `Lee 201`, `R80`, `G480`, `E201`, `3200K`), and **Swatch Book…** shows Lee, Rosco, GAM and Rosco E-Colour+ (about 950 gels, from the MIT `lighting_filters` dataset) and whites from 2700 K to 6500 K. The look is named after the gel and remembers it; each light makes it with its own LEDs (an RGBA par's amber for 3200 K, an RGBW par's white for daylight, lime, cyan and indigo where a head has them), as bright as it can. On the Show Tree command line: `Specials colour L201`, `Front colour 3200K`. A look without a gel plays as before. Help: build.md "Gels and whites by temperature", show-tree.md. `ColourMatch_Test` (13), `ShowTree_Test::colourGelsAndWhitesTypedByNumber`.
- **0.7: Test orientation aims level at centre stage** (his ask 2026-12-21: "we have 90 to audience .. we need also 90 to center stage so we can set rotation authoritatively"): Fixture Properties ▸ Aim & Beam ▸ Calibrate ▸ **Test orientation** has **Aim at centre stage (level)** beside **Aim at 0° (stage front)**: the head goes level, at its own height, toward the middle of the stage, through the same solver as an Aim look. A second bearing, so a facing or pan invert that only looks right downstage shows up. Help: lighting-studio.md "Testing which way it points". `Monitor_Test::testOrientationAimsLevelAtCentreStage`.
- **0.7: Operate leaves you on the tab you are on** (his ask 2026-12-22: "not sure why we should change at all"): switching to Operate or Rehearsal went to the Run tab from every tab but the Virtual Console and the Timeline; now no tab changes. After a crash, where only the Run tab offers the cue the show was on, another tab in front gets a line above the tabs with **Go to Run**. `AppViews_Test::operateStaysOnTheTabInFront`, `Autosave_Test::afterACrashOperatePointsToTheRunTab`.
- **0.7: Replay a cue, a layer or a hit while editing** (his ask, 2026-12-23: "right click replay would be nice as well .. backs up to the end of the last cue and plays this one"): **Replay** (**⌘R**) beside Play on the cue's and the layer's page and in the Workbench, and in the right-click menu of a cue and a hit; a layer's has **Replay This Layer**. The stage goes back to the end of the cue before, tracking included, then what is picked plays with its fades, curves, waits, transitions and effects from their start; a layer alone with the rest of its cue up. A preview throughout: no list steps, the machinery and the hazards stay held, and it is greyed in Operate. Help: show-tree.md. `ShowPlayback_Test::replayPlaysTheCueAgainFromTheEndOfTheOneBefore`, `::replayPlaysOneLayerWithTheRestUp`, `::replayStartsAnEffectOver`, `::replayPlaysALooksWaitAndTheCuesCurve`, `::replayComesFromTheLastSubCueAndPastASkippedOne`, `::replayEndsWhenSomethingElseTakesThePreview`, `::replaySaysWhenThereIsNothingToReplay`, `ShowTreeWorkbench_Test::replayIsOnThePagesTheMenusAndTheWorkbench`.
- **0.7: a board's Update Cue key pressed alone is Replay** (his ask, 2026-12-24: "replace is not lit for replay"): in Design the X-Touch's **REPLACE** (the P1-M's **FF**) plays the cue you are editing again, and is lit while there is one to replay. **SHIFT + REPLACE** is still Update Cue. No key changes its job. `DeskJobs_Test::theRecordKeyKeepsTheBoardsTurnsInDesignOnly`, `ShowTreeWorkbench_Test::replayIsOnThePagesTheMenusAndTheWorkbench`.
- **0.7: a change replays by itself** (his ask, 2026-12-23: "when adjusting it refire once change has stopped"): half a second after an effect that ends (Once, or N times) was last changed in Design, it plays again from its start over the cue as it stands; a new fade time, delay or curve replays the cue. A looping effect is never started again. The same from an X-Touch fader on the Effect level: a wave that had finished started over at every step of its rate, and now plays once, when the fader stops (`ShowTreeView_Test::aBoardsFaderReplaysItsEffectOnceItStops`). Off with **Replay After a Change** in the arrow on Replay. `ShowPlayback_Test::aChangeReplaysOnceItStops`.
- **0.7: Replay on a board**: the **Update Cue** key pressed alone, in Design, replays the cue you are editing (the X-Touch's **REPLACE**, the P1-M's **FF**, the APC mini mk2's **Scene 5**). With Shift it still updates the cue. That press did nothing before, so no key loses a job and nothing is set up again. `DeskJobs_Test::theRecordKeyKeepsTheBoardsTurnsInDesignOnly`.
- **0.7: Connections has a search, and By universe sorts by any column** (his ask, 2026-12-21: "Connections needs a search bar like the rest do .. also columns should be sortable .. specifically IP"): a **Search connections…** box above the Devices list (**⌘F**), as Fixtures has, shows only the rows with the words, in the wiring and By universe (a node by its name or IP, a universe, an interface or a protocol by its name; **Carries** only counts, so it isn't searched; a match shows with what is under it; branches open to it and close again when cleared), through the list's live updates. By universe, a click on a column's header sorts the universes by it, again the other way, a third time back to number order; **Target** sorts by IP as a number (.9 before .211), a universe with nothing there last; remembered. Help: connections.md "Sort by a column", "Search". `ConnectionsTree_Test::searchHidesWhatDoesNotMatch`, `::searchFindsADeviceInTheWiring`, `::searchReadsNamesNotCounts`, `::byUniverseSortsByIpAsNumbers`, `::byUniverseSortsAndSearchesTheColumnsOnScreen`, `::byUniverseSortKeepsThePickAndHoldsThroughARebuild`.
- **0.7: the cue page at Standard keeps its lights in reach** (the depth plan, decided 2026-12-19: Use it first, Tune it folded, UX-86): at the Standard level the cue page's **Edit** tab is number and name, **Layers** and cue looks, **Fade in**, **Fade out** and **Next cue plays on**, then one closed **More Cue Settings (N) ▸** row for text colour, reuse, blocking, controls here and the hit override, as at Student; **Timing** stays its own tab. **Advanced** shows the page as built. Closed, the fold counts what this cue sets there (**More Cue Settings (2) ▸**; nothing set, no number, at Student too), each such row's name is marked **●**, and a right-click on it offers **Reset to Default** (text colour, blocking, override, Skip, Fast, Don't move in black; one undo step). And a show saved at Student now opens with the Student cue page and stage pane at once (they came only after a level change). Help: show-tree.md. `ShowTreeView_Test::theStudentCuePageIsNameLightsTiming`, `::theFoldCountsWhatTheCueSets`, `Levels_Test::aShowSavedAtStudentOpensWithItsStudentPages`.
- **0.7: the video and the rig together on the Timeline** (his ask, 2026-12-20: "in timeline .. can we show both the video and the rig view?"): **Rig** on the viewer's bar puts the Rig Overview's live picture to the right of the video, above the tracks, side by side (drag the bar between them); **View** (45°, Top, Front), **Fit** and **Rig Overview ⇱** under it, **×** hides it. A show with no video: a track's right-click ▸ **Show Rig Above the Tracks**. The viewer in its own window leaves the rig in the tab. Saved with the show (on show, width). Drawn only while seen. Help: shows.md "The rig beside the viewer". `TimelineViewer_Test::theRigSitsBesideTheViewer`, `::theRigWithoutTheViewer`, `::theRigIsSavedWithTheShow`.
- **0.7: Mirror Ball, a new effect** (his ask 2026-12-20): the set shows what a turning mirror ball would throw onto it. Spots sweep across the step faces and risers, the fences, the tower bars and the washes as one picture, each light (each pixel) lit by where it really stands in the plan and how high it is. The look's first colour is the spots, its second the background, its third a second spot colour; white on deep blue with none. Settings: Ball At (In Front, Overhead, Upstage), Direction (Stage Left, Stage Right, Up, Down), Speed (turns a minute), Spot Size, Spots, Softness, Twinkle, Background, Spot Colours (One, Two, Rainbow), Seed. Effect scripts with `effect.floorPlace` now also get each head's height (`floorZ`, and `z0`/`z1` in `_floorBox`). Help: effects.md "Mirror Ball". `SpreadEffects_Test::mirrorBallSpotsRunTheWayItTurns`, `::mirrorBallLightsTheRigWhereItStands`, and the step bars' tick cost.
- **0.7: four concert effects, and the effect browser's tabs by what an effect does** (his ask 2026-12-20, from a survey of 2025 tours, picked for the rig he has): **Matrix Zips** (Pixels): strobe flashes zip along the pixels and die away in a tail, or the whole run hits and fades, with a white core over the look's colour like a hybrid strobe. **Beam Shapes** (Movement): a line of beams, each arm of a two-arm light its own, makes a curtain, fan, tent, cross, scissors or wave in the air, and snaps between two on the beat. **Laser Pattern Chase** (Lasers): steps lasers through their own patterns on the beat; only the pattern channel is written, the hazard hold still applies (new `pattern` answer key and `"laser"` fixture type for scripts). **Step Climb** (Pixels): light climbs the steps a row at a time and drops back. The browser's tabs are now Color, Intensity, Pixels, Movement, Beam, Spread, Nature, Sound & MIDI, Lasers, RGB Matrix (the library in a tab of its own, out of Dimmer), Other and Tests (the test patterns, last), then WLED; an effect script can name its own with `effect.tab`. Help: effects.md, build.md "The effect browser". `EffectInstance_Test::matrixZipsRunAlongAndFade`, `::beamShapesOpenCloseAndMorph`, `::laserPatternChaseStepsThePatterns`, `::stepClimbClimbsTheSteps`, `::browserFilesEffectsByWhatTheyDo`.
- **0.7: the test effects stay out of the show's effect lists** (bench 12-22: Grid Probe was kept in a cue): the browser's Tests tab (Grid Probe, Step Test Pattern) shows only with **Show All Effects**, greyed with why; `EffectScriptCache::isTestEffect()` for anything that steps through effects (the board's jog). Laser Pattern Chase is offered only for a laser with a pattern channel (`FixtureRest::hasLaserPatterns`). `LookEditor_Test::testEffectsOnlyWithShowAll`.
- **0.7: hold updates for a show** (his ask, 2026-12-19: no updates during the lockout while the show is finalised and run): Settings → General → Software Update → **Hold updates for a show, from** *date* **to** *date*. Between the dates (both included) qlcconsole looks for no update at launch or at night, downloads none (**Install** and **Install updates automatically** included) and installs none, one downloaded before the hold included, at quit or by **Restart and Install**; the footer chip says *Update X held until …* and Software Update says until when. Help → Check for Updates… still shows what is out. Per computer. Help: updates.md "Hold updates for a show". `Updates_Test::showHoldStopsChecksDownloadsAndInstalls`.
- **0.7: heights from the stage deck, and house floors below it** (his ask 2026-12-19: "we measure from stage to rig, I don't want index 0 below that"; docs/design/HOUSE_FLOORS.md): 0 is the stage deck, as trims are measured. **Add ▸ Add Scenery ▸ House Floor…** draws a floor of the house that is not at the deck's height: a **flat floor**, a **raked floor** (a height at the front and the back) or a **pit**, each at its height from the deck (negative below it). Risers, people and marks in the house stand on its floor; beams past the stage edge land on it or on the face of the stage, in the Studio, the Rig Overview, a laser's scan window and Show Review; Set Mounting Height, a target's Z and a truss's height go below 0 as far as the lowest house floor. Show Review's audience check (PWR-09, PWR-10) takes the house floors as where the audience is (eyes under 10 ft (3 m) above the floor there). A show without one is unchanged. Help: lighting-studio.md "The house: floors below the stage deck". `MonitorProperties_Test::houseAreaFloorsAndStacking`, `::houseAreasRoundTrip`, `::platformsAndTargetsStandOnTheHouseFloor`, `::groundRayHitFindsDeckHouseAndWalls`, `ShowReview_Test::pwr09UsesTheHouseFloors`, `Monitor_Test::houseFloorsAreOnThePlot`.
- **0.7: Matrix Veins, a new matrix effect** (his ask 2026-12-19, from the crackling pink veins on a rock show's video walls): veins of lightning rise slowly up the pixels, a near layer of big bright veins with white-hot cores over a far layer of smaller, dimmer ones that rise more slowly, so the picture has depth; both sway as they climb, and the near veins come and go in stretches. The look's first colour is the near veins, its second the haze behind them, its third the far veins; hot pink on red with none. Settings: Speed (minus runs them the other way), Direction (up, down, left, right, up on a slant), Pattern (0, the default, gives each look's effect veins of its own, so no two uses look alike; 1–999 picks a pattern, the same number the same veins), Size, Width, Sway, Far veins, Haze, and the matrix effects' Scope and white settings. Effect scripts get `_seed`, their palette's id, for a pattern of their own. Help: effects.md "Matrix effects". `EffectInstance_Test::matrixVeinsRiseWithDepthAndHaze`, and the matrix effect checks (boxes and modes, repeatable, the look's colours, speed, stagger, time on eight boxes).
- **0.7: Rehearsal mode, between Design and Operate** (docs/design/REHEARSAL_MODE.md B, his pick 2026-12-15): the show runs for real as in Operate (the cue lists own the stage, boards, pads and the phone are live, the patch and setup stay locked) with the show's content open: **Play** in the Show Tree and the Workbench shows the cue in edit, Stop List takes one press, a double-click on the Run tab goes to that cue, leaving needs no PIN and Before the House Opens is not offered. The mode button's **▾** has Design, Rehearsal and Operate (**Ctrl+Alt+F12**); the Run tab's chip says **REHEARSAL** in its own colour. **N** on the Run tab writes a note on the live cue. Each list's run is kept, and **Keep Timing** makes it the list's calling times. Help: getting-started.md "Rehearsal mode". `Rehearse_Test::rehearsalModeIsOperateUnlocked`, `::rehearsalModeEndsAScoredRehearsal`, `::aRunInRehearsalModeBecomesTheTiming`.
- **0.7: Rehearse a cue list from the Run tab or the Show Tree** (REHEARSAL_MODE.md A): **Rehearse…** on the Run tab (or a list's right-click in the Show Tree) calls the list's cues on its own clock, with a 3-second count-in, at the times kept from a Rehearsal-mode run, typed in the cue's new **Called at** (Timing tab), or else its timecode; skipped and auto-follow cues are not called. Scored, held and reported as on the Shows tab. Help: shows.md "Rehearse a cue list". `Rehearse_Test::aListIsCalledFromItsOwnTiming`, `::aListRunsOnItsOwnClock`, `::aListSaysWhyItCannotStart`, `ShowTree_Test::calledAtRoundTripsInXml`.
- **0.7: Rehearse a list on the rig, and the notes from this rehearsal** (REHEARSAL_MODE.md): in Rehearsal mode the Rehearse start box has **Run on the rig** (ticked): each GO is scored and goes out for real, output and show control out not held, hazards still parked. After Rehearsal mode, **All Notes…** offers **This rehearsal**, the notes written while it ran, and the Run tab says how many. Help: shows.md "Rehearse a cue list", getting-started.md "Rehearsal mode". `Rehearse_Test::aListRunsOnTheRigInRehearsalMode`, `ShowNotes_Test::theNotesListFiltersToThisRehearsal`.
- **0.7: find and set up fixtures by RDM** (docs/design/RDM_DISCOVERY.md, his ask 2026-12-16): Connections ▸ right-click an Art-Net node, port or output universe ▸ **Find RDM Devices…** lists the node's ports (patched or not) and the units on each: maker and model, label, address and slots, mode, firmware, UID, with **Identify**, overlaps marked, and label, address and mode sent from the window (read back; a refusal says why), **Address Them** for a run of units, and **In the Show**: the fixture at each unit's address, confirmed once and then remembered in the show (`RdmUid`), a moved unit sent back to the show's address. Design only. Art-Net RDM now reaches unpatched ports, flushes the node's table first, reads tables of over 200 units, says which node and port answered and sends the spec's 56-byte TodRequest; the DMX USB Pro's mute is sent as an ordinary request (wired discovery). Help: connections.md "Find and set up fixtures by RDM". `RdmSession_Test` (17), `ArtNet_Test::rdmToAPortNeedsNoPatch`, `::rdmTodControlFlushBytes`, `::rdmTodInBlocksIsSaidOnce`, `::rdmRepliesNameThePatchedUniverse`, `::rdmTodAssemblyStaysBounded`, `::rdmNackTimerAndSetRepliesAreNotData`, `::rdmLabelsAndIdentifyParse`, `Fixture_Test::rdmUidRoundTripsOnlyWhenKnown`.
- **0.7: WLED pixels by DDP** (his ask 2026-12-16): a new connection, **Network (WLED pixels, DDP)**, for a WLED model patched as its LEDs, and a new **DDP** output (UDP 4048, WLED's own pixel protocol, also xLights/ESPixelStick/Falcon). The LEDs go as one run with no universes on the device: no start universe, DMX mode or gaps to set, a string of any length is one stream. In the show it still takes universes of its own, one after another from channel 1 with no gaps, each aimed at the WLED at the place in its run it holds; a frame goes once all of them have given it, in whole-LED packets, the last with PUSH so the string changes at once, and a held look goes once a second only. Add Fixture offers it for a WLED model only, with its two Pixels modes; Fix on Device asks only that it listens and starts at address 1; the footer finds universes that don't go out as DDP, or not at its place, and Give It Its Own Universe puts them right. Help: fixture-manager.md ▸ A WLED as its LEDs by DDP, connections.md ▸ DDP output. `Ddp_Test` (11), `WledPixels_Test::aDdpWledIsOneRunOfLedsWithNoGaps`, `::routingGivesADdpWledItsUniversesThroughTheDdpOutput`, `::fixOnDeviceForDdpAsksOnlyThatItListens`, `::addFixtureOffersDdpForAWledModelOnly`, `::aLookGoesOutAsOneDdpRunAcrossTwoUniverses`.
- **0.7: OUTPUTS puts the layer's effect on the X-Touch's faders, and the jog swaps the effect** (spare-keys plan step 4, owner OK 2026-12-18): from any level **OUTPUTS** goes to the open layer's effect settings (again: back up); there the jog swaps the effect for the next or previous of its kind (and its presets), live on stage (never the test patterns, Grid Probe and the like: bench walk 12-22); **ENTER** keeps it, **UNDO** / **CANCEL** put the one before back, one undo step however far it spins, this cue's own copy. Help: control-surfaces.md "OUTPUTS: the effect". `SurfaceSim_Test::outputsPutsTheEffectOnTheFadersAndTheJogSwapsIt`, `ShowTreeView_Test::theBoardsJogSwapsALayersEffectForAnotherOfItsKind`.
- **0.7: each light's V-Pot on the X-Touch, with AUX for colour and BUSES for beam** (spare-keys plan step 3, owner OK 2026-12-18): at a layer's lights each strip's V-Pot turns that light's pan (push: tilt); **AUX** makes them each light's colour part by part (push: the next part), **BUSES** its zoom, focus and gobo, the key again back to position. At the cue's layers the key goes into the open layer first. The strips' lower line shows the part and value (*R 40%*); the turn is pending until **ENTER**. Help: control-surfaces.md "Each light's V-Pot". `SurfaceSim_Test::eachLightsVPotTurnsItsPositionColourOrBeam`.
- **0.7: the X-Touch's V-Pots aim the picked light when there is no pad** (spare-keys plan step 2b, owner 2026-12-18: the board's knobs as the fallback): inside a layer, the Position bank's Pan and Tilt V-Pots move the light picked with **◀** / **▶** or **SEL** (they moved the whole layer), else the whole layer; turned quickly they speed up to eight times, pushed they go a tenth of a degree and never speed up. Help: control-surfaces.md "Aim with a game pad". `SurfaceSim_Test::theXTouchsVPotsAimThePickedLightWithoutAPad`.
- **0.7: X-Touch fixes from the owner's bench of 2026-12-21** (dink, the real board's log replayed byte for byte): inside a layer of lights with no dimmer (RGB washes), a light's fader did nothing and its motor put it back; it now sets that light's level (its colour dimmed on stage, kept by **ENTER** as its own Dimmer). In the colour (**CO**) the faders showed the dimmed output, and a hand resting on Green jumped Red to 0 and Blue to full: they now show the colour itself, a touch changes nothing, and the parts not moved stay as shown. A light's level kept from inside a layer stays inside it (it showed as a strip of its own beside the layer). In **CO** each part's strip is lit in its own colour (red, green, blue, white, yellow for amber, magenta for UV; the owner's ask at XB19), a change still marked by the star. **ENTER** with nothing to store says so and blinks (the Board Log read *Store:* and nothing); a refusal with no reason reads *Not stored*; a light's fader that waits for pick-up or is refused says why in the Board Log too. Help: control-surfaces.md "Inside a layer". `SurfaceSim_Test::theRealXTouchStreamRidesAColourOnlyLightInsideALayer`.
- **0.7: X-Touch fixes from the bench walk of 2026-12-20**: **▶** (or **SEL**) onto a layer carried into the cue opens it (it opened nothing, and **SEL** said *open a layer first*), so **▼** there says to ride it and **ENTER**; the scribble strips show a value's last digit (*T0.0.3*, was *T 0.0.*) and leave out what follows *·* (*0.2*, was *0.2 ?*); a rate setting (Cycles per second) runs along its fader by factor, so 0.2 of 0-20 sits a third of the way up instead of in the bottom three steps, and the slow rates a show uses get most of the travel (each step was about 0.08 cycles a second); the footer chip follows the board into a layer. `ShowTreeView_Test::aBoardOpensALayerCarriedIntoTheCue`, `SurfaceSim_Test::theMcuScribbleStripSaysTheNames`, `SurfaceSim_Test::theXTouchPutsALayersEffectSettingsOnTheFaders`, `SurfaceSim_Test::theXTouchsCursorKeysPutALayersLightsOnTheFaders`.
- **0.7: X-Touch Speed mode says what a master follows** (bench walk 2026-12-20): a tap on a master that followed the Timeline said *push V-Pot 2 to follow Inherit again*; it now says *the show timeline* (or *the main clock*, or the master's name). The strips name the masters in the six characters they show (*Speed1*...*Speed4*, all read *Speed* before) and Listen reads *MIC120*. `SurfaceSim_Test::theXTouchsUserKeyPutsTheSpeedMastersOnTheStrips`.
- **0.7: a game pad aims the light picked on the X-Touch** (spare-keys plan step 2, owner 2026-12-18: a cheap pad for positioning rather than the board's knobs): inside a layer (**▼**), the pad's left stick moves the picked light's pan and tilt (the right stick finely), or the whole layer with none picked, pending as a fader's ride; **A** keeps it as that light's own position, **B** lets it go. Design only; the follow spot and the focus tools keep the pad. Help: control-surfaces.md "Aim with a game pad". `SurfaceSim_Test::aGamePadAimsTheLightPickedOnTheXTouch`, `RefineSession_Test::aBoardAimsOneLightOrTheWholeLayer`.
- **0.7: the X-Touch's USER key is Speed mode** (the spare-keys plan, owner OK 2026-12-18): the show's speed masters on the strips and the main beat clock on the last one (**SP**). A fader is a master's rate (the middle as set), its V-Pot the tempo a beat a minute, **SEL** taps, **MUTE** pauses (red, *PAUSE*); a master that follows the Timeline shows **TL** in blue, a tap takes it on its own until its V-Pot is pushed. On the main clock's strip **REC** is **Listen**: the clock follows the beat on the audio input (green, *MIC*). A run control: in and out with no SHIFT in Operate, **USER** again back where you were. Help: control-surfaces.md "Speed mode (USER)". `SurfaceSim_Test::theXTouchsUserKeyPutsTheSpeedMastersOnTheStrips`.
- **0.7: the X-Touch's cursor keys go into a layer** (his 0.7 board plan, approved 2026-12-16; docs/design/SURFACE_STATE_COLOURS.md §3): in Show Tree mode **◀** / **▶** open the previous / next layer, **▼** puts the open layer's lights on the faders (one a fader, in the layer's order; **LY** on the display, the chip names the layer), a fader sets that light's level (picked up, pending until **ENTER** keeps it as the light's exception), **◀** / **▶** step light to light, **▲** goes back to the cue's layers. **▼** again mixes the layer's (or the selected light's) colour on the faders, Red, Green, Blue then White, Amber, UV as the lights have them (**CO**), kept as one colour by **ENTER**. A cue edited from the board end to end without the keyboard or mouse.
- **0.7: the X-Touch after the 12-18 bench**: in Cues, **MUTE**, **SOLO** or a V-Pot on a strip with no group says how to give it one (*hold SEL and turn its V-Pot*) on the footer and in the Board Log (it was silent); keys are named as printed (**AUDIO TRACK**, **AUDIO INST**); a mode key's lamps are sent again a moment after its release (MIDI TRACKS and INPUTS stayed dark on his board); the selected strip is marked with **>** before its lower line on every Mackie display (the X-Touch's inverted line never showed on his firmware); **UNDO** on the board first puts back a fader moved and not stored yet, then undoes the history; in Build mode **SEL** again on a cue's layer goes into it, as **▼**, and the footer says so. `SurfaceSim_Test::theXTouchsStripsShowOwnTrackedAndChanged`, `::theXTouchsBuildModeIsTheWorkbenchsLayers`, `::theXTouchsBuildModeGoesIntoACuesLayer`.
- **0.7: the X-Touch after the 12-17 bench**: a strip with no group is lit cyan (free to give one) instead of dark; a muted group's strip turns red with *MUTE* under its name; "nothing to ride" strips (a scene's row in Build) are off, not red (red read as an error); **F1** (Sub GO) plays a hit only while held, whatever the hit's Toggle; **SHIFT + Design/Operate** on a board goes back to Design with no question for a quiet show (Shift is the confirmation; a running show or a PIN still asks; the screen's button still asks). `SurfaceSim_Test::theXTouchsMuteTakesItsGroupToBlack`, `::theXTouchsF1FiresTheCuesHit`, `MainBar_Test::aBoardsShiftedModeKeyLeavesOperateWithoutAsking`.
- **0.7: an effect's settings on the X-Touch's faders**: **▼** past a layer's lights (and colour) puts its effect's settings on the faders in the layer page's order (**FX** on the display); a fader picks up and sets the setting in this cue (a shared effect is copied for it first, one undo step a move), a list steps through its choices, a carried-in setting reads *T* and the cue. `SurfaceSim_Test::theXTouchPutsALayersEffectSettingsOnTheFaders`.
- **0.7: Build mode goes into a cue's layer too**: in Build mode (AUDIO INST) **◀** / **▶** select the previous / next Workbench row, and **▼** on a Show Tree cue's own layer puts its lights (then its colour) on the faders as in Show Tree mode (**LY**, **CO**; **ENTER** keeps it in that cue, **▲** back to the rows, **BU**). A scene's or an effect's row says why it can't go in. `SurfaceSim_Test::theXTouchsBuildModeGoesIntoACuesLayer`.
- **0.7: a board's strips say what each one is, in colour on the X-Touch** (his 0.7 board plan, approved 2026-12-16; docs/design/SURFACE_STATE_COLOURS.md): one strip state for every board with strips. In Show Tree and Build mode the lower line shows a layer's level, *T 0.0.3* when it tracks in from cue 0.0.3, the level and a star while a ride is not stored, *--* when there is nothing to ride; the X-Touch lights each scribble strip white (own), blue (tracked), green (changed), yellow (being given a group), red (nothing to ride) or off, with the open layer's lower line inverted. **ENTER** on a tracked layer's ride now sets it in the cue you are on (an own layer with just the level; its colour keeps tracking, the earlier cue is unchanged); **SHIFT + ENTER** writes it into the cue it tracks from.
- **The X-Touch's MUTE mutes, SOLO flashes** (his bench XT5 / XT6, 2026-12-15: "shouldn't mute black out not full? ... I'd think solo would flash"): in Cues, **MUTE** takes its strip's group to black, as a mixer's mute, whatever its level or the cue says, and **MUTE** again brings it back (Design and Operate alike; its key blinks and the Run tab's fader says **MUTED** while it is; the fader keeps its place; not saved, a new show lets go). The flash that was MUTE's (the group at full while held) is **SOLO**'s now. The same on the iCON P1-M. Help: control-surfaces.md. `GroupMasters_Test::aMutedGroupIsDarkWhateverItsMaster`, `SurfaceSim_Test::theXTouchsMuteTakesItsGroupToBlack`, `::theXTouchsSoloSaysWhatItFlashes`.
- **Sub GO's key blinks when a press would fire something** (his bench XT15: "F1 isn't lit as an available button .. perhaps it should be blinking?"): a board's Sub GO (the X-Touch's F1) blinks while the live cue has a next sub-cue or, in Operate, a hit Sub GO would fire; it is on while that hit is on (a press turns it off) and dark when a press would do nothing. Before, it was dark for a cue's hits. `SurfaceSim_Test::theXTouchsF1FiresTheCuesHit`.
- **A board key can be the Design / Operate switch** (his bench XT25: "should there be a board switch for this?"): on a board's map pick a key ▸ **Design / Operate**. In Design a press goes to Operate (with the mode button's own checks); in Operate it takes Shift + the key, as the board's mode keys do, and the screen asks before it leaves. Lit while in Operate. Optional: no key has it until you give it one. `DeskJobs_Test::aDesignOperateKeyTakesShiftToLeaveOperate`.
- **0.7: tips, once, in Design, with an off switch** (his ask, 2026-12-18; plan: docs/design/TIPS.md): a tip chip at the left of the footer says a faster way to do what you just did, once, with **Show Me**, **Got It** and **⋯** (Don't Show This Tip, Turn Off Tips). Never in Operate, while a cue list runs or in a rehearsal; a tip on screen goes the moment Operate starts. **View ▸ Tips** and **Settings ▸ General ▸ Tips** are the same switch; Settings adds **Show Tips Again** (also asks again about a declined board, Never for This Show and Don't ask again for this show) and **All Tips…**. Tips follow the level; a Teaching show's **Tips for students** (Show Settings, instructor) turns them on for its students. Six tips to start: a game pad aims faster, Build's intro (the "Building a look" dialog no longer opens by itself on a first run), undo after a delete, F1, a cue's right-click menu, Shift-click a tab. Help: getting-started.md "Tips", teaching.md; UX-85. `Tips_Test`.
- **0.7: label strips for a board's printed key names, and an offer to print them on first connect**: Print Key Labels on tape makes a strip over a row of names printed beside the keys (the X-Touch's F1 to F8 and MIDI to USER rows), only where the jobs differ from the names, a cell a key at the board's spacing, 180 dpi for a Brother P-touch; the rows come from the board's file (`keys.json` *strips*). The first time such a board is set up on a computer a non-modal window offers to print them (Not Now, Don't Ask Again). Help: control-surfaces.md "Print Key Labels". `KeyLabels_Test::aRowOfPrintedNamesGetsAStripWhereTheJobsDiffer`, `::noStripWhereTheNamesFit`, `::aMeasuredSpacingWins`, `::aStripPrintsAtTheTapesSize`, `SurfaceMap_Test::theXTouchOffersItsLabelStripsOnce`.
- **0.7: Search online for fixtures from the QLC+ fixture library and the Open Fixture Library** (his pick, 2026-12-16): Add Fixture's **Search online** box lists, under **Online**, fixtures this computer doesn't have; picking one downloads it, checks it (its checksum against the index, it loads, it is the fixture listed) and adds it to the Fixtures folder, and the show keeps a copy as for any definition. The index is built nightly from both libraries by `tools/fixture-index.py` (schema, every mode's channels defined, QLC+'s fixtures-tool, duplicates) and published to the `fixture-library` branch. Off by default; the list is kept a day for venues with no network. Help: fixture-library.md. `FixtureIndex_Test`, `AddFixture_Test::searchOnlineFindsInstallsAndSelectsAFixture`, `::searchOnlineRefusesAFileThatIsNotTheListedOne`.
- **0.7: Search online finds a fixture by maker and model, and says when its list is old** (found 2026-12-25 against the first published list): typing a light the way people name it, such as "Chauvet SlimPAR", now finds it in the local list too, and a fixture fetched online under such text is selected once it is here (it was installed, then hidden by the search box). A list over a week old says **List from <date>, out of date** beside **Online**. `AddFixture_Test::searchByMakerAndModelSelectsWhatItFetched`, `FixtureIndex_Test::aListOverAWeekOldIsStale`; by hand, `QLC_FIXTURE_LIVE=1` runs `AddFixture_Test::searchOnlineLive` against the real list.
- **0.7: the Run tab reads at a glance, with one ready light and the way back after a Stop** (UX review, 2026-12-15): ON STAGE and STANDBY panes over the list with the cue in large type, its fade and note; the live row filled, the standby row outlined, an Operate pick dashed; buttons in order of risk (Back, Pause | GO with *Space* on it | Sub GO / Sub Back only with sub-cues | Stop List far right); the tab's own STOP ALL and Blackout; Space is GO anywhere in the window in Operate. One ready light, **◉ READY / ▲ CHECK n / ✕ STAGE AT RISK**, in the header and the footer chip, from Before the House Opens; a drop in Operate pulses and is said once. After a Stop, Stop All, Back or blackout in Operate one line says what happened and when, with **Load … as Standby** (never plays) or **Blackout Off**. Help: show-tree.md "The Run tab". `CueRunner_Test::theGlanceSaysWhatIsOnStageAndOnStandby`, `::theButtonsGoInOrderOfRisk`, `::theRunTabHasItsOwnStopAllAndBlackout`, `::aStopInOperateOffersTheCueBack`, `::aBackInOperateOffersTheCueItLeft`, `::aBlackoutSaysSoUntilItIsLetGo`, `::designHasNoRecoveryStrip`, `StateColours_Test::theVerdictIsTheWorstLine`, `::aDropInOperatePulsesAndSaysItOnce`, `AppViews_Test::theReadinessChipIsGreyWithNoOutputs`.
- **0.7: the Show Tree shows what each cue looks like, which cue is live, and takes "a touch warmer"** (UX review, 2026-12-15): a **Looks** column (swatch and name, level, position; tracked rows grey), a green bar and ▶ on the live cue with auto-reveal, and a value strip from a Looks chip: Cooler / Warmer, Paler / Deeper, −5% / +5%, applied to **This cue only**, **From here on** or a shared palette **Everywhere** (never by default). Absolute one-offs, one undo step each: no relative layers. Help: show-tree.md "What each cue looks like". `ShowTreeView_Test::theLooksColumnShowsEachLayersLooks`, `::lookChipsFoldFromTheRight`, `::theLiveCueHasABar`, `::theValuePopoverNudgesThisCueOnly`, `::theValuePopoverChangesASharedPaletteEverywhere`, `StateColours_Test::warmerAndCoolerMoveAlongTheBlackBodyLine`, `::palerAndDeeperKeepTheHue`, `::levelsStayInRange`.
- **0.7: one context bar on the cue page, and Screens only** (UX review, 2026-12-15): EDITING (green / blue / amber), the cue whole, what it is, Focus, ⓘ, PREVIEW On stage | Screens only, Play, Solo; a STAGE line only while the stage shows another cue. Screens only previews a picked cue in the rig views and leaves the stage alone. `ShowTreeView_Test::theContextBarSaysWhatIsInEditAndOnStage`, `::screensOnlyKeepsTheStage`.
- **0.7: where Design previews is a setting, and can follow the run**: Settings → General → Show Tree → **Preview in Design**: On stage (default), Screens only, or **Screens only while a list runs** (Screens only while any cue list runs for real, On stage when none does; a click on the cue page's switch holds until the next start or stop). Help: show-tree.md (one context bar). `ShowTreeView_Test::previewInDesignIsASettingThatCanFollowTheRun`.
- **0.7: the stage beside the work at Student** (UX review, 2026-12-15): the Rig Overview's live picture beside the Run tab's list and under the Show Tree's cue page, with View, Fit, Rig Overview ⇱, a LIVE chip and an amber strip when Blackout keeps the lights off it. Only at Student. Help: show-tree.md "The Run tab". `Levels_Test::theStageSitsBesideTheWorkAtStudent`.
- **0.7: the Student cue page** (UX review Redesign B, 2026-12-15): at Student the cue page's Edit tab is the cue's name, its Layers (drop box in reach) and cue looks, then its fades and Next cue plays on; text colour, reuse, blocking and the Timing tab's rows sit behind one closed **More Cue Settings (N) ▸** row, and the tabs read Edit · Tracking · Notes. Standard keeps the page as it was. Help: show-tree.md (the cue page). `ShowTreeView_Test::theStudentCuePageIsNameLightsTiming`.
- **Tests: the 12-20 X-Touch bench steps are walked press by press on a simulated board** (ui/test/xbwalk, macOS): a screenshot and the board's state after every press, and the places the app and the steps differ listed.
- **Tests: Find RDM Devices… is walked the way a person does it** (ui/test/rdmwalk): in the whole app, Connections, Universe 1 right-clicked, Find RDM Devices…, Find Devices, a unit clicked, Identify, Send to Device, This Is the Fixture at This Address, and a line with nothing on it, on a simulated wired line that can do RDM (the plugin stub can now be one); a screenshot after every step.
- **Tests: Mirror Ball and Matrix Veins are added to a cue the way a person does it** (ui/test/rigwalk07): in the whole app, the Show Tree's cue, the Library's groups, + Layer, ✎ Workbench, + Effect ▸ Effect Palette…, the effect's search and row, Keep on This Layer, ↩ Show Tree, then Operate and GO, on a small show with the rig's names (step bars, FART fences, tower bars; a pixel matrix); a screenshot after every step, and the DMX the cue sends sampled over time and described (which way the spots and veins move, how fast, their colours).
- **Tests: the four concert effects are added to a cue the way a person does it** (ui/test/concertwalk07): Matrix Zips on the trusses, Step Climb on the steps, Beam Shapes on the two-arm beams, Laser Pattern Chase on the show's lasers and on a pattern laser, each from the tab it is filed under with its settings clicked, then Operate and GO, the DMX described; and every effect on exactly one tab of the effect browser.
- **0.7: the footer's chips are chosen in one place** (the owner's asks 2026-12-23, "why do we have footer settings in two place?", and 2026-12-25, "we should add from View -> Footer -> selection .. and can remove from there or right click hide"): **View ▸ Footer** is the only list; a right-click on a chip has **Hide “its name”** for that chip (after its own actions, if it has any) and no longer the list. A chip that reports a safety state says it can't be hidden. **Settings ▸ Appearance ▸ Footer** no longer repeats four of them; it keeps the speed masters' beat and says where the chips are. In View ▸ Footer a ticked chip that isn't in the footer says why: *off for this show* or *nothing to show now*. What you had shown or hidden stays. `AppViews_Test::rightClickingAFooterItemHidesIt`, `::viewFooterSaysWhatHasNothingToShow`.
- **0.7: Control surfaces is in the footer while the board is unplugged** (the owner's report 2026-12-25: "the xtouch is selected in the footerview .. but not visible"): a board the show has but nothing here misses is named in grey, **X-Touch (Not Connected)**, with no warning; a used one that is missing is still red, and one said Not Used on This Computer is still left out. `SurfaceMap_Test::anotherDesksBoardIsNamedQuietly`.

### Changed
- **0.7: ⇧⌘, opens Show Settings** (the owner's ask 2026-12-24: "cmd shift , should be show settings"): the show's own settings (Ctrl+Shift+, on Windows and Linux) on every tab in Design, beside ⌘, for the app's. `AppViews_Test::shiftCmdCommaOpensShowSettings`.
- **0.7: ⌘N adds what the tab is for, and ⇧⌘N is New show** (the owner's ask 2026-12-23: "new cue in show tree, new fixture in fixtures, new universe in connections, new track in timeline ... shift cmd n was new file"): **⌘N** (Ctrl+N on Windows and Linux) makes a cue in the Show Tree wherever the focus is, a fixture in Fixtures, a universe anywhere in Connections, a track on the Timeline, a target position in the Lighting Studio, a button on the Virtual Console, and a scene in Build and Functions; **Edit** names it first. Run and Simple Desk have nothing to add and say so. **⇧⌘N** is File ▸ New on every tab, and it asks before it closes a show, a saved one too. What moved: ⌘N was New show and ⇧⌘N was New here; in the Show Tree a layer is **+ Layer** (or Return in the Library), in Fixtures a group is **New Group…**, and the Virtual Console's animation widget is ⇧⌘E. ⌘N while a cue's name is open keeps the name and makes the next cue. `AppViews_Test::cmdNMakesTheTabsOwnThing`, `::newShowAlwaysAsksFirst`.
- **The rig view holds still while an effect runs** (the owner's report 2026-12-24: a zip over the flame front had "the rig view .. shimmying side to side"): with the lanterns' own effect going too, their frames were drawn at full quality between the lights' lighter ones, and the whole picture went back and forth between the two. A running show is now drawn one way whoever asks for a frame, an effect's dark gaps included, and goes back to full quality 1.5 s after the lights stop changing. A computer slow to draw a frame gets the same. `RenderPerf_Test::anEffectBesideTheValuesKeepsTheRigStill`.
- **No more fine vibration in the rig view on the graphics card** (the owner's report 2026-12-24, with edge smoothing on Fast): the depth range was worked out from each frame's own contents, light included, so a changing effect moved it a little every frame and surfaces that touch (step edges, clear risers, bars) swapped places. It now keeps its range while the light changes. `Monitor_Test::changingLightDoesNotMoveTheDepthRange`.
- **Show Review warns about a laser that may not be held off** (his OK, 2026-12-23): the app keeps an unarmed laser dark by holding every channel at 0, and only one it knows is class 3R or more. **FIX-26** lists each laser with no **Laser class** set (it counts as a plain light, so any cue, slider or preview can fire it) and each one whose definition names no off value at 0 (the maker's manuals for the Chauvet Scorpion Dual and Dual RGB list none). Class 1 and 2 are not listed. Nothing on the output changes. In 0.7 a laser with no class is itself a hazard, dark until armed (**FIX-27** lists it), so **FIX-26** is left with the second reason, until the definition's **Hazard** tab is marked.
- **0.7: a cue's hits on the X-Touch** (owner, 2026-12-24): in Show Tree mode each of the cue's hits gets a yellow strip after its layers (*H1 Stab* over its level). SEL picks it, SEL again or ▼ goes into it, ▲ back; the fader sets its level without firing it (its lights together, hazards left out), ENTER stores it; SOLO fires it alone with the cue's layers muted until it ends; MUTE cuts it and keeps it from firing. A layer with a hazard is red, *SAFE*, and stays dark in Design. `SurfaceSim_Test::aCuesHitsAreYellowStripsAfterItsLayers`, `SurfaceSim_Test::aHazardLayerIsRedAndSafeInDesign`.
- **0.7: two-line X-Touch strip** (owner, 2026-12-23): the SHIFT to UNDO row's name gap (5 mm) fits no tape, so its words print as the upper line of the CONTROL to ENTER strip, ▲ over ▼ a key, on 9 mm tape (keys.json `upper`). `KeyLabels_Test::aRowOfPrintedNamesGetsAStripWhereTheJobsDiffer`.
- **0.7: label strips follow a key's new job** (owner, 2026-12-23): what each printed strip said is kept; when the board is set up again or a show opened, a key in a printed row that now does something else (a hazard key learned on it) or a row that needs a strip it never had is named in the offer, and Print Label Strips prints only those rows. A row can take its own tape (keys.json `tapeMm`, 9 mm prints 7 mm), after the 12 mm rows, and the dialog and Print say which tape to load. `SurfaceMap_Test::theXTouchOffersNewStripsWhenAKeysJobChanges`.
- **0.7: X-Touch lights nobody uses are kept dark, and the board map says why a light is on** (owner, 2026-12-23, build 7080): MARKER, NUDGE and CYCLE lit outside the Timeline were another program's (the board keeps a light as the last program left it; the app only darkened its own). Now every idle light is sent dark when the board comes and on each mode change, and each key's tooltip ends with why its light is on or off. A hazard key (hold, arm, kill) is never taken by a board mode. `SurfaceSim_Test::lightsNobodyHereUsesAreSentDark`.
- **0.7: X-Touch SCRUB is lit when the jog does something** (owner, 2026-12-23): the jog has no light, so SCRUB beside it now says whether a turn does something in the board's mode: lit for the Timeline's playhead, Show Tree's cue to cue and an open effect's swap, dark in Cues, on Build's rows, with one cue, or while the Timeline runs in Operate or follows timecode (it was always lit in the Timeline and dark elsewhere). Fine jog still blinks it; pressed while dark it says why. `SurfaceSim_Test::scrubIsLitWhenTheJogDoesSomething`.
- **0.7: X-Touch strips of a cue's released layers are lit** (owner, 2026-12-23, Build ▸ 0.0.1 Setup): a layer set to release still plays in its own cue, but its strip went dark (magenta *LetGo* since the strip colours) and read as broken; now it is lit like any layer, shows its level and its fader rides it there. `SurfaceSim_Test::aReleasedLayerIsLitAndRidesInItsCue`.
- **Dev: the hit and replay tests no longer depend on how fast the machine is** (they failed on GitHub's Mac, 2026-12-24): effects, a hit's shortest time and Replay ran on the real clock while the engine's ticks came late. They now read `ShowClock`, which a test steps by hand with the ticks (`engine/test/common/steppedshow.h`). hitruns takes about 6 s and showplayback 5 s; both were over a minute.
- **Dev: a release build on a locked Mac says to unlock the screen** (ender, 2026-12-23): while the screen is locked notarytool can't read its keychain profile and reports it missing, so make dmg / make release said to store it again; both now check the lock first and say "Unlock the Mac's screen first".
- **Show Tree picks and undo are faster on a long show** (overnight perf checks, CoupDeGras-0.2, 2026-12-18): a pick worked out every look of every earlier cue to hold the stage machinery, and did it twice (the pick, then its preview); it now works out only the machinery's own scenes, once. The cue page, Show Review and the hazard pages ask about the hazards the same way. An undo, redo or any edit rebuilt the tree resolving the whole list again for each cue row's tooltip, opened every row one at a time, and the cue page checked for focus calls by resolving every list of the show: each list is now resolved once per rebuild and page, only rows to be open are opened, and the focus check stops at the first aimed light. On a made-up 200-cue show an undo went from 2.2 s to about 0.15 s. The tree is now patched rather than cleared and filled again: rows that stay keep their place, open state and selection, and only rows on screen that changed are drawn again. `TrackBack_Test::aFewFixturesLevelsAreTheirsInTheWholeCue`, `ShowTreeView_Test::aPickInTheTreeWorksTheCurtainsOutOnce`, `::aRebuildResolvesEachListOnce`, `ShowTreeView_Test::anEditPatchesTheRowsItChanged`, `FocusCalls_Test::callsComeFromTheShowsTargets`, `::withNothingToBuildFromItSaysWhy`.
- **0.7: effects cost the engine a third of what they did** (effect engine pass, 2026-12-18): handing a playing effect's values to the DMX engine took 8.4 ms of every 20 ms tick under a burning Fire Spread over 8,436 heads (24,544 channels); it takes 2.7 ms now (no re-sort of writes already in order, a flat table per universe, fade channels with no heap block each, the effect's fader updated in place). The look's base values an effect dims around are kept between ticks while nothing they come from changes (a palette, the scene, its list of looks, a fixture, a group or any edit), and at most half a second; under an Aim or Formation look the aim's own values are worked out each tick and only a change there rebuilds the base. Reading an effect's answers costs a seventh less (key names matched by their letters, not hashed). Fire Spread hands its answers back as one block of numbers, not an object a head, when the host reads them that way (EFFECTSCRIPT_API.md "Answers as numbers"): reading them takes 0.9 ms of the screen thread's tick instead of 2.8 on the stage rig and a burning tick 4.4 ms instead of 6.8, the same DMX. `FireSpreadPerf_Test::theBurningRigReachesTheFadersInTime`, `EffectInstance_Test::baseValuesKeptUntilTheLookChanges`, `EffectInstance_Test::everyAnswerKeyHasItsOwnPlace`, `FireSpreadPerf_Test::numberAnswersWriteWhatObjectsDid`.
- **Fix on Device leaves a WLED's own brightness alone** (his call 2026-12-18): it no longer turns on **Force max brightness** for pixels, which took the office WLED from 628 to 850 mA. The board's brightness keeps scaling what the show sends unless **Settings ▸ Network ▸ Fix on Device sets WLED pixels to full brightness** is on (this computer's setting, off by default).
- **0.7: the follow spot's Floor Lights is Off or Within Radius; Nearest is gone** (his decision, 2026-12-16): the one-cell **Nearest** choice is dropped from the Followspot effect (next only, never released); a look saved with it opens and plays as **Within Radius** ([stage-targets.md](docs/features/stage-targets.md#floor-lights-under-the-subject)).
- **0.7: state colours are roles, readable in every theme** (UX review, 2026-12-15): Live, Standby, Warn, Risk, Blind and Muted, each with its text and fill per theme at 4.6:1 or better, Red Shift without blue. The footer chip, Run tab and Show Tree use them; a gate test stops any new hex colour in a stylesheet (377 left, only ever fewer). Docs: docs/dev/STATE_COLOURS.md. `StateColours_Test`.
- **Mute on a video track cuts its sound only; Disable stops a track** (his bench 12-15 M8, his pick 2026-12-15): muting a video track (or soloing another) used to stop the video, and the Viewer stood on its last frame until the show stopped. Now the picture plays on in step with the playhead, where the track's mode sends it, with no sound, so a video kept for cue timing or training still runs. A track's right-click **Disable (plays nothing)** stops it entirely (any track, Solo-safe or not; saved with the show, its name struck through), and the Viewer lets go of a disabled video. A stopped video now stays loaded (paused), so the next Play shows its first frame in about 17 ms instead of about 117 (bench 12-15 XT20, measured on a Mac). Help: shows.md ▸ A track's flags. `ShowRunner_Test::videoTrackMuteCutsSoundAndDisableStopsIt`, `::aDisabledTrackPlaysNothingAndIsSaved`, `TimelineViewer_Test::videoMuteCutsSoundAndDisableClearsTheViewer`.
- **A layer of colour-only lights rides like any other** (bench NX2, his answer 2026-12-15; docs/design/VIRTUAL_DIMMER.md): a fader or an X-Touch strip on a Show Tree layer of RGB bars or pixel heads (no dimmer channel) now rides them by their colour, as their look's Dimmer already dimmed them: the strip's level is that Dimmer (the motor no longer parks at 0), the ride scales what their colour plays so a colour effect keeps moving under it, from a Dimmer of 0 it brings the cue's colour up, a layer of pars and bars rides both, and Store writes a **Dimmer** look on them, leaving their Colour look as it was; Edit Live's intensity trim on them stores a Dimmer look too (it wrote a darker colour). Help: control-surfaces.md ▸ Riding a layer, edit-live.md; course note in rig.md. `EditLive_Test::aColourOnlyLayerRidesItsVirtualDimmer`, `::aVirtualDimmerRideScalesWhatPlaysUnderIt`, `::aVirtualDimmerRidesUpFromBlack`, `::aMixedLayerRidesDimmersAndColourTogether`, `::storeOfAVirtualDimmerWritesADimmerLook`, `::aStoredVirtualDimmerHoldsInDesign`, `::anIntensityTrimOfAColourOnlyLightStoresADimmerLook`, `SurfaceSim_Test::theXTouchRidesALayerOfColourOnlyLights`.
- **The line plan's pop-out names the lights on its order strip** (TODO, line aim pop-out): in the window **Open in a Window** opens, the strip now writes each light's name over the square where it hangs, as the plan there does (cut short in the middle where lights are close, left out where only an ellipsis would fit); the strip on the layer page stays numbers only. `ShowTreeView_Test::thePopOutStripNamesItsLights`.
- **The X-Touch's Build mode on AUDIO INST** (XTOUCH_RUN_MODES.md phase 2, his answer 2026-12-13): **AUDIO INST** puts the Workbench's layers on the strips (**BU** on the display, BANK / CHANNEL page them); a Show Tree cue's own layer rides as in Show Tree mode, a scene's, a collection member's or an effect's fader has no job (**--**, said); **SEL** selects the row in the Workbench, **SOLO** / **MUTE** work on cue layers, **UNDO** is Build's, **SHIFT + F1** adds a new empty scene and **SHIFT + F2** an EFX (F1-F8 alone stay the console keys). Design only. Help: control-surfaces.md ▸ Build mode (AUDIO INST). `SurfaceSim_Test::theXTouchsBuildModeIsTheWorkbenchsLayers`.
- **The X-Touch edits the selected cue from its strips: Show Tree mode on AUDIO TRACK** (XTOUCH_RUN_MODES.md phase 2, his answers 2026-12-13): **AUDIO TRACK** puts the Show Tree's selected cue on the strips, a layer each, eight a bank (BANK / CHANNEL), **ST** on the display and each layer's name over its level on the scribble strips; the fader rides the layer's level (picked up, motor sent the level), **SOLO** is the preview's Solo, **SEL** opens the layer in the Workbench and selects its fixtures (the V-Pots then turn its attributes), **REC** / **ENTER** store, **CANCEL** lets the edit go, **UNDO** undoes, **SAVE** saves, the jog steps the selected cue on the screen only (Shift: songs; never GO). Design only: in Operate the edits are refused, said, and Shift + STOP stays the emergency stop, the master the Grand Master. **MUTE** is the preview's Mute, Solo's opposite (his answer 2026-12-13): the cue plays without that layer, nothing stored (`ShowTreeController::setPreviewMute`, `ShowTree_Test::anEmptyHitShowsNothingAndSoloShowsOnlyIt`). Help: control-surfaces.md ▸ Show Tree mode (AUDIO TRACK). `SurfaceSim_Test::theXTouchsShowTreeModeRidesTheSelectedCuesLayers`, `::theXTouchsShowTreeModeEditsInDesignOnly`.
- **A fader can ride a Show Tree layer's level** (CONTROL_MAP_PLACES B3, decisions Q321 / Q427): the layer's fixtures' dimmers in the cue on stage (the running cue in Operate, the previewed one in Design) set as a value, picked up at the level the layer plays now and able to go to full, over the cue at Edit Live's place (GM, Blackout and the list master still apply); it drops at once at a GO, a stop, ALL OFF, a mode switch or another cue previewed, and Store writes it into the look that sets it as one undo step, through Edit Live's Store. Help: control-surfaces.md ▸ Riding a layer. `EditLive_Test::aLayerRideDropsAtGo`, `::aRideIsGoneAtAllOffAndModeSwitch`, `::aRideWorksOverThePreviewInDesign`, `::aLayerRideFollowsTheListMaster`, `::storeKeepsALayerRide`.
- **Advanced's expert settings** (Q343; docs/design/WORKSPACE_LEVELS.md §6): at the Advanced level, Settings ▸ Advanced has an **Engine** box for this computer: the engine's **Frame rate** (25, 40, 50 or 100 frames a second) and **Output thread priority** (Real-time, recommended, or Normal for a computer shared with audio software), both from the next start, and **Copy Engine Diagnostics** (frame rate, timer scheduling, frame cost, late and dropped frames, each universe's outputs) for a report; greyed at Standard with the level in the tooltip. The Show Tree's layer rows show the raw value beside a palette's name (*Warm Red [#FF2000]*). A hand-set frame rate that isn't a whole number of milliseconds (60 made every fade 4% slow) now runs at the nearest one that is. Help: system-tuning.md. `Levels_Test::theEngineSettingsAreAdvancedAndApplyFromTheNextStart`, `::rawValuesShowBesideNamesAtAdvanced`.
- **Workspace levels, L3: the rest of the app at Student** (board Q249; docs/design/WORKSPACE_LEVELS.md §6): at Student, Connections is read, not changed (the universe's settings, Undo Patch Change, Test and the Universes page greyed, no rename in place, a read-only right-click; Rescan stays), Show control & sync and web access are greyed, as is each control surface's Set Up…; the Virtual Console is pressed, not built (its Add, Edit and look items and Settings greyed, a click in Design says so); making fixture groups, a group's head-layout grid, name and owner, and Output Rules… are greyed (its **Group master** tick stays, for lesson 3.8); Settings ▸ Advanced, Performance and AI Assist show what is set, greyed, under a line with **Switch to Standard**; a footer or Show Review fix that would open a put-away place says its level on its button and offers the switch. A greyed menu item or toolbar button, clicked, now says its level with the switch too. At Advanced, Settings ▸ Advanced's Scripts and Effects boxes move up with the script editor (Q343). Help: getting-started.md#levels. `Levels_Test::theL3RowsGreyAndSayTheirLevel`, `::aGreyedMenuItemOrToolButtonAnswersAClick`, `::aGreyedPagesBannerSwitches`, `::advancedAddsOnlyInsideSettingsAndHelp`.
- **A target on an uplight is a focus point** (his ask, 2026-12-13): in Edit Target, a plain target can follow a **Light** in the floor (an uplight, a step bar); it stands on the top of that light and moves with it on the plot, so a focus call to it aims the overhead heads at the can itself. Every focus save to a target now also keeps a **focus observation** with the show (the head, the pan and tilt it was sent, where the target was, from a light or by hand), the record a fit from several points and, later, a camera will use; keeping one never marks the show modified ([stage-targets.md](docs/features/stage-targets.md#a-target-on-a-light-a-focus-point)).
- **The focus report fits each light's offsets from its measured points** (floor follow phase 2): the page ends with **Measured points**, light by light: each point it was focused to and, with two or more, the pan and tilt offsets they agree on beside the ones it has, and how far each point is then missed. Under 6 inches everywhere, *the points agree*; more is marked red, as the light has moved on the plot or in the air since. The report only reads; to use a fit, right-click the light on the plot and choose **Take Fitted Offsets** (shown only when the fit differs; one undo step; refused in Operate and during a practice) ([focus-calls.md](docs/features/focus-calls.md#measured-points-in-the-focus-report)).
- **The follow spot lights the floor under its subject** (his ask, 2026-12-13): put the step bars or the uplights in the follow spot's look and set the Followspot effect's **Floor Lights** to **Within Radius** (every floor light near the subject, a step bar cell by cell, full within the **Floor Radius**, 18 in by default, and out by twice it) or **Nearest** (only the nearest, handed on as they walk); **Floor Fade** eases each one up and down. It scales what the scene gives those lights, so their colour stays the look's; Off, the default, leaves every older show as it was. A floor light is one that cannot point, on a riser, a step, a deck or the floor ([stage-targets.md](docs/features/stage-targets.md#floor-lights-under-the-subject)).
- **Pad Run, MIDI Show Control in and MIDI timecode in work on Windows** (board Q257, for the Windows classroom): the Windows MIDI input now receives SysEx, so QLab's MSC GO and MTC full frames arrive (before, none ever did); an Xbox pad is read through XInput, so LT and RT are two axes (winmm put both on one, so pulled together they cancelled and the emergency stop LB + RB + LT + RT could not be made on Windows) and the D-pad and Xbox button are read; a DualShock 4 or DualSense is read into the same layout as on a Mac; a pad plugged in or switched on while the app runs is found without the app's hotplug setting. The refusal *Running the show from a controller is macOS/Linux for now.* is gone; the one switch stays (*… turned off on this computer.*). Help: show-control.md. `GamepadLayout_Test::windowsXInputState`, `::windowsPlayStationJoystick`, `PadRunRules_Test::theRealPlatformArmsOrRefusesAndAlwaysStops`. Needs the Windows bench before a beta (docs/dev/WINDOWS_CLASSROOM.md).
- **OLA nodes are checked against what the show sends them** (the owner's ask, 2026-12-15: "check config against needs"; read only, `next`/0.7): a universe sent by address (Art-Net to a node's IP, or sACN unicast) to a computer running OLA (olad) has the node's patch read from its web page (port 9090) and compared: an input there must listen for exactly that Art-Net net:subnet:universe or sACN universe, and its OLA universe must have an output. What doesn't match is in the footer (**N universe(s) not taken by their OLA node**, with **Open OLA Page**), on the universe's Output in Connections (red, ⚠) and under the connection's settings as an address or universe is typed ("Nothing on OLA at 172.18.2.218 listens for Art-Net 0:0:5 (it listens for Art-Net 0:0:2, 0:0:3)"), which also says where it goes when it's right and when another source merges into the same OLA universe. Nothing is written to the node; broadcast and multicast name no node and aren't checked. Help: connections.md "OLA nodes". `OlaNodeCheck_Test` (ui/test/olanodecheck, against a real olad 0.10.9's answers).

- Help: the Behringer X-Touch has its drawing, and every board's drawing now shows its GO, Back, STOP and Grand Master on their keys. The X-Touch's cursor keys and SCRUB are drawn inside their panel.
- **Course Lesson 2.8 (optional): Typing the show** (his ask, 2026-12-18): a short class on the Show Tree's command line, on Lesson 1.1's start file: find the line and `help`, Lesson 1.1's three cues in nine typed lines, Tab and a typo put right, then tracking, fades and hold, your own colours on several groups, aiming and a hit. Every line is run by `CourseShow_Test::lessonTypingTheShow`; student page /class/2-8/.
- **Record as a Cue, on a scene's right-click menu and in Build's Workbench** (his bench D8, build 6667): makes a new Show Tree cue that plays the scene itself, after the selected cue (or at the end of the main list), so a later change to the scene shows in the cue; in a tracking list the scene carries on into the cues after it until a Block cue, as any new cue's; one undo takes it out. It replaces the Workbench's link "Record it as a cue in the Show Tree ▸", which only opened the Show Tree: the Record there did not hold the scene.
- **A warning when the rig view is slowing the DMX** (his ask, 2026-12-13, on kronk): while a rig view draws the live output on screen and 2% or more of the DMX frames leave late (or 3 are dropped) over about ten seconds, the footer says **The rig view is slowing the DMX output**, in any mode, with the late count, what a picture costs and what to do (lower its frame rate or supersample, turn off Live, or close it); it goes once the frames are on time again or the view closes. Help: system-tuning.md. `SystemTuning_Test::aSlowRigViewWarnsThatTheDmxIsLate`, `::theRigLoadVerdictHoldsUntilClean`.
- **Choose which hits Sub GO takes on a cue** (his ask, 2026-12-11): the cue page's Sub GO row lists the cue's hits with a tick each; Sub GO fires only the ticked ones in turn and skips the rest, the line says what it fires ("Sub GO: fires Ooh, Aah in turn"), and with none ticked it says so and Sub GO refuses with the reason on the footer. Every hit starts ticked (older shows behave as before); a tick is an undo step, saved as SubGo="0" on an unticked hit.
- **Every board key that would do something is lit; one that would not is dark** (his rule, 2026-12-11: "indicator lights must be lit (dim if possible) on any functional button"): a key a press would act on glows dim (on, on a board whose lamps are on / off only), a key whose job is on now is bright (the board's own blink where on already means ready), and a key with no job, refused in this mode or with nothing to act on is dark, on every drawn board (APC mini mk2, APC64, APC40 mkII, X-Touch, P1-M, FaderPort 2, LPD8, LPD8 mk2, MaizeDMX). The lamps follow Design / Operate, the X-Touch's and P1-M's Cues / Timeline, pages, Shift held and a list or Timeline running; the APCs' pads dim by their own brightness (the APC40 mkII by a darker colour) in the job's colour; the X-Touch's mode, strip and transport keys light when a press would act, not only when on; a page key that would switch the page is lit. A lamp is read from the same answer as the key's press, and a refresh sends only the lamps that changed ([What a control's light says](docs/features/control-surfaces.md#what-a-controls-light-says)).
- **Timeline bench fixes: marker cursor, marker menu, loop strip, click to seek, a refused show says why** (his bench, build 6334): a marker shows the **↔** arrow over its body and while it moves (the split arrow on its edges, for length), not a hand; right-click on the ruler or on empty space in the marker lane offers only **Add Marker Here…**; a drag along the cycle strip at the top of the ruler sets the loop in and out (on the Snap division, Shift frees it) and its edges drag alone; a click on the ruler or a track while the show plays seeks there and plays on; dragging a **show** onto a track (not a thing a timeline can hold) now says so in the footer and leaves no empty track behind (a drop below the last track already makes its own track, one undo step: now tested). `ShowManager_Test::theMarkerLaneMenuOffersOnlyWhatApplies`, `::aDragOnTheCycleStripSetsTheLoopAndItsEdgesMove`, `::aClickOnTheRulerSeeksAPlayingShow`, `::aShowCannotGoOnATimelineAndSaysWhy`, `::aDropBelowTheLastTrackMakesANewTrack`.
- **Timeline markers: rename in place, drag with snap, follow a cue; the board's CLICK key sounds** (his ask, 2026-12-10): double-click a marker to rename it where it sits (Enter keeps, Esc leaves; Go to Marker is in its menu now); a marker drags with a hand cursor and lands on the Snap division like a clip (Shift frees it), and a click that moves nothing is no longer an undo step; right-click ▸ **Follow cue ▸** a clip keeps the marker at its distance from that clip's start as the clip moves, **Unbind** frees it, and if the cue is removed the marker stays at its last time, unbound (saved with the show; old shows open free). The Timeline's click already sounded; it now also sounds when a board's CLICK is lit, and **Settings ▸ Timeline Click** sets Sound on or off and its Volume. A sound effect on the default output, not an audio engine: no mixing, routing or device choice. Help: shows.md; design: TIMELINE_TRANSPORT.md. `ShowManager_Test::markerDoubleClickRenamesInPlace`, `::markerDragSnapsAndShowsAGrabCursor`, `::markersFollowACueInTheTimeline`, `::theClickSoundsForABoardsClickAndTheSetting`, `Show_Test::markersFollowACue`.
- **The DMX map groups channels by fixture** (his ask, 2026-12-10: "clear by more than mouseover"): Connections' map outlines each fixture's run of channels (an open bracket where it wraps to the next row), alternates a tint between neighbours, writes the fixture's name above its first block when it fits (else cut short, else its id), draws two fixtures on one address in red, and lights the whole fixture when you point at any channel of it (a click keeps it lit); unpatched channels stay plain, the legend has the new marks. Rows are a little taller for the name strip.
- **The Fixtures tab shows how many places use each fixture group** (his ask, 2026-12-10: "how many times used in the show"): a **Used** column on every group row; a group nothing uses reads as a dim dash. A place counts once: a scene or look scoped to it, an RGB Matrix, a Show Tree cue or Looks layer (directly or through a group set), the set, its group master, a control surface fader or flash, a Virtual Console slider, a focus call, a group that holds it as a sub-group, a stage group bound to it. The tooltip lists them by kind (first ten, then "and N more"); double-click the count for the whole list. Built once and kept until an edit; nothing walks the show on a repaint. Help: fixture-manager.md; `GroupUsage_Test` (engine/test/groupusage), `FixtureManager_Test::theUsedColumnCountsWhereAGroupIsUsed`.
- **Take anyone off the stage for a cue: Not on Stage, for every target** (his ask, 2026-12-10: a performer who opens the show should not be on stage in a later number): in the Lighting Studio right-click a target ▸ **Not on Stage in** the blocking / **Back on Stage**; in Default the same menu has **Move in Blocking ▸** (sets and **New Blocking…**: switches the plot and selects the target for a drag) and **Not on Stage in ▸**. Choose a cue in the Show Tree and the stage is drawn as its blocking says (the performer gone, another at a solo mark); an off-stage target is greyed in the Layers list, not offered as an aim target, skipped by the follow spot, and a prop held by it goes too. Default is always on stage; one undo step each; older files and builds show everyone. Show Review's new **BLK-02** warns when a look in a cue aims at someone who is off stage in that cue's blocking. Edit Target now says it edits Default, names the cue's blocking and has a **Move in …** button; a cue's right-click has **Blocking ▸** (several cues, one undo step) and its **Blocking** row moved to the cue page's Edit tab, where it can be found.
- **Sub GO fires a cue's hits when it has no sub-cues** (his ask, 2026-12-10): the Run tab's Sub GO, the X-Touch's F1 and any Sub GO control fire the hits made with + Hit for This Cue while that cue is live -- one as its own trigger would (a Flash while a board key or the Run tab's button is held; from ⌥⌘↩, the pad, a VC cue list, the phone page or OSC, which send no release, a Toggle), several in turn with wrap, starting from the first again when GO comes back to the cue ("Sub GO: hit … (1 of 2)"); sub-cues still win, a cue with neither says so. The cue's and the hit's pages say what Sub GO does, and a hit's page has **Assign to Control…** (it reads Trigger: and the control once it has one) as the right-click does.
- **The X-Touch's view keys pick its run mode, and its Timeline transport works as a DAW's** (his bench, build 6262): **MIDI** is Cues (PLAY GO, REW Back), **INPUTS** the Timeline (Shift + the key in Operate), the mode's key lit and *CU* / *TL* on its display; in the Timeline PLAY plays it, a lone STOP stops it (Shift + STOP is still the emergency stop), CYCLE loops, MARKER marks, NUDGE makes REW / FF step a beat, CLICK flashes on the beat, the jog moves the playhead (faster as it turns faster, a frame a click with SCRUB lit), and the timecode display counts bars and beats or shows the time (SMPTE/BEATS). Design note: docs/design/XTOUCH_RUN_MODES.md.

### Changed
- **A cue is a cue: GO plays a cue's own look, Sub GO its sub-cues in turn, and they can loop** (his ask, 2026-12-15): GO into a Show Tree cue with sub-cues plays that cue by itself; Sub GO then plays .1, .2, .3, and Sub Back from .1 goes back to the cue. A new **At the end** setting on the cue's sub-cues (beside Advance; `subend stop|loop`) is **Stop** (the default: Sub GO at the last does nothing) or **Loop to .1**, saved as End="Loop" (older builds ignore it). Make Sub-cue no longer puts a stand-in sub-cue for the cue's own look. A show from before, where GO played the cue with its first sub-cue, plays the same at every press: a stand-in is taken out, a first sub-cue with looks of its own is folded into its cue, and one that can't be (hits or triggers of its own, on the script, a reusable, a cue that would light differently) keeps the old rule, marked *Older show: the first plays with GO* with **Make 4 a step of its own**; each such cue gets a note. Help: show-tree.md ▸ Sub-cues; design: SUBCUES_DESIGN.md §2.1. `ShowTreePlay_Test::goPlaysTheCueAloneThenSubGoStepsEach`, `::subCuesStopOrLoopAtTheEnd`, `::anOlderShowsStandInIsDropped`, `::anOlderShowsFirstSubCueIsFoldedIn`, `::anOlderCueThatCantFoldKeepsTheOldRule`, `SubCueMigrate_Test`.
- **Leaving Operate always asks** (his bench XT25, 2026-12-15: "pressing operate went back to design w/o warning"): with nothing running, the mode button, the menu, Ctrl+F12, the patch lock's button and a board's Design / Operate key ask *Go back to Design?* (**Stay in Operate** is the default for Return and Esc, **Go to Design** goes). A running show asks Keep Running / Stop the Show and Edit as before, a PIN-locked show its PIN: one question, never two. The phone's toggle skips it. Course lesson 1.5 says so. `MainBar_Test::theModeButtonSwitchesBothWaysAndKeepsItsGuards`.
- **Connections ▸ By universe: Protocol and Target in place of Output** (his bench M10, 2026-12-15: "an output column that denotes protocol .. and a Target column that denotes what"): **P** is the protocol's letter (A Art-Net, S sACN, W WLED, **U** any USB DMX interface, was D, M MIDI, O OSC, **L** OLA, B Loopback), **Target** is only where it goes (an IP, broadcast or multicast; the lantern for WLED; the device for USB and MIDI) and **U** the far end's universe, all three always shown, P first. Double-click edits what the cell shows: P lists the protocols by letter and name, Target is the IP typed in the cell (nodes heard drop down; for a WLED its primary lantern's, no discovery needed, backups kept) or the USB/MIDI device list. **Mode** is spelled out (Standard, not a lone "S" that read as sACN) and off to begin with; the IP column is gone (Target is it). Column choices saved before keep their input side, with U added and Mode dropped. Help: connections.md. `ConnectionsTree_Test::targetSaysOnlyWhereItGoes`, `ConnectionsTree_Test::doubleClickEditsWhatTheCellShows`.
- **A fixture in a group can be a Show Tree layer on its own** (his ask, 2026-12-17: "if I search for wand I can't find it to add"): the Library's group rows open to list their fixtures, in the group's order; the filter finds a fixture by name inside its group and opens the group to it (a group found by its own name stays shut), and dragging the fixture onto a cue makes a layer on just that fixture, as an ungrouped one already did. Help: show-tree.md. `ShowTreeView_Test::aGroupedFixtureIsUnderItsGroupAndMakesALayer`.
- **Dev: the gate pool is watched, and a Mac low on memory is left out before it stalls** (his ask, 2026-12-19): a watchdog on the Mac that runs the pool checks every 15 minutes for what has stopped it before (sleep, network, sign-ins, memory, disk, dead or stuck gates) and puts what needs a person on the /you page; `make presleep` prints the same as a green / red list. The pool skips a Mac once macOS has lost 75% of its RAM to leaks (`GATE_POOL_LEAK_PCT`) and takes it back after a restart. The watchdog force-stops a Universal Control that leaked 8 GB on the Macs `UC_RESTART=` names. `kronk` joins as a Mac picked only by name. docs/dev/POOL_FAILURES.md; `poolwatch.py --self-test`, `gate-pool.sh --self-test`.
- **The course matches 0.6.0 and can be worked through alone** (his ask, 2026-12-22: students run it from start to finish by themselves over the holidays, on Mac, Windows and Chromebook). Lesson 1.1 builds the list `01-Everybody Scream` again, so its cues are 1.0.0, 1.0.1 and 1.0.2 as in every later lesson and file (as written they came out 0.0.1); its Chromebook start file `lesson-1-1-web-start.qlcc` exists. The classroom show opens at Standard, so Lessons 3.1-3.4 and 3.7 can reach the patch, definitions, plot symbols and structures they teach, and Lesson 3.6 opens its own start file, the one that offers the scramble practice. The steps say what the Operate / Design button reads, that Stop takes two presses in Operate, and which tab of the cue page a box is on. Student pages have an **On your own?** note where they assumed a teacher or a partner, and a link to the next page. The install pages are for 0.6.0 and say what to do when Windows blocks the unsigned installer (SmartScreen, Smart App Control, S mode).
- **Dev: bench step D10 is walked in the gate before anyone runs it again** (the step never said Operate lands on the Run tab): `ui/test/benchwalk` drives the whole App with the real menu action, tab bar, Operate button, Library filter and right-click menu, Play Live and Record as a Cue, checks each thing the step says on the screen and the wash on every DMX frame, and saves a picture of the window after every step when `QLC_SHOT_DIR` is set (`--shots`).
- **Dev: the 0.6.0 rig-day bench steps are walked in the gate** (`ui/test/benchwalk`): Art-Net to node IPs on the Connections page, a held GO key, the Run tab's two-press Stop, a click that only picks in Operate, the Blackout key's hold and the Grand Master's pick-up, and Stop All on Light and Switch fixtures, each with a picture of every screen the step names.
- **Dev: 0.7's Space-is-GO in Operate is walked for show safety** (`ui/test/benchwalk`): a Space in Filter the Library, the command line, or on Before the House Opens (from Design, and from the Run tab's ready light) types a space or does nothing, and never GOes; in the cue list and the Run tab's Cue # box (as its tooltip says) it does.
- **Dev: the Mac that starts a pool gate stays awake until the gate ends** (his standing order, 2026-12-14): `gate-pool.sh` runs `caffeinate -ims` on it for the whole run, the wait for a free host included; before, only the Mac doing the building was kept awake.
- **Dev: the check for names that break the Windows build works on the gate pool** (2026-12-19): it listed files with git, and the pool's copies have none, so it had passed every pool gate without reading a file. It now reads any copy, fails when it finds no code, and no longer trips on the words in comments.
- **Script effects rest at 5 Hz away from the rig** (his question, 2026-12-17: "we're not on rig network .. how are we using so much CPU?"): in Design, with no output reaching a device (every output patch pending, held or none) and no rig view with Live on or plot on screen, script effects (pixel chases and the like) work out 5 frames a second instead of 50. Their time is the clock's, so nothing drifts; the full rate is back at once in Operate, and within a fifth of a second when an output connects, input arrives or a view opens.
- **Dev: a Linux gate on the AWS builder waits for it to finish booting** (2026-12-22): a strict run came back `linux=99` ("copy to the Linux host failed") because the instance had just started and answered ssh mid-boot. `gate-linux.sh` now uses an AWS host only once systemd reports the boot done (it counts as up meanwhile, so the gate waits), and tries the copy three times. `gate-linux.sh --self-test`.
- **Dev: a gate that waits for one busy Mac no longer blocks the pool's queue** (2026-12-18): a Mac that frees up goes to the longest-waiting run that can use it; a run limited to newaudio had kept three others from a free evoms for over an hour. `gate-pool.sh --self-test`.
- **Dev: the AWS Linux gate host runs only when a gate needs it** (his ask, 2026-12-18): the gate pool looks `qlc-gate-aws` up by its instance id, starts it when no other Linux host is free, and it powers itself off after 15 minutes without a gate; `make pool-status` shows its state. `graff` joins as a third Linux gate host. `platforms/macos/gate-ec2.sh --self-test`, `gate-linux.sh --self-test`.
- **The contributor and Linux docs say qlcconsole where they mean this app** (his ask, 2026-12-16): CONTRIBUTING.md, the GitHub issue and pull request templates, the Linux man pages and the AppStream listings (the app, the fixture editor and each plugin) spoke of QLC+ where they meant qlcconsole, and sent bugs to QLC+'s tracker and forum; they now name qlcconsole, point at qlcconsole.org and this repo's issues, and keep the credit to QLC+ and its contributors. The app's AppStream screenshots are qlcconsole's own. "Coming from QLC+ 4" lists what's new rather than what's better.
- **Show safety in Operate: a stray click can no longer play, stop or end the show** (UX review, 2026-12-15): in the Run tab a **double-click** on a cue in Operate only puts it on **STANDBY** (GO plays it; in Design it still jumps); **Stop** in Operate takes two presses (the first turns it red and reads **Press Again** for 3 seconds); going to **Design** while cues run asks with **Keep Running** as the default (Return and Esc keep the show) and **Stop the Show and Edit**; **Stop All**'s **Fade and Stop** is on its arrow, so a long press no longer opens a menu instead of stopping. Footer chips (masters held, overrides, test, no output) and a coloured hit that is off now read at 4.5:1 in every theme. Course lessons 1.5 and 3.8 say so. `CueRunner_Test::operateDoubleClickOnlyLoads`, `::operateStopTakesTwoPresses`, `::anOffHitStaysReadable`, `AppViews_Test::leavingOperateMidShowKeepsTheShowByDefault`.
- **Dev: the Stream Deck (Companion) module's packages are past 25 security advisories** (Dependabot, 2026-12-13): `ws` 8.23.2 (a server could exhaust memory with pings; the module only talks to qlcconsole's own Run socket), and in the build tools only `@companion-module/tools` 3.2.2 (`tar` 8.1.8), `cross-spawn` 7.1.2 and `minimatch` 11.0.13. Nothing in the app or its installers changes; the module is not shipped. `npm audit` clean, its 24 node tests pass, `npm run package` builds.
- **Connections ▸ By universe: the universe name stays put while the list scrolls right** (his ask, 2026-12-11): scrolled sideways to the input side (Input, Profile, Feedback, PT, Carries), the name column stays at the list's left edge, row for row; a click on it selects that row (Ctrl adds), a double-click renames it there, and its right-click is the row's own menu. Only By universe; the wiring view is as it was. `ConnectionsTree_Test::byUniverseNameStaysWhenScrolledRight`, `::clickingTheFrozenNameSelectsItsRow`, `::contextMenuOnTheFrozenName`.
- **Close timeline markers stay readable** (his ask: "multiple markers in a small space are hard to read"): each marker is a small flag (Stop Here keeps its stop sign) with its name beside it only where it fits before the next marker (cut short with … when only part fits, hidden when there is no room), so names never overlap at any zoom; pointing at a marker, or at the ruler over its flag, lights it and its tooltip gives the name and start / end times. Rename, drag and the right-click menu are as they were. Help: shows.md. `ShowManager_Test::closeMarkerNamesNeverOverlap`, `::hoveringAMarkerNamesIt`.
- **An older show with the X-Touch's EXT port set up as a board is put right when it opens** (his show, 2026-12-10): EXT is the X-Touch's MIDI DIN port; the V-Pots' Encoder bank and any job on EXT's controls move to the X-Touch's own universe (a job whose control is taken there stays), EXT keeps its patch but is no longer a board, and the footer and the Board Log say so. His V-Pots were on EXT, so they did nothing.
- **X-Touch bench 2 (build 6432): a held MUTE drives its fader and the Run tab's to full, every transport key is lit exactly when it would act, the Run tab's masters in the board's order, and a replugged board is asked whether it is there** (his bench R1.1-R1.5, R1.10, 2026-12-11): while MUTE holds a group at full, the strip's motor fader and its Run-tab fader show full (**FLASH**) and go back to the master's level, which never changes, when let go; REW, FF, PLAY, RECORD, MARKER, CYCLE, NUDGE, CLICK and SCRUB are lit (dim; bright when on) exactly when a press would do something, FF with no marker ahead goes to the end of the show, and a key with no job in Cues is dark; fader 1 is the leftmost master on the Run tab; the X-Touch is sent the Mackie Control device query when patched and when it comes back, its connection query is answered, and for 10 s after it comes back the Board Log counts every message it sends; a MUTE's flash and every footer line a board key causes are in the Board Log.
- **The top bar keeps the keys: Stop, Blackout and Blind are icons, Design / Operate is one button, and the timeline's Play / Stop folds last** (his bench T1, build 6334, 1024 wide: "buttons go into a >> area"): Stop All, Blackout and Blind lose their words (the tooltip and accessible name carry the name and shortcut; Blackout still lights red and Blind blue); the Design | Operate pair is one button that reads the mode you are in and switches on click (same guards, ⌘F12 and Control menu). The Shows transport folds into its ⋯ in this order, least used first: Time division and tempo, Count-in, Click and Snap, A / B, Cycle, To Start; Play / Stop and the clock never fold. `MainBar_Test::theModeButtonSwitchesBothWaysAndKeepsItsGuards`, `::theKeyActionsStayOnTheBarAt1024`, `ShowManager_Test::playStopIsTheLastTransportControlToFold`.
- **An effect saved with no fade setting opens With the Cue's Fades** (his decision, 2026-12-10): an effect on a Show Tree cue whose show file has no fade setting for it (a show from before effect fades) loaded as **At Once**; it now loads as **With the Cue's Fades**, as a new effect is. **At Once** chosen on the effect's row (⋯ ▸ Fade In / Out) is now always written to the file, so it stays At Once after a save and reload.
- **A mixer board's faders are group masters only when you give them one** (his bench, build 6262: "uniquely assigned, not just randomly"): the P1-M and X-Touch no longer put the show's first eight groups on their faders by themselves; give a strip its group on the board's map or, in Design, hold its SEL, turn its V-Pot and push it. Until then the board says *No group masters assigned: pick a strip*, an empty strip shows *--* with its motor down, and BANK pages only the Timeline's tracks. An older show keeps the groups it had on its strips; deleting a group empties its strip.
- **Timeline markers: ⌥← / ⌥→, double-click to jump, and Stop Here** (his ask, 2026-12-07): with the timeline focused ⌥← / ⌥→ (Alt+Left / Alt+Right) move the playhead to the previous / next marker (just after one, ⌥← goes to the one before it, as a DAW; the same path as a board's Rewind / FF); double-click a marker to go to it (rename is now in its right-click menu); a playing show jumps and plays on. Right-click a marker ▸ **Stop Here** makes it a break: playback stops on it, the playhead on the marker, and Play carries on from there; drawn as a red stop sign and a solid line; a running Cycle plays over one inside it; saved with the show (older shows open with none), one ⌘Z step.

### Changed
- **A cue list on the timeline names its cues** (his ask, 2026-12-07): each cue's tick read its number only; it now reads the number then the name from the cue itself (a rename shows at once). Short of room the name is cut with an ellipsis first, then only the number shows; the tooltip over a tick or its label always gives the whole "number name".
- **The timeline's choices are menu buttons, as the Rig Overview's footer** (his ask, 2026-12-07): the show list, Count-in, Snap and Time division were combos; each is now a button reading what is set (**Snap: Beat ▾**, **Count-in: 1 bar ▾**, the show's name) with the choices ticked in its menu, so the bar holds more at 1024 wide. One style app-wide: the rig footer and the timeline share it (MenuButton). The timecode offset's menu ticks the offset that is set.
- **Light on risers no longer shimmers in the Rig Overview** (his report 2026-12-24: "some almost heat interference on the risers when the lights all light it together"): a pool of light that crossed the edge of a riser, a deck or a cyc stopped short of it in saw teeth, and the teeth crawled as the light moved. It now runs right up to the edge, on each surface it reaches. To pay for it, a beam's light is only checked against what stands in its way, and where a gobo lands is kept while the beam stays put. `Monitor_Test::aPoolRunsRightUpToARisersEdges`, `RenderPerf_Test::keptGoboPoolsDrawTheSamePicture`. It reaches the very edge, so no dotted dark line is left in a riser's inner corner or along its back edge, and a riser's own corners are lit to the point, their shadows square: `RenderPerf_Test::aPoolLeavesNoSeamInARisersCorner`, `Monitor_Test::aPoolGoesRoundARisersCorner`.
- **0.7: the cue page's top bar shows all of its text.** In a narrow window the summary (*CUE · List default · ↑2s ↓0s · hold GO*) was cut off top and bottom, and on a Mac the arrow of a lit **MIB** covered its last letter (2026-12-25). `ShowTreeView_Test::theContextBarNeverCutsItsText`.

### Fixed
- **0.7: DDP says when a frame could not be sent** (a gate on brm, 2026-12-31): the DDP output ignored what the OS answered, so a refused send (a full interface queue, no route) left no trace and the frame counted as sent. Now it is logged (the first time, then every 200th), counted, and sent whole again with the next write. `Ddp_Test` waits for a frame's packets as long as a loaded, nice'd gate host needs and always reads what has come (it could miss all three when starved past 300 ms). `Ddp_Test::aRefusedSendIsSaidAndGoesAgain`.
- **0.7: qlcconsole no longer crashes as it quits with a curtain open** (the owner's report 2026-12-30: "last few times I exiting qlcconsole .. it crashed on it's way down"): the footer asked where the curtain was while the show was being put away, and the part that knows had already gone. The footer now stops asking first, and the Run tab, the Rig Overview and any window still open close before the show does. The show was saved before that point, so nothing was lost. `Quitting_Test::aCurtainLeftOpen`, `TrackBack_Test::aCurtainIsAskedForAsTheShowCloses`.
- **0.7: a storm on the network never keeps GO waiting** (from the owner's ask 2026-12-30, "what other creative ways can we use to try to break this tool", as the rest of this block). Network input was read until nothing was left, so OSC or show control sent without a pause left the keys, the screen and GO no turn at all, and a storm of sACN held STOP ALL for a second. Art-Net, sACN, OSC, show control and Enttec wing input each get a few thousandths of a second at a time now; what doesn't fit is lost, as on any full network. A bundle of many OSC messages takes its turns too. `OSC_Test::aBigBundleIsHeardInTurns`, `aStormLeavesTheConsoleAlive` in `OSC_Test`, `E131_Test`, `ArtNet_Test`, `ShowControlUi_Test`.
- **0.7: web pages that ask without a pause don't either**: two pages stuck in a loop kept GO waiting for 8 seconds and more. They get a share of each moment now, on a slow computer too (the longest wait in the test is 0.03 s), and one that falls 5,000 messages behind is closed. A phone that left the Wi-Fi without saying so is closed once 8 MB wait for it, instead of piling up. `WebAccess_Test::pagesThatNeverPauseLeaveTheConsoleAlive`, `::whatPagesSendWhileTheConsoleIsBusyWakesItOnce`, `::whatAPageSendsIsAnsweredInOrder`, `::aPhoneThatTakesNothingIsLetGo`.
- **0.7: the computer's clock can be set, or set itself, during a show.** Set back an hour, boards took no fader pickup, WLED boxes weren't looked for and notices stayed, for an hour. Everything that measures a span now uses a clock that only goes forward. `SteadyClock_Test` also fails a new use of the wall clock with no reason given.
- **0.7: a network that appears during a show can't disturb the output**: the list of its addresses grew under the threads that send. `E131_Test::aNewNetworkMovesNoLineUnderTheSenders`.
- **0.7: a USB DMX interface that hangs holds nothing else up.** Its writes waited for its answer on the thread that sends the universe, so a stuck interface or USB hub also stopped Blackout, the hazards' Kill and every other universe. It is written to on a thread of its own now, and gets the latest levels when it answers again. One that was given up (unplugged, or the app quit) is sent nothing more. Unplugged in the middle of a frame, it is let go of once the frame is through. `HIDRescan_Test::aHungInterfaceHoldsNothingUp`, `::whatAnInterfaceIsSent`, `::anInterfaceUnpluggedMidFrameWaitsForIt`.
- **0.7, Windows: a MIDI board patched while the list of boards is read again is closed first**, so its messages can't come to one that is gone. (No test: it needs Windows' own MIDI.)
- **0.7: a light added from the online library never takes the place of a file you have.** Two lights whose names differ only in a space or a dash (*Par 56* and *Par-56*) would have shared one file in your Fixtures folder; the second now gets one of its own. `FixtureIndex_Test::twoLightsWithOneFileNameAreBothKept`.
- **0.7: a slow OLA node with many universes is read to the end** (GitHub's Mac run, 2026-12-31): asked about all of them at once, the last ones waited in line past their 3 seconds, and the node was taken for one that doesn't answer. It is asked about six at a time now. `OlaNodeCheck_Test::aSlowNodeWithManyUniversesIsRead`.
- **0.7: odd answers from devices and pages are put aside in more places.** A long list of RDM devices still arrives whole while other nodes send half ones, an OLA node is asked about 512 universes at most and an endless answer is given up, a crew PIN isn't looked at while its tries are locked out, a PIN never reaches the debug log, and an effect's answer that says it is longer than it is isn't read. `ArtNet_Test::rdmTodInBlocksOutlastsManyHalfTables`, `OlaNodeCheck_Test::aNodeIsAskedOnlySoMuch`, `WebAccess_Test::theCrewPinLetsASpottersPhoneInAndNoFurther`, `EffectInstance_Test::anAnswerLongerThanItIsIsNotRead`.
- **0.7: the cue names in the Run tab's ON STAGE and NEXT are shown as typed**, whatever signs are in them. `CueRunner_Test::theGlanceSaysWhatIsOnStageAndOnStandby`.
- **0.7: updating on Windows uses Windows' own tools by their own folder**, and a show with a % in its name opens again after the update. `Updates_Test::windowsScript`.
- **0.7: a script that never ends can't freeze the app** (found 2026-12-30): an effect script with a loop that never finishes stopped the whole window, and an RGB Matrix script that did stopped every matrix and then the output. Each call now has a limit (5 s to read a script in, 2 s for an effect's frame, 1 s for a matrix's); one that runs over it is stopped, the footer names it, and it isn't run again until its file changes. An effect whose script fails every frame is named there too: it just did nothing. `ScriptWatch_Test`. [Troubleshooting](docs/features/troubleshooting.md).
- **0.7: opening a file that isn't a show leaves the open show alone** (found 2026-12-30): an empty file, a fixture definition, a venue file or a picture closed the show on the desk and then said only *Unable to read from file*. It now says what the file is, before anything is closed. `Autosave_Test::aFileThatIsNoShowLeavesTheOpenOne`.
- **0.7: an export that didn't fit on the disk says so** (found 2026-12-30): a desk file, fixtures list, cue sheet, patch list, network report, notes, venue or controller test wrote over the old file and could say it was saved with half of it there. The old file now stays until the new one is all written. `DeskRecord_Test::aFullDiskKeepsTheDeskFile`.
- **0.7: a light that a cut-off show file breaks off in is left out** (found 2026-12-30) and named with the other load problems, instead of standing at channel 1 of universe 1. `Doc_Test::loadTruncated`.
- **0.7: an imported fixture group holds its own lights** (found 2026-12-31): a Fixtures List brings its lights in under new numbers, but its groups kept the old ones, which are other lights of this show; a group whose number was taken here was left out and counted as imported. File ▸ Import of a show could leave a group's light at its old number too, when its new one was another's old one, and a group that follows another followed whichever has that number here. `ImportMenu_Test::aFixturesListsGroupsHoldItsLights`, `QxwImporter_Test::groupsKeepTheirLightsThroughChainedRemaps`.
- **0.7: a damaged import says so and takes nothing** (found 2026-12-31): a cut-off Fixtures List brought in half a rig without a word, and a cut-off venue file replaced the show's power distribution with half of its own. Both now say where the file breaks off, and nothing changes. A Fixtures List also names the lights it leaves out because their addresses are taken. `ImportMenu_Test::aCutOffFixturesListImportsNothing`, `PowerDistribution_Test::aCutOffVenueFileReplacesNothing`.
- **0.7: a damaged show where something holds itself opens** (found 2026-12-30): a cue list played by one of its own cues, a sub-cue inside its own sub-cues, or two cues with one id crashed the app as the show opened. The step that comes round is taken out, and each list, cue and layer gets an id of its own. `Doc_Test::aFunctionNeverPlaysItself`, `::aTreesIdsAreItsOwn`.
- **0.7: a damaged number can't keep a show from opening** (found 2026-12-31): a light whose number of channels was damaged to 65,536 or more had that many made one by one, and the show never finished opening. It opens with one channel and is named with the other load problems. A stage size no stage has is taken as the default, and a truss, pipe, platform, set piece, target or light with a length or an angle that is no number stands at 0 there; it was drawn at no place at all, with a nonsense length beside it, and saved that way. A sound's damaged volume is 100% at most, so its fader still fades it; an effect's setting is its default, and a venue's truss height or target is the show's own. On the Show Tree's command line, `hold nan` or a fade of 99999999999 seconds is refused. `Fixture_Test::loadChannelsNoFixtureHas`, `MonitorProperties_Test::gridSizeSavedWholeAndExact`, `RoundTrip_Test::numbersNoStageHas`, `Doc_Test::numbersThatAreNone`, `VenueRig_Test::numbersThatAreNoneAreNotThere`, `QLCPhysical_Test::numbersThatAreNone`, `CommandPath_Test::aTimeHasAnEnd`.
- **0.7: a show from someone else can't take a file of yours with it** when you save it (0.6.2 too).
- **0.7: an effect runs only a script file** (found 2026-12-31): a look whose script is some other kind of file, or one far too big for a script (over 2 MB), says so in place of trying to run it, and so does a helper it needs. The effect list, Export Effect and the script editor read scripts the same way, and the editor no longer offers Save for a file it couldn't read, which put an empty script in its place. A sound is played only from a file. `EffectInstance_Test::onlyAScriptFileIsReadAsOne`, `EffectFit_Test::aFileTooBigForAScriptIsLeftAlone`, `AudioMessage_Test::onlyAFileGetsADecoder`.
- **0.7: three matrix patterns keep up on large grids** (found 2027-01-01): **Random Single** and **Random Fill Single** made a picture for every pixel each time they started over, which took half a second on a 64 × 32 grid and much longer on a larger one, where 0.7's time limit for scripts then stopped them. **ConnectDots** in **Tree (N-1)** mode came close to that limit at its highest settings. They take a few milliseconds now, and look the same. `RGBScript_Test::randomSinglesLightEachPixelOnce`, `::connectDotsTreeIsQuick`.
- **0.7: a busy computer can't get a good script stopped** (found 2027-01-01): the time limit for scripts counted the time that passed, so a large matrix pattern on a computer busy with other work could be stopped, and its matrix stayed dark. It counts the time the script runs now; one that never ends is stopped as before. **Flying Objects** draws the same pictures two to five times faster. `ScriptWatch_Test::oneThatIsHeldUpIsNotStopped`, `RGBScript_Test::flyingObjectsAreQuick`.
- **0.7: an Avolites file (.d4) is taken whole or not at all** (found 2026-12-31) by the Fixture Editor: a cut-off one opened as if it were all there, and a mode without a name lost every mode after it. `QLCFixtureDef_Test::anAvolitesFileIsReadWholeOrNotAtAll`.
- **0.7: on Run, the row of the cue that plays is green at once** (UI review 2026-12-30, as the rest of this block): after a GO only its first cell was, until something else drew the list again. `CueRunner_Test::thePlayingRowIsPaintedWhole`. [The Run tab](docs/features/show-tree.md).
- **0.7: what STOP ALL stopped, and the way back, is always on Run's message row**, before the crash offer and never only in *+2 More*; the line about a show's fixture files waits for Design. `RunTabStable_Test::whatWasStoppedIsAlwaysSaid`.
- **0.7: a hazard the last GO left out says SKIPPED on Run**, with the cue and who wasn't holding, until the next GO; it was a green SAFE there and only the footer said it. `HazardArming_Test::aCueReachedUnheldSkipsTheBurst`, `HazardArmingShow_Test::theRunTabShowsTheStandbyCall`. [Hazards](docs/features/fixture-manager.md#hazards-and-arming).
- **0.7: Dry or Live says what each hazard is now, ticked, and what a click does**: *Switch CO2 jet to Dry Run* read "CO2 jet: Dry Run", as if it were on one. `HazardArmingShow_Test::theRunTabSwitchesDryAndLive`.
- **0.7: a standby call never asks for a button there isn't**: with no **Hazard hold** set on this computer it says so and where to set one; with one, it names the key. `HazardArmingShow_Test::theRunTabShowsTheStandbyCall`.
- **0.7: on Run, a cue's name has the room before its timing and note, and a cue loaded by its number, or the first one in Operate, is brought into view.** `CueRunner_Test::theNameColumnComesFirst`, `::theNextCueIsBroughtIntoView`.
- **0.7: a spotter's phone held with nothing called says LET GO**, not a big HOLDING: a hold down before its call is refused. It no longer says the show has no spotters when the console keeps the names back. `PageScript_Test::theSpotterPageHoldsOnlyWhileTouched`, `::theSpotterPageFollowsTheConsole`.
- **0.7: after a crash, the question is whole, and Design says where the show was.** *Recover the unsaved changes from …?* takes the start-up window's place for its log, with what each answer does under it (it was one line, cut off). The show opened again says *The show was at cue 12 when it stopped*, with **Go to Operate**, and that the unsaved changes are back, with **Save**; before, nothing said it until somebody went to Operate. `Autosave_Test::atStartUpItIsAskedInTheStartUpWindow`, `::afterACrashDesignSaysWhereTheShowWas`. [Getting started](docs/features/getting-started.md).
- **0.7: closing a changed show asks *Save the changes to Dance Night?*** with **Save**, **Don't Save** and **Cancel**, Save being Return's. It asked to save "the current workspace" with Yes and No, and No threw the work away. The same for New, New from Template, Open and an earlier save. `Autosave_Test::theSaveQuestionNamesTheShowAndItsButtons`.
- **0.7: F1 opens help on Windows and Linux** (dead in 0.6 too): the system's own help key is F1 there as well, and an item with the same key twice did nothing. `AppViews_Test::helpOpensOnWhatIsInFront`.
- **0.7: several fixtures, or a folder of them, say what they are and what to do next** in the pane beside the Fixtures list: *8 × SlimPAR Pro H USB*, with **Patch 8 Fixtures…**, **Place on the Plot**, **New Fixture Group from Selection…** and **Fixture Properties…**, as their right-click menu has. It said "1 items selected". `FixtureManager_Test::whatIsPickedSaysWhatToDoNext`. [The Fixtures tab](docs/features/fixture-manager.md#layout).
- **0.7: Add on the Fixtures tab says why it is grey** at Student and in Operate. `FixtureManager_Test::aGreyedAddSaysWhy`.
- **0.7: quiet words can be read in every theme**: a cue already played, a cue's worked-out number, a board that isn't connected and the like were written in the grey of a switched-off control, 1.9:1 on a light page; they are 4.5:1 now and still quieter than the rest. `StateColours_Test::noInformationInTheDisabledInk`.
- **0.7: the numbers on fader strips read in the dark themes** (Grand Master, Simple Desk, a fixture's console): pale on a pale strip, 1.2:1. `FooterContrast_Test::theFaderStripsNumbersRead`.
- **0.7: an empty tick box shows in the dark themes** on Windows and Linux: its edge was a shade of the page, so a setting that is off read as plain text. `MenuDisabled_Test::anEmptyTickBoxShowsOnEveryTheme`.
- **0.7: Connections' DMX map says "sending" only of a universe with an output here**; the others say *preview only*. `ConnectionsTree_Test::theMapSaysSendingOnlyWithAnOutput`. [Connections](docs/features/connections.md).
- **0.7: the show the app starts with has the stage grid File ▸ New gives one**; it was 5 x 5 metres whatever the units. **The plot's ruler numbers keep apart** when zoomed out (*2829303132*): every 2nd, 5th or 10th has one. `CleanOpen_Test::theFirstShowHasNewShowsGrid`, `PlotAlignment_Test::rulerNumbersKeepApart`.
- **0.7: counts read as a person says them**, *1 fixture* and *8 fixtures*, not *8 fixture(s)*. `QLCi18n_Test::aCountReadsAsAPersonWouldSayIt`.
- **0.7: LIVE on the Run tab is green**, as in the footer, and so it is on the phone pages (the owner's pick 2026-12-30, as the next eight): it was red all night beside **STAGE AT RISK** and **STOP ALL**, so red now only means trouble or STOP ALL. `CueRunner_Test::liveIsTheFootersGreen`, `WebAccess_Test::liveIsGreenOnEveryPhonePage`. [The Run tab](docs/features/show-tree.md#the-run-tab).
- **0.7: a new show from a template opens on the stage it made, in the Lighting Studio**, with one line: what is in it, that it is sent to no output yet, and what comes next, with **Go to the Show Tree**. It opened on an empty Show Tree and said nothing. `AppViews_Test::newFromTemplateOpensOnTheStudioAndSaysWhatNext`. [Show files](docs/features/getting-started.md#show-files).
- **0.7: a show that stopped in Operate opens on the Run tab**, still in Design until you say go; it opened on Fixtures. When another computer saved its own version meanwhile, that and where the show was are both said, where the show was first; one took the other's place. `Autosave_Test::afterACrashDesignSaysWhereTheShowWas`, `::startedOnAShowItOpensOnItsPageAndOnRunAfterACrash`, `::theCrashLineStaysBesideAnotherComputersVersion`.
- **0.7: started on a show, the app opens on the page the show was saved on**, as **File ▸ Open** does; started with a double-click on the show, or on the last one, it always went to Fixtures. `Autosave_Test::startedOnAShowItOpensOnItsPageAndOnRunAfterACrash`.
- **0.7: Before the House Opens: Return stays in Design while a line says Not ready**, with **Go to Operate** the button beside it; Return went to Operate whatever the page said. With nothing Not ready it still goes on. `PreshowCheck_Test::returnStaysInDesignWhileSomethingIsNotReady`. [Before the house opens](docs/features/dress-rehearsal.md).
- **0.7: Stop All, Blackout and Blind have their names beside their icons** at the top right of a wide window; in a narrower one, in the status bar and with **Icons only** they are icons as before. `MainBar_Test::theShowControlsSayTheirNamesInAWideWindow`.
- **0.7: the web address asks what you are here to do**: one button each for **Run**, **Crew**, **Spotter**, **Stage manager** and **Focus**. A phone given the plain address got QLC+'s Virtual Console page; that is the link under the buttons now, for every browser, with Simple Desk and Configuration. On the crew network the plain address shows the crew's three pages, where it was refused. `WebAccess_Test::thePlainAddressHasAButtonForEachPhonePage`. [Web access](docs/features/other-improvements.md#web-access).
- **0.7: Connections ▸ Universes is at the Advanced level, and in Classic QLC+**: Devices does everything it does, so at Standard it was two tabs for one job. `Levels_Test::universesIsOnlyAtAdvanced`. [Connections](docs/features/connections.md).
- **0.7: the Timeline's video viewer folds away on a timeline with no video**, where it was a black box over the tracks, and is back as soon as there is one. **View ▸ Video** has it there anyway. `TimelineViewer_Test::itFoldsAwayWhereThereIsNoVideo`. [The viewer](docs/features/shows.md#the-viewer).
- **0.7: a note under the Lighting Studio plot no longer makes the plot jump.** In a small window "Plot locked", "Pasted 2 fixtures…" and the like widened the row under the plot, whose scroll bar came in: the plot got shorter under the mouse, in the middle of a drag, and taller again when the note went. Where the row has no room for the whole note it is now in the plot's corner, over the camera tag, and the plot stays as it is. `Monitor_Test::hoveringThePlotKeepsItStill`, `::theFooterReadoutNeverCoversTheViewControls`.
- **0.7: small wrongs on the command line** (its review, 2026-12-29): `rename` with nothing after it wiped the name (`rename ""` still does, on purpose); `fade 3 5` in a song set cue 1.2.5's fade when it may have meant two times, and now says how to type each; *Towers dim 50 col blu* was offered as *aim 50*; `delay 2` answered *Did you mean “delay”?*; *dimmer 150* looked for a palette called 150; a word it doesn't know was answered with forty others. `CommandPath_Test::renameAloneKeepsTheName`, `::twoTimesOrACue`, `::whatIsWrongIsSaid`.
- **0.7: a ⌘-click on the plot picks with that click** (Ctrl on Windows and Linux): the light was added to what everything else works on one click late, so the last one clicked was left out of the Workbench, Highlight and a command. A plain click on a light on a locked layer was late the same way. `SelectionSync_Test::aCtrlClickPicksAtOnce`.
- **0.7: each computer keeps its own recovery copy of a show** (0.7 review, 2026-12-29): in a synced folder every Mac wrote the one *Show*.qlcc.autosave, so a Mac left open with unsaved changes replaced what a crashed one had not saved, and closing the show on one removed the other's. The copy is now *Show*.qlcc.*computer*.autosave; the app only writes over or removes its own, and leaves it alone when nothing has changed. Opening the show says when a copy was made before the show was last saved, or by another computer (by name), and then Return opens the saved show; unsaved work is offered even when another computer saved later, which it never was. A *Show*.qlcc.autosave from an older build is still offered. `Autosave_Test::eachComputerWritesItsOwnRecoveryCopy`, `::aCopyWithNothingNewIsLeftAlone`, `::anotherComputersWorkIsSaidToBeThat`, `::workFromAnOlderVersionIsSaidToBeThat`, `::anOlderBuildsAutosaveIsStillOffered`, `::theAppOpenTwiceKeepsACopyEach`.
- **0.7: recovering a show that never had a name no longer mixes it with the last show** (0.7 review, 2026-12-29): with **Open the last show** on, or a show after `-o`, that show was loaded on top of the recovered one, the footer said Saved, and Save wrote the mix over it. The question now says the show has no name yet and which one won't be opened, and nothing is opened over it. **Don't Recover** keeps the copy under a dated name; *No* deleted it, and it was the only one. `Autosave_Test::anUnnamedShowRecoveredIsNotOpenedOver`, `::anUnnamedShowNotRecoveredIsKept`.
- **0.7: a follow spot never changes where the show has its subject** (found building a show on 8478, 2026-12-29; in 0.6 too): with no stick touched, a cue whose spots follow someone wrote that person's place into the **next** cue as it ended. A move recorded there (*target ES-Witch to DSC*, 15 cues) was gone with no message and nothing to undo; where the next cue was in Default, the person's home went, and every place recorded from it shifted with it. The stick now only flies the subject, over what the show has: saving in the middle of it, **Persist**, a quick GO, or dragging the person on the plot meanwhile all leave the show as you made it; an undo on the plot leaves the person with the spot, unless it is their place it takes back. If the next cue moves the person, the lights go there over its fade, and the stick goes on from there. With **Persist**, where you drove someone is no longer saved with the show, and lasts until a cue moves them or you change between Design and Operate. Help: stage-targets.md "Moving a follow spot". `Blocking_Test::flyingASpotNeverWritesTheShow`, `aRecordedMoveOutlivesTheFollowSpotBefore`.
- **0.7: a follow spot starts where the cue puts its subject, or where it last had them** (the owner's rule, 2026-12-29). A cue that moves the person always wins, also when you go back to it: with **Hold Last Position** the spot used to start wherever a beam was last driven, even on someone else and even in a cue that moves the person it follows. A cue that doesn't move them starts where a follow spot last had **that person** in this run, else where the show has them. While a cue moves the person the lights follow; **push the stick and it takes over from where the spot is at that moment**, where it used to jump to the end of the move first. A stick already held over as the cue starts lets the move finish, until you push it again. A light that is dark comes up already on the person; one that is lit moves there over the cue's fade. **Move in Black** waits in the same place. Help: stage-targets.md "Moving a follow spot". `Blocking_Test::aFollowSpotStartsWhereItsCueSays`, `aPushedStickTakesOverFromACuesMove`, `aCueThatPlacesTheSubjectAgainHasTheSay`.
- **Lights turn straight to where a cue moves their target** (found 2026-12-29): when a cue moved a target over a fade and a look already up was aimed at it, the first such move swung lights that have fine pan and tilt end to end, over and over, until the fade was done; they ended in the right place, and the next move of the same look was right. A light's coarse and fine now fade as one number, as they do when a look starts. `Blocking_Test::aHeadGoesSteadilyWhereACueHasItsTarget`.
- **0.7: Move in Black waits where the next cue has its target** (found building a show on 8478, 2026-12-29): with a move in the next cue (*target Announcer to DSC*), a dark light was sent to where the target stood in the cue playing, or wherever the plot showed it, so it came up on the GO still turning to the new place. It now waits at the next cue's place. `Blocking_Test::aDarkLightWaitsWhereTheNextCueHasItsTarget`.
- **0.7: an undo on the plot takes the lights along:** a target's place put back by undoing (or cancelling) its dialog moved the target on the plot, and the lights on it stayed where they were until the next cue. `Monitor_Test::anUndonePlaceTakesTheLightsWithIt`.
- **0.7: deleting a light or a fixture group can be undone, and says what uses it** (review of 0.7, 2026-12-29). ⌫ and **Delete…** on Fixtures asked *Do you want to delete the selected items?* and nothing brought them back. The question now names what goes and the cues that use it, with **Cancel** as the button Return presses, and it is the same question from every right-click menu. ⌘Z brings them back whole, on Fixtures, in the Lighting Studio, in the Show Tree and in Build: the address, the place on the plot, the aim, the circuit, the groups, and what every scene, effect and cue held for them. A light whose address something else took meanwhile comes back without it, and the message says so. **Return to Inventory…** and renaming from a menu are undo steps too. `Doc_Test::deletedFixturesAndGroupsComeBackWhole`, `FixtureManager_Test::deletingIsOneUndoStepOnBothHistories`, `::theDeleteQuestionNamesWhatUsesIt`. [Deleting](docs/features/fixture-manager.md#deleting-fixtures-and-groups).
- **0.7: a deleted fixture group leaves the list** (review of 0.7, 2026-12-29): its row stayed on Fixtures, and clicking it showed another group's page. `FixtureManager_Test::deletingAGroupRemovesItsRow`.
- **0.7: a new light never takes over a deleted light's cues** (review of 0.7, 2026-12-29). A new fixture could be given the number of one deleted earlier, and every cue still on that number lit the new one. A deleted fixture's number is now kept back, in the saved show too, as a deleted group's already is. `Doc_Test::aDeletedFixturesNumberIsNotGivenAgain`, `::aFixtureNumberACueNamesIsNotGivenAgain`.
- **0.7: ⌘Z in Connections keeps the patch of boards that aren't plugged in** (review of 0.7, 2026-12-29). Undoing any change to a universe forgot the board, node or feedback it was keeping for later, and could put a patch on whichever device had the old one's line number. What the change didn't touch is now left alone, a device is found by its name, and one unplugged since stays kept until it is back. `PatchUndo_Test::undoKeepsAnInputThatIsntPluggedIn`, `::undoFindsTheLineByItsName`.
- **0.7: one ⌘Z in the Lighting Studio takes back one thing, and ⇧⌘Z does it again** (review of 0.7, 2026-12-29). Adding a truss, a riser, a person, scenery or lights from the Inventory wasn't an undo step, nor was **Delete** in a right-click menu or **Remove Selected**, nor adding, deleting or renaming a plot layer; ⌘Z then went back past all of them to the last step there was. Each is a step now, and every change to the plot can be redone. **Remove Selected** takes every selected light, not one, and deleting a target by ⌫ names the scenes aiming at it, as its menu does. `Monitor_Test::addingTrussesIsAStepEach`, `::deletingFromTheMenuIsAStep`, `::plotLayerChangesAreSteps`.
- **0.7: deleting a timeline shows the one that is left** (review of 0.7, 2026-12-29). Deleting the second of two left the Timeline page with the deleted one's tracks, which did nothing, and the picker could not get off them. The page now shows the other timeline, and **Undo** brings the deleted one back. `ShowManager_Test::deletingTheSecondTimelineShowsTheFirst`, `::undoBringsADeletedTimelineBack`.
- **0.7: STOP ALL darkens an effect that plays on several layers** (review of 0.7, 2026-12-29): with one effect on two or more layers of a cue, and an Out time on the cue, only the first layer was stopped and the rest went on moving over the Out time. Every layer is dark at once now. `EffectEnds_Test::stopAllCutsAnEffectOnEveryLayer`.
- **0.7: the first GO in Operate always plays the show's first cue** (review of 0.7, 2026-12-29): one click on a cue in Run, while in Design or Rehearsal, puts it on standby, and it stayed on standby in Operate, so the show could start in the middle. A cue loaded there is let go of on entering Operate; one loaded in Operate stays. `ShowControl_Test::aShowNeverStartsAtTheCueLoadedWhileWorking`.
- **0.7: the last cue stays up when its auto-follow time is over** (review of 0.7, 2026-12-29): with no cue after it to follow, or only skipped ones, the list ended by itself: the stage went dark and the next GO played cue 1. It stays up now, as it does on a GO. A cue put back after it later plays on GO. `EffectEnds_Test::theLastCueStaysUpWithAnAutoFollow`.
- **0.7: Back doesn't play a finished effect again** (review of 0.7, 2026-12-29): Back from a cue that let an effect go to one that only tracks it, or a jump to that one, fired a Once strobe or breath again. It shows the effect as finished, on its last frame or let go of. Fire Spread and Lightning Spread, which find their own end, still play. `EffectEnds_Test::backNeverPlaysAFinishedEffectAgain`.
- **0.7: Fade and stop fades what an effect holds** (review of 0.7, 2026-12-29): a light an effect held low came up to the level under it and then faded, and one lit only by an effect cut. Every light fades from where it is, over the time you pick; a cue's own longer or shorter Out no longer changes that. A GO while it fades plays as ever. `EffectEnds_Test::fadeAndStopFadesWhatAnEffectHolds`, `::aFadeAndStopIsTakenOverOrCut`.
- **0.7: a hit's level tried on the board no longer lands in the show from another cue** (0.7 review 2026-12-29): in Show Tree mode, a hit's fader moved and not stored stayed set when you went to another cue, and the next **ENTER** there wrote it. It is let go with its cue, the board's mode or Design / Operate, as a layer's ride is, and the footer names it. `SurfaceSim_Test::aHitsTriedLevelLetsGoWithItsCue`.
- **0.7: a layer tracked in from a song's tenth cue or later names the right cue on the strips** (0.7 review 2026-12-29): from 1.1.10 the X-Touch and the iCON P1-M read *T1.1.1*, another cue. They read *1.1.10* (blue on the X-Touch still says tracked), and a number too long for six characters keeps its end, *.10.12* for 1.10.12. `SurfaceSim_Test::theMcuScribbleStripSaysTheNames`.
- **0.7: levels stored from a board or Edit Live have names that tell them apart** (0.7 review 2026-12-29): every one was *Edit Live level* (a game controller's, *Refined position*), so the Library's rows read the same. They are named as a value you pick on the cue page is: *78% · 7.0.3 Verse 1 Towers*. Values stored before this keep their names. `EditLive_Test::aStoredValueIsNamedForWhatItIsAndWhere`, `RefineSession_Test::zoomAndFocus`.
- **0.7: an X-Touch that drops off USB comes back in the mode it was in** (0.7 review 2026-12-29), on the same bank: it came back in Cues, so its faders edited no layer until **AUDIO TRACK** was pressed again. So does any board with modes. `SurfaceSim_Test::theXTouchComesBackInTheModeItWasIn`.
- **0.7: an X-Touch that does not come back after its cable is pulled says what to do** (recorded twice on a Mac, 2026-12-17): put back with its power left on, its own USB hub does not reconnect until the board is switched off and on, and nothing qlcconsole sends can change that. Still gone after 10 s, the Board Log says to switch it off and on, and the footer's red chip for a missing X-Touch says the same. The Board Log's "Gone" line is in the board's own log file now, not a "universe-N" one. `SurfaceSim_Test::anXTouchStillGoneIsToldToBePowerCycled`, `::anXTouchBackInTimeIsNotToldToBePowerCycled`.
- **0.7: Step Between shows each palette as it looks as a layer's colour** (found in the 0.7 review 2026-12-29): a step kept only its red, green and blue, so on RGBW lights a white step left the white LED off, amber and UV were lost, a gel was not matched to the light, and on a Black step the layer's own colour showed through. A step now uses the light's white, amber and UV LEDs and its match for a gel or a Kelvin white, and Black is dark. **It changes a cue only where Step Between plays such a colour** (white, amber, UV, a gel, Black, or a palette from an older build with no word on white); plain colours from the picker play as they did, and no other effect changes. `EffectInstance_Test::paletteStepsShowEachPaletteAsALayersColour`.
- **0.7: Show Review knows the hit buttons** (0.7 review): it said *nothing can fire it* of hits on H1 to H4 and Show 1 to 4, which the game controller plays in every show, and of those on a key of this show's board. **VC-03** now lists only a hit with no button anywhere and says the Run tab still plays it; **CUE-15** no longer calls the keyboard the only way to Sub GO. `ShowReview_Test::vc03KnowsTheHitButtons`.
- **0.7: a row in Show Review goes to the right place and changes nothing by itself** (0.7 review): a failed effect opened the light of the same number (it opens the palette), a venue's clash opened Fixtures (it opens the venue), and a double-click on reusable fades (**CUE-18**) changed them at once. Only that row's **Fix** does now, and it says what it did. Where a fix is the footer's own, the menu names it (**Number Them**) in place of *Go There*, and a dozen *How to fix* lines that named places the app no longer has are rewritten. `ShowReviewPanel_Test::fadesOfAReusableChangeOnlyOnFix`, `aFixIsNamedForWhatItDoes`.
- **0.7: marked Not a Problem, it no longer turns the footer red** (0.7 review): a light inside a deck, a universe with no output or fixtures of one name went on counting in the footer, on the Run tab's badge, in Before the House Opens and on the phones after Show Review had it answered. It stays at the end of the footer's list as *Not a Problem* and counts again when reopened or when what it is about changes. `AppViews_Test::aProblemMarkedNotAProblemIsNotRed`, `PreshowCheck_Test::anAnsweredUniverseIsReady`, `ShowReview_Test::aFooterEntryIsAnsweredByItsFindings`.
- **0.7: an armed hazard is yellow on the stage manager's page, as on its spotter's phone** (0.7 review 2026-12-29): *Armed ✓* and *Holding ✓* were green, which everywhere else means it can't fire, and *Locked out* was red. Locked out is the green one now; red is only a hazard with no spotter. Help: show-control.md "The stage manager's view". `PageScript_Test::theCallsPageShowsWhoStandsByAndWhatComes`.
- **0.7: a hazard only a sub-cue fires is on its spotter's phone** (0.7 review 2026-12-29): the next cues that fire it named a cue list's own cues only, so a laser in 4.2 was missing, and its spotter was never told. Sub-cues are listed by their number, also with their cue on the stage manager's page, which says what **Sub GO** plays next. A cue skipped tonight is no longer listed. What fires, and who must clear it, is as before. `HazardArming_Test::theCuesThatFireAHazardNameItsSubCues`, `WebAccess_Test::hazardsInSubCuesReachTheirSpotters`.
- **0.7: a relay or curtain hit fired from a phone or Companion lets go when its place ends** (0.7 review 2026-12-29): the hits of a cue that moved a curtain or switched a relay stayed on after GO, and the button that fired one then refused to turn it off. It lets go as a level hit does, and a hit still on can always be let go. Help: show-control.md "What the keys and dials do". `WebAccess_Test::aHitFiredFromThePageEndsWithItsPlace`.
- **0.7: a board plugged in while the show has a PIN works** (0.7 review 2026-12-29): one new to the computer had no GO, Back, STOP or Grand Master, and a spare put in for a dead board had none either, with nothing said. It sets itself up as with no PIN, **Undo** included. Hazard keys are still never given by themselves, and any change you make still asks for the PIN. Help: control-surfaces.md. `SurfaceSim_Test::aBoardSetsItselfUpWithAPinSet`, `::aBoardSetUpBeforeThePinStaysUnderIt`.
- **0.7: Before the House Opens doesn't count another desk's boards as missing** (0.7 review 2026-12-29): with the X-Touch left at home the show computer always read *STAGE AT RISK*. A board that is another desk's, or Not Used on This Computer, is named on the line and is not a problem. `PreshowCheck_Test::padsPresent`.
- **0.7: Rehearsal to Operate gets the checks Design to Operate has** (0.7 review 2026-12-29): **Before the House Opens** comes up first (**Stay in Rehearsal** goes back), Blind and Edit Live go off, and the footer no longer says editing is open. `AppViews_Test::rehearsalToOperateOffersThePageToo`, `EditLive_Test::goingOnToOperateFromRehearsalTurnsItOff`.
- **0.7: the mode button's ▾ menu asks before leaving Operate**, as the button does: **Design** in the menu went there at once (0.7 review 2026-12-29). `MainBar_Test::theModeMenusDesignAsksAsTheButton`.
- **0.7: Import… of a desk file asks before it replaces this computer's desk** (0.7 review 2026-12-29): one click threw away its GO, STOP and spotter keys, with no Undo. It now names what goes and what comes in its place, with **Replace This Desk** and **Cancel**; an empty desk isn't asked about. `DeskSetup_Test::anImportOverASetDeskAsksFirst`.
- **0.7: Remap Fixtures… says when it can't be used** (0.7 review 2026-12-29): on a show with cues it gave every light a new number and left the cues, and a hazard's spotters, on the old ones. There it now says so and points to **Model & Mode…**. Help: fixture-manager.md. `FixtureManager_Test::remapIsRefusedOnAShowWithCues`.
- **0.7: Screens only holds with the Workbench open** (0.7 review 2026-12-29): with a cue open in the Workbench in the Show Tree, the next cue clicked lit the rig although PREVIEW said **Screens only**. A click, an edit, Solo and an effect in Design Effect now stay in the rig views, and the Workbench has the **On stage | Screens only** pair at its top. Play and Replay there turn it back to On stage, as on the cue's page. Help: show-tree.md "Working on a cue in the Workbench". `ShowTreeWorkbench_Test::screensOnlyHoldsWithTheWorkbenchOpen`.
- **0.7: Make Sub-cue never ends a cue's crew calls or Timeline action unsaid** (0.7 review 2026-12-29): a sub-cue can have neither, and they were gone without a word. The cue now stays a cue, and the message names the crew station and what to do first; a Called at time from Rehearse still goes, and it says so. `ShowTreePlay_Test::aCueThatCallsTheCrewStaysACue`.
- **0.7: ⌘C, ⌘V, ⌘D and + Cue work on a song's row** (0.7 review 2026-12-29): copy and duplicate did nothing there, so the next ⌘V pasted whatever was copied before, and **+ Cue** was grey although the row said to use it. A song's copy is a new last song of the list, and its right-click menu has the three. What can't be copied now says so, and what ⌘V still holds. `ShowTreeSectionsUi_Test::aSongsRowCopiesPastesAndDuplicates`, `plusCueOnASongsRow`.
- **0.7: `loop off` ends the loop from any cue in it** (0.7 review 2026-12-29): on a cue inside a loop it answered ✓ and the loop stayed, because a loop is kept on its last cue. It now ends the loop round that cue (the inner one first) and names the cues; on a cue in no loop it says so. `CueLink_Test::loopOffOnAnyCueOfTheLoopEndsIt`.
- **0.7: a renamed cue has its new name at the top of its page at once**, and a long message leaves the **Production** picker where it is (0.7 review 2026-12-29): the page's top line kept the old name until another cue was clicked, and *Changed …* pushed the picker into ». `ShowTreeView_Test::aRenamedCueIsRenamedInTheContextBar`, `MainBar_Test::theProductionPickerStaysBesideALongMessage`.
- **0.7: moving, copying, swapping or deleting a cue that moves a target moves no other target** (0.7 review 2026-12-29). A cue's set holds the place of everyone, so a pasted cue sent Bob back to an old place, and with Ann's cue deleted the next one still moved Ann. Each cue now keeps its own moves, wherever it goes. `Blocking_Test::aCueTakesOnlyItsOwnMovesAlong`, `::aSetNamedByCuesStaysWhole`, `::aMoveSaidAgainIsNotLost`, `::inOperateWhatIsOnStageStays`.
- **0.7: a cue typed by its number fades** (0.7 review 2026-12-29): `cue 1.0.9 "Verse"`, a new song's first cue and cues made from the script snapped, where **+ Cue** took the fades of the cue before. They all do now. Lessons 3.8 and 3.9's shows have the fade too: *Slow Dance* comes in over 1 second. `CopyCues_Test::aNewCueByItsNumberFades`.
- **0.7: a copied cue doesn't take the original's time** (0.7 review 2026-12-29): a copy kept its timecode, so the original never went, and kept *Play timeline*, so GO on the copy started the song again. A cue list copied beside its original doesn't follow timecode, where both ran at once. The line says so. `CopyCues_Test::aCopyLeavesTheTimeAndTheTimeline`, `::aCopiedListDoesNotFollowTimecodeToo`.
- **0.7: a copied cue brings its sub-cues and hits** (0.7 review, his choice 2026-12-29), every way of copying: ⌘C and ⌘V, ⌘D, `dup`, `copy … to`, `after`, one cue or several, and the cues of a copied song or list (they left their hits). Onto a cue that is there, the question says what goes and what stays (*It has 3 sub-cues and the hit H5 clap. It keeps its number, name and other hit.*), and the same copy again doesn't make the hits twice. What can't come (a sub-cue has no sub-cues; the original's timecode and link; a song's or a list's own hits) every way of copying says, where only a typed copy of one cue did. Copying a cue with its hits and sub-cues selected too makes one cue; it made each of them a cue GO played. `CopyCues_Test::aCopyBringsItsSubCuesAndHits`, `::ontoACueItsSubCuesAndHitsToo`, `::aCopiedSongOrListBringsItsCuesHits`, `::whatFiresACopiedHitIsItsOwn`, `::whatIsLeftBehindIsSaid`, `::aCueWithItsOwnRowsIsOneCue`, `Blocking_Test::aSubCuesMoveComesWithItsCue`, `ShowTreeView_Test::copiesInTheTreeSayWhatStaysBehind`.
- **0.7: a note on a layer goes with the layer** (0.7 review 2026-12-29) to another cue, into the layer it is merged with, or with its cue in a swap. It read *(deleted)*, and the next save dropped it. `CopyCues_Test::aLayersNoteGoesWithIt`.
- **0.7: the last 10 saves of a show are kept, and File ▸ Earlier Saves opens one** (the owner's yes, 2026-12-29, to "Keep the last 10 saves of a show?"): each save puts the one it replaces in the folder Earlier Saves beside the show, named by when it was saved. The last save of each day is kept too, for the last 14 days with one, so ten quick saves can't push out yesterday's (the owner's "saves: yes", the same day). The list has each one's day, time and number of cues; choosing one opens it as the show, and nothing is replaced until you save, which keeps that one too. Looking through them asks nothing. In a synced folder two computers keep one file for one save, and only files the app named are ever removed. A show that can't be read offers the save before it. `EarlierSaves_Test`.
- **0.7: two computers that saved the show before either had the other's: the app says so, and File ▸ Earlier Saves has the other version** (found 2026-12-30, two computers saving one show in a synced folder). Saving at the same moment, or with one of them off the network, a sync program keeps the later save as the show and puts the other in a file beside it (Syncthing's *sync-conflict*, Dropbox's and Nextcloud's *conflicted copy*). Nothing in the app told anyone, so that computer's last changes looked lost. A line above the tabs now says so until that version has been opened, with **Open the Other Version**; it is listed as **Other Version**, opens as the show, and is never removed. `EarlierSaves_Test::whichFilesWereSavedApart`, `::aVersionSavedApartIsSaidAndOpens`, `::aVersionSavedApartComesWhileTheShowIsOpen`.
- **0.7: Save As asks "new version of this show, or a new show?"** (the owner's yes, 2026-12-29) when it has spotters on phones: it offered new QR codes, and Return said yes, so printed cards stopped working in the next version. **New Version of This Show** is first and keeps the codes, **New Show** gets its own, and **Cancel** saves nothing. A show that was never saved isn't asked. `ShowFiles_Test::saveAsANewVersionKeepsThePrintedCards`.
- **0.7: Save takes what you are still typing** (0.7 review, 2026-12-29): a cue's note, name, number or time typed and not left yet was on the screen and not in the file, the footer said Saved, and quitting didn't ask. Save, Save As, New, Open, quitting and a save by signal take it now, a name typed in the tree's own row too, and the field keeps the keyboard. The recovery copy has a note still being typed. `FooterSave_Test::savingTakesWhatIsBeingTyped`, `::savingTakesANameTypedInTheTree`, `::theAutosaveTakesANoteButNotHalfANumber`.
- **0.7: opening another show, or an earlier save, clears what the command line last said**: it went on saying “✓ New cue 1.0.10” about a cue that isn't in it, and a question still waiting there (*copy cue 1 to 2* over something) was answered by **y** in the show opened after. Build's line too. `ShowTreeView_Test::anotherShowDropsTheLinesAnswerAndItsQuestion`.
- **0.7: Open Recent is greyed in Operate, as Open and New are**: it still opened, and one click there closed the running show, without a question when the show had no unsaved changes. `EarlierSaves_Test::notInOperate`.
- **0.7: a save can't leave you with no show file** (0.7 rehearsal, 2026-12-29): the old file was removed before the new one took its name, so a crash between the two, or two copies of the app saving one show at the same moment, could leave neither. The new file now replaces the old one in one step. `Autosave_Test::thereIsAShowOnDiskAllThroughASave`.
- **0.7: no empty hole down the middle of a cue's Tracking tab**: *Tracked in* kept the height it had while the page was narrow, or on a cue that tracks more in, so *Next cue receives* could be out of sight on a big window. `ShowTreeView_Test::trackedInTakesOnlyTheRoomItNeeds`.
- **0.7: the plot's toolbar fits a small window** (fresh walk 2026-12-23): with Plot layers and Inventory both open at 1024 wide, the row under the Lighting Studio plot was half hidden by its own scroll bar and View was off the end. **View** and the turn button now move down beside the position readout when the row is short of room, and the row is never squashed. Overlay, View and the readout are also readable in a light theme (they were black on dark). `Monitor_Test::theFooterReadoutNeverCoversTheViewControls`.
- **0.7: Design Effect has the room it needs, and stays on what you kept** (fresh walk 2026-12-23): opened from the Show Tree it could be left with ~470 px, even in a window 1860 wide, and the effects' names were cut off; the layers beside it now stay narrow or step aside. After **Keep on This Layer** the page went blank with every button grey: it now shows the effect you kept, and keeping again changes that one, so picking another kind of effect replaces it. `EffectDesigner_Test::theDesignerHasRoomInTheShowTree`, `::theShowTreeOpensItOnALayer`.
- **0.7: Highlight, Flash and Park work on the layer you have open** (fresh walk 2026-12-23): in the Show Tree they stayed on whatever was picked last on the plot, so editing one layer lit another. In Design, picking a layer selects its lights (the footer's *Selected* names them); picking a cue changes nothing. A Highlight left on follows to the next layer, and goes off rather than light a hazard or stage machinery. Help: show-tree.md "The programmer strip". `ShowTreeView_Test::highlightFollowsTheLayerPicked`.
- **0.7: a colour with no level says so** (fresh walk 2026-12-23): Blue on a layer with no Dimmer left the stage dark and nothing told you. The layer's row in the Looks column reads *no level* (click it to set one) and its page's Dimmer row says the lights stay dark, unless another layer or an effect of the cue may light them. Help: show-tree.md "What each cue looks like". `ShowTreeView_Test::aColourWithNoLevelSaysItStaysDark`.
- **0.7: the Looks column shows effects** (fresh walk 2026-12-23): a cue whose only change was an effect looked the same as the cue before it. A layer's row, a tracked one and the cue's own now say *fx Color Chase* (*fx ×2* for two), short *fx* where there is no room. Help: show-tree.md "What each cue looks like". `ShowTreeView_Test::theLooksColumnShowsEffects`.
- **0.7: Add Fixture's search finds what you type, and never adds a fixture you didn't pick** (fresh walk 2026-12-23): any words of the maker and model, in any order (*mega american*; it had to be one run of letters in one of them), the matches open, and the count is theirs (it said 1793 whatever was typed). **Return** in the search box picked nothing and added a generic dimmer called *Dimmers*; it picks the first match, and a second Return adds it. `AddFixture_Test::searchNeverAddsAModelNobodyPicked`.
- **0.7: effects say their whole description** (fresh walk 2026-12-23): an apostrophe cut it short (*Palette Steps: "Steps through the look"*), and long notes stopped at their first line. The effect browser's **Sound & MIDI** tab reads so, not *Sound _MIDI*. `EffectFit_Test::everyEffectSaysItsWholeDescription`.
- **0.7: Rehearsal says so** (fresh walk 2026-12-23): with a Show Tree cue put on stage in Rehearsal, the footer said *Stage: no cue list*; it names the cue, as in Design, and follows a rename. With nothing on, it says *Stage: nothing on*, which is true with a cue list in the show too. The lock bar on Fixtures and Connections says *Rehearsal: the patch is locked*, and its text is readable in a light theme.
- **0.7: messages name the tabs as they are now** (fresh walk 2026-12-23): *Patch it in the Fixture Manager*, *the Shows tab* and *Inputs/Outputs* say Fixtures, Timeline and Connections, and a narrow window's tab reads Timeline, not Shows. `MenuWords_Test::noTextNamesATabThatWasRenamed` keeps it so.
- **0.7: the footer sees an output as soon as you set it** (found writing "Your first rig", 2026-12-26): give a universe its output on Connections' Devices page and *1 universe with fixtures but no output* stayed up until a fixture changed. The footer now looks again after any output is set, removed or sent to another address, from any page. `AppViews_Test::anOutputGivenInConnectionsClearsTheFooter`.
- **0.7: Level… and Colour… set what they show** (found writing "Your first rig", 2026-12-26): on a layer with no level yet, **Level…** opens at 100%, and Apply without moving it set nothing, so the lights stayed dark. Apply now sets the 100%, and **Colour…** its white. Help: show-tree.md "Three cues with the mouse". `ShowTreeView_Test::aPickerSetsWhatItShowsWhenThereIsNoneYet`.
- **0.7: messages that said no and stopped there** (fresh walk 2026-12-23): no room for a clip on the Timeline says how big a gap it needs and where to look; a video that can't play says what to convert it to; **+ Layer** with a Library folder highlighted says it is a folder; the venue menu of a show not saved yet says to save it first; an empty Show Tree only offers **Upgrade This Show…** when there is something to upgrade.
- **0.7: Hold at end holds a timeline of group looks** (found writing What Wins, 2026-12-27): it only knew lights that a scene holds levels for, so a timeline whose scenes or cue list are all looks on groups, as the Show Tree and Build make them, went dark at its end in Operate. Its lights stay up now, until a cue uses them, STOP ALL or **Clear Hold at End**; the timeline started again lets them go. A Show only light is still never held. `LastLookEffect_Test::aTimelineOfGroupLooksHoldsItsLastLook`.
- **0.7: a cue takes its lights from Hold at end** (found writing What Wins, 2026-12-23): after a timeline ended and held its last look, a dimmer Show Tree cue came out at the held level, because only scenes with levels of their own let the hold go. A layer's groups count now; lights the cue doesn't use keep holding. `LastLookEffect_Test::aShowTreeCueTakesItsLightsFromTheHold`.
- **0.7: a one-shot strobe ends dark** (his hit, 2026-12-23: "that's sposta be a one shot strobe .. not a flashing"): the *Strobe* preset, or a Dimmer Phaser on **Square** or **Saw Down**, run **Once** or **N times** with **At the end: Hold**, came back to full on its last frame and stayed there. It ends on its floor. And a counted Square flash is lit for at least two frames: a tenth of 8 a second fell between frames and could be missed. One that loops plays as before. `EffectInstance_Test::strobeFlashesACountedNumberOfTimes`.
- **0.7: a quick push of an X-Touch fader is picked up at once** (the owner's report 2026-12-26: "if I move washes .. sometimes it doesn't pick it up"): the board reports a fader's first steps before it reports the hand on it, and a first step of more than 1.6 % was taken for a fader that stood somewhere else, so the move was refused and the motor pulled it back. The app now goes by where it sent the motor, on a layer's, a light's, a colour's and an effect's fader. A report no hand makes in one step still waits, so the stage never jumps.
- **0.7: an X-Touch that comes back from a USB drop and says nothing is asked again**, for about a minute, instead of once (2026-12-26: silent after its cable went for 3 s).
- **No crash when a web command presses an animation's knob as if it were a button.**
- **No crash from a web cue list with nothing attached**, or from tapping a cue that has since been deleted.
- **The web command getWidgetFunction answers for the show's first function** (ID 0), not "Undefined".
- **Opening the web Virtual Console leaves a disabled frame disabled**: its buttons and sliders were live again on the computer too.
- **The web cue list shows ∞ as the duration of a cue that waits for GO**, and only there: it went by the cue's fade out.
- **The web Virtual Console doesn't slow down as pages are opened**: each load or reload made every change go out once more to every browser.
- **The web Simple Desk redraws the right page after a channel's reset**: it showed the page and universe the computer was on.
- **The web Simple Desk's last page**: Next and Previous reach it, and it stops at channel 512 instead of going on into the next universe.
- **The web Simple Desk can't stop the show's output**: asked for a channel in a universe the show doesn't have (an old page, or another program using the web commands), it kept hold of the DMX output, and every light froze until the app was restarted.
- **0.7: a USB DMX line closed while its device is still opening stops** (coverage review, 2026-12-24): a quick re-patch or a rescan could hang the app, or leave a Pro sending. `DMXUSB_Test::openDmxClosedWhileItOpensStops`, `::everyWidgetClosedRightAfterOpeningStops`, `::aProClosedWhileItOpensStops`.
- **0.7: a second USB DMX dongle works for every kind of widget** (coverage review, 2026-12-24): an Open DMX on the serial driver, a Vince, DMX4ALL, Eurolite or usbdmx.com one on output line 2 or later was never opened. `DMXUSB_Test::everyWidgetSendsOnASecondLine`.
- **0.7: an Open DMX pulled out mid-show shows in the footer** as *not taking data* (coverage review, 2026-12-24): it refused the break before the data, which nobody counted. `DMXUSB_Test::anUnpluggedOpenDmxIsAProblem`.
- **0.7: two Enttec Pros used as inputs no longer mix up each other's data** (coverage review, 2026-12-24). `DMXUSB_Test::twoProsKeepTheirInputApart`.
- **0.7: an Enttec Pro receiving DMX is still asked its firmware** (coverage review, 2026-12-24): its answer was looked for only at the front of what had come in. `DMXUSB_Test::aProsAnswerIsFoundBehindQueuedInput`.
- **0.7: a network that appears mid-show no longer moves sACN and OSC lines** (coverage review, 2026-12-24): a Wi-Fi joining renumbered them, and a patched universe went out by another network. Art-Net was already right. `E131_Test::aNewNetworkLeavesTheLinesInPlace`, `OSC_Test::aNewNetworkLeavesTheLinesInPlace`.
- **0.7: patching an sACN, OSC or Art-Net universe no longer disturbs the others on its line** (coverage review, 2026-12-24): a frame could go to the default address. `E131_Test::patchingWhileSendingIsSafe`, `OSC_Test::patchingWhileSendingIsSafe`, `ArtNet_Test::patchingWhileSendingIsSafe`.
- **0.7: an sACN input given another multicast address listens there at once**, and one on a unicast port keeps listening (coverage review, 2026-12-24). `E131_Test::anInputFollowsItsMulticastAddress`.
- **0.7: a MIDI board patched to two universes keeps working when one is unpatched** (coverage review, 2026-12-24): moving a board to another universe (patch it there, unpatch it here) left it and its lamps dead on both until it was plugged in again, and patching it to the second said *Could not patch* although it had. A port that was busy when the show opened, then opened on a later try, no longer gives each MIDI Show Control or timecode message more than once. `MidiPlugin_Test::aBoardOnTwoUniversesOutlivesOneOfThem`, `::anOpenTriedAgainGivesEachMessageOnce`.
- **0.7: on a Mac, a MIDI input port that didn't open says so** and is tried again (coverage review, 2026-12-24; by reading, not tried on a port that fails).
- **0.7: a game controller patched to two universes keeps working when one is unpatched** (coverage review, 2026-12-24). `HIDRescan_Test::aPadOnTwoUniversesOutlivesOneOfThem`.
- **0.7: an input moved to another connection type leaves the old one's settings behind** (coverage review, 2026-12-24): Art-Net's were given to sACN when its device came back. `InputPatch_Test::anotherPluginForgetsTheOldOnesParameters`.
- **0.7: an EFX that reaches past the end of a channel stops there** (coverage review, 2026-12-24): with a shape moved off centre (X or Y Offset plus its Width or Height over 255), or a big square turned, pan and tilt started over at the other end and the head swung across the stage; on a dimmer, a loop low enough to go out jumped to nearly full, and on colours it showed one that isn't in the field. `EFXFixture_Test::aShapePastTheEndStopsThere`.
- **0.7: a cue list turned down stays down through a GO** (coverage review, 2026-12-24): with its level lowered on the Virtual Console, the next GO or Back from the Run tab, a key, a VC step button, OSC or MSC brought the new cue in at full. `ShowControl_Test::aListTurnedDownStaysThereThroughAGo`.
- **0.7: a cue list turned down part way through a crossfade by hand takes both cues down** (coverage review, 2026-12-24): only one followed. `ChaserRunner_Test::aCrossfadeByHandHandsOver`.
- **0.7: a Timeline chase started from part way in no longer flashes its first cue** when it has untimed cues (coverage review, 2026-12-24). `ShowRunner_Test::aChaseOnATrackFollowsTheShowsClock`.
- **0.7: a chase on a Timeline track keeps the track's level** (coverage review, 2026-12-24): every cue after its first played at full whatever the track's fader said. `ShowRunner_Test::aChaseOnAHalfTrackStaysAtHalf`.
- **0.7: an RGB matrix in Ping Pong on a group one light wide stays lit** (coverage review, 2026-12-24): it went dark after its first step. `RGBMatrix_Test::pingPongOnOneStepStaysLit`.
- **0.7: an RGB matrix's fades in Beats last beats**, not thousandths of a second (coverage review, 2026-12-24; a matrix from a QLC+ show set to beats). `RGBMatrix_Test::onBeatsItStepsAndFadesInBeats`.
- **0.7: a preset on an endless knob keeps how it turns** (coverage review, 2026-12-24): a Speed Dial preset, XY pad preset or matrix control lost it, and its lamp settings, each time the show was opened; so did any copied control, and the knob jumped like a fader. `VCSaveDetails_Test::comesBackAsSaved`.
- **0.7: a copied Virtual Console control keeps all its settings** (coverage review, 2026-12-24): a pasted button that picks fixtures picked none, a cue list lost its Play and Stop layout and what Next does when stopped, an XY pad its range window and Y direction, a clock its countdown and start times, a slider its Reset and Flash keys, a solo frame its *exclude monitored*, and audio triggers every bar. `VCSaveDetails_Test::aCopyIsTheSame`.
- **0.7: a Virtual Console Show Control stays on its page** (coverage review, 2026-12-24): its page, caption and ID were saved but not read back, so one on a frame's second page came up on the first when the show was opened.
- **0.7: a Virtual Console clock starts everything on its list** (coverage review, 2026-12-24): with several start times, one listed after a later one never came, two at the same time started only the first, and a second the computer was too busy to see was missed until the next day. They now run in time order, and a tick up to 10 seconds late catches up. `VCSaveDetails_Test::aClockStartsEverythingOnTime`.
- **0.7: a slider's Flash goes back to where the slider was** (coverage review, 2026-12-24): a pressure pad sends a value for every change of the finger, and from the second one on, letting go left the cue at full. `VCSlider_Test::aFlashGoesBackToWhereTheSliderIs`.
- **0.7: a colour slider (Click & Go) leaves the light's dimmer at the slider's level** (coverage review, 2026-12-24): it was sent the last colour's, so a red wash was dark. `VCSlider_Test::aColourSliderLeavesTheDimmerAtItsLevel`.
- **0.7: an XY pad whose EFX preset something else stopped** (a Stop All) takes its pan and tilt faders again (coverage review, 2026-12-24). `VCXYPad_Test::workedFromABoard`.
- **A shutter the app opens by itself goes through its channel modifier**: with a dimmer up and nothing setting the shutter, the shutter's Open value went out as it is in the definition, past the modifier set in Channel Behaviour & Modifiers. It is now the value the same Open gives in a look.
- **0.7: a show keeps its channel modifiers on a computer that doesn't have them** (2026-12-23: *LED-No Strobe* on LM70 #1, which keeps its dimmer out of the strobe range, was left out on any other Mac, and the next save there lost it for good): a .qlcc now **carries a copy of each modifier it uses**, name and curve, as it carries fixture definitions; an older show gets its copies the next time it is saved on the computer that has them. The show's copy is the one used; where this computer's curve of the same name differs, the footer's **Review…** says which channels would change and what they would send at full, with **Use This Computer's**, **Keep the Show's** and **Install the Show's**. Opening a show writes nothing to this computer's modifiers. One that neither has **keeps its name**, through Channel Behaviour & Modifiers and every save, and the footer and Show Review (**FIX-30**, a blocker) name the fixture and channel: until it is back that channel's values go out unchanged, with no curve and no limit. 0.6 opens such a show, without the copies. Help: fixture-manager.md "Channel modifiers and other computers". `ShowEmbedding_Test::theShowCarriesItsModifiers`, `::aMissingModifierKeepsItsName`, `::aDifferentModifierUsesTheShows`, `ShowDifferences_Test::aMissingModifierSurvivesChannelBehaviour`, `ShowReview_Test::fix30`.
- **0.7: moving an X-Touch fader on an effect's setting no longer makes the page blink** (the owner, 2026-12-23): every step of the fader rebuilt the Show Tree's whole layer page, and Build's layer rows; now the setting's own slider, value and list follow the fader where they are, and the page keeps its scroll, focus and any open list. `ShowTreeView_Test::aBoardsFaderMovesTheEffectRowsInPlace`.
- **Channel Behaviour & Modifiers… opens at once on a big rig** (the owner's bug, 2026-12-23: "a BIG beach ball delay"): it made a drop-down and a button for every channel in the show before it opened, 26,463 of each on his. Now only the rows on screen have them. On his show, on a Linux test machine: building the window went from 57 s to 0.1 s, **Expand All** takes 0.3 s and **OK** 0.02 s. What it shows and saves is the same. `ChannelsSelection_Test`.
- **A dialog opened from a dialog stays on top of it** (the owner's bug, 2026-12-23: the channel modifier window opened underneath Channel Behaviour): on the Mac every dialog is now tied to the one it opened from, so the one waiting can't cover it. Renaming a Virtual Console label, deleting a target on the plot, and the question when importing fixtures to remap now belong to the window they came from too. `WindowSpace_Test`.
- **0.7: STOP ALL goes dark at once**: a look with a fade out of its own, or an effect fading out with it, still took that long after the press. Heads and curtains stay where they are. **Fade and stop** is the soft version.
- **0.7: STOP ALL turns off Highlight and Hold at end**: both stayed lit after it, and a timeline stopped by it in Operate left its last look on stage. A curtain or a kabuki that look holds stays where it is, at the next GO too; a parked light stays parked. **Fade and stop** does the same, and both fade out with the rest.
- **0.7: in Rehearsal mode a cue clicked in the Show Tree stays off the stage** (his rule 2026-12-23: "in design only"): the show has the stage, as in Operate. **Play** shows the cue you are working on, until the next GO or the next cue clicked.
- **0.7: Stop stops in place, and Shift + Back goes to the beginning** (the owner's ask 2026-12-23: "every time I hit stop and play it cycles to the top of the tree .. should stop in place"): GO after a **Stop** started the cue list again at its first cue. The cue it stopped on is now next, in Design, Rehearsal and Operate, whichever Stop it was (the Run tab, the X-Touch's STOP, a pad, the phone, OSC, MSC); in Design a cue clicked in the Show Tree while the list is stopped is next instead. **Shift** + **Back** (Shift + click on screen, SHIFT + REW on the X-Touch) puts the first cue next and plays nothing. Entering Operate still starts a show at its first cue, never at the cue last worked on. The Timeline's Stop (⌘Space) no longer goes back to 0 on a second press: **To Start** does.
- **0.7: one STOP ALL is enough in Design, and a click gets you out** (the owner's report 2026-12-23: "clicking stop all on the run page dropped back to the active cue on the show tree"): with a cue open in the Show Tree's Workbench, or its preview on Auto, the list stopping put that cue back on stage and it took a second press. Everything now stays stopped (Fade and stop too) until you click a cue in the Show Tree, the one already selected included, press **Play** or **GO**. The Run tab says **STOPPED** with **Show Cue** *n*, which shows it without running the list; the footer says *Stage: stopped*. Operate is unchanged.
- **Before the House Opens no longer says the network outputs are sending when none is** (found on a Mac away from its show network, 2026-12-24): an output kept for a network that isn't here, or held, counted as sending, so **Local Network allowed** read *Ready*. It now reads *Check: can't tell yet*, and with only some sending it says how many (*1 of 2*). Settings ▸ Performance ▸ Local Network permission follows the same rule. `SystemTuning_Test::anOutputWaitingForItsNetworkIsNotSending`, `PreshowCheck_Test::localNetwork`.
- **A hit no longer waits for the Rig Overview** ("definitely seeing a delay on
  the hit", 2026-12-24): each time bars facing scenery came on, the app stopped
  for about a second to work out where their light falls on it, and the next key
  press waited. It takes a small part of that now, and is kept while they are
  dark, so firing the same hit again works out nothing.
- **A hit ends by itself, and is not on until you fire it** (his Hit 4, 2026-12-23: "when I fire it should go full and then fade out right? Its stuck full"; "a hit should have a lifetime"): a hit with no Runs Once effect stayed on until something stopped it, and selecting it in Design played it. Now it fades in, stays for its **Hold** (new on the hit's page: the least time it is up; a key held longer keeps it up until the release) and fades out, from a key, the HITS buttons, Replay, Sub GO and Flash buttons, in Design and Operate. A hit you latched on with a Toggle ends too: make it a sub-cue to keep it on. Hazards and machinery are as before. Selected, a hit shows its cue; **Solo** shows the hit. `HitRuns_Test`.
- **A held hit goes when you let go** (timed on build 7088, 2026-12-24): a hit
  held past its own time stayed on another 0.2 s after the key came up.
- **A very quick tap on a hit always plays it** (a gate run, 2026-12-24): pressed and let go while the show's clock was late by more than a fifth of a second, the hit was let go of before it had begun. `SurfaceMap_Test`.
- **A hit with a color and no intensity leaves a dark light dark** (his 1.1.2.H1, 2026-12-24: "should be no intensity or color at all"): on lights with no dimmer of their own (the RGBW bars on the steps) a color alone came out at full, in a cue that had them out. A light the cue has up still takes the color. `HitRuns_Test`.
- **A hit's key works for the cue you see, wherever you picked it** (his DROP, 2026-12-24: "wasn't in ST .. was in CU .. it didn't fire"): only a cue selected in the Show Tree armed its hits' keys in Design; one clicked in the Run tab was on stage with its keys dead. `HitRuns_Test`.
- **The X-Touch's faders stay put on a layer that flickers** (his Lanterns, 2026-12-24: "when firing the hit .. the Lanterns slider bounces"): a candle effect's level was read again at every refresh and the motor went wherever the flicker was. It stands at the level the effect works from. `HitRuns_Test`.
- **A hit's When, Sub GO and Cue looks lines are whole on a Mac** (his picture, 2026-12-23): their top and bottom were cut off. `ShowTreeView_Test`.
- **0.7: menus that acted on one item of several** (the owner's ask 2026-12-23: "look for similar workflow fails"): *Remove from View* (now **Remove from Plot**) on the plot, **Pin**, **Adopt as a Hit** and the reusable cues in the Library, palettes and looks in Build and the Functions tab, and the Timeline's, power list's and scene editor's rows act on everything selected and count it. **Locate** is greyed for a light with no address, where it did nothing. **Remove from Fixture Group** is offered wherever the light is right-clicked.
- **Fire Spread, Spell Spread, Lightning Spread and Mirror Ball measure a light from its middle.** One placed on its own was measured from the corner of its plot icon and one in a framed group from its middle, so two lights the same way out from the target were reached slightly apart (under 0.1 s of an 8 s spread for a 5" light). `EffectInstance_Test::fireSpreadMeasuresALightFromItsMiddle`.
- **The effect designer's words read on every theme** (the owner's screenshot, 2026-12-23: they could not find Runs and At the end): "On the rig: …", the hint at the bottom and the **Shape** and **Timing** tabs were nearly black on the dark themes on a Mac, so the Timing tab, where Runs and At the end are, was all but invisible. Hints and captions take their colour from the theme now and change with it, light or dark; the same faint text is put right in the look editor (Spread's "cross" and "spread", the dimmer's note, the keyboard range), Window ▸ Effects, Refine, Quick Focus, Timecode Calibration, Build's source tabs, and the greyed GO, mode and Edit Live buttons. Shape and Timing are drawn as two tabs, centred. `EffectDesigner_Test::itsWordsReadOnEveryTheme`, `::timingLooksLikeASecondTab`, `::noWordsInAGroovesColour`.
- **A CMY mover is drawn in its colour on the plot, and through its wheel in the Rig Overview** (seen 2026-12-24): the plot took the colour wheel's open slot for white and never read the CMY mix, so a mover sent cyan was drawn white; the Rig Overview read the mix and never the wheel, so a red slot was drawn white. Both now draw the mix through the slot. The DMX sent was right all along. `Monitor_Test::aCmyMoverIsDrawnThroughItsWheelInBothViews`.
- **A Runs Once hit plays at every press** (his DROP, 2026-12-23: "the button is red in run .. and blinking on xtouch but doesn't run after the first run"): in Design it stayed on after its run, so a Start only key did nothing from the second press on. It now lets go by itself when its run is over, in Design as in Operate, whatever fired it, and hands the lights straight back to the cue, with no moment of the hit's own colour at full. A key on a look that isn't a hit plays its run again too. `HitRuns_Test`.
- **An Override hit's effect shows:** a red Breathe with Override ticked was solid red, since the hit's own colour covered its effect. `HitRuns_Test`.
- **⌘Z takes back a group change.** Putting a light in a fixture group or a
  plot group, taking it out, or moving a group had no undo. Each is now one
  step, and ⌘Z and ⇧⌘Z also work with the keys in Plot Layers or the
  Inventory.
- **0.7: GO on the last cue keeps it up** (the owner's pick 2026-12-24): one GO too many ended the list and took the stage dark, and the next GO played cue 1 again. Now the last cue stays on stage and every surface says *GO held: this is the last cue*, from a key, the Run tab, the pad, a phone, a board, OSC or MSC, whatever the double-GO guard is set to. Stop still stops the list; Back, a loaded or named cue, a link and a loop go as before. `GoGuard_Test::goOnTheLastCueKeepsItUp`.
- **Save never writes over a show another computer changed** (mid-show review, 2026-12-24): in a folder synced between two Macs, Save replaced the other one's version without a word, and nothing kept it. Save now asks: **Save As…** (a free name is offered), **Replace** (the other version is kept beside the show) or **Cancel**; a line in Design says it as soon as the other version arrives; a recovered autosave remembers which version it was made from; the other computer's `.venues.xml` is kept the same way. A save that can't ask (by signal) fails and writes nothing. Files are compared by contents, so a sync that only changes dates doesn't ask. `Autosave_Test::aShowChangedOnDiskIsNeverSavedOver`, `::onlyAnotherVersionAsks`, `::aRecoveredAutosaveKnowsWhatItWasMadeFrom`, `::aChangeOnDiskIsSaidBeforeTheSave`, `FocusCalls_Test::venuesChangedElsewhereAreKept`.
- **A video whose projector is unplugged no longer covers the console** (2026-12-24): a clip set to a screen that isn't there opened full screen, on top, over the main window. It plays in a small window in the corner, and goes to the projector when that is plugged back in; **Before the House Opens** has a line for it. `TimelineViewer_Test::aClipWhoseScreenIsMissingStaysOffTheConsole`, `PreshowCheck_Test::videoScreens`.
- **A song's fade out no longer ends in a burst at full level** (2026-12-24): once faded to nothing, the rest of that piece of sound (up to 0.05 s) came out at full volume. `AudioOutputs_Test::aFadeOutEndsInSilence`.
- **Blackout holds for an output added while it is on** (mid-show review, 2026-12-24): a universe patched, or a line plugged back in as a new output, during a Blackout sent its levels until Blackout was pressed again. It now joins dark. `InputOutputMap_Test::blackoutHoldsForANewOutput`.
- **DDP pixels keep their hold when the computer's clock is set back** (2026-12-24): the once-a-second repeat to a still WLED read the time of day, so a clock corrected backwards mid-show stopped it, and WLED went back to its own effect. It counts from its own start now. `Ddp_Test::theKeepAliveDoesNotReadTheWallClock`.
- **A song's fade out plays at its own end** (2026-12-24): a fade out set on a song was only heard when it was stopped; left to finish, it cut off. `AudioOutputs_Test::aSongFadesOutAtItsOwnEnd`.
- **STOP ALL ends a Timeline's count-in** (2026-12-24): struck during the count, the Timeline still started when the count ran out. `ShowManager_Test::allOffEndsACountIn`.
- **Editing a cue list while it runs waits for the frame being played** (2026-12-24): an edit changed the running steps while the output was reading them, which could have crashed the show. `Chaser_Test::anEditWaitsForTheTickUsingTheRunner`.
- **A recovered show has everything the show had** (2026-12-24): the autosave written after an edit left out the fixture definitions and scripts the show carries, and every autosave left out its level and features, so a show recovered on another computer could open with fixtures missing. `Autosave_Test::aRecoveryCopyCarriesWhatTheShowDoes`.
- **A venue file that can't be read is said, and kept** (2026-12-24): a damaged `.venues.xml` was ignored without a word, and the next save replaced it. Opening the show now says so, and the damaged file is kept beside it as `….unreadable-<date>`. `FocusCalls_Test::anUnreadableVenueFileIsSaidAndKept`.
- **The footer and the yellow ring said ARMED when one of two spotters had armed** (2026-12-23; the laser stayed dark all along): both ask for every spotter on the hazard's list now, and the footer says *DISARMED · waiting for Spotter 2*. `HazardArming_Test::armedOnlyOnceEverySpotterHasArmed`, `HazardViz_Test::oneArmOfTwoIsNotYellow`.
- **Return in Show Settings no longer closes the window** (his report 2026-12-23: "pressing enter in a spotter name closes the window"): in a new spotter's or crew station's name it adds it and the window stays open, and a name that is refused says why; every other box there is the same. Return on a button still presses it.
- **Dev: a gate no longer costs a Mac 1.5 GB of memory** (2026-12-24): macOS added every test app to its app database, some 2,000 entries a gate, and kept memory that only a restart gave back. Test programs are plain programs on macOS now, not .app bundles: run one as `./foo_test` (docs/dev/POOL_FAILURES.md).
- **Dev: the pool no longer falls back to the Mac it runs on when that Mac is in maint.txt or a bench Mac** (2026-12-24): with nothing else usable (a network blip, every host over its memory limit), `--remote auto` ran the gate on the "local" Mac whatever its state; on dink, the lead Mac, that would have started a full gate there. It now keeps the same rules as for every other host: it says why and waits (or stops, when nothing is queued) instead. `gate-pool.sh --self-test`.
- **Plot layers: a dragged layer goes where you drop it** (the owner's bug, 2026-12-23: "if I move something it goes.. then move something else I loise the first move"): it traded places with the layer it was dropped on, so the next drag undid part of the last. The others keep their order now, the line between two layers counts, and below the last one is the end. `Monitor_Test::aDraggedLayerGoesWhereItIsDropped`.
- **An effect's Spread row names the way its wave really runs** (2026-12-23): on most effects Direction read backwards, so a Breathe set to Centre out ran from the ends to the middle. Every wave in a saved show keeps moving as it did, here and in 0.6.1, and now shows its true name (an old Reverse may read Forward); a new spread starts Forward. `SpreadLayer_Test::everyWaveRunsTheWayItsNameSays` plays every shipped effect and watches it.
- **Deleting a hit renames no other hit** (his report, 2026-12-23: "deleted a hit and it renamed this one for hit 4 to hit 3"): a hit without a name was called by its place in the list. It now keeps its number, also after save and open, and a key such as DROP keeps the hit it had. `ShowTree_Test::deletingAHitRenamesNoOther`.
- **A Hits row lists its own hits** (his report, 2026-12-23: "it's reporting 4 hits here? there's only one on this cue"): its page, count and **Make VC Page** took every hit of the show. They now take only those that live there; on a cue's hit, that cue's. A VC page already made keeps its buttons. `ShowTreeView_Test::aHitsRowIsItsOwnHitsOnly`.
- **0.7: a board in Show Tree or Build mode answers at once on a big show** (show copy walk 12-23): each turn of a V-Pot or fader inside a layer of the February show took most of a second (several seconds when they came quickly), because every strip's lamp and line worked the whole cue list out again, over 600 times a refresh; the V-Pot's *P 51%* was gone before it showed. A refresh now reads the cue once, and a turn refreshes the board once. `SurfaceSim_Test::eachLightsVPotTurnsItsPositionColourOrBeam`.
- **A show's own palettes always win their numbers when it opens** (hardening, 12-23): a palette already in memory under a number the show uses is replaced by the show's, never kept in its place. Opening a show from the menus already starts clean; this guards any other way in. `Doc_Test::aShowsOwnPaletteWinsItsIdAtLoad`.
- **A board, Quick focus, a pad's Refine, a held last look or a flash on a light past the first universe went to another universe** (found walking the X-Touch's V-Pots on a copy of the February show, 12-23; in 0.6.0): those write a channel by its address in the whole rig, and since 0.5 the light at that address was found but its channel came out 512 too far for each universe before it, so a light on universe 3 got the write on universe 5 (or none), and stayed where the cue had it. Universe 1 was never affected. Now each lands on its own light. `FadeChannel_Test::anAbsoluteAddressPastTheFirstUniverseFindsItsFixture`, `SurfaceSim_Test::eachLightsVPotTurnsItsPositionColourOrBeam` (its spots on universe 3).
- **A hit fired from a key in Design shows on stage** (dink, 2026-12-23: DROP on the X-Touch "doesn't light and doesn't fire"): the preview of the cue in edit covered the hit, and with the hit itself picked its key was dark and did nothing. The hit now plays over the cue in preview (no machinery, no hazards), its row in the Show Tree is marked while it is on, and the key goes from ready to running. A quick tap on a Momentary hit no longer leaves it on.
- **Assign to Control says what you are assigning as soon as you press the control** (his "the list should update when it assigns", 2026-12-23): Who Has It names the hit, *not saved until you press Assign Drop*, the button is named after the control, a hit with no name goes by its number, and the X-Touch's SAVE, UNDO, CANCEL and ENTER say they are the board's in its Show Tree and Build modes.
- **0.7: the names of two targets at one spot no longer print on each other** (Lesson 3.9's "Center" and "Riser Line", 2026-12-23): on the plot the second goes just over the first, zoomed or turned too, and each is back beside its mark when they are moved apart. In the Rig Overview two targets at one spot have one position readout, and near ones are stacked, as on the plot. `Monitor_Test::namesOfTargetsAtOneSpotDoNotOverlap`.
- **0.7: a hazard key nobody can press is a red warning, and any desk key can be cleared** (the owner, 2026-12-22: the footer said *USB2.0-MIDI Port 1 not connected* with nothing to say what for or how to be rid of it; "given the criticality .. those should have been a bigger issue"): a Hazard hold, arm or kill that is set but whose device is away or not patched, or that is turned off, passed as set up. While the show has a hazard it is for, the footer now says *Hazard hold can't be pressed* in red before any other desk warning, the Run tab's Hazards box says why, and **Show Review**'s FIX-22 makes it an error, so Before the House Opens stops on it. The footer's other desk warnings name the key (*Desk: GO on APC MINI not connected*), a click opens the tab it is on (Desk Roles or Hazards), and each key there has **Clear**, its device plugged in or not, with **Undo**. The X-Touch's READ, TRIM and GROUP keys are free in every mode and take the hazard keys; its label strips have that row. Help: control-surfaces.md "This computer's desk", show-review.md. `HazardArming_Test::showReviewSaysWhatIsMissing`, `DeskSetup_Test::aKeyOnADeviceGoneIsNamedAndCleared`, `SurfaceSim_Test::theXTouchsAutomationRowTakesTheHazardKeys`.
- **0.7: RDM on an Enttec USB Pro with the DMX-only firmware says so** (bench 2026-12-22: ender's Pro, firmware 1.44): Find Devices said only "No devices answered." after pausing the line, because Enttec's DMX-only firmware never answers RDM. The window now says *This USB Pro has DMX-only firmware (1.44). RDM needs Enttec's DMX/RDM firmware: install it with Enttec's EMU app.*, and doesn't search.
- **Dragging a group's row up a level in Plot layers** (2026-12-22: "I tried to move fountain SR up a level"): a drop on the line above or below a group went back into that group. It now lands beside it, and undoes in one step, as Dissolve Stage Group does. `Monitor_Test::aGroupMovesUpALevelOutOfItsGroup`.
- **0.7: Search in Plot layers shows what is in what it finds, and stays on what you picked** (his report, 2026-12-22: "when I type Fly .. all I get is the Fly line .. not what's in it"): a layer, folder or structure whose name matches opens on everything in it; clearing the search keeps the selected row in view instead of going back to the top, and closes again what the search had opened. The Fixtures tab's and the fixture picker's search and Build's Palettes also show what a matching group or folder holds, and Build's Effects list stays on the row picked. `SearchKeepsSelection_Test::plotLayersStayOnTheHitWhenCleared`, `::plotLayersShowWhatAMatchHolds`, `::fixtureTreeShowsWhatAMatchHolds`, `::functionsTreeShowsWhatAMatchHolds`.
- **0.7: Search this tree in the Show Tree lists the cues of a song it finds** (his report on Plot layers' search, 2026-12-22, the same here): a song or cue list whose name matches opens on its cues, and a cue that matches keeps its layers behind its arrow; before, only the matching row was left. A production that matches still doesn't list the whole show. Clearing keeps the selection in view, as it did. Help: show-tree.md "Searching the tree". `ShowTreeSearch_Test::aMatchShowsWhatItHolds`, `::clearingStaysOnTheSelection`.
- **Fixed: Space typed in the Run tab's Cue # box no longer plays the next cue** (the owner, 2026-12-22: a stray GO is worse than a missed one): the box swallows Space, in Operate and Design, and keeps the number typed; the window's Space GO in Operate doesn't take it either. GO is the GO button, or Space anywhere else in Operate; Enter still loads the number typed. `BenchWalk_Test::s2cSpaceNeverGoesFromAFieldOrTheCheck`.
- **A flash plays a look's palettes** (from QLC+ upstream 260f516c, 2026-12-19): flashing a scene made of looks (a Virtual Console button in Flash, a board's flash key) put out only its baked values, so most of our looks flashed nothing; it now puts out what the scene plays, the looks over the baked values. `Scene_Test::aLookFlashesItsPalettes`.
- **A show file whose Timeline show holds itself opens without it** (from QLC+ upstream bb40718d): a damaged or hand-edited file could put a show inside itself, which would start itself over and over when played; that item is dropped as the show loads and the rest stays. `Show_Test::aShowNeverHoldsItself`.
- **A scene that names a look the file doesn't have forgets it on open** (from QLC+ upstream cfb5138d): a palette made later under the same number no longer joins that scene unasked. `Scene_Test::aMissingLookIsDroppedOnLoad`.
- **A random chaser never names a step that doesn't exist** (from QLC+ upstream 317fe197): at the end of a round, going backward or with one step, the next step could be past the last one. `ChaserRunner_Test::randomSingleStep`, `::randomBackwardRound`.
- **ENTTEC DMX USB Pro input keeps up** (from QLC+ upstream e9084034): input from a desk sending faster than our output rate lagged further behind, seconds within minutes; every waiting packet is read each frame.
- **The web remote works behind https, and a held slider no longer jumps** (from QLC+ upstream 951b90a0, 250b728d): the pages connect with wss:// when served over https (a reverse proxy), and a slider being dragged ignores the app's echo until it is let go.
- **0.7: a layer's Breathe works from each light's own level** (owner's call, 2026-12-18): a dimmer effect on a layer scaled every light from the layer's level, so a child layer at 20% under a layer at full breathed up to full and its 20% was lost while the effect ran (an RGB bar's colour the same). Now each light breathes from its own level, the one its child layer (or a lower layer over it) gives it; a light nothing gives a level still breathes from full. A show opened again plays the same (until 2026-12-23 a reopened show breathed from full until its next Show Tree edit; shows saved before that come right as they open), and so does what is taken out of the Show Tree: a detached cue list or layer, a cue cloned in the Function Manager. The Feb 3 show has no such light. Help: show-tree.md "Child layers". `ShowPlayback_Test::aLayersDimmerEffectScalesFromEachLightsOwnLevel`, `::aLayersDimmerEffectScalesFromEachLightsOwnLevelInAReopenedShow`, `::aLayersDimmerEffectScalesFromEachLightsOwnLevelOutOfTheTree`, `::aChildsColourAloneKeepsItsParentsDimmerUnderAnEffect`.
- Lighting Studio: the Plot layers' "Not on the plot" list keeps up with Add to Inventory, and with fixtures added or deleted elsewhere; it stayed at the first batch's count while the Inventory showed them all.
- Follow spots: a look is one by its script's name, not its folder's: a show (or the app) kept in a folder called "followspot" made every effect look count as a follow spot, with a red "no stick" in the footer and its subject lit at head height.
- **0.7: a show of about 1,000 universes keeps its 50 frames a second on a Mac**: 1,024 full universes ran at about 36, because that many real-time universe threads kept the DMX timer waiting. Past a limit set by the Mac's performance cores and the frame rate (905 universes with 10 at 50 Hz) a show's universe threads now run as Standard, and Settings ▸ Performance says so ([performance.md](docs/performance.md#universe-threads)). Smaller shows still use Real-time.
- **The Workbench docked in the Show Tree says so, Open in Workbench always answers, and a board's strips follow the tree's layer order** (bench NX9, evoms, build 6711): docked, the Workbench has a band naming it and what it holds ("Workbench · 0.0.4 What time is it", the Blind role); **Open in Workbench** lights it for a moment, widens it if it was squeezed shut and says "… is in the Workbench", even with that cue already in it. A cue's rows in the Workbench, and an X-Touch's strips in Build and Show Tree mode, go in the order the tree lists its layers: its own first, then what tracks in (they had the tracked ones first). `XTouchBuild_Test::openInWorkbenchAnswersWithTheCueAlreadyDocked`, `::openInWorkbenchFromTheTreesMenuOpensTheCue`, `::theStripsGoInTheTreesOrder`.
- X-Touch: a fader let go of in Show Tree, Build or Timeline mode stays where the hand left it; the board drove its motor back to the last level it was sent (bench 12-15 NX2).
- Control surfaces: a layer ride the board lets go of (another cue, GO, a stop) is said in the footer and the Board Log, instead of the fader going quiet with no word (bench NX2).
- **Edit Target's Follows works for a plain mark, and a target on a light moves with the light** (bench NF1, 0.7.0 build 6627: "set to riser .. and then set follows .. but it didn't move"): Follows offered risers, trusses and towers to a target whose Subject was None, but only a "Bound to a structure" target took them, so a mark set to follow its riser stayed where it had been put; it now follows whatever Follows names. And a target set to Follows ▸ Light stayed where it was drawn when the light was dragged on the plot, until something else redrew it; it is now redrawn on the light whenever the light moves: dragged, typed in Fixture Properties, carried by the riser it stands on or hangs on the face of, or put back by Undo.
- **The follow spot's Floor Lights take a change while it plays** (his bench, 0.7.0, NF4/NF5): set to **Nearest** the floor froze on the cell it first lit instead of handing on as the subject walked, and set to **Off** afterwards it stayed so until the pad was touched -- a frame of dark floor cells read as "nothing to draw", and the follow spot waited for pad input before drawing again. A follow spot with Floor Lights on now draws every frame, and any change to an effect's settings is drawn at once.
- **The X-Touch's Build mode follows an undo and says what it can't do** (bench NX7-NX9, evoms, build 6627): **UNDO** (or ⌘Z) took a new scene out of the Workbench but its name stayed on the strip; now the strips follow every undo, redo and rename. With nothing in the Workbench the strips are blank, and **AUDIO INST** again, a **SEL** or **SHIFT + F1** / **F2** said why on the footer only: the Board Log now has it too. A collection or scene open in the Show Tree's Workbench comes back with the tab when you leave it and return (only a cue did; the Workbench, and Build mode's strips, came back empty). The help's bench step opens the collection in the Show Tree (the qlcconsole view has no Build tab).
- **Art-Net output no longer risks a crash while nodes are off or unplugged** (from QLC+ upstream 5bffa939, 2026-12-19): every Art-Net line sends through one shared network socket, from the DMX threads and the app at once; when the nodes don't answer (load-in, a node powered down) the failed sends could corrupt memory together and abort the app. The socket now takes one writer at a time, and each failed send logs its own error. `ArtNet_Test::theSharedSocketTakesOneWriterAtATime`, `::aFailedSendKeepsItsOwnErrorText`.
- **Memory no longer climbs while the Rig Overview is open**: WLED props on a pixel path (staffs, wands, fountain rings) worked out their effect on the drawing threads, which kept every frame's leftovers until the window was closed, about 10 MB a minute in a real show. They are worked out on the main thread now, as lanterns are. `Monitor_Test::pixelPropsRunTheirEffectsOnTheGuiThread`.
- **A song's sound output is let go when it stops**: every play of a song from a cue or the Timeline kept its sound card output in memory until the app quit, and so did every play that ended with a fade out, so memory climbed over a long session. `AudioOutputs_Test::eachPlaysOutputIsDeleted`.
- **Fixed: a new fixture group could take a deleted group's number, and cues on the deleted group lit the new one** (two-group review, 2026-12-22): a new group is now always given a number no group in the show has had, also after the show is saved and opened again (`NextFixtureGroup` on the show's `<Engine>`, written once a group has been deleted); in a show saved before this, a number a scene, cue, set, reusable, effect, control or focus call still names is kept back. Importing a workspace follows the same rule. `Doc_Test::aDeletedGroupsNumberIsNotGivenAgain`, `::aGroupNumberASceneNamesIsNotGivenAgain`.
- **Fixed: Rebuild Composite from Members pulled in the wrong groups** (two-group review, 2026-12-22): it read each block's mark as the group's number when it is the number plus one, so it took the next group's lights. Shows from before the marks changed are read right too. `FixtureGroup_Test::rebuildCompositeReadsItsTags`, `::rebuildCompositeReadsAnOlderShowsTags`.
- **Fixed: a light added to a group could be driven by two layers of a cue** (two-group review, 2026-12-22): with All at full and SL over it at 20%, a light added to SL stayed in All's layer too until the next edit in the Show Tree. The cues now follow at once when a light joins or leaves a group they are on, or the group is deleted (in Design; a change made in Operate reaches the cues when Design is back). A renamed group, or lights moved about its grid, changes no cue. `ShowTree_Test::aLightAddedToAGroupLeavesTheLayerUnderIt`.
- **The curtain and number lines no longer end up on one of your own plot layers** (his show, 2026-12-22: "the numberline .. appears to be missing from the view again"): opening an older show straight after another could file the stage's lines under the show's own first layer ("Fly"), so they were not under Stage and hiding that layer hid them. A show saved that way gets the lines back on a layer of their own when it opens, called **Stage Lines** when the show already has a Stage layer; whether each line is shown is kept as it was. Showing or hiding a line is now an undo step: before, undoing an earlier edit could hide it again.
- **Show Review stops a show whose hazard key can't be pressed**: a Hazard hold, arm or kill learned on a device that's unplugged, not patched in this show or turned off used to pass as set up. Each is now an error naming the key and why.
- **Show Review's "gobo slots with no picture" note no longer comes and goes** (found by a gate run): the gobo slot list was cached by the channel's place in memory, so a channel loaded where a freed one had been could get the old channel's answer. A channel now drops its entry when it goes.
- **A board whose Mac port name has a slash is found when plugged in** (found merging nanoKONTROL2 support for 0.7): a profile's Match glob read the port's name as a file path, so `*` stopped at `/` and a port such as *nanoKONTROL2 SLIDER/KNOB* never matched. `QLCInputProfile_Test::deviceMatchSpansASlash`.
- **The cue sheet and tracking sheet read in the dark theme** (found retaking the course's pictures, 0.6.0): the column headings and the song rows were light text on light grey; they are black on it in every theme. `CueSheetDialog_Test::shadedCellsReadInTheDarkTheme`.
- **The cue page's Tracking tab is no longer cut off when its count changes** (0.6.0: "racking ·"): choosing a cue from a list's or a song's page kept the tab at its old title's width. `ShowTreeWorkbench_Test::aCountThatChangesOffScreenFitsItsTab`.
- **The command line's `section` works on a new, empty cue list** (as **+ Section** does): it said *Select a cue first*. A typed colour or level set on a layer each (`Steps, StepTops colour #ff6600 dimmer 30`) makes one palette, not one per layer, and the line says so once (without a blank "in"). `ShowTree_Test::cueTimingCommands`, `::commandLine`.
- **Rename… from a Show Tree menu left open no longer reads a deleted row** (show-safety read, 2026-12-19): the cue list's and production's Rename… kept the clicked row, which a rebuild while the menu was open (an edit, a fixture change, a venue switch) deleted; it keeps the name instead.
- **A GO key held down is one GO** (show-safety read, 2026-12-19): Space in the Run tab, ⌘↩ (GO), ⌘⇧↩ (Back), the Sub GO / Sub Back keys and the Timeline's Rehearse keys no longer repeat while held. Since the double-GO guard learned to let a GO through once its cue has begun (Q328), a Space held past about a quarter of a second, or at once after a Fast cue, went on through the next cue. `CueRunner_Test::aHeldSpaceIsOneGo`.
- **ALL OFF from OSC or MSC no longer races the Run tab's Sub GO** (show-safety read, 2026-12-19): the held Sub GO hits it forgets are cleared on the main thread, not the plugin's; the hits still stop at once. `ControlMap_Test::allOffFromAnotherThreadClearsSubGoOnTheMainThread`.
- **The footer's chips read on every theme** (his bench, build 6667: the venue chip and the cue in the middle of the footer "black text on grey .. hard to read"): on the Default theme with macOS in Dark, the venue chip, the next cue and every other tool button went black on dark grey while another window was in front; they keep their colour now. The footer's chips no longer sit on macOS's own button either (pale under a dark theme's pale words with macOS in Light), and every chip's words (Teaching, Student, Follow, Programmer, Pad, the desk warning and the rest) read at 4.5:1 or better on every theme, in Blind, and after a theme or macOS Light / Dark switch. Held and GO held are black words now, a speed master's level is drawn fainter behind its words, and a theme change builds the Show Tree again once, not several times
- **Timeline: ⌘A selects every clip, and ⌫ deletes them all** (his bench, build 6661, 2026-12-17: ⌘A selected nothing after New audio gave the key up): Edit ▸ **Select All** (⌘A) selects every clip on the timeline from anywhere on the Timeline page, the Functions list beside it included; a text field keeps its own Select All. ⌫ / Delete then takes every selected clip off after one question with the count ("Delete 3 clips from the timeline?"), one ⌘Z brings them all back; Copy takes one clip, and with several selected copies none and says so instead of copying the first only. Help: shows.md, shortcuts.md. `ShowManager_Test::theSelectAllKeySelectsEveryClip`, `::deleteTakesEverySelectedClipInOneUndo`, `::copyWithSeveralClipsSelectedSaysItTakesOne`, `AppViews_Test::cmdASelectsEveryClipOnTheTimeline`.
- **A disabled menu item is drawn grey again** (his bench, 0.6 main e4eae7799: the footer venue chip's "Rig and Universes… (apply a venue first)" looked like any other item): in every menu the app draws itself, a disabled item now reads dimmer than the others on every theme (Default on light and dark macOS, Tan, Blue, QLC Original, Red Shift, VS Code Dark) and still at least 3:1 against the menu.
- **The X-Touch is one board, and a replug no longer floods it** (his dink, 0.6.0: "xtouch is showing up as 2 surfaces .. it's only 1"): **X-Touch EXT**, its MIDI DIN port, is no longer a second board in Control Surfaces ▸ Boards, in the footer or in the Board Log's replug watch, even on a computer that had once been told it was an X-Touch (that saved answer gave it the board's profile back at every replug); its patch is left as the show has it. Pulling the cable no longer sends "lights off" to the port as it goes, and put back the X-Touch is not spoken to first: its lights, motors and scribble strips wait for its own connection query (or 1.5 s without one) and then go out a few at a time instead of ~300 messages in one millisecond. `SurfaceSim_Test::theXTouchsExtStaysNoBoardAfterAReplug`, `::theXTouchIsNotWrittenToAsItsPortGoes`, `::aReturningXTouchWaitsToBeAskedThenIsSentPaced`, `::aReturningXTouchThatNeverAsksIsSentAfterAQuietMoment`, `SurfaceMap_Test::theXTouchsExtPortIsNotASecondBoard`.
- **Shows: ⌘D is Duplicate, not New video** (his bench, 2026-12-16: "cmd d duplicate" in the timeline made a New video): Edit ▸ **Duplicate** (⌘D) duplicates the selected clip, else the selected track, from anywhere on the Shows page (off the timeline, e.g. in the Functions list beside it, ⌘D opened New video's file window), greyed with nothing selected; **New video** no longer says ⌘D and **New audio** no longer says ⌘A (Select All). Help: shows.md, shortcuts.md. `ShowManager_Test::theDuplicateKeyDuplicatesOnTheFocusedTimeline`, `::duplicateIsDisabledWithNothingSelected`, `::noShowsActionAdvertisesAnotherActionsKey`.
- **A new show's follow spot starts on its own subject**: opening or starting another show and playing its first follow-spot cue moved that cue's subject to where the previous show's beam had been left (Hold Last Position was kept across shows), so its floor lights and aim were on the wrong place until the stick moved it.
- **Picking a cue in the Show Tree is quicker** (overnight performance check on CoupDeGras, 2026-12-17): in Design, picking a cue holds the stage machinery (curtains, relays, drops) where the list leaves it there, and worked every cue before it out again for each held fixture -- nearly all of a pick's time, and of an undo's. Each cue is now worked out once. `TrackBack_Test::pickingACueWorksEachCueOutOnceForTheHeldMachinery`.
- **Playing a cue no longer marks the show changed** (overnight performance check on CoupDeGras, 2026-12-17): a GO that armed a new hit made the Run tab's hidden button for it, and making that button marked the show modified -- the show came out unsaved after a run-through, autosave started, and in Design the footer's Show Review ran again two seconds after the GO (a 0.6 s freeze as Fire Spread began). `CueRunner_Test::aHitArmedByAGoLeavesTheShowUnmodified`.
- **The plot rests while it is hidden** (overnight performance check on CoupDeGras, 2026-12-17): with the Lighting Studio on another tab, the plot no longer works out every fixture's colour, level and shutter at each value change -- an eighth of the GUI thread while a pixel cue played on evoms. Shown again, it draws each fixture as it is now. **On screen, it draws a playing cue at its own pace**: at most 25 frames a second (fewer when a frame costs more to paint), not at every output frame -- painting it 50 times a second took 73% of the GUI thread with a pixel cue up.
- **The Engine Load list stays narrow and on screen** (his show on evoms, 2026-12-17: "it's awfully wide.. when clicking on it .. the details go off screen"): the footer chip's list of the heaviest functions is as wide as a row, a long function name ends in "…" (whole in its tooltip), and it stays over the chip as it fills in, instead of growing down and right off the screen from where "Measuring…" first put it. A click on a footer chip's icon now does what a click on the chip does (the load gauge opened nothing: "when I click on the logo for the load .. nothing pops up").
- **Panning or turning the Rig Overview no longer lags by seconds with lit steps in front of a cyc** (his show on evoms, 2026-12-17: "if I try to pan it around it delays by seconds"): where light out of a clear-topped step or box lands on the scenery was worked out again on every frame (a few hundred rays per lit stretch against every piece of scenery, on the main thread, a second and more a frame); it is kept now while the lights, the steps and the scenery stay as they are, so a pan, zoom or turn only redraws it. Same picture.
- **Operate keeps you on the Timeline** (his bench 12-15 M8): switching to Operate from the Timeline took you to the Run tab, so the Timeline's Operate rules (a click never jumps the show, ⌥-click does) could not be used there; a show run from the Timeline now stays on it, as one run from the Virtual Console already did. `AppViews_Test::operateLandsOnTheRunTab`.
- **Free Spin's Speed reads as a percentage** (TODO, Free Spin leftovers): the Show Tree's row for it read a bare "60" (and "slowest" / "fastest" at 1 and 100, taken from its description); it now reads "60%", and the Look Editor's field has the % beside it, like the other effects' percentages. `ShowTreeView_Test::aFreeSpinsSpeedReadsAsAPercent`.
- **Fixture names on the plot no longer break inside a word** (UX review, 0.4.6 follow-up): a name, purpose or mode too wide for its fixture's label broke anywhere ("In the b" / "ox", "Front s" / "trip"); it now breaks only between words, and a single word too long for the label is cut short with an ellipsis. `StudioWins_Test::theLabelBreaksOnlyBetweenWords`.
- **A framed follow spot ends on the aim for the beam it settles on** (TODO, follow spot size and framing): after a size change the heads re-aimed for three ticks only, so a zoom still moving after that (an effect's depth fade-in, a fixture's own zoom smoothing, a slow tick) left them aimed for an in-between beam, a little high or low on the person, until something else re-aimed. They now keep re-aiming while the heads' beams move, and once more after they stop; a running cue fade is kept as before. `EffectInstance_Test::followSpotReaimsUntilTheZoomSettles`.
- **The Rig Overview draws the upstage line** (0.6.0 known issue "The 3D view does not draw the Upstage line"): with the Stage layer's Upstage line shown, the Rig Overview's floor has it, from above and Angled, as the plot does (pale green, dash-dot-dot, labelled **Upstage line** on its stage side). `Monitor_Test::theRigOverviewDrawsTheUpstageLine`.
- **An effect over one big laid-out group no longer lays its cells out every tick** (TODO, effect host cost over many pixels): an effect on a single fixture group (the show's 6,144 step-bar pixels in one group) rebuilt every head's cell from the group's layout 50 times a second; the cells are now kept, as a multi-group look's already were, while the look covers the same groups and fixtures (a change to which is seen at once), and read again after a second, so a head moved in the group's layout shows within a second. `EffectInstance_Test::oneGroupsCellsAreKeptNotLaidOutEveryTick`.
- **The KORG nanoKONTROL2 is found when it is plugged in, and offers GO and Back** (bench, 2026-12-16): its profile named no port, so the board was never patched by itself; it now matches *nanoKONTROL2 SLIDER/KNOB* (macOS), *nanoKONTROL2 MIDI 1* and *nanoKONTROL2 nanoKONTROL2 _ CTRL* (Linux) and *nanoKONTROL2* (Windows), never the first nanoKONTROL or the Studio. Its type names **Play** GO and **Rewind** Back beside Slider 8's Grand Master, so its **Use Its Desk Roles…** gives all three; the STOP is still learned (the Stop key sits next to Play). `SurfaceSim_Test::theNanoKontrol2IsFoundAndOffersItsRoles`, `::aProfileIsChosenByTheDevice`, `QLCInputProfile_Test::shippedSurfaceTypesHoldTheirRules`.
- **The course and help pictures' numbered callouts no longer cover the words they point at** (review 2026-12-12, 15 pictures): each number now sits beside, inside the empty end of, or just outside the box it belongs to, never over a label, a button's words, a tab, a list row or another box; the outline round a label or button hugs its words, boxes side by side read as separate, and a picture that would still cover words fails the course test.
- **The rig view's plan and stand views draw as fast as in 0.5.2 again** (make perf, 2026-12-13): the rulers read Settings ▸ Units once per frame instead of once per tick label, which had made a plan frame about half as expensive again (2.3 → 3.5 ms of CPU on 240 fixtures; 2.4 ms with the fix). Nothing on screen changes.
- **The power readout no longer reads the app's settings twice a second** (stability pass, 2026-12-13): in Design mode the status bar's power estimate read its default voltage and power factor from the settings on every 500 ms tick, and re-estimated on every tick while cues ran. On macOS each read of a setting that was never saved leaves a small error object behind until the event loop clears it, and a 3.5 h offscreen playback of the Feb 3 show grew ~60 MB/h from them. The two defaults are now read at most every 30 s. `ProgrammingManager_Test::anIdleShowIsNotReEstimated`.
- **Uninstalling on Windows on Arm left the plugins and FFmpeg behind** (found by the new Windows 11 check, 2026-12-13): right after the app had run, files it loaded were still held for a moment (on Arm, Windows reads an x64 program's DLLs again to cache their translation) and the uninstaller's Delete skipped them without a word. It now tries again, a second apart, for up to ten seconds while the folder is still there; the release check says, when files are left, whether they were held only for a moment.
- **A new group from fixtures and groups together, the same in the Fixtures tab, the Lighting Studio and Build** (his show, 2026-12-13: "no way to select multiple fixtures and groups -> New Group", "should be consistent look/behavior in both Fixtures and Studio tab"): **Create Fixture Group from Selection…** now opens one window everywhere (the Fixtures tab's: one group, a group per head type, or per fixture), where the plot and Build opened an older one for fixtures alone. In Plot Layers a group and fixture rows picked together make one group (the group a block, each fixture whole) from either row's right-click; a fixture's row took the group as its loose members and a group's row dropped the fixtures. The Fixtures tab's toolbar **Add Fixture to Group** arrow ends with the same item, as its tooltip promised, is on with a group selected, and puts a group picked into an existing group as a block (it dropped it). Help: fixture-manager.md. `ContextMenus_Test::fixturesAndGroupsMakeANewGroupEverywhere`.
- **Test moves only the tested head** (his show, 2026-12-13: "more than that head is moving as I adjust", a cue live underneath): Fixture Properties' **Test** sent every other fixture's pan and tilt to 0, and a show layer started after it or above it (a scene restarted as the calibration changes, a highlight) still moved them. Now every other fixture goes dark and holds the pan, tilt and the rest it had when Test was pressed, until Test is off. Help: lighting-studio.md. `Monitor_Test::testMovesOnlyTheTestedHead`.
- **Two sACN outputs of one universe are no longer taken for copies** (review 060a): an output counted as an exact copy of another when its Art-Net node IP and port matched, which sACN outputs never set, so two sACN outputs to different universes on one interface were one "copy" and editing one removed the other. A copy is now the same protocol, interface and every setting. `ConnectionsTree_Test::twoSacnOutputsAreNeverACopy`.
- **A protocol picked in an output row's P cell lands on that output** (review 060a): picking one that sends to nodes, with nowhere to send yet, opened the pane on the universe's first output and the pick went there. `ConnectionsTree_Test::aProtocolPickWithNowhereToSendOpensItsOwnRow`.
- **Settings ▸ Performance's background look never holds the window up when it goes** (review 060a): its end waited for a full host look (seconds of system tools) on the main thread; the look holds nothing of its owner's and is no longer waited for, and one still queued is dropped. `SystemTuning_Test::aQueuedLookIsDroppedWithItsOwner`, `SystemTuning_Test::theHostLookNeverHoldsUpItsOwner`.
- **Timeline: a stray click no longer jumps a live show.** In Operate, or with the show locked, a click on the ruler or a track leaves a running show where it plays; hold ⌥ (Alt) and click to jump, as the status line says.
- **A board's STOP in Operate says what it did.** It pauses the Timeline through a real pause (a show left running from Design is held, not taken over), refuses plainly under live timecode, never says "paused" while the show runs on, and cancels a count-in again.
- **Markers that follow a cue move in the same edit** when its clip's start is typed, a drop makes a new first clip, or clips are deleted, inside that edit's undo step; rebuilding the timeline no longer marks the show modified.
- **Timeline viewer: a hold is a hold.** While the show plays and the clip's output is not open yet, the viewer no longer starts decoding the video itself after 600 ms.
- **A hit with no name reads "Hit 4" in every Sub GO line, not a blank** (bench R10.1, build 6432): the cue page's "Sub GO: fires hit …", the footer's "Sub GO: hit …", the Run tab's Sub GO tooltip and its hit buttons name an unnamed hit as the Show Tree does.
- **Removing an output says so** (bench R4.6, build 6432): Connections' Remove the Duplicate Output, Remove the Broadcast Output and Remove This Output now say "Output 2 of universe 3 is removed: Undo Patch Change puts it back." under the list; they were silent.
- **An empty Timeline names the real menu** (bench R2.10, build 6432): it said "Click the “New Show” button (top-left)", a button that is not there; it now says "Choose Show ▸ New show (top-left)".
- **Every board press that acts says so on the footer; the Shows page's add keys work** (bench 060b, build 6432): a Sub GO that fires a hit now shows "Sub GO: hit …", "… off" and "Sub GO: let go" on the main window's footer from a board key, the X-Touch's F1, the Run tab's button and ⌥⌘↩ (they reached only the Control Surfaces window); an emergency stop (the X-Touch's Shift + STOP, this computer's desk STOP, a board key bound to it) says **ALL OFF** there; and every other job a board key or desk role does says what it did (GO / Back / Stop a list, Started / Stopped a function, Blind, Blackout, Cycle, Fade and stop, Next / Previous song, Flash, Tap, Edit Live store, Record / Update Cue, Clear selection, Spotter status, Hazards armed / killed, Stop released). On the Shows page ⌘D (New video), ⌘E (New sequence), ⌘A (New audio) and ⌘N (Add a track) work without opening a menu; the timeline keeps ⌘D for Duplicate, a text field keeps ⌘A, and the Show Tree and the Lighting Studio keep their ⌘D.
- **Fixed: the Timeline's buttons could show their words under the icons in the top bar** (Windows CI, main b266b5aaf): where the transport row fitted with room to spare (Windows' narrower font, or a wide window), refitting it put "Show" and its neighbours back under their icons after the top bar had moved the words beside them, making the bar taller. The Timeline's tools keep their words beside the icons while they are in the top bar, and under them again at home. `MainBar_Test::theShowsToolsKeepTheirWordsBesideInTheTopBar`.
- **A marker's name box shows when you double-click it** (his bench R2.4, build 6432): the box opened, but the marker lane is painted over the timeline's items, so it sat under the marker's band and the double-click looked dead; the lane is now painted around it. `TimelineViewer_Test::aMarkerDoubleClickShowsItsNameBox` (the window's own double-click, and the box's pixels on the screen).
- **New Show puts the new show on the timeline at once** (his bench R2.10, build 6432): a new show that sorted just before the one shown kept the list's place, so the timeline went on drawing the old show's tracks while edits went to the new one, until another show was picked and back. `TimelineViewer_Test::newShowIsTheOneOnTheTimeline`.
- **The Shows viewer no longer stands on one picture when the clip's output repeats it** (his bench R2.1, build 6432: Play left the picture on one frame): the viewer took any picture from the playing clip as proof it was moving, so an output stuck on its first frame (handing the same one out again) kept the fallback decode from starting; now only a picture at a new time counts, and while it decodes the time itself the stuck picture stays off. `TimelineViewer_Test::aStuckOutputFallsBack`; the app's own path (what Edit ▸ New video does with the file, then Play) is `TimelineViewer_Test::aNewVideoPlaysThroughTheAppsPath`.
- **An edit the Operate lock refuses says so** (his bench R2, build 6432: the Timeline "took no clicks" because the console was still in Operate): a clip or marker dragged, a file or function dropped, a marker double-clicked, the marker lane's right-click, Delete, and the Timeline's Edit-menu edits (rename, delete, duplicate, add, new track, song tempo) leave the show as it was and the footer and the Shows tab's status line say *Operate: the show is locked. Switch to Design (the mode button, or ⌘F12) to edit.*, once per attempt; the pointer is the no-entry sign over a clip or marker while locked; the Workbench's timeline says the same in its status line. Help: shows.md. `TimelineViewer_Test::operateLockSaysWhy` (mouse events at the main window's coordinates).
- **Fixed: a link could stay the old palette's colour, dark blue on a dark page** (ux-reviewer, UX-37 follow-up: the Show Tree cue page's "Make reusable…"): a label's links take the link colour when their text is read, and only a theme switch from Settings ▸ Appearance read them again; now every change of the app's colours does (macOS's light/dark switch too), and the Workbench's "Record it as a cue" pointer is in the theme's link colour, not a grey that all but vanished on the dark themes, and underlined while the pointer is on it. layoutsanity checks every link on the app window's pages at 4.5:1 in the light theme and a dark one.
- **Fixed: a message on the Run tab no longer moves GO or the list under your click** (his ask: "popping the yellow bar on the RUN tab shifts the screen so clicks can miss the target"): the notice line above the tabs (the amber *controller unplugged* warning, the *GO played in Design* offer) pushed the whole tab down, and the GO-held line, the crash offer, venue focus, the pad's hit, a hazard's standby call and the hit strip under GO each pushed the list or GO as they came and went. The Run tab now has a message row that is always there, at one height, for all of these, and the notice line moves into it while the Run tab shows. Each message shows whole or not at all: when they don't all fit, strictly by priority: a GO held, a controller unplugged, then the crash offer (never its buttons without its sentence), then the rest, and the others fold into **+N More** (hover to read; click for a panel over the cue list with each one whole and its own working buttons, so a folded crash offer still loads or dismisses; it never covers GO, the transport or the group masters, and GO works while it is open); empty, the row says *No messages*, dimly; the hazard call and, in a show with hits, the hit strip keep theirs; the header's buttons that come and go sit at its left. `RunTabStable_Test::noMessageMovesAControl` (1024x640, 1440x900, 1920x1080, each message alone and all together).
- **Fixed: the X-Touch's bench findings, build 6334** (his bench on dink): **MUTE** flashes its strip's group at full whatever the group's master says (a Flash was scaled by the group master, so with it down or at half the lights came out dark or dim) and the footer says what it flashes, or that the group has no dimmer or colour channel; **F1** (Sub GO) says why it did nothing (*the list isn't playing*, *cue 1.0.2 has no sub-cues on Sub GO*, *end of ...*) instead of staying silent; in the Timeline a lone **STOP** only stops (a second STOP no longer sends the playhead to the start; **REW** goes to the previous marker, or the start); **in Operate** a lone **STOP** now pauses a running Timeline (the look holds, nothing goes dark) and a lone **PLAY** resumes a paused one, starting a stopped one takes **SHIFT + PLAY** (the old *hold STOP for a second* is gone; SHIFT + STOP is still the emergency stop), and a strip's motor follows only the group it is bound to; a board plugged back in is sent its lights, scribble strips and motors again a moment after its port opens (its firmware may not be listening the first instant). `SurfaceSim_Test::theXTouchComesBackByItselfAfterAReplug`, `::theXTouchsTwoPortsComeBackInAnyOrder`. `SurfaceSim_Test::theXTouchsStopPausesAndPlayResumesInOperate`, `::onlyAStripBoundToAGroupFollowsItsMaster`. `GroupMasters_Test::aFlashIsAtFullWhateverTheGroupMasterSays`, `SurfaceSim_Test::theXTouchsMuteSaysWhatItFlashes`, `ControlMap_Test::subGoSaysWhyItDidNothing`, `ShowManager_Test::aBoardsStopOnlyStopsAndRewGoesToTheStart`.
- **The Timeline's video viewer no longer stands still while the show plays** (his bench, build 6334): the viewer shows the frames the playing clip's own output makes; when those stop reaching the screen for over half a second it now decodes the frame under the playhead itself, as it does stopped, and goes back to the output's frames when they return. Before, the playhead moved and the picture stayed on the frame it had until Stop.
- **A later cue that removes an effect fades it like any level change, no jump** (his show, going from one cue to the next): a Breathe held at its 5% floor, then GO to a cue with the same dimmer and no effect, rose over that cue's fade in instead of jumping to full on its fade out of 0. Each channel goes from where it is: over the new cue's fade in where the level goes up, its fade out where it goes down. An effect with Own Times or At Once keeps its own.
- **A wave run Once (or N times) with a spread plays every head floor to floor** (his show): with a Spread the heads started part way up the wave, went out and climbed back to that level to hold. The spread is now each head's start delay: a head waits its share of a cycle on its floor (the heads start in the order the spread chases when it loops), then plays whole cycles and ends on its floor; the run ends when the last head is done, then holds or releases. Every wave (Breathe, Dimmer and Colour Phaser, the pulses); Loop is as it was.
- **Fixed: Settings ▸ Performance's background look could outlive its owner** (systemtuning_test crashed in the Release leg on a loaded brm, train 3b71ecc8a): the host look runs on the thread pool at the lowest priority, and nothing waited for it when its SystemTuning went away, so a look still queued called a gather whose captures were gone (a test's stack, then a SIGSEGV in a later test). `~SystemTuning` now waits for its own look; the test waits for the looks themselves (up to 60 s) instead of 2–5 s, which a background-priority thread on a busy host can miss. `SystemTuning_Test::hostLookRunsOffTheUiThread`, `::operateRunsNoToolsAndDesignDoes`.
- **Fixed: the Viewer sometimes showed a clip's first picture for a time at its end** (pastItsEndThenALittleOn, val and Windows CI): a short play-on toward a time just before the end, stopped late on a busy GUI thread, reached the end, and the pause there rewound the player to 0 (Qt's FFmpeg and macOS backends both seek to 0 on a pause at EndOfMedia), so the first picture stayed up and asking again for the same time did nothing. The viewer now seeks back to the time asked for before it pauses; and a short step on (played to, muted and fast) that the busy GUI thread stopped late, past the time, is sought back to it (it showed 1.9 s for 0.7 s). The test's Windows-only skip is gone. `TimelineViewer_Test::playedOnPastItsEndKeepsItsPicture`, `aCreepStoppedLateComesBack`.
- **Control Surfaces ▸ Boards is a tree with a workspace beside it** (his bench 2026-12-07, evoms: "the format shows the same board twice"): the What's configured table over a list of the same boards is gone. One tree, by section (**Plugged in**, **Not set up**, **This show's boards, not plugged in here**, **Game controllers**), each board once with its status in words and its other ports folded under it; the board picked is the workspace beside it (under it when the window is narrow): its layout and its buttons once each (Set Up, Remove, Never for This Board, Patch It…), its patch in one line, the show's and this computer's jobs, then its map. A show opened where its boards are not plugged in says **Not plugged in here**, with no warning sign. Two universes on one port (his show: universes 2 and 79 on USB2.0-MIDI Port 1) are one row, marked **Port shared**, with *Universe 2 and universe 79 both listen to USB2.0-MIDI Port 1* and **Unpatch Universe 2** (Undo on the page). Help: control-surfaces.md; `SurfaceMap_Test::theBoardsTabListsEachBoardOnceBySection`, `::theBoardsTabFoldsTwoUniversesOnOnePort`, `::theBoardsTabUnpatchesASharedLivePort`.
- **Fixed: Control Surfaces ▸ Boards listed nothing for a board qlcconsole did not know** (his bench, build 6262, dink): the board log said "Control ▸ Control Surfaces…, the board ▸ Set Up picks one", but only boards with a known profile were rows, so there was nothing to click. A plugged-in MIDI input with no profile is now a row (*Connected, Not Set Up*): pick its profile in the Layout box and Set Up; Never for This Board works too. A network MIDI session is listed too (never set up by itself; Set Up does it by hand). Ports of a board that is set up stay folded away.
- **Fixed: a full-size Behringer X-Touch on macOS got no profile** (his bench, build 6262, dink): CoreMIDI names its two ports "X-Touch INT" (the board) and "X-Touch EXT" (its 5-pin DIN jacks), and the log said "no board profile matches this name" for both. INT now gets the Behringer X-Touch profile; EXT is known as another port of it and is never set up or asked about. The Extender, Compact and Mini are untouched. New profile tag `<MatchPort>` names such a port.
- **Fixed: opening Show Review on a 79-universe show aborted the app** (his bench, build 6228, evoms): the computer's open-file table was all but full (122519 of 122880, held by other programs), and the next thread Qt started could not get its wakeup pipe ("Cannot continue without a thread pipe"). Each universe's output thread held such a pipe it never uses (two descriptors on macOS, 158 for 79 universes, 2048 at universe 1024); the universe threads now start without one, so a big show leaves that many more for everything else. `InputOutputMap_Test::universeThreadsOpenNoDescriptors`, `ShowReviewPanel_Test::openingHoldsNoDescriptorsOrThreads`.
- **Fixed: a universe sent two ways named its live broadcast by the other leg's IP, and marked it Not connected** (his bench, build 6208, evoms): with two Art-Net outputs on two interfaces, the plugin's one parameter store per universe carried the first leg's target over to the second line opened, so By universe's Output, IP and U cells (and what was saved) read the unicast address under the broadcast leg; the stored target now belongs to the line that set it. The ⚠ sits on the leg that cannot be reached, not across the cell, and each leg's IP and universe line up with it.
- **Fixed: every other row of a list was light grey in macOS Dark mode** (his bench, build 6208): on the Default theme macOS gives an alternate row colour of #8e8e8e next to a near-black base, so the red ⚠ and grey "not patched" in Connections' By universe list (and every list with alternating rows: Add Channels, the bundle browser, the controller test, script cues, the surface map, unsaved changes, audio triggers) were hard to read; a dark palette's alternate row is now its base a few percent lighter.
- **Connections' By universe Output says only what is needed** (his bench, 6208): "ArtNet 172.18.2.62 U1", "ArtNet broadcast U0" (net:subnet:universe, "U0:1:3", only when net or subnet isn't 0), "sACN multicast U7", "WLED e0:8c:…", "DMX USB" and the widget — the protocol, where it goes and the far end's universe, no separators; the whole sentence is on hover. The U column, which says the same again, is off to begin with (Columns turns it on to type into).
- **Fixed: disabled and placeholder text was dark on dark in the dark themes** (ux-reviewer UX-37): Connections' disabled Send To ("Broadcast — type a node's IP…"), Universe on the Node and Feedback Address, and every other disabled field, label or button, were nearly unreadable; in a dark theme (and the Default theme over macOS Dark) disabled text and the placeholder are now at 4.6:1 or better on the fills they sit on, and still dimmer than enabled text. A disabled push button is measured against the face Fusion draws (lighter than the palette's Button), which now recedes toward the field colour so its text still clears 4.6:1. Light themes are unchanged. `ConnectionsTree_Test::darkDisabledAndPlaceholderTextReads`, `darkDisabledButtonTextReads`.
- **Fixed: tooltips were hard to read in Dark mode and went away too soon** (his bench, build 6208): macOS draws them as black text on a light wash over a dark window, and no theme reached them; they now follow the theme as a solid panel with a thin edge and text at 7:1 or better, and stay up as long as the pointer is on what they explain (a list row's too). Connections' Send To, Transmit Mode and Universe on the Node tooltips say it in whole sentences.

### Developer notes
- Damaged files, over and over: `tools/showfuzz` (`-DQLC_SHOWFUZZ=ON`, clang) reads damaged shows, fixture definitions, scripts, profiles, imports, pictures and sound under a memory checker and names each different fault. `ui/test/roundtrip` opens, saves and opens shows again in the app itself; by hand it also opens, plays and saves damaged ones, and cuts a save short at every file call. tools/showfuzz/README.md. `RoundTrip_Test`.
- A bench build beside the real app: `make bench-rc HOSTS=…` (`-DQLC_BENCH_SUFFIX=xtbench`) builds and installs `/Applications/qlcconsole X-Touch bench.app` with its own settings (`org.qlcplus.qlcconsole-xtbench`), user folder, bundle id and title, never touching `qlcconsole.app`; normal builds are unchanged. docs/dev/BENCH_APP.md. `BenchNames_Test`, `install-bench-app.sh --selftest`.
- Windows CI on main f7de16646 and next 495dabb3b: monitor_test's `doubleClickingANetworkNodeOpensIt` saw its topology dialog closed before it could look ("no modal dialog opened") because `theRigOverviewDrawsTheUpstageLine` left its Doc alive; freeing that Doc alone made Windows green. Nine tests that left a Doc now free it, and `Monitor_Test::cleanup()` fails any test that leaves one. Test-only.
- Release script: `make attach` takes the Raspberry Pi .deb beside CI's files (as 0.5.2 shipped it), and the notes' "Windows and Linux builds:" line names it once attached; with no performance guard result yet, `make beta` / `make release` now print why they stop instead of ending silently (the `set -e` substitution that built the message).
- Windows CI on main b266b5aaf: mainbar_test's Show Tree check no longer expects a » at 1280/1024 px (with the show controls icons only, Windows' font fits every button; with no », every button must be on the bar); the Windows Test step sets QLC_SLOW_BUILD, under which showscale_test reports its wall-clock budgets instead of asserting them (the runner ran it in 61 s and 116 s on the same code; asserted still on the gate's Release leg and CI's Linux job).
- Two shot-only tests failed on main and the gate never ran them: Lesson 1.4's picture pointed at the cue's Hold box, hidden since the Edit tab's **Next cue plays on** row took its place (the lesson's handout, student page, teacher guide and slides now say **Next cue plays on ▸ Auto-follow after 2**, and the picture marks that row); the lesson's typed steps now fail on a box that isn't on show. `effectRowLiveShots` (Fire Spread's layer page at 1024 px scrolled sideways by 10-13 px: an *applies to 0 of 2* note held its column at its one-line width beside the value's **Make reusable**; it now wraps, and the Front / Behind buttons elide at 80 px) runs its no-sideways-scroll check in every gate run, pictures only with `--shots`. A one-off effect's value no longer wraps a word or two a line beside **Make reusable** at 1024 px: with nothing to say about reach it takes that column too, and the link drops under it when beside it would need more than two lines (checked at 1024, 1280 and 1470). A callout's number in the help and course pictures never sits on other words on show: the next free place round its control is taken, and CourseShow_Test fails a picture where none is free.
- Windows CI flakes of main's f87308028 run: courseshow_test (210-280 s against the 300 s a program) is two programs, courseshow_test and courseshowlevels_test; webaccess_test's exit 127 was its PIN-log message handler appending from two threads (heap corruption), now under a lock; a Windows test that dies without a FAIL! line prints its log's tail and the event log's crash record.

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

## [0.6.2] - 2026-12-31

0.6.2 is a fix release for shows in use. If you only read one line: Blackout
and Blind keep every laser and hazard off and never move a curtain, a light
stays under Blackout and the Grand Master after its mode or address changes,
"No strobe" follows its channel to a new mode, and the footer's Grand Master
no longer takes the keyboard, so pressing **↓** can't dim the whole rig.
Update before your next show.

Shows open as they did in 0.6.1, with nothing to convert.

### Known issues

- On Windows, Pad Run, the pad's focus, walk and follow spot, MSC in and
  MIDI timecode in are off for now; the emergency stop works on every pad.

### Changed

- **Blind turns a hazard off on an inverted channel too** (safety): the frame Blind keeps on the rig had a raw 0 put on it, which a channel modifier that turns the channel upside down makes full on. It now goes out as the modifier has it.
- **No Raspberry Pi download.** The README and the guide say to build from source on a Pi. **Dev:** `make pi` builds the Pi package on the Pi 5 and checks it (`platforms/linux/check-pi-deb.sh`) with each release, for internal use; `make attach` refuses it.
- **Show Review warns about a laser that may not be held off** (the owner's OK, 2026-12-23): the app keeps an unarmed laser dark by holding every channel at 0, and only one it knows is class 3R or more. **FIX-26** lists each laser with no **Laser class** set (it counts as a plain light, so any cue, slider or preview can fire it) and each one whose definition names no off value at 0 (the maker's manuals for the Chauvet Scorpion Dual and Dual RGB list none). Class 1 and 2 are not listed. Nothing on the output changes.
- **Patch / Re-address says why Apply is off:** a conflict names the fixture
  (or the venue, or the end of the universe) that is in the way, and **Use
  Next Free** moves what is in conflict to the next free address.

### Fixed
- **A crackle on the timecode cable no longer jumps the show** (from the owner's ask 2026-12-30, "what other creative ways can we use to try to break this tool"): a click, a dropout or a lost MIDI piece could be read as a time hours away, and a list or timeline that follows timecode went there and played that cue. A new time now counts only once the next frame follows it, one frame later than before after a jump. `Ltc_Test::aClickNamesNoTime`, `Midi_Test::mtcLostPiecesNameNoTime`, `::mtcTwiceAndBackwards`. [Show control](docs/features/show-control.md).
- **With two timecodes coming in at once the show follows one of them**, the one that was rolling, until it stops; it jumped back and forth between them. Pick one in **Connections ▸ Devices ▸ Show control & sync** to be sure which. `TimecodeSource_Test::twoAtOnceIsOne`.
- **A song whose sound output is gone still ends.** Unplugged in the middle, or never opened, the output never said the song was over: the song played for ever, and a list waiting for its end waited with it. It ends when it would have. `AudioOutputs_Test::aSongWhoseOutputIsGoneStillEnds`.
- **sACN and OSC go on after a USB network adapter is plugged back in, or the computer gets another address on the same network.** Art-Net did; these two sent nothing more, STOP ALL and Blackout included, until qlcconsole was opened again, and the lights stayed as they were or went out by themselves. They are back within a few seconds now. A new address on another network still moves nothing. `E131_Test::aLineFollowsItsInterface`, `OSC_Test::aLineFollowsItsAddress`.
- **An OSC value that couldn't be sent is sent when the network is back.** OSC sends what changed; a change made with the cable out counted as sent, so the light kept its old level until that channel changed again. `OSC_Test::aChangeThatDidNotGoIsStillOwed`.
- **A USB DMX interface that can't be opened no longer crashes the app** (no permission, or in use by another program): it was listed and could be patched, and the first level sent to it ended the show. `HIDRescan_Test::anInterfaceThatDoesNotOpenIsLeftAlone`.
- **A very long OSC message no longer holds the app up.** Its first 512 values count, a universe's worth, and a path over 255 letters is ignored.
- **Linux: MIDI that comes faster than it can be read no longer crashes the app**; what didn't fit is lost and the rest goes on. (No test: it needs the system's own MIDI.)

- **One thing in a show file that can't be read costs only itself** (found 2026-12-30; in 0.6.1 too): a function of a kind this release doesn't know, or a group whose id is damaged, ended the reading there: every palette, cue and light after it in the file was gone, nothing said so, and the next Save wrote that over the show. It is now left out alone and named with the other load problems. `Doc_Test::whatCantBeReadIsLeftOutAlone`.
- **Deleting a function while a script runs it doesn't crash** (found 2026-12-30; in 0.6.1 too): a script kept hold of what it had started and what it waited for, and reached for it after it was deleted. A script waiting for one goes on now. `Script_Test::aFunctionDeletedMeanwhile`.
- **A pasted invisible character never stops a show from saving** (found 2026-12-30; in 0.6.1 too): a name or note pasted from Word or a web page can hold a character no show file can (its line break within a paragraph, a vertical tab). From then on every Save failed as if the disk were full, there was no recovery copy either, and nothing said which name it was. The show now saves, without that character. `Autosave_Test::aPastedInvisibleCharacterNeverStopsASave`.
- **A damaged show's hazards wait for their spotters** (safety, found 2026-12-30; in 0.6.1 too): a show file cut off before the part that says who spots its hazards still opens, as far as it can be read, but it put every laser, haze and flame back on the **Board operator** alone and said nothing. A cue list built again in it, or saved from it, then fired them on one person's hold. Now none of them fires until it has its spotters again, and the message about the damaged file says so. `HazardArming_Test::aCutShowsHazardsNeverFireOnTheBoardAlone`.
- **A full disk never cuts off a file you save** (found 2026-12-30; in 0.6.1 too): a fixture definition, controller profile, channel modifier, effect preset, effect script, studio template, `.qlcb` bundle, controller settings and the web page's passwords were written over the old file, so a disk that filled up partway left half a file, or none, and most said it was saved. The old file now stays until the new one is all there. `QLCFile_Test::aFileIsWrittenWholeOrNotAtAll`, `QLCFixtureDef_Test::aFullDiskKeepsTheDefinition`, `ChannelModifier_Test::aFullDiskKeepsTheCurve`.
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
- **A show from someone else can't take a file of yours with it** when you save it.
- **Smaller ones from the same review**, in the update check, Import Connections, the spoken cues and MSC output.
- **After Identify, Locate or Reset, Return or Space no longer presses another button** (safety, 2026-12-31; in 0.6.1 too): in Fixture Properties and in the small Fixture Test window it could reset the light. `Monitor_Test::returnAfterIdentifyNeverResetsTheLight`, `returnAfterLocateNeverResetsTheLight`.
- **Simple Desk: a channel let go of on any universe but the first goes back to its light's default** (found by the crash hunt, 2026-12-31; in 0.6.1 too); it went to 0. And letting go of one on a universe that was deleted no longer crashes the app. `SimpleDeskEngine_Test::aUniverseDeletedUnderHeldLevels`, `GenericDMXSource_Test::aUniverseDeletedUnderASource`.
- **The RGB Matrix editor no longer crashes the app when "None" is picked as the fixture group** (found by the crash hunt, 2026-12-31; in 0.6.1 too). `Crashes_Test::aMatrixWithItsGroupTakenAway`.
- **Identify and Reset in Fixture Properties no longer rename each other or crash the app** (found by the crash hunt, 2026-12-31; in 0.6.1 too): on a light whose definition has them, a click sent the value, then wrote to a place in memory that was no longer the button's. In a released build Identify greyed Reset and left it reading "Identify", or the app crashed. Each now greys itself and says what it is doing until the value is taken back. `Monitor_Test::fixturePropertiesIdentifyAndResetSayTheyRun`.
- **A light on the plot can be made a Generic dimmer without crashing the app** (found by the crash hunt, 2026-12-31; in 0.6.1 too): choosing **Generic** in a light's properties left it for a moment with no mode at all, and the plot, redrawing it, crashed. It goes straight to its new channels.
- **A GO that arrives while a show is still opening is refused** (found by the crash hunt, 2026-12-31; in 0.6.1 too): a board, a phone, a clock or OSC could start a cue list that was only half read, and the output timer then read it while the rest was being put in, which could crash. ALL OFF is always taken. The same goes for a hit or a button of the board.
- **Another show can be opened with a Flash button held, or a Simple Desk cue list playing** (found by the crash hunt, 2026-12-31; in 0.6.1 too): with a Flash button's key or pad still down (or latched) as its scene was deleted or another show opened, the output timer went on asking the scene that was gone for its levels, and the app could crash. With a Simple Desk cue list playing, opening another show hung the app for good: it waited for a frame of the timer it had just stopped.
- **A universe deleted with lights still in it no longer crashes the app** (found by the crash hunt, 2026-12-31; in 0.6.1 too): Delete Universe warns that its lights lose their output, but a level slider, an XY pad, a flash, a script, an audio trigger, a Simple Desk level or a cue list that used one of them went on writing to the universe that was gone, and the windows for a channel group, Channel Behaviour & Modifiers and Remap Fixtures crashed as they opened.
- **The XY pad's properties no longer hang the app over a light with no address** (found by the crash hunt, 2026-12-31; in 0.6.1 too): moving the pad on its Presets page with such a light in its list stopped every output for good.
- **A song given another file while it fades out, or paused the moment it starts, no longer crashes the app** (found by the crash hunt, 2026-12-31; in 0.6.1 too): choosing another file in a playing song's editor stops it first, but a song with a fade out went on reading the old file, which was gone. And **Pause** within the first moments of a song, before the sound card was open, crashed; the song now starts paused.
- **A show whose beat comes from the audio input no longer crashes the app when another show is opened** (found by the crash hunt, 2026-12-31; in 0.6.1 too): a QLC+ show can be saved that way. The audio input was let go with the show, and the beat went on using it. Opening a second show of that kind also left it with no beat, and so did choosing another audio input; both listen again now. `Crashes_Test::anotherShowWhileTheBeatIsFromTheAudioInput`.
- **Another show opened while a light flashes for Locate no longer freezes the app** (found by the crash hunt, 2026-12-31; in 0.6.1 too): **Locate** flashes for about a second and a half. A show opened in that time, with fewer universes than the light needed, could hang the app for good, since the flashing ended on a universe that was gone. Locate now ends as its show is shut. `Crashes_Test::anotherShowWhileALightFlashes`.
- **A show sent from the web page never takes the open one from under a window** (found by the crash hunt, 2026-12-31; in 0.6.1 too): with **Fixture Properties**, a menu or a question open here, the show was replaced under it, and the next edit there crashed the app. What is open is now shut first, as **Escape** does, and then the show sent is opened. One that can't be shut in 30 seconds keeps the open show, with a line saying so. `Crashes_Test::aShowFromTheWebUnderAnOpenWindow`.
- **A new function with another kind's heading selected no longer crashes** (found by the crash hunt, 2026-12-31; in 0.6.1 too): in the **Functions** tab, a click on a heading such as **Chaser** and then **New Collection**, **New EFX**, **New RGB Matrix** or any other New of a different kind ended the app. The new function now goes under its own heading; with a folder of another kind selected, in a folder of that name under its own. `Crashes_Test::aNewFunctionWithAnotherKindsHeadingSelected`.
- **Delete on a folder of palettes no longer crashes** (keyboard fuzz test, 2026-12-31; in 0.6.1 too): in the **Functions** tab, **Delete** on a folder in its **Palettes** list, answered **Yes**, could end the app with the show unsaved. Every palette in the folder, and in the folders in it, now goes. `EditorGuard_Test::deleteTakesWhatItNames`.
- **Another show opened while a script, sound or video plays in its editor no longer crashes** (keyboard fuzz test, 2026-12-31; in 0.6.1 too): with one playing in its editor in **Build**, its last "stopped" came after it was gone and ended the app as the next show opened. `EditorGuard_Test::aPlayingScriptGoesUnderItsEditor`, `::eachEditorLetsGoOfItsFunction`.
- **Delete in the Functions tab says what it takes, and takes it all** (keyboard fuzz test, 2026-12-31; in 0.6.1 too): a palette was called a function, the cues that use it weren't named, and they were left with a look that was gone. It now asks as **Build** and the Library do, naming each cue, takes the palette out of them, and **Undo** in the Show Tree brings it back. With a folder and other rows selected, only the first folder went, though all were named. **No** is the answer **Return** gives. `EditorGuard_Test::deleteTakesWhatItNames`.
- **The last part of a save is checked too** (found 2026-12-31 by GitHub's check; in 0.6.1 too): on a full disk, the Linux app from GitHub could still cut off a small show, fixture definition or controller profile (16 KB or less) and say it was saved. On every system the same could happen to larger venue corrections, board backups, page sets and remembered Eos fixture choices. Each of these now keeps the old file and says so. `QLCFile_Test::aFullDiskKeepsEachKind`, `::everySaveLooksAtItsLastPart`.
- **A letter typed in Run never moves the cue picked** (safety, the owner, 2026-12-30; in 0.6.1 too): the list went to the next cue that starts with that letter, in Design and in Operate, so **Enter** or **Load** then put a cue nobody picked on standby. A letter typed on the box that names the cue list changed the list **GO** plays. Letters do nothing in either now, in the Run tab and on a Virtual Console Cue Runner. Click a cue, use the arrows or type its number. Keys given to hits and hazards work as before. `CueRunner_Test::aLetterNeverMovesThePick`, `::aLetterNeverPicksAnotherList`.
- **Only a pick in its open list changes the cue list Run plays** (safety, 2026-12-30; in 0.6.1 too): the box that names the list kept the keyboard after a pick, so **↓** pressed to move down the cues put **GO** on another cue list at once, in Operate too. **↑**, **Home**, **End** and the Page keys did the same, and so did the mouse wheel over the box on Windows and Linux. Those keys now go to the cue list, and the wheel does nothing there. Click the box, or press **⌥↓** on it, to pick another list. `CueRunner_Test::noKeyOnTheClosedBoxPicksAnotherList`, `::theWheelNeverPicksAnotherList`.
- **A letter typed on a Virtual Console Cue List never moves the cue picked** (safety, as in Run, 2026-12-30; in 0.6.1 too): in Operate it went to the next cue that starts with that letter, and **Play** then started there. Click a cue or use the arrows. `VCCueList_Test::aLetterNeverMovesTheCuePicked`.
- **A group master on the Run tab never has the keyboard** (safety, keyboard test, 2026-12-30; in 0.6.1 too): a fader clicked kept it on Windows and Linux (on a Mac only by Tab, with macOS's *Keyboard navigation* on), so **↓** meant for the cue list dimmed the group and **Home** took it to nothing. The mouse, the wheel and boards move it as before. `RunTabStable_Test::aGroupMasterTakesNoKeys`.
- **A Flash held on the Virtual Console always goes off** (safety, keyboard test, 2026-12-30; in 0.6.1 too): the light stayed on when its key was let go after **Shift**, with **⌘** held too, or after another tab, another field or another app took the keyboard, and when a key, a pad or the mouse was still down as Design came, or as its frame was disabled or turned to another page. A playback fader's flash stayed at full in the same way, and from a pad that sends its pressure or a key pressed twice. `VCButton_Test::aHeldFlashKeyIsAlwaysLetGo`, `::aHeldFlashPadIsAlwaysLetGo`, `VCSlider_Test::aHeldFlashGoesBackWhereItWas`.
- **Virtual Console keys work after a click in one of its lists or on a fader** (keyboard test, 2026-12-30; in 0.6.1 too): in Operate, once a cue list, a fader or a drop-down on the console had the keyboard, a letter given to a button did nothing, and an arrow given to one moved the list or the fader instead. The keys you gave the console's widgets now come first; a text or number field still keeps what you type in it. `VCButton_Test::theConsolesKeysWorkFromAListInIt`.
- **Space on the Timeline, and ⌘F12, act once however long they are held** (keyboard test, 2026-12-30; in 0.6.1 too): held a moment too long, the key repeated, so the Timeline played and stopped in turn and the console went to and fro between Design and Operate. Full Screen too. `AppViews_Test::aHeldKeySwitchesOnce`.
- **The footer's Grand Master never has the keyboard** (review of 0.7, 2026-12-30; in 0.6.1 too): right after a show opened, and on the first Go to Operate, it could, so **↓** dimmed the whole rig and **Home** took it to nothing (on a Mac only with macOS's *Keyboard navigation* on). The mouse, the wheel and boards move it as before. `AppViews_Test::theFootersGrandMasterTakesNoKeys`.
- **Lights go out with their cue whatever fades its looks have** (safety, rehearsal and review of 0.7, 2026-12-29; in 0.6.1 too): with a fade out of its own on a Dimmer look, lights with no dimmer channel (LED bars and strips that are only red, green and blue) stayed lit once the cue, whose own Out was 0, was let go of: by a GO past it, by Stop, or by leaving it in Design. Nothing was playing, and the next cues came up over them. They go dark now, as the lights beside them do. `Scene_Test::aSceneAlwaysLetsGo`.
- **"No strobe" and the other channel settings follow their channel when a light's mode changes** (safety, review of 0.7, 2026-12-29; in 0.6.1 too): a channel modifier, HTP or LTP and Can fade stayed on the channel number, so after a mode change that moves the strobe the limit was on another channel and the light could strobe. They go with the channel, by its name. One whose channel the new mode doesn't have waits for it: change the mode back, or undo, and it is set again. `Doc_Test::aLimitFollowsItsChannelToTheNewMode`, `Fixture_Test::channelSettingsFollowANewDefinition`.
- **Blackout and the Grand Master hold a light after its mode or address changes** (safety, review of 0.7, 2026-12-29; in 0.6.1 too): a light whose dimmer moved to another channel, by a new mode, a new address in Fixture Properties or Remap Fixtures, stayed lit in a Blackout and at Grand Master 0 until the show was opened again, and what was on its old channel was dimmed in its place. The new channels are the masters' at once. A channel that is still the same one keeps its level; a new one starts at its default, as when a light is patched. A dimmer patched where another light's pan was no longer comes on at that pan's value in a Blackout. `Doc_Test::aModeChangeStaysUnderTheMasters`, `::aNewAddressStaysUnderTheMasters`, `::remappedFixturesStayUnderTheMasters`.
- **A follow spot never changes where the show has its subject** (found 2026-12-29): with no stick touched, a cue whose spots follow someone wrote that person's place into the **next** cue as it ended. A place recorded there was gone with no message and nothing to undo; where the next cue was in Default, the person's home went, and every place recorded from it shifted with it. The stick now only flies the subject, over what the show has: saving in the middle of it, **Persist**, a quick GO, or dragging the person on the plot meanwhile all leave the show as you made it. If the next cue moves the person, the lights go there over its fade, and the stick goes on from there. With **Persist**, where you drove someone is no longer saved with the show, and lasts until a cue moves them or you change between Design and Operate. Help: stage-targets.md "Moving a follow spot". `Blocking_Test::flyingASpotNeverWritesTheShow`.
- **A flood of Hazard Kills can't freeze the app on Windows** (2026-12-25): each Kill from a board or a pad queued its own clean-up, and with hundreds of thousands waiting, Windows never let the app get through them. Now one waits, however many Kills came. Seen only in a test that sends Kills without a pause; the hazards were off throughout. `HazardArming_Test::manyKillsQueueOneFinish`.
- **A Blackout key tap heard late is still a tap** (12-24): a guarded Blackout key's hold ends only after any let-go the board already sent is delivered, so a slow frame or a busy app can't turn a tap into a blackout. `SurfaceMap_Test::aBlackoutTapHeardLateIsStillATap`.
- **A spotter's Kill, or Hold let go, on a board or a game controller never waits for a busy screen** (safety, 2026-12-24): a MIDI board and a pad are read on their own thread, but what they sent was then queued behind whatever the app's window was doing, so a hazard stayed on for as long as the window was busy. Those two now go straight from the device to the output, as a phone's KILL does. A press of Hold or Arm still goes the ordinary way, and a press older than a let-go counts for nothing. A Kill learned on a stick or a trigger is not covered: use a button. `HazardArming_Test::aKillNeverWaitsForABusyMainThread`, `::aLetGoNeverWaitsForABusyMainThread`.
- **Move in black moves heads whose dimmer is inside the head** (2026-12-23): many moving-head definitions put the Dimmer in the head rather than on the whole fixture (LED Movinghead+Circle, 36LED Moving Head), and those were skipped, so they swung as the GO lit them. They now go to their next position while dark. A light with several heads moves only when all of them are dark, and a colour ring left on counts as light. What looks different: with Move in black on, these heads turn before the GO, not with it. `MarkPlanner_Test::aDimmerInsideTheHeadIsMovedInBlack`, `::aColourRingIsLight`.
- **Only a deliberate command moves a curtain** (the owner's ask, 2026-12-23): a fixture that behaves as Machinery, a One-shot or a Switch stays where it is under a preview, an editor's Test, the scene editor's sliders and the programmer, whatever they play; the lights in the same scene still follow. Held at the output, so a mistake in what is previewed can't move it. A GO, a button, a fader and the Simple Desk move it as before. `TrackBack_Test::onlyACommandMovesACurtain`.
- **Highlight, Flash and Locate leave curtains, kabukis and relays alone** (2026-12-23): they find a light, and
  sent 255 to a selected curtain on a dimmer channel, a kabuki or a relay, in Design and in Operate. Locate says why.
- **Solo no longer closes the curtain** (the owner's bug, 2026-12-23: "solo button closes the curtain too"): the Workbench's **Solo** let go of the cue in edit, so the plot and the Rig Overview drew the curtain where the real one was, shut if nothing had run; on the curtain's own layer it could move the real one. A Solo, Stop, picking nothing and a Test of a light now leave it where the cue has it, and a scene that sets the curtain is drawn there without moving it. **Blind** in Operate draws it where the cues before left it, not closed. `TrackBack_Test::noPreviewControlClosesTheCurtain`, `ShowTreeWorkbench_Test::soloLeavesTheCurtainAlone`.
- **A held curtain says so, and says before a press moves it** (the owner's ask, 2026-12-23): the Run tab has a line for each curtain, lift or turntable ("Main drape: open, held since 1.0.1"), and so do the footer's stage chip on hover, **Why is this on?** and the phone's Run page. When GO, a jump or Back would move one, **NEXT** says it first ("moves Main drape: open to closed"); for Back it is on the machinery line and on the button's hover. `TrackBack_Test::theCurtainSaysSinceWhenItIsHeld`, `::aJumpSaysWhichCurtainItMoves`, `CueRunner_Test::aCurtainIsSaidHeldAndWarnedOf`.
- **Blackout cuts every laser and hazard until the next GO, and never moves a curtain, kabuki or relay.**
- **Blind no longer keeps a hazard on:** one its cue had on goes off as Blind begins. It stayed on before, and Hazard kill couldn't stop it.
- **Lights already on the plot no longer show in the Lighting Studio's Inventory** (the owner's report 2026-12-23: AT1-3z, on its tower and still listed): the list could be made while a show was opening and its plot was still empty, and then stayed that way until something else changed. It now follows the plot, whatever puts a light there or takes it off: opening a show, undo, copy and paste. `Monitor_Test::theInventoryFollowsThePlotBeingRefilled`.
- **Lighting Studio: a click or double-click no longer moves a light** (the owner's bug, 2026-12-23: "double clicking a fixture is moving it"): a light started to move from the first pixel, so a hand that slipped a little during a double-click dragged it, and letting go snapped it to the grid. Now nothing moves, on the plot or in a structure's editor, until the pointer has gone the usual drag distance (about 10 pixels). A target, power source or network node is no longer snapped to the grid by a plain click, and drawing a selection box round things no longer snaps them either. `Monitor_Test::aSlippedClickMovesNothing`.
- **Lighting Studio: Undo puts a dragged light back in every view**: a light dragged in Front or Side view recorded nothing to undo, and one hung on a truss was not put back in Top view either. One Undo now returns it to where it was, its height, its truss and its place along it included. `Monitor_Test::undoPutsADraggedLightBackInEveryView`.
- **GO lights the stage again after Fade and stop in Design** (found 2026-12-23): with a Show Tree cue showing in Design, **Fade … and Stop** left its lights held at zero over the next GO, in Operate too.
- **Zoomed in, a crowded piece shows its lights.** When a fountain's or a
  truss's lights cover most of it, the plot shows a blue count instead. Zoom
  in and each light with room to click is now drawn and can be picked, and the
  count is only of lights still hidden, such as several piled on one spot. The
  piece itself stays clickable, and the count is back when you zoom out.
- **Closing with the Simple Desk open could crash on Windows:** its cue list was still asked for rows as the window hid, after its cues were gone.
- **Fixtures tab: Group ▸ makes a new group of the selected fixtures** (the owner's bug, 2026-12-23: "I cannot select multiple fixtures to create a group"): **Create Fixture Group from Selection…** is the first item in the right-click menu's **Group ▸**, for one fixture or many, or several groups, and in a show with no groups yet. It was only under **Selection ▸**. In the toolbar's **Add Fixture to Group…** list it comes first too, not below every group. `FixtureManager_Test::theGroupSubmenuMakesANewGroup`.
- **Rig Overview: a light whose Strobe channel says "No strobe" no longer blinks** (the owner's star lasers, 2026-12-23: "base intensity on lasers makes em blink"): the drawing took the word "strobe" in "No strobe" or "Strobe off" for a strobe, and flashed the light about once a second whenever it was lit. Only the drawing was wrong: nothing sent to the lights changes here. `StudioWins_Test::noStrobeIsSteadyInTheRigOverview`.
- **An intensity or colour level stays out of a fixture's strobe range**: about 50 channels in the fixture library put a strobe on the dimmer's own channel (0-134 dims, 135-239 strobes) and say so only by name, so a level over half strobed the light. A Dimmer or Colour look, an effect, an RGB matrix and Locate now use the steady range: full is its top, and a value is never higher than it was. A look that relied on 100% reaching "Open" at 255 is now full at the top of the dimming range. Left as they were: a few whose definition is unclear (dimming named "100% to 0%", or the strobe below the dimmer), and raw values set by hand. `QLCChannel_Test::levelStaysInTheSteadyRange`, `::noStockLevelLandsInAStrobe`, A channel modifier that already does the limiting (his "LED-No Strobe") is not limited a second time. `QLCPalette_Test::aLevelNeverLandsInASharedStrobe`, `::aNoStrobeModifierIsNotLimitedTwice`.
- **Betopper LM70: its dimmer is an Intensity channel** in the fixture library. It was filed as an effect, so a Dimmer look did nothing to it. By Betopper's manual the channel dims to 134, strobes to 239 and is full on above; levels now stay in the dimming part. A show that carries an older copy, as a plain 0-255 dimmer, keeps it until its definition is updated.
- **Plot Layers keeps closed folders closed.** With something selected on
  the plot, clicking a layer's padlock or eye, dropping a group, or selecting
  something else opened folders you had just closed. They now stay closed; a
  closed folder with something selected inside is outlined. Show in Plot
  Layers still opens the way to the row.
- **A light picked in Plot Layers is only that light.** Picking the row of a
  light filed in a fountain's group selected every light and part of the
  fountain on the plot. A click on the plot still takes the whole fountain.
- **The Fixtures list shows a new address at once.** A fixture moved in
  Fixture Properties kept its old address in the list until something else
  redrew it.
- **OK in Fixture Properties takes an address you have typed but not left,**
  or stays open and says why the fixture can't move there.
- **Lists keep the sort you pick** (the owner's bug, 2026-12-23: "everytime I start the fixture groups are unsorted"): click a column header on the Fixtures tab and the list is sorted that way at the next start. The same for the Function Manager, the fixture and function pickers, the import lists, a universe's device list, a slider's level list and a board's control table. It is kept on this computer, not in the show. And fixture groups are listed by name when the tab is sorted by address (they were in the order they were made), as they are in the group menus and pickers. `FixtureManager_Test::groupsAreByNameUnderTheAddressSort`, `::aClickedSortIsKeptForTheNextStart`.

### Developer notes

- The gate tests the pool's own tools, and its cloud Linux host starts only
  when the other Linux hosts are down or well behind.
- `make dmg` and `make release` on a locked Mac say to unlock the screen
  first, not that the notary profile is missing.

## [0.6.1] - 2026-12-23

0.6.1 is a fix release for shows in use. If you only read one line: with the
Rig Overview open, 0.6.0 could use more and more memory and could crash on a
show with WLED props, three fixture group bugs could change what a cue
lights, and Refine and Quick Focus could move the wrong light when the one
you picked was past universe 1. Update before your next show.

Shows open as they did in 0.6.0, with nothing to convert. Once you delete a
fixture group in 0.6.1, keep saving that show in 0.6.1 or later: 0.6.0 opens
it, but saving it there drops the note that keeps the deleted group's number
from being used again.

### Known issues

- On Windows, Pad Run, the pad's focus, walk and follow spot, MSC in and
  MIDI timecode in are off for now; the emergency stop works on every pad.

### Added

- **Course Lesson 2.8 (optional): Typing the show,** a short class on the
  Show Tree's command line.
- **Help pictures:** the Behringer X-Touch has its drawing, every board's
  drawing shows its GO, Back, STOP and Grand Master, and power distribution
  has pictures.

### Changed

- **Show Review stops a show whose hazard key can't be pressed.** A Hazard
  hold, arm or kill set on a device that is unplugged, not patched in this
  show or turned off is now an error that names the key and says why. It used
  to pass as set up.
- **The course can be worked through alone,** on a Mac, Windows or a
  Chromebook, and its steps and pictures match 0.6. The classroom show opens
  at the Standard level.

### Fixed

- **Refine and Quick Focus reach lights on every universe.** On universe 2 or
  later, the light you picked stayed where its cue had it, and a light on
  another universe could move instead. Venue Focus, the flash that shows which
  light you picked, and the look a stopped timeline show holds had the same
  fault. Cues, and lights on universe 1, were never affected.
- **The Rig Overview no longer uses more and more memory, or crashes, on a
  show with WLED props** such as staffs, wands and fountain rings. In a real
  show it grew by about 10 MB a minute until the window was closed.
- **A song lets go of its sound output when it stops.** Every play used to
  keep some memory until you quit.
- **A new fixture group never takes a deleted group's number.** Cues that
  used the deleted group could light the new one.
- **A light added to or taken out of a fixture group is right in every cue at
  once.** Two layers of a cue could both drive it until the next edit in the
  Show Tree. A change made in Operate reaches the cues when you go back to
  Design.
- **Rebuild Composite from Members** takes the lights of the right groups.
- **Space in the Run tab's Cue # box is no longer a GO.** GO is the GO button,
  or Space after you click the cue list. Enter still loads the number you
  typed.
- **The curtain line and number line stay under Stage.** Opening one show
  after another could file them under one of your own plot layers, so hiding
  that layer hid them. A show saved that way is put right when it opens, and
  showing or hiding a line can be undone.
- **The Show Tree command line:** `section` works on an empty cue list, and a
  colour or level typed for several layers makes one palette, not one per
  layer.
- **The cue sheet and tracking sheet are readable in the dark theme,** and the
  cue page's Tracking tab is no longer cut off.
- **A board whose port name on a Mac has a slash in it is found** when you
  plug it in.
- **Show Review's "gobo slots with no picture" note** no longer comes and goes.

### Developer notes

- `ui/test/benchwalk` walks the bench steps for Record as a Cue and the rig
  day through the whole app in the gate.
- The gate pool has a watchdog and leaves out a Mac that is low on memory
  (docs/dev/POOL_FAILURES.md).
- This section replaces 0.6.0 entries that a merge had put back under
  Unreleased; they are in the 0.6.0 section below.

## [0.6.0] - 2026-12-19

0.6.0 is a spotters, boards and Shows-timeline release. If you only read
one line: a spotter holds a hazard from their own phone, every control
surface is set up in one window, and a song on the Shows timeline brings its
own tempo, cue lists and video.

- **Spotters on phones:** a hazard can need several spotters, each holds it
  from a phone paired by a QR code, the show has a crew network for the
  phones, and a board can show each spotter's status.
- **Control Surfaces in one window:** Control ▸ Control Surfaces… lists every
  board, desk and game pad this computer and the show know, with their maps,
  set-up, Board Log and per-board checks. Boards are drawn as they are built
  and each has one footer chip with its own menu.
- **Shows timeline:** drop a song and it keeps its own tempo map, cue lists
  lay out on a track and play, video plays inline while you build, a
  transport bar sits on the bar, and Rehearse scores your calling per cue.
- **Songs are the default:** a new production numbers Show.Part.Iteration,
  a cue carries its fades and follow, and the calling script is one click
  from a cue list.
- **Fixture Properties in tabs, Levels (Student, Standard, Advanced) and
  Lighting Studio views** make the big windows fit a laptop and the course.
- **The web editor** at qlcconsole.org/edit/ looks and works like the app.
- **A row per output:** Connections ▸ Devices, By universe, a universe sent
  two or more ways reads "2 outputs" with a row for each under it (its own
  cells, ⚠ and settings); right-click for Remove This Output (undoable) or,
  on the universe, Add Another Output… (sends nothing until Send To is
  filled in; each output needs its own interface, and a broadcast and an
  output to a node never share a network). A duplicate output, or a
  broadcast beside an output to a node, is warned about with a one-click
  fix, never removed by itself.
- **Show safety in Operate:** a stray double-click, Stop press or held GO key
  can no longer play, stop or run through the show.
- **The Behringer X-Touch runs the show:** its keys light when they would do
  something, its view keys pick Cues or the Timeline, and a replug brings it
  back by itself.
- Fixture library: 5 definitions from QLC+ upstream (1 new, 4 updated; 1,793
  checked, base 1bd1e92c8). Translation catalogues refreshed.

### Known issues

- On Windows, Pad Run, the pad's focus, walk and follow spot, MSC in and
  MIDI timecode in are off for now; the emergency stop works on every pad.

### Added

- **Hazards and spotters.** A hazard can need several spotters, and a
  Burst hazard (flame, CO₂) is held from a spotter's phone. A Hazard type
  sets a kind of fixture once for every unit of it, and the Rig Overview
  shows each hazard's state. Older versions cannot open a show whose
  hazards need spotters, and say so.
- **Spotters use their phones.** One tick and a QR code for each spotter;
  the code works as soon as you add it and one sheet prints them all. A
  spotter's phone can hold a hazard before the show's PIN is entered. The
  iCON P1-M's screen names the spotters, and a board shows each spotter's
  status.
- **A crew network for the phones:** File ▸ Show Settings ▸ Crew sets the
  network phones answer on. They answer on the show network whenever it is
  there, and on every network only while you are testing. A phone is sent
  to an address it can actually reach.
- **Crew calls on phones:** the house curtain, house lights, follow spot
  and fly rail are stations named in Show Settings ▸ Crew; a cue carries a
  standby and a GO call for each.
- **Control Surfaces in one window.** Control ▸ Control Surfaces… holds the
  boards, the desk, the game pads and the hazard keys, with a tree of every
  board, per-board set-up and per-board hardware checks. A
  board's console keys belong to this computer in every show.
- **One footer chip per board,** with a menu (Map, Send to Board Again,
  Profile, Feedback, Board Log, Lamp Test). The Board Log keeps the last 500
  messages in and out, decoded and kept on disk. Click the Load chip to see
  what is loading the engine.
- **New boards and set-up:** the Behringer X-Touch (MC mode), the iCON P1-M
  desk, the Akai LPD8 and LPD8 mk2, the PreSonus FaderPort 2 and the APC
  boards are known. A board you plug in is set up by itself or asks first,
  its lamps are lit right after, and a game pad sets itself up when it
  appears.
- **Boards are drawn as they are built,** with the maker's size, keys and
  faders, a moved fader named on the map, and Print Key Labels… at the
  real pad sizes with a legend card. Each board has a usability rating so
  you can pick the right one for the job.
- **Every board job from the map:** click a key to see and set its job,
  one job per control. **Assign to Control…** puts a hit on a game pad's RT,
  a board control, or both. Edit Live trims the running cue from a board in
  Operate.
- **Shows timeline: song, tempo and cue lists.** Drop a song on an empty
  timeline and it keeps its own tempo map. Tempo detection finds steady
  songs and lands the grid on their bars, and several songs can follow each
  other on a track. Drag a cue list onto a track to see and set its cue
  times; the Show plays them, and the timeline hands off to the cue list
  and back.
- **Shows timeline: transport and viewer.** A bar with To Start, Play and
  Stop sits on the timeline; a count-in then Play starts the song with no
  pause. The Viewer shows the video frame under the playhead, playing or
  not. Right-click a clip for Delete Clip, and right-click the Functions
  list to add a function at the playhead.
- **Video plays inline while you build** (each video or audio track has a
  mode: Build, Train or Operate), and **Rehearse** (the play chip's ▾)
  scores your calling of each cue of a laid-out Show.
- **Walk the show:** in Operate the walk follows the running cue, and the
  phone's Run page can leave a note on the cue being walked.
- **Tracking you can keep:** "= tracked", Tidy Repeats and + Cue from
  Duplicate. A cue's fades and follow are on its Edit tab, with the
  commands fade, hold, follow and section, and a new cue takes the fades
  before it.
- **A calling script per cue list,** one click from the list. **Search
  this tree** above the Show Tree finds a cue, layer or list by name.
- **A new show says where to start:** File ▸ New lands on Fixtures, and an
  empty Fixtures tab or plot shows its first steps as buttons. A board can
  record into a cue when a layer of it is open.
- **A layer's page is in sections you can tell apart,** and Release moves
  up to a This cue strip. An effect's settings are set live on the layer
  page, for this cue or everywhere, and effects are found by what they do:
  searching *breathe* or *circle* finds the ones that do it. The effect
  panel is two tabs, Shape and Timing.
- **Lighting Studio:** saved camera views, frost and CTO / CTB / CCT in the
  beam, shutter and strobe in the Rig Overview, Print the plot, and a Light
  Map at subject height. On the plot: Number in plot order, patch clashes
  outlined on the DMX overlay, and Label Fields.
- **Operate locks the patch:** Fixtures and Connections wear a lock on
  their tabs while the show runs.
- **Connections ▸ Devices holds everything the Universes tab does,**
  including a universe's Slot (Tour or House), and feedback is patched like
  input and output. Patch ▸ Apply sends each universe on a plot node to
  that node.
- **Behaves as and arming:** every fixture is a Light, Machinery or a
  hazard, and a Burst hazard (flame, CO₂) is armed before the next cue
  fires it.
- **Show Review:** every finding says how to fix it, with a one-undo Fix
  button where it can.
- **The web editor looks and works like the app** at qlcconsole.org/edit/.
- **Levels:** Student, Standard and Advanced in View ▸ Workspace trim the
  app to the course path. Fixture Properties is in tabs (Fixture, Place,
  Aim & Beam), and the effect designer docks where you are.
- **Record as a Cue:** right-click a scene, or use the button in Build's
  Workbench, to make a Show Tree cue that plays the scene itself. A later
  change to the scene shows in the cue.
- **A warning when the rig view slows the DMX:** the footer says **The rig
  view is slowing the DMX output**, how much is late and what to do about it,
  and clears once the output is on time again. See [System
  tuning](docs/features/system-tuning.md).
- **Sub GO fires a cue's hits** when the cue has no sub-cues: one hit as its
  own trigger would, several in turn. The cue page's Sub GO row has a tick for
  each hit, so you choose which ones it fires; every hit starts ticked. A
  hit's page has **Assign to Control…**.
- **Board lights tell you what works:** on every drawn board, a key that would
  do something is dim, a key whose job is on is bright, and a key with nothing
  to do is dark. The lights follow Design and Operate, pages, Shift and what
  is playing.
- **Timeline markers:** double-click a marker to rename it, drag it to the
  Snap division (Shift frees it), or choose **Follow cue ▸** so it moves with
  a clip. ⌥← and ⌥→ jump to the previous and next marker, and **Go to Marker**
  is in its right-click menu. **Stop Here** makes a marker a break: playback
  stops on it and Play carries on from there.
- **Timeline clicks and loops:** drag along the strip at the top of the ruler
  to set the loop, and right-click the ruler or the marker lane for **Add
  Marker Here…**. In Design, click the ruler or a track to seek while the show
  plays. Dropping something a timeline can't hold says why.
- **The timeline's click sounds from a board's CLICK key too,** and **Settings
  ▸ Timeline Click** turns the sound on or off and sets its volume.
- **The DMX map groups channels by fixture:** each fixture's channels are
  outlined and named, two fixtures on one address are red, and pointing at a
  channel lights the whole fixture.
- **See where a fixture group is used:** the Fixtures tab has a **Used**
  column. Point at the count for the list, or double-click it for all of it.
- **Not on Stage:** take a performer or any other target off the stage for a
  blocking, from its right-click menu in the Lighting Studio. The plot shows
  the stage as the chosen cue's blocking has it, and Show Review warns when a
  look aims at someone who is off stage. A cue's right-click menu has
  **Blocking ▸**.
- **The X-Touch runs cues or the Timeline:** **MIDI** picks Cues and
  **INPUTS** the Timeline (hold Shift in Operate). In the Timeline its
  transport keys, jog wheel and time display work as they do with a DAW.

### Changed

- **Effects and matrices take less processor time:** about a quarter less
  for pan/tilt effects on a big rig, and a tenth or more for other effects
  and matrices, which leaves more headroom on an older laptop.
- **Fixture Definitions… moved from File to Fixtures ▸ Fixture
  Definitions…,** and the window is named the same. File ▸ Control
  Surfaces… replaces Desk Set-Up and the Connections tab for boards.
- **Songs are the default:** a new production numbers Show.Part.Iteration,
  + Section is always on, and the first cue is 0.0.1.
- **Before the House Opens comes before Operate,** phone GO can be set while
  the show runs, and a click on a Run-tab row only picks the cue (Load sets
  what the next GO plays).
- **Level… and Colour… open at the layer's value,** preview live, and
  Cancel puts it back.
- **This computer's desk:** STOP, the Grand Master, GO and Back belong to
  this computer, and a replug never presses the desk. Every board's stop is
  its own printed key or Shift combination, never a single bare key.
- **Colour effects run on CMY and colour-wheel movers,** and effects cost
  the host less on a big rig.
- **The update channel is called Beta.** House relays switch rather than
  dim, and the venue is asked about only when it isn't clear.
- **Show safety in Operate:** a double-click on a cue in the Run tab only puts
  it on **STANDBY**; GO plays it. **Stop** takes two presses, and the first
  reads **Press Again** for 3 seconds. Going to Design while cues run asks
  first, with **Keep Running** as the default. **Fade and Stop** is on **Stop
  All**'s arrow.
- **The top bar keeps the important keys in reach:** Stop All, Blackout and
  Blind are icons, Design and Operate share one button that shows the mode you
  are in, and on a narrow window the timeline's Play / Stop and clock never
  fold away.
- **The timeline's choices are menu buttons** that show what is set, such as
  **Snap: Beat**, so more fits on a laptop.
- **Timeline names stay readable:** a cue list names its cues as well as
  numbering them, and the names of close markers never overlap. Point at a
  marker for its name and times.
- **The Rig Overview's footer is short menu buttons:** **View**, **Room**,
  **Haze**, **Owner** and **Drawing**, with your saved views under View.
- **Connections ▸ By universe is quicker to edit:** type a node's IP straight
  into its row, pick the protocol by its letter in the new **P** column, and
  edit each output of a universe on its own row. The Output column is shorter
  ("ArtNet 192.168.1.62 U1", "sACN multicast U7") with the full sentence on
  hover, and the universe's name stays put when you scroll right.
- **A mixer board's faders are group masters only when you choose them:** the
  iCON P1-M and X-Touch no longer fill their faders with the first eight
  groups. An older show keeps the groups it had.
- **The X-Touch shows what it is doing:** holding **MUTE** takes its fader,
  and the one in the Run tab, to full until you let go. Fader 1 is the
  leftmost master in the Run tab, and FF with no marker ahead goes to the end
  of the show.
- **An older show that used the X-Touch's EXT port as a board is put right
  when it opens.** EXT is the X-Touch's MIDI DIN port; its jobs move to the
  X-Touch itself.
- **An effect from an older show with no fade setting opens With the Cue's
  Fades** instead of At Once. An effect you set to **At Once** stays that way.
- **Less work for the computer in Design:** with no output connected and no
  live rig view on screen, script effects such as pixel chases update 5 times
  a second instead of 50. Operate always runs them at full rate.
- **The contributor and Linux pages name qlcconsole** and point to its own
  site and issue tracker, with credit to QLC+ and its contributors.

### Fixed

- **Art-Net:** output no longer risks a crash while nodes are off or
  unplugged; the DMX threads and the app now take turns on the shared
  network socket (from QLC+ upstream).
- **Shows and cues:** a GO into a cue moved in black no longer flashes the
  old look, cue lists follow the cue on stage, a Once effect is not
  restarted at every GO in a show just opened, a Show-only head holds
  still on every stop, and move in black never takes a lit fixture for a
  dark one.
- **Crashes:** opening a show over one that plays, an RGB script's
  properties, a rig view with many fixture types, unpatching an input while
  the show runs and closing the Show Tree with an effect designer open.
- **Boards:** boards were announced as plugged in when nothing was, a
  Blackout key no longer blacks out a running show on one press, lamps
  follow input, and the FaderPort 2, iCON P1-M, PMJ Black 1, APC64, APC mini
  mk2 and APC40 mkII were each corrected against the real board.
- **Shows timeline:** a song's count-in is no longer counted as its first
  bars, the count-in lands on the next beat, the transport stays on one row
  on a laptop, and a speed master starts with the song.
- **Rig Overview:** lights no longer blink while their DMX is steady, and
  its footer fits a laptop window.
- **Layout:** the Effect Designer's boxes are no longer cut on Windows,
  Fixture Properties and dialogs fit a laptop's screen, and links are
  readable on the dark themes. On a Mac, Show Settings… and Control
  Surfaces… stay in their menu.
- **Phones:** a spotter's phone no longer loses its hold while the console
  is busy, and a failed Save As lets no phone go.
- **Patch ▸ Apply:** a second output patch at the IP no longer hides a cut.
- **A held GO key is one GO.** Holding Space or the keys for GO, Back, Sub GO,
  Sub Back or Rehearse no longer runs on through the next cue.
- **ALL OFF from OSC or MSC** no longer clashes with Sub GO's held hits.
- **Rename… in the Show Tree** is safe when the tree changes while its menu is
  open.
- **Run tab messages no longer move GO or the cue list under your click.**
  They have a row of their own that is always there; when they don't all fit,
  the rest are under **+N More**.
- **Text is readable on every theme,** in macOS Light and Dark: the footer's
  chips, links, disabled and placeholder text, every other row of a list, and
  tooltips, which also stay up while you point. Disabled menu items are grey
  again.
- **A later cue that removes an effect fades it** like any other change, with
  no jump.
- **A wave effect set to play Once with a Spread** now plays every head from
  its lowest level and back.
- **Follow spot:** a new show's follow spot starts on its own subject, not
  where the last show left it, and a framed spot ends correctly aimed after
  its size changes.
- **Test in Fixture Properties moves only the head you are testing.** Every
  other fixture goes dark and stays where it was.
- **Playing a cue no longer marks the show as changed.**
- **Operate keeps you on the Timeline** when you switch to it from there.
- **In Operate, a click on the timeline no longer jumps a running show.** Hold
  ⌥ and click to jump.
- **Edits refused in Operate say why:** the footer and the Shows tab say the
  show is locked and how to switch to Design.
- **Shows tab keys do what they say:** ⌘D duplicates the selected clip or
  track, ⌘A selects every clip, ⌫ deletes the selected clips after one
  question, and ⌘E and ⌘N add a sequence and a track without opening a menu.
- **The Timeline's viewer keeps up:** it no longer sticks on one picture while
  the show plays, or jumps back to a clip's first picture at its end.
- **Timeline editing:** New Show goes onto the timeline at once, a marker's
  name box shows when you double-click it, markers that follow a cue move with
  it in one undo step, and an empty Timeline names the right menu.
- **A song's count-in** is no longer taken for its first bars, and the
  timeline's own count-in starts from the next beat with the music playing
  under it.
- **The timeline's transport stays on one row** on a laptop screen, with its
  words beside their icons.
- **The X-Touch is one board:** on a Mac it gets its profile, its EXT port is
  no longer listed as a second board, and after a replug its lights, faders
  and displays come back by themselves.
- **The X-Touch's keys do what they say:** **MUTE** flashes its group at full
  whatever the master's level, **F1** says why when Sub GO has nothing to do,
  a lone **STOP** only stops, and in Operate STOP pauses the Timeline, PLAY
  resumes it, and **SHIFT + PLAY** starts a stopped one.
- **The iCON P1-M's** Timeline switch and Shift are on keys it really has:
  **FLIP** and **LATCH**.
- **Every board press that does something says so in the footer,** and a hit
  with no name reads "Hit 4" instead of a blank.
- **Control Surfaces ▸ Boards** is one tree that lists each board once, with
  its set-up beside it. A board the app doesn't know is listed too, so you can
  pick its profile, and two universes sharing one port are shown as one row
  with a way to unpatch either.
- **The Controller Test draws a PlayStation pad as one,** and lists any button
  it has no place for.
- **A board no longer says "Logic Pro is running"** when Logic is closed.
- **Connections names where an output goes,** not this computer's own address,
  and says **Not connected** or **Not available** when a node can't be
  reached. A universe sent two ways shows the right address on each.
- **Duplicate outputs can be edited and removed,** two universes can swap
  addresses on one node, and two sACN outputs on one interface are no longer
  taken for copies. Removing an output says so, and Undo puts it back.
- **A new node takes the first free universe** when you leave its universe
  empty, and picking a protocol applies to the output you picked it on.
- **Create Fixture Group from Selection…** is the same window everywhere and
  takes fixtures and groups together.
- **Show Review no longer closes the app** on a show with dozens of universes.
- **The Rig Overview** no longer lags when you pan with lit steps in front of
  a cyc, no longer blinks lights whose Strobe is at 0, and draws the Upstage
  line.
- **Big shows run lighter:** picking a cue is quicker, the plot rests while it
  is hidden, one effect over thousands of pixels costs less, and the power
  estimate no longer uses more memory over time.
- **Fixture names on the plot** break only between words, and Free Spin's
  Speed reads as a percentage.
- **The Load chip's list** stays narrow and on screen, and a click on a chip's
  icon works like a click on the chip.
- **The Effect Designer** no longer makes the window taller when it opens.
- **Settings ▸ Performance** no longer holds up the window or crashes when it
  goes away.
- **Help and course pictures:** the numbers sit beside the things they point
  at, not over the words.

### Docs

- **Help and the app agree again:** songs are sections of one cue list, New
  ▸ + Hit for This Cue, and the Student path. New guides: Coming from Eos,
  a Glossary, How do I…, and Connections has its own. Each board's drawing
  is in its help section.
- **The course:** every picture opens full size; a student path uses the
  web editor on Chromebooks.

### Developer notes

- Each test program gets its own HOME and Qt standard paths, tests no longer
  swell the macOS WindowServer, and several tests that failed only on a busy
  Windows machine are steady.
- The gate pool reaches Linux, a Raspberry Pi and an on-demand cloud host with
  `--remote`, keeps the Macs it uses awake, and gives a free machine to the
  longest-waiting run that can use it.
- The check for names that break the Windows build now reads the gate pool's
  copies too.
- The Stream Deck (Companion) module's packages are past 25 security
  advisories. The module is not shipped with the app.
- `make attach` takes the Raspberry Pi .deb, and `make release` says why it
  stops when the performance check has not been run.

## [0.5.2] - 2026-11-22

0.5.2 is an effects and Show Tree release. If you only read one line: fire
looks like fire, lightning is a new effect, and a show can put away the
parts of the app it doesn't use.

- **Lightning Spread**, a new effect: One Burst blasts out from the look's
  Aim target in a fraction of a second, Static Generator keeps the centre
  glowing and crawls arcs out from it. A strike burns white-hot at its core
  with a cold blue edge, then fades out in the look's colour.
- **Fire Spread, Firelight and Candle Flicker look like flames.** Every
  head and every pixel flickers on its own; before, the rig showed bands
  and diagonal stripes running across the bars.
- **Turn features off per show:** View ▸ Workspace ▸ Tabs & Features… puts
  away Venues, the power estimate, the Grand Master, speed masters, engine
  load, Show Review, control surfaces or focus calls for one show. The
  emergency stop is never hidden.
- **Show Tree:** fold a Production or Show to its songs in one click, Notes
  on the Show and Section pages, several layers released or untracked in one
  undo step, and every cue and list tick box says what it does on hover.
- **Fire Spread's two colours are findable**, and each effect's settings sit
  on a faint tint so you can see where one effect ends and the next begins.
- **Updates are found sooner:** a check at every launch and every 4 hours.
- Fixture library: 0 definitions from QLC+ upstream this release (1,792
  checked, base a9735b224). Translation catalogues refreshed.

### Known issues

- Why-on names a Run tab hit only as "a Virtual Console widget".
- There is no Undo for the groups and palettes Fill Roles makes.
- The 3D view does not draw the Upstage line.
- On Windows, Pad Run, the pad's focus, walk and follow spot, MSC in and
  MIDI timecode in are off for now; the emergency stop works on every pad.


### Added

- **Turn features off per show** (board Q293): **View ▸ Workspace ▸ Tabs & Features…** puts away Venues, the power estimate, the Grand Master, speed masters, engine load, Show Review, control surfaces or focus calls for one show (saved with it; everything on for older shows; the emergency stop is never hidden), the follow spot's views appear once the show has one, and a right-click on the footer shows or hides its chips (the same setting as Settings ▸ Appearance). See [Features](docs/features/getting-started.md#features).
- **Lightning Spread**: lightning from the look's Aim target. **One
  Burst** blasts out in every direction in a fraction of a second, each
  light flashing to full and flickering out with a re-strike or two;
  **Static Generator** keeps the centre glowing and sends arcs crawling
  out from it at uneven gaps, never past its Reach. Colour from the
  effect's own Colour, else the look's, else a cold white; dimmers flicker
  in level, moving heads never move.

### Changed

- Show Review: with several rows selected, **Fix Selected (N)** fixes every
  one that can be fixed in place in one go (pan turns, suggested cuts, the
  footer's own fixes) and says how many need a visit. MOV-14's fix, when no
  pan turn clears the stage, turns the head's Facing toward it too (one
  undo step) instead of opening Fixture Properties -- except on a head that
  is live, whose Facing is left alone (it is how the head hangs, so its beam
  would land elsewhere until someone turned it on its pipe); the fix says
  which heads it left and still warns that a live beam moves.
- Lightning Spread strikes white-hot: a strike burns white at its core and
  a cold blue at its edge, then fades out in the look's colour (**Strike**:
  White-Hot, the default; Look's Colour keeps the old look). Colour wheels
  keep the look's slot.
- Amber Pulse's Variation wanders each head on its own instead of in bands
  along the rig.
- Lightning Spread's burst costs about half what it did per tick (a strike
  that has died away is skipped; the same frames).
- **Updates are found sooner.** qlcconsole checks for a new version at every
  launch (not at most once a day) and every 4 hours while it runs. The
  conditional request, rate-limit back-off and skipped-version rule are
  unchanged.
- **Show Tree: fold a level in one click.** A Production or Show row wears two
  small buttons at its right edge (on hover and on the selected row): fold to
  songs (the songs and sections stay, their cues close) and open all. The
  selected row stays in view.
- **Notes on a Show and on a song section.** The Show page and the Section
  page have a **Notes** field, plain text like a cue's Note: your thoughts on
  how to arrange its looks. It is the first entry in the Notes pane, saved
  with the show (older shows open as before) and in the Markdown export.
- **A song keeps its name, start and note when its number is edited.** Change
  the first-level number of a song's cues and its section follows to the new
  number, in the same undo step. If another song already has that number,
  both sections are kept and the footer says so.
- **Notes on reusables and group sets, and a mark in the Library.** Pick a
  palette, a reusable layer, a reusable cue or a group set in the Library and
  the Notes pane takes notes on it, saved with the show (older shows open as
  before). Library rows with notes carry the same **✎** mark as the tree's,
  with the newest note on hover.
- **Several layers, one change.** Select layers in the tree, grey rows from
  different cues included, and right-click: **Release After This Cue** and
  **Untrack From This Cue** act on all of them in one undo step. A mix says
  how many are released already, and Untrack turns itself off, with the
  reason, when a selected layer is set in its own cue.
- **Show Tree: every cue and list tick box says what it does on hover**, in a
  sentence or two, on the label as well as the box; the base cue's had none.
- **Fire Spread's two colours are findable, and an effect's settings sit
  on a faint tint.** With Colours: Front and Behind, a Front and a Behind
  swatch sit under the setting; click one to pick the colour, which is the
  first or second Colour look under the effect (one undo step). Each effect's
  block of settings has a slightly tinted background, alternating from one
  effect to the next, so you see where one ends and the next begins. An
  effect that takes colours now says which it plays: the Colour looks under
  it, the look's own, or its own. In the Show Tree's effect page the same
  swatches set the layer's two own colours. The settings' headings take the
  theme's text colour (they were near-black on a dark theme).

### Fixed

- **Fire Spread, Firelight and Candle Flicker look like flames.** Every head and every pixel of a bar now flickers on its own; before, each head's flicker was the last one's a step on, and the rig showed bands and diagonal stripes running across the bars instead of fire.

### Docs

- **Security and conduct on GitHub.** SECURITY.md says how to report a
  vulnerability privately (the repository's private report form, now on)
  and what counts, the emergency stop included; CODE_OF_CONDUCT.md is the
  Contributor Covenant 2.1.

## [0.5.1] - 2026-11-20

0.5.1 is a stability and room-setup release. If you only read one line: a
big show now opens on Windows, and the control surfaces have an emergency
stop.

- **A big show opens on Windows.** A 95-universe, 2,800-fixture show took
  230 s to open in a desktop session and now takes 18 s; it is faster on
  every machine.
- **Control surfaces are safer.** An emergency stop you learn once from a
  pad, presses that follow Design/Operate and the hit's place, an unplugged
  controller lets go of what it held, and the PMJ overlay hears only the PMJ.
- **New Venue from a Show,** and the room lined up under the tour show.
- **House roles and six standard cues** (House to half, House out, House
  full, Stage up, Stage out, Work lights), filled by Fill Roles, which no
  longer draws doubled Use/Flash cells.
- **Run tab hit row:** a button under GO for each hit armed right now.
- **Venue fixes:** a room output kept offline comes back on Undo, and a VPN
  no longer stands in for the room's network.
- Fixture library: 0 definitions from QLC+ upstream this release (1,792
  checked, base 29929e877). Translation catalogues refreshed.

### Known issues

- Why-on names a Run tab hit only as "a Virtual Console widget".
- There is no Undo for the groups and palettes Fill Roles makes.
- The 3D view does not draw the Upstage line.


### Added

- **A strip of hit buttons on the Run tab.** Under GO, a button for each
  hit armed right now: the live cue's first, then the list's, the
  production's, and the hits for everywhere last. Each fires the hit as
  a Virtual Console button does (Toggle, or Flash when a VC button holds
  it that way; its fades; Teaching narrates it), in Operate only; a hit
  that is on shows it and turns off from the strip. It wraps and scrolls
  at small sizes and never takes the keyboard from GO.
- **New Venue from a Show.** New Venue… ▸ From a Show… makes a venue from
  the room's own show file (one made from its desk's export): its
  fixtures come in as House, at their plot places, on the one universe the
  show keeps for the room (each at its own address), its groups matched to
  the show's by name with each match confirmed, and the room's output
  chosen there or on the venue page (a USB DMX interface or an Art-Net
  node). The clash check flags an output left over from the file. The
  show file is not changed. See House rig and tour package (F1).
- **Lining up the room.** A venue made from a room's show file is lined up
  under the tour: the room's centre line on the show's and its cyc on the
  show's new **Upstage line** stage piece (Auto: the show's own cyc). The
  tour rig, its trusses and targets never move; the room's house rig does.
  The venue page's **Room** box says how far, with **Line Up the Room** for
  a venue made before and the drape's distance in front of the room's cyc
  as measured on site. The show file is not changed.
- **Roles: house lights and stage light in any room.** Venue page ▸
  **Roles** ▸ **Fill Roles…** suggests which of the room's lights are its
  House Lights, Aisle, Stage Wash Front, Stage Wash Top, Side, Back, Cyc
  and Work (by name, model and where they hang), with
  **Flash** to check each row and one click to fill them. The first time
  it makes the role groups and six standard cues (House to half, House out,
  House full, Stage up, Stage out, Work lights) with an override
  Global hit each, which play on whichever lights fill the roles in the
  room applied (white light, so RGB-only lights come up too). A role the
  room lacks says **none in** the venue.

### Fixed

- **A room output kept offline comes back on Undo, and a VPN no longer
  stands in for the room's network.** Undoing a patch change now restores an
  Art-Net node kept offline while its network was missing (it was not in the
  step). And a node on 10.x is no longer counted as reached because a VPN
  carries 10.x: only a real local interface counts (not a utun, ppp, ipsec,
  tun or tap tunnel), and until one does the output waits, offline.

- **Undoing a patch change keeps a leg whose interface is away, and two legs
  of one universe on two interfaces each keep their node.** Undo used to
  delete a waiting (pending) output leg and shift its neighbour's target onto
  the wrong one; and the second leg's node was lost on save and undo because
  the plugin keeps one target per universe. Each leg now reads and saves its
  own; old shows load and save the same.
- **View ▸ Workspace ▸ Tabs…: every box works, or there is none.** A click
  anywhere on a tab's row shows or hides it (on macOS only the small box
  did). Connections and Run, which are always there, no longer show a tick
  that can't be unticked; they sit first and last and can't be dragged.
- **A zoomed Rig Overview no longer zooms back out** when you open Fixture
  Properties (picking the fixture reloaded the view and re-framed it; the
  Overview now keeps its zoom, pan and angle through a selection change).
- **A big show opens again on Windows, and faster everywhere.** Opening a
  show rebuilt Build's Groups & fixtures and the plot's Inventory once for
  every fixture and group it read, and re-sorted the Fixture Manager's whole
  list once per fixture: a 95-universe, 2,800-fixture show never finished
  opening on Windows and took over a minute on a fast Mac. Each list is now
  built once, after the show is read.

- **Release tooling (dev-facing).** Notarization resubmits a DMG Apple leaves "In Progress" for 20 minutes (`NZ_RESUBMIT_AFTER`) and takes whichever submission is Accepted first; the Homebrew-Qt bundler (`UNIVERSAL=0`) now copies every framework a bundled plugin links to (QtSvg for the svg plugins) and fails on any reference outside the app. Both have self-tests (`notarize-lib.sh --self-test`, `bundlefix-selftest.sh`).
- **A MIDI or OSC press follows the mode and the hit's place.** A hit bound
  to a pad fired anywhere, in Design or Operate, with no regard to its place.
  Now a hit fires from a surface only in Operate where its place is live (in
  Design only when armed, as a computer key); a cue list or cue only in
  Operate, or in Design when armed; a scene or effect as before. A press held
  back says why in the footer and the Control Map's last-fired line, and
  letting go of a refused press stops nothing. What runs can still be let go.
- **Computer keys follow the same place rule.** A key bound to a hit fires in
  Operate only where the hit's place is live, and a cue list or cue as a pad
  does (in Design only what is armed). A scene or effect on a key stays
  Operate-only. A key held back says why on the footer.
- **The emergency stop is never lost for more than one press.** Nothing marks
  it dead for the session: a value above 0 after a 0, or the first value
  after a load or replug, fires; any other value fires once a second has
  passed since its last ALL OFF (so a lost release costs at most a second). A
  fader or encoder bound as the stop, even one its input profile calls a
  fader or knob, fires about once a second while it moves, not on every step,
  and is flagged loudly (red button and row, one footer line) until learned
  again on a button; the second's wait starts only when ALL OFF ran, and a
  stop in a file with no ID loads as the stop. The Control Map's Last line
  says *Emergency stop: <problem>* once, on the stop's own line only. A release that was lost at learn time no longer
  swallows the first press, a stop bound to a computer key says it does
  nothing, a scene held by a button still lets go when its binding is removed,
  and a refused press or key says why once per hold, not on every message.
- **The emergency stop can't be eaten or go dead in silence.** It works while
  a learn is listening (an Encoder learn left waiting, an open Learn Trigger
  dialog), a second press right after a GO is not dropped, a replug cannot
  swallow it, and a stop on a control that turns out to be a fader or knob
  fires and says so on the footer and in red on the Control Map. A release lets go of
  what its press did, whatever was changed while it was held. A second PMJ
  Black 1 universe is named on the footer.
- **A controller that is unplugged lets go of what it held.** A Momentary
  button held when the desk went away stayed on, and its next press after
  the replug was swallowed.
- **The PMJ overlay hears only the PMJ.** It took MIDI channel 9 notes and
  CCs (the Grand Master, faders, buttons) from any controller and moved its
  lights to that universe. It now listens only on the universe patched with
  the PMJ Black 1 profile and never moves to another. Its faders, Reset
  buttons and encoders no longer edit in Operate: they say *Encoders are off
  in Operate -- switch to Design to edit.* on the footer, as the Encoder
  bank does.

### Added

- **An emergency stop on a control surface.** **Connections ▸ Devices ▸ Show
  control & sync ▸ Control Map ▸ Emergency Stop…** learns one button (press,
  release, press again to confirm; a fader, knob, encoder or computer key is
  refused) that is ALL OFF through the one path: in Design or Operate, every
  press, never toggled or held by the double-GO guard. In Companion the new
  **ALL OFF (hold 1 s)** preset sends `alloff` after a one-second hold and
  works with remote GO off.
- **Help: Control surfaces.** One page for what hears a control, the rules
  a desk follows, the emergency stop, the PMJ, the APC40, the X-Touch Mini
  and Companion, with a numbered hardware checklist.

### Changed

- **Fixture Properties stays open beside the rig.** The plot and the Rig
  Overview remain usable for looking (zoom, scroll, swing, pan, hover); a
  click on another fixture switches the editor to it, keeping the edits so
  far as their own undo step. Everything else that changes the rig waits
  until the editor closes, so Cancel stays exact.

### Docs

- **The student course catches up with 0.4.6 to 0.5.1.** Lesson 3.1 teaches
  Connections' DMX map and its Test mode; 3.4 the pan turn, Fixture
  Properties staying open beside the rig and loose fixtures; 3.5 the
  emergency stop from every pad; 2.5 Fire Spread; 2.3 loose fixtures in New
  Layer from Selection; 1.1 New here beyond the Show Tree; 1.2 the rest of
  the edit keys and copying several cues; the class Using the app page
  Choosing your tabs. Right-click steps that named items 0.4.13 moved now
  give the path: Layer Tools ▸ Add Child Layer (2.3), New ▸ + Hit for This
  Cue (2.6), Fixture Setup ▸ Definition & Mode… and Plot Symbol (3.2, 3.3),
  Mounting & Masking ▸ Mount on (3.4). The glossary has four new terms.

## [0.5.0] - 2026-11-18

The first public release since 0.4.3. It carries everything built in
0.4.4 to 0.4.13, which were tested on our own rigs and never published on
their own; their detailed notes follow below this section.

### Run the show from a game controller

- **Pad Run is rebuilt on its rules.** Arming takes both bumpers; LT is the
  safety for GO, Back and sub-cues; RT fires the armed hit, and the pad says
  which hit before you pull. Each pad has jobs (Run cues, Follow spot,
  Focus), chosen on the computer, and the footer and every pad show one
  status. A pad that is unplugged or replaced disarms and says so; a pad
  macOS lists twice acts once per press.
- **LB + RB + LT + RT is the emergency stop, from every pad, in every
  state and any role** (Run or Tools, armed or not). It, the phone or Deck page's stop and an OSC or MSC ALL OFF now
  mean *Everything is off*: every cue stopped and every fixture at rest,
  foggers and WLED effects included. The show is then held until a GO. The
  phone's stop needs only the PIN; it says *STOP NOT SENT* and why when it
  was not sent. A focus interrupted by the stop keeps its unsaved changes
  to pick up.
- **Follow spot and venue focus from the pad.** The follow spot steers on
  beside another pad's tool and no longer swings round a whole turn when
  walked across the stage; venue focus starts with LT + Menu, and the pad
  can walk the show cue by cue.
- **Hits:** a finished one-shot lets go, each cue starts at hit 1, and a hit
  already playing when a cue fires plays to its end.
- **Controllers are recorded once and checked on every change**: a guided
  walk checks a pad's mapping, and Connections shows each control answer.

### The Show Tree and playback

- Two GOs a moment apart play one cue; after a crash the Run tab offers the
  cue the show was on; Back on the first cue keeps it; deleting the cue on
  stage holds its light until GO.
- The Workbench opens Blind in Operate (Play Live is one click), every
  colour and level change is one undo step, and Renumber Song… names the
  cues.
- Cues from the script and the command line (`hit "Slam" for cue 2.3`).

### The rig and the stage

- **A staff over a riser is no longer hidden, and shows its colours**: a
  staff or lantern placed with no height rests on the deck, step or riser
  under it (an explicit height still wins; saving doesn't freeze it), and a
  WLED staff is drawn in the Color 1, 2 and 3 it is sent, in bands, not the
  brightest of all of them (red and purple read yellow).
- **The Rig Overview in a Blackout shows only the light the rig puts out**:
  no colour, no clash red and no selection edge until Dim, House or Work
  light.
- Props someone holds, hand-held IR candles lit by the show, boxes with
  LEDs on the front, a gobo on the backdrop as on the floor, and a facing
  arrow you drag to point a fixture.
- Every fixture not on the plot is listed and can be dragged on.
- **Output rule *Show only*:** a laser, fogger, flame relay or DMX curtain
  fires only from what is started in Operate.

### Connections and patching

- **Connections' DMX map** shows what each block is, with a legend and
  hover, and a **Test mode** to bring up channels by hand.
- **Patch List** per universe, with Print…; a multi-universe address reads
  **U3.001** everywhere, and the CSV export has a *DMX address* column.
- Patching a universe to a WLED sets the WLED up; By universe edits in
  place; a device that hangs no longer stops the other universes' DMX.

### Effects

- **Fire Spread**: the stage catches from one point, in two colours (front
  and backfill), over what is already lit, with an Intensity and a hold at
  the end.
- **Spell Spread**: a colour reaches the lights one by one.

### The workspace

- **Choose your tabs** per show (View ▸ Workspace ▸ Tabs…); the Simple Desk
  opens on demand (Window ▸ Simple Desk).
- Right-click menus are shorter and in the order you work: at most 14
  items, Delete last.
- Open the last show at start; Operate keeps the screen awake.
- 0 fixture definitions from QLC+ upstream this release (the library was
  already current).

### Known issues

- **MIDI and OSC control surfaces don't follow the game-controller safety
  rules yet.** A key bound in the Control Map fires whenever it is pressed
  (no arm, Design or Operate), a surface has no emergency stop of its own,
  and the PMJ overlay listens to MIDI channel 9 from any device. Use the
  computer, a pad or the phone page to run a show; the safety floor for
  surfaces comes first in 0.5.x (docs/design/CONTROL_SURFACES_AUDIT_2026-11-17.md).
- **A no-height staff's effect positions still use Z = 0.** Its body and
  wand line rest on the riser under it, but an effect that spreads over
  fixture positions (the spread and aim maths) reads the stored height.
  Give such a staff an explicit height until this is fixed.
- **Windows: a game controller runs no show tools for now.** Pad Run, the
  pad's venue focus, walk, Quiet Refine and follow spot are off there (the
  screen's own tools are not), as are MSC in and MIDI timecode in. The
  emergency stop (LB + RB + LT + RT) works on every pad in every state.
  Controls you bind yourself in the Control Map or the Virtual Console still
  work from a pad. A proper fix is planned for 0.5.x.
- **The Windows installer is not code-signed**, so SmartScreen warns on
  first run (More info ▸ Run anyway).
- **Windows: a very large show can take many minutes to open.** In the
  overnight soak a stress show of 95 universes and 2,800 fixtures did
  not finish loading on a 4-thread laptop, while the real 1.4 MB show opened
  and ran clean. macOS, Linux and the Raspberry Pi open the same show in
  one to two minutes. A fix is planned for 0.5.1.
- **The Steam Deck as a web and focus remote is not yet tried on real
  hardware** (a checklist is in
  [gamepad-remote.md](docs/features/gamepad-remote.md#hardware-checklist)).
- **The CSV patch export has a new *DMX address* column**, so the columns
  after it move one place: a spreadsheet macro reading them by position
  needs updating.
- **Tabs can't yet be locked by skill level**, and the Everything view
  still opens the Simple Desk by default.
- **RGB colour effects** (Rainbow, Color Spread and the like) don't run on
  colour-wheel or CMY movers, so the effect picker doesn't offer them for
  such groups.
- **A follow spot on a head in an 8-bit mode moves in its DMX steps.** Use
  the head's 16-bit mode for a follow spot.
- **A free-flying follow spot (no Aim look) is not turned by the
  operator's facing**; aimed spots are.
- **Fire Spread on a very large pixel rig can make the screen choppy.**
  On a rig of about 7,700 heads (mostly pixel bars), the effect's tick
  takes about 10 ms of the screen's thread while the fire spreads, so a
  4-core Mac may redraw unevenly. Moving effect ticks off the screen's
  thread is planned for 0.5.x.
- **Hold at the end of a WLED effect can't freeze over Art-Net or E1.31**;
  it does over Network (WLED).
- **On macOS, Activity Monitor's Real Memory can climb during a long
  on-screen session** (about 50 MB an hour): memory the app has freed that
  macOS still counts. The app's own memory stays flat.

## [0.4.13] - not released (ships as part of 0.5.0)

### Changed and fixed

- **The plot's side list names every fixture.** Only fixtures with a place on the plot had a row, so a staged or never-placed fixture (the WLED staff) was in no list; a "Not on the plot" section lists them all by name, searchable and draggable onto the plot.
- **A patched fixture that is not on the plot can be dragged on from the Inventory.** The Rig Inventory listed only unpatched fixtures, so a patched WLED staff never placed had nowhere to be dragged from; it lists every fixture that is not on the plot.
- **Pad Run, MSC in and MIDI timecode in are refused on Windows for now (board Q257).** An evaluation found them unsafe there (the HID plugin's hotplug and the MIDI SysEx input behave differently). On Windows the pad's arm chord says *Running the show from a controller is macOS/Linux for now.* on the footer's Pad chip and arms nothing; MIDI Show Control in cannot be turned on and MIDI timecode in cannot be chosen, and the Show control page says why. The emergency stop (LB + RB + LT + RT on the pad, ALL OFF and STOP over MSC) still works. The fix is a 0.5.x item with a Windows bench check.
- **Right-click menus are shorter and flow by action.** The Fixture Manager's fixture and group menus put the definition, plot symbol, power and channel items in **Fixture Setup ▸** and Expand/Collapse in **View ▸**; the Functions tab has one **New ▸**; Delete is last in the sequence-item and bundle menus. **Test Fixture…** on a group row used to look enabled and do nothing: it is now greyed with its reason, and on a fixture it always opens its editor. New rules UX-79 (the order of a menu) and UX-80 (at most 14 items, no one-item submenus) in docs/dev/UX_RULES.md and docs/design/CONTEXT_MENUS.md, enforced by the contextmenus test.
- **Fire Spread: an unreached head is read for nothing.** A head the fire has not reached says nothing (it is left to what is under it); reading its answer no longer looks up its channels. `firespreadperf_test` measures, over a real rig (the stage show; or a show read in place with `FIRE_PERF_SHOW`), the effect's tick, the effect runner's tick on the GUI thread, the values reaching the fixtures and a Rig Overview frame, while the front spreads and once everything burns.
- **Four fixes from the 0.4.12 evaluation.** An effect's fade in and out set in one use of a reusable layer is now every use's (another use's next edit no longer puts its old fades back); in a show saved before this, uses whose fades differ keep their own, as saved, and Show Review's new **CUE-18** names them, with a Fix that makes them one. A None effect keeps its fades when the show is saved and opened again. **Load next** and **Load previous** on the Run tab and the VC Cue Runner follow tonight's running order and pass over skipped cues and songs left out tonight (they loaded the cue by number order, a skipped one included, which GO then played). On Linux and the Raspberry Pi, a wireless controller's battery no longer reads as the computer *On battery* in Settings ▸ Performance or as Not ready in the pre-show check. On Linux a game controller that drops off no longer runs a processor core flat out: the app waits for it and reads it again when it comes back on the same port, and closing it never races its reader. It is read again only if it is the same pad (model, Bluetooth address and port): another pad that takes its place is never read as it.
- **One pad, one press, one action; each pad its own arm chord.** A pad that macOS lists twice (one address or USB port, two universes) sent each press on both: one LT + A was two GOs (a cue skipped, or *Second GO held* and a long buzz every time with the double-GO guard on), and one RT started two hits. Now each line keeps its own reading and the pad holds a control while either line does: a press acts once, and a late, low trigger sample on one line can no longer let go of a trigger the other line holds (which could have missed an emergency stop). And with two pads, a second pad squeezing and letting go of LB + RB while the runner held its own stopped the runner's chord, so the runner stayed armed: each pad now times its own chord. The emergency stop still fires from every pad, once a press; two pads of one model told apart by address or USB port are still two pads.
- **The follow spot steers on beside another pad's tool (board Q253).** With two pads, the pad that steers the follow spot no longer freezes while another pad works Venue focus, Focus mode, Focus this cue or look, or walks the show: its sticks, fine stick and D-pad keep the spot moving. Only when the tool is working on the follow spot's own lights (the focus call, the walk's layer, the cue or look being focused) does the spot hold: it stops at once, the follow spot chip in the footer says *Follow spot holds: Venue Focus is working on its lights* (or the tool it is), and when the tool ends or moves off those lights the spot steers again once the stick has been back to centre, so a stick held through the change never jumps it. Lights the tool aims at the follow spot's subject count as its lights too, and a free-flying spot stays put through the hold. One pad with both jobs gives its sticks to the tool, as before; one pad listed twice no longer trims the spot twice as fast; the walk now belongs to the pad that started it, through every cue step. A pad that is replaced behind its patch (it re-enumerates, or on Linux another pad takes its line because one before it was unplugged) is now treated as unplugged: disarmed, saying so, nothing it held counted, and the new pad arms and GOs with its own controls; another pad being unplugged or plugged back no longer disturbs the pads that stay: each keeps its own universe (two pads of one model are told apart by device), its arm, its held LT and a stop being squeezed. A spare of the same model already connected never takes over an unplugged pad's universe by itself; the notice now says the universe waits for its own pad, and, when a spare no universe uses is connected, how to use it instead (unplug it and plug it back in, or patch it). A cue's follow spot ending while a tool aims at its subject glides back only once the tool is done. Also: pressing one bumper again on a spent arm chord says *Let go of both bumpers, then hold LB and RB again.* instead of doing nothing silently.
- **Two "any game controller" slots keep their own pads.** With two universes each on an "any game controller" slot, unplugging a pad listed before both no longer swaps their pads (each disarmed on the other's universe): each follows its own pad, armed, its stop on its own universe. The notice for an unplugged pad now says the universe *waits for its own device* (it is not always a pad), and with two universes waiting for one model only the first, the one a replugged spare goes to, is told to unplug and plug the spare back in.
- **The Rig Overview has no colour in a Blackout but the light the rig puts out.** With the room at Blackout and nothing playing, a selection still drew every selected step strip and bar as a lit green body, and the flat views drew a bar's rim, a dark fixture's plot colour, the aim traces, the person targets, stage marks and guides in colour. Now colour is light: in a Blackout anything that is not a fixture's own output is drawn in a neutral grey of its own brightness -- in every view, Top, Front, Side, Back and 45° (Dim, House and Work light keep their colours). A selection in a Blackout is a light grey edge round the fixture, not a lit body. What keeps its colour is information: a real clash's red, an unsaved focus change's amber badge and a Show Review warning's amber outline. Selected fixtures' names no longer pile up on top of each other: a name where another is already written is left out, the nearest kept.
- **A Blackout in the Rig Overview has no clash red and no selection edge (board Q260).** With the room at Blackout, a clashing pair is drawn like any other unlit fixture and a selected fixture has no grey edge; both come back at Dim, House and Work light as before, and Show Review still lists the clashes. The unsaved-focus badge and a Show Review warning's amber outline are unchanged; a fixture being dragged keeps its edge.
- **Fire Spread no longer starts with the washes lit.** A wash with white (or amber, or UV) emitters and no dimmer, such as the XL-450 bars on the trusses and the wall washers on the step tops, was taken by every effect to have a dimmer, so Fire Spread left each of its pixels the fire had not reached to the look's colour: the washes were lit from the start instead of catching as the fire reached them. Such a wash now says it has no dimmer, and is dark until the fire reaches it, as the help says. The same change reaches every effect on washes with white, amber or UV emitters and no dimmer channel: they now fade in a straight line, as RGB-only washes always did, so mid-levels look brighter than in 0.4.12 (half the level is half the light, where it was a quarter); check the fades on those lights. On those washes and on RGB-only ones with no dimmer, Spotlight Chase with no look colour of its own now brightens and dims the colour the cue already gives each head (it never adds white or lights an emitter the cue has at 0; before it showed nothing there), and Color Chase's Peak dimmer scales the chase and the background.
- **The emergency stop is "Everything is off".** The pad's four together, the phone or Deck page's, and an OSC or MSC ALL OFF now put every fixture at rest after stopping everything, as **Stop all** does and through the same code: a fogger, hazer or WLED effect not marked Show only no longer keeps fogging or running (pan and tilt stay where they are). A Quick focus, Venue focus, Focus this cue or walk running at the time ends with it, so no focus light is left on; what it had not saved is put back (a focus's unsaved changes are kept as a draft: see below). On the phone or Deck page the stop needs only the show's PIN, when it has one, never **Allow GO from the phone Run page** (board Q256; every other page command still needs both, and the web server, the page and the console read the one rule); before the PIN is given the four together no longer turn the banner red with EMERGENCY STOP when nothing was sent: the page says **STOP NOT SENT** and *Stop not sent: enter the PIN*, and asks for it. It shows EMERGENCY STOP only once the console has answered that the stop was done (SENDING STOP until then; STOP NOT SENT or NOT CONFIRMED when the connection is gone, no answer comes or the console refuses it). An ALL OFF from anywhere (the laptop, the phone, OSC, MSC) now turns every pad red, as the pad's own stop does, said once; the red ends with the footer's **held: emergency stop** (a GO that drives the show, or Operate), not on a timecode cue, a Load, a Reset, another ALL OFF or the role switched off and on; arming while the show is held says **ARMED · held: LT + A brings the show back**, and no pad starts a venue focus until a GO brings the show back; a pad armed before a focus or a walk is never armed again by the stop ending them, and the stop lets go of a waiting focus cue (GO onto it again).
- **The emergency stop keeps a focus's unsaved changes (board Q258).** A stop during Quick focus or Venue focus still puts the focus light out at once and the lights back as saved, but what was not saved is now kept as a draft for this show (from memory: the stop never waits on it). The next focus on those lights shows **Pick Up Where You Stopped (3 Unsaved Changes)** and **Discard** on the laptop's panel, from whichever way it started (the laptop, LT + Menu or a Focus pad); pick up puts the changes back, still to save. The pad starts fresh and never makes the choice. A light saved or changed since is left alone; closing the show drops the draft. The walk (Focus this cue) still puts back what it had not kept.
- **Show Tree playback: four fixes from the 0.4.12 evaluation.** **Back** on the first cue a list plays (or the first one not skipped) no longer stops the list and fades its cue out: the cue stays, the list plays on, and the line says *cue 1 is the first: it stays* (nothing is logged as a cue change). A cue deleted, recorded or pasted **earlier** in a running list leaves the cue on stage where it is: the Run tab still names it, the next GO plays the cue after it (it named the next cue, and GO skipped one or stopped the list at its end, or put on the look of a cue added before it that never played), and a cue LOADed on standby stays the one loaded. Deleting the cue **on stage** holds its light until GO (the Run tab says *A deleted cue — held until GO*), and GO plays the cue now in its place (it skipped that one, and played it at once); the phone's Run page says the same, Back plays the cue before it, and Undo makes it the running cue again. A cue with **sub-cues** is now found as the running cue while it plays, so its cue-scoped hits arm, Record running records it, the pad's walk in Operate, Why is this on? and the calling script see it. A **main cue list** picked in a chaser editor is no longer taken back by undoing (or redoing) an unrelated tree edit.
- **A pad listed twice: the last double actions, and two walk messages.** On a pad that macOS lists twice, one D-pad press now steps the follow spot's speed or size once (it stepped twice); one trigger pull steps the walk one cue even when one listing sends the trigger as a button and the other as an axis; and if one listing drops while the pad works Focus or the walk (beside the runner too), the pad keeps the tool or the walk on the other, so its sticks no longer start steering the follow spot instead and a walk beside the runner no longer ends with its changes put back. A walk refused beside the runner no longer leaves another pad's walk, started at the same moment, under the refused pad's name (with that pad told *Another controller is in use*). And with the cue on stage deleted and its light held until GO, Menu now says *The cue on stage was deleted: its light is held until the next GO* instead of *Nothing running to walk*, and both messages now give the whole way to a walk in Operate: play a cue first (GO on the laptop, or arm, GO and disarm on the pad), then press Menu. Before, they said only "GO first", but a GO from the pad needs the arm, and an armed pad does not walk.
- **A gobo shows on the backdrop as it does on the floor.** In the Rig View a spot's gobo on a pale cyc in house light was lost: light is laid over the picture so that it adds less the lighter the surface already is, and the pattern stood out by under half what it did on the deck. A gobo's pool on a cyc, drape or wall is now drawn stronger by how light the cloth reads in the room, never putting more light there than the open beam would, so its pattern shows on the backdrop in House, Dim and Blackout. Plain pools and washes there look as before. See [Gobos and prisms](docs/features/lighting-studio.md).

- **Choose your tabs (board Q262).** **View ▸ Workspace ▸ Tabs…** picks and orders the bottom tabs for the qlcconsole and Everything views, saved with the show (a show without the choice gets its view's tabs; Classic QLC+ keeps QLC+'s). Connections and Run can't be hidden. The qlcconsole view's tabs are now Connections, Fixtures, Lighting Studio, Show Tree, Timeline, Virtual Console and Run: Simple Desk opens on demand from the Window menu as a tab you can close, and QLC+'s Shows reads **Timeline** (Classic keeps "Shows").

### Added

- **Test mode on Connections' DMX map.** A **Test** button: while it is on, click or drag a channel's block to set its value (double-click to type 0-255, right-click to let one go). Held values sit on top of what plays; turning Test off lets them all go at once, each channel back to the show's. The emergency stop and All Off turn it off and it stays off until turned on again; it is refused in Operate (with the reason) and Operate ends it; a Show-only fixture keeps its output rule. A banner and a footer chip say **Testing channels: N held**; leaving the tab or closing the show clears it; nothing is saved.

- **Connections' DMX map shows what each block is.** Blocks are coloured by the channel's kind and value, read from the fixture definition as the Simple Desk does: red, green, blue, amber, white and UV a dull shade at 0 rising to bright at 255, a dimmer a grey ramp, pan and tilt an arrow placed by the value (left-right, up-down), the other kinds a small consistent mark; unpatched channels stay plain, and a small legend explains them. Hover a channel for its fixture, mode and channel name; the names are no longer written inside the blocks.

- **Patch list: one universe, and Print.** Right-click a universe in Connections and choose **Patch List for U13…** to see only the fixtures patched there (the exports and labels follow; **All universes** clears it). The Patch List itself gets a **Print…** button that opens the system print dialog directly, as Print Labels does, beside Save PDF.

- **A multi-universe address reads "U3.001".** Labels, the patch list, its CSV, XLSX and PDF, the clash note in the Fixture Manager, the Patch dialog's "moves from" and Duplicate Structure's preview write universe 3, address 1 as grandMA does -- **U3.001**, the universe, a dot, the address padded to three digits -- from one shared formatter (it was "D3.1" on a label and a mix of other forms elsewhere). A saved label template with `D{address}` reads the same. The CSV gains a **DMX address** column.

- **Fire Spread in two colours: a front and a backfill.** Fire Spread's new **Colours** setting, **Front and Behind**, makes the look's first colour (the effect's own Colour, else the look's) the front: a head snaps to it, with the Flare, as the fire reaches it. A second front follows from the same point **Front Width** seconds behind (1.5; ragged by the Edge in its own seeded way) and crossfades each head into the second colour, the backfill, which flickers in level like the fire, or holds steady with **Flicker Behind** off. With one colour the fire burns behind the front; a dimmer, a relay and a head with no colour burn as before, a colour wheel takes its nearest slot for each colour. **Fire**, the default, plays exactly as before. One change for an existing look: a Colour look placed under a Fire Spread is now the effect's own colour (as under Spell Spread) and is no longer painted on the heads the fire leaves dark; a Dimmer look under it sets the fire's level on every head, in both settings.
- **Fire Spread burns over what's there, has an Intensity, and can hold as it ends (board Q259).** A light the fire hasn't reached now keeps what is under it (the layers below, or the look's own Colour and Dimmer above the effect) instead of being forced dark; where the fire is, it lays over that. Over black, as the show plays it, nothing changes: dark until the fire arrives. New **Intensity** (0 to 100 %, 100 % to start) scales the fire's own light on every head (a relay stays on unless 0 %), with the effect's other settings, saved with the show; it replaces the unnamed 0-1 *Overall brightness*: a look saved with that opens with it as its Intensity (0.5 is 50 %). And **Runs: Once** to **Hold** with **Length** on auto now runs until the fire has reached every head and settled (it stopped after a fixed 8 s, or the cue's time, part way across a slow spread), so **At the end: Hold** keeps the whole fire on stage until the cue is released, a GO moves to a cue without it, Stop all or the emergency stop. See [Fire Spread](docs/features/effects.md#fire-spread).

### Developer notes

- **Test quality.** Four flaky tests no longer fail under load: autosave's File > Open case (the file dialog's folder is asked for once, not restarted every tick), padhit's "every surface names the next hit" (waits for the Run tab line and chip to redraw), merge-check's self-test (its scratch repo is removed with retries), and the gate's real-preferences check, which now compares key by key and leaves out the keys the person's own running app writes (dialog geometry, splitters, the Look editor's recent effects, the update check's time; exact keys only) while still failing on any other key a test writes. Tests that could not fail now can: padrun's "held past every hold time" drives the hold ticks (the old 60 ms wait was shorter than every hold), padbench's committed shows missing is a failure not a skip, and View + Menu holds assert the "switched on the computer" notice instead of a role that can no longer change.

## [0.4.12] - not released (ships as part of 0.5.0)

### Changed and fixed

- **Docs: README and the user guide read as one product.** The README says who qlcconsole is for, the main workflows, Pad Run's rules, the follow spot, Show only safety, WLED and candles, and platform status; Help ▸ What's New covers 0.4.5 to 0.4.12; Pad Run's real-pad checklist starts a venue focus with LT + Menu.
- **Each controller job works on its own (board Q250).** A pad with only the Focus job now starts a waiting venue focus in the Run role with **LT + Menu**, no arm needed (Menu alone says how), and ends it the same way; before, only an armed pad could start it, and only a Run cues pad can arm, so a Run cues pad plus a Focus pad could not start it at all. The pad that runs cues **stays armed** through the focus: its GO, Back, Sub GO, Sub Back and new hits are refused with *Venue focus is running on* (that pad)*: nothing plays until it ends.*, a hit already playing completes (or is let go by its own RT), and when the focus ends its GO works at once, no re-arm. **Pad: FOCUS** and the blue light now name the pad the focus is on. One pad with every job works as before. Also swept: a touchpad swipe walks only on a pad with Focus, the focus tools read a pad with the Focus job first, a Focus pad's walk while another pad is armed says who runs cues (not "disarm first"), a Focus pad's View + Menu in Run says on the chip where Focus mode is, and the voice, Run tab and footer say "armed" for the focus start only when the start needs it.
- **Controller jobs after their review, and a walk beside the runner (board Q252).** With two pads, buzzes, the triggers' feel and the button names in a message go to the pad they are about: the runner's firm armed triggers and GO buzz are on the runner (they went to the focus pad), and the emergency stop buzzes every pad. The laptop's Focus this cue, Quick focus or the Controller Test now disarm a runner kept armed beside a venue focus or a walk (it could end up armed with GO live). The emergency stop held across a tool taking the pad still stops. A focus started on the laptop leaves a runner without the Focus job armed, and names the first Focus pad that presses; a focus pad that loses its job or is unplugged leaves the focus running and says so. After the emergency stop a pad can't start a venue focus until a pad is armed again. In Design, a Focus pad can walk the show while another pad is armed (the runner stays armed, nothing plays from it until the walk ends); in Operate the walk waits and says who runs cues.
- **The arm changes once a chord.** Holding LB + RB longer than the arm's half second no longer toggles the arm again (on a DualSense the triggers' resting noise restarted the chord's timer, so a long hold armed and then disarmed): once the chord has armed, disarmed or been refused, nothing changes until both bumpers are let go. A walk beside the runner also ends by itself, saying why, when the show goes into Operate, the role is switched, or the walking pad loses its Focus job or is unplugged.
- **Run / Tools is switched on the computer, not the pad (board Q251).** Holding View + Menu (Create + Options) no longer switches the pad between Run and Tools: on a wired PlayStation clone that hold puts the pad into its Xbox mode, so it dropped off USB mid-show. The hold now changes nothing (not the role, not the arm) and the footer's Pad chip and the voice say *Run / Tools is switched on the computer: the Run tab's Pad: button*, in Tools too. The Run tab's **Pad:** button is the switch. A quick tap of View + Menu in Tools still opens Focus mode; the arm and the emergency stop are unchanged.
- **Record a game controller once, test it on every change.** Set `QLC_HID_RECORD=<folder>` and the HID plugin writes a trace of the session there (`pads-<date-time>.jsonl`: each pad arriving and leaving, with its identity, every value it delivers, every open that failed or stuck), at no cost when unset and never holding up the reader (a file stops at about 200 MB with a final `truncated` line; a write that fails, such as a full disk, warns once and ends the recording). The gate replays traces from `engine/test/padtraces/traces/` through the real plugin into Pad Run: a DualSense clone flipping to an Xbox 360 pad, one pad listed twice, triggers resting at 8 % and noisy sticks (synthetic until a real pad is recorded; docs/dev/PAD_TRACES.md).
- **A device that hangs while it is opened or closed no longer stops the other universes' DMX.** On a show machine a USB device re-enumerating left a system call that never returned and wedged its whole hub. Any device on it -- a USB DMX interface, a game controller, a MIDI surface -- opened, closed or reconnected while the universes were held stopped every universe's output, not just its own. Every patch change now does its bookkeeping first and opens, closes or aims the device after the universes are let go: patching, reconnecting, unpatching an output or feedback patch, and a controller that moved to another USB line, went away or came back. A patch whose device is being opened or closed sends nothing until that is done, while the other universes carry on. A HID DMX interface's input reader is now stopped with the same 300 ms limit as a game controller's. Known limits: a DMX interface that hangs while it is *sending* a frame (Blackout, Blind and the universe's own frames write to it synchronously) can still stop the output; and the opens and closes run on the app's main thread, so one that never returns still holds the app there, Pad Run's emergency stop with it.

## [0.4.11] - not released (ships as part of 0.5.0)

### Changed and fixed

- **The Run tab's frame goes the moment Pad Run disarms (macOS).** The orange (armed), red (stopped) or blue (focus) frame round the Run tab stayed on screen on a Mac after the pad disarmed, though the button and the footer chip had changed. The frame is now drawn by a widget of its own that is repainted with every state change, so it is gone with them. It does not move anything on the tab. Also fixed: switching a Run tab between its full and compact size could leave its Pad, Venue focus and hit widgets dangling, so the next Pad Run change could crash.
- **A game controller that stops answering no longer freezes the app.** Holding View + Menu (Create + Options) on a DualSense clone flips it to Xbox 360 mode: it drops off USB and comes back, and macOS can leave the new device half-opened for good. The whole app hung on it (bench, 0.4.10). Controllers are now found and opened off the app's main thread, each with a 2-second limit: one that doesn't answer is skipped and named in the footer ("Xbox 360 Controller for Windows (USB 2124000) — not answering"), while the other pads, the DMX output and every pad's emergency stop carry on. The system may keep holding that pad, and the USB hub it is on, until the computer restarts: the footer says to restart this Mac to free its USB after the show, not to replug it. A pad that drops out mid-Pad-Run disarms as for an unplug ("Disarmed: the controller went away."). Closing the show and quitting never wait on a stuck pad, though with one stuck the app may not finish quitting until a restart; it says so as it quits.

## [0.4.10] - not released (ships as part of 0.5.0)

### Changed and fixed

- **Each game controller has jobs: Run cues, Follow spot and Focus.** Connections ▸ right-click a controller ▸ **Test Controller and Jobs…** (it was Test Controller…) shows three switches under the controller's picture, and how this computer knows it (its Bluetooth address, or the USB port when it has none), so two pads of one model read apart in the picker. The jobs are saved with this computer, not the show; all three are on by default, so one pad works as before. A pad without Run cues can't arm ("This controller doesn't run cues"); only one controller runs cues at a time, and another trying to arm is told who is ("DualSense (…77:93) is running cues"), and with two pads the Pad chip names the one that armed and only its light shows the arm; a pad without Follow spot never moves the follow spot and the binding skips it (the Look Editor's follow spot says where jobs are set); a pad without Focus can't start or work venue focus (LT + Menu), Focus mode or Focus this cue. The emergency stop (both bumpers and both triggers) works on every controller, whatever its jobs.
- **A follow spot walked across the stage no longer swings round a whole turn.** A head with more than a turn of pan (540°, 630°) now keeps a **pan turn** with it in the show (and by venue): which of the two pans a turn apart it answers with, and so where its seam is, the one bearing where a move swings the head round. Turn 0 is every older show's DMX exactly. Fixture Properties ▸ Aim & Mount ▸ **Pan works around** shows the turn, the seam and how clear of it the stage is, with **Centre on Stage**, **Earlier Turn** and **Later Turn**; the plot's Facing menu centres a selection in one undo step. Nothing changes a turn on its own (a calibration nudge, a small move, a resized grid or a change of units cannot); placing, moving or patching a head changes it only when the stage now crosses its seam, and the notice line says so. Show Review's new **MOV-14** names each head whose stage crosses its seam, a follow spot out front facing away from the stage, and its **Centre the Pan on Stage…** fix says what changes first.
- **The pan turn after its review: only on purpose.** Moving a head on the plot in Operate never changes its pan turn, nor does a re-patch of a placed head, an Undo, a Cancel or the Patch Planner putting the rig back; only a first patch or a placement in Design looks at it. A venue switch that applies a venue's own turn says so on the notice line. Show Review's MOV-14 now also names a head no turn can clear (a front truss at the stage's edge facing the audience) and says the real fix, turning its Facing toward the stage; its fix warns when the head is live, and several selected are one undo step. The action has one name everywhere: **Centre the Pan on Stage** (**Centre Their Pans on Stage** for several). A head's margin from its seam is worked out exactly, not from half-degree samples. Fixed too, older than the turn: a head that had to reach a place half a turn round, tilting back through home, landed twice its tilt calibration off the mark.
- **Controller jobs and the pan turn after their review.** The emergency stop (both bumpers and both triggers) is now read first, on every pad, before anything else: a second pad's stop is no longer swallowed while a venue focus that was given up still held the first pad as its owner, and it stops the show with the Controller Test open too (the window still shows the presses; it now says the pad that runs cues is disarmed while it is open, to arm again with LB + RB). A venue focus start given up or refused lets its pad go. A follow spot no longer drifts on with no stick held when a pad loses its Follow spot job mid-push, or the binding changes (another pad, Bind by hand, unplugged): what that pad left pushed is let go, and only that pad's. The fine stick is kept per pad: with two pads trimming, their pushes add (up to a full push), and one pad's resting stick never hides another's push. One pad that macOS lists twice is one controller: one emergency stop (one ALL OFF, one rumble, one message), the Pad chip names no second runner and both lines get the same light. Fixture Properties' **Centre on Stage**, **Earlier Turn** and **Later Turn** warn first, as MOV-14's fix does, when the head is live (Operate, or a running look): its beam moves now, a whole turn round. A venue keeps a head's pan turn only when the turn was changed there, so the show's own turn stands otherwise; and applying a venue in Operate never swings a head round: its turn waits for Design, and the notice line says so both times. A venue left in Operate keeps its turn on the live head until Design, but the show file always gets the show's own turn; a head turned by hand in Operate keeps the turn you chose.

## [0.4.9] - not released (ships as part of 0.5.0)

### Changed and fixed

- **Venue focus from the pad: LT + Menu, Pad: FOCUS, and the list waits.** In the pad's Run role a waiting venue focus cue now starts with two controls: armed, hold LT and press Menu (one Menu press used to start it and drop the arm). The pad is then in **Pad: FOCUS**, blue on the Run tab, the footer chip and the light bar: the focus has the pad as before, no cue or hit plays from it, and the emergency stop still stops. Hold LT + Menu again to finish (a Menu tap, or RT past the last call, only says so); the pad is ARMED again. Ending a venue focus, from the pad or the laptop, **no longer moves the list**: it stays on the focus cue (*Venue focus done: LT + A for the next cue*) until you GO. The Tools role starts and ends it with Menu as before.
- **Hits: a finished one-shot lets go, and each cue starts at hit 1.** A hit that runs once (a Breathe) now stops by itself when its run ends, the cue's own levels come back, and the Run tab, footer and phone say **Hit ▸ Breathe** (not "off") until the next pull plays it afresh; a toggle hit works as before. A new set of armed hits, or the same cue again after another, starts at **1 of n**.
- **Hits: a pull the moment the cue changes takes the new cue's hit 1.** On a busy computer, an RT pull right after a GO or Back could fire the turn of the cue before (hit 2 instead of 1), or fire hit 1 and lose its place so the next pull played hit 1 again. The turn now counts in the hits armed at the pull.
- **Cues from the script.** The calling script's **Make Cues…** turns its SCENE:, LIGHTING: and LIGHTS: lines into cues: you see them first, song by song, numbered for the show (`{S}.{P}.{II}`: a song named in the script is that song, a capitals title over a LIGHTING: line is the next one, named from the script), and untick what you don't want. Each cue is called on its line with the line's words as its note, lines that already have a cue are skipped and say so, and the lot is one undo step. Cancel makes nothing.
- **Art-Net and sACN: "broadcast" (or multicast) chosen after a node sends there at once.** Choosing broadcast in the Connection editor, Universe Patcher or a plan's placement used to keep sending to the old node, on its port, until the output was reopened (since 0.4.3). Undoing a re-aim, switching venue and moving an output to another interface (the Connection editor, Retarget patch) open it already aimed: no frame goes to broadcast on the way. Removing one of two outputs of a universe on the same interface, or its feedback there, leaves the other on its own node. Two outputs of one universe on two interfaces of one plugin still share one target setting (a known limit), and undo does not bring back an output that was waiting for its interface.
- **Show Review's power check counts palette colours.** PWR-01 now counts colour set through palettes (and a colour set to 0) when it estimates a circuit's draw, instead of treating it as full white, which overestimated the draw.

- **Before the house opens: one page.** Show Review ▸ **Before the House Opens…** (also offered once a session when you go to Operate) shows, a line each, whether every universe reaches its node, the macOS Local Network permission, the show's controllers, Show Review's blockers, the footer's other not-ready entries, mains power, the screen staying awake, DMX off Wi-Fi, the rest of Settings ▸ Performance, and autosave. Each line has a symbol and a word (never colour alone), says what is wrong, and offers the app's own fix in one click. The channel check walks every light from the pad in Quick Focus, and the dress-rehearsal checklist is its help page. **Show Review's Fix ▸ on a cue deleted since the check** now says "That cue is gone" instead of doing nothing.
- **Course for the show's new tools.** Lesson 2.5 gains a section on props in a hand (a staff in one cue and gone in a later one, Give Each a Prop, candles lit by the IR Candle Remote's Select with Dim and Brighten as presses); Lesson 3.5 names the **Hit ▸** line on Pad Run; Lesson 3.8's teacher guide gets a Before the House Opens and dress-rehearsal note; Level 3 student pages 3.1-3.4, 3.7 and 3.10 now show their pictures.
## [0.4.8] - not released (ships as part of 0.5.0)

### Changed and fixed

- **The Simple Desk sends its newest value after a fixture is patched or moved under a channel it holds.** It used to keep two faders on the one address and send the old or the new value at random, run to run.

- **Show Review flags a laser that stands inside a no-light zone (PWR-13).** A laser whose place on the plot is inside a zone that keeps lasers out (the band, the pit) is a warning naming the laser and the zone; Show Me finds it on the plot. Other lights inside a zone are left alone.
- **The Workbench opens Blind in Operate; Play Live is one click.** During a run, what you load and change in the Workbench no longer reaches the stage (it used to play what was loaded as soon as it opened). The header says *Blind: edits stay off the stage*; **Play Live** plays it on the stage and the footer says *LIVE · Workbench: name*; **Back to Blind** (the same button), loading something else, leaving the Workbench or switching to Design takes it off. Show-only fixtures still wait for a GO. Design is unchanged.

- **After a crash, the Run tab offers the cue the show was on.** If qlcconsole stops mid-show without closing the show (crash, force-quit, battery or power), open the same show again and switch to Operate: the Run tab says *The show was at cue 2.3.1 (Main) when it stopped. Load it?* **Load as Standby** puts that cue on standby: nothing plays and the stage stays as it is, and the next GO plays it. **Dismiss** forgets it. Nothing is offered after a normal quit, New or opening another show. A cue deleted since is named, never loaded. The cue each list is on is kept beside the autosave on each GO, Back and Stop, never in the show file. The pad and the phone's Run page never accept it.

- **Two GOs a moment apart play one cue.** On one cue list, a GO within 1.0 s of a GO that played is held, from any source (the laptop, the calling script, the pad, the phone, the VC, OSC, MSC, or a double press), and so are Back, Sub GO, Sub Back and Stop; the emergency stop and Blackout never are. The Run tab, the footer, the phone page and the pad (a long rumble) all say *Second GO held: Laptop's GO took it 0.4 s ago*. Settings ▸ General ▸ Show Controls ▸ Double-GO guard sets the time; Off turns it off.
- **A channel modifier taken off no longer leaves its "zero" going out.** Removing a modifier (or a reset) left the old modifier's zero value (255 on an inverted channel) on the wire every frame.
- **Output rule "Show only": a laser, fogger, flame relay or DMX curtain fires only from what is started, set or moved in Operate.** Right-click a fixture or group ▸ Output Rules… ▸ Show only. In Design, Blind, the Workbench, Locate, Solo, focus, previews and editors' Test buttons it stays at its safe value (off, closed); the plot still draws what it would do with a "held" badge, and the footer says so ("Lasers held: Design"). Cues left running from Design, and a Park, Mark, cue stack, VC slider or Simple Desk channel left from Design, hold it until a GO or a move in Operate; a GO on a list already playing makes it the show without restarting it. A cue that lets go never fades it out; a last look never holds it. Blackout always wins, even over Ignore Blackout. The emergency stop cuts every Show-only fixture at once, no fade, and starts afresh: nothing from before the stop comes back — not a fade-out, a stored level, a Park or a fader left up — until it is GO'd or moved again. Automatic writers wait for you: audio triggers and a VC Clock drive it only once you switch them on, touch them or work them (key, MIDI/OSC, web) in Operate — never on their own first peak or schedule — and what an audio bar does to a VC button, slider or cue list is the audio widget's; timecode drives it only once Follow timecode is armed in Operate; input passthrough never reaches it; opening a show (over the web in Operate too) starts afresh, and a saved Park holds it until set again. A cue a Script started keeps driving after the Script ends. Identify and Reset are refused for it and for anything patched over its addresses, as Locate is; the VC step button steps only the show's list; move-in-black never pre-sets it; a Show-only fixture moved mid-show is held at its new address at once. Every frame a Show-only channel is worked out from scratch (safe, plus only what counts now): a cue letting go cuts it on any channel, a fogger's LTP fog channel too; a GO in Blind needs a GO again after Blind; a Show Tree cue list following timecode drives it only once its Follow timecode is switched on in Operate; a VC button's flash drives it; an XY pad set by the console (a load, a page change) does not; a cue stack, fader or desk channel does not reach a Show-only fixture patched onto its addresses until moved again. Every send goes through the same rule, not only the frame: Blackout, Blind on and off, All Off, Identify and a plugin's own send put a Show-only fixture at safe or at what the GO gives it, never a preview's value; entering Blind sends the Show-only fixtures to safe (the rest of the rig keeps its look), and All Off and Blackout reach the rig in Blind. Moving, re-aiming, holding or unpatching an output (or removing its universe) sends its Show-only fixtures safe first, and the frame reaches the device -- USB interfaces and WLED included, before the rig check's own hold -- with the rest of the rig as before Blind when in Blind; a universe added in Blind is held as the others are. Show-only fixtures need a network output in this version — Art-Net, sACN (E1.31) or WLED, aimed anywhere, a visualiser on this computer included: a universe with one can't be patched to anything else (USB, MIDI, Loopback, OSC: refused, saying why); one already there is held when a fixture on it is made Show only — on its own, as a group, patched or remapped together, its last frame sends every Show-only channel safe first — or when a show is opened; while it is held, the interface it was on is kept for its lasers (every other universe on it is held too, nothing else opens onto it, and a patch onto it is refused, saying to remove that output to free it); and they all come back as before once the rule is off — such an interface can be unplugged, swapped or rescanned and come back as another device. A former laser universe that shared a USB interface comes back on that very interface, or by name if it moved; removing, moving or holding one output of a universe never stops another output of that universe on the same interface; a closing frame whose send failed is sent once more (not from an interface the rig check holds); a held WLED's closing state is never skipped while a look is on its way. A passthrough or Loopback chain from a network output on this computer on to a USB interface is not checked (a known limit, in the help). Two identical interfaces in a saved show load on their saved lines. A fixture moved by any number of channels, or re-moded, needs a fresh GO; a fixture patched over a Show-only one cannot turn it on (On when not in use and Ignore Blackout do nothing there).

## [0.4.7] - not released (ships as part of 0.5.0)

### Changed and fixed

- **Every colour and level change in the Workbench is one undo step.** A cue's own one-off values used to change with no undo step at all. Now ⌘Z takes back each colour pick, slider pull, level and channel fader, and the stage follows. One press of the mouse is one step however long you drag, and two clicks a moment apart are two. **Several look rows of one type edit together:** select three layers' Colour rows and one pick sets all three, and one ⌘Z puts each back. The Look Editor says how many it is editing and leaves a look of another type alone.

- **Bring Into This Cue on a child layer brings its parent in the same step**: one undo, every cue plays as before (it used to refuse with "bring that in first").
- **Command line: `hit "Slam" for cue 2.3`** (or `for list`) makes a hit scoped to that cue; a cue that doesn't exist is refused with the reason, and a hit already there is selected, not duplicated.
- **A new venue asks for its name in the same step.** The field comes filled with the date and selected (Enter takes it, typing replaces it), instead of an empty box that quietly became a timestamp.

## [0.4.6] - not released (ships as part of 0.5.0)

### Changed and fixed

- **Spell Spread: a colour reaches the lights one by one.** A new Colour effect for the spell sweeping the stage from the witch, the steps lighting as the cast is bespelled, and blood running down the steps. It starts from the look's Aim target (centre stage without one), or set **From** to **Upstage** (runs downstage, down the steps), **Downstage**, **Stage Left** or **Stage Right**. The colour (its own, else the layer's) reaches each light at an even speed, each pixel of a pixel bar by its own place. A light not yet reached keeps what the cue under it gives. Reached, it flashes whiter (**Flash**) and holds the colour. **Edge** makes the front ragged; **Spread Time** or the cue's time sets how long it takes; a loop never starts again. Relays and plain dimmers are not its.
- **Fire Spread on the real rig.** A silk flame's relay now switches on as the fire catches and stays on (its flicker chattered the relay). Step bars and PL-4003 bars, which have no dimmer, stay dark pixel by pixel until the fire reaches them, as every other light does. A WLED lantern in Effect mode takes the fire's colour and level, and its effect channels are left alone. Over 96 step bars (6,144 pixels) a tick costs about half what it did (11.8 → 6.3 ms, Release).

- **Course lesson 3.5 teaches the real pad rules.** The student page, handout, teacher guide, glossary and course plan say hold LB + RB to arm, LT + A for GO (B Back, X / Y the sub-cues), RT for the armed hit and all four for the emergency stop; they used to teach "hold LB, press A".

- **A one-off palette's name follows its cue.** Duplicate and Paste name the copy for its new cue, and renumbering or renaming a cue renames its one-offs in the same undo step, so a copied cue no longer shows "60% · 0.0.5 Who Are We 2" in the Look Editor and Workbench. Old shows stay as saved until the cue is edited.

- **The pad says which hit RT fires before you pull it.** While armed, the Run tab shows **Hit ▸ Staff Slam** under what GO plays, and the footer's Pad chip says it too (**Pad: ARMED · Hit ▸ Staff Slam**). Two hits taking turns show which one is next (**Hit ▸ Red (1 of 2)**), and a hit that is on shows that the pull lets it go (**Hit ▸ Breathe off**). The phone Run page shows the same line under ARMED while its controller is armed, and both controllers share the turn. With no hit to fire, nothing is shown. In a narrow window the footer chip leaves the hit out rather than push the Grand Master off the footer; the Run tab still says it.
- **The phone Run page plays the Run tab's list.** Its GO, Back, Stop and standby, its controller, and the cues it shows now go to the list the Run tab plays (its pick, else the main list), the same list as the console's controller. A Companion button or OSC message that names a list still plays that list.

- **Candle presses don't track.** On the IR candle remote, On/Off/Candle/Light are states and track as before. Dim and Brighten are presses (`Press="true"` in the definition, a flag any IR or remote fixture can use; older builds ignore it): the Show Tree sends one only in the cue that sets it, and the cues after it send Select 0. Tracking, Back to a cue it tracked into, a jump, a later Window change or a Release to the base cue never dims the candles again, and a channel with a press never fades. Show Review **CUE-17** warns about a press that tracks into the next cue or sits in a chase. Help: Stage Targets ▸ Candles.

### Tooling

- **The UX flows walk the view in use.** F-04 and F-07 now go through the Show Tree's Workbench (Build is hidden in the qlcconsole view), and F-13 (run the show from the pad) and F-14 (fire a staff hit) are added, their pad steps manual.

## [0.4.5] - not released (ships as part of 0.5.0)

0.4.5 is the release after 0.4.3. **0.4.4 was never published** (decided
2026-11-14): running the show from a game controller was rebuilt before it
went out, so everything listed under 0.4.4 below ships here, with the
changes in this section on top.

### Changed and fixed

- **The footer's Stage chip is no longer cut.** At 1280 and 1920 wide a long cue made the chip read "…w Tree)". It now shortens longest-first (the whole line, then without what is running, then without the *(Show Tree)* aside) and only the last form is elided, with the whole line in its tooltip. The Show Tree hint line, the Everything tab strip and the empty venue chip (*Set Venue…*) were already fixed and are held by the layout test.
- **Connections ▸ By universe reads where each universe goes in one cell.** Detail is gone from the universe list; **Output** takes its place and adds the universe at the far end ("ArtNet · 172.18.2.17 · universe 0:0:15", "E1.31 (sACN) · … · universe 7"). An output that can't be reached now (node not answering, interface or protocol not here, a WLED not set up) is in red with a ⚠ and says why on hover. A WLED reads by its device: **WLED: MAC** once known, else its IP.
- **No window on a double-click in Connections.** The settings beside the list are the universe's editor: a double-click edits the cell under it (a patch cell, or the name to rename), and **Edit Connection…** is off the universe menus there (the Fixture Manager keeps it).
- **Patching a universe to a WLED sets the WLED up.** Setting a WLED universe's devices now also sets each device up for the show (its name, no WLED sync, dark at power-on, its brightness limit, no streams taking it over), without asking, and says what it did: "Reconfigured …", with what it was taking before, when it was set up otherwise. One that can't be set up says why on its universe. Undo puts the patch back, not the device's settings.
- **A WLED whose fixture has an old address is recognised.** Setting a universe's WLED devices asks the device which WLED it is; a fixture on that universe with the same hardware address follows it to the new address (one undo step) and is set up, and the settings say so ("OfficeStaff is this device (e0:8c:…): its address was 172.18.2.100, now 172.18.2.187."). When nothing answers at the universe's address but its fixture's WLED answers at its own, **Send to …** sends it there; when neither can be told apart, both addresses are named.
- **Patching a WLED anywhere sets it up and tells you.** Add Fixture, Patch and the Inventory no longer ask before setting a WLED up; the footer says what was done ("Set up …" or "Reconfigured …"). A WLED with no fixture on its universe is set up without a name, and that is no longer shown as a fault.
- **Connections ▸ By universe keeps Output readable when narrow**: it takes the room after the name and is shortened in the middle, so the ⚠, the protocol and the far-end universe stay.
- **A forgotten target's name no longer comes back on a new one.** Forget Target drops its name unless something still uses the address; Add a Target at an address that has a name opens with it, and an empty name clears it.
- **The universe grid in Connections says the address under the pointer**, with the fixture, its range and channel, or the free run it sits in.
- **Props someone holds.** A Staff or Candle target can be in a performer's hand, cue by cue: who holds it is part of the blocking. Right-click it on the plot ▸ **Held By** ▸ a person, Its Own Place or Not on Stage; select people ▸ **Give Each a Prop** ▸ Staff or Candle for one each in one step; or drag it onto a person. It goes where they go in every view. Lights aimed at the person are unchanged.
- **Hand-held IR candles lit by the show.** New fixture **Generic › IR Candle Remote** for the tower IR blaster (Select: On, Off, Candle, Light, Dim, Brighten; Window: how long the blaster resends). The plot and the Rig Overview draw each candle as the show last told it (lit, flickering, dimmed, off), not as the candle itself did. Give Select no fade.
- **The Rig Overview's 45° view goes dark in a Blackout.** Steps, LED strips and rows of bars were outlined in red even with the room dark: the overlap warning took any fixture stood on end or stacked beside another as "in the same space" (183 of them in a real show). It now measures each fixture as it is rigged, so only real clashes are red (20 in that show, each a real one), and every other edge follows the Room setting as surfaces do, down to a faint grey in a Blackout. A selected fixture keeps its bright edge.
- **Box: a stage prop with a clear top and LEDs on its front.** Add ▸ Add Box (beside Add Steps) puts a 2' × 2' × 18" box on the plot. Its front is marked FRONT and turns with it. From above its top is clear, so a light inside shows. Pixel path **Across a box's front** lays a WLED string across the front in zigzag rows (Rows, or Auto from its length), moving and turning with the box. A box is stackable, so it sits on a riser. An older version opens a show with a box as a clear-topped platform.
- **Drag a fixture's facing arrow to point it.** Select a moving head on the plot and drag its green arrow's head round. It turns in 15° steps (Shift for any angle), shows the angle, and one undo takes it back. In Fixture Properties, drag the orientation diagram's arrow and the Aim field follows; several fixtures get the same dial.
- **The facing arrow pointed the wrong way.** On the plot and in Fixture Properties the arrow for 90° (stage right) was drawn toward stage left, the mirror of where the beam went. It now points where the beam goes, and the diagram has stage right on the left, as the plot does. The aim and the beam are unchanged: only the arrow moved.
- **Platform labels no longer break into letters.** On a narrow riser or flight of steps, or in a small window, the name and size label used to wrap a letter or two to a line and print over its neighbours. It now stays on one line each: the size goes first when there is no room, then the name is shortened, then the label is left off. A box's label sits above it, clear of FRONT.
- **Copying steps keeps them steps.** Copy / Duplicate of a flight of steps used to paste a plain riser. It now keeps steps, a box, a clear top and the stacking settings.
- **Fire Spread: the stage catches fire from one point.** A new effect (beside Firelight) for a whole-rig group: put it on a layer and add an Aim at the point where the fire starts (centre stage without one). Each light is dark until the fire reaches it, the fire runs outward at an even speed across the stage, each light flares as it catches and settles into Firelight's flicker, and the rig keeps burning for as long as the look plays (a loop never starts it again from the point). Pixel bars and strips burn pixel by pixel. Settings: **Spread Time** (or the cue's time), **Edge** (a hard line or a ragged one), **Flare**, **Seed**, and Firelight's Flicker Speed, Intensity and Coolness. Moving heads take the colour and level only; nothing is moved.
- **Clearing a search keeps you on the row you picked.** In the fixtures tree (Fixture Manager and the fixture picker), Build's Groups & fixtures, Palettes and Scenes, and the Show Tree Library: search, click the hit, clear the search, and the row is still selected, its folders are open and it is scrolled to the middle. Two of those trees used to fold every folder shut when the search was cleared.
- **Add Fixture finds a gap that fits.** When the fixtures you are adding outgrow the gap the address is in (more of them, a bigger mode, a wider gap between), the address now moves by itself to the next free gap on that universe that takes all of them, and the dialog says so beside the address ("Moved to address 57: no room at 17 for 32 channels."). The count is no longer capped at what was left after the address: it goes up to what a universe holds. If no gap on the universe is big enough it says that ("No free gap of 500 channels on this universe.") and leaves the address alone. An address you type yourself is never moved from under you, and editing an existing fixture never moves it.
- **A fixture type you just made can be added at once.** A type saved from the Fixture Editor (or a definition file put in your fixtures folder) while the app is running used to be missing from Add Fixture until the app was restarted: the folder was only read at start. The app now watches the folder and reads what is new, and Add Fixture reads it again each time it opens (for a synced or network folder that tells nobody). A definition already loaded is not touched, and a file caught half-saved is read when it is whole.
- **See a controller answer, control by control.** The Controller Test (Settings ▸ Advanced ▸ Game controllers ▸ Controller Test…, or right-click a controller under a universe's input in Connections ▸ **Test Controller…**) now draws the pad, labelled with its own names: A B X Y, LB RB, LT RT, View, Menu on an Xbox pad; Cross ✕ Circle ○ Square □ Triangle △, L1 R1, L2 R2, Create or Share, Options, the touchpad on a PlayStation pad. A held control fills in with a heavy outline. A trigger fills as far as it is pulled and gives its percentage. A stick shows its position as a dot and its x / y, and lights when clicked. The D-pad's four directions light on their own. Each control that has answered gets a ✓ (**Reset Marks** clears them), so press everything once and see what never answered. **Last read** names the raw input and the control it was read as ("Button 3 → X"), so a wrong mapping shows at once. With two or more pads, one **Controller** picker chooses the pad for both the picture and Check Mapping, and the walk rings the control it is asking for. While the test is open, nothing pressed on the pad runs the show: no GO, hit or button action, and in the Run role the arm drops and the footer reads **Pad: Controller Test**.
- **Check a controller's mapping once, with a guided walk.** **Check Mapping** in the Controller Test (Settings ▸ Advanced ▸ Game controllers ▸ Controller Test…), or right-click a controller under a universe's input in Connections and choose **Check Mapping…**, asks for one control at a time in the pad's own printed names (A B X Y, LB RB, LT RT, View, Menu, stick clicks, the D-pad, each stick pushed up and right; Cross ✕ Circle ○ Square □ Triangle △, L1 R1, L2 R2, Create or Share, Options, the touchpad click, L3 R3 on a PlayStation pad), each with where it is on the pad. A control passes when its role arrives from that controller; another one reads "Expected B, read X" in red, with **Retry** and **Skip** (for a control the pad lacks). A ✓ / ✗ / skipped checklist and a summary ("18 of 20 match; 2 wrong: B read as X, …") go into the Copy and Save… log with the device, its vendor and product id, transport and layout.
- **Patching a universe asks less.** In Edit Connection… the **interface** is picked from where the universe is sent on Art-Net and sACN: the one on that address's network, or the one the computer routes it through, shown as "en5 · 172.18.2.138 (automatic)" with why; a network's broadcast address picks that network. **Choose** picks one by hand; a saved show keeps its interface (one set by hand stays chosen by hand). **Send To** is one field: type the node's IP and it is sent there, with no scrolling to Another address…; a broadcast address broadcasts; text that isn't an address says why. **Universe on the Node** (and Feedback Universe, and the many-universe patch) takes a bare number: 15 is 0:0:15, 300 is 1:2:12; past 32767 is refused. Typing an sACN unicast address unticks Multicast. Left empty, the universe on the node is the universe's own number (it was 0:0:0). The window's labels are Title Case.
- **Connections ▸ By universe edits in place.** Select a universe and its settings open beside the list (the Edit Connection… fields, made as each is committed, one undo step each; Esc puts back what isn't made yet), with the DMX grid to their right. At every window size from 1024x640 the settings keep their width; the grid gives way, with fewer channels to a row (16 at 1920). The patch columns are a grid again: double-click a cell (or click one on the selected row) to set Output, IP, U (a bare number works), Mode, Input, Profile or PT; a refused edit says why. A double-click on a universe's name renames it in place (see below: no window opens from Connections now). Output, IP and U are shown by default. The Retarget, Add Port and many-universe prompts take a bare number too and no longer pre-fill 0:0:0 (the universe's own number instead).
- **An editor left open on a deleted function could freeze or crash the app.** The same fault as above, everywhere else a function's editor stays open: the Functions window (Classic) and the Shows tab kept their editor of a scene, chaser, EFX, RGB matrix, collection, script, audio, video or show after that function was deleted from Build, the Show Tree or an undo, or after another show was opened; switching to Operate, a GO, a fixture removed or closing the editor then reached into the deleted function. Every function editor now lets go of its function the moment it is deleted (greyed and hidden until its window closes it), and those two windows close it. The same fix for three other holders: a Virtual Console XY pad's scene or EFX preset (the scene deleted in Design after a click in Operate was read on every DMX tick), a Virtual Console audio trigger's function (Save and the trigger used the deleted one), and the Timecode Calibration dialog's show (Apply wrote to it after File ▸ Open).
- **Three silent no-ops now say why.** **Add existing…** in the Workbench, when it adds nothing (everything picked is already a layer, the collection would hold itself, nothing was ticked, or nothing is loaded), puts the reason on the line over the layers. A Plot Layers drop onto a locked layer (it names the layer) or onto a group that has gone since the list was drawn says so on the hint line and moves nothing, instead of acting on a locked layer. A fixture dropped on a Power circuit that has since gone says so under the Fixtures tree and leaves the fixture where it was.
- **Pad Run, checked against its own rules by an independent test pass.** A pad unplugged (or swapped for another in its slot) while armed now disarms and forgets what it held: before, the Run tab stayed ARMED with no pad and a returning pad could GO on A alone. The emergency stop (all four) now works while walking the show and while a laptop tool has the pad, and the pad's light shows red over the tool's. Squeezing the triggers on the way to an emergency stop no longer fires the armed hit first (RT fires the hit only on its own, without LT). After an emergency stop the bumpers still held no longer re-arm the pad: let go of everything, then hold LB + RB. A chord held as a laptop tool starts is forgotten when the tool ends, so the pad cannot arm itself. While the Controller Test is open, buttons with no role (a DualSense's mute, an Edge's paddles, a Steam Deck's grips) run nothing either, and a button let go during the test is let go. A returning pad, and a pad after a tool or a walk ends, show the state's light again (red after a stop). On the phone page, the controller test opened in the middle of the arm chord no longer arms.
- **Pad Run is rebuilt on five rules.** (1) **The pad never picks the list**: GO plays the list the Run tab plays, picked in the list box in its header and saved with the show; RT / LT and the touchpad no longer step lists. (2) **The bumpers are the mode, and only that**: hold **LB + RB** (L1 + R1) for half a second to arm; it stays armed with nothing held; hold them again to disarm. No single button, pressed or held, arms or disarms (the arm used to be LB held, and let go of with one finger). (3) **The left trigger is the safety**: armed, **hold LT + A** is GO, **LT + B** Back, **LT + X** Sub GO and **LT + Y** Sub Back; the button alone does nothing and the footer says what it needs ("GO is LT held and A."). (4) **The right trigger is the hit**: armed, a pull of RT fires the armed hit (it was LB + RB). (5) **LB + RB + LT + RT is the emergency stop**: everything stops, armed or not, and the arm drops. "Stop the list" is no longer on the pad (it sat on X, beside GO): stop a list on the Run tab. **One state on every surface**: the Run tab's Pad: button, the frame round the Run tab, the footer's Pad chip and the pad's own light now read one state from one place (**Pad: Run**, **Pad: ARMED** in orange, **Pad: STOPPED** in red, **Pad: Walk**, or the tool that has the pad), so they cannot disagree; a tool taking the pad, or the controller disconnecting, disarms at once and says so. **The pad's light** is orange armed, blinks green while a cue fades, red after the emergency stop and its own colour otherwise; a pad with no light buzzes twice for armed, once long for disarmed, three long for the stop. On a DualSense both triggers are firm while armed. Armed, Menu no longer starts a walk and a swipe does nothing. The phone Run page's controller follows the same rules (its Blind and Solo are now armed + LT). On a Mac, macOS's own copy of a game controller (**GamePad-1**, an "Xbox 360" device it makes for other apps) is no longer listed as a second pad: read in its own order, it put GO on the D-pad and the arm on Menu. See [Pad Run](docs/features/show-control.md#go-from-the-game-controller-pad-run).

### Tooling

- **Fewer avoidable gate failures and waits (process review of 2026-11-13).** `--quick` now builds with the -Werror set CI fails on, and `--strict` adds the Release leg with the same tests; the pool brings test screenshots back (`--shots DIR`); `make rc HOSTS=…` installs a signed test build on our Macs without waiting for notarization, and notarization itself polls instead of trusting `notarytool --wait`; CHANGELOG.md and TEST_MAP.md merge without conflicts (`.gitattributes`, `Mnew` row ids numbered on the train); `tools/merge-check.py` resolves "both added" conflicts and refuses a merge that lost a brace; `tools/gitsync.sh` fetches over port 443 and pushes a gated SHA to main only with its gate line. See [RELEASE.md](docs/dev/RELEASE.md#process-tools) and the agent brief, [AGENT_BRIEF.md](docs/dev/AGENT_BRIEF.md).

## [0.4.4] - not released (2026-11-13; ships as part of 0.5.0)

qlcconsole 0.4.4 follows 0.4.3 with the follow spot operator's point of
view and more of the show run from a controller. A follow spot's **Operator**
row says where the spot op stands (a side tower, the balcony rail, upstage),
and the stick, the focus target page and the Rig Overview's **Operator**
views turn with them. The Steam Deck and phone remote gain **Blind** and
**Solo**, and holding **A** on the pad answers "Still at *venue*?". In the
qlcconsole view Build is hidden: what opened there opens in the Show Tree,
which now has the programmer strip too. The Show Tree can make selected cues
sub-cues and back again (⌘] / ⌘[) and **Renumber Song…**; move in black
treats a closed shutter as dark and now works into a cue that waits for GO.
The app can open the last show at start, and the Rig Overview stays on
screen when you click into another app. **Settings ▸ Performance** checks much more
about the computer it runs on, and Operate keeps the screen awake by default.
UI fixes for 1024-wide screens, the plot turn (plan only), What's New and
the course catch up with the 0.4.x workflow. Like 0.4.3 it is built on
QLC+ 4.14.4. The fixture library is in step with QLC+ upstream (0 new or
changed definitions from QLC+ upstream since 0.4.3).

### Added

- **Open the last show at start.** Settings ▸ General ▸ **Open the Last Show at Start** (off at first) opens the top of File ▸ Open Recent when the app starts; a show named with -o is opened instead, and holding Shift while starting skips it once. A show that has gone says so in the footer and the app starts empty.
- **Show Tree: Renumber Song….** Right-click a song's header row (or a cue when every cue of one song is selected) ▸ **Renumber Song…** numbers each part of the song 1, 2, 3… again in the last place, in list order (or from Start in steps of Step), keeping the song and part, so no cue changes either; under Hundreds per song, its hundred from 0. The tidy-up after Make Main Cues: point cues (1.0.5.5) get whole numbers too unless that box is unticked, sub-cues follow their cue. The dialog lists every change; a number outside the song or out of order with the cues around it is refused, and it is one undo step. Greyed under free numbers (QLab).
- **Follow spot: where the operator stands.** A spot op in a side tower, on a balcony rail or upstage sets it on the Followspot effect's **Operator** row (Front of house, SL tower, SR tower, Upstage, Back of house; facing in 15° steps; eye height in your units), or from the pad: hold the left stick click and push toward centre stage. The stick turns with them: pushed up, the subject goes away from where they stand, and right is their right. Kept per controller and per venue with the show; older shows load as front of house. The footer says *· from SL tower*, the plot marks the operator, and the Rig Overview's View has **Operator** (from their eye) and **Operator plan** (the plan turned so they are at the bottom). Free-fly (no Aim look) is not turned. From front of house the stick pushed up now moves the subject upstage, away from the operator (it went downstage before).
- **Focus target page follows the follow-spot operator.** On the target page, when a follow spot is following that target, the stick is turned by the operator's viewpoint as it is for the follow spot: up is the way they face, right is their right. Front of house and every other target are unchanged (up is upstage).
- **Blind and Solo from the Steam Deck / phone remote.** In Design the Run page (**/run**) has **BLIND** and **SOLO**, and the Deck's controller has LB + LS for Blind, LB + View for Solo and LB + D-pad left / right to step through the layers. They do what the console's own Blind and the Show Tree's Solo do. Blind mutes the rig and keeps the screens live; Solo plays one layer of the cue in the preview. In Operate the remote refuses both, as the console does. A BLIND chip shows on both remote pages.
- **The remote shows what Teaching holds.** In a Teaching show the Run page and the focus remote show a TEACHING chip and a line saying what the instructor's settings hold: real output, and a GO's show control out (with the cue that was not sent). A remote GO is held exactly as the console's is, Blind from the remote included. The remote cannot change these settings.
- **The web pages' scripts are tested in the gate.** `webaccess/test/pagescript` runs the Run page, the focus remote and the gamepad reader as the console serves them, in a script engine with a stand-in browser and controller. It covers the buttons, the PIN, the LB arm, triggers, sticks, the dead zone, D-pad repeat, keys and the controller test.
- **Hardware checklist for the Deck, rewritten.** [gamepad-remote.md](docs/features/gamepad-remote.md#hardware-checklist) is now 14 numbered steps, each with its expected result, for one sitting with a real Deck.
- **Settings ▸ Performance checks much more, per computer.** It now tells Apple silicon, Intel Macs, ARM boards and PCs apart, and looks for what gets in the way of a show: on battery, overheating, Wi-Fi carrying DMX, the macOS Local Network permission, a screen that will lock, backups and file sync, system updates, other busy programs, low memory or disk, and heavy rig view settings. It also shows how many frames really left late with this show. During Operate it looks again every 15 seconds and says so in the footer; the checks that start a program (screen lock, backups, other programs) run only outside Operate, so the show always comes first. See [Tuning your computer](docs/features/system-tuning.md).
- **Show Tree: select cues and make them sub-cues of the first, or sub-cues
  main cues.** With two or more cues selected, right-click ▸ **Make Sub-cues
  of 4** (or **⌘]**) puts the rest under the first selected, in order, after
  the sub-cues it has (their own sub-cues come along, one level). Selected
  sub-cues ▸ **Make Main Cues** (**⌘[**; was Make Inline Cue) makes only
  those cues of the list right after their cue; the others stay sub-cues.
  Each press still lights the same, it is one undo step, numbers change
  only where they must, and a mixed selection greys the item saying why. A
  MIDI/OSC control learned on a cue still plays it once it is a sub-cue.
- **Help ▸ What's New has 0.4.3 and 0.4.1, and the course teaches the 0.4.x workflow.** Student pages gain short sections: ⇧⌘N (Lesson 1.1), the shared edit keys and the Unsaved changes list (1.2), New Layer from Selection (2.3), Save as Formation and Blocking (2.5), a key that fires a hit (2.6), cues to sub-cues and back (2.7), ⌘G and the Ungrouped list (3.4), notes on the cue sheet, In this song and copying a cue list (3.8).

### Changed

- **Renumber Song… and Renumber This Level… name the cues.** Each line of the dialog reads *old → new  Name* (1.0.5 → 1.0.2  Verse Lift), a sub-cue is indented under its cue with ↳, and a cue whose number stays is not listed, so the list is exactly what changes. The OSC / MSC confirmation lists the same lines.
- **Answer "Still at *venue*?" from the pad.** When Menu begins a focus-call cue's calls and the laptop asks "Still at Lincoln HS?", hold **A** (Cross) for a second to say yes, same room: the person on stage need not walk back to the laptop. A tap does nothing; another room is still answered on the laptop or by voice. The voice and the dialog say so (board Q230, reversing Q129's laptop-only answer).
- **Focus target page: up is upstage.** On the target page the stick, arrow keys and the web pad moved the target downstage when pushed up (the help already said upstage). Up now moves it away from front of house, upstage, the same as the follow spot's stick; right is still toward stage left. The target page does not use a follow-spot operator's facing; it is always as seen from front of house.
- **The programmer strip is in the Show Tree too (Q228).** Build's top-bar tools (Highlight, Flash, Park ▾, Move in Black ▾, Beat ▾, Tap, Save Positions, More ▾) are now one widget that Build and the Show Tree both have, a row under the Show Tree's toolbar. Both act on the programmer selection and the same state (park, highlight, move in black, the beat). In the Show Tree, Snapshot works when a scene is open in the docked Workbench. The joystick's axes auto-bind whenever a strip shows, not only when Build shows.
- **Build is hidden in the qlcconsole view.** View ▸ Workspace ▸ qlcconsole shows seven tabs: Connections, Fixtures, Lighting Studio, Show Tree, Virtual Console, Simple Desk, Run (⇧⌘1 … ⇧⌘7, so the Show Tree is now ⇧⌘4 and Run ⇧⌘7). Build stays in Everything with its numbers there; **Window ▸ Build** from the qlcconsole view switches to Everything and says so.
- **What used to open in Build opens in the Show Tree in the qlcconsole view.** Opening a function from anywhere docks the Workbench there (↩ Show Tree puts the page back); opening or editing a palette (effect palettes too) and Show Review's palette fix select it in the Library and open it in the Look Editor; "show effects" goes to the Library's Effects. In Everything they still go to Build. The effect designer's Make a Layer item is now **Into a Scene…**.
- **Move in black treats a closed shutter like a dimmer at zero.** A light is dark when its master dimmer is down or every shutter that can close is closed, as the fixture definition says (a ShutterClose capability, or one named "Closed" / "Shutter closed" / "Blackout"). A spot with its dimmer up behind a closed shutter used to count as lit: it wasn't pre-set and moved on stage at the GO. Now it is pre-set with its shutter left closed, and let go when the cue opens it. A light with a shutter and no dimmer is moved in black the same way. A next cue that leaves the shutter closed doesn't light it (and a mark waiting for it dangles). Dark by the dimmer, the next cue's shutter is still pre-set with the rest.
- **Operate keeps the screen awake by default,** so the console doesn't sleep or lock mid-show (macOS and Windows). Turn it off in Settings ▸ Performance.

### Fixed

- **Switching to Operate after a chaser left Build could freeze or crash the app.** With a chaser open in Build's Workbench (its step table on the overview), deleting the chaser or opening another show left that step table behind, still holding the chaser. The next switch to Operate tried to stop the chaser that was gone: the app hung or quit. The step table now goes with the chaser.
- **Opening a show while another one was playing could crash.** With a Show Tree cue open in the Workbench and previewing, File ▸ Open of another show could crash the app as the new show came up: the closing show started its cue again just before its functions were deleted, and the timer then ran a deleted one. The closing show no longer starts its preview again, and nothing of a closed show is left for the timer to run.
- **Pad Run says what the pad is doing, on the screen.** With the controller in the Run role the footer now has a **Pad: Run** chip (**Pad: ARMED** in orange while LB / L1 is held, **Pad: Walk** while walking), beside the follow spot's ◎ Follow chip, so the footer no longer shows only the follow spot. A press the pad cannot act on is shown there for a few seconds (*Hold LB to arm.*, *GO: nothing to play.*): with feedback set to lights only it was not said anywhere, and the pad seemed dead. While a tool started on the laptop has the controller (Quick Focus, Venue Focus, Focus This Cue), the Run tab's button and the chip name it (**Pad: Venue Focus**) instead of reading **Pad: Run** while every press goes to the tool. Hover the footer's Pad chip for the button map, a table in the names of the pad you hold (Cross / L1 or A / LB). While the arm is held a frame in the armed colour runs round the whole Run tab (gone the moment it is let go), the cue-list triggers say which list they stepped to (**Pad: Run · List: Pre-show**), a press that needs the arm says so beside the role instead of in place of it, and **Pad: Walk** says how to get back (**· Menu to go back**).
- **The Rig Overview stays on screen when you click into another app (Mac).** It vanished whenever qlcconsole was not the app in front, as when you click into a controller test page beside it. The Speed Masters and "Why is this on?" panels stay up too, as Quick Focus and Focus This Cue already did.
- **Follow spot: setting the operator's facing from the pad shows on the screen.** Holding the left stick click (L3 / LS) only spoke, so with the voice off or the feedback set to lights nothing seemed to happen. The footer and the Followspot effect's line now say *setting the facing: push toward centre stage, let go of L3* while you hold it, then *Facing 285°*. A push in the way they already face says *Facing 270°, as it was*, and a push too small says *Facing unchanged*. On a narrow window the footer's Follow chip now shortens instead of disappearing: the pad's name, where the operator stands and the names of the lights and subject go first, and what the pad just did stays (*◎ Follow · Facing 300°*). The whole line is in its tooltip.
- **Rig Overview: the Operator views show whose operator they are, and keep it while the pad sleeps.** A pad asleep or unplugged fell back to front of house, so **Operator plan** showed a plain plan and **Operator** a front view. It now keeps that pad's operator: the Operator row says *DualSense (not connected)*, and both views draw the operator where they stand (*spot op · SL tower*) with a caption, *Operator: SL tower, facing 270° · DualSense in Main Hall*. When no operator has been set, the caption says where to set one.
- **Move in black now works when the next cue waits for GO.** While a Show Tree cue holds for GO, a dark mover the next cue will light is now sent to its next position after the lead time; before, a cue waiting for GO read as one about to fire, so nothing was moved in black for it.
- **Everything view: the tab strip keeps words at 1024 wide.** When the short names were a few pixels too wide, the strip dropped to bare icons; it now tightens the tab padding first, so the short names (I/O, Studio, Console, Desk, Tree) stay and no tab needs a scroll arrow.
- **The footer's venue chip says what a click does.** With no venue it read *Venue: none*, like a status; it now reads *Set Venue…* (a click opens the venue menu as before). It is kept in view, not hidden, because Getting Started and Lesson 3.6 send you to it.
- **Show Tree hints are not cut off at 1024 wide.** A long hint ("1.0.0 is the first cue: there is no cue before it to go under…") wraps onto a second line instead of running past the edge.
- **The plot turn no longer turns the front and side views upside down.** The footer's turn button (⟳) applies to the plan (2D — Top) only; 2D — Front and Side always draw upright, the button is greyed there and says why, and your saved turn comes back with the plan. The button is lit while the plan is turned off 0°, and right-click ▸ **Reset to 0°** puts it back.
- **Help ▸ What's New is current.** It was still headed "0.4.0 (unreleased)"; 0.4.0 now has its month, and a 0.4.4 section lists this release's changes.
- **The test gate keeps its Mac awake.** A pool host running a gate unattended went into maintenance sleep every few seconds, and the timing tests that straddled a nap failed (PixelBoxes, SpeedMasters, WebAccess, VCButton on newaudio). The gate now holds `caffeinate` for its length, and those four tests wait on what they check instead of a fixed time. A hostile case that times out now shows the child's last lines.

### Known issues

- **The Windows installer is not code-signed**, so Windows SmartScreen
  warns on first run (More info ▸ Run anyway).
- **RGB colour effects** (Rainbow, Color Spread and the like) don't run on
  colour-wheel or CMY movers, so the effect picker doesn't offer them for
  such groups.
- **On macOS, Activity Monitor's Real Memory can climb during a long
  on-screen session** (about 50 MB an hour). It is memory the app has freed
  and macOS still counts: in a 7-hour soak the app's own memory and its
  footprint stayed flat.
- **Not yet tried on real hardware:** the Steam Deck's new Blind / Solo
  buttons and the pad's hold-A answer (a Deck checklist is in
  [gamepad-remote.md](docs/features/gamepad-remote.md#hardware-checklist)),
  the DualSense adaptive triggers and touchpad swipes, encoder presets on a
  real encoder controller, the Stream Deck + in a real Companion, and a
  third-party "Edge" pad's back buttons.
- **A follow spot on a head in an 8-bit mode moves in its DMX steps.** Use
  the head's 16-bit mode for a follow spot.
- **Free-fly follow spot (no Aim look) is not turned by the operator's
  facing**; only aimed spots are.
- **Hold at the end of a WLED effect can't freeze over Art-Net or E1.31.**
  It freezes a WLED connected as Network (WLED); over Art-Net or E1.31 the
  effect keeps running, and the At the end row says so.

### Tooling

## [0.4.3] - 2026-11-10

qlcconsole 0.4.3 is a stable release after 0.4.1. 0.4.2 was built but never
published, so everything in it ships here, together with a fix for a freeze
when a playing scene is deleted. The changes you will notice first: a follow
spot is framed from the person's height (Head & Shoulders, Waist Up, Full
Body) and opened or closed live from the D-pad, with its own top speed and a
fine stick; the plot's trusses, pipes, walls and platforms stretch and turn by
hand; a layer's Spread / Grouping / Cross rows can be kept with **Save as
Formation…**; the Show Tree's Library has an "In this song" section; effect
rows read as names, not sentences; Ctrl/⌘+G makes a group at once; WLEDs are
found on the network and patched with a right-click; and the Lighting Studio
editors and dialogs fit a 1024 x 640 laptop. Deleting a playing scene whose look held the only running
effect no longer freezes the app, and the course gains Level 3 lessons. Like
0.4.1, it is built on QLC+ 4.14.4, and a .qxw saved here is still checked
against QLC+ 4.14.4 itself.

### New

- **A follow spot's size, live from the pad, and framed from the person's height.** The Followspot effect has a **Framing** -- **Head & Shoulders**, **Waist Up**, **Full Body** or **Custom** (the **Width on Subject**, which was Size on Subject) -- sized from the followed Person's Height, each head from its own throw, steepness and lens, and aimed so the top of the beam stays just over the head (a Custom width aims that way too); **Framing Size** makes it looser or tighter. While it plays, **D-pad Right and Left** open and close the beam a step at a time -- the Framing Size, the Width on Subject, or the beam angle with no size -- never past the lenses (*· Width 9' (widest)*); the footer says it in **Settings → Units**. **Save Positions** keeps it in the look (Workbench or running cue), as one undo step, the Framing kept (*Saved: Waist Up at 110%*). Rows the Framing decides are greyed with the reason, and the Followspot editor now fits its pane at 1024 and 1280 wide (rows wrap under their names). See [How big: framing and the iris](docs/features/stage-targets.md#how-big-framing-and-the-iris).
- **Plot handles: pipes, and a line's end swings.** A free electric
  (horizontal pipe) gets end handles and the knob, as a truss has. Drag the
  end of a truss, pipe or wall and that end goes where you put it while the
  other stays, so it lengthens and turns at once; it stays straight within
  3° of its line, catches another line's end or a deck's corner nearby,
  Shift keeps it to 15°, otherwise it lands on the Snap grid; Alt/⌥ on any
  handle goes free of every snap. A hover over a handle says what it does.
  The readout gives the length in Settings' unit and the angle; one drag is
  one undo, and the lights on it keep their place from the end that stayed.
  A locked object you select shows its outline in red and what holds it
  instead of handles. See
  [Stretch and turn by hand](docs/features/lighting-studio.md#stretch-and-turn-by-hand).
- **Effect parameters read as names, not sentences.** In the Show Tree's effect rows (and the Look Editor) a Follow Spot row says **Follow Mode: Hold Last Position** (not "On scene change: hold the last beam position, or snap to the bound followTarget"); the full sentence is the tooltip. Scripts can give a parameter a `label` and its list a `valueLabels`; a long label or value wraps instead of running off the edge. A test guards every bundled effect (UX-77).
- **The Library has an "In this song" section.** Above "In this cue list": what the song the selected cue is in uses, most used first (*Towers ×6*), to keep a song's context; it follows the selection to the next song.
- **Ctrl/⌘+G groups at once.** No name prompt: the group is made as "Group 3" and its name is ready to type over in Plot layers. **Snapping is the same everywhere**: a bar's rotation knob snaps to 15° by default and **Alt/⌥** frees it. In Plot layers the plot's folders are now called **groups**.
- **Save as Formation…** A layer's (or a cue's) own Spread / Grouping / Cross rows can be kept as a Formation palette: the row's **⋯**
  or the cue's **Line ⋯ ▸ Formation** asks a name (suggested from the values, e.g. *Pairs crossed*), makes the palette with exactly
  the rows that are set, links the layer to it and clears its own rows, in one undo step. Typed: `Towers formation save "Pairs crossed"`.
  Greyed when no row is set. See [Formation palettes](docs/features/show-tree.md#formation-palettes).
- **⇧⌘N (New here) works in Build ▸ Palettes and the Lighting Studio.** Palettes: a new palette of the kind you are on, in the folder you are on, open in the Workbench with its name ready to type (*New Gobo Palette in Act 1*). Lighting Studio: a Target Position at the pointer with its Aim palette, selected and ready to name. Same Edit ▸ New item and key, one undo step each.
- **Name the gobo you loaded.** Load your own glass in a light (the moon in AT-2 3's slot 3) and name it in
  **Gobo Wheels…** (**Name…**, a picture optional): that light's slot is called "Moon" in the Look Editor, the channel
  console and the gobo look's lines, and a Gobo look named "Moon" finds it in whichever slot each light carries it.
  Gobo Wheels… now opens on several lights of one kind at once, or a fixture group (one undo step; greyed, with the
  reason, when their wheels differ). Show Review **FIX-19** names the lights in a "Moon" look that have no moon loaded.
  See [Gobos and prisms](docs/features/lighting-studio.md).
- **The footer names fixtures cues use that have no address.** "2 fixtures in cues have no address", **Patch…** opens them; a staged fixture nothing uses no longer nags (the Show Review still notes it).
- **A fixture in no group is in the Show Tree's Library.** Under All, **Ungrouped** lists the patched ones (a WLED just added, a spare; a fixture still in the inventory is not listed), found by
  name or model in the filter; drag one onto a cue for a layer on just that fixture.
  It leaves the list once it joins a group.
- **Each WLED palette shows its colours.** An effect's palette is still picked by name, but every name now has a strip
  of the colours it would use, in the list and on the closed box. The strips are the device's own (read once when it first
  answers, kept by its hardware address, so they work with it off), else WLED's built-in palettes; Color 1, Colors 1&2 and
  the like follow the look's colours 1-3. See [WLED effects](docs/features/build.md#wled-effects).
- **WLEDs found on the network, patched with a right-click.** WLEDs
  announce themselves (mDNS); the ones the show doesn't have are greyed in
  the Fixture Manager's Inventory ("Staff L — WLED (172.18.2.100) · 50
  LEDs"). Right-click ▸ **Patch** makes the WLED fixture, named from the
  device, with its IP, LED count and a universe of its own (one undo). A
  WLED that comes back at a new IP is found by its hardware address: "WLED
  Test is now at .105", **Follow It**. Then **Set Up WLED** offers once to
  give the device the fixture's name, stop WLED sync with other WLEDs, keep
  it dark at power-on and set its brightness limit from Max draw and the
  new **LED supply** voltage (5 V until you change it; left alone if you set it to Not known); a batch
  asks once for all of them; only
  those settings are written, read back, and a drift later is a Fix on
  Device finding (UX-76).
- **A WLED patched as its LEDs.** With a WLED definition and Connection
  **Network (ArtNet/sACN)**, Add Fixture offers **Pixels (Multi RGB)** and
  **Pixels (Multi RGBW)**: one head per LED, the count read from the device
  (or typed), so pixel effects, RGB Matrix and the pixel paths (Wand,
  Sprinkle loops, Free string) run on every LED on the master timer. Over 170
  LEDs (128 RGBW) it spans consecutive universes the way WLED does, and gets
  its own run of Art-Net universes sent to its IP. **Fix on Device…** sets the
  WLED to Multi RGB/RGBW, its universe and address, streams on, every segment,
  full brightness and a 2.5 s timeout; the footer finds one whose universes
  don't reach it, and the same device added both ways is said, never flipped.
- **Build's Workbench points to where a look is recorded.** Under Play, one
  quiet grey line, **Record it as a cue in the Show Tree ▸**, shows while a
  look with something in it is loaded (a scene with levels or looks, or any
  other function; never an empty scene, never a cue, which has Record beside
  it). The link brings up the Show Tree with a cue selected and Record
  focused (UX-61, flow F-04).
- **A Formation dropped on selected cues sets them all.** Drop it on one of several selected cues in the Show Tree: every one takes it, as one undo, as Blocking already did.
- **Blocking in the Library.** The Show Tree's Library lists **Blocking** (Default and each saved set) under All: drag one onto a cue, or onto the selected cues, and it uses it from there on, exactly as the cue page's Blocking does. See [Blocking](docs/features/show-tree.md#blocking).
- **Stretch and turn stage features by hand.** Select a platform, a truss or
  a piece of scenery on the plot (Top) and it has a box at each end and side
  to stretch it and a knob to turn it; a group picked together turns as one.
  A dashed outline shows what it will become and the readout gives its size
  in Settings' unit or its angle; stretches go in Snap steps and turns in
  15° (Alt/⌥ for free); one drag is one undo. The handles are only there
  while nothing holds it: its own lock, its group's, its layer's and the
  plot's each take them away. A cyc stretches only.
- **Group ▸ on the plot, on every object and in the Studio.** Right-click ▸
  **Group ▸ New Group…** (Ctrl/⌘+G, asks a name), any group already on that
  layer to add the selection to, or **Remove from Group**; Ungroup still
  dissolves a whole group. One undo each; a locked group, layer or plot
  greys what it stops and says why. It replaces **Group Selected**, **New
  Folder from Selection…** and **Remove from Folder**.
- **Free string (anchors): a fairy string laid anywhere.** A new **Pixel
  path** for any pixel fixture, no fountain needed: **Add Anchor**, then
  click on the plan where the string starts, each place it is tied and
  where it ends. Its LEDs follow the line through the anchors by the
  **String length** (heights too); drag an anchor to move it, right-click
  one to **Pin LED Here…**, **Reverse This Span**, insert or delete it, or
  set exact values in **Edit Anchors…** (in Settings' units). **Write
  Segments…** makes a WLED's segments its spans, one anchor to the next,
  each reversed as its anchor says.
- **Write Segments… and a WLED's LED count, from the show.** A sprinkle-loop
  string's **Write Segments…** (beside Read Segments) makes the WLED's
  segments its spans: one a span, every second reversed, the LEDs between
  them dark, read back afterwards ("Wrote 16 segments to WLED
  (172.18.2.100)"). **Fix on Device…** finds a WLED that drives a different
  number of LEDs than its fixture has and sets it, asked on its own with a
  warning. Both ask first, show they are working, and are refused in a
  Teaching show that holds real output. No need for the WLED's own web page.
- **The follow spot's speed on the stage, a fine stick and a speed step.**
  The Followspot effect has **Top Speed** (how fast the subject moves at
  full stick, in Settings ▸ Units: 6 ft/s, a brisk walk, by default),
  **Fine Stick** (the right stick moves it at a share of that, 20% by
  default, and adds to the left) and **Response Curve** (fine near the
  centre, Top Speed only at full throw). **D-pad Up / Down** step the speed
  ×0.25 … ×2 while it plays, and the footer's Follow chip says *Speed ×1.5*.
  Effect parameter rows in the Look editor are Title Case.
- **Free Spin: a movement effect for heads that rotate endlessly on pan or
  tilt.** Set Axis, Speed (the head's slowest to fastest, or RPM where its
  definition gives them), Direction (clockwise, counter-clockwise,
  alternate fixtures, or bounce every N seconds), Stagger, Fade In and what
  it does when it stops (hold, or return to the look's position) -- no more
  raw DMX values in the rotation band of a pan channel. Each fixture gets
  its own value from its definition; heads with no free rotation are left
  to the look, and the effect picker lists it only when one of yours can.
- **Wands wound with a fairy string.** A wand's properties gain **String
  length** (how long the lit string is), **Staff diameter** and **First LED
  at** (Top or Bottom). Auto turns now come from the real string: 50 LEDs on
  16 ft round a 5 ft staff shows about 58 turns, not half a turn. The Turns
  field shows the number Auto worked out.
- **Sprinkle loops, a pixel path for a fairy string over a fountain's
  gap**: back and forth between the inner and outer wall tops at each
  point, drooping in between, then along the wall to the next point.
  Points and Spans per point lay it out evenly; **Edit Spans…** takes a
  table of which LEDs make each span and where it hangs; **Read Segments**
  makes the spans from a WLED's own segments. Help: Lighting Studio ▸
  Sprinkle loops, with how to set up the WLED's segments.
- **A computer key can fire a hit, a cue, a cue list or a scene.** Learn
  Trigger… now also learns a key on the keyboard, with its modifiers
  ("Key · F5"), with the same press modes as a MIDI control, listed in the
  Control Map and saved with the show. A key fires in Operate, and in
  Design while what it fires is armed: in the Run tab's cue list, or
  selected in the Show Tree. Never while a text field, the command line or
  an editor has the keyboard; keys the app or a Virtual Console widget
  already uses are refused, saying why.
- Show Tree: a cue list whose show has no Numbering yet now says so on its own
  page, beside + Section: "Its cue numbers look like Show.Part.Iteration. Use
  it", or where to set Numbering when nothing looks like a scheme. + Section is
  greyed, with the reason, until a scheme is set.

### Changed

- **A par in a fountain's gap washes the inner wall**: dropped between the
  outer and inner wall, a fixed light is aimed at the nearest point of the
  inner wall, half way up, instead of up at the flame, and no longer
  colours the silk. Inside the inner wall it still uplights the flame.

### Fixed

- **Deleting a playing scene no longer freezes the app.** Deleting a playing scene whose look held the only running JS effect froze the UI and DMX output; it now stops cleanly.
- **Words gate reads every button and action text.** The menu-words test now also catches texts set on any declared button or action (not just `...Btn` names) and on stack buttons; it found three off-canon labels, now Title Case: **Lock Item** / **Unlock Item** (Show Manager), **… — Would Loop** and **… — In Its Own Window** (menu lines).
- **Screen-walk leftovers.** Add Fixture's model column takes the width the Source column doesn't need, so "Generic RGBW" is no longer cut short; the Build bar's reply wraps under the line instead of widening the window.
- **The footer keeps what it shows whole at 1024.** Fitting the footer now counts the room a squeezed chip's spacing takes, so the readiness chip ("No outputs: preview only · 1 to check") is no longer cut at the smallest window with the Follow chip on; the Grand Master steps aside first, as its lower place in the footer's order says.
- **The Workbench editor pane narrows again.** A scene's Looks list asked for more room than its names and fades need, so the editor pane could not be dragged narrower (Windows: past its limit). It now asks for fourteen characters of name beside the fades and no more; the fade columns are headed **In** and **Out**.
- **The ruler's corner follows Settings ▸ Units.** It said "(m)" on a metre
  grid with feet chosen; now it names your unit when a grid square is one of
  it, and otherwise what a square is in your unit ("SR | SL (1 = 3' 3 3/8")").
- **The plot's pointer readout is whole in a narrow window.** It sits at the
  right of the footer, outside the part that scrolls, and is as wide as its
  longest reading in feet and inches (it was cut to "Y: 8' 3"). Where the
  footer has no room for it beside View and the turn button (a 1024-wide
  window), it takes a line of its own under them, so they stay whole.
- **Fits a 1024 x 640 laptop.** The Lighting Studio editors (Tower, Truss, Platform, Pipe) no longer run off the bottom of the screen: their two side columns scroll and **OK / Cancel** stay in view; so do Preferences, the Connection editor, Head types and the Studio group editor, and the Patch dialog's Place row takes two lines. In the editors nothing is cut any more: **Profile… / Measure… / Copy to Same Fixtures…** sit under the Max draw box, a tower's **On sides** boxes are two by two, its Faces and a truss's Sock put *from / to* on a line of their own, the Collision boxes read **Solid (no overlap)** and **Stackable (sits on top)** (the rest in their tooltips), and the plot's *stage right* / *stage left* labels move clear of the "max" height and the dimensions. Every **+ Effect ▾**-style button (a menu that opens on a click) now has room for its arrow beside the text, app-wide, and so does the main bar's **Stop All** (hold for its fade menu); Build's **Save Positions** now sits before **More**, so at 1024 wide it stays on the bar and More folds into » first. The Effects navigator's filter keeps room to read **Filter…**, the speed masters' beat lights show as soon as the panel opens, and a tower's new-shelf height shows its whole value. In the new scrolling columns the mouse wheel scrolls, also over a number box or a choice: only the one you are typing in takes the wheel. Scene group looks keeps room for a look's name, and the Show Tree gives an empty info column's room to the names until you set its width by hand (a layer no longer reads "Tow…" at 1024 wide). `layoutsanity_test` checks each of these (UX-34, UX-36).
- The Patch dialog's Mode and Universe columns fit their longest name: a mode like "Effect (15ch)" was cut to "Effect (15ch".
- The Eos import's Special circuits page shows its whole explanation, wrapped, instead of cutting it off mid-sentence.
- **A rare AI Assist crash.** Ollama answering the unload after AI Assist had been closed could crash the app.
- **A turned plot reads right.** Turned 90°, 180° or 270°, the Lighting Studio plot keeps every label level and at the targets' size: a blocking's "(Default)" names no longer lie on their side at three times the size, the fixture-count bubbles' numbers, a shape handle's readout, the stairs' "UP", a free string's LED numbers and the light-footprint names stay upright, and the revealed-fixture tags stay a column. The follow spot's ring, lines and "following ·" label stay on the subject (they were left where the unturned plot had them, off the stage), in a blocking too.
- **Running the tests no longer switches the app to metres.** Engine test programs wrote Settings ▸ Units (and any other setting) into the real preferences on every Mac that ran the gate; they now keep their own, as the UI tests do. If target heights still read "m", set Settings ▸ Units back to feet and inches once.
- **A locked stand's boom no longer shows a resize dot.** The dot on a
  boom's top in a stand's editor is drawn only while it can be dragged:
  not with the editor, the boom, its stand, its layer or the plot locked.
- **The footer stays steady (UX-74).** The Load chip no longer flips
  amber/green every half second on a busy machine (amber from 60 %, back
  below 50 %; red from 100 %, back below 90 %; a "stall" word stays 2 s)
  and has room for its stall text. The Next cue shortens a long name to a
  share of the window (the tooltip has all of it) instead of pushing the
  rig-network warning out. Ready / Not ready, rig network, Review, Timeline
  and the Workbench's "On the rig" line restyle only when they change. An
  autosave keeps "Unsaved changes" (the hover says when it autosaved)
  instead of turning it over and back on the next edit.
- **Plot layers' collapse arrows and layer icons read right.** The ▾ / ▸
  button on each layer and the truss, mic stand, tower, hanger, power,
  network, target, stage and rigid-body icons were UTF-8 bytes in a
  QStringLiteral, which Qt reads as Latin-1: "â–¾" and the like. A test now
  fails on such text in the main window and on such a literal in the source.
- **A jump that only looks keeps your cue playing.** Show Status "Show",
  the Review plot / fixtures / power lines, Why is this on, the footer
  Not ready / No outputs chips and Unsaved Changes' fixture and function
  rows no longer stop the Show Tree or Workbench preview as they leave the
  tab: you see the cue you are building where the jump took you. Opening a
  scene from Used By still hands the preview to Build's Workbench.
- **Stop all leaves nothing running (UX-70).** It stopped the functions
  but every non-intensity channel kept its last value: a fog machine kept
  pumping, gobos and WLED effects stayed. Stop all (the button, ⌘⇧Esc, a
  Virtual Console Stop All button) now also puts every fixture at rest:
  fog and haze off, each channel at its default, but pan and tilt stay
  where they are (a default of 0 would swing every head). After Fade and
  stop, once the fade is over.
- **Identify and Reset put the channel back.** The test dialog's buttons
  (and the right-click Reset) left the fixture in identify or resetting
  until a scene set that channel. They hold the value about 3 s, then
  restore what was there.
- **Move in black lets go when its cue is skipped.** A light moved in
  black for a cue you jumped past kept that cue's position and gobo, and a
  later level-only cue showed a look that never played. It goes back to
  what it had.
- **Locate flashes every dimmer, and never fires smoke or a laser
  (UX-72).** A dimmer pack or a bar with a dimmer per head flashed only its
  first channel. A hazer or fogger (its level is its output) was flashed,
  filling the room. Now every dimmer flashes; hazers, foggers, fans and
  lasers are left alone and Locate is greyed for them with the reason; a
  strobe light flashes at a quarter of the Locate level.
- **Speed masters reach WLED effects, EFX and RGB Matrix (UX-68).** A
  WLED effect on the device ignored Own speed and its speed master; an EFX
  or RGB Matrix in a collection or chase ignored the collection's or
  chase's Speed. Both now run at the master's tempo (as made at 120 BPM)
  or, for a WLED, at the look's Own speed.
- **Words and F1 from the screen walker's first full run.** The Aim & Mount
  and Position & Orientation boxes no longer show an underlined space for
  the &; "..." is the single "…" on the patch list's, cue sheet's and
  network report's Save buttons, the Fixtures menu and the speed-master
  Inputs button; Stop All, Collapse All, Expand All, Start Venue Focus,
  Save Calls and Back to the Cue are Title Case; the Run tab's tooltip says
  Focus This Cue, not Refine. F1 opens a page from 20 more dialogs
  (Settings, About, Show readiness, Add Fixture, Palettes, Power
  Distribution and others). Remove PIN, Use This Computer's for All
  Compatible, a cue's Rename… for its blocking, Move Up and Down in the
  Show Tree and Show readiness's Fix… say why they are greyed. The Library's
  "Functions (played as they are)" row is "Functions", with the rest in its
  tooltip.
- **A WLED snaps with the stage (UX-73).** On a snap cue a WLED on its
  own API lagged the DMX fixtures by about 150 to 340 ms: it waited for a
  100 ms send tick, then glided. A change now goes when the engine writes
  it (a burst in one frame is one request, one in flight per device),
  steps with no transition, fades as the show's own steps. On the office
  WLED the POST now leaves 23 ms after the Art-Net bytes reach the Pi
  (was 62 to 105 ms). A held look still sends nothing.
- **Move in black presets a dark WLED.** Its next look's effect, speed,
  palette and colours come from the WLED look, which Move in black never
  saw. They are now sent while it is dark, even when the cue it is dark in
  sets it Solid, so the GO is just its brightness. Only what changed is
  sent to a WLED.
- **Locate shows on a WLED.** Locate on a WLED in Effect mode that was
  playing a device effect (Fireworks Starburst, say) changed nothing you
  could see: the look's effect settings were written over Locate's, and the
  device went on running its effect. Locate now goes over everything that
  plays, sets the WLED to Solid in the Locate colour at the Locate level
  (white, full by default), dark between flashes, each flash sent at once
  rather than with WLED's transition, over WLED's API or Art-Net/sACN
  alike; afterwards the look comes back, or the device is left as it was.
  Locate's colour is now its own on every fixture, not mixed with the
  look's. A finished Locate no longer leaves a timer running.
- **Locate from the Show Tree gives back the cue you are building.**
  Right-click ▸ Locate in the Show Tree (its Library, a layer, the tree)
  switched to the Lighting Studio tab, which stopped the Show Tree's
  preview: the cue on stage went dark under the flashes and stayed dark (a
  WLED's held Starburst in its new colour came back black). Locate now
  flashes from where you asked, on the page you are on, and afterwards
  everything is as it was (UX-72).
- **A duplicated cue no longer shares its one-off values with the
  original.** Duplicate (⌘D), Copy / Paste of cues, layers, hits, lists and
  productions, and Unlink here kept the copy pointing at the original's
  one-off colours, levels and effects, so an edit to a layer in one cue
  showed in both, released or not, with nothing saying they were linked.
  Each copy now gets its own one-offs in the same undo step; named palettes
  stay shared and reusable layers and cues stay linked, as before. A show
  saved with such a shared one-off is put right when it opens: the first
  cue keeps it, every other cue gets its own copy.
- **Detach, Duplicate and Import make copies of their own** (UX-69).
  Detach to Plain Scene kept the cue's one-off values (and ones tracked in
  from earlier cues) shared with the tree, and Detach to Plain Chaser made
  a one-off another list still played into a palette both used, so an edit
  to either showed in the other. Functions ▸ Duplicate of a Show Tree
  cue's scene, collection or chaser made a copy that shared the cue's
  one-offs and functions, and one of a hidden scene came out hidden. Build's
  Duplicate of a Sequence shared its bound scene. File ▸ Import left a
  Sequence on the wrong scene, an effect on the wrong palettes, an aim on
  the wrong target, and dropped a scene's groups and what each look left
  out. Each copy now has its own; a duplicate of a cue's function is a
  plain function you can see.
- **Adding an Art-Net or sACN network fixture reaches it (UX-67).** Add
  Fixture with **Network (ArtNet/sACN)** and an IP left the fixture on the
  dialog's universe even when that universe was unicast to another node, so
  nothing reached it. Now, when the universe doesn't reach the IP, the
  dialog says so and the fixture goes on the universe already sent to that
  IP, or one of its own sent there, at the address typed (one undo). sACN
  is really unicast now: the planner set "outputIP", which E1.31 never
  reads, so it kept multicasting while saying "unicast"; it now turns
  multicast off and sets the receiver's IP. An Art-Net node already heard
  is sent on a port it listens to. Two new footer lines with one-click
  fixes: a network fixture on a universe that doesn't reach it (**Send to
  Its IP**), and a universe sent to an Art-Net node on a port it doesn't
  listen to (**Send on Its Port**). An OSC output with no target IP, and a
  DMX USB widget that stops taking data mid-session, now say so in the
  footer and in Connections instead of only in the log.
- **Adding a WLED reaches the WLED, in one go.** Add Fixture with
  **Network (WLED, JSON over Wi-Fi)** put the WLED on the universe the
  dialog showed (an Art-Net one, say), so its looks went to the Art-Net node
  and the WLED never changed. Now each WLED gets a universe of its own, sent
  to its IP through the WLED output, as it is added (a batch: one each; one
  undo); the dialog greys Universe and Address and says why. A show saved
  with a WLED on such a universe says so in the footer ("WLED Test is on
  U01-Office, which goes out as Art-Net: nothing reaches the WLED") with
  **Give It Its Own Universe**; Fixture Properties changing a fixture to
  WLED moves it the same way.
- **A WLED string isn't treated as a hung light.** Fixture Properties for a
  string of LEDs run by a WLED no longer offers a light's aim, tilt in yoke,
  beam, masking, orientation, face or facing diagram; it shows the string's
  connection, LEDs, length and pixel path. Values set before are kept. A
  WLED driving something that pans or tilts is aimed as before.
- **Saving no longer makes the footer jump.** "● Unsaved changes" turning
  into the much shorter "✓ Saved" moved the stage chip and handed the room
  it freed to a chip the footer had put away for lack of room, so on a save
  the Next cue appeared and the power chip vanished (or the reverse) -- and
  swapped back at the next edit. The Unsaved/Saved chip and the
  programmer's chip now keep the width of their widest wording, so a save
  changes their words and nothing else; and a squeezed chip of a fixed
  width is measured at that width, so the footer no longer flickers
  between showing and hiding it.
- **Runs: Once and At the end work on a WLED's own effects.** WLED's own
  effects (Fireworks Starburst and the rest of the WLED tab) looped on the
  device forever, whatever Runs said. Now the device runs the effect for the run's Length (Once is one run, not
  one burst), then **Release** lets go and the look's own values come
  back, and **Hold** freezes every segment on its frame (WLED's "frz") for
  a WLED connected as Network (WLED). Firing the cue again unfreezes it.
  Over Art-Net or E1.31 WLED can't freeze, so Hold keeps it running and the
  At the end row says so. The Lighting Studio shows the same frozen frame
  or released look. The WLED definitions name the freeze in their Effect
  Option channel.
- **A colour cue after a WLED effect shows the colour, solid.** A WLED's
  effect settings (effect, speed, intensity, palette, option) kept the
  last effect sent after its look let go, so a later cue that set only a
  colour played the old effect (a Fireworks Starburst) in the new colour.
  A look on a WLED now sets those to Solid underneath its own values, so
  a colour-only look is a solid colour and a released effect goes back to
  Solid. They change at once, not over the fade.
- **A WLED effect plays on every segment, not just the first.** A WLED
  split into segments (a fountain's string after **Write Segments…**, one
  segment a span) showed the show's effect on its first segment only; the
  rest kept what they had. The WLED output now reads the device's segments
  and sends the look to each one, and the effect's **Reverse** turns each
  segment round from its own way instead of setting them all one way, so
  every second span no longer loses its direction. Quitting, unpatching or
  crashing while Reverse plays no longer leaves the spans turned round for
  the next run: each segment is sent back its own way as the output
  closes, and the layout's ways are kept in the settings (from Write
  Segments…, or as first seen) for the next run to use. A WLED with one
  segment is driven as before.
- **A saved show's autosave is offered when you open the show.** After a
  crash, opening the show (File ▸ Open, the recent list, or `-o` at start)
  asks **Recover the autosave from** *time*? when its autosave is newer than
  the saved show: **Recover** opens the unsaved work under the show's own
  name (Save writes the show), **Open the Saved Show** keeps the autosave
  beside it as *Show*.qlcc.autosave-*date-time*, **Cancel** opens nothing.
  The autosave is never written over before you choose; before, only an
  untitled show's work was offered and the next autosave replaced the rest.
- A worn or uncalibrated controller stick that rests off the middle (a
  DualShock 4 at +0.12) no longer moves lights by itself: each stick's
  rest is learnt as the controller arrives and taken out of what it reads,
  full travel still reaching both ends; a stick left off the middle is said
  once in the notice line with **Centre Sticks** (also in the Controller
  Test window, which now shows each stick's reading, rest, deadzone and
  output, and on the pad as View + LS / Create + L3), and the rest is
  remembered per controller. The PlayStation profile's deadzone is 0.08,
  and a joystick with no profile gets 0.08.
- **Formation palettes have their own Library heading.** They were missing from the Library's Palettes list (no heading took them); they now sit under **Formation**, ready to drag onto a cue or a layer, and a Save as Formation… shows there at once.
- **The follow spot moves smoothly and the same speed both ways.** It used
  to move the subject on its own 20 ms timer while DMX went out on
  another, so about a quarter of the frames held still and a quarter
  jumped two steps (per-frame step spread 73%); it now moves once every
  DMX frame by the time that frame took (spread 0.6%), and eases in and
  out instead of starting and stopping in one step. A stick's reading
  was cut down rather than rounded, so a half push right read a step less
  than a half push left (and the follow spot ran about 2% slower that way);
  left and right now match. Free-fly (no Aim look) flew a whole pan range
  a second (513°/s at full stick); it now flies at Top Speed over the
  head's throw. A head in an 8-bit mode still moves in its DMX steps (use
  its 16-bit mode for a follow spot).
- **Pointing a head whose definition lists an endless-rotation channel
  after Pan no longer spins it** (Cameo Movo Beam 100, Ayrton Kyalami, Robe
  Robin Spikie, GLP Impression FR1 and others): the rotation channel had
  become the head's pan, so a position went into it.

### Course

- Course: Level 3 lessons 3.1 (DMX, universes and patching), 3.2 (fixtures and definitions) and 3.4 (building the rig), checked by the course test, with a Part 3 for the real rig; pictures for 3.1 to 3.4, 3.7 and 3.10.
- **The course shows no longer trip Show Review's MOV-08, and the course teaches the mark.** Lesson 1.3 now has a step that aims the AT-Spots in the Pose at level Out, and Lesson 2.5 one that does the same for the Truss-Spots in 1.0.6 Dance Break, so the movers turn in the dark before the Solo and Fan open them. The shipped shows are rebuilt from the lessons' steps (course test) and `showreviewshows_test` no longer expects MOV-08.

### Tooling

- **The course can't name a button the app doesn't have.** `tools/check-course-ui-names.py` (in the gate and CI, next to the
  doc-link check) reads the bold UI names and menu paths in every lesson (**File ▸ Open**, **Add Fixture…**), case and
  trailing "…" included, and fails on any with no matching string in the app, listing file:line and the nearest app string.
  Keys, show content and real-world names are in its commented allowlist; stale text found but not yet fixed is in two
  short lists in the script.
- **A crash in a test build without AI Assist.** The Build command bar is the same size with and without AI Assist built in; a program built without it (a test) wrote past it.
- The test suite no longer crashes, now and then, in the main bar's Blind
  test (SIGBUS, seen once on a GitHub macOS runner): the test listened to
  the timer and universe threads through a local object it destroyed while
  those threads could still be calling it. A test-only fault; the app
  itself never listened that way. A test program that crashes on macOS now
  prints the crashing thread's stack, so a one-off like this one says where.
- For testing: `make ux-walk` walks every tab, menu, dialog and right-click
  of a real show offscreen, in feet and in millimetres, and reports what
  breaks the UI rules (docs/dev/UX_WALKER.md). Not part of the app.
- For testing: the walker also drives ten core tasks step by step (number a
  show into songs, a key on a hit, a wand, recording a cue, GO, focus, units,
  sprinkle loops, autosave recovery) and reports each step whose control
  can't be found from the screen before it (`make ux-walk FLOWS=1`;
  docs/dev/UX_RULES.md, Flows). Not part of the app.

### Known issues

- **The Windows installer is not code-signed**, so Windows SmartScreen
  warns on first run (More info ▸ Run anyway).
- **RGB colour effects** (Rainbow, Color Spread and the like) don't run on
  colour-wheel or CMY movers, so the effect picker doesn't offer them for
  such groups.
- **On macOS a long on-screen session can grow memory slowly.** It has not
  been reproduced offscreen, where memory levels off with no leaks.
- **Not yet tried on real hardware:** the DualSense adaptive triggers and
  touchpad swipes, encoder presets on a real encoder controller, the Stream
  Deck + in a real Companion, and a third-party "Edge" pad's back buttons.
- **Crackle** pulses up to the look's level from a lower Rest level; it
  can't rise above the look.
- **A follow spot on a head in an 8-bit mode moves in its DMX steps.** Use
  the head's 16-bit mode for a follow spot.
- **Hold at the end of a WLED effect can't freeze over Art-Net or E1.31.**
  It freezes a WLED connected as Network (WLED); over Art-Net or E1.31 the
  effect keeps running, and the At the end row says so.

## [0.4.1] - 2026-11-06

qlcconsole 0.4.1 is a stable release that hardens 0.4.0: the follow spot,
the footer, aiming, the rig view and Show Review were fixed where they fell
short in testing, every course show is now reviewed by the test suite, and
a save that can't be written whole no longer costs you the show. The changes you will notice first:
every length follows Settings ▸ Units, in feet and inches by default; the
command line tells a typo from plain words and shows when it is asking AI
Assist; the effect picker lists only effects that run on your fixtures, and
an effect's rows in the Show Tree say what it runs on and where each
setting comes from. New are Release and Untrack, Duplicate / Copy / Paste
for cue lists and productions, notes beside the Show Tree, and a Steam Deck
or gamepad remote. Like 0.4.0, it is built on QLC+ 4.14.4, and a .qxw saved
here is still checked against QLC+ 4.14.4 itself.

### New

- **Release and Untrack: two words for ending a tracked layer**, the same
  in menus, tooltips, the T and R columns, help, the course glossary and
  the command line. **Release After This Cue**: the layer plays in this
  cue, then lets go. **Untrack From This Cue** (on a grey, carried-in
  row): the layer never reaches this cue -- the cue it is carried from gets
  the Release. One undo step each; with several grey rows selected they act
  on all of them; `untrack Towers` on the command line beside `release
  Towers`. A grey row's **T** now says how long it has tracked (**⤳ 3**,
  *Set in 1.1.1 Setup · tracking 3 cues · ends after 1.1.5* on hover), and
  its right-click **Go to 1.1.1 Setup** selects the cue that set it.
- **Notes beside the Show Tree.** A notes pane under the cue page follows
  the selection (a cue, layer, list, production or Library palette) and
  lists its notes newest first, each dated, signed with Your name, and
  open until ticked done. **Snapshot the View** keeps the Rig Overview's
  camera, a small picture and the cue on stage with the note; **Show Me**
  puts them back. Rows with notes show **✎** (orange while open).
  **All notes…** lists the whole show's notes with filters, jumps to the
  item, and prints or exports them (PDF or Markdown). A cue's existing note
  becomes its first entry, and Needs work now means "has an open note".
- **Duplicate, Copy and Paste for cue lists, productions and reusable
  cues** (**⌘C ⌘V ⌘D**), as for a cue: a deep copy (cues, sub-cues, layers,
  tracking, blocking, notes) named "Name (copy)", one undo step. A list
  pastes into another production, a production at the top level, a
  reusable cue into the Library. A copied list keeps using the same
  reusable layers and cues (shared, not copied).
- **An effect on a layer says what it runs on and where each setting comes
  from** (Show Tree layer page). Under each effect's row: **Runs on** (the
  groups, with *"2 of 4 fixtures (Pars have no pan/tilt)"* when some can't
  run it), **Moves**, its **Colours**, each setting with its value and its
  source (this cue's own, the effect palette's, the preset's, the script's
  default, tracked from an earlier cue) and **Runs**. A setting's ⋯ sets it
  here as this cue's own, one undo step. The cue page names the layers a
  cue-level effect runs on.
- **Steam Deck and gamepad remote.** A Steam Deck, phone or tablet works
  the console over Wi-Fi in its browser, with nothing installed. A new
  **focus remote** page (**/focus**) follows Focus mode or Venue focus on
  the console (sticks pan and tilt, coarse and fine; tap a call or a light
  to go to it and see it blink), and the **Run page** reads a game
  controller (hold LB, then A for GO), lists Show Status warnings and fits
  a 1280×800 screen held sideways. Both have a **controller test** panel and
  follow the phone's GO rules (Allow remote GO, the PIN, the account's
  level); a dropped Wi-Fi leaves no stick held. A Steam Deck's own
  controller and Steam's virtual pad are read in the Xbox layout. See
  [Steam Deck and gamepad remote](docs/features/gamepad-remote.md).
- **Bring Into This Cue and Start Here Instead on a grey layer.**
  Right-click a carried-in layer (tree or Workbench): **Bring Into This
  Cue** makes it this cue's own with exactly the values it carried, so
  every cue plays as before; **Start Here Instead** moves its start from
  the cue that sets it to this one (the tooltip and a confirm name the cues
  that lose it). Each is one undo step, and is refused, with the reason,
  where it could not keep the show the same.
- **Blocking: one look, wherever the people stand.** A cue's new
  **Blocking** (its page in the Show Tree) picks a named set of stage
  target places -- "Apron number" puts the front rank downstage -- and
  tracks to the cues after it. Every look aimed at a target follows: Aim
  looks, area cover, line spreads, the follow spot, the plan views, the rig
  view, Blind and Focus. In the Lighting Studio a **Blocking ▾** button and
  a banner say which blocking a drag moves, with a dashed ghost at the
  Default place. A blocking is an offset from Default, so a venue's
  corrections carry it. Show Review **BLK-01** says when a blocking puts a
  target out of reach. Older shows open with Default only.
- **Click "Unsaved changes" in the footer to see what changed** since the
  last save, newest first, with every edit of one cue or palette joined
  ("2 Chorus -- Colour, Dimmer (2 edits)"). A double-click goes to it;
  **Save** and **Undo last** are in the dialog. Settings and programmer
  values are counted as "Other changes", not itemised.
- **A footer chip says what is on the stage**: `● LIVE · Act 1 · 1.2
  Verse` while a cue list runs, *Stage: 1 Verse (Show Tree)* in Design
  (with *· Act 1 running* when a list plays underneath, and *Show Tree
  preview held* when GO takes the stage), `BLIND · stage holds 1.2 Verse`
  in the Blind view, `Stage: no cue list`, and the holds (Blackout,
  Teaching's output hold). Hover for the detail; click to jump to that cue.
  It replaces the Show Tree toolbar's "On the rig" line and the long Blind
  text.
- **Several selected: the right-click acts on all of them.** In the Show
  Tree the menu offers what acts on the whole selection and counts it
  (**Copy 2 Layers**, **Duplicate 3 Cues**, **Move 2 Cues Down**, **Delete
  3 Cues**); one-thing items such as Rename no longer quietly act on just
  the clicked row. **Duplicate N Palettes**, the Library's functions, Plot
  Layers' folders (**Lock N Folders**, **Dissolve N Folders**) and a
  truss's Studio (**Remove N Fixtures from Truss**) do the same.
- **A drop that does nothing says why.** Dragging onto the Show Tree or the
  Workbench's rows, the drop hint says why while you hover and keeps the
  reason after you let go (*"✕ Towers is already in layer Towers (⇧: a
  child layer on part of it)"*). A grey value or layer that ⌫ can't clear
  says it is carried in. On the plot, a fixture dragged in that is already
  placed is selected and the footer says so; ⌘V with nothing copied says
  so too. See [When a drop does nothing](docs/features/show-tree.md).
- **Show Review warnings have three states, shown on the cue.** Open is
  the amber **⚠ cyc**; **I Meant It** turns it green (**cyc ✓**; hover says
  who marked it, when, and the note); **Not a Problem…** (was Accept…)
  hides it, and the group that lists those is now called Not a Problem too.
  Hover a cue's mark, the footer Review chip or a Review row for the
  detail; right-click it to change state or open the layer, without the
  panel. The footer chip counts open warnings only. Who and when are saved
  with the show.
- **A light buried in a deck, or left on the floor beside its row on one.**
  A fixture whose body sits inside a deck with a solid top is an error in
  the footer ("UST-2 is inside Deck SR", Show Review **FIX-15**); a light on
  the floor while most of its row stands on a deck is a warning (**FIX-16**:
  "UST-2 is on the floor; UST-1, UST-3…UST-8 are on Deck USP1 (0.61 m)").
  Both offer **Sit on Top** and **Show** and are ringed on the plot. Lights
  clamped to a truss, pipe or tower, or a body that only touches, are not
  flagged.
- **A hit has its own icon**: a yellow lightning bolt on every hit row and
  on the **Hits** rows over them, in the dark and light themes. Its menu
  and undo steps say Hit (**Copy Hit**, **Duplicate Hit**, "Undo Delete
  hit").
- **Masking (tape) on any light, and a laser power class.** In Fixture
  Properties (or right-click ▸ **Masking…**) cut the beam or scan window off
  at the top, bottom, left and right, in degrees. The plot, Show Review
  (PWR-09 to PWR-12) and area coverage read it. A laser can carry a class
  (1, 2, 3R, 3B, 4): 1, 2 and 3R reaching the audience is a note, 3B and 4
  stay warnings. PWR-11 says how a laser's window crosses a no-light zone,
  at what height and how much tape clears it, with **Apply This Cut**.
- **Fountains: fire height, fixtures and a WLED set in them; wands.** A
  fountain's flame rises from its inner wall by its **Fire height** (3 ft).
  A fixture added inside a fountain is mounted in it and moves with it; the
  flame takes the colour of the lights on it. A pixel fixture (WLED) gets a
  **Pixel path** round a wall, the base or up the flame, drawn in live
  colours. A **Wand** winds the same LEDs round a 1.2 m staff, held by a
  performer or standing. See
  [Fountains](docs/features/lighting-studio.md#fountains),
  [Pixel paths](docs/features/lighting-studio.md#pixel-paths) and
  [Wand](docs/features/lighting-studio.md#wand).
- **Band instruments as stage targets.** Edit Target's **Subject** adds
  Keyboard, Grand piano, Upright piano, Equipment rack and Speaker on
  wheels beside Drum Kit, each at real size with its aim height, drawn as
  itself on the plot and in the Rig View; `]` / `[` turn them. Older builds
  read them as a plain mark.
- **Gobos show in the rig view when the definition has no pictures.** A gobo
  slot with a name ("3 Spots", "Zebra") but no usable picture draws a
  stand-in matched by name, shaking or turning where the slot says. **Gobo
  Wheels…** suggests a library picture and has **Fit Suggested Pictures**;
  Show Review notes it as **FIX-17**. A definition pointing into another
  install's Gobos folder finds the same file in this one.
- **Settings ▸ Performance checks this computer for steady 50 Hz DMX.** Per
  system (Linux and Raspberry Pi, macOS, Windows) it lists what helps the
  DMX timer -- real-time scheduling, CPU governor, Wi-Fi power saving, Low
  Power Mode, the power plan -- with its status and the command or steps;
  the app never runs anything that needs an administrator. In Operate the
  app runs at full speed (macOS: no App Nap or idle sleep; Windows: no
  EcoQoS throttling or idle sleep), and the footer says when something
  important is off. On Linux the timer takes real-time priority within a
  smaller rtprio limit instead of being refused.

### Changed

- **Every length follows Settings ▸ Units; feet and inches by default.**
  Feet and inches read like a tape measure, to the nearest 1/8" (`3' 11
  1/4"`), and any length field takes fractions, decimals or another unit
  (`11-1/4"`, `3/8"`, `12' 6"`, `3.8 m`). Every rig label, editor field,
  readout, report, CSV column, Show Review line and focus call does the
  same, never the grid's unit: among them the group frame editor, the patch
  plan's cable distance, the line-of-sight tooltip, Focus mode's step, Set
  Mounting Height…, the target editor and the follow spot's Person Height
  and Size On Subject (which showed raw centimetres).
- **The command line tells a typo from plain words.** A slip in a command
  or a show name (`towrs colour blu`, `relase Towers`, `dimer 50`) gets
  *Did you mean …?* and asks no one; a line that reads as language (*make
  the towers blue for the chorus*, *why is FOH 3 on*) goes to AI Assist
  without a `?`, also when it starts as a command. Before, any line the
  spell-check could bend was "corrected" instead of asked. Build's command
  bar does the same, and runs what the assistant proposes on the loaded
  scene. In Operate, plain words say *AI Assist takes plain words in Design
  mode only*.
- **The command line shows when AI Assist is working**: a spinner and
  *Asking AI Assist… Esc cancels* (with the seconds after two) until the
  answer, an error, the time limit or Esc; a click on the spinner cancels.
  The line stays usable, and a newer line replaces the question in flight.
- **The effect picker lists only effects that run on your fixtures.** Once a
  look has fixtures or groups, the picker (look editor and effect designer)
  offers WLED effects where there is a WLED device, position for pan/tilt
  heads, gobo for a gobo wheel, zoom/iris where they exist, matrix for a
  grid of heads, colour for colour mixing, intensity for dimmers. A mixed
  set says "Runs on 6 of 10 fixtures". **Show All Effects** lists the rest
  greyed with the reason; the effect a look already runs stays listed.
- **The same edit keys in every list.** **⌫**, **F2**, **⌘C / ⌘V**, **⌘D**
  and **⌘F** do the same thing in the Show Tree, Build's Palettes, Effects
  and Scenes, the Fixtures tab, Plot layers and the plot. New: ⌫ on the
  plot sends the selection back to the Inventory (one ⌘Z); ⌫ in the
  Fixtures tab deletes, asking first; ⌘D in the Fixtures tab makes an
  unpatched fixture like the selected one ("Front #2") or copies a group;
  ⌘D in Build duplicates palettes, scenes and effects; F2 on the plot
  renames; ⌘F goes to the search in Build, the Fixtures tab and the plot.
  **⌘D is Duplicate only** -- it duplicates a Show Tree cue again --
  and **Control ▸ Dump DMX Values to a Function** moves to **⌥⌘D**
  (Ctrl+Alt+D). In Connections **Delete Universe** is **⌫ / Delete** and
  asks first (**Undo Patch Change** brings it back); a universe is not
  duplicated. **Esc** lets go of the selection when there is nothing to
  back out of. See [Edit keys](docs/features/shortcuts.md#edit-keys-the-same-in-every-list).
- **In Design, the cue you are on is all the rig shows**, also with a cue
  list running. The preview used to play over the run, so an edit that
  took light away (Release, a Block cue, a layer taken out) seemed not to
  reach the rig and Solo didn't go dark. Now the run keeps going unseen and
  comes back as it plays then when the preview stops or on the next GO. A
  selected hit plays alone, like a cue.
- **An Aim at an Area covers the area.** The area is split into one zone
  per light (each arm of a two-arm beam its own) by where they hang, with
  no beams crossed on a regular rig, and each light aims at subject height
  above the deck, riser or step under its zone. A spot counts as lit only
  if it is lit at head height **and** on the deck; ties go to the split
  that lights the most. The Position row draws the zones and the gaps ("deck
  dark" red, "heads dark" violet) with "Covers 82% of Chorus · deck dark
  upstage left", and Show Review **MOV-13** notes a cue leaving more than a
  tenth of an area dark. **Existing shows:** area aims change their pan
  and tilt; an Area with no size still aims at its point.
- **Each arm of a multi-arm fixture aims on its own**, at a point from where
  it hangs on the bar, and on a line as its own place, so eight two-arm
  beams are sixteen points and Pairs pairs a bar's arms. Follow-spot and
  aiming effects and the Lighting Studio's beams do the same. Older shows
  play as before except their multi-arm fixtures.
- **Line aims you can see.** On a line aim's order strip and a Formation's
  preview, lights that move together share a colour and a line runs from
  each light to its point, so groups swapping sides are seen crossing; a
  caption says it ("Groups swap sides: 24 beam crossings") and when Cross
  does nothing. The plan is now really from above (it was a front view
  upside down), names of close lights no longer overlap, and aim lines end
  in an arrowhead. A Formation's preview names the groups it picked, with
  **Show none**.
- **A stored position shows where it lands.** A PanTilt look, under its
  Position row and on the Look Editor's PanTilt page, gets a plan of each
  beam solved from its DMX to where it lands, named for the nearest target
  ("≈ Announcer"), stage area, or off stage / into the audience / the air.
- **A definition that says 0 for its lens or pan/tilt range no longer draws
  nothing.** The rig view, the plot and every aim use a default by type and
  say so ("15° (assumed: the definition says 0)"): beam 15° for a moving
  head or scanner, 25° par or wash, 40° LED bar, 20° otherwise; pan 540°
  and tilt 270° for a moving head. **Old shows:** such a light now draws a
  beam, and its aim DMX changes where its pan range was 0. Show Review
  **FIX-18** names each such definition and opens it in the Fixture Editor.
- **One selection rule in the Lighting Studio.** A click selects exactly
  what you click: one performer of a group, one line of a choir.
  **Right-click ▸ Select All Similar** works on everything on the plot, and
  **Select Group** takes the whole group. A built assembly (a fountain, a
  stamped component) is one thing; double-click goes in for one part, Esc
  comes out. A right-click inside a selection acts on all of it. Targets
  duplicate (⌘D) and copy-paste whole, numbered on ("Soloist 2"). See
  [Selecting and undo on the plot](docs/features/lighting-studio.md#selecting-and-undo-on-the-plot).
- **The colour picker's swatches are stage colours**: Flesh and other skin
  tones, Blacklight (drives UV where a fixture has it), Congo Blue,
  fluorescents, Tungsten, Daylight, Candle, sodium and mercury vapour,
  Moonlight, Lavender, Amber, Straw, Bastard Amber, Surprise Pink and the
  primaries. Hover a swatch or the colour field for the name; a line under
  the picker names it too.
- **Right-click menus: this place's own items on top, then the thing's own
  menu, the same everywhere.** A palette right-clicked on a cue's look row
  or in the Workbench offers everything Build and the Library do. Functions,
  cues, lists, layers, fixtures, targets and structures each have one menu
  in one order.
- **Menus and buttons read in Title Case**, with "…" where a dialog
  follows: about 170 menu items and 100 buttons ("Focus This Cue…",
  "Snapshot the View"); the help and the course quote the new words.
  Connections' menus put Delete last and say Delete for what destroys;
  "Forget this patch" is **Unpatch…**; the Workbench's **+ Effect** starts
  with **Effect Palette…**.
- **A real GO sends in Blind**, as in any show: Blind hides edits, not a GO.
  **Teaching mode gets instructor settings** (Show Settings, behind the
  show's PIN): show control out is held in a Teaching show unless the
  instructor lets it through, and can be held while Blind is on; the footer
  and **Last sent** say what was held. Shows saved before keep their output
  as it was. See [Teaching mode](docs/features/teaching.md#instructor-settings).
- **An effect fade typed in Operate is refused** ("Changes can't be made in
  Operate mode"), like an AI plan.
- **Props are their real colour on the rig.** Risers and decks have a
  **Finish (rig)** colour, stage black unless set, apart from their plot
  colour; scenery draws its own colour, and a warning on the cyc is an
  amber outline, never a fill. Only a warning's own word is in the warning
  colour among a cue's flags.
- **The Show Tree opens with its cue names showing**: with fresh settings
  the Library | tree | page split fits a cue's number and name at 1280x800
  and 1024x640. Panes you have moved keep their sizes.
- **0 definitions from QLC+ upstream** (fixture library checked against
  upstream 2026-11-05; nothing new).

### Fixed

- **The follow spot follows the stick, wherever you run the show from.**
  A DualShock 4, DualSense or Xbox pad patched as an input in Connections
  (or by a controller slot) now moves a cue's follow spot from the Show
  Tree, Run and Operate. The stick used to be looked for only when the Build
  tab was shown, and any scene open in the Workbench kept it, so a cue's
  follow spot never moved and every indicator said "off". Now it is found
  when the show opens and whenever a controller comes, goes or is patched,
  and only a follow spot open in the Workbench takes it from the cue's. A
  footer chip, **◎ Follow: AT-Spots ← ES-Witch · DUALSHOCK 4 · stick
  moving** (green moving, amber holding, red with no stick), shows on any
  tab; the effect's editor, the rig view's ring and lines and the Show
  Tree's **follow** flag show it at work. The subject keeps its height on a
  riser, and across cues nothing jumps: a tracked follow spot carries on,
  with Persist across restarts the subject stays where it was driven,
  otherwise it glides back over the fade.
- **Selecting a cue shows its effects every time.** While any effect kept
  playing, the next cue selected was laid over the effects instead of under
  them, so only the first cue breathed. Effects now sit on top of their cue
  in any order.
- **The Blind view shows the cue in edit on every fixture** (only the fixture
  at address 1 took its levels), and a tree edit in Operate's Blind view
  redraws at once.
- **Aimed lights land where they point.** A light on the deck or placed
  freely is aimed from the middle of its body, not the corner of its plot
  icon (a two-arm beam on a riser was up to 0.3 m off, now within 7 cm).
  The rig views read a 16-bit head's fine byte (a 540° head was drawn up to
  2° off), a two-arm beam's indexed pan goes to the nearest step, and a
  standing head aimed at a line traces to the people on it, not the deck.
- **The rig view runs smoothly on a busy show.** It was held to 40% of one
  core, so on a 210-fixture show a playing cue drew a frame every quarter
  second, and one a second after a GO. It now uses all performance cores
  but two, recovers within a few frames after a GO, and a frame costs about
  25 ms of processor instead of 450. In **Operate** the show comes first:
  part of one core, 15 frames a second, below the DMX. The picture is the
  same; the **GPU** box says what draws (**GPU · Metal** or **CPU**). The
  view no longer shimmers under the mouse.
- **The footer holds together.** At the smallest window the chips no longer
  run into each other (the least important give up their room first and
  come back); the right side is one line with one height; leaving Blind
  puts the footer's colours back; the Lighting Studio's footer grows to
  hold its scroll bar instead of being squashed, and its position readout
  is a fixed width so the bar doesn't come and go.
- **Failures you used not to see.** A save that can't be written whole (a
  full disk, a volume that went away) leaves the file on disk as it was and
  names the file and what to do. A failed autosave turns the chip to **⚠
  Autosave failed**. The phone's Run page says *Hits fire in Operate* in
  Design. The Look Editor warns when a Pan/Tilt, Aim or Zoom look sits on
  lights that can't do it.
- **Closing a scene editor while a show runs can no longer crash.**
- **Dropping several targets at once is safe when the plot redraws** (the
  second target could keep its old place, and a crash was possible).
- **A target added in the Lighting Studio shows up everywhere at once**: the
  Library, the Look Editor's **Aim at:** list and the formation editor, with
  renames and deletes followed, without reloading the show.
- **A resize keeps the plot's selection** (decks, scenery and trusses were
  dropped, so a fountain turned without its walls).
- **People on a performer line follow it** when it is shortened, bent,
  moved or undone.
- **A laser's scan window stops at the cyc** on the 2D plot (it drew big
  amber shapes on the floor behind it).
- **A fountain's flame moves, turns and unlocks with the fountain**, and a
  fixture on a dragged deck goes with it. Older shows are repaired on load.
- **The cyc check sees the curtain.** Show Review PWR-12 no longer names
  light landing on a closed main drape or traveler in front of the cyc,
  following where each cue leaves a curtain.
- **The course shows' cyc lights are cyc lights**, so they no longer raise a
  PWR-12 warning on every cue from lesson 1.1's finish on.
- **Show Review's Fix ▸ says when it can't go there** (the cue, layer or
  fixture has changed or gone), and to Re-check.
- **Nothing squeezed at the minimum size**: the Workbench, a scene's group
  looks, Show Settings, Create Groups, Head Types, the LED layout editor and
  the universe output view keep their text whole at their narrowest;
  resizing the Look Editor no longer lays the sliders over the colour
  picker.
- **Switching to Operate from the phone page** no longer asks Teaching's
  "Run this show for real?" on the console; the PIN still applies.
- **Add Fixture says so past universe 1024** instead of adding nothing.
- **An Aim look that dims blocked lights** no longer allocates memory 50
  times a second; the same heads dim, the same DMX goes out.
- **Course handouts link to the lessons they mean** (lessons 3.5 and 3.8).

### For developers

- **The gate catches names Windows turns into nothing.** `<windows.h>`
  defines `near` and `far` as empty macros, so a variable or lambda with
  either name built on macOS and Linux and broke only the Windows build.
  `platforms/linux/check-win-macros.sh` runs before every gate builds.
- **Every course show and the sample are reviewed in the gate**
  (`showreviewshows_test`), with the checks expected open on each, so a
  check or show that drifts fails. `qlcconsole --review` has a hermetic
  mode for it (the repo's own fixtures, scripts and effects).
- **Every screen is checked for overlapping and cut-off controls**
  (`layoutsanity_test`): tabs, the Workbench with each Look Editor page,
  editors, panels and dialogs open offscreen at their minimum, 1280x800 and
  1920x1080; it has no known issues left.
- **Wording and units are tested**: `menuwords_test` reads every menu label
  and every push or tool button text in the UI's sources and fails on one
  off Title Case (stock QLC+ `.ui` dialogs are untouched); `units_test`
  fails on a unit written into a string, a bare-number length dialog, or the
  grid unit used for display.
- **One aim readback**: `AimSolver::headDirection()` draws every mover's
  beam, and `AimSolver_Test::aimedHeadsLandOnTheirTarget` aims hung,
  standing, floor, turned, inverted and calibrated rigs, 8- and 16-bit
  heads and the two-arm beam, and checks each beam lands.
- **The performance page's limits are bisected** to about ±5%, each with
  how and where it was measured; jitter is reported as frame-interval
  percentiles, late frames split into scheduling and load, with real-time
  priority on and off on the Raspberry Pi 5. See
  [docs/performance.md](docs/performance.md).
- **`make dmg` is much faster**: only what ships, through ccache, in a build
  dir that lasts; `make dmg ARCH=native` makes an arm64-only DMG (never
  published). `make test` uses ccache too.
- **Sanitizer builds link and run clean** (UBSan's vptr check on the plugin
  stubs; no ASan alloc-dealloc mismatch in the hot-path test; the web
  remote's focus test no longer races).
- **CI tests on Windows and macOS**: the follow-spot test copies the HID
  plugin instead of linking it, and the generic DMX source mid-tick test
  counts rounds instead of a 4 s window.
- **Test isolation and timing flakes**: the Monitor component test no
  longer saves into the real StudioComponents library; the Show Tree
  Workbench drag test waits for the rows' rebuild; SpeedMasters' Go-on-beat
  test measures the quantize, not the host's stalls; the Course Show tests
  read output through the frame lock; a qlcstress run past its budget
  writes every thread's stack before it is killed.
- **Compiler warnings outside the -Werror set cleared** (clang -Wall -Wextra):
  `virtual` dropped in `final` classes, four `override`s, eleven unused
  lambda captures. No behaviour change.
- **The ARM char-signedness test runs**: vcxypad_test's position-to-DMX
  check compares as uchar, so it holds on the Pi and on x86/Apple.

### Known issues

- **After a crash, reopening a saved show doesn't offer its autosave.**
  Recovery is offered only for an untitled show. A saved show's recovery
  copy, `Show.qlcc.autosave` beside it, is still there: open it with
  File ▸ Open before you change the show, because the show's next autosave
  replaces it. A fix is planned for 0.4.2.
- **The Windows installer is not code-signed**, so Windows SmartScreen
  warns on first run (More info ▸ Run anyway).
- **RGB colour effects** (Rainbow, Color Spread and the like) don't run on
  colour-wheel or CMY movers, so the effect picker doesn't offer them for
  such groups.
- **On macOS a long on-screen session can grow memory slowly.** It has not
  been reproduced offscreen, where memory levels off with no leaks.
- **Show Review notes MOV-08** (movers light before any cue positions them)
  in the course shows from lesson 1.3 on; left as is for now.
- **Not yet tried on real hardware:** the DualSense adaptive triggers and
  touchpad swipes, encoder presets on a real encoder controller, the Stream
  Deck + in a real Companion, and a third-party "Edge" pad's back buttons.
- **Crackle** pulses up to the look's level from a lower Rest level; it
  can't rise above the look.

## [0.4.0] - 2026-11-02

qlcconsole 0.4.0 carries the 0.3.1 polish, all of 0.4 ("Run the show") and
most of 0.5 ("The show explains itself"); there is no separate 0.3.1.
A home for QLC+ 4 users: QLC+ 4's habits that qlcconsole had dropped are
back, and a .qxw saved here is checked against QLC+ 4.14.4 itself.

### The tab strip fits the window

- **The main tabs never run off the edge.** Settings ▸ Appearance ▸ Toolbar
  style has a new **Automatic** choice (the default): full tab names when they
  fit, short names (I/O, Studio, Tree, Console, Desk) when they do not, and
  icons alone when even those do not. It is measured from the real fonts, so
  it follows the window size, the Workspace view, a tab in its own window and
  the language. Run is always on the bar; every tab's tooltip has its full
  name. The other choices work as before. No new menu item.

### Timeline

- **A Show Tree cue list on a Shows track keeps its cues.** Dragging a cue,
  a fade or the block's end, deleting or scaling cues on the generated
  chaser now says "This is the cue list ‘X’ from the Show Tree — edit its
  cues there" and changes nothing (it used to write into the chaser, and
  the next bake threw the edit away). Moving or removing the block is
  unchanged. shows.md says a cue list on a track plays by step length.

### One right-click menu per kind

- **A fixture group, a fixture or a palette has the same right-click menu
  wherever you click it.** Fixtures tab, Build ▸ Groups & fixtures, a Build
  scene, Plot Layers and the Show Tree's Library all build the menu with
  one builder, so the items, names and order match. A fixture group gets
  Edit Head Layout…, Locate, Why is this on?, Output Rules…, Select All
  Similar, Move to Folder ▸, Rename and Delete Fixture Group…. A fixture
  gets Fixture Properties…, Locate, Why is this on?, Patch… and Output
  Rules….
- **Every migrated menu follows one order:** editor first, then actions,
  selection, organising, the place's own items, view, then Copy, Paste,
  Duplicate and Rename. Delete is always last.
- **Wording is consistent.** Items are Title Case, and "…" appears only
  when a dialog follows. Delete destroys something; Remove from… takes it
  out of a scene or a truss.
- **Fewer items on a row's menu.**
  - The ten "New Color… New Formation" items are one **New Palette ▸** on
    empty space.
  - "New effect…" and "New scene" are on empty space and folders, not on
    every row.
  - The Fixtures tab's "Remove Group (Keep Fixtures)" is Delete Fixture
    Group….
  - Nine plot items' unreachable right-click menus are gone.
- **The empty plot's menu** names no shortcut in its labels and puts Delete
  Selected last. A stage piece says Edit X… like every other feature, and
  a no-light zone's is Delete No-light Zone.
- **A test builds every migrated menu in every place** and fails the gate
  on drift. See [CONTEXT_MENUS.md](docs/design/CONTEXT_MENUS.md) for the
  inventory and the canon.

### One command line: spell-check, then AI Assist

- **A line that isn't a command no longer needs a different button.** A command runs as typed. One that doesn't read is spell-checked first on this computer, with no AI: a word of the grammar, or a cue list, group, fixture, palette or function of the show, spelt slightly wrong puts the corrected command in the line (*Did you mean …?*; Enter runs it, Esc puts back what you typed). A line the spell-check can't fix goes to AI Assist (when on, in Design) with the command line's error and the syntax, and comes back as a corrected command to apply (one undo step) or an answer. `?` still forces a question; Operate never asks the model; with AI Assist off, plain words say to turn it on in Settings ▸ AI Assist. The **AI** button is gone; the line's hint says when plain words go to the assistant.

### AI Assist: Test connection never hangs

- **Settings > AI Assist > Test connection always answers.** It works from what is on the page (Enabled need not be saved with OK first), gives up after 10 seconds at most with "no answer within 10 s" instead of sitting for the model timeout and showing "Operation canceled", says "Test cancelled." and frees the button if AI Assist is switched off meanwhile, and reads no Keychain prompt on the screen thread. `localhost` endpoints are reached on 127.0.0.1 (a stock Ollama listens on IPv4 only, and "localhost" went to ::1 first). The command line's AI button no longer greys after a failed question: it stays pressable and says why and that Enter retries.

### Performance over time

- **The [Performance](docs/performance.md#performance-over-time) page gains data points as tests run.** Every `make perf`, `make perf-record` and nightly run appends its key metrics to `docs/perf-data/history.csv`; `tools/perf/plot.py trends` draws them per machine class (baseline re-records, failed metrics and the FadeChannel memory regression and fix marked); `make perf-history-commit` commits the history. Backfilled from the existing baselines and the 2026-11-01 runs.
### One selection (Q201)

- **Pick lights anywhere; they are what you program.** A click or rubber band on the Lighting Studio plot, a click in the Rig Overview or a structure editor, or a Fixture Manager row sets the programmer selection, and the Workbench, the plot and every Studio view follow it whichever tab is in front (the Show Tree's Workbench still jumps to the fixture's layer). See [One selection](docs/features/build.md#one-selection).
- **Whole groups are groups.** All of Front Wash selected reads **Front Wash (6)** in the status bar; both towers **SL Tower + SR Tower (12)** (an exact parent group wins); **SR Tower + 1 fixture** for the rest. Ties go to the group used most, then the name.
- **Near misses are offered, never applied.** A group short by one or two, a group plus a stray, or (on the plot) a member just outside the rubber band, outlined, brings a chip: "Front Wash is 6 — select all 6?" Click or **Tab** takes it, **Esc** leaves it.
- **Selection ▸ on every fixture right-click menu** (plot, Studio views, Fixture Manager, Fixtures & Groups, Workbench targets): **New Layer from Selection** (a layer per whole group, on the group, plus one for the rest; in a Show Tree cue, layers of the cue; one Undo) and **Add to Current Layer**. The plot's Create Fixture Group from Selection… moved in there; its map-layer action is now **New Map Layer from Selection…**.

### The Library and the command line in Build

- **One Library, and the command line, in Build.** The bottom of Build's
  navigator is now the Show Tree's own Library (the same widget and list,
  with the same Recent, filter and + Palette): drag a palette, group or fixture onto a layer
  row or the Workbench, or press Return to add the selection to the scene
  loaded. A **Command** bar under both panes runs the Show Tree's command
  line through the Operation Registry for that scene: `Towers colour Blue`,
  `dimmer 50`, `Steps effect Sinelon`, `palette …`, `undo`, `?` and AI Assist's
  `? question`, one undo step a line; the words that need a cue (`cue`,
  `list`, `record`, GO…) answer "Show Tree only". No new tab or menu item.

### Flesh as a stored colour

- **Flesh is a stock colour.** A colour palette at Flesh (#ffcdaa, a warm
  skin tone) is named "Flesh" by the palette naming table, the show-choir
  stage from File > New from Template has a Flesh colour palette, and
  `Towers colour flesh` works on the command line (it is found by name like
  any palette). Existing palette names do not change.

### Encoder banks

- **A MIDI controller's endless encoders turn the selection in Build.**
  An X-Touch Mini, a Midi Fighter Twister or an APC40's knobs (or a generic
  two's complement, binary offset or sign-magnitude controller) reach five
  banks of attributes (Intensity, Colour, Position, Beam, Gobo / prism); a
  button steps the banks, a push is fine and a tap is home, and the rings and
  bank lamps are lit back. A turn edits what Build has selected on the Look
  Editor's own path (a look's controls, or the channels of the selected
  fixtures or groups), one undo step per gesture.
  Set up under Connections ▸ Devices ▸ Show control & sync ▸ Control Map ▸
  Encoder bank; saved in the Control Map. In Operate the encoders do not
  edit. A Pan / tilt or Beam look's controls now also take undo.
- **Encoder banks: learn the rest, and Strobe, Shutter and Aim looks.**
  Control Map ▸ Encoder bank ▸ **Learn more…** learns the pushes, the
  next / previous bank buttons, the bank 1 button (the others follow) and
  the rings by pressing the control. The Beam bank gains Strobe and Shutter
  encoders: a Strobe look's rate, a Shutter look's state (open, closed,
  strobe); an Aim at a line turns its Spread on Position's first encoder
  (one undo step per gesture). A look with nothing to turn says so on the
  Workbench's line. A Show Tree cue layer's baked scene is no longer
  written to by a turn (it was lost at the next bake): open one of the
  layer's looks and turn that.

### Run the show

- **DualSense extras for the Run role.** Armed (LB held), R2 pushes back so a GO takes a deliberate squeeze; walking, both triggers click per cue step; they go off on disarm, leaving, pad loss and quit. One finger swiped across the touchpad steps: while walking right / left the next / previous cue and down / up the next / previous layer; in the Run map down / up pick the list. A swipe previews and selects, never a GO. Other pads: nothing changes. While walking the touchpad aim nudge needs LB held. See [Pad Run](docs/features/show-control.md#dualsense-extras-triggers-and-swipes).

#### Sub-cue ↔ inline cue

- **Make Inline Cue and Make Sub-cue, with every step playing as before.**
  A sub-cue's right-click ▸ **Make Inline Cue** (`inline`) makes it, and the
  sub-cues after it, cues of the list after their cue; a cue's right-click
  ▸ **Make Sub-cue of 4** (`sub of`, `sub of 4`) makes it the last sub-cue
  of the cue before. Advance maps (Auto-follow ↔ the hold before, Sub GO ↔
  GO), ids stay (script anchors, hits, show-control references, skip), the
  number too when free; where tracking differs the edit carries looks so
  the stage is the same at every press, or refuses and says where. One
  undo step, Design mode only ([Show Tree](docs/features/show-tree.md#sub-cue--inline-cue)).

#### No-light zones and laser windows

- **Mark the places that must stay dark, and Show Review checks every cue.**
  **Add ▸ Add No-light Zone** in the Lighting Studio marks an area on the
  plot (the orchestra pit, the conductor, a camera, the audience's eyes) with
  a floor area, a bottom and a height, keeping out every lit beam, only
  directional beams, or only lasers. New Show Review checks: **PWR-11**
  names the cue, the lights and the zone where a lit beam's cone crosses
  one; **PWR-10** warns of a laser whose scan window is a static pencil or
  tight. A laser's beam is now its H × V scan window (drawn in Top, and what
  PWR-09 checks against the audience). Zones are saved with the show.
- **Light on the cyc only on purpose (backwash).** New Show Review check
  **PWR-12** names, cue by cue, light that lands on a cyc or a scrim nobody
  meant — a front light at a performer that carries on to the cyc — with the
  fixtures and how much of each beam lands. Exact from the plot (any ray of
  the cone that reaches it), and meant only when the show says so: a Cyc /
  strip light or Uplight wash fixture, a look aimed at a target on the cyc, or
  **I Meant It** on the row (kept on the layer, one undo step; **Not Meant** or
  the layer's right-click takes it back). Each cue it lands in reads **⚠ cyc**
  in the Show Tree; a click opens the row. Scenery gets **Light here only on
  purpose** (on for a cyc and a scrim), so a painted drop or a wall can opt in.

#### Show control

- **A QR code for the phone Run page, and command-line words for effect
  fades.** The Show control page shows the Run page's address as a QR code
  beside **Open:** (when web access is reachable from the network), so a
  phone camera opens it. `Steps effect Sinelon fade 2`, `fade in 2 out 0.5`,
  `fade cue` or `fade atonce` sets an effect's fade in / out from the
  command line (one undo step, Design only; AI Assist plans can carry it).
- **Small leftovers of the run features.** The command line moves a group
  master (`master Backs 50`, also `full` and `off`; playing, so it works in
  Operate) and makes the selected hit an override hit (`override`, `override
  off`). The phone Run page has a HOLD / RESUME button and a slider for each
  group master, under the same remote-GO and PIN rules as GO. The Blind view
  holds its picture back by the group masters, as the stage is.
- **One GO path for the Virtual Console.** A VC Cue List (and the web page
  that drives it) and a VC button's next / previous step now send GO, Back,
  Sub GO and Stop through the same path as the keys when the chaser is a
  Show Tree cue list, so the preview hold applies to them too. A plain
  QLC+ chaser steps exactly as before.
- **QLab out.** A GO from this console can be sent on to QLab (or any OSC
  listener) as `/cue/{cue}/start` or `/go`, and/or as an MSC GO with the
  cue number on a MIDI output; every cue or only cues with a number of their own.
  Per show, on the Show control page; not for blind or previews.

- **A line aim's order strip and plan open in a window.** The **⤢** button
  on the plan (or right-click either one ▸ **Open in a window**) opens them
  in a window of their own, resizable and on any screen, so a laptop can
  show them large with bigger numbered dots and the lights' names. It
  follows Spread, Grouping and Cross from every route (tree rows, the cue's
  Line ⋯, the command line, the pad, undo) and the selected cue and layer;
  with no line aim selected it says so and keeps the last plan, dimmed. One
  window; Esc or ⌘W closes it; its size and place are remembered.

#### Phone and tablet Run page

- **Stream Deck and Bitfocus Companion.** A Companion module
  (`tools/companion-module/`) runs the show from a Stream Deck or a Stream
  Deck + over web access: GO, Back, Stop, Sub GO, Hold, GO a cue, fire a hit
  (the narrowest armed one, Operate only), group masters, the Grand Master and
  Blackout, with the current and next cue, hit state and master levels on the
  keys. Dials move masters or walk the cues (press GOes only when armed). The
  Run socket gained those words and state fields; remote GO, the PIN and
  Operate rules are the phone page's. Not published yet.

- **Phone and tablet Run page.** Web access serves **/run**: the
  production and list, the song section, the cue on now and the next (number
  and name), and big GO, Back and Stop (Sub GO and Sub Back when the list has
  sub-cues), live over the web socket. It sends the same GO as the console
  (a new `web` route). **File ▸ Show Settings… ▸ Allow GO from the phone Run
  page** turns it on, off in every show by default; with a PIN, the page
  asks for it once per session. See *The Run page* in Other improvements.

#### Timecode

- **Cues at a timecode.** Tick **Follow timecode** on a Show Tree cue list and
  give its cues a time ("cue 12 at 00:01:23:10", or **Learn** to stamp the
  timecode coming in). The list goes to each cue as MTC, Art-Net TimeCode or
  LTC reaches it, through the same GO path as the key. A jump forward plays only
  the latest cue passed, a jump back re-arms, a dropout holds. The Run tab
  shows the next timecode cue and a countdown. Saved with the show; a show
  with no times plays as before.
- **Song sections on the timecode** (Q198). A section of a list that
  follows timecode gets a **Starts at**, and its cues' times count from it:
  move the start and its cues follow (**Later sections follow** moves
  everything after too). Any cue can be an **Anchor** the cues after it
  count from. **Section times…** converts an older show (offered, not
  forced; every cue stays put). **Import Logic markers…** reads the markers
  of a MIDI file exported from Logic, matches them to the sections by name
  and previews what moves ("Chorus 2 moved +6.0 s, 14 cues follow") before
  one undo step. **Ripple timecode…** on a cue inserts or removes time, or
  stretches its section (also typed: `ripple +2.5 at 3.1`, `stretch Chorus
  2 to 0:42`), and **Learn section starts** sets each start with a tap as
  the new export plays. An older build plays the saved show the same.

#### Timeline waveform

- **The song on the Shows timeline.** An audio clip now draws its waveform
  by itself (it used to need a right-click and was drawn again at every
  change), and a small copy sits in the markers lane so sections can be
  placed on the song. It is built once in the background from the existing
  decoders, kept in the user cache by the file's path, size and date, and
  redrawn at any zoom from a 10 ms envelope, so a 5-minute song stays smooth.
  Right-click the clip for left / right / both channels or to hide it.
- **Snap to a section.** With Snap to grid on, a dropped item also snaps to
  a section marker's start or end.

#### Scoped hits

- **A hit lives where it fires** (Q154): under a cue, a cue list, its
  production (the Hits section, as before) or at the top of the tree for
  everywhere, each place listing its hits under a **Hits** row. It is
  armed only while that place is live — the cue live, the list running,
  the production current — and a hit held when its place ends lets go
  over its fade out. **+ Hit for this cue** / **for this list** /
  **for everywhere** make one there; drag a hit to another place to move
  it (**⌥** copies); its page says **When**.
- **One VC button, several hits:** drag hits from the Show Tree onto a
  button (or **Add hit…** in its properties). It fires the armed hit with
  the narrowest place — cue, then list, then production, then everywhere —
  shows its name, and is dimmed when none is armed. Existing buttons and
  shows play as before; in a show with several productions, a
  production's hits now fire only while it is current. An older build
  sees every hit in its production's Hits section and fires a button's
  first hit.
- **A hit button explains itself** (Q157): its properties show what it
  does across the show in a sentence and a Hits table (When, overrides,
  shared places); adding a hit at a place it already has asks Step
  through / Together / Replace / Cancel, and a narrower one asks to
  override; the tree, the button face and the Run tab mark **↳
  overrides**; Show checks list overrides, shared places and dead hits.
- **Override hits** (0.4): tick **Override** on a hit's page and it wins
  over everything the show plays on its channels, intensity too, so a
  blackout pulls lights down and "house lights to full" pulls them up.
  Let go, those channels fade back over the hit's Fade out to what the
  show plays then, not to a snapshot. The last override fired is on top;
  Stop all and ALL OFF let go of them. The tree marks it **override**, and
  it is saved with the show (an older build plays it as a plain hit).
- **Group masters** (0.4): tick **Group master** in a fixture group's
  editor and the group gets an intensity fader, on the Run tab beside the
  cue list and as a VC slider mode (**Group master**). It scales the
  group's dimmers as the Grand Master does everything (the two multiply),
  override hits included; positions and colours are left alone. A fixture
  in two mastered groups gets both. Saved with the show; a show without
  them, and QLC+ 4, play as before.

#### Moving layers in the Show Tree

- **Cut, copy, paste and drag a layer.** ⌘X cuts the selected layers (Cut is
  in the right-click menu too); ⌘V on a cue moves them to its end, on a layer
  row puts them after it; several selected layers move together, and within
  one cue it reorders. The Cut and the paste are one undo step. Copy and Paste
  work as before, and also paste after a layer. Dragging a layer row now
  moves it (a layer row used to carry nothing, so a drag only selected it);
  ⌥-drag copies; a line between rows (or a frame round a cue) shows where it
  lands, and the hint says what will happen. A hit takes no Release, a
  reusable layer stays the same reusable. In the docked Workbench a drag of
  a layer row reorders the cue's own layers.
- **Runs on a Show Tree effect row is an undo step** (also Build ▸ Effects'
  Runs menu): Runs, At the end and Length.
- The command line's **release** takes a ▣ function layer (by the function's
  name) as well as groups.

#### Formation palettes

- **A Formation palette: Spread, Grouping and Cross you stack with any
  Aim.** One *Pairs crossed* works on every line target: drop it on a layer,
  or on a cue for the cue's formation, beside an Aim palette. A layer's own
  rows still win; what the Formation leaves unset comes from the cue, else
  the Aim look. Rows say where a value came from (*"Pairs — from Formation
  'Pairs crossed'"*), it tracks row by row, editing it changes every cue
  that uses it, and on a layer not aimed at a line it says it does nothing.
  Made in Build ▸ Palettes (**New Formation**), whose page previews it with
  the order strip and plan view on a line and groups you pick (a preview
  only: nothing on stage, nothing saved), or typed: `palette formation
  "Pairs crossed" spread 0 group pairs cross mirror`, `Towers formation
  "Pairs crossed"`. AI Assist plans can set one (`formation`). Shows without
  one play as before; an older build loads it as an unknown palette that
  plays nothing.

#### Toggle and one-shots

- **A Toggle hit with a Once / N-times effect breathes again.** When the
  hit is on and its one-shot effects have all finished, the next press of
  its VC Toggle button restarts them instead of turning the hit off; a
  press while one is still playing turns it off. Flash and hits without
  a one-shot are unchanged. A Breathe's Length is one breath (final).

#### Tonight's running order

- **Running order…** on the production's page: change the song order for
  the Run and GO tonight, or leave a song out, by dragging the sections.
  No cue is renumbered or rebuilt; **Reset to number order** undoes it, and
  it is saved with the show.

#### Cue sheet and tracking sheet

- **Paper for the stage manager.** **More ▾ → Cue Sheet…** on the Show
  Tree tab: the cue sheet (a row per cue in running order, song by song,
  with number, name, fades, follow / wait, notes and the hits armed there)
  and the tracking sheet (a row per layer, a column per cue; what a cue
  changes plain, what only tracks in grey in brackets). Save either as
  CSV, XLSX or a landscape PDF.

#### Calling script

- **A calling script, with the cues on its lines.** **More ▾ → Cue Sheet… →
  Calling Script…** on the Show Tree tab: paste or import (a .txt or .md file) the
  production's script or lyrics, then place cues on it by dragging a cue
  from the tree onto a word (Alt: standby) or selecting text and pressing
  **Cue here** / **Standby here**. The margin shows each cue's standby and
  GO with its number and name; song-section titles and Markdown `#` lines
  read as headings. In Operate it follows the running cue (the line being
  called scrolls into view, the next standby is marked), **GO** in the view
  is the Run tab's GO, and **PDF…** prints it with the cue sheet's writer.
  A cue keeps its words through renumbering and moves; deleting the cue
  removes its marker. Saved with the show.

#### Effect fades

- **Effects fade in and out with their cue** (0.4): a Show Tree effect
  comes up over its cue's fade in and goes over the fade out of the cue
  that releases or replaces it, while the layer's own look fades as
  usual. **⋯ → Fade in / out** on the effect's row sets **With the cue's
  fades** (the default for a new effect), **At once** or **Own times…**.
  An effect let go while it is fading in fades out from where it got
  to. Saved with the show. Shows saved earlier open with their effects
  **At once**, so they play as before.

### Show Review

- **Show Review** (0.5): the show's design checked for what is likely
  wrong, each finding with the place to fix it. A **Review · 2 ⛔ 5 ⚠** chip
  in the footer opens the panel (also **Show Review…** in the Show
  readiness dialog); it re-checks a moment after an edit, in Design. 59
  checks: overlapping and not-ours addresses, missing and broken
  definitions, dead lights still used, not on the plot, conflicting layers,
  palettes the lights can't play, tracking across songs, skipped, duplicate
  and do-nothing cues, hits fighting in one place, circuits over their
  breaker, strobe over 3 Hz, a laser's beam or star field that can reach the
  audience or eye height (PWR-09; the house is downstage of the stage edge,
  below 3 m), effects of size or speed 0, a matrix on lights with no
  colour, media outside the show folder or missing, embedded definitions
  that can't be read, default names, Teaching mode still on (TEACH-01), the
  old chaser still played after Import in place (CUE-12, VC-09), venue and
  focus problems (VEN-01/02/05/09/10: a focus call with no target or no
  lights, swapped fixtures that need focus again, a venue file missing or
  unreadable, a practice venue left applied), sub-cues on Sub GO with
  nothing that sends it (CUE-15), and the Virtual Console (hits no button
  fires, buttons and Cue Lists with no function, the same key or MIDI input
  on two widgets, a Cue Runner on no list, a cue list nothing can play,
  inputs from a universe with no input patched, a hit that overrides a
  wider one). **Accept…** saves a note with the show (who, when, why); it
  reopens when what it was about changes. The footer's design problems show
  their id in the readiness dialog. `qlcconsole --review show.qlcc` does
  the same with no window, for CI and a teacher's folder of hand-ins (exit
  0 / 1 warnings / 2 blockers / 3 unreadable; `--format json`; it reads the
  venue file beside the show and the Virtual Console from the saved file).
  See docs/features/show-review.md.

- **Realistic move speed.** In the Rig Overview a moving head's beam now
  travels at the speed its type can (0.4 s per half turn for a moving head,
  0.1 s for a scanner) when the output jumps it, instead of snapping. The
  Rig Overview footer's Real move speed button turns it off. Show Review gains **MOV-01**
  (a move in light), **MOV-02** (a move in the dark that move in black can't
  hide) and **MOV-08** (heads lit in the first cue with nothing positioning
  them), which use the same speed.

#### Why is this on?

- **"Why is this on?"** (0.5): right-click a fixture in the Lighting
  Studio plot, the Rig Overview or the Fixture Manager, or a Simple Desk
  channel, and a small window names what sets it now, top-down: the cue
  and layer (and the cue it tracked in from), an override hit, an effect
  and its depth, Park, Highlight, Flash, the Simple Desk, a VC slider, a
  preview; then group masters, the Grand Master, Blind and Blackout. Click a line to go
  there. Worked out from the last frame when asked; closed, it costs the
  show nothing.
- **"Why is this on?" v2 and v3**: a pan or colour nothing sets now
  names who left it there (*cue 1.0.2 · layer Movers left it at 50 %,
  3.0 s ago*); a move in black is a named fader under everything. A dark
  light lists **why it isn't on** first: no output, Blind, Blackout, the
  Grand Master or a group master at 0, the power limiter, Park, a
  released layer, a closed shutter, a colour at black. Unpark, Release a
  desk channel and let go of a move in black from a line (Design mode);
  **⌘I** opens it on the selected light; Show Tree layer rows and
  Workbench fixture rows have it in their right-click menus.
- **"Why is this on?" v3b**: three more reasons a light is dark: a
  **skipped cue** (*cue 2 is skipped tonight, so its look never played*),
  **Solo** (the preview plays only another layer) and an **Operate edit**
  (the cue open for edit is blind and reaches the stage only on GO). A
  running function's line can be **stopped** from the window (Design
  mode), and **Follow selection** (off, remembered) moves the open window
  to the light you select next.

- **"Why is this on?" in plain sentences** (0.5, student mode): with
  **Plain words** on (the default in a Teaching show) the window tells each
  fixture group the light is in as two or three sentences above the chain:
  *The Front Wash is at 70 % because cue 3 “Verse” set it, and nothing
  later changed it. The Grand Master is at full.* A dark group gets its
  reason (*The Backs are dark because cue 4 “Bridge” released them*), a
  group whose fixtures differ says so, and the detailed lines stay below.

### AI Assist

- **AI Assist, first part** (0.5, P0 and P1 of docs/design/AI_ASSIST.md):
  off by default (**Settings ▸ AI Assist**: provider Ollama, an
  OpenAI-compatible server or Anthropic; endpoint, model, Test connection;
  a cloud provider's key in the keychain, never the settings). Then
  `? <question>` in the Show Tree's command line asks the model, which
  answers by calling the console's read-only questions (shown as links to
  the commands, which are new command-line words: `fixtures`, `groups`,
  `functions`, `describe`, `cues`, `why`, `conflicts`, `unused`,
  `review`, `summary`). It changes nothing. Operate tears it down without delaying
  the switch (aborts, closes its connections, unloads a local Ollama
  model, then checks; anything left shows in the footer). Every command
  line now runs through one Operation Registry, with the grammar
  unchanged. Built as its own module (`ai/`, CMake `QLC_AI_ASSIST`).
  See docs/features/ai-assist.md.
- **AI Assist proposes changes, you apply them** (P2): `? cue 3 towers
  blue at 50` comes back as a checklist of command-line steps (`cue 3`,
  `Towers colour Blue`, `Towers dimmer 50`) in the command line's pane;
  nothing changes until Enter or **Apply**, and then the whole change is
  one undo step. Leave steps out, or Esc to discard. Every step is checked
  against its schema before it is shown, a step refused when applied
  leaves nothing behind, and nothing is ever applied in Operate. The Show
  Tree grammar's change words are now operations of their own (`make_cue`,
  `set_look`, `set_intensity`, `record_cue`... 16 of them).

- **Bring in a setup from another show** (AI Assist P2b, works with AI
  off): **File ▸ Import ▸ Universes and I/O Setup (.qxw)** takes universe
  names and their output, input (with its input profile) and feedback
  patches from another show file, with a mapping (file universe 3 on
  universe 1, Art-Net destination 2.0.0.50 to 2.0.0.60, a plugin you
  don't have to one you do). You see the problems, warnings and the
  changes first; a universe that already has a setup, or a plugin that
  isn't here, makes you choose (skip, replace, renumber; skip, keep
  offline) instead of guessing. Patches keep their network requirement
  as the file has it, so importing off the show network works and warns
  ("not currently routable", or "would leave by the default route"). One
  undo step. The command line has it too (`config <file>`,
  `import config <file> … apply`), and AI Assist can read a file and
  propose the same import for you to confirm.
- **Outside AI tools can use the show (MCP)** (AI Assist P3): with
  **Settings ▸ AI Assist ▸ Let AI tools on this computer use the show**,
  Claude Code, Claude Desktop or a local agent started as
  `qlcconsole --mcp` gets AI Assist's operations as MCP tools (same names
  and schemas) on the show that is open. Off by default. This computer
  only (a local socket, no network port, your account only), closed in
  Operate. With **…and propose changes** a tool's changes wait in the
  Show Tree's command line for you to apply as one undo step; it never
  applies them itself.

### Teaching

- **What just happened, and the glossary.** In a Teaching show the Run tab
  writes a line for every GO, Back and hit ("GO → cue 3 'Three': B →
  Half; A, B tracked"), and hovering a term (the Show Tree's S T R M F
  heads, the Run tab's heads and GO / Back buttons, the Operate settings)
  adds its one-line definition. Nothing shows in a show that is not
  Teaching. Lesson 3.6's start file, `lesson-3-6-start.qlcc`, has Teaching on.
- **Fixture Properties ask too.** In a Teaching show the Lighting Studio's
  universe and address boxes, and pasting a truss with its fixtures patched,
  ask "Change the Patch" like the Fixture Manager does.

- **Course: Level 3's show-control, running and troubleshooting lessons.**
  Lessons 3.5 (cues at a timecode, QLab's numbers, the one GO from a key,
  the Run tab, a pad, the phone page), 3.8 (a show of songs as sections
  with Block, a group master, an override hit, the cue sheet and tracking
  sheet) and 3.9 (Show Review, "Why is this on?", Solo; with the Level 3
  check, `/class/3-check/`), each with a student page, teacher guide,
  handout, slides outline, exit ticket, at-home page and show files
  (`lesson-3-5`, `3-8`, `3-9` start and finish). Level 2's 2.1, 2.3, 2.4
  and 2.5 gain extensions for "Why is this on?", Solo, effect fades and
  Formation palettes with the line plan in a window. All checked by
  `courseshow_test`.

### Rig and Studio

- **Two menu entries folded away.** The Lighting Studio's **Add** menu no
  longer has **Add No-light Zone**: it is **Add ▸ Add Scenery ▸ No-light
  Zone…** (same dialog, same Undo). The Show Tree's **More ▾** is back to
  four items: **Calling Script…** is a button in the **Cue Sheet…**
  dialog.

#### Duplicate a structure's setup

- **Duplicate Setup to…** Right-click a truss, tower, pipe or deck in the
  Lighting Studio that carries fixtures, and **Duplicate Setup to…** copies
  its whole setup onto the other structures of its kind (T1 to T2, T3): the
  same definitions and modes, the same place on the structure, orientation
  and calibration offsets, a name that follows the show's own ("T1-Spot 3"
  becomes "T2-Spot 3"), and addresses at the next free ones or with an
  address / universe step, all previewed first. The copies join the
  originals' fixture groups, or get a parallel group named by the structure
  ("T2 Spots"), per kind of group; a target that already has fixtures is
  skipped, added to or replaced, as you choose. One undo step; a Teaching
  show asks before the patch changes. Hangers and child bars on a truss or
  tower (and the hangers on those bars) are copied too, with the lights hung
  on them, named, patched and undone like the rest; Replace takes the
  target's own off first.
- **No-light zones can be dragged.** Take a zone by its outline or the
  handle at its centre and drag it: X and Y in Top, X and the bottom in Front,
  Y and the bottom in Side, one undo step. The inside of a zone still lets
  the plot under it be selected.

#### Raspberry Pi

- **A Raspberry Pi package.** `platforms/linux/make-pi-deb.sh` builds an arm64
  `.deb` for Raspberry Pi OS / Debian 13 (Qt 6.8 from apt), with the USB DMX
  udev rules, the stock fixtures, a menu entry and icons, so a school can
  leave a Pi as the show machine. Built by hand on the Pi (recipe:
  docs/dev/RASPI.md); not published.

#### One input, whichever controller is here

- **A universe's input can take any of a list of game controllers** — the
  Xbox pad at one place, a DualShock 4 at the next, a DualSense at home.
  The first one switched on drives it (higher in the list wins, and the
  notice says which is in use); each keeps its own input and controller
  profile, and Quick focus, the follow spot, focus calls, Control Map
  bindings and VC inputs work from whichever it is, in its own button
  names. A pad that turns up while a universe waits for a missing one is
  offered — **Use '…' for universe 2 (and remember it)** — and never taken
  without that click. The list is under the universe in Connections ▸
  Devices (move up, move down, remove, "any game controller"); saved with
  the show, and older builds open its first controller.
- **DualSense and DualShock 4 on Linux** are read into the same layout as
  on a Mac, so the stock PlayStation profile is right there too (Xbox pads
  as well); **stock input profiles** for the Xbox pad, the DualShock 4 and
  the DualSense ("Create", not "Share").

### Based on QLC+ 4.14.4

qlcconsole's QLC+ base moves from 4.14.2 to **4.14.4**: the build string
reads `4.14.4+qlcconsole.<N>` (N keeps counting, so it never goes back).
4.14.3 was already in from February's upstream sync; 4.14.4's fixes are
taken in, each recorded with its upstream commit
([docs/dev/UPSTREAM.md](docs/dev/UPSTREAM.md) logs what was taken, adapted and
skipped). Upstream fixes taken:

- **New and Open forget the last show's startup function** (#1963).
- **A show or collection holding a deleted function** no longer reaches
  for it while playing or totting up its length; a Show's copied
  functions get IDs of their own.
- **Dimmer palettes keep a fractional value** from the file instead of
  reading it as 0.
- **Audio triggers split the spectrum in logarithmic bands** (40 Hz to
  5 kHz), with a level that rises fast and falls smoothly, as in QLC+
  4.14.4; RGB Audio and effect scripts hear the same bands.
- **Nested submasters**: a submaster in a frame inside another frame
  follows the outer one.
- A Virtual Console slider's channel-monitor reset button is sized
  properly and can't be reached before it exists.
- **Web access**: valid HTML, button tooltips, a cue-list row that closed
  its cell instead of the row, upload pickers that offer only .qxf/.d4,
  a rewritten keypad page (Clear, Enter sends), sturdier web-socket
  connections, and the slider's top label escaped like everything else.
- **Stock 4.14.4's network-server settings** in a show are kept when it
  is saved here, instead of dropped.
- **DMX USB**: udev rules for more FTDI chips (Linux). GPIO: libgpiod 2
  and input-level fixes. SPI: frequency label.
- **Translations**: updated Catalan, Czech, Dutch, Finnish, French,
  German, Italian, Japanese, Portuguese (Brazil) and Spanish.
- **Translation catalogues refreshed** from qlcconsole's own sources,
  the first time since the rename: every string the app shows (7,400 more
  in the app's catalogue, the engine's messages among them) is now there
  for translators, and strings that changed keep their old translation as
  a hint. Nothing new is translated yet: those strings show in English.
  `make translations` refreshes them every release.
- **Novation Launchpad MK2**: input profile with its colours and
  channels, and a welcome message template.
- **31 fixture definitions from QLC+ upstream**: 28 new (Acme Deluge,
  Robe Robin T.5 Profile, Robert Juliat Dalis 860, GLP Matrix Eye 2 and
  4, Chauvet FXpar3, Equinox Fusion 140 / 260ZR, Starway SupraKolor and
  more) and 3 updated (American DJ Jolt 300, Cameo ROOT PAR 6, beamZ
  LCB244).
- **48 more fixture definitions from QLC+ upstream** (synced to upstream
  master of 2026-10-29): 44 new (American DJ Focus Spot Two, Briteq
  BT-Theatre 150EZ / 200TW / 261FC, Chauvet Ovation CYC 1 FC and Kinta
  HP, ETC ColorSource Fresnel V-MAX, Martin MAC Aura XIP, Varytec LED
  Theatre Spot 120 FC and more) and 4 updated (ETC ColorSource Fresnel V,
  Pro-Lights CromoWash100, Rockville Motionstrip RGBW, Stairville
  CLB2.4). The fixture library is now synced from upstream every release
  (`tools/sync-fixtures.py`), keeping qlcconsole's own definitions and
  edits. 1,791 definitions.
- **Engine and plugin fixes from QLC+ upstream master** (second intake,
  after 4.14.4): 35 taken, among them a Collection lasting as long as its
  longest member, an EFX that froze with a long fade in, paused faders
  resuming when they fade out, audio fade-out and end-of-stream fixes,
  a DMX dump past four universes, Peperoni USBDMX21 detection, an OSC
  feedback fix and new input profiles (Behringer X-Touch Compact, M-VAVE
  SMC-PAD). What was skipped or deferred, and why, is in
  [docs/dev/UPSTREAM.md](docs/dev/UPSTREAM.md).

### Added

- **Crackle, a new Dimmer effect.** Fixtures rest at a quiet level and, at
  random moments, one snaps up to the look's own level in the look's own
  colour and fades back to rest. Rate (pulses a second across the group),
  Rest, Peak, Attack, Decay and Seed; the same seed gives the same crackle.
  Unlike Sparkle (a flash that fades to dark) the colour stays the look's.
  See [Effects](docs/features/effects.md#dimmer).

- **The gate has a Linux leg (dev).** `check-all.sh --remote` also compiles
  and tests the commit on the Linux build host (GCC 14, Qt 6.8, as CI's Linux
  job), beside the Mac gate; the result line ends `linux=0 linux_qt=6.8.2` and
  `gate=0` needs it. And each pool run kills a dead gate's leftover `*_test`
  processes (over 1 h old, under `~/gates` only), logged in
  `~/gates/cleanup.log`.
- **Run the show from a game controller (Pad Run, 0.4).** The Run tab's
  **Pad:** button switches the controller between **Tools** (Focus mode,
  Refine, the follow spot, as before) and **Run**. In Run, hold LB (L1) to
  arm, then A (Cross) is GO, B Back, Y Sub GO and X Stop; the triggers pick
  the cue list and RS says what's next. The light bar turns orange while
  armed and flashes blue with a short buzz on a GO. It is the same GO as
  ⌘↩, and the same buttons on an Xbox pad or a DualSense. See Show control
  ▸ GO from the game controller.
- **Fire a hit and switch roles from the pad (0.4).** In the Run role, hold
  LB (L1) and press RB (R1) to fire the hit that is armed now (the
  narrowest place wins, as on a VC button); the voice says its name. Hold
  View + Menu for a second to switch the controller between Tools and Run
  with no laptop; a brush of the two does nothing (in Tools a short press
  is Focus mode, on release).
- **Walk the show from the stage (0.4).** In the pad's Run role, Menu
  walks the show: RT / LT step the cues (previewed in Design, never a GO),
  RB / LB step a cue's layers, View solos the layer or plays the whole
  cue, the sticks and D-pad adjust as Focus this cue does (each keep one
  undo step; View + B undoes), and holding Y tags the cue **Needs work**.
  The tag shows in the Show Tree, with a box on the cue's page, and is
  saved with the show. See Show control ▸ Walk the show from the stage.
- **Walk the show: level and the light itself (0.4).** While walking,
  hold LB (L1) and pull LT / RT to bring the walked layer's level down or
  up (A keeps it in the cue). Hold LB and use the sticks on a light the cue
  aims at a target to zero the light itself on it, and LB + A keeps it: its
  calibration moves, so every cue aimed with it uses it, saved where Venue
  focus saves (the venue applied, else the show). One undo step each. A tap
  of LB still steps back a layer. See Show control ▸ Walk the show from
  the stage.
- **Rig Overview owner filter**: an **Owner** box in the footer shows All
  fixtures, **House only** or **Ours only** (tour and rental), to see what
  the room gives against what travels. It hides drawing only.
- **People face the front of a turned riser** in the Rig Overview, not
  always the house.
- **Venue focus builds its own calls.** A show with no focus calls used to
  come up empty ("no fixtures to focus"). Now Venue focus, and a venue
  focus cue, build one call per stage target the show aims at, with the
  groups whose layers aim there, every owner, when it starts. They show in
  **Edit focus calls...** ("From the show: DH Tspots → DSC") and are saved
  with the show only if you save the calls. When there is truly nothing to
  focus, the cue and the buttons now say why.

- **The .qxw notice says how much, and can be turned off.** Saving a .qxw
  that holds what QLC+ 4 leaves out now names each kind with a count
  ("the Show Tree (3 cue lists, 24 cues)", "the focus calls (5 calls)"),
  covers the Teaching, Operate and web access settings and Effect Control
  widgets too, and has **Don't ask again for this show** beside **Save as
  .qlcc…**. See [Saving for QLC+ 4](docs/features/getting-started.md#saving-for-qlc-4).

- **Teaching mode** (File ▸ Show Settings…, [guide](docs/features/teaching.md)).
  A flag saved with the show for a classroom show. While it is on: a
  **TEACHING** chip in the footer (every view) and "(Teaching)" in the
  title; **Practice (scramble)…** appears (it is hidden, and refused, in a
  show that is not a Teaching show); real network output (Art-Net, sACN, OSC,
  WLED) is **held** until the instructor lets it through; the focus report
  names the lesson and whether a PIN was set. Going to Operate shows a quiet
  line and a Not ready entry, never a dialog; only when real output has been
  let through and a network output is patched, it asks "Run this show for
  real?" (not for `-p`, Open in Operate, kiosk or web access). The show's one
  **PIN** now guards turning Teaching off and letting output through, and
  **Going back to Design asks for the PIN** can be unticked to use it for
  Teaching alone. **Make Student Handout…** saves a `.qlcc` copy with Teaching
  on, the PIN, and the practice venues and their answer key left out; the open
  show is untouched. Optional lesson and handout link add a menu entry on the
  chip. A Teaching show also **holds USB and other hardware output** (not
  only network), **asks before its patch changes** (add, remove, re-address
  fixtures), and **Reset to Handout…** (Show Settings ▸ Teaching, behind the
  PIN) puts a student copy back to the way the handout was made: the handout
  carries its own state inside the file.
- **Course: songs and effects match the app.** Lesson 1.1's handout steps match the student page (Save As first, 15 steps); one cue list per show, a song a section (+ Section), is taught in Lessons 0.7, 1.1 and the Level 1/2 checks; Lesson 2.4 uses the effect browser's words (Built-in · Mine · This show, "based on", Runs: Loop).
- **One cue list per show, with song sections** (Q190). A production's
  **Numbering** says how its cues are numbered — Show.Part.Iteration
  (0.0.1 setup, 1.0.1 the first song), hundreds per song (Eos, MA), free
  numbers with sections by hand (QLab), or none — and the Show Tree and the
  Run tab show each song as a header row its cues fold under (*1 —
  Everybody Scream*), named on its page, with **Block at section start**.
  **+ Cue** and **+ Section** number to the scheme; a new show is offered
  the scheme its numbers already follow. **Merge lists into one…** turns a
  show built as a list per song (GO and Run played only the first) into
  one list: cues in order, numbers kept unless two clash (and said), each
  list's start Block so every cue plays as it did. Old shows load
  unchanged.
- **Where an effect came from, always visible**: the effect browser
  filters **Built-in · Mine · This show**; an effect you saved shows a
  small **mine** mark, the show's effect palettes the palette mark; one
  made from another has a grey **based on Fire** line, and hovering it
  lists the settings that differ. A one-off on a Show Tree layer says
  *one-off*, beside **Make reusable**. Picking one of the show's effects
  in the browser copies it into the look.
- **Build's search spans every section**: **Search palettes, effects and
  scenes…** over the navigator lists matches from Palettes, Effects and
  Scenes together, under headers with counts; a click goes to it in its
  section, and clearing the search goes back to where you were.
- **Any effect runs once, or N times**: **Runs: Loop | Once | N times**,
  **At the end: Hold | Release** and a **Length** (auto: the cue or chase
  step's time) on every effect, in the look editor, the effect designer,
  a Show Tree effect row's ⋯ and Build ▸ Effects' right-click (an EFX or
  RGB Matrix: Once is its Single shot run order). Before, only effects
  written as one-shots could stop.
- **Stack a movement and an intensity effect**, as the help now shows: a
  layer's Effect row (⋯ ▸ Set to, **Design a new effect…**) and the
  Workbench's **+ Effect ▾ ▸ Effect look…** add an effect beside the
  ones there; the designer's Keep on this layer no longer replaces an
  effect of another kind.
- **Drag a cue layer's look row onto another layer** in the docked
  Workbench to move it (⌥ copies), one undo step; press and drag moved
  nothing before, it selected rows.
- **Own speed has a setting.** In the look editor, an effect on **Own
  speed** shows **Own speed ×1.00** beside the Speed list: ×2 twice as
  fast, ×0.5 half. Every effect has it, also those with no speed of their
  own (Confetti, Matrix Sparkle); a change never jumps the effect.
- **Blind in Operate is the Blind view**: the plot, the studio and every
  fixture picture show the cue you are editing in the Show Tree while the
  stage plays the run; nothing on the wire changes. The footer turns blue
  and names the cue (docs/design/LIVE_BLIND.md).
- **The Blind view moves the cue's effects**: a dimmer pulse, a chase, a
  colour change or a mover's sweep in the cue in edit plays on the plot,
  the studio and the fixture pictures, on the view's own clock, while the
  stage plays on untouched. It runs only while the view is up and the cue
  has an effect.
- **Bring over QLC+ 4's settings, once** (asked): the first start that
  finds QLC+ 4's settings on the computer lists them and asks once
  whether to copy its recent shows (after qlcconsole's own), I/O and
  plugin preferences (default patch, hotplug, MIDI, Art-Net, sACN, OSC,
  DMX USB, uDMX) and the interface preferences that mean the same here
  (Virtual Console widget sizes, Simple Desk pages, slider style...).
  Never QLC+ 4's window layouts, never a setting qlcconsole already has,
  and QLC+ 4 itself is not changed; the status bar says what came over.
  **Settings ▸ General ▸ QLC+ 4 ▸ Bring
  over…** does it later. Fixtures, profiles and scripts still come from
  QLC+'s user folder by themselves. Help: Coming from QLC+ 4 ▸ Your QLC+
  4 settings.
- **Fixed lights and lasers point where they face** (board Q172, part A):
  a fixed light (no pan or tilt: a par, a laser) has the **Face** row,
  which aims it (Back upstage and level, Bottom straight down; a yoke tilt
  already set is kept). Dropped on a truss's upstage or downstage chord on
  the plot, a fixed light with no face yet faces that side, so a laser on
  the back of a truss throws at the cyc. One rule (`RigHeads::fixedThrow`)
  now gives the 3D view, the plot's footprint, Quick focus and the
  orientation diagram the same throw; Quick focus used "straight down".
  In **Aim & Mount**, **Points (° from DS)** and **Tilt in yoke** ("45°
  down", "level", "10° up"; the up arrow tips it up; type "10 up").
- **A laser looks like a laser** (board Q172, part B): in the Rig
  Overview a laser is a box hung in a U yoke (clamp, side plates, cross
  bar), its dark window and round apertures (one per beam) toward where
  it throws, lit in its live colour while the housing stays dark; Tilt in
  yoke tips the box between the plates and the yoke turns to its bearing.
  Its beams leave the window. A definition with no size gets a sky
  laser's 200 × 110 × 190 mm, not a 0.30 m stick. On the plot, the new
  **Laser / star projector** symbol (its own **Effects** section) is a
  Laser's Auto symbol: "Auto (Laser)" named only the type before.
- **PlayStation pads by their own names** (board Q170): with a DualShock 4
  or DualSense, Quick focus, Venue focus and Focus this cue call every
  control what the pad calls it -- on the controller map (Cross, Circle,
  Square and Triangle in their own symbols and colours, L1, R1, Share on
  a DualShock 4, Create on a DualSense, Options, the PS button), in the
  panels ("Cross or Return to save, Circle to revert"), in the warnings
  and in the voice. The map draws the touchpad and the light bar in the
  status lamp's colour; the Controller test window shows "buttonA · Cross".
  The pad is told by its make and model, else by its profile. An Xbox pad
  reads as before. Help: Venue focus ▸ On a PlayStation pad.
- **The PlayStation touchpad as a trackpad** (on a Mac, board Q170): one
  finger dragged nudges the light by how far it moves (the whole pad is
  about 4° of pan; on the target page it moves the target); two fingers
  up or down zoom, sideways focus, one of the two a drag, said once in the
  crew's word; a click says the light, as R3. A landing, lift or click
  never jumps the light, a resting finger doesn't creep, and nothing moves
  while every light is held.
- **The voice waits until you stop moving** (board Q171): in Quick focus,
  Venue focus and Focus this cue, a "where" line is held until no newer
  step has come for **Waits** (Off / 250 / 400 / 700 ms, 400 by default,
  beside Voice), so stepping through eight lights says only the one you
  stopped on, instead of a stale "Fixture 2..." played to its end first.
  A newer location line then cuts a stale one being said, and a warning
  cuts one at once ("Controller lost" never waits behind "Fixture 3 of
  8"). Saves, warnings and Say the light are never held or cut; a tool's
  first line and entering a focus call are said at once. Off is the voice
  as before.
- **Control Map: MIDI and OSC triggers, saved with the show.** Right-click
  a scene or effect in Build, or a cue list, cue or hit in the Show Tree →
  **Learn trigger…**, then press a key, pad or button (a MIDI note or CC,
  or an OSC message, on any input universe): it fires that thing with no
  Virtual Console widget. A cue list GOes, a cue is jumped to, a hit or
  function plays as the binding's mode says: **Toggle**, **Momentary** (on
  while held), **Start only** or **Stop only**. The control's light
  follows what it fires where the universe has a feedback line, as a VC
  button's does. **Connections ▸ Devices ▸ Show control & sync ▸ Control
  Map** lists every trigger, changes its mode and removes it. Saved as
  `<ControlMap>` only when there is one; QLC+ 4 skips it (the save check
  names it). Replaces the unsaved toggle-only prototype that went with the
  old Programming tab. With no trigger, input costs nothing more.
- **VC buttons fire Show Tree hits**: a button's function picker
  has a **Hits** section (each production's hits, by folder), whatever
  the type filter. The button keeps the hit itself, not just the
  collection that plays it: renamed, rebuilt, deleted and undone, it still
  fires it. Toggle and Flash as before; **Make VC page** buttons do the
  same. Older shows' buttons fire what they fired.
- **Show Tree hits fade in and out**: a hit's page has **Fade in** and
  **Fade out** (seconds). A VC button (Toggle or Flash) brings the hit up
  over its fade in and takes it away over its fade out; 0, the default,
  snaps on and off as before. Saved with the show; a cue pasted into Hits
  brings its fades with it.
- **VC effect controls**: a VC slider or knob in the new **Effect** mode
  moves one setting of an effect while it plays — **Speed**, **Size /
  Width**, **Rate**, **Offset / Spread**, **Direction**, **Intensity** or
  **Colour 1 hue**, found under each effect's own names (n/a where it has
  none) — on one effect palette, the effect playing on a group, or **the
  current effect** (started or selected last), so one fader serves every
  song. EFX and RGB Matrix functions count too. The value is a live
  override, gone when the effect stops; **Store** keeps it in the
  palette. External input feeds it; saved with the show
  ([design](docs/design/VC_EFFECT_CONTROLS.md)).
- **VC sliders and Speed Dials move speed masters**: a slider (or knob) in
  the new **Speed master** mode drives a master's **Rate** (middle = as
  set) or its **Tempo** between two BPMs, shows "100 %" / "128 BPM" (n/a
  on a following master) and follows the master moved elsewhere; a Speed
  Dial set to a master makes its time one beat and taps it. External
  input feeds both. A slider's properties no longer turn a Grand Master
  slider into a Level one.
- **People on the stage**: a **performer line** is a line target with a
  count of people spread evenly along it, each standing on the highest
  stage surface under them (a step's tread, a riser, the apron), with a
  mean height give or take a spread (each keeps theirs across reloads;
  Shuffle picks again) and a costume colour the rig view lights the body
  in. **Add ▸ Add People…** makes one; with risers selected it reads
  **Fill Selected Risers with People…** and makes a line along every
  tread (by spacing or so many to a row, staggered). Any line takes people
  in its dialog. Lines go in a **Performers** layer (its eye hides them,
  its lock holds them), a fill's lines are one set, and they ride their
  riser when it moves or turns. The rig view draws a small figure with
  fewer facets, so a crowd stays quick.
- **People on the stage, tidied**: a performer line in a set has **Costume
  and height for the whole set** in its dialog, so a choir's costume or
  height changes in one place; a fill's rows stay out of the aim-target
  lists (Look Editor, Aim palettes, focus calls, Focus mode) unless an aim
  palette uses them; a plain line made a performer line keeps its own
  heights. The focus report's Owner column (Tour, House or Rental) was
  already in the PDF, web page and Lightwright CSV.
- **Web access saved with the show**: **Connections ▸ Devices ▸ Show
  control & sync ▸ Web access** turns on "Start web access with this show,
  on port" (9999 by default), with **Reachable from other devices on the
  network** and **Users log in** (as **-wa**). Opening the show starts the
  server; opening one without it stops it, and another port restarts it.
  The box shows the address to open and whether it runs; a port another
  program holds is said there and in the footer, and the show opens anyway.
  **-w** / **-wa** on the command line still win for the whole session. A
  show without the setting saves and loads as before.
- **Help ▸ Troubleshooting ▸ Report a Bug…**: a short form (title, what
  happened, what you expected, steps) that opens the project's GitHub bug
  form in the browser, filled in. **Details that will be included** shows,
  editable, each part ticked or not: version and build, OS and processor,
  Qt, the view, the show's size in counts, the I/O plugin names; the
  layout report and recent log lines start unticked. The show's name and
  path, fixture and group names, the user name, the home folder (as `~`),
  IP addresses and passwords are never included. A report too long for a
  link is cut, with the whole on the clipboard; **Copy Report** works
  without a GitHub account. The app sends nothing itself. The repo's bug
  template is now an issue form (`.github/ISSUE_TEMPLATE/bug_report.yml`).
- **A "Coming from QLC+ 4" help page** (docs/features/coming-from-qlc4.md,
  in the help and linked from the README and the docs index): what stays
  the same, what a 4.x user gains, installing beside QLC+ 4 and what
  comes across from its user folder, opening a .qxw and going back, a
  table of QLC+ 4 workflows and where each lives now, and what's
  different or not here.
- **Save As offers QLC+ 4's .qxw** ("QLC+ 4 Workspaces"), starting on it
  for a show opened from a .qxw; the extension follows the type chosen. A
  .qxw save works as before.
- **Full Screen**, as QLC+ 4 had it: **View ▸ Full Screen** and Classic's
  toolbar, Ctrl+F11 (⌃⌘F on macOS, ⌘F11 too), and the **-f** / **-f
  resize** command-line flag. They went with the slim toolbar in July.
- **New… and Delete input profiles** beside Edit in a universe's patch
  editor, as QLC+ 4's Add and Remove: a new profile is saved in your own
  profile folder and used by the universe; Delete asks, then removes the
  file.
- **Settings ▸ General ▸ Start new shows in the Classic view** (off by
  default; this computer's). An opened show keeps its own view.
- **The DMX Monitor**, QLC+ 4's Monitor: each patched fixture's channels
  and values, live, a universe at a time, in a window of its own from
  **View ▸ DMX Monitor** and Classic's toolbar.
- **Saving a .qxw says what QLC+ 4 will leave out**: the Show Tree, the
  Lighting Studio's rigging, speed masters, a venue's house fixtures and
  the like, named once a file in the line above the tabs after the save
  (never in its way), with **Save as .qlcc…**.
- **A gate test that stock QLC+ 4.14.4 opens a .qxw saved here** with its
  fixtures, groups, channel groups, palettes and functions whole: QLC+
  4.14.4's own engine, built from a pinned copy of its source, reads a
  show the app saved (ui/test/stockroundtrip).
- **Always start with the plot locked**, in the menu on the Lighting
  Studio's lock button (off by default; this computer's): every show you
  open starts with its whole plot locked, without being marked changed.
- **Plot layers shows what holds each thing still.** While the plot is
  locked, every layer's lock is drawn held from above (the padlock faded,
  an up-arrow badge, a dashed outline, "Locked by the plot") with the
  layer's own lock still readable under it, and unlocking the plot puts
  back exactly what each layer had. An object held by its layer or folder
  shows ↑🔒, one locked on its own 🔒; its tooltip names every lock
  holding it, and the plot's right-click menu says when the plot does.
- **A Back view in every structure editor** (truss, bar, pipe and boom,
  electric, stand, tower, platform, group) and in the Rig Overview: the
  Front elevation seen from upstage, looking downstage, with stage left on
  the left. **View** lists Top, Front, Back, Side, 45°; in an editor
  ⌘1–⌘5 (Ctrl elsewhere) switch between them. In Back a fixture on the
  upstage face of a truss is drawn on top and is the one a click picks.
  Dragging, **Put on Face** (it sets the Back face), **Distribute**, the
  rulers ("from behind: SL ◀ ▶ SR") and the H / V / Z readout work as in
  Front, and text reads normally, not mirrored.
- **A [Performance](docs/performance.md) page**: how much one computer can
  drive, measured on a Raspberry Pi 5, a Linux i7 and an Apple M4 (about
  80, 256 and 768 universes of a load heavier than a real show; Art-Net at
  the full 50 fps to 32, 64 and 128 universes), with long runs, memory,
  input load, the method and the data. **Getting started ▸ Choosing a
  computer** in the help sums it up. The charts are made by
  `tools/perf/plot.py` from `docs/perf-data/`; the measuring tools are in
  `stresstest/`.
- **The performance page has the finished long runs**: the M4's 12-hour
  run of the scaled show (5 late ticks an hour, no memory growth) and the
  Pi 5's full five-hour runs, which show that the scaled show is more
  than a Pi 5 can run (a third of its ticks late).
- Developer: **a performance guard, `make perf`** (`tools/perf/guard.py`).
  In about 5 minutes it runs a Release engine under the stress harness at
  fixed loads, plus the hot paths' CPU cost per operation, and compares
  the numbers with this machine's own committed baseline
  (`docs/perf-data/baseline-<host class>.csv`, tolerances from measured
  noise); a slowdown past tolerance exits nonzero. `make perf-record`
  rebases a baseline on purpose. `make beta` / `make release` need a
  passing guard on the release commit. `tools/perf/nightly.sh` runs it on
  origin/main each night with a history (not installed anywhere yet; see
  [Keeping it fast](docs/performance.md#keeping-it-fast)), and
  `tools/perf/plot.py` draws its trend. New gate tests
  (`engine/test/hotpath`) count the work on the hot paths: a static look
  sends one frame and then none, a running scene is one fader of its own
  channels, start/stop and chaser steps leave no faders behind, a matrix
  computes one map per step, not per frame.
- Developer: **`make perf` measures a real rig, the Show Tree, power,
  drawing and web clients**, not only Generic RGB fixtures. A mixed rig
  (`qlcstress --rig mixed`: moving heads with 16-bit pan/tilt, gobos,
  prism and zoom, measured LED pars under a power cap, pixel bars and
  strips, dimmers, laid out across a stage with groups over it) runs as
  three new points (the mixed load, pan/tilt EFX, matrices over stage
  groups); new CPU-per-operation points time the rig's frame, the power
  estimate, a 200-cue tracking Show Tree (GO under load, an edit), a frame
  of the 3D rig view and the 2D plot (`ui/test/renderperf`) and one change
  sent to 50 web clients. New gate tests: an idle rig view and an idle 2D
  plot draw nothing on a 240-fixture rig; pan/tilt EFX moves the fine
  bytes; the power estimate of 960 fixtures adds up; the cap holds every
  par; a GO builds nothing; 50 web clients get every change.
  `make perf-record PERF_ARGS=--points=...` adds points to a baseline
  without rebasing the rest ([The mixed
  rig](docs/performance.md#the-mixed-rig)).
- **Course: a student page per lesson**, a short link to give the class
  (`https://sandinak.github.io/qlcconsole/class/1-1/`, and 0.1–0.8,
  1.1–1.5, the Level 1 check, 3.3, 3.6, 3.7, 3.10, plus a student install
  page). Each is everything a student needs for that lesson and nothing
  else: the show file to download, the steps with the lesson's pictures,
  the words, the exit ticket without answers and the at-home task, at
  about a third of the handout's length. They have their own plain layout
  (no sidebar, search or links into the teacher material, phone-width,
  light and dark, no JavaScript) and are left out of the course site's
  menu and search. Each teacher guide starts with its link and a QR code;
  `docs/course/tools/student-pages.py` checks the pages.
- **Course: Level 2, a lesson at a time** (`/class/2-1/` to `/class/2-7/`, `/class/2-check/`):
  **2.1 Tracking and Block**: what tracks into a cue (S / T / R / M,
  *Tracked in*, *Next cue receives*), **Release** on the verse's step
  tops, a **Cue-only** flash, the Solo as the **Block** hard start, the
  base cue. **2.2 Palettes**: *Used by*, a song's own palette (Duplicate,
  named for its job in the Look Editor, a folder per song), a note taken
  with one change. **2.3 Parts of a group**: the bridge as a call and
  response: a group set, child layers (right-click and ⇧-drop), Split and
  Merge. **2.4 Effects**: effect palettes of the song's own (the effect
  picker), a sparkle with its own colour, a wave, a speed master. **2.5
  Moving lights and lines**: a fan on a line target, crossed (Spread −5)
  for the button, colour wheels and rings. **2.6 Busking with Hits**:
  three hits, Make VC page, one fired live over the running verse. **2.7
  Sub-cues**: stomps inside the chorus on Sub GO and auto-follow; then
  the Level 2 check, one full song from a cue sheet. Each
  lesson's start and finish shows, pictures and
  every step are made and checked by
  `courseshow_test` (`levelTwoWithTheMouse`, `buildLevelTwoShows`,
  `levelTwoPictures`).
- **Art-Net TimeCode in**: a show follows Art-Net TimeCode (ArtTimeCode)
  as it follows MIDI timecode. Patch an Art-Net input and it is offered
  as a timecode source, in the footer's MTC chip and in Connections ▸
  Show control & sync. All four rates are read (24, 25, 29.97 DF, 30).
- **LTC (audio timecode) in**: pick **Audio input (LTC)** as the timecode
  source and a show follows SMPTE timecode played into the audio input
  (its first channel), at 24, 25, 29.97 DF and 30 fps, either polarity,
  the way it follows MTC and Art-Net TimeCode: the footer chip reads LTC,
  and Show control & sync shows the code and its sync health.
- **The patch list shows each fixture's gel**: a Gel column (a swatch and
  its value) in Fixtures ▸ Patch List, its CSV, XLSX and PDF, from the
  Colour set in Fixture Properties. It shows only when some fixture has a
  gel, so the crew knows what to cut for each fixed light.
- **Help answers the QLC+ forum's common questions**: Coming from QLC+ 4 ▸
  *Questions QLC+ users ask*: a fader that overrides and lets go (Monitor
  and reset), ⌘D Dump DMX values, Flash's Override priority and Force LTP,
  and sending MIDI CC out.
- **File ▸ New from Template**: start a show from a ready-made one. The
  first is the course's **Show-choir stage (classroom)** (the rig, groups,
  stage targets, colours and levels, nothing patched to an output). It
  opens untitled, so Save asks for a name.
- **File ▸ Show Settings: open in Operate, and an Operate PIN.** "Open
  this show in Operate" opens the show ready to run (as -p does). A PIN
  of 4 to 8 digits keeps a running show in Operate: going back to Design
  asks for it, and Live Edit is off. It's saved with the show as a salted
  hash. Show Settings is the home Teaching mode's settings will share.
- **Menu keys**: Save As is ⇧⌘S (Ctrl+Shift+S) and Quit ⌘Q / Ctrl+Q on
  every platform, Windows included; Edit ▸ Undo and Redo show their keys
  (⌘Z / ⇧⌘Z; Ctrl+Z, and Ctrl+Y / Ctrl+Shift+Z on Windows); Settings… is
  called that on every platform, the Mac's application menu included. A
  new Virtual Console slider moves from ⇧⌘S to ⇧⌘U.

### Changed

- **One GO path** (developer-facing, the first piece of 0.4 "Run the
  show"): every GO, Back, Sub GO, Stop, Load... from the keys, the Run
  tab, a VC Cue Runner, the pad, the Control Map, a focus-call cue, OSC
  and MSC now enters through `ShowControl::run()` and is guarded in one
  place, `App::runCommand()` (the preview hold, the Operate offer, the
  notices). Nothing looks different; a GO that finds nothing to play no
  longer stops the Show Tree preview. See docs/design/RUN_COMMANDS.md.
- **A wave's Once is one whole cycle, and its Length is that cycle.** A
  Breathe, Dimmer Phaser, Colour Phaser or pulse set to **Once** (or N
  times) plays whole cycles at its rate and ends where its wave does: a
  Breathe on its floor, not wherever a time cut it off. Its **Length** in
  the Look Editor (and **Runs ▸ Length…**) is one cycle in seconds; type
  5.5 for a 5.5 s breath and the rate follows (1 ÷ length). Changing Runs
  while it plays starts the run again.
- **An effect setting's number takes a typed value**: click the number
  beside a setting's slider in the Look Editor or the effect designer and
  type an exact value in the setting's units and range.
- **Show Tree edits on a long list are quicker**: an edit works out again
  only the cues it changes (the edited cue and those tracking from it, up
  to a block or a value of their own), not every cue in the show. One
  look changed on a 200-cue tracking list over stage groups went from
  about 110 ms to about 40-60 ms of CPU (`make perf`, showtree_edit_200cues).
- The Rig Overview (3D view) keeps to a frame budget: with Live on in a
  running show it asks for no more than about 40% of one core (the rate follows
  the CPU a frame costs), draws light frames (no supersampling) while values
  move fast and one full-quality frame when they stop; a still show draws as
  before. A fixture with a gel (patch list, Gel column) throws its beam and
  lens in that gel's colour. A stage full of performers draws about 45% cheaper
  (their faces are kept between frames, small ones drawn with fewer sections).

- **Course Lessons 2.4 and 2.5 teach the fixed effects.** 2.4's extension
  drops a Color Chase on the cue (every layer moves, each at its own
  level, box by box); 2.5's fans the USTs on the Riser Line; the "Change
  effect…" step is gone from the handouts.
- **The save buttons say where an effect goes**: "Save as Effect…" is
  now **Save to My effects…** (on this computer, for any show) and "Save
  as palette…" **Save in this show…**.
- **Show Tree: a cue list's mode is a flag**, not words in the second
  column: **⇢** (Tracking) or **B** (Non-tracking) under **M**, the words
  on hover. The column beside the names starts narrower.
- **Show Tree: skip a cue from its right-click menu.** **Skip cue** /
  **Unskip cue** acts on every selected cue in one undo step; a skipped
  cue stays in the list, grey, struck through and marked. The tick box on
  every cue row is gone (⌘/, the cue page and `skip` still work).
- **Show Tree: Mode and Release on the right-click menus.** A cue's
  **Mode ▸** (Track / Block / Cue-only, the selected cues in one step);
  a layer's **Release (leaving this cue)**, in the tree and the
  Workbench, which also has the cue's **Cue mode ▸**.
- **The rig shows the targets the cue uses**: the plot and the Rig
  Overview draw the targets the cue on show aims at (Live: what plays and
  Build's loaded scene; Blind: the cue in edit); all of them when nothing
  is on show, or with **Show ▸ All targets**. A target just placed stays.
- **Effects take edits while they play.** Changing an effect in the
  designer while a cue or scene plays it changes the rig at once (no
  restart); Cancel puts it back, Update keeps it. A running RGB Matrix
  turns round when its direction is changed.
- **Save as palette asks no name first**: the effect's own name, typed
  over in place in Build ▸ Effects.
- **Renaming in the Show Tree selects the words**, not the cue number
  ("Chorus" in "1.2.0 Chorus").
- **Design: the latest action wins.** Selecting a cue in the Show Tree
  (or clicking the one selected) shows it on the stage, also after GO;
  GO shows the run; a cue clicked in the Run tab in Design shows that cue
  and puts it on standby. Before, selecting after GO stayed off stage
  until Play.
- **Blind is blue, one blue, and only Blind**: the button, the footer
  (with its words back: what Blind is doing), the Show Tree's and the
  docked Workbench's line while editing is blind. The Run tab's DESIGN
  chip takes the theme's colour. **Blind moved to the View menu** (from
  Control).

- **A strip's Tilt tips its light up** on every upright face (Front, Back,
  Stage left, Stage right); on Back or Stage left a positive tilt used to
  point it down. The file keeps the old sense, so a show saved before
  opens with every bar where it was, and an older qlcconsole still reads
  a show saved here.
- **The help's Control Map section says it isn't in the app**: its "learn"
  entry went with the old Programming tab's function list, and the README
  no longer offers it. A MIDI or OSC control fires a function through a
  Virtual Console widget's external input, as in QLC+.
- **Course: Level 0 is lighting concepts, before any app.** Seven short
  lessons with no computers (20–30 minutes; two share a period) teach the
  why before the how: 0.1 why we light a show (the six jobs of light, the
  crew), 0.2 what light does, 0.3 building a look (front, fill, back,
  side, wash, special), 0.4 what the audience reads, 0.5 lighting a song
  (sections, a song map, lighting the staging), 0.6 anticipation and
  momentum (builds, hits, the button, pacing), 0.7 running a show (calls,
  standby / GO, busking). The virtual stage moves from 0.2 to **0.8**
  (`/class/0-8/`). The Level 0 check adds a song map: every change with
  what the audience should feel. Every app lesson (Level 1, Level 3's
  written lessons) now opens with a short *why* linked to the concept it
  applies, and the glossary has the concept words (busking, look, cue,
  build, sting, button, standby, call, contrast, wash, special,
  silhouette and more).
- **The project's direction is written down**:
  [docs/project/STRATEGY.md](docs/project/STRATEGY.md) (what qlcconsole is
  for, the roadmap to 0.5, the guardrails and what it won't build), and
  [SUPPORT.md](SUPPORT.md) now says what qlcconsole promises QLC+ 4 users.
  Questions about qlcconsole, its QLC+ 4 parts included, go to this repo's
  issues rather than the upstream forum.
- **The docs moved out of the repository root**: design notes and reviews
  to `docs/design/`, developer docs (RELEASE, the test map and matrix,
  upstream intake, the generator API, the rig test plan) to `docs/dev/`,
  TODO, DONE and the strategy to `docs/project/`; [docs/README.md](docs/README.md)
  lists the layout. Fork-only developer scripts (`artnet-config.py`,
  `artnet-probe.py`, `rdm-sim.py`, `drift-test.sh`, `soak-mastertimer.sh`,
  `help-shots.sh`) moved to `tools/`; stray backup files left the root.
- Developer: `tools/check-doc-links.py` fails the gate and CI on a
  relative link in any tracked Markdown file that points at a missing
  file.
- Classic QLC+'s main toolbar has the DMX Monitor where QLC+ had its
  Monitor, then the Rig Overview, the address tool and Full Screen.
- **The course site has no teacher material**: the teacher guides, slides
  outlines, course plan and volunteer pages are read on GitHub, and the
  site's links to them go there. The site's build fails if one comes back
  (`student-pages.py --site`).

### Fixed

- **Loading the I/O plugins could crash** when a folder in the plugin
  directory had a plugin's name (as in a build tree): the "duplicate" it
  resolved to was the same library, and unloading it freed the plugin in
  use. Folders are skipped, and the same library found twice is kept once.

- **A show saved here no longer loses an effect on its second save.** An RGB
  matrix whose script isn't installed on the computer is kept as it came;
  that copy carried the file's XML namespace, so saving it again wrote
  nothing. Save, reopen, save now gives the same file.

- **An effect's run count and length from a damaged show are clamped.** A
  huge or not-a-number Runs or Length was turned straight into a whole
  number, which C++ leaves undefined (a Release build could read anything);
  it now reads as the nearest allowed value.

- **Show Review's no-light-zone check reads a UST where it points.** A
  head that points with pan DMX 0-127 and spins above it (the two-arm
  beam) was read over the whole channel, so PWR-11 tested a quarter turn
  off: a UST aimed into a zone could pass, one aimed away could be flagged.
  The check now reads pan and tilt across the pointing band the fixture
  declares, as the rig views and the move-speed checks do; heads without a
  band read as before.

- **Heads whose pan spins past half the channel are drawn where they
  point.** A two-arm beam (the USTs) points with pan DMX 0-127 and spins
  with 128-255. Its DMX was right, but the Rig Overview, the plot and the
  pan/tilt readout read the channel over 0-255, so a light aimed straight
  downstage was drawn a quarter turn off, at the wings: in a line aim of
  *T-Spots + USTs* only the spots seemed to reach the line. Every view now
  reads the pointing band the fixture declares.
- **The app could freeze when a game controller was used.** A button
  pressed and let go within one frame could lock up the whole app for
  good (seen with a pad on 0.4.0 build 2825). The input patch now passes
  the press on only after it has let go of its own lock, and a test fails
  fast if any input path locks up again.
  reads the pointing band the fixture declares. Real move speed and the MOV
  checks time such a head along that band too, not the whole channel.
- **Play and Solo on the Show Tree's cue and layer pages.** They were only
  in the Workbench docked in the tree, so a cue opened the usual way (a
  click) had neither. Now both pages have them: Play / Stop for the whole
  cue, Solo for the selected layer alone — it follows you from layer to
  layer and turns off when you leave the cue. In Operate they (and the
  docked Workbench's Play, which used to vanish) stay in view, greyed,
  saying why. A test now fails if they go missing again.
- **A big show takes as little memory as before effect fades.** The
  effect fade (0.4) had made the engine's record of each channel a look
  plays 8 bytes bigger: about 15 MB more at 128 universes. It is back to
  its old size, and the build now fails if it grows again.
- **No more crash in the Run tab as GO leaves a cue with sub-cues.** The
  Run tab (and the VC Cue List, the phone Run page and the standby line)
  asks what Sub GO plays next several times a second; if GO moved the list
  off a sub-cue step, or the list stopped, in the middle of that question,
  qlcconsole crashed. The answer is now taken from one look at the cue
  playing.
- **`qlcconsole --version` and `--help` work with no display** (ssh, a
  headless Pi): they answer before the application window system starts,
  where they used to abort in Qt's xcb plugin.
- **Performers no longer come and go in the Rig Overview** (and the plot):
  the cue scope (Show ▸ All targets off) was hiding the people along with
  the targets the cue does not aim at, so they vanished and returned as
  cues changed while their layer stayed visible.
- **A Breathe no longer flashes the look's level before it starts.** A
  scene with an effect holds its output until the effect's first frame
  (a frame or two; at most a quarter second), so a Breathe on a look at
  20% starts on its floor instead of flashing the 20% first.
- **A Once effect plays again in each cue that sets it.** The same Once
  Breathe in three cues in a row (a cue copied in place) breathed in the
  first only: the copies share one engine, which stayed done. Each new
  start of a scene carrying it now starts it afresh: a cue's GO, a hit
  fired again, a chaser step. A cue that only tracks it through, and sets
  nothing of its own on that layer, leaves it as it is.
- **Breathe and the Dimmer Phaser breathe white pixels and dim once.** On
  a light without a dimmer (the step tops) the effect scaled the look's
  colour twice, so it sat near black for much of the breath, and it turned
  the white pixels off. It now scales the look's colour and white once,
  from the look's own level.
- **An EFX keeps its spacing when fixtures change while it runs.** Adding,
  removing or moving a fixture in a running Serial or Asymmetric EFX
  re-spaces them at once, not at the next restart.
- **Pixel boxes, effects and beams the course found (Level 2).** A pixel
  box's white-only pixels (the XL-450's 30) light from a look: a colour's
  white lights them (White does, Red doesn't), dimmed by the look's Dimmer.
  One effect on several layers -- the same effect palette on two layers, or
  an effect on the whole cue -- now moves every layer's lights, each from
  its own layer's level (only the first layer moved). **Color Chase**'s
  speed is in fixtures a second along the line, so over four pixel boxes it
  goes box by box instead of crawling pixel by pixel. A beam standing on
  the deck aimed at a **Line** lower than itself lights the people on the
  line (it was sent tilt 0, level, out over the house). A new effect palette
  starts as *New Effect* and the effect picker opens by itself, also when
  the Look Editor was closed (it could start with the last effect's name).

- **The Lighting Studio plot draws the stage's real size**: a 50 ft stage in metres is 15.24 m, not 15 -- the outline, centring, centre line and the off-grid count use it. The structure editor's cursor readout (H / V / Z) now solves at the pixel its depth came from, removing a 0.5-1 px error on a slope.
- **The Lighting Studio lines up with itself.** The rest of the alignment
  audit: the grid ends at the stage's edge and sits in the middle of the
  canvas when the plot is turned 90°, and fixtures re-place with the turn;
  **Snap to** 1/2 and 1/4 are the step a move snaps to (they only switched
  snapping on) and a fixture snaps by its centre; a free fixture's icon is
  centred on the point its light and aim lines start from, in Top, Front
  and Side, and Align lines those centres up; a fixture's name label
  clicks and repaints upright at 90°; the selection halo no longer leaves
  traces zoomed out. In the structure editors and the Rig Overview a click
  picks a fixture on the shape that is drawn (a lantern, a mover's yoke, a
  twin's every head, a thick bar's full width), at 45° what is in front of
  it; a turned frame's bar ends lie on its body; the rulers are drawn over
  the rig; the Rig Overview's ruler and the H / V / Z readout count from
  the centre line (or ⌖ 0,0), like the plot and the target readouts; the
  studio group editor keeps the spot you grabbed under the pointer and
  rules its grid in round steps of the show's units.
- **A scene played as it is (▣) in the Show Tree can be released.** Its
  layer had no Release, on its page or in the Workbench, so a scene added
  with + Scene tracked on to the end of the list; now it leaves when the
  cue it is released in is left, as any layer does.
- **An EFX or RGB Matrix made in Build is in the Show Tree's Library at
  once** (also renamed or deleted), not on the next visit.
- **A cue time typed and not yet left is what GO plays.** A fade or hold
  typed (or stepped) in the Show Tree's cue page or the Workbench's step
  header, with the field still open, only applied after moving away and
  back; GO, Play and every GO from elsewhere now commit it first.
- **Picking another effect always plays it.** A look with a release time
  (or a scene with an out-transition) kept its old effect running; in the
  Show Tree a new pick only changed the settings, not the running effect;
  picking one preset or WLED effect after another left the old one's
  settings on screen.
- **Shows tab, from a review against QLC+ 4.14.4**
  ([SHOW_MANAGER_PARITY.md](docs/dev/SHOW_MANAGER_PARITY.md)): a click on
  an empty part of a track moves the playhead again, as in QLC+ 4 (a drag
  still selects); Undo no longer carries one show's history into another
  show or document; deleting a function a show uses no longer leaves a
  stale block that the next zoom or drop could crash on; a plain click on
  a chase block no longer nudges it or marks the show changed; renaming a
  track renames its intensity level too, so a Virtual Console slider
  shows the new name.

- **Several fixed lights can be tilted up together**: Fixture Properties
  for more than one fixture held their tilt at level or below.
- **The power estimate is three times cheaper and no longer holds the
  engine back.** In Design mode the status bar re-estimates twice a second
  while levels change; on a 960-fixture rig that took 3 ms, almost all of
  it a text search run on every fixture's (empty) lamp name, and the
  engine's next frame waited for it. Now 0.9 ms, and the engine waits only
  for the values to be copied. Fixture groups with hundreds of pixels
  list their fixtures in linear time (a Show Tree edit on a big show,
  15% faster).
- **An idle show no longer uses several cores redrawing the rig.** With
  the Rig Overview open and Live on, its timer redrew the whole rig 25
  or more times a second whether or not anything had changed: a show
  left open overnight used about 3.8 cores for 19 hours. The view now
  redraws only when a channel it draws has changed, the rig was edited,
  or a gobo, prism or flame is turning, and not at all while its window
  is hidden, minimised or covered. A running show looks the same at the
  same frame-rate cap. The power estimate in the status bar likewise
  re-estimates only when a level, a circuit or the show changes. Idle,
  a 206-fixture show with the Lighting Studio and Rig Overview up went
  from 4.6 cores to 0.04.
- **QLC+ 4 deleted fixtures from a .qxw saved here** (test matrix C2).
  It has no unpatched fixtures, and read each of the Inventory's as
  patched at universe 1, address 1: it kept the first and refused the
  rest -- and any fixture really patched there, with what used it (a
  scene's values, a channel group), lost for good once saved in QLC+.
  A .qxw now keeps the Inventory in a `<StagedFixtures>` element QLC+ 4
  reads past; qlcconsole reads it back, the .qxw notice names it, and
  the stock QLC+ 4.14.4 gate test has an Inventory fixture at universe 1,
  address 1. A .qlcc is unchanged.
- **Windows: old QLC+ user data never came across** (test matrix M2).
  The merge of `%USERPROFILE%\QLC+` into qlcconsole's folder used HOME,
  which a Windows desktop session doesn't set, so it wrote
  `\qlcconsole` at the root of the current drive (`C:\qlcconsole`, the
  install folder); and its "links" were Windows shell shortcuts named
  `*.qxf`, which no loader can read ("Resource error" at every start).
  It now works under `%USERPROFILE%`, copies the files once (a copy
  removed stays removed, a file of your own wins), and replaces a
  shortcut an earlier build left. Tested with the Windows layout
  simulated, so every platform's gate runs it.
- **HID pad profiles**: your own went to
  `Library/Application Support/QLC+/HIDProfiles` under the home folder
  on every platform (stock QLC+'s folder on a Mac; a stray `Library`
  folder on Windows and Linux); they are now in qlcconsole's user folder
  (a Mac still reads the old one). And the installed Xbox profile is
  found on Windows and Linux: the plugin looked for the macOS bundle's
  `Resources/HIDProfiles` everywhere.
- **Memory**: about 75 KB a show open no longer leaks (test matrix
  L1-L4; m2leak under LSan on Linux, 10 open/edit/run/close cycles:
  75,105 bytes a cycle before, 6 after; the menu's QActions after 10
  cycles 6,876 before, 261 after): a generic dimmer's
  definition outlived its fixture; building an RGB matrix started the
  audio capture (an FFT plan and a beat tracker) through a temporary
  RGB Audio's destructor; a fixture definition file that could not be
  opened leaked its file object (once per definition a show names that
  isn't in its folder); and the Fixture Manager's group menu kept every
  old action (1,323 more QActions per show open). At quit, a Focus
  session's light layer no longer calls into the destroyed show (test
  matrix L7: 3 UBSan reports at quit before, 0 after), nor the update
  footer into its half-destroyed label.
- **Thread safety** (test matrix TSan L2, L4, L5): the universe's value
  arrays are never shared, so a frame no longer reallocates one under a
  per-channel read from the GUI (Build's power estimate, the plot); an
  external beat that came in during a timer tick was lost at its end and
  is now the next tick's beat; a running function's elapsed time, read
  by effect scripts from the GUI thread, is atomic.
- **Art-Net sequence per node** (test matrix N1): each node counts its own
  ArtDmx Sequence 1, 2, 3..., however many nodes this console sends the
  same Art-Net universe to (DanceHysteria 0.6: 18 nodes on universe 0,
  each saw it jump by 18).
- **A stock show's network patch with no interface named** (`UID="None"`,
  a line number; test matrix C7) was bound to whichever interface this
  computer lists at that number -- another network -- and saving wrote
  that network into the show. It now follows the patch's target address,
  or waits, kept as it was, for you to patch it.
- **Collect for Transfer takes the gobo swaps' pictures**: your own gobo
  pictures (from your gobo folder or a file anywhere) go into `images/`
  with the rest and the collected show names them there; a gobo from the
  app's library stays a name. A swap's picture beside the show is saved
  relative to it.
- **Web access on a Pi**: an SSID or password typed on the network page
  is passed to nmcli whole; it was split on spaces ("My Show Net" became
  three arguments, and a password could add nmcli options), and the
  hotspot's name kept literal quote marks.
- **`QLC_SHOW_DEBUG`'s log** is written to `showdebug.log` in the user's
  qlcconsole folder instead of the fixed `/tmp/qlc_showdebug.log`, a name
  another user of the machine could take first (red team L3).
- **Heavy Art-Net input no longer starves the GUI and web access.**
  Every input value on channels 128-255, from any plugin, rebuilt the
  effect scripts' whole "midi" data (thousands of values per input
  universe); 16 universes of changing Art-Net did that ~90,000 times a
  second on the main thread, and a web client waited seconds for an
  answer. It is now rebuilt once per tick, when effects read it. And each
  frame of input now reaches the main thread as one hand-over per
  universe instead of one per value. On the Linux test machine, with 16
  universes of Art-Net coming in: web round trip 2 s -> 41 ms (as idle),
  CPU 2.2 -> 1.2 cores, no late timer ticks (was ~23 per 2 minutes).
- **Opening the app no longer sends Art-Net polls onto the network by
  itself.** A show saved with Connections in front polled every interface
  (ArtPoll, broadcast) as the window opened, patched or not, and so did a
  headless (offscreen) run. Arriving at Connections yourself still polls
  once; **Rescan** always does; open Art-Net outputs poll as before.
- **Re-addressing a fixture on universe 129 or above moved it 128
  universes down** (the address kept only 7 bits of the universe; QLC+
  has the same mask). Loading a show was not affected.
- **A fixture past the 1024-universe maximum is refused**, with a message,
  instead of being added with no universe under it (an RGB matrix on it
  crashed the app). Patching or moving one there is refused too.
- **A fixture put on the back face of a platform's frame group jumped to
  the front face** the first time it was dragged in a structure editor.
- **A Virtual Console Flash button on a Show Tree hit played nothing**:
  only scenes flashed, and a hit is a collection. Flash now plays the hit
  while held and lets go on release; a hit already on stays on.
- **A flaky test steadied**: AppViews_Test's GO-holds-the-preview test
  (and the two GO tests beside it) read a dimmer's output from the live
  universe array, which the output thread zeroes at the start of every
  frame before writing it again; on a loaded machine a read landed in
  between and saw 0 for a dimmer at full. They now read a whole frame
  (the copy taken under the frame lock), and wait for the run to stop and
  the Show Tree's sweep to fire instead of a fixed 400 ms. VenueRig_Test's
  not-ours-on-the-real-tick test read one value the same way and now
  reads a whole frame too.
- **No test can put a window, or a crash dialog, on the screen** (for
  developers): every test.sh, unittest.sh and every test program itself
  (engine/test/common/testguard.cpp, linked into each) run Qt offscreen
  unless QLC_TEST_REAL_SCREEN=1; a crashing test program on macOS exits
  without ReportCrash's "quit unexpectedly" dialog (QLC_TEST_CRASH_REPORTS=1
  keeps it). The gate fails when a test.sh or a test program lacks the guard
  (platforms/linux/check-test-guard.sh, with its own self-test).
- **sACN (E1.31) universes above 255 had no multicast address**: the
  default group was written 239.255.0.<n>, which is no address from
  universe 256 on, so such a universe's output went nowhere and its
  configuration dialog could crash. It is now 239.255.<high>.<low>, as
  E1.31 says; universes 1-255 are unchanged.
- **Art-Net**: an ArtPoll answered from an interface with no hardware
  address (a VPN tunnel, some USB adapters) was 5 bytes short, with its
  later fields out of place; every universe's first ArtDmx now carries
  Sequence 1, not 0 ("not sequenced"), above Port-Address 3 too; and a
  QLC+ workspace from before 2016 whose output IP was saved as its last
  two or three octets ("3.11") sends to the right address again.
- **A Script line with a syntax error no longer runs half of itself**:
  `setfixture:1 chanel:2 val:255` (a typo) set channel 0 of fixture 1 to
  0. A line the editor marks as an error now does nothing. And
  `wait:random(5)` (no upper bound) is reported as an error instead of
  waiting 49 days.
- **OSC feedback with no path** sent an empty datagram to the feedback
  target; it sends nothing.
- **Unpatching a universe could wipe another universe's output settings**
  (an Art-Net or sACN target, a port) from the next save, and left its
  own behind for the next line it was patched to: every plugin passed
  the line and the universe the wrong way round (also in QLC+).
- **RDM**: a SET to a device whose UID reads as a number (000000000001)
  carried a stray byte, and a discovery branch with no range could crash.
- **A web access upload that isn't a show no longer empties the console**:
  the open show was cleared before the file was read. And a show opened
  from a file after one sent over web access can run Script programs
  again (if allowed); the web mark stuck.
- **Importing from another show kept every member of a collection**: when
  the imported ids chained (one landing on the id the next one had), a
  member was dropped.
- **Code coverage campaign** (for developers): coverage.sh measures the
  whole build, the plugins and web access included, with branch coverage
  and a per-file table; the gaps that matter (show files, output, the
  network plugins, the Show Tree, venues, focus and Refine, web access
  auth, scripts) have new tests, and the bugs above came out of them.
  Numbers and how to reproduce them: docs/dev/TEST_MATRIX.md, "Coverage".

### Known issues

- **Not yet tried on real hardware:** the DualSense adaptive triggers and
  touchpad swipes (the strengths and swipe distance are first guesses),
  encoder presets on a real encoder controller, the Stream Deck + in a real
  Companion, and a third-party "Edge" pad's back buttons (they send nothing
  until programmed on the pad itself).
- **Crackle** pulses up to the look's level from a lower Rest level; it
  can't rise above the look.
- **Tested less than usual for this beta:** the thread-race (TSan) and
  ten-times random-order runs, and the Windows installer checks, didn't run
  on this build (CI's own Windows tests did). The macOS-style test variant
  still crashes offscreen without a real window, as on 0.3.0.
- **Open questions** on a few edge cases: an effect fade typed on the
  command line works in Operate; a real GO while Blind is on still sends
  QLab out; switching to Operate from the phone page may ask Teaching's
  question on the console; Add Fixture says nothing when a fixture is
  refused past universe 1024.

## [0.3.0] - 2026-10-26

qlcconsole 0.3.0: the Build tab and its Workbench (scenes, collections and
chasers edited as layers, shared with the Show Tree); the Classic QLC+ /
qlcconsole / Everything views and Upgrade This Show for older QLC+ shows;
house rigs, Quick focus, Venue focus and its per-venue corrections, Focus
this cue and stage marks for
touring a show between rooms; plot symbols and output rules on fixtures;
Eos shows imported with their special circuits and subs; skip cues, cue
colours and move in black on the Show Tree. Developed as 0.2.2: notes and
tests that cite "CHANGELOG 0.2.2" mean this section.

Release candidate 2 adds, from testing RC1: the Stage layer (stage marks
and the apron as pieces of their own) and the Rig Overview footer; the
Focus menu, its reasons and names, and Voice detail; one connection window
in Connections; a controller asleep or woken never failing silently; Plot
layers following the plot and nesting by mount, with locks per object and
per layer; the Classic QLC+ Functions tab without the Show Tree's own and
the scene editor's General above its sliders; Classic QLC+ saying when a
show plays Show Tree content; and faster Matrix effects.

Release candidate 3 adds, from testing RC2: the venue chip in the footer
and one venue menu wherever it opens (the chip, View ▸ Venue…, Focus ▸
Venues), amber with a count when the venue clashes; an apron that can sit
on the floor and stays deck when hidden; placing on a locked layer asking
where the object goes; the patch list grouped, filtered and exported to
Excel, with labels on tape; Connections' Overview folded into Devices,
and the Fixture Manager patching a universe in the same connection window;
and the connection window's MIDI input channel no longer one off.

Release candidate 4 adds, from testing RC3: the Labels dialog picking a
Brother PT-P710BT on the Mac automatically and starting on its preset and
printer; unpatched rows in the patch list showing "— not patched"; and a
steady RDM flag on Art-Net nodes whose poll replies carry a junk status
byte. From the test matrices: a damaged show file says so and is never
saved over; impossible universe numbers are refused; Office.qlcc no longer
opens already modified; numbers read with either decimal mark; the rig
view stays memory-safe across New, Open and deleting structures, and drops
junk plot zoom and flags; malformed Art-Net, RDM and E1.31 packets from the
network are dropped instead of read past their end; bad chaser and
sequence step numbers in a show file are refused; the RDM DEVICE_INFO
sensor count is read from the spec's offset; and the tests run clean under
ASan and UBSan, with no generic fader test hang. On Windows, the Build
outline, Build ▸ Effects and the Show Tree Library refresh when the show
changes (signals across DLLs), and CI's Windows tests now fail the build.

Release candidate 5 fixes, from testing RC4: the Focus screen no longer
changes its layout as the controller's buttons change what it says (nor
does Focus this cue); the voice falls back to the computer's own output
when the chosen "Voice to:" output is gone, instead of losing every line;
and Fixture Properties' orientation diagram draws a fixed light where it
really throws. From the test matrices: an RGB matrix whose script isn't
installed keeps it through a save; Save As to another folder keeps the
truss and tower pictures with the new show; four thread races found by
ThreadSanitizer (stop-all on File ▸ New or Open, a chaser's runner, the
run-state flags, Blind); and the show-file tests fit CI Windows' time.

Release candidate 6 fixes, from the overnight fuzzing and mutation runs:
a show with a fixture claiming more channels than a universe holds loads
it unpatched instead of writing past the universe; a fixture definition
with a huge head channel number no longer reads past its mode;
Connections ▸ Universes lists only the open show's universes, however
many shows were opened, and renames the universe picked; and new tests pin
the venue's fixtures after it is turned off or the show replaced, a Show
Tree of only productions, and a not-ours range's end.

Release candidate 7 brings the in-app help up to date with 0.3.0 (an
audit of every feature against the code; three pictures retaken and now
regenerated with the rest) and fixes: a chaser step's Fade and Hold take
either decimal mark, as the other time fields already did; Collect for
Transfer carries the show's pictures with it; and Set Mounting Height…
asks in the show's units. Two labels say what the app really does: the
autosave file names in Settings and the Patch List… tooltip.

Release candidate 8 is a security and packaging release, with fixes
from testing RC7. Security, from a red-team review (board Q175): **web
access listens on this computer only** (`--web-bind` opens it to the
network), and from anywhere else a browser can look but only a
logged-in user (`-wa`) with the right level may change the show; pages
on other sites can't drive it. **A Script's `systemcommand` is off by
default**: it runs a program only with Settings ▸ Advanced ▸ Allow
scripts to run programs on, never for a show that came in over the web,
and previews never run scripts. Malformed OSC packets, short or unknown
web commands, a huge upload and quitting with a browser open no longer
crash or hang the console; names in the web pages and in exported CSVs
can no longer run as code. Packaging (board Q177): the Mac app no longer
carries the build Mac's own fixtures and scripts; every installer ships
its licence texts and runs headless, and passes a new pre-release check
with no waiver; the Linux AppImage runs without Qt installed; on
Windows, an LGPL FFmpeg, one install per user, and an uninstaller that
removes the settings. On the plot: a locked plot or layer moves nothing
when dragged, aim targets included; the rulers count from the centre
line and hug what they measure; Align and Distribute line up centres
and keep heights; Plot layers selects every row picked; and lasers show
on the 2D plot. On the run: GO, Back and Sub GO stop the previews first,
so only the run reaches the stage, and a game pad's A and B no longer
step running chasers. And the main window follows every resize again
after a panel was moved to its own window.

### Added

- **The venue chip and one venue menu** (RC3, board Q150). The footer, beside
  Ready and the Grand Master, says the venue applied: **Venue: Lincoln HS**,
  or **Venue: none** (`VenueChip`, objectName `footerVenue`; always in the
  qlcconsole and Everything views, in Classic only once the show has a
  venue). A click opens the venue menu (`VenueMenu::fill`, one
  implementation): **Switch venue ▸** (the venues and None; clashes asked
  about first, as Apply now does), **New venue…**, **Rename…** (the venue
  applied; corrections, house rig and patch go with the name), **Rig and
  universes…**, **Venue focus…**, **Focus report…**, and **Clashes (n)…**
  when the venue applied has any (the venue page, its clash list in front).
  **View ▸ Venue…** opens the same menu, and the Lighting Studio's **Focus ▸
  Venues ▸** now is that menu (its Apply ▸ is Switch venue ▸). The chip
  turns amber with the count ("Venue: Lincoln HS · 3 clashes") while the
  venue clashes with the show's own rig, and follows a venue applied,
  renamed, deleted or confirmed and the rig changing (fixtures patched,
  moved, added or removed; a quarter-second after a burst). "Still at
  <venue>?" on opening is kept: until it is answered the chip reads
  **Venue: Lincoln HS?** and the menu starts with **Still at Lincoln HS?…**;
  the answer shows on the chip (`VenueCorrections::confirmedChanged`).
  New venue and Rename ask in small dialogs that are not modal.

- **Patch list: grouped, filtered, exported to Excel, and labels on tape**
  (RC3, board Q151). The patch list (`PatchListDialog`, now a tree) groups
  by **Location** (default, remembered as `patchlist/groupby`: the truss,
  bar, tower, riser or deck a fixture hangs on, a hanger under its truss
  or tower; else its first fixture group; else "Not placed", last),
  **Universe**, **Type** or **None**, in address order within each. **Show:
  All / Discrete / RGB Matrix & pixel fixtures** and **Owner: Tour / House
  / Rental** filter the list, the copy, the CSV, a new **XLSX** export
  (`XlsxWriter`: one sheet, stored ZIP, no new dependency) and the PDF,
  which follow the grouping (a first column for the heading). Pixel /
  matrix = an "LED Bar (Pixels)" definition, or a mode with two or more
  heads with RGB channels of their own (`PatchList::isPixelFixture`). The
  **Ch** column is gone: the Mode says the count when its name doesn't
  ("Open + Fly (2 ch)"). Right-click → **Print Label… / Print N
  Labels…**, and **Print Labels…** for the list shown. Labels
  (`PatchLabels`) say what a remembered template says, default
  **`{name} D{address}`** ("Spot 3 D101"; fields {name} {address}
  {universe} {mode} {location} {owner} {group}); the address is the DMX
  start address, "2.101" when the show patches more than one universe.
  New stocks: **Continuous tape** 12 / 24 mm (TZe; one line as tall as the
  tape prints, the label as long as the longest text needs, 25-150 mm, a
  cut gap) -- now the default -- and a **Brother PT-P710BT** preset (24 mm
  tape through Brother's macOS driver; Print picks that printer when it is
  there). **Print…** goes through the system print dialog (QPrinter, Qt
  PrintSupport now linked); **Save PDF…** writes the same pages; the
  dialog previews the first label.

- **House rig, tour package and universes per venue** (docs/design/VENUES.md, board
  Q137-Q138). Fixtures and fixture groups have an owner (`RigOwner`: Tour,
  House, Rental; a fixture follows its group unless it says otherwise),
  saved only when set. With a venue applied, House fixtures live in that
  venue's sidecar (`VenueRig`: the fixtures, their plot data, and which of
  them fill the show's groups), so switching venue swaps the house rig and
  leaves the tour package alone; a cue on a group plays on each venue's
  house rig; house ids are reserved and renumbered on a collision. Each
  universe is a Tour or House slot; a venue keeps the output patch of every
  slot (the show file keeps its own, `Universe::setShowOutputBase()`) and
  can mark universes or ranges not ours (`Universe::setNotOurs()`: nothing
  sent, a range zeroed; patching there refused). A clash check (overlaps,
  not ours, slots) runs before Apply now, on open and in the Patch dialog.
  UI: Owner in the group editor and Fixture Properties, Slot on the
  Connections toolbar, the venue page (Focus ▸ Venues ▸ Rig and universes…),
  the plot's Owner overlay, owners in the Inventory and the patch list.
- **The Focus menu and the focus tools' names** (board Q143, Q146, Q148,
  Q149). One **Focus ▾** drop-down on the Lighting Studio toolbar, like
  Add: Quick focus, Venue focus, Edit focus calls, Venues ▸ (Apply, New
  venue, Rig and universes), Practice (scramble) and Focus report
  (`FocusMenu`). An entry that cannot be used is greyed with the reason in
  its tooltip -- no lights placed on the plot, no focus calls, no venue, a
  show not saved -- there, on the Run tab's Venue focus, the Rig
  Overview's Quick focus and the Show Tree. Quick focus's setup says why
  Start is greyed (no moving heads on the plot, no stage target), never
  shows a blank Aim at ("No stage target yet") and offers **Add a
  target…**. Quick focus is now **Quick focus**, Focus calls **Venue
  focus**, Refine **Focus this cue** (in Build: **Focus this look**), and
  the cue page's "Focus call" tick box **Make this a venue focus cue**;
  the Show Tree cue page and the Workbench have a **Focus ▾** in their
  header. The Practice dialogs say plainly what a scramble is.
- **Voice detail** (Branson's testing, 2026-10-25): a **Voice** setting
  beside Feedback on every focus panel -- Terse ("F1 Spot 3", "Saved",
  "Saved all"), Standard, the default ("Fixture 1, Spot 3", "Saved
  fixture 1 to Lincoln HS", "Saved all, 6 lights"), Verbose ("Fixture 1
  of 8, Spot 3", "Saved Spot 3", the call's target and place) -- one
  setting for Quick focus, Venue focus and Focus this cue, kept with
  Feedback. Every stepping, call, save, save-all and revert line comes
  from one phrase table (`ControllerScheme::stepPhrase()` and its
  siblings); warnings and safety lines are never shortened. Holding A now
  confirms how many lights it saved, said and shown on the panel. Quick
  focus lists the selected lights that cannot be aimed and excludes them
  (the default) or cancels, rather than dropping them silently.

- **Venue focus, per-venue corrections and Focus this cue**
  (docs/design/FOCUS_REFINE_DESIGN.md, board Q105-Q136). One controller map
  (`ControllerScheme`) shared by Quick focus, Venue focus and Focus this
  cue, with the on-screen map labelled per tool. *Venue focus*
  (`FocusCalls`, saved in the show; Lighting Studio ▸ Focus ▸ Venue focus)
  runs the show's focus calls in order on the controller: triggers step the
  calls, bumpers the fixtures, the stick nudges, A saves, group scope saves
  and undoes as one. *Venues* (`VenueCorrections`): corrections, truss trims
  and target positions go to a sidecar file beside the show, written on every
  keep and re-applied on open; the show file never takes them
  (`MonitorProperties::setCalibrationBase()`); a venue manager (apply now,
  rename, delete), "Still at <venue>?" on open, the fixture-type check (a
  swapped light needs focus), the pad's target page, and Collect for Transfer
  copying the venue files. *Focus this cue* (`RefineSession`, `RefinePanel`): the
  same controller on a Show Tree cue's own values or a Build scene --
  position, zoom, focus, colour and gobo at Layer, Group or Fixture scope,
  previewed on the rig and kept by A as one Show Tree step (an inline
  palette, or a child layer for an exception); from the Show Tree's cue page
  and layer menu, the Workbench header's **Focus ▾** and its rows' menus;
  quiet in Operate. A *venue focus cue* arms on GO and starts on the
  controller's Start. Operator feedback: lights, voice or both (`say`,
  `spd-say`, Qt TextToSpeech, with a queue that never drops a confirmation
  and important lines always spoken), Say the light, the pad's light bar and
  rumble, an accessible save lamp, a held D-pad repeating, hold A for one
  second. Safety: a controller lost freezes everything it held, two pads --
  the first to press Start owns the tools -- and "nothing reaching the rig"
  (Blackout, Grand Master at zero, no output) is said. Help pages
  `focus-calls.md` and `refine.md`.

- **The focus report, practice, and the last pad moves** (board Q134,
  Q139, Q140; docs/design/FOCUS_REFINE_DESIGN.md section 13). `FocusReport`: a venue's
  focus per light and call -- target with its stage-marks position,
  correction, lens, checked by and when (`VenueCorrections::Check`, every
  save), notes, dead / swapped / needs-focus -- as HTML, PDF
  (`QPdfWriter`) or a Lightwright-style CSV, from the venue manager.
  Scramble practice (`VenueCorrections::startPractice()`): a practice
  venue with every moving head put off by a random amount, the real venue
  untouched and put back at the end, the views drawing where the
  scrambled lights land (`practiceViewProps()`), scored on error, time and
  saves, the score in the report. Hold B puts back every unsaved light as
  one undo step. Both stick clicks hold every light
  (`ProgrammerController::setHolding()`, H); View + X (D) marks a light
  dead; spot down / flood out / sharper / softer on the map and in the
  voice (`ControllerScheme::crewWord()`); calls say the target's place
  ("SL 2, US 1"); a light clicked on the plot is jumped to; the focus look
  also takes gobo, prism and frost out (`FocusSession::openBeamValue()`);
  a new venue can start from the last one (`addVenueFrom()`). On macOS
  the HID plugin reads DualShock 4 / DualSense pads through
  GameController into the Xbox layout (`GamepadLayout::PlayStation`,
  `playstation.qxhid`), so their light bar follows the save lamp.

- **Input devices follow their device** (Bluetooth pads asleep and awake):
  an input patch on a plugin whose lines are hardware (HID, MIDI) remembers
  its line's name (`InputPatch::inputUID()`: maker, model and serial). When
  the plugin rescans (`configurationChanged()`),
  `InputOutputMap::followInputDevices()` keeps a patch whose device is gone
  as an offline patch (profile, HID profile and parameters with it), reopens
  one whose device moved to another line on that line, and the retry puts a
  kept one back as soon as its device reappears -- at once on the rescan,
  not at the next 5 s tick. New signals `inputDeviceDisconnected()` /
  `inputDeviceConnected()`. `InputDeviceNotices` (UI) says it in the notice
  line ("Controller '…' disconnected — universe 2", amber; "… connected"),
  debounced 2.5 s so a Bluetooth flap says nothing, and as the footer
  readiness entry `input.devices`. Connections ▸ Devices draws an absent
  device as a greyed line, "not connected", with its universe; Quick focus
  says "Controller connected". On Linux the HID plugin now rescans when
  `/dev/input` changes, so a Bluetooth pad is noticed there too.
- **Stage marks, as stage pieces** (board Q147): the centre line / DSC
  mark, the curtain line, the number line and the apron are objects on the
  plot (`StagePieceItem`), on their own **Stage** layer in Plot layers
  (`MonitorProperties::ensureStageLayer()`, kept with the show, hidden and
  locked like any layer but never removed), each with its own eye and lock
  as well (`stagePieceVisible()`, `stagePieceLocked()`). A click selects one
  (a rubber band never does), the Layers list follows; the curtain line and
  the number line drag up and downstage and the apron by its front edge,
  one undo step a drag, snapped with Snap on; a locked piece or layer holds
  it. Double-click or **Properties…** (`StagePieceDialog`, one undo step,
  Cancel puts it back): Shown, Lock, and where it is as a crew measures it
  -- the curtain line Auto or a distance upstage of the front of the deck,
  the number line Auto or a distance downstage of the curtain line, the
  apron Auto or a depth and front curve, the centre piece's DSC mark and
  full-depth line -- every distance entered and read in the show's unit as
  it is when it opens (the positions read "1.00 m" on a feet show, built
  with the unit the Studio opened with). The curtain line is found from
  the most downstage main drape or proscenium across centre, else 4 ft /
  1.2 m upstage of the front of the deck (the biggest platform across
  centre and any butted to its front, or the grid's front edge); a set line
  is kept as the plan's Y and stays put when the deck or the other line
  moves. The number line is ticked and numbered in the show's unit out from
  CL, each number centred on its tick, long ticks only on numbered places,
  the same rule on the plot and the Rig Overview (`numberLineStride()`,
  `numberLineMajorTick()`, `numberLineLabel()`); the centre mark's own CL
  gives way to the number line's when that runs through it; with the full
  centre line on, the teal centre cross's up-and-down arm isn't drawn.
  Horizontal trusses and pipes downstage of the curtain line are labelled
  "FOH · 4.2 m DS of curtain line" (`curtainLineOffsetText()`). The Rig
  Overview draws the lines on its floor (Top and 45°, the words left out
  while it's small) and lists the pieces under Stage in its Plot layers
  menu. Saved as a `StagePieces` element on `Monitor` only once used; a show
  saved with the earlier **Show ▸ Stage marks** attributes (`StageMarks`,
  `CurtainLineY`, `NumberLineY`) loads as the same pieces in the same
  places, the apron it tinted now the apron piece on Auto, and saves the
  new way; an older show opens with none. The plot's **Show** menu keeps
  only view toggles: **Target positions** is there now.
- **The apron is its own piece** (Q147, Q146): it starts at the curtain line
  and runs downstage by its depth (`setApronDepth()`, `setApronFrontCurve()`,
  Auto to the main deck's front with its front curve), as wide and high as
  the main deck and in its colour, and it is real deck: its own platform on
  the Stage layer (`apronPlatform()`, kept to the curtain line by
  `syncApron()`, saved with the apron rather than as a platform), drawn as
  deck on the plot in every view and in the Rig Overview from above, at 45°
  and in 3D whatever marks are on (it was only a tint while the curtain line
  was on), stood on from the floor (`platformBaseZ()` 0), never the main
  deck. It never borrows another platform: the old **Apron depth** resized
  the platform butted to the deck's front, so on a stage with a centre riser
  there it moved the riser; now nothing else moves.
- **The Rig Overview's controls are in a footer bar** (Q145), like the
  Lighting Studio plot's and built the same way (a dark bar in a
  `ShrinkableBar`): **Show** (Target positions, shared with the plot) and
  **Plot layers** on the left, Live, Beams, Room, Haze, Quality, GPU, the
  frame rate, Focus and a new **Fit** (`StructureStudioView::fitToRig()`),
  and **View** on the right where the plot has its own. The title bar is as
  it was; the Close row under it is gone (⌘W and the title bar close it).
- **Snap takes the whole rig**: with the plot's **Snap** on, a dragged
  truss, tower, stand, pipe or scenery piece lands on the grid (it stayed
  where the mouse let go; platforms, power and nodes already snapped), and
  a grouped selection moves by the same delta.
- **Course lesson 3.6, Focus and calibration**: focus-call etiquette, the
  stage marks, focus calls on the controller with a venue, the scored
  scramble and its focus report as the hand-in, Focus this cue; a touring piece in
  the teacher guide. Checked step by step by `courseshow_test`
  (`lessonFocusAndCalibration`), which also takes its pictures. Help
  pictures of the venue page, the focus report and the practice score;
  Quick focus's controller map and save lamp now taken by `tools/help-shots.sh`.
- **Target positions in crew terms**: a readout beside each stage target on
  the plot, each figure/area in the Rig Overview and Quick focus's fixed-light
  figure ("SL 2.4 · US 3.1 m", "SR 7' 11\" · US 10'", "↑ 0.9 m" on a deck),
  measured from centre and the number line (the curtain line when only that
  is shown), live while dragged or nudged. One formatter,
  `MonitorProperties::formatStageOffset()`, with a compact and a spoken
  form ("SL 2, US 1") for calls and voice. **Show ▸ Target positions**
  (on the plot and the Rig Overview) hides them; on by default, saved with the show only when off
  (`TargetPositions="0"` on `Monitor`), not an undo step.
- **Quick focus save status**: a status lamp in the panel (`FocusStatusLamp`)
  -- green all saved, yellow the current light unsaved, red another light
  unsaved, a red ring round a yellow centre for both -- with the unsaved
  lights named beside it, live through the new `FocusSession::unsavedChanged()`.
  A save (A / Return) flashes it green and blinks the real fixture twice
  (dark and back, 150 ms a phase, in `FocusSession`'s own writes; stepped by
  `advanceBlink()`, so tests need no sleeps; `setRigFeedback(false)` turns the
  blink off); a revert does not blink. Lights with unsaved changes get a
  dashed yellow ring and a badge on the plot and in the Rig Overview
  (`Monitor::showFocusUnsaved()`), and the Exit question names them.
- **The beam in Quick focus** (Q103): D-pad up/down (or . and ,) widen and narrow
  the beam within the definition's lens range, D-pad right/left (or ' and ;)
  a focus channel's edge while focusing. A lens zoomed by hand is set
  and saved with the light (also **Beam (lens set to)** in Fixture
  Properties) and the beam is drawn at it; a zoom channel is driven while
  focusing only. **As selected** is always offered, from what is selected
  on the plot.
- **Quick focus for fixed lights** (board Q102): pars and fixed spots step
  through Quick focus too. Each is lit and a person stands where it lands at
  head height; move that spot (sticks, D-pad, arrows) to where the real
  light lands, and its Pan and Tilt are set from it. Save, revert and undo
  as for moving heads; it needs no target.
- **Aim a fixed light by Pan and Tilt** (board Q100): a par or profile's
  **Aim & Mount** has **Pan** (° from downstage, seen from above) and
  **Tilt** (° down from level); the 3D beam, where the light lands and what
  blocks it follow. Before, a single-head fixed light on a truss always
  pointed straight down and "Aim — front of device" (a moving head's pan
  home) did nothing for it.

- **A door in a wall** (board Q99): a wall or back wall has **Door width**,
  **Door height** and **Door at** in its editor. Light goes through the
  door; the wall beside and above it stops it.

- **One Overrides chip** (board Q80) in the footer: "Overrides: Park (3),
  Hold at end · Clear" whenever Park, Highlight, Hold at end, Quick focus or
  Blind holds the rig; one click lets go of all of them.
- **Build tab and the Workbench** (docs/design/WORKFLOW_DESIGN.md W1–W4). The
  Programming tab is **Build**: **Palettes | Effects | Scenes** picks what
  the navigator lists, with Groups & fixtures under each, and the
  **Workbench** on the right loads a scene, collection, chaser or any other
  function as layers. On a collection: **+ Scene**, **+ Effect ▾** (EFX,
  RGB Matrix), remove (⌫), ▲ ▼, drag scenes in, **▣ Open** / **↩**, **also in
  N** and **Own copy** for shared members. The editor pane hosts the Look
  Editor, the channel console, timing and the stock editors. Design mode
  previews what is loaded. Every edit is one step on the history the Show
  Tree shares. No file format change; old QLC+ shows open as they are.
- **Build ▸ Scenes outline.** Folders → scenes, collections and
  chasers, each scene opening into its targets and looks; ⊞ / ⊟, badges
  with details on hover, drag rows between scenes (⌥ copies), F2 renames.
- **Chasers in the Workbench.** A step walker (◀ ▶, the step's fades,
  hold, cue number and note in place), the step table, and the step's
  function as layers. **Chaser from selection**; scenes dropped on a
  chaser become steps; **Make this step's own copy**.
- **Effect designer and Build ▸ Effects.** The effect browser at full
  height beside the effect's settings and its own colour and dimmer,
  previewing live on the target heads. Keep it as a one-off, a new
  palette or an update. Hosted by **Design effect…** on a Show
  Tree layer and by Build ▸ Effects (**+ New ▾** and a right-click menu),
  effects' one home (there is no separate Effects window). **Make a layer** turns the bench's groups and
  effect into a new layer of the cue or scene it came from, the selected
  cue, a picked scene or a new one.
- **Show Tree ↔ Workbench (W3).** A cue, hit or layer opens in the
  Workbench docked in the Show Tree (double-click, **✎ Workbench**, **Open
  in Workbench**, `wb`): its own layers a row per attribute, tracked-in
  values grey and read-only, Solo, **↩ Show Tree**.
- **Workspace views.** **View ▸ Workspace ▸ Classic QLC+ / qlcconsole /
  Everything**, saved per show (an optional `View=` attribute older
  builds ignore). Classic shows QLC+'s tabs in its order (Connections reads
  *Inputs/Outputs*); qlcconsole shows Connections, Fixtures, Lighting
  Studio, Build, Show Tree, Virtual Console, Simple Desk and Run (Simple
  Desk, a QLC+ user's channel check, after the Virtual Console);
  Everything all ten. A show with no Show Tree not saved by qlcconsole opens in Classic.
  A Window-menu jump to a hidden tab switches to Everything with a *Back
  to …* line.
- **Upgrade This Show…** (File menu and the Show Tree's old-show line;
  W5): every chaser (cue list with its same-output check, effect kept as a
  function, or left alone) and collection, then Capture into palettes for
  raw scenes; one undo step. **Import in place** links the list to its
  chaser, files the originals under `Imported/…` and moves VC widgets,
  timelines and show control to the list; **Restore original…** undoes
  it. Older builds ignore the new XML.
- **A chaser made a cue list shows a sheet**: plays-the-same check, a row
  per cue, what plays as it is and why, and an offer (ticked) to move what
  fires the chaser to the new list. What consecutive steps repeat is set
  once and tracks. **Send to Show Tree…** in Build opens Upgrade This
  Show… with just that chaser ticked. A ▣ layer opens its function, with where else it plays.
- **Show Tree: cue order is number order.** A typed number (Number field,
  or F2 on the row as "number name") moves the cue to its place; a taken
  number, a sub-cue's number or one that would clash with the cue's own
  sub-cues is refused. Dragging one or several cues numbers each dropped
  cue for its new place by + Cue's rule (between 2 and 3 → 2.5) and
  renumbers nothing else; Move up / Move down do the same. **Renumber this
  level…** numbers a level from a start in steps, point cues and sub-cues
  following, and asks first while OSC/MSC is listening. One undo step
  each; numbers save as typed; nothing is re-sorted on load.
- **Skip cues.** Untick a cue, **⌘/**, **Skip cue** or `skip 0.0.3 [thru
  0.0.5]`: GO, auto-follow and Back pass over it and it tracks as if it
  weren't there; a jump still plays it. Saved as `Skip="1"`.
- **Move in black per cue list and per cue.** A list's **Move in black**
  On / Off / as the show, a cue's **Don't move in black into this cue**,
  ⊘ MIB / ▸ MIB badges, `mib on|off|show [list]`, `nomib` / `allowmib`.
  The show's switch is the Show Tree's **MIB** button (lead time in its
  menu, *MIB · n* while pre-positioning); Build's **Move in black ▾**
  (*Move in black · Auto*) shows and changes it.
- **Cue colours.** A text colour per cue list and cue (**Colour ▸**, the
  page's **Text colour**, `textcolour`), shown in the tree, the Run tab,
  the VC Cue Runner and Cue List and the Workbench header, kept readable
  on every theme.
- **⇧⌘N, New here** in the Show Tree, Build and the Fixtures tab; **Edit ▸
  New …** names what it makes.
- **Notes open up while typed** (cue notes, chaser step notes): wrap and
  grow to six lines; Shift+Return for a new line.
- **Group tools.** *Select All Similar*, *Move to Folder ▸* (folders in
  use, *New Folder…*) and *Create Group(s) from Selection…* in the
  selection's folder, in the Fixtures tab, Build's Groups & fixtures and
  the Show Tree's Library (with *Make set…*). **Return** / **F2** renames a
  group in the Fixtures tree.
- **Plot symbols.** Per fixture: Auto, or sixteen symbols in five sections
  (Moving; Fixed conventional; Fixed LED; Practicals: Lantern and Staff;
  Scenery: Curtain), from Fixture Properties or the Fixtures tab's **Plot Symbol ▸** (also in
  Operate: it changes only the picture). The 2D plot and the studio's
  Top/Front/Side views draw the symbol; a lantern glows all round, a staff
  is a pole wound with LED strip. Saved as `<StageLook>` only when not
  Auto. The plot's **Show** menu adds **Show Auto fixtures as their
  closest plot symbol**, saved with the show (off by default).
- **Curtain plot symbol** (Q51). A **Scenery** section in the plot-symbol
  picker (Fixture Properties, Plot Symbol ▸) with **Curtain**, saved as
  `<StageLook>Curtain</StageLook>`. A fixture marked Curtain — a relay on
  a dimmer channel that runs a traveler — is a curtain fixture: listed as
  a drape's driver, drawn on the plot as the drape (its fixture item
  hidden, its place kept), kept out of Inventory, shown with the curtain
  icon. With no *Open* / *Fly* channel its master intensity (else its
  first channel) opens it, 0 closed, 255 open. Back to Auto restores it;
  ⌘Z undoes it.
- **One icon per fixture, everywhere, and a curtain icon.** Every fixture
  and group list uses the same icon (its plot symbol, a curtain's drape,
  its kind), with the output-rules badge on top. Rows say what they are:
  a Dimmer look's pie, a Shutter look's state, a Strobe look's rate, a
  target's bullseye or line, a fixture's kind.
- **Output rules** for relays, house and work lights: **Ignore
  Blackout** (also through Blind), **Ignore the Grand Master**, **Switch
  (relay)** (on at 50 % and over, never faded, the Grand Master can't
  switch it off) and **On when not in use** (full whenever nothing sets
  it, from the switch to Operate or when the show opens: Settings ▸
  Advanced ▸ Output). Right-click **Output Rules…** in the Fixtures tab,
  Build's Groups & fixtures and the Show Tree's Library; one rig undo
  step; an amber badge; saved as an optional `OutputRules` element.
- **Eos import: special circuits and subs.** A **Special circuits** page
  reads relay, house, work and backstage / hall channels from their Eos
  labels (changeable per row or selection; `$$Options X` marks GM
  exempt), gives them output rules and groups under **Eos** (*Power
  relays*, *House & Work*, *Backstage*). Each sub becomes a Playback fader
  in a Virtual Console frame **Eos subs**.
- **Edit Fixture Definition… for several fixtures** (or a group) that
  share a definition; greyed with a reason when they don't.
- **ETC ColorSource Spot jr and ColorSource CYC** definitions, and the
  ColorSource Spot's Direct, 1-Channel and RGB modes (5-Channel keeps its
  name); Eos `ColorSource_*_RGB` personalities now match exactly.
- **Palette names follow their value** in the Look Editor (Red → Dark
  Red, Intensity 45% → 60%), only the part that names the value; the edit
  and the rename are one undo step.
- **Twelve more Matrix effects** (Fire, Starfield, Spiral, Lissajous,
  Kaleidoscope, Bouncing Balls, Fireworks, Scanner, Dissolve, Gradient
  Sweep, Box VU, Image with GIFs kept in the show) and an **Each box,
  staggered** scope for every scoped Matrix effect.
- **Cue Runner VC widget**: an External Input tab (an input and a key per
  action, with feedback) and an info-first layout with handles for the
  button height and the GO / Sub GO split.
- **Definition updates** (Fixtures ▸ Definition Updates…) and **File ▸
  Show Definitions…**: older definitions in the user folder or inside a
  show, with a diff, backups and undo.
- **LED Layout…** for a multi-head fixture, saved to the show or as the
  model's default.
- **Controller test** (Quick focus's setup; Settings ▸ Advanced ▸ Game
  controllers), and Quick focus saying when the controller is paused and
  why.

- **One connection window** (`ConnectionEditor`, ui/src/connectioneditor.*).
  Connections ▸ Devices: right-click a universe ▸ **Edit connection…**, or
  double-click it, in the wiring or By universe view. The universe, its
  protocol and interface, then that protocol's own settings in place (Art-Net:
  the node port, or an address typed, or broadcast, and the transmit mode;
  sACN: universe, multicast or unicast, priority, transmit mode; MIDI: output
  mode; WLED: its devices window; a USB widget: the device), then input,
  profile, feedback and passthrough. Patching and editing are the same
  window, the second filled in; OK is one Undo Patch Change step, Cancel
  changes nothing; a taken port and unicast with no address are refused.
  The plugin's own Configure… window opens from it. It replaces the
  protocol / interface / port cascade and the universe row's dozen editing
  entries (Change interface / target, Configure interface, Transmit mode,
  MIDI modes, Art-Net input universe, Passthrough, Feedback to, Input
  profile, the MIDI feedback swap, Change feedback address); "Patch to…" on
  an unpatched universe is Edit connection… too. Classic QLC+'s Universes
  page is unchanged. Devices vs Overview: docs/design/CONNECTIONS_CLEANUP.md.

- **Plot layers follows the plot, and shows what hangs on what** (RC2,
  Branson's testing 2026-10-25). Picking on the plot picks one row per
  object in Plot layers -- where it is, not again under each fixture group
  listing it -- opens only the branches holding them and scrolls to the
  first. A **Selected only** funnel (off by default) shows just the
  selection and what holds it. Rows nest by mount
  (`MonitorLayersPanel::nestByMounts()`): Tower ▸ Hanger ▸ Lantern, Truss ▸
  Bar ▸ Spot, Stand ▸ Truss, Boom ▸ Crossbar, a fixture under its bar,
  hanger, tower, boom or riser; a fixture dropped on a hanger's or bar's
  row, or on a fixture hung there, is hung there. Right-click a layer for
  **New Folder** (named in place), a folder for **New Folder Inside**.
  Tower shelves are not rows of their own.

- **Classic QLC+ says when a show uses the Show Tree** (RC2, board P45).
  A show whose Virtual Console plays Show Tree content -- a **Cue
  Runner**, or a button, Cue List or slider on a function the Show Tree
  made (a cue list, a hit; `VirtualConsole::usesShowTree()`) -- shows, in
  the Classic QLC+ footer, *This show uses the Show Tree. Open the
  qlcconsole view to edit it.* with **Switch to the qlcconsole view**
  (`App::updateShowTreeNotice()`). Never forced; **×** puts it away until
  the show is next opened. The content still plays in Classic QLC+, whose
  tabs stay stock (no Show Tree or Run). The VC widget is called **Cue
  Runner** everywhere (its type name read "Cue runner", the Add menu's
  tooltip "the Show Tree's cue runner").

### Changed

- **Web access listens on this computer only** (RC8, red team H2). `-w`
  used to listen on every network the computer was on; it now listens on
  127.0.0.1 unless started with **--web-bind** (**-wb**) and an address
  (0.0.0.0 for every network). On start it prints the address, and warns
  when it is reachable from the network (`WebAccessBase::defaultBindAddress()`;
  `WebAccess_Test::itListensOnlyOnLoopbackByDefault`, `::itListensWhereItIsTold`).
- **Web access: only this computer, or a user with the level for it,
  changes the show** (RC8, red team H1, H4, H8). With `-w` alone a browser
  on this computer can do everything and one anywhere else can look but
  change nothing (no widgets, Grand Master, channels, Operate, show or
  fixture loading, patching, users, system commands); "this computer" is a
  loopback connection under a loopback name, so a site that resolves to
  127.0.0.1 doesn't count. With `-wa`, every request needs an account with
  the level for it, the Grand Master needs Virtual Console and Simple Desk,
  Operate and the Pi's reboot / halt / network / hotspot / autostart need
  Everything; and until an admin account exists nobody is let in, except
  this computer to create the first admin (it used to make every visitor
  an admin). Usernames are letters, digits and `. _ @ -`
  (`WebAccessBase::authenticateRequest()`, `::permits()`;
  `WebAccess_Test::withoutAuthAProjectCannotBeLoaded`,
  `::withoutAuthThisComputerStillHasFullAccess`,
  `::withoutAuthTheNetworkCanLookButNotTouch`, `::aRebindingNameIsNotThisComputer`,
  `::authWithNoUsersIsNotOpenToEveryone`, `::theFirstVisitorCannotMakeThemselvesAdmin`,
  `::theFirstAdminComesFromThisComputer`, `::aLoggedInGuestCannotBlackOutTheShow`,
  `::systemCommandsNeedAnAdmin`).
- **Pages on other sites can't drive web access** (RC8, red team M1). A
  WebSocket or a POST whose Origin is neither the console's own page nor
  this computer is refused with 403 (cross-site WebSocket hijacking and
  cross-site forms) (`WebAccessBase::originAllowed()`;
  `WebAccess_Test::aPageOnAnotherSiteCannotDriveTheShow`,
  `::aFormOnAnotherSiteCannotLoadAProject`).
- **Scripts run programs only when allowed** (RC8, red team H3). A
  Script's `systemcommand` runs only with **Settings ▸ Advanced ▸ Allow
  scripts to run programs** on (this computer's, off by default); off, the
  line is skipped and the footer says which script asked for which
  program. A show loaded over web access never runs programs, whatever the
  setting (`Script::programsAllowed()`, `Doc::loadedFromWeb()`,
  `Doc::showActionRefused`; `HostileShow_Test::aSystemCommandIsOffUntilTheOperatorTurnsItOn`,
  `::aShowFromWebAccessNeverRunsPrograms`).
- **Previews never run scripts** (RC8, red team H3). A Script started by
  the Workbench (Build, and the Show Tree's docked Workbench, in Design or
  Operate), the Show Tree's preview or Solo -- itself, or as a member of a
  collection or chaser they play -- runs nothing and stops; started from
  the Virtual Console, a cue or the Function Manager it runs as before
  (`FunctionParent::preview()`, `Function::startedOnlyByPreview()`;
  `Workbench_Test::aPreviewNeverRunsAScript`).
- **OSC input listens on its own interface** (RC8, red team M6). An OSC
  universe patched to 127.0.0.1 listened on every network; it now binds
  the interface address it is patched to, so packets sent to a broadcast
  address or to another interface no longer arrive
  (`OSC_Test::theInputListensOnlyOnItsInterface`).
- **Spreadsheet-safe CSV** (RC8, red team M7). The patch list, focus
  report and network report put an apostrophe before a cell that starts
  with `=`, `+`, `-`, `@`, a tab or a carriage return and isn't a number,
  so Excel, Numbers or Lightwright show it as text instead of running it
  as a formula; XLSX cells stay inline text (`CsvField::escape()`;
  `PatchList_Test::aFormulaInANameIsNotRunBySpreadsheets`).
- **The Mac app no longer includes the builder's personal fixtures**
  (RC8 packaging, board Q177). The 0.2.x DMGs folded the build Mac's own
  user folder into the app: 95 personal fixture definitions, 38
  Finder copies like `ADJ-DP-415 2.qxf`, 23 extra RGB scripts (some
  replacing the stock ones of the same name), MIDI and modifier templates
  and a bundle. The app now carries the repository's resources only, and
  the release check fails a DMG with any resource file that is not
  byte-identical to the repository's. Your own fixtures and scripts in
  your user folder load as before.
- **Windows: the uninstaller removes the settings** (RC8 packaging). It
  deleted `HKCU\Software\qlcconsole`, which only the installer writes;
  the app's settings are `HKCU\Software\qlcplus\qlcconsole`, and those go
  now too (and `HKCU\Software\qlcplus` when nothing else is in it).
- **Windows: one qlcconsole per user** (RC8 packaging). Installing into a
  second folder used to take the first install's Apps & features entry,
  file associations and Start Menu over without a word. Now the installer
  asks (install over the existing one, or go back), and a silent install
  (`/S`) into another folder is refused with exit code 3. The in-app
  updater installs into the folder it runs from, so it is not affected.
- **Windows: Apps & features shows a publisher** (RC8 packaging).
- **Windows: LGPL FFmpeg** (RC8 packaging). The installer carried MSYS2's
  FFmpeg, built `--enable-gpl` (GPL 3, with x264/x265). It now carries an
  LGPL build of the same FFmpeg (BtbN's FFmpeg-Builds `lgpl-shared`, pinned
  by release and checksum), as the Mac and Linux builds always had.
- **Licence texts ship with the app** (RC8 packaging): `licenses/` in the
  Windows install folder, `Resources/licenses` in the Mac app,
  `share/qlcconsole/licenses` in the AppImage -- LGPL 2.1 and 3, GPL 2 and
  3, Apache 2.0, and THIRD-PARTY.txt saying which library is under which.
- **Every installer can run headless** (RC8 packaging): each carries Qt's
  offscreen platform plugin, so `qlcconsole -platform offscreen` works as
  shipped (scripted checks, CI, the release checks).
- **A workspace file on its own opens** (RC8 packaging):
  `qlcconsole show.qlcc` opens it like `-o show.qlcc` (an existing .qlcc
  or .qxw only), which is how a Linux file manager passes it. The Linux
  .desktop file runs `qlcconsole %f`, so `./qlcconsole.AppImage --version`
  and `-o FILE` work through the AppImage too.
- **GO holds the previews** (RC8, board Q178). GO, Back and Sub GO --
  from the Run tab, ⌘↩, the Control menu, OSC, MSC, the VC or a pad
  button bound to step a list -- now stop the Show Tree preview, the
  Workbench (Build or docked, Solo too), the Effect designer and the
  editors' Test plays **before** the command acts, so only the run's
  values reach the stage. From the console the line at the top says
  *Stopped the Show Tree preview so GO plays alone — Play brings it
  back*; from OSC, MSC and the VC it happens without a word. While a list
  runs in Design, selecting a cue stays off stage (**■ Held**) until you
  press **Play**, which previews over the run as before. Simple Desk, the
  VC, Focus/Refine and the programmer's flash keep running. Every console
  GO goes through one path (`App::runCommand()`), which the Run tab's GO
  used to call only after the GO
  (`AppViews_Test::goHoldsThePreviewSoOnlyTheRunPlays`,
  `Workbench_Test::goHoldsTheBuildPreview`).
- **A pad's A and B no longer step every running chaser** (RC8). The
  bundled Xbox and PlayStation profiles bound A/B to *step chaser*, so a
  pad picked up mid-show and pressed once moved every running list,
  behind show control's back. They now do nothing outside the focus
  tools; bind them in the profile editor if you want them. A Show Tree
  list stepped by a binding moves only as a GO or Back through show
  control (`FocusMode_Test::aPadPressMovesNoRunningList`,
  `GamepadLayout_Test::noShippedProfileStepsAList`).
- **One throw rule for fixed lights in 2D and 3D** (RC8). The plot's
  light footprint dropped every fixed light straight down; it now uses
  the 3D views' rule (`RigHeads::fixedThrow`): its pan/tilt aim, its
  chosen face, its riser or deck, then down off a truss. A laser faced
  Back throws upstage on the plot too
  (`Monitor_Test::theThrowIsOneRuleIn2DAnd3D`).

- **The Labels dialog finds a Brother PT-P710BT** (RC4, board Q163-1).
  With a printer installed whose name, description or model says PT-P710BT
  (or PT-P710), and no stock chosen before, the dialog opens on the
  Brother preset with that printer and says "Brother PT-P710BT found". A
  stock chosen before still wins; the continuous tape stays the default
  otherwise. (`PatchLabelsDialog::installedPrinters()`, a test seam over
  `QPrinterInfo::availablePrinters()`.)
- **Unpatched fixtures stand out in the patch list** (RC4, board Q163-6).
  The Patch cell of a fixture with no address reads "— not patched",
  italic, black on the house amber (readable on every theme), with a
  tooltip; its label still prints "—" for the address.

- **Hiding the apron moves nothing** (RC3, board Q155-2). Hiding the apron
  is only how it looks: its deck is no longer taken away (which unmounted
  and dropped the lights stood on it), but kept in the model, not drawn on
  the plot, in the Rig Overview or in a beam's way
  (`MonitorProperties::isHiddenApronPlatform`). Its deck is made the first
  time it is shown, never for a show that never showed it, and goes only
  with no depth. The apron has a **Height** (its properties; Auto is the
  main deck's height, as before; 0 is the floor, for an apron at floor
  height in front of a raised stage), saved as `Height` on the apron's
  StagePiece only when set. Saved shows need nothing changed; one saved
  with the apron hidden after it was shown gets its deck back, hidden.

- **Placing on a locked layer asks where** (RC3, board Q159-1). Placing a
  new object (Add ▸ anything, a fixture dropped from the inventory, a
  paste) while the active layer is locked opens a small chooser
  (`Monitor::askPlacementLayer`): the unlocked layers, the first picked as
  before, **Place on this layer**, **Unlock "<layer>" and place here**, or
  **Cancel** (nothing placed). The answer holds for the rest of that
  placement (every fixture of one drop, everything one paste makes) and is
  asked again next time. With every layer locked it offers Unlock or
  Cancel. A fixture put on the plot as a side effect (mounted from a
  structure's menu) still goes on the first unlocked layer without asking.

- **Connections: Overview folded into Devices** (RC3, board Q153,
  docs/design/CONNECTIONS_CLEANUP.md option A). Devices ▸ **By universe** carries
  the Overview grid's columns -- Output, IP, U, Mode, Input, Profile,
  Feedback, PT -- as read-only columns, each shown or hidden from the
  header's right-click or the **Columns** button and remembered
  (`connections/universeColumns`; Mode, Input, Feedback and PT to begin
  with). A double-click on one opens the connection window on that part.
  The Overview sub-tab is gone (`UniversePatchGrid` removed); Connections
  has Devices and QLC+'s own Universes page. What the grid did that
  Devices lacked: **Transmit mode of N selected universes** (Art-Net and
  sACN, one undo step) on the universe menu. The **Fixture Manager's
  universe rows** open the same connection window, filled in with that
  universe (**Patch output…**, or **Edit connection…** on a patched one),
  in place of the old step-by-step questions
  (`UniversePatcher::patchUniverse` removed).

- **Matrix effects cost less a tick** (RC2; the same frames). Bouncing
  Balls, Kaleidoscope, Lissajous and Starfield draw only the pixels a
  point can light and keep what does not change from tick to tick, and the
  Matrix library's `out()`, `point()` and `canvas()` do less per head; an
  effect's intents are read by reference (`EffectInstance::parseIntents`).
  On a Raspberry Pi 5, eight XL-450s, those four went from 12.6-14.0 ms of
  CPU a tick (staggered) to 6.2-7.8 ms; the output is the same frame for
  frame against the old scripts.
- **Locks are per object and per layer again** (RC2). An object's own lock
  (**Lock Position** in its menu, a power source's or node's toggle) holds
  that object and leaves it selectable, with a padlock on its Plot layers
  row; **Lock Layer** holds everything on the layer. Each object's
  `Locked` is its own again, not a copy of its layer's (the 2026-09-25
  "one lock" change); shows save `ItemLocks="1"` on the Monitor element.
  A show without it is put right on load (`MonitorProperties::
  migrateLegacyLocks()`): locks that only repeated a locked layer's are
  dropped, and the **"Locked" layer** the old load made for objects locked
  on their own is taken apart -- its objects keep their lock as their own,
  go back to the layer their folder, mount or fixtures are on, and the
  layer is removed when empty (else left as an ordinary unlocked layer).
- **A new object never lands on a locked layer**
  (`MonitorProperties::placementLayerId()`): with the active layer locked,
  it goes on the first unlocked one. A target placed on a locked active
  layer could not be picked, moved or edited at all.
- **Move to Layer on a structure moves what it carries.** A truss, tower or
  riser shown as its folder goes to the layer with its folder, bars,
  hangers and fixtures; it used to leave its folder, after which its
  fixtures never showed as on it again. Hangers follow their truss or
  tower's layer.

- **Classic QLC+ Functions leaves out the Show Tree's own functions.** The
  layer scenes, cue Collections and cue-list chasers the tree makes, and the
  originals an Import in place keeps for Restore original
  (`ShowTreeController::isLocked()`), are no longer listed in the Classic
  QLC+ Functions tab: they are edited in the Show Tree and only crowded the
  tree. **Show the Show Tree's own functions** (the tree's right-click menu,
  `functionmanager/showShowTreeFunctions`) lists all of them in every view,
  the hidden layer scenes too; off, the other views list what is visible,
  as QLC+ does (`FunctionsTreeWidget::setShowTreeFunctions()`). A bake
  re-files the list. A show with no Show Tree lists exactly what QLC+ does.
  The blue scenes reported as "empty" in 0.3 RC1 are not the tree's: they
  are the user's own scenes of looks on fixture groups (blue = dynamic: no
  channel values of their own), which the scene editor now lists (below).
- **Scene editor: General on top, the sliders below.** General is no longer
  the first tab: it is the top pane (the fixtures used, the channel groups
  used and, for a scene of looks made in Build, a read-only **Fixture groups
  and looks in this scene** list, each scrolling on its own), and the
  fixture and channel-group tabs with their sliders are the bottom pane,
  scrolling sideways for many channels, with a splitter between them
  (`sceneeditor/splitter`; a saved state that isn't a vertical split of two
  shown panes falls back to a third / two thirds). A scene with no fixture
  puts the sliders' pane away. The same editor serves Classic QLC+, the
  Everything view, Shows and Build's sequence editor.
- **Long rows of faders scroll sideways** (`HorizontalPan`): **Shift +
  wheel** or a sideways trackpad swipe scrolls a scene's slider row, over a
  fader too (a plain wheel turn still moves the fader); a drag that starts
  on the space between the faders pans the row, as does a middle-button
  drag anywhere on it.
- **Settings ▸ Appearance ▸ Always show scroll bars** (this computer's,
  `workspace/alwaysShowScrollBars`): every scroll bar is drawn all the
  time instead of macOS's overlay bars that appear only while scrolling (a
  `QProxyStyle` over the app style turning off `SH_ScrollBar_Transient`;
  Fusion off macOS never hid them). `AppUtil::saneStyle()` no longer hands
  out the app's own style, which this setting can replace.
- **Connections opens where you'd look for it**: in Classic QLC+ on its
  **Universes** sub-tab (QLC+'s own Inputs/Outputs page, was "Detailed"),
  in the other views on **Devices**.
- **Copy and paste scenery, towers, booms and stands** in the Lighting
  Studio, as trusses, decks and targets already did: everything they have
  (a wall's door too), offset and named "… copy"; one undo.
- **Paste a truss without its fixtures**: the paste's question has
  **Truss only**.
- **A quieter footer** (board Q88, Q89, Q98): the Engine Load chip is off
  unless you turn it on (Settings ▸ Appearance); the power estimate shows
  only for a show with its power set up; the MTC chip only once a timecode
  source is picked (Connections ▸ Devices ▸ MIDI timecode) or code is heard.
- **Move in Black has one switch** (Q91): the Show Tree's **MIB** button.
  Control ▸ Auto Move in Black and its Settings row are gone; Build's
  **Move in black ▾** still shows and changes it.
- **The Show Tree header** (Q90, Q96): **+ Production**, **+ Sub-cue** and
  **Merge** are under **More ▾** (+ Production is on the bar too while the
  show has none); **Upgrade This Show…** shows only while there are chasers
  to upgrade.
- **Upgrade This Show… says what's upgraded already**: a chaser upgraded
  in place is a greyed row with why (*Upgraded already: cue list …*, the
  same text as Build's Send to Show Tree…) and its own **Restore
  original…**; the Show Tree's own chasers are counted under the table, not
  listed; with nothing left it opens and says *Nothing left to upgrade*
  (File menu; the header button stays hidden).
- **A cue's right-click is shorter** (Q93): no Duplicate cue (Duplicate ⌘D
  is on the same menu), and Make the base cue, Mode and Include cue are on
  the cue's page only. + Production shows on a production or empty space.
- **One + Effect ▾ in the Workbench** (Q94) for an EFX or RGB Matrix, and
  one **Script ▾** in the Look Editor (Q95) for New script… / Edit script….
- **GO in Design offers Operate** (Q92), once a session, in the line at the
  top: GO still plays.
- **No Window ▸ Effects** (Q97): Build ▸ Effects is their home.
- **A group set dropped on a Build scene adds its groups** (board Q86):
  *Towers* onto a scene adds *SL* and *SR*, and the drag says so ("Add
  the groups of “Towers” (SL, SR) to “Base”"). It was refused without a
  word; a scene holds fixture groups, not the Show Tree's sets.
- **Show Tree and Run have their own tab icons**: a cue tree and a green
  GO button, instead of both using the chaser icon.
- **Show control and timecode are rows in Connections ▸ Devices** (board
  Q84): **OSC in**, **MIDI Show Control in** and **MIDI timecode**, each
  with its state ("Port 8000 · listening", "Off"); click one to set it up
  beside the tree. The **Show control & sync** sub-tab, the Settings ▸
  Advanced signpost to it and the empty QLab out box are gone.

- **One word per idea, part 2** (board Q77): the Show Tree's busking
  **Looks** are now **Hits** (+ Hit, the Hits section, Adopt as a hit, Copy
  to a hit, `hit "name"` — `look` still works); a layer's looks are
  unchanged. New sections are named Hits; older shows open as they were.
  The effect designer's **Save as preset…** is gone: a palette keeps the
  effect, **Export…** takes it to another show; existing presets stay in
  the browser.

- **Run is where GO is** (board Q74): the footer's **Next:** is status only
  (no GO/Back/Stop/Load menu of its own); a click brings the Run tab
  forward. ⌘↩ / Control ▸ GO and VC widgets work as before. Build ▸ Scenes
  stays in the qlcconsole view.

- **A smaller qlcconsole view** (board Q79): eight tabs in show order —
  Connections, Fixtures, Lighting Studio, Build, Show Tree, Virtual
  Console, Simple Desk, Run (⇧⌘1–⇧⌘8). Shows and Functions are in
  Everything. The **Rig Overview** opens in its own window, kept in front
  of the main window (it no longer docks: docked, it stopped the main
  window from getting narrower than about 1700 px).
- **One Upgrade door** (board Q76): Upgrade This Show… replaces the Show
  Tree's Import chaser… menu and Convert an old show…; Build's Send to Show
  Tree… opens it with just that chaser ticked (the list is filed and shown
  as before). File menu and the Run tab's empty state open it too.

- **Classic QLC+ looks like QLC+** (board Q78): QLC+'s main toolbar, the
  Fixtures tab's twelve buttons and the Functions tab's new-function
  buttons (icons, as QLC+ draws them), and a footer of the mode, the Grand
  Master and Ready only. The other views are unchanged.

- **Show-mode Lock is part of Operate** (board Q80): no separate Control ▸
  Show-mode Lock or ⌘L. Operate locks programmer faders on the Virtual
  Console and the Shows timeline; a console Grand Master fader now works
  in Operate (the lock used to drop it).

- **Edit ▸ Undo says where it works** (board Q81): it undoes the tab in
  front (Build, the Show Tree, Fixtures and the Lighting Studio -- the last
  two share the rig's history; renaming a fixture in the tree is now a
  step of it too; on Connections, its Undo Patch Change, Q115) and elsewhere
  reads "Nothing to undo on this tab", greyed. It no longer undoes a Show
  Tree step from another tab.

- **One production, nothing to choose** (board Q75). A show with a single
  production doesn't show Current, the Production switcher or "· main"
  (unless it has two lists): GO plays its list. A second production brings
  them back. Lesson 1.1 no longer warns students off the Current button.

- **Level… and Colour… are docked** in the Show Tree (board Q61): they open
  in a strip above the command line, inside the window, instead of a
  separate window that could fall behind the main one. Apply / Return sets
  the value, Cancel / Esc leaves it.
- **Help pictures never show this machine's network**: tools/help-shots.sh loads
  only the Loopback plugin (new QLC_IOPLUGIN_DIR override).

- **"Classic" means stock QLC+ only.** Build ▸ Scenes has no Classic
  arrangement any more (the Folders | Classic switch is gone; Scenes lists
  your scene folders). **Window ▸ Functions** opens the stock Functions tab,
  switching to Everything (with a way back) from the qlcconsole view; a show
  saved with Functions in front no longer switches view on open. Build ▸
  Effects' "Classic effects" heading reads "QLC+ effects (EFX, RGB Matrix)".
- **One word per idea** (Q70; labels only — saved shows, settings and
  VC buttons are unchanged). *Stage Look* is now **Plot Symbol**
  (Fixtures right-click, Fixture Properties, the plot's **Show ▸ Show
  Auto fixtures as their closest plot symbol**); the Lighting Studio's
  *Layers* panel is **Plot layers**; *Perform (Operate)* is **Operate**
  everywhere (Settings ▸ Show Tree); *Hold Last Look* / *Clear Held Last
  Look* are **Hold at End** / **Clear Hold at End** (Control menu, a
  Shows track's right-click, the VC button action). Help, the course
  and the help pictures use the new names.
- **File ▸ Import is a submenu** of source types — *From a show file*:
  QLC+ / qlcconsole Workspace, ETC Eos Show; *Fixtures & patch*: QLC+
  Fixtures List — each with its own file filters, then **Any Supported
  File…** (the old Import).
- **Esc backs out** of in-place editors one level: a palette over Build's
  rows (**↩ Back**), a group's layout, the effect bench (asking first if
  the effect isn't kept), a ▣ opened layer, the docked Workbench, the Show
  Tree's Look Editor. Edits stay; renames keep Esc; plain Esc is no
  playback action (Stop all is ⌘⇧Esc).
- **The Show Tree's command line folds its syntax away.** The line stays;
  the three lines of syntax under it show on the **?** button beside it,
  **?** typed first, or **F1** in the line, and the choice is remembered.
  An empty show's page just says how to start.
- **The Run tab with no main cue list** (a QLC+ 4 show) says *This show
  has no cue list yet. Upgrade turns its chasers into one.* with an
  **Upgrade This Show…** button, and GO and the other buttons are grey
  instead of a live-looking green.
- **The Build tab wears a hard-hat icon.**
- **Fixtures tab:** Plot Symbol ▸ is offered in Operate; the toolbar's
  Properties opens Fixture Properties for several fixtures.
- **A dimmer's Auto plot symbol is Ellipsoidal / profile spot** (a lantern
  is a practical now).
- **The boot window shows the version**, build and commit.
- **The Lighting Studio plot draws a pixel fixture's heads where its LED
  layout puts them.**
- **Tab shortcuts follow the view.** ⇧⌘1, ⇧⌘2… number the tabs the
  current workspace view shows, in its order (⇧⌘0 the tenth), and
  renumber when the view changes; the Window menu lists them so, then the
  hidden tabs with no shortcut. In Classic QLC+, Fixtures is ⇧⌘1; in
  qlcconsole the Show Tree is ⇧⌘5 and Run ⇧⌘8 (they were ⇧⌘6 and ⇧⌘0).
- **Settings ▸ Appearance.** Theme, toolbar style, the four footer chips
  (engine load, power estimate, grand master, speed masters) and the speed
  masters' beat moved out of the View menu into a new Appearance tab in
  Settings, applied on OK. The same settings, so earlier choices carry
  over. View now holds Workspace, Address Tool, Rig Overview and Focus
  Mode.
- **One switch each.** The workspace view is set only in View ▸ Workspace
  (Settings ▸ General no longer has a copy), and the toolbar style only in
  Settings ▸ Appearance.
- **No outputs: preview only.** With nothing patched to any output, the
  footer's readiness chip reads *No outputs: preview only* in grey (with
  *· N to check* when something else is listed; a click opens Connections
  or the list) instead of a red *Not ready*. Red is kept for real problems
  on a rig with outputs. The course no longer tells students to ignore red.
- **Auto-open shutters is off for a QLC+ 4.x show.** A show saved
  without the setting loads with it off unless qlcconsole saved it, so an
  old show sends the same DMX here as in QLC+. New shows keep it on, and a
  show now always saves the setting, on or off.
- **Settings, tooltip and menu text** name the paths the help uses:
  Settings ▸ Advanced ▸ Output in the Output Rules dialog, Build → Move in
  black in the move-in-black tooltips, *Fade 10 / 30 seconds and stop*.

### Fixed

- **One OSC packet could hang or crash the console** (RC8, red team H9,
  H10, M5). A bundle element size of 0xFFFFFFFC stepped the parser back
  and forth forever on the GUI thread; a huge size, a size cut short, type
  tags or a string with no end read past the datagram; a float of NaN,
  infinity or out of 0..1 became any byte. `OSCPacketizer::parsePacket()`
  now checks every length against the datagram as an unsigned size, ends
  a bundle on an element that doesn't fit, nests bundles eight deep at
  most, and clamps values to 0..255; the multi-value path cache and the
  path hash table keep 4096 paths at most (`OSC_Test`: 14 tests, 20000
  seeded random datagrams).
- **One short web command could crash the console** (RC8, red team H5,
  H6, L1, L2). `GM_VALUE` alone, `CH|1`, the cue list, frame, clock,
  matrix, IO and user commands read arguments that weren't there; an
  unknown widget id in `getWidgetType`/`getWidgetSubIdList` dereferenced
  null; a URL the parser can't read asserted; a body of any
  Content-Length was buffered (now 413 over 64 MB); and quitting with a
  browser connected deleted each connection twice. Each is checked
  (`WebAccess_Test::shortCommandsDoNotCrash`, `::unknownWidgetIdsDoNotCrash`,
  `::aMalformedUrlDoesNotAbort`, `::aHugeUploadIsRefusedEarly`,
  `::shutdownWithALiveClientIsClean`).
- **A fixture upload could write outside the fixture folder** (RC8, red
  team H7). The name the browser sent went straight into the path
  (`../escaped.qxf`); it is now the file name only, a `.qxf`, or refused.
  Files outside the web folder are served only when the show's Virtual
  Console uses them as a picture, and `..` never leaves it
  (`WebAccessBase::sanitizedFixtureFileName()`;
  `WebAccess_Test::anUploadedFixtureStaysInTheFixtureFolder`,
  `::withoutAuthAFixtureCannotBeStored`, `::uploadNamesAreSanitised`,
  `::filesOutsideTheWebFolderAreNotServed`).
- **Names in the web pages could run as script** (RC8, red team M2). Button,
  slider, label, frame, page, audio trigger and matrix captions, cue list
  function names and notes, universe, profile, device, fixture-file and
  user names were written into the pages as HTML; they are escaped, and
  the page's own updates set text, not HTML
  (`WebAccess_Test::namesFromTheShowAreEscapedInThePage`).
- **Two script lines could crash the timer** (RC8, red team M3, M4).
  `random(1,0)` divided by zero (a crash on x86); the bounds are taken
  either way round. `setfixture` on an unpatched fixture, or one whose
  universe the show doesn't have, wrote past the universe list; it is
  refused (`HostileShow_Test::randomWithEqualBoundsDoesNotCrashTheTimer`,
  `::randomTakesItsBoundsEitherWayRound`, `::setFixtureOnAnUnpatchedFixtureIsSafe`).
- **The Linux AppImage runs without Qt installed** (RC8 packaging). It
  carried a hand-kept list of Qt libraries that missed PrintSupport, the
  Qml/Quick libraries the multimedia plugin needs and FFmpeg's stubs, and
  took libftdi1, FFTW, libmad and FFmpeg itself (a GPL build) from
  whatever machine ran it. It now carries every library it needs beyond a
  desktop's base system (`platforms/linux/appimage-bundle.sh`), with
  `$ORIGIN`-relative library paths, Qt's LGPL FFmpeg, and the JPEG, GIF,
  ICO and SVG-icon plugins; checked on clean Ubuntu 22.04 and 24.04.
- **`./qlcconsole.AppImage --version` started the app** (RC8 packaging):
  the .desktop file's `Exec=qlcconsole --open %f` put `--open` before
  every argument.
- **Finder knew .qlcc, .qxw and .qxf only as "document"** (RC8
  packaging): the Mac app now declares them (`UTExportedTypeDeclarations`
  for .qlcc, `UTImportedTypeDeclarations` for QLC+'s .qxw and .qxf, all
  XML), so they get a kind and an icon of their own.
- **A drag on a locked plot could throw a deck away and save it** (RC8).
  With the plot locked, dragging a riser in a tight deck left it in place
  while the pointer moved, then stored it on release: snapped to the grid,
  pushed clear of its neighbour, it landed decks away and the show was
  marked changed (in Front, five metres downstage and off its riser). A
  drag of anything held still (the plot's lock, its layer's, its own)
  now stores nothing and says why on the status line: **Plot locked —
  Edit Plot to move**, **Layer locked — unlock it in Layers to move**
  (`Monitor_Test::aHeldObjectIsNeverMovedByADrag`, every structure kind,
  Top and Front, plot and layer locks).
- **A locked plot moves nothing, aim targets included** (RC8, board Q183).
  Targets used to stay draggable with the plot locked, so a mis-click on a
  target standing on a riser moved it. **Targets stay adjustable**, beside
  the lock while the plot is locked, lets them be dragged anyway; it is
  your setting (kept on this computer, not in the show) and off to start
  with.
- **Plot layers selected one row on the plot** (RC8). Cmd/Ctrl- or
  Shift-clicking several rows selected them all in the tree but only the
  last on the plot; a stage piece or a hanger in a multi-selection wasn't
  selected at all. Every selected row is now selected on the plot
  (`Monitor_Test::theLayersTreeSelectsEveryRowOnThePlot`).
- **A layer-locked object couldn't be selected even from Plot layers**
  (RC8, board Q178). It is now selectable from the tree (to read its
  properties) and click-through on the plot: a click, a rubber band or
  Select All reaches what is under it. It still can't be moved or deleted.
- **The rulers' band sat beside the item** (RC8). On a target it was
  offset by a foot and three and a half feet too wide (it included the
  room kept for the warning text), on a fixture its label and facing
  arrow; it went stale after a zoom, a scroll or a selection made without
  the mouse; the rulers were unreadable with the plot turned 90°; and in
  metres the teal centre line was 0.12 m off the readouts' centre. The
  band now hugs the object, follows the view, and every overlay works
  from one unrounded mapping (`PlotAlignment_Test`, 62 checks at 1x and
  2x pixel ratios).
- **The rulers count from the centre line** (RC8, board Q179): 0 on the
  centre line, marked **CL**, numbers out to each side with **SR | SL** in
  the corner, and the footer reads **SR 3.20** / **SL 1.50**, the same
  zero as the target readouts. A ⌖ origin you set still wins.
- **Two targets' readouts printed on top of each other** (RC8, board
  Q179). The second now sits under the first; a line target's readout
  shows only while the line is selected
  (`Monitor_Test::targetReadoutsStackAndALineShowsItsWhenSelected`).
- **Align and Distribute lined up corners and dropped lights to the
  floor** (RC8, board Q179). They lined up the fixtures' top-left corners,
  so different-sized fixtures didn't line up, and wrote a height of 0.
  They now line up centres (Same X/Y) or edges (Left/Right/Upstage/
  Downstage), space centres evenly, keep each height, and one Undo puts
  them back (`Monitor_Test::alignAndDistributeUseCentresAndKeepHeight`).
- **A free or deck fixture dragged in a structure editor landed half a
  fixture away and crept** (RC8, board Q179). The editor stored the
  fixture's centre where the plot keeps its corner: in Top it landed half
  its size off the pointer, and in Front and Side it crept along the
  hidden axis on every mouse move. It also jumped its centre to the
  pointer instead of keeping the spot you grabbed. Both fixed
  (`Monitor_Test::aStudioDragKeepsTheCornerAndTheGrab`).
- **The window's contents could stop following its size** (RC8, board
  Q178). After a tab was moved into its own window, the main window could
  grow on a Mac while its contents stayed at the old size. When the
  window and its contents disagree, the app now re-syncs and redraws them,
  and logs it; **Help ▸ Troubleshooting ▸ Copy Layout Report** copies
  every level's size for a bug report
  (`ViewLayout_Test::theLayoutReportAndTheSelfHeal`,
  `::theWindowFollowsResizesAroundADetach`).
- **The main window follows every resize again** (RC8, u9). It could get
  stuck after a tab was moved to its own window: the window grew or shrank
  but the tabs and the status bar stayed at their old size. The cause was
  moving the Rig Overview by its title bar. Qt took that move as a drag
  towards the main window's dock areas. The panel can dock nowhere, so the
  drag ended without being put back, and the main window's layout kept the
  state it had saved for the drag. In that state Qt ignores every resize
  until the app quits. The Rig Overview now moves as a plain window. The
  self-heal also checks that the main window's layout follows: if it is
  stuck, the heal ends a drag that is still holding the mouse, restores
  the layout's own state and lays it out again, and logs it. **Copy
  Layout Report** says whether the layout follows
  (`ViewLayout_Test::aRigOverviewMoveLeavesTheWindowFollowing`,
  `::aStuckMainLayoutIsHealedOnTheNextResize`).
- **A laser showed nothing on the 2D plot** (RC8, board Q178). The Top
  view never drew a laser's beams or a sky laser's stars. With **Show ▸
  Laser & star output** (on by default) every lit laser and star laser
  now shows where its light lands -- on the floor, a deck or the cyc's
  line -- in its live colour and level, about 15 times a second, turning
  with its prism rotation; lasers draw pencil lines out to their landings
  (`Monitor_Test::starFieldShowsOnTheTopPlot`).
- **A show's older copy of a definition was used without a word** (RC8,
  board Q178). When a show carries its own copy of a fixture definition
  and this computer has a different one, the show's stays in use (as
  before), but now the fixture's tooltip on the plot says so, and the line
  at the top says it once as the show opens, with **Review…** for **Use
  This Computer's**. Nothing switches by itself
  (`ShowDifferences_Test::anOlderEmbeddedDefinitionIsSaidOnThePlot`).
- **A line target's ring sat off its dot** (RC8, board Q178). A line
  target drew a point target's ring and crosshair at its 3-D half-way
  point, a few pixels off the mid handle, which read as a misplaced
  target. It now draws a small diamond on the curve at its centre, hidden
  when a handle sits on it; selected and locked are drawn along the curve,
  and its handles always grab before the centre
  (`Monitor_Test::aLineTargetHasNoRingOffItsCurve`).
- **The Show Tree's page came back at no width** (RC8). A split saved
  while the Workbench was docked there (four panes, the page's at 0) was
  restored on the next start; it is now dropped, and a split moved while
  docked isn't saved
  (`ShowTreeView_Test::aSplitSavedWhileDockedDoesNotHideThePage`).

- **A chaser step's Fade or Hold typed with a comma read as 0** (RC7).
  "1,5" in the Chaser editor's Fade In / Hold / Fade Out cells or the
  Workbench walker's step header set the time to nothing.
  `Function::stringToSpeed()` now reads ',' as '.', and "1.5s" / "1,5s"
  as one and a half seconds, so the audio editor and the Virtual
  Console's time fields take either mark too. Tests in de_DE, en_US and C
  (`Function_Test::stringToSpeedTakesEitherDecimalMark`,
  `WorkbenchChaser_Test::stepTimesTakeEitherDecimalMark`).
- **Collect for Transfer left the pictures behind** (RC7). The folder had
  no images/, and the collected show named the pictures where they were
  (the original folder's images/, or ~/Downloads): on another computer
  truss socks, tower faces and plot images were gone. Every picture the
  show uses (truss socks, tower faces, pictures on the plot, RGB matrix
  images, Virtual Console backgrounds and button icons) is copied into the
  folder (`ShowEmbedding::transferPictures()`), and the copy of the show
  names them there, relatively (`Doc::setComponentPathOverrides()`); the
  open show keeps its own paths. A picture placed on the plot (Add Image)
  is now saved relative to the show and kept in its images/ like truss
  and tower pictures. Gobo swaps stay names in the computer's gobo
  library. (`ShowFiles_Test::collectForTransferTakesThePictures`, written
  first and failing, `ShowEmbedding_Test::transferPicturesHaveAPlaceEach`.)
- **Set Mounting Height… asked in metres on a feet show** (RC7). The
  fixture's right-click item and its dialog now use the show's units, like
  the plot's other dialogs (`MonitorFixtureItem::askMountingHeight()`;
  `MonitorFixtureItem_Test::mountingHeightIsInTheShowsUnits`).
- **Two labels** (RC7). Settings ▸ Autosave said ".qxw.autosave" for
  every show: it is *Show*.qlcc.autosave (or .qxw.autosave) beside a saved
  show and untitled.qxw.autosave for one not saved yet. The Patch List…
  tooltip named CSV and PDF only; it lists copy, CSV, XLSX, PDF and
  fixture labels.
- **The help, brought up to date** (RC7). An audit of 129 features against
  the code: 79 outdated, partial or missing rows fixed across
  twelve guides; the three hand-taken pictures (show-tree-workbench,
  build-effects-menu, make-a-layer) showed removed buttons and are now
  HelpShots entries, regenerated by tools/help-shots.sh.
- **A fixture with more channels than a universe holds loads unpatched**
  (RC6, test matrix 2 fuzzing: N1). A damaged or hand-edited show with,
  say, `<Channels>926</Channels>` on a fixture kept all 926 channels with
  only its address reset, and opening it wrote past the universe's
  512-channel buffers (an unchecked heap write in the release build). The
  fixture now loads unpatched and the error log says why, as for a
  universe out of range; the address check counts the mode's own
  channels; and a universe ignores a channel default past its end, as it
  already did a channel's role and modifier. Also in upstream QLC+.
- **A fixture definition with a huge head channel number no longer reads
  past its mode** (RC6, test matrix 2 fuzzing: N2). A head `<Channel>` of
  2^31 or more (from a user fixture, an imported .qxf or a definition
  carried in a .qlcc) passed a signed bounds check and was read as a
  channel, a crash. It is skipped as an undefined channel, here and in
  the power, definition-check and stage-view code that reads head
  channels. Also in upstream QLC+.
- **Connections ▸ Universes lists the open show's universes, no more**
  (RC6, test matrix 2: M1). Each show opened added its universes to the
  list without removing the last show's (78, then 156, then 234 rows),
  and a rename went by row number, so a stale row renamed another
  universe. The list now follows the show's universes exactly, and
  rename, passthrough, the slot and Delete act on the row's own universe.
- **New tests for saved data the mutation run found unguarded** (RC6, test
  matrix 2 mutation gaps 1-3). With a venue turned off or the show
  replaced, no fixture id stays the venue's (a show fixture holding a
  former house id is saved with the show); a Show Tree of only a
  production, nothing baked yet, is saved and reopens; a not-ours range
  in the middle of a universe reads back with the same end. All three
  already behaved: the tests keep them so.
- **The Focus screen keeps its layout while you work** (RC5). Pressing the
  controller's buttons in Quick focus or Venue focus made the panel jump:
  every label that gained or lost a line, or appeared (the beam, the
  change since the save, what was just confirmed), resized the controller
  drawing under it, and a long fixture or device name widened the window.
  Each line now keeps a fixed room whatever it says (cut text is in its
  tooltip), the warnings under a fixture's name have a line of their own,
  the pan and tilt digits are all one width, and the "Use the controller"
  button keeps its place. Focus this cue's panel does the same. Switching
  between the controller and keyboard maps still resizes, as before.
- **The voice is never lost when its output is gone** (RC5). With "Voice
  to:" set to an output that isn't there (a controller unplugged, asleep
  or on Bluetooth), every spoken line, "Controller lost. Lights held."
  included, failed silently. The voice now speaks on the computer's own
  output instead, says once why, and goes back to the chosen output when
  it returns. The output is kept by ID as well as name, so two pads both
  called "Wireless Controller" are told apart.
- **Fixture Properties' orientation diagram shows where a fixed light
  throws** (RC5). It knew only the face's plane: Back drew downstage,
  Bottom drew like Top, and Stage left drew stage right; tilt and a
  Pan/Tilt aim were ignored. It now follows the 3D view's rule (the face's
  side, its tilt, or the aim), draws a light pointing straight down or up
  as a filled dot or a ring, and follows the aim as it is edited.
- **An RGB matrix whose script isn't installed keeps it** (RC5, test
  matrix C1). Its algorithm was dropped on the first save and the show
  reopened as Stripes, without a word (CORP-DEV-1.0's Plasma (Colors)
  matrices). The `<Algorithm>` is now kept as it was and written back
  unchanged, and opening the show says which matrix uses a script this
  computer doesn't have.
- **Save As to another folder keeps the pictures with the new show** (RC5,
  test matrix C3). A truss or tower picture was copied into the old show's
  images/ folder and the new file named images/… where there was none,
  for any save that hadn't set the show's folder first. The save now
  makes the target's folder the show's folder while it writes (and puts it
  back if the save fails), and a folder whose name merely starts the
  same ("Show 2" and "Show") is no longer taken for the show's own.
- **Thread races found by ThreadSanitizer** (RC5, test matrix 2: M1, M2,
  L1, L3). Stop-all could return while a function waited to start, which
  then ran on for File ▸ New or Open to delete under the timer (a rare
  crash; upstream's fix 7e2f4ae84 included). A chaser's runner was
  parented to the chaser from the timer thread. A function's run-state
  flags and Blind are now atomic, and a stop that keeps the function's
  attributes is seen with that choice.
- **The show-file tests fit CI Windows' five minutes** (RC5): each show is
  opened fewer times for the same checks, and Fixture Properties for every
  fixture is its own test program.
- **On Windows, Build and the Show Tree follow the show again** (RC4, test
  matrix W1–W3). The Build outline, Build ▸ Effects and the Show Tree
  Library never refreshed when a function, group, fixture or palette
  changed: their signals were connected from a braced list, which MinGW
  fills with DLL import thunks that connect nothing. Each now has its own
  connect. Also on Windows: a drape driven by a curtain fixture moves, the
  group editor follows its group, and the Controller Test lists its
  inputs (Fixture and FixtureGroup are now exported from the engine DLL,
  and plugin signals are connected by name). The Windows CI test step,
  which had been failing 16 of 190 programs unnoticed, now fails the
  build, and a new source check catches the pattern on every platform.
- **A new or opened show no longer reads freed stage structures** (RC4,
  test matrix M1). File ▸ New or Open deletes every truss, riser, pipe,
  stand, tower, scenery piece and target, and only then rebuilt the rig
  view, whose items still pointed at them: a heap-use-after-free on every
  show change with any structure on the plot, silent in a normal build but
  a possible crash. Deleting one structure (Delete, Undo of a paste) did
  the same to its own item. The model now says when a structure is about
  to go, and the rig view drops the items that borrow it first; a new show
  drops them all when it starts to clear.
- **A mounted fixture's rebuilt plot item no longer starts hidden or
  inverted** (RC4, test matrix SA1). The item rebuilt from a fixture's
  mount left its fixed zoom and flags uninitialised, and shows saved the
  junk (`FixedZoom="1804114660"` with Hidden / InvertedPan / InvertedTilt
  in `stage-structures-demo.qxw` and the course shows). They now start at
  zero, and on load an impossible fixed zoom is dropped with the flags
  saved beside it.
- **The studio's ray cache compares its keys by value** (RC4, test matrix
  SA4): -0.0 and +0.0 are one key, and so is every NaN, where a byte
  compare told them apart.
- **A malformed Art-Net or sACN packet is dropped, not read past** (RC4,
  test matrix 2, fuzzing). Every Art-Net receive path trusted the lengths
  inside the packet: an ArtDmx of 12–17 bytes, an ArtTodData whose UID
  count was more than it carried, and an ArtRdm whose message or
  parameter-data length ran past its end all read beyond the datagram
  (memory any host on the show network could reach). Each is now checked
  before it is read and a packet that doesn't add up is dropped. An
  ArtDmx or sACN packet is held to 512 channels (a longer one overran the
  512-byte input buffer), a sACN packet one byte short of its start code
  is dropped, and an Art-Net universe or RDM address with its top bit set
  is no longer sign-extended. An RDM DEVICE_INFO reply's sensor count is
  read from its own byte; it was the checksum.
- **A chaser or sequence step with a bad number loads** (RC4, test matrix
  2, fuzzing). A `<Step>` without `Number`, or with one negative or past
  the end, was inserted at that index: an abort in a Debug build and
  memory corruption in Release. It is now appended.
- **Undefined behaviour found by UBSan** (RC4, test matrix 2): a channel
  modifier above 127 went from float straight to char, and a new
  Virtual Console slider compared its mode against `SliderMode(-1)`. Both
  are well defined now, with the same results.
- **The fader race test can't starve** (RC4, test matrix 2):
  `GenericFader_Test::aChannelBeingSetUpStaysPutWhileTheUniverseWrites`
  hung to the 300 s watchdog under the Linux coverage build. Its writer
  thread re-took the fader's lock back to back, and a mutex isn't fair;
  the app's universe thread writes once a tick. The writer now lets the
  setter in between writes.
- **A damaged show file says so, and isn't saved over** (RC4, test matrix
  F2). A show cut short or not well formed opened silently as a smaller
  show, and a Save then replaced the original with less. It now opens as
  far as it can be read with *This show file is damaged or incomplete
  (line N)*, the footer keeps the message, and Save goes to Save As
  (offering *show (recovered)*) instead of writing over it. The engine's
  load returns false and logs the line.
- **A fixture on an impossible universe no longer freezes the load** (RC4,
  test matrix F1). `<Universe>65536</Universe>` added 65537 universes one
  at a time, each rebuilding the Show Control page's lists (minutes), and
  `-1` ended in an abort. A show now has at most 1024 universes; a fixture
  past that, negative or not a number loads unpatched and the footer says
  so. The Show Control page rebuilds once for a run of new universes.
  A show reaching the last universes no longer aborts on a Mac either:
  each universe's thread takes file handles, and the app now raises the
  open-file limit (256 by default) as Qt 6.10 and later do themselves.
- **Opening a show no longer marks it modified** (RC4, test matrix F3).
  Building the plot groups each truss with the fixtures rigged on it; a
  show saved without those groups (Office.qlcc, help-demo.qxw) asked
  "Save changes?" on close and wrote an autosave at open. The groups are
  derived the same at every open, so they no longer count as an edit.
- **Times take either decimal mark** (RC4, test matrix L1). In German,
  "1.5" typed into a fade was 15 s (the "." read as a thousands mark).
  Every fade and time field now reads "." and "," both as the decimal
  point, and shows the language's own.
- **The units setting lives with every other setting** (RC4, test matrix
  SA3). On macOS it was kept in `com.qlcplus.qlcconsole` instead of
  `org.qlcplus.qlcconsole`, so settings resets and exports missed it; an
  existing value is moved over once. The fixture editor's toolbar style
  now reads the app's real settings too.
- **Uninitialised members** (RC4, test matrix M2, M3, SA2): the Show Tree
  library filter and a VC button's state and action are set before the
  constructor reads them, and a show-embedding check holds the parameter
  list it points into.
- **An Art-Net node's RDM flag no longer flickers** (RC4, board Q165-a).
  The office CR041R fills its ArtPollReply Status1 from an uncleared
  buffer (0x00 / 0x74 / 0x6F / 0xA9 from reply to reply, the RDM bit set
  in about a quarter of them), so its Devices row flipped between "RDM"
  and "no RDM". The bit is now trusted only once the last five replies
  agree, with the same Status1; a node whose Status1 changes four or more
  times in sixteen replies is junk and reads "no RDM" until it has held
  for 64 replies; an ArtTodData reply proves RDM whatever Status1 says
  (`ArtNetRdmFlag`). The CR041R steadily reads "no RDM"; OLA (0xD2) reads
  "RDM".
- **The connection window's MIDI input channel was one off** (RC3). It
  stored channel N as N and "All channels" as 0, where the MIDI plugin
  reads 0-15 as channels 1-16 and 16 as every channel: "Channel 1" listened
  on channel 2, "All channels" on channel 1 only, and an input with no
  channel set opened as channel 1. It now reads and writes the plugin's
  numbers (the Overview grid had them right).

- **Line targets keep their colour, edit, and snap.** A target is drawn in
  the colour set in Edit Target whether locked or not (a red ring says
  locked; it used to turn wholly red). Targets follow their layer's lock in
  the Front and Side views too, and a dragged target or line handle lands on
  the grid with Snap on (one undo step). The release after a handle drag no
  longer re-snaps the line's centre.
- **The scroll bar no longer covers the layer buttons.** With overlay
  scroll bars (macOS) Plot layers stops a bar's width short of its edge, so
  the bar never lies over a layer's lock.
- **Hangers are picked from Plot layers** (and in a multi-pick).
- **A structure leaving the old "Locked" layer takes its folder** (RC2):
  a truss, tower, riser or boom shown as its folder goes back with the
  folder and everything in it, not alone (`migrateLegacyLocks()`).
- **Matrix Lissajous lights heads off its grid** (RC2). A head past the
  columns or rows its area's grid claims threw in the script ("Cannot
  read property 'r' of undefined") and blanked the whole tick; it now gets
  its own point's level and colour, as Bouncing Balls does.

- **Update All and the show definitions' results are a window** (`BulkResultDialog`),
  not an alert that grew off the screen with nothing to scroll and no Close.
  Definition Updates' Update All / Update from Current and Undo Last Update,
  and Show Definitions' Use This Computer's / Install the Show's: a summary
  ("Updated 14, unchanged 30, 2 errors"), the updated list (maker and model,
  file, old → new version, the show's fixtures using it and what changed) and
  the errors, each scrolling; sized to the screen, resizable, Close, Copy and
  Save as Text. The questions before an update list the files the same way.
- **Renaming a venue with a practice from it** (Branson's testing): the
  practice's way back now follows the new name, so ending it puts the
  renamed venue back on the rig; its corrections, trims, targets and
  house rig always stayed with it (one name inside the one sidecar).
- **Fixture Properties opens for every fixture.** A double-click or
  Fixture Properties… in the Fixture Manager did nothing for a fixture not
  on the plot (a staged one, another venue's house light, one never placed):
  the dialog was built around its plot item and returned without one. It
  opens now, its X, Y and icon rotation greyed with "Not on the plot";
  several selected edit together whether placed or not.
- **A double-click on a universe in Connections opens its connection**
  instead of starting a rename (a click on the selected row, or F2, still
  renames).
- **A controller asleep is never a silent failure** (RC2: an Xbox pad's
  auto-off, then Quick focus started: no message, and the woken pad drove
  nothing). Quick focus started with no controller says so on the panel and
  aloud ("No controller connected. Using the keyboard.", important, so in
  every Feedback setting; said before the first where line, on the new
  `FocusSession::starting()`); a pad that connects during a tool says
  "Controller back." whether it was lost mid-session or never there; and
  Quick focus takes the woken pad over by itself (`FocusModePanel::
  takeOverIfFree()`) unless the keys are nudging (then once they are still
  a second) or the keyboard was chosen (then the panel and voice say to
  click **Use the controller**). The setup dialog no longer remembers
  "Keyboard" when it was the only entry (no pad connected) -- that made
  every later session start on the keyboard with the pad ignored; the
  setting is read from a new key (`focusmode/inputDevice`), so a value left
  by that bug is not. The HID plugin rescans once more 2.5 s after any
  device or GameController-framework connect/disconnect, checks every 3 s
  for a device whose system entry is gone (`isStale()`), and drops a
  same-path device it cannot reopen instead of keeping it listed, patched
  and dead. Tests: `focusmode_test` (asleep at the start, woken mid-move,
  keys nudging, keyboard chosen), `focuscalls_test`, `inputdevicenotices_test`,
  and a new macOS `plugins/hid/test` (`hidgamecontroller_test`: a
  framework-read Xbox or DualSense pad disconnecting and reconnecting).
- **Re-patching an input left with no plugin no longer crashes.** An input
  unpatched by name with a valid line kept an `InputPatch` with no plugin,
  and patching it again dereferenced that null plugin.
- **An upgraded show's originals no longer say "Made by the Show Tree".**
  The chaser Import in place keeps for Restore original, and the scenes and
  collections only it plays that its cue list doesn't play as they are --
  wherever they are filed, so an Eos show's *Eos/Preshow* scenes too, and a
  scene Capture into palettes took out of the list -- open view only (Q141)
  under *Original from the import, kept for Restore original*, naming the
  cue to edit (*The show plays the Show Tree's cue list Haunted Variety
  Show; edit cue 6.1 Backout there*), with **Show in Show Tree** going to
  that cue. Before, they opened editable with nothing said, while the
  list's own chaser beside them, under the same name, opened locked as the
  tree's; editing an original changed nothing that plays. Generated scenes
  and collections keep "Made by the Show Tree — edit it there"; a scene
  the list plays as it is (a ▣ layer), or that something else plays too,
  stays the user's to edit. `ShowTreeController::originalFor()`,
  `originalWhere()`, `lockedTextFor()`, `isLocked()`, used by the
  Functions tab (editor and tooltip), Build's Workbench and Send to Show
  Tree.
- **Classic QLC+ Functions tab: the editor beside the tree, as in QLC+.**
  Picking one function in the tree opens its editor in the right pane
  (`FunctionManager::setOpenOnSelect()`, on in Classic QLC+ only; the other
  views keep double-click, so a click can start a drag into the open
  collection or chaser). A saved `functionmanager/splitter` state that had
  collapsed the editor (or the tree) no longer opens every editor as a
  strip the width of its minimum: `showEditorPane()` puts a pane under a
  fifth of the tab back to half and half. A scene or collection the Show
  Tree made (an Eos import's cue scenes are) opens in its editor, greyed,
  under the "Made by the Show Tree" banner, instead of the banner alone at
  the foot of an empty pane -- together these were "not using the entire
  screen" and "clicking on a scene doesn't open anything". The row being
  edited is a tint of the selection colour with the theme's text colour
  that reads on it (it was the selection colour lightened, under the row's
  own colour: orange on light blue in the dark themes). New
  `ui/test/viewlayout`: every tab of every view at 1280x800, 1920x1080 and
  2560x1440 fills the window (no gap at the right or bottom, no visible
  splitter pane at no width, no pane holding only a strip), and Classic's
  Functions tab opens a scene, a chaser and an EFX from a collapsed saved
  state.
- **Run tab: the state column fits "▷ STANDBY"** (Q115). It was cut to
  "▷ STA…" at the Run tab's large type; it now fits its longest word, bold,
  on a sub-cue's row.
- **A fixture group's row in Plot layers keeps its fixtures selected** on
  the plot: they lit and went out again a moment later.
- **The Show Tree's flags in columns** (board Q104): **S** (Sets), **T**
  (Tracks in) and **R** (Releases) — a count on a cue, a dot on a layer —
  **M** (Mode: B, C) and **F** (Flags: base, skip, no MIB, includes,
  reusable, mix, VC), each header naming itself on hover, instead of one
  column of symbols. Right-click the header to hide any; in a narrow pane
  they fold away before the names do.
- **Shorter layer names in the Show Tree**: a layer on many fixtures names
  the fixture groups they make up ("FOH + 1st Elect") and the rest as the
  first few and a count, instead of every fixture ("Next cue receives",
  the tree, menus).
- **Fixture Properties edits every selected fixture**: double-clicking one
  of several selected fixtures, on the plot or in Plot layers, opens the
  editor for all of them (fixtures in a group or on a truss opened alone
  before; a double-click in the list kept only its own row).
- **Mount on ▸ Truss / Boom / Hanger / Tower acts on every selected
  fixture** when the one right-clicked is among them (it says how many),
  as Deck already did; each keeps its place along.
- **The Lighting Studio keeps the stage in the middle**: a fixture far off
  the grid no longer leaves the view scrolled to one side after a resize,
  and the "stage left / downstage" edge labels no longer smear when the
  plot scrolls.
- **Fixtures dragged together onto a truss all hang on it** (Shift-drop),
  each where it landed along it, not only the one over the truss; in Front
  and Side every free fixture of the selection keeps its drop instead of
  snapping back.
- **Pages squash with the window** instead of being cut off on the right:
  the Lighting Studio's bottom bar, the Workbench's buttons and the
  Connections ▸ Devices row scroll sideways when the window is narrower
  than them. The Lighting Studio no longer needs 1006 px, Build 861 or
  Connections 823 (all now under 640).
- **The rig view no longer asks for your Downloads folder** (board Q85). A
  truss sock or tower face picture chosen from outside the show's folder is
  copied into an **images** folder next to the show when it's saved and
  saved relative to the show, like QLC+'s audio and video files; it opened
  the original every time before, which macOS asks about, and the show
  lost its pictures on another computer.
- **A fade or hold typed on a Show Tree cue is kept when you click away.**
  It was applied only on Return: clicking another cue lost it. Tab, a click
  on another cue or anywhere else, and the page moving on now apply it to
  the cue it was typed for; Esc in the field puts it back. A chaser step's
  times in the Workbench go to the step they were typed for when you walk
  to another.
- **A Closed shutter look closes** (it sent Open on spots with an Open
  capability, e.g. the AT-Spots); *Strobe* strobes, and auto-open defers to
  both.
- **Esc in the Look Editor's colour picker** no longer hides the picker
  for good.
- **A playing scene follows its group's members live**, as Build's help
  says. Its group's fixtures were resolved when it started, so a fixture
  put in the group stayed dark (and one taken out kept the look) until the
  scene restarted. A running scene now picks the change up on the next
  frame: a fixture that joins fades in over the look's fade-in, one that
  leaves is let go of over the scene's fade-out (or at once with none), as
  the scene stopping would, and the rest play on untouched.
- **Lighting Studio: a pasted truss brings its fixtures.** ⌘C / ⌘V (and
  Duplicate selected, Paste features here) copied the truss alone, though the
  shortcuts help said structures copy with their fixtures. Each fixture on a
  copied truss now comes too: a new fixture with the same definition, mode
  and settings, a name of its own ("LX1-1 #2"), hung at the same place on
  the copy. They arrive **unpatched** -- which addresses copies take is a
  patching choice (Patch Others Like This) -- and the plot's status line
  says so. One ⌘Z takes the truss and its fixtures away.
- **Pasting a truss with fixtures asks** (Q55): *Paste N fixtures with
  the truss* → **Patch at next free addresses** (after the originals in
  their universe, the Patch dialog's first-fit, spilling into the next
  universe when it is full), **Leave unpatched**, or **Cancel** (nothing
  pasted). Still one ⌘Z for the whole paste; the status line says where
  they went.
- **Hiding the Workbench stops only what it started.** It started and
  stopped what is loaded (the Design preview, the Operate run) with the
  Master parent, and a Master stop clears every source -- so a function a
  VC button, the Run tab or a cue was already running stopped when the
  Workbench hid or let go of it. It now plays under its own parent and
  takes only that away.
- **Build: deleting and duplicating a function can be undone.** Delete,
  Duplicate, ⌘C ⌘V and Build ▸ Effects' Duplicate / Delete of an EFX or RGB
  Matrix went straight to the show with no step on the shared history, so ⌘Z
  couldn't take them back. Each is now one `PaletteOps::functionStep`: Undo
  brings a deleted function back with its id, in its place in each
  collection, chaser and show track (they ride in the step whole), and hands
  it back to the VC buttons, cue lists and main cue list that let go of it;
  Redo deletes it again. A duplicate's Undo takes the copy away, its Redo
  brings it back with the same id.
- **Park, Highlight and a held last look hold their dimmers.** All three
  wrote the universes straight from the MasterTimer tick, before the
  universe thread's `processFaders()` -- which zeroes every intensity
  channel and then lays the running faders on top. So a parked or
  highlighted fixture went dark or showed the running cue, and a timeline
  track's *Hold at end* and the look a show parks on at its end both went
  dark (pan/tilt held; B1, in the fork since each feature came in). They now
  go out through faders of their own (`OutputLayer`), at new
  `Universe::FaderPriority` levels: **Park** on top, Override and past the
  Grand Master (`Universe::writePastGM`, a new `FadeChannel::PastGM`), still
  taken out by Blackout; **Highlight** just under it, Override, with the
  Grand Master and Blackout applying; the **held last look** under
  everything (`Hold`), merged like any running function -- intensity HTP, a
  function takes an LTP channel, and a starting cue still takes its fixtures
  from the hold. `ParkEffect`, `HighlightEffect` and `LastLookEffect` are no
  longer DMX sources. The precedence is written up on
  `Universe::FaderPriority`. **Flash** (`ProgrammerFlasher`) and **Focus
  mode** (`FocusSession`) had the same bug -- a flash or a focused head's
  light lost its dimmer to the frame and to a running cue -- and go out the
  same way, at `Flash` and `Focus` (Override, between Highlight and Park;
  GM and Blackout apply). `FocusSession` is no longer a DMX source;
  `ProgrammerFlasher` still is, only to time its flashes.
- **A Grand Master move no longer drops an On-when-not-in-use relay.**
  Moving the Grand Master recomputes the output at once
  (`Universe::slotGMValueChanged()` -> `updatePostGMValue()`), from the
  stored value -- 0 for an On-when-not-in-use channel nothing sets -- and
  the floor only came back with the next frame's `applyOnAtOpen()`, so a
  relay could drop for a frame. `updatePostGMValue()` now applies the floor
  itself (`onAtOpenValue()`), so every path that works out the output has
  it.
- **Shows timeline: Undo keeps each track's settings.** The timeline's undo
  snapshot (`ShowManager::captureSnapshot`) held a track's name, mute,
  colour and items only, and Undo rebuilds every track from it -- so any
  Undo reset Hold at end, Solo / Solo-safe, priority, intensity and the
  track lock on every track, unlocked locked items, and dropped a marker's
  cue-list link. They are now in the snapshot and put back.
- **Build: the Beat button shows the tempo a Tap set.** It kept the old
  tempo: `slotTapBeat()` set the BPM under a signal blocker the button's
  text follows. Only `slotBpmChanged()` (which would restart the tapped
  beat) is held off now.
- **A Closed shutter look closes.** A Shutter palette resolved to the
  fixture's Open capability whenever it had one (and to 0, open, on a
  strobe-preset channel), whatever the look's value -- so *Closed* (and
  *Strobe*) sent Open on the AT-Spots, and auto-open had nothing to defer
  to. `QLCPalette::shutterIntent()` now reads the look's value on the
  first target whose shutter has a tagged (then a named) Open, Closed or
  Strobe capability there, and `shutterValueFor()` sends each fixture the
  value as set where it means the same, else its own closed / open / a
  strobe at the same rate. No value or 0 (every look made before, the
  course shows' "Open" among them) is still Open; a strobe-preset channel
  never decides it and has no closed, so it stays open. The Shutter icon
  uses the same code, so a Closed look shows closed; the Look Editor shows
  an open look as the type's Open, keeps a Closed picked at 0 as 1, and no
  longer offers a strobe-only channel's single "Strobe" as a Shutter
  source.

- **Move in black no longer carries over to the next show**: a new show,
  or one saved without it, starts off with the default lead time.
- **An imported chaser of raw scenes plays as the chaser did** (Sample.qxw's
  par chasers ran at about half level); its cue-list number is no longer
  copied onto the new list's chaser.
- **The look-ahead's static output** scales a dimmerless fixture's colour
  by the look's dimmer.
- **Back, then GO, keeps the colours the cues set**: Back and a jump put
  back what the cues before set last, so every cue looks the same however
  you get to it.
- **No "declares no light output" warning** for a curtain, a fan, a hazer
  or a smoke machine.
- **Quick focus draws where the light should point** while you nudge, not
  the nudged DMX.
- **Game controllers**: kept working with qlcconsole behind other windows
  (App Nap); found again when switched back on or after sleep; HID lines
  numbered consistently; every Xbox model read in the right layout; the HID
  plugin no longer opens every HID device or writes a debug file.
- **Studio**: target items are dropped before a new or opened show deletes
  the targets.
- The show's LED layouts are guarded against a running matrix effect while
  they are edited.
- **A timeline Override track wins its dimmers too**, as the help says: a
  lower level on it pulls a light below a Normal track or a cue at full
  (intensity used to mix highest-wins). Park, Focus, a flash and a
  highlight still beat it, the Grand Master and Blackout still apply, and
  when its item ends what plays underneath comes back.
- **A track's intensity set before Start plays**: the track's fader and the
  show's attribute for it are one value, so the level set last (and saved
  with the show) is the one that plays. A track saved at 50% used to start
  at full.
- **Not-ours channels are refused every way a light gets an address.**
  Adding a fixture with an address there (Add Fixture, an RGB panel, the
  plot) and moving a patched one there (Fixture Properties) are refused now,
  as the Patch dialog always refused them; the Add Fixture dialog says the
  address is taken. One check (`Doc::isOnNotOurs`) serves them all.
- **Deleting a scene a timeline plays, then Undo, puts the Show back as it
  was**: one track, its item playing the scene. Undo used to add a second
  track playing a new "Copy of Copy of Walk" and leave a stray "Copy of
  Walk" in the show. Deleting it before the Shows tab was ever opened no
  longer leaves a dead item on the track.
- **ETC ColorSource CYC has a beam angle** (100°), so the plot no longer
  draws it at a guess. ETC publishes none ("asymmetrical"); the value is
  derived from its photometrics and noted in the definition.
- **A sock or tower-face picture in a show not yet saved** keeps its full
  path, whatever folder the app was started from.
- **A venue file from a newer build keeps what this build doesn't know**
  (elements between and inside venues, inside the house rig and a
  practice) through the next save, instead of dropping it.
- **A house light that clashes when a venue goes on goes in unpatched,
  whatever the clash** (docs/design/VENUES.md section 6): on channels the venue keeps,
  or in a Tour slot, as well as on a tour light's channels. It keeps the
  address it asked for and the clash list still names it. A tour light
  that clashes stays as the show has it.

### Known issues

- Under very heavy machine load a fade can finish late (seen in the course
  test's 3 s fade taking ~8 s with dozens of builds running); the universe
  threads run at normal priority.

## [0.2.1] - 2026-10-21

A point release of the Show Tree beta: one top bar, auto-open shutters,
a controller map in Focus mode, sub-cues from QLab, and fixes to Import
chaser, confetti on two-arm beams and the update installer.

### Added
- **Focus mode controller map and device choice.** The Focus mode panel
  draws the controller (an Xbox-style layout, vector, following the theme)
  with each control labelled by its Focus mode action, taken from the
  profile's gamepad roles rather than fixed text: a profile with other names
  (Cross, R1, Options…) shows them, a control it lacks is greyed, unused
  ones (triggers, stick clicks, Guide) are grey. Buttons light while held
  and the stick caps follow the sticks; a click on a control does it.
  **Use: Controller | Keyboard** in the setup dialog and the panel picks
  the device that drives the nudges and the map shown (the keys, labelled
  and lit as pressed, in Keyboard). Default: the controller when one Focus
  mode can use is connected, else the keyboard; the user's choice is kept
  per machine (`focusmode/input`). On the keyboard every controller input
  is swallowed and ignored -- sticks centred, nothing applied -- so a
  resting pad cannot drift a head; keyboard shortcuts work in both. A
  controller disconnecting mid-session switches to the keyboard with a
  note, and returning offers **Use the controller**.
  `ProgrammerController::focusController()` / `focusControllerChanged()` /
  `focusControllerInput()`, `FocusSession::setInputDevice()`.
- **Auto-open shutters** (Settings → Advanced, saved with the show, on by
  default). Like a console's auto open: a head given a level (its dimmer,
  or a colour when it has no dimmer) by any look, layer, cue, slider or
  programmer edit, whose shutter nothing sets, has its shutter opened on
  output, at the definition's open value (an open default, else the
  ShutterOpen / "Shutter open" capability; a strobe preset channel at 0;
  never an iris). An explicit shutter value -- Closed, Strobe, anything --
  always wins, including one a slider or programmer edit left behind; a
  head with no level, or a dimmer only resting at its default, is left
  alone. Each universe applies it after its faders on its own thread, on
  the post-GM values only, so DMX, the 2D view and the Rig Overview agree
  and turning it off restores exactly what the show sets. Shows that never
  turned it off save as before (`<ShutterAutoOpen Enabled="0"/>` only
  when off). The AT-Spots (Focus Spot Three Z, shutter resting at Off) now
  light from White, Full alone. The Programming tab stops warning "no look
  for: shutter" while it is on.
- **Sub-cues from QLab.** OSC `/cue/4.2/go`, `/go 4.2` and MSC GO 4.2 play
  a sub-cue (its cue first); `/subgo` and `/subback` say why when they
  can't; LOAD 4.2 puts a sub-cue on standby and **Next:** in the footer
  and the cue list shows it ("Next: 4.2 — Wash"); STOP 4.2 stops the list
  only while 4.2 is the one playing. ⌥⌘↩ / ⌥⌘⇧↩ go through show control, so their result is
  reported with the rest.
- **Two new look warnings.** The Looks list marks a Colour look that is all
  zero (**Black**), and a position look on fixtures whose definition marks
  every Pan or Tilt channel Fine (**Can't move**: the head stays at 0).

### Changed
- **Settings has General and Advanced tabs.** Advanced holds the show's
  output behaviour (auto-open shutters) and two settings for experienced
  users moved off the one page: the effect script editor, and the Show
  control (QLab) pointer to Connections. Everything else stays on General.
- **One top bar instead of two.** The show controls and the open tab's
  own tools share one row: the tab's tools on the left, **Stop all**,
  **Blackout**, **Blind** and a **Design | Operate** switch (the mode you
  are in lit) on the right, as small icon-and-word buttons. About 57 px
  more for content on every tab (94 px of bars above it before, 37 px
  now). Blackout lights red and Blind blue while on, readable in all six
  themes. A narrow window folds the tab's tools into **»**; the show
  controls never fold. **Settings → Show Controls** can put them in the
  status bar instead, at its right end, leaving the top to the tab's own
  tools; it switches at once, no restart. Same actions and shortcuts
  either way; a tab in a window of its own keeps its tools at its top;
  kiosk mode still has neither. The Show Tree header and the Programming
  tab's row are toolbars now (they fold into » rather than being cut off
  or scrolled), and the Lighting Studio's toolbar uses the same 20 px
  icons as the others.

### Fixed
- **The Show Tree's drop hint stays in sight in the shared top bar.** The
  note that says where a drag will land (and, after a change, what it
  changed) sat at the end of the Show Tree's toolbar, so once the toolbar
  shared the top bar with the show controls it folded into **»** at any
  window narrower than about 1900 px — every laptop. It now stands beside
  the toolbar, just left of **Stop all**, and keeps up to 420 px; the
  buttons fold first.
- **Import chaser keeps an include brighter than the cue's own level.** A
  cue that includes another at full and sets the same fixtures lower itself
  (DanceHysteria's Full Show 0.0.5: 0.0.4's StepTops at full, its own at
  45%) played the 45% after import; the chaser had run both and the full
  level won. The importer now makes such a cue **mix** (Overlap: Mix, *≈
  mix* in the tree) — only where the tree's rule would change its output,
  checked channel by channel — and in a cue that mixes an include plays
  beside the cue's own layers on the same group instead of giving way to
  them, so it plays as the chaser did. The report says which cues and how
  many channels; Convert to tracking keeps them mixing. On DanceHysteria-0.6
  the import dry run is 0 channels different in every cue (Full Show 0.0.5
  marked; 0.0.6 and 0.0.7 already mixed and now match too). The dry run
  (`showtree_test importARealShow`) reads the show's embedded fixture
  definitions, as opening it does, with the user folder kept out, so it
  compares the same on a machine without the author's fixture files, starts
  each playback from the idle rig with channel defaults put back, and fails
  unless 0 channels differ.
- **A dimmer effect on a two-arm beam went black.** One master dimmer
  serving several heads got one scaled write per head, multiplied together:
  confetti's lit arm times its dark one was 0. The brightest head now sets
  it.
- **GO by number on a paused list resumed it and stayed put.** It now plays
  that cue.
- **An OSC float cue number matched nothing.** 2.2 sent as a float read as
  2.200000048; floats now read to the digits they hold.
- **The update installer copes with a stale disk image.** Something
  scanning a fresh download can leave the DMG attached with nothing
  mounted, and every later attach then failed ("the disk image would not
  open"). The macOS update helper now detaches such leftovers first,
  retries a transient attach failure (not a bad image), waits until the
  old mount is really gone, and cleans up if it is stopped part-way; the
  app asks it to stop before killing it, so that cleanup runs. Its error
  says what hdiutil said.
- **Two flaky tests steadied** (Updates_Test's disk images, built now
  without attaching anything; ShowControlUi_Test's OSC port, now checked
  and retried), and the course and office show tests build with GCC's
  -Werror.

### Tooling
- **`make dmg`, `make beta`, `make release` and `make attach`** build the
  signed universal DMG and publish to GitHub Releases through the REST API
  only (`platforms/macos/publish.sh`; docs/dev/RELEASE.md). `make test` builds the
  dev app.
- **Show Tree course** (docs/course): Levels 0 and 1, lessons 0.1-1.5 with
  the Level 1 check, in the course voice, the teaching show-choir rig and
  its shows, a browser practice version of Lesson 1.1, and a test that
  drives every lesson by the mouse.
- **Office show**: a generator for `Office.qlcc` (the office rig test
  show) and its test, run by the gate.

## [0.2.0] - 2026-10-21

The Show Tree release. A show is written as one tree — productions → cue
lists → cues → layers → looks — with tracking, sub-cues and a cue runner
for playback; line targets, line of sight and Focus mode for aiming;
curtains a fixture opens and flies; colour rings on movers; Matrix effects
for pixel boxes; backup WLED lanterns; and output held off the rig
network. Everything in 0.1.0 is in it too.

### Added
- **Software update check and install** (GitHub Releases). A background
  check after start-up and at most once a day, plus **Help → Check for
  Updates…**. It sends one unauthenticated GET of the releases list, with
  ETag / If-None-Match, waits out GitHub's rate-limit reset, and gives up
  quietly offline. Channels are Stable or Pre-release, defaulting to the
  build's own. Versions are compared SemVer-style, with `+qlcconsole.N`
  breaking ties. **Skip This Version** is available. A footer chip shows
  "Update available: X", and a non-modal dialog shows the release notes as
  Markdown. Downloads are verified against the release's `SHA256SUMS`, and
  anything that does not match is refused. On macOS the new app is staged
  beside the old one, after its code signature, Gatekeeper, Team ID and
  bundle id are checked. A detached helper swaps it in at quit, keeps the
  old app until the new one has started, and reopens the show on **Restart
  and Install**. A read-only /Applications falls back to opening the DMG.
  Windows runs the NSIS installer silently after quit. Linux and the Pi are
  notified only. Nothing installs in Perform mode, in kiosk mode, or while a
  function runs. "Install updates automatically" downloads in the
  background and installs at the next quit. `QLCCONSOLE_NO_UPDATES=1` or
  the system-wide `updates/disabled` turns it all off. `release.sh` now
  publishes `SHA256SUMS`, and `./release.sh attach` adds CI's files and
  their checksums.
- **Only transmit on the rig network.** A show can name its rig networks
  (Settings → Network, e.g. `172.18.0.0/20`, saved with the show as
  `<RigNetwork>` in the IO map). With **Only transmit on rig networks** on
  (this computer's setting, default on), Art-Net, E1.31/sACN, OSC and WLED
  output from any interface outside them is **held** — patch kept and saved
  unchanged, line not opened, nothing sent (no default-route unicast, no
  broadcast, no ArtPoll/ArtPollReply/discovery) — and resumes by itself
  within ~5 s on the rig network. Loopback and non-network outputs are not
  affected. A red footer chip ("Output held — not on the rig network
  (172.18.0.0/20). Connected: en0 10.4.12.7") opens the setting;
  **Transmit anyway, this session…** asks first and is never saved. A show
  with none set transmits as before, with an amber footer note and a
  suggestion taken from its patches' saved networks (offered, not written).
- **Focus mode** for aligning the rig before a show: step through the moving
  heads with the controller's bumpers, each aimed at its reference (a
  scene's aim, a stage target, a line target's own point) and lit, nudge its
  pan/tilt calibration offsets with the sticks (the follow spot's stick
  path) or D-pad, A to save (one undo step), B revert, X zero, Y a second
  reference, Menu to leave (asks about unsaved heads). Keyboard fallback for
  all of it. Lighting Studio / Rig Overview **Focus**, View → Focus Mode…
  (⌘⌥F), or View + Menu. Controller profiles gain optional gamepad
  `role=` attributes; the Xbox profile has them and the D-pad.
- **Show Tree** (new tab, ⇧⌘6): productions → cue lists → cues → layers →
  looks, with tracking (Block / Cue-only / Release), includes, one
  precedence rule up and down the chain, a plan view for line targets, and
  preview that matches GO. **Import chaser…** turns an existing chaser into
  a tree (0 channels differ on playback); **Convert to tracking** /
  **Detach to plain chaser** go the other way. A **Looks** section for
  busking (with **Make VC page**), the **Library** with palettes, Recent and
  Pinned, one undo history shared with the Programming tab, and a typed
  command line. Deleting a palette takes it off every look that uses it
  (one Undo puts it all back).
- **Productions, sub-cues and the cue runner.** Several productions per
  show, each with its own main list and timecode; sub-cues 4.1, 4.2… with
  Sub GO or Auto-follow; the **Run** tab (⇧⌘0, Space = GO) and the **Cue
  Runner** VC widget (and **Swap Widget** from a Cue List); OSC `/subgo`,
  `/subback`.
- **Line targets.** A stage target can be a line (or curve): an Aim look
  spreads its heads along it, crosses them, groups them in pairs or halves,
  in hanging or look order.
- **Colour rings on movers.** A mover's LED ring is a head type of its own
  (group by head type makes Movers and Ring groups); ring chases by name;
  drawn live in the 2D plot and Rig Overview; **Change Definition…** moves
  fixtures to a drop-in definition.
- **Create Group(s) from Selection** — one group, a group per head type, or
  a group per head type for each fixture, previewed before anything is made.
- **Palette folders hold any type** — folders first, or Group by type.
- **Matrix effects for pixel boxes.** Fourteen effects in a new Matrix tab
  (bars, chevrons, ripple, rain, checker, sparkle, radar, iris, equaliser,
  snakes, wipes, colour noise, box chase, strobe), across a run of boxes or
  in each box, with white-pixel options (the XL-450's).
- **Curtains that move.** A main drape or traveler can be driven by a
  curtain fixture (bundled **Generic › Stage Curtain**: Open, Open fine,
  Fly): it opens and flies as the channel fades, on the plot and in the Rig
  Overview, and blocks beams where it is (see Line of sight).
- **Backup WLED lanterns.** A WLED universe can drive several devices: a
  backup lantern mirrors the primary without programming anything twice.
  Right-click the universe in Connections (or the Fixture Manager) →
  **WLED Devices / Backup Lanterns…** to add, remove and reorder devices
  (the top one is the primary), each with its own address and channel count
  if it needs one; one undo step. Every device is sent to on its own, so a
  dead or hanging one never holds up the others, and one that comes back is
  sent the whole look again. Connections says "1 of 2 answering — … not
  answering", the footer names the silent backup, and the rig view shows
  the first device that answers. Saved as `outputIP2`, `outputIP3`… beside
  `outputIP`; older versions ignore them and drive the primary alone.
- **Line of sight for follow spots and aiming.** The stage's solid features
  — drapes and travelers as they hang (closed blocks, the open gap doesn't,
  flown is out of the way), walls and the proscenium, platform and riser
  sides, towers, and trusses/pipes/stands at least 20 cm thick — are checked
  between each aimed head and its point; a head's own mount never counts.
  The Followspot effect's **Fade When Blocked** (ms; 0 = off) fades a
  blocked head out and back; an Aim look's **Dim lights that can't see the
  target** (off by default) does the same for any aimed look. Reach
  warnings name the blocker ("blocked by Main drape"), the Lighting Studio
  plot draws blocked aim lines red to the blocker, and **Show → Line of
  sight** sets which kinds block and whether the 3D views stop beams at
  them. Effect scripts read `sceneTarget.blocked` / `blockedBy` /
  `blockedKind` / `blockedAt` / `clearance` (also on `aimAt` slots). A
  line target checks each head's own point on the line; a curtain driven by
  a fixture blocks where that fixture has it now.

### Changed
- **A new production is current when nothing else has GO.** In the Show
  Tree, a production made while no production is current and the main cue
  list isn't some other chaser becomes the current one, so a first
  production plays from the Run tab without **Make current**. Adding a
  production never takes GO from one the operator chose.
- **Coloured light reads as its colour in the rig views.** Light landing on
  a grey or white surface (a cyc, the deck) now takes it over in the
  light's colour: a full blue wash on the cyc draws blue, not white with a
  lavender tint. White light looks as before, and coloured surfaces (LED
  strips, drapes) keep their own colour.

### Fixed
- **Beams stop at risers and the floor in the rig views.** A wash thrown
  across a riser went through it, lighting the air behind it, and its cone
  carried on below the stage floor (the cone's edge was followed to the
  surface the middle of the beam landed on, a drape far beyond). A beam now
  stops at a platform's side as well as its top, each edge of the cone ends
  at what it meets, and a side or front elevation cuts the beam round the
  risers it meets and shows the wash on their tops and faces as a band.
- **Calibration offsets no longer show in the rig views.** A head's pan/tilt
  offsets correct the physical fixture: the DMX keeps them, but the plot,
  its gauges, the Studio, the Rig Overview, beams and footprints now draw
  the intended aim. Fixture Properties' **Test orientation → Aim at target**
  uses the aim solver (it was 180° out and solved standing heads as hung).
- macOS Xbox controller (raw mode): axes now arrive in the order the Xbox
  profile names them (the right stick was reported as the left trigger),
  and the D-pad is reported.
- **Crash on quit with the Show Tree open.** Closing the app while its
  window was still up could crash: the Show Tree tab stopped its preview on
  a show that had already been freed.
- **The cue page's drop area is readable in every theme.** "Drag groups or
  fixtures here…" was nearly invisible on the dark themes (Blue especially).
- **Chaser teardown use-after-free.** Deleting a chaser while its runner was
  still running freed the steps the runner reads (an intermittent "double
  free" on Linux).

## [0.1.0] - Unreleased

First public release. qlcconsole is a fork of
[QLC+ 4.14.2](https://github.com/mcallegari/qlcplus), rebuilt around a
console-first programmer-mode workflow.

**Platforms:**
- **macOS** — one app for Apple silicon and Intel Macs (macOS 12 Monterey
  or later), signed and notarized, as a DMG.
- **Windows** — a 64-bit installer (Windows 10 or later). Not code-signed
  yet, so SmartScreen asks before it runs.
- **Linux** — an x86_64 AppImage.

**Soak-tested** (2026-10-16 → 17, the DanceHysteria show, three 8-hour
phases — the real show, a scaled-up show, rough handling with reloads —
with DMX output stripped): no crashes or hangs on Linux x86_64 (Debian 13),
Linux arm64 or macOS in any phase. On Windows 10 (a VM) the real-show phase
ran clean; the scaled phase was cut short by a Windows Update reboot, and
a shorter Windows re-soak is planned.

### Added
- **QLab and show control.** Chase steps carry cue numbers (a Cue column in
  the chaser editor, with Renumber); a chase can be the main cue list or
  have a list number; **MIDI Show Control** and **OSC** can GO, LOAD, STOP,
  PAUSE, RESUME, RESET and ALL OFF them. The footer's **Next:** shows what
  the main list's GO plays next; GO (⌘↩) and Back (⌘⇧↩) work from any
  window; the Virtual Console cue list shows cue numbers and what's next.
  **Skip** a step without deleting it — GO, Next, Back and auto-follow pass
  over it.
- **Connections → Show control & sync** — one page for what controls the
  show from outside and what it syncs to: OSC in (port, listening or not,
  the last command), MSC in (device number, **Listen on** all MIDI inputs
  or just one, the last command), and the MIDI timecode source with its
  sync health. The timecode source is saved with the show.
- **Sub-cues** — a chase used as a cue lists its own steps under it as
  4.1, 4.2…; set to **Sub GO** they wait for Sub GO (⌥⌘↩, Sub Back ⌥⌘⇧↩)
  while GO moves on to the next cue. Shown in the chaser editor, the
  Virtual Console cue list (with Sub GO / Sub Back buttons) and the footer
  ("Sub: 4.2 · Next: 5").
- **Output trouble is reported** — an Art-Net or E1.31 output that can't
  send, an Art-Net node that stops answering, or a node port reporting a
  DMX short shows in the footer (with **Open Connections**) and in red on
  the universe's row in Connections. It settles before it warns, so a
  brief hiccup doesn't flicker on and off.
- **Shows carry their own definitions** — a `.qlcc` saves the fixture
  definitions and effect scripts it uses. Opened on another computer, the
  show's own copies are used (**Install on This Computer** keeps the ones
  it lacks); where they differ from that computer's the footer says so and
  **Review…** shows the differences. **File → Collect for Transfer…** gathers a
  show and everything it needs into one folder.
- **One beat clock and speed masters.** Every effect and beat chase reads
  one clock (effects started apart are on the same beat); a Tap on the
  Programming toolbar. Up to sixteen **speed masters**, each its own BPM and
  tap, rate and pause, or following the main clock or another master by a
  ratio; a look, chase, step or collection runs on one, and the footer
  shows each master's beat. **GO on the beat** holds a GO to the next beat
  or bar.
- **Spread** — an effect's phase spread across its heads: by order,
  columns, rows or across the stage, forward, reversed, from the centre or
  the ends, mirrored or in blocks, or out from / round the look's aim; a
  preview in the look editor.
- **The stack checker** — the Looks list marks a look the one below always
  covers, an effect another covers, a dimmer only some heads get, and says
  why.
- **Patch list** — every fixture's patch, where its universe goes and what
  it hangs on, as CSV or a printable PDF (Fixtures → Patch List…).
  **Labels…** prints a label per fixture (all, or the selected rows) on
  Avery 5160 sheets or a 62 mm roll: name, universe and address, mode,
  and a network fixture's name (its IP on mouseover in the list).
- **Units** — Settings → Units picks mm, cm, m, inches or feet (kg or lb
  to match); fixture sizes and weights show in it and take any unit typed
  with the number (`7.5"`, `6' 3"`, `26.5 lb`), and the Studio's grid
  follows it. Files still store millimetres and kilograms.
- **In-app pictures** — the guides show the main window, footer,
  Programming tab, effect browser, Patch dialog and more with numbered
  marks; click one for full size.
- **The Rig Overview on the graphics card** (Metal on a Mac, OpenGL
  elsewhere) with its fixtures worked out on every core: a fully lit
  208-fixture show from about a second a frame to 15 ms.
  A **GPU** box turns it off. Its own **Layers** menu shows and hides
  layers — the same switch as the Studio's eye.
- **Washes look like washes** — a pool fades past its beam angle for a wash
  and stays crisp for a profile; PC and Fresnel lenses are softest. Pools
  show on decks and steps.
- **Programming tab** — a dedicated top-level tab for building scenes/"looks":
  searchable/foldered palette and function trees, drag-and-drop palettes onto
  looks, groups onto dynamic targets, fixtures onto fixed targets. Inline look
  editor for color, dimmer gradient, XY pan-tilt, and gobo/shutter. Live
  DMX/2D preview while editing (Design mode).
- **Group scenes** — scenes that target a fixture group dynamically, so a
  look can be reused across different fixture sets.
- **Fixture Manager enhancements** — fixture-group folders, empty-group
  creation, and a drag-and-drop head-layout grid editor (place fixtures on
  cells, add a whole group as a block, move sub-groups as a unit).
- **Show timeline** — explicit show length with a Logic-style end handle and
  park-at-end behavior, so a show doesn't scroll off into nothing once MTC
  runs past its end.
- **MIDI timecode sync-health** — live rate/jitter/latency readout with a
  healthy/unstable verdict, to help diagnose timing issues against real
  hardware.
- **Effect scripting system** — a scripted effect lifecycle (one-shot bursts,
  sweeps, reveals) with audio- and MIDI-reactive effects; see
  [EFFECTSCRIPT_API.md](docs/dev/EFFECTSCRIPT_API.md) and
  [EFFECT_LIFECYCLE_DESIGN.md](docs/design/EFFECT_LIFECYCLE_DESIGN.md).
- **Effect presets** — named, reusable configurations layered over effect
  scripts; see [EFFECTPRESET_DESIGN.md](docs/design/EFFECTPRESET_DESIGN.md).
- **Lighting Studio** — a rigging tab for the physical rig: place and rig
  trusses, towers, platforms and steps, pipes, stands, hangers, a
  cyclorama and power sources; drag a fixture onto a structure to mount it,
  with select/move-together group behavior; a Layers panel for organizing
  the plot; Power/DMX/Network/Stage-only overlays. The plot is seen from
  Top, Front or Side, and each structure's own editor adds an **Angled** 3D
  view; **View → Rig Overview…** (⇧⌘R) opens the whole rig in 3D in a window
  of its own. See [the feature guide](docs/features/lighting-studio.md).
- **The rig view is lit by the show** — in Design mode the selected look
  (or live output) lights the 3D rig: beams per head that carry past their
  target and land as pools on the deck, platforms or cyc; brightness from
  the fixture's declared lumens or watts; a Haze setting (None / Light /
  Medium / Heavy) with a glow round lit LEDs; gobos, gobo rotation, prisms
  and your own gobo images per fixture; pixel bars lit section by section;
  truss socks and tower faces (with printed patterns) glowing with the
  bars inside; people targets lit in the colour that reaches them. A moving
  head's footprint shows everywhere its pan and tilt can reach.
- **Lanterns and hangers** — hangers are rigging, like a truss: clamped to
  a truss or tower with an arm and a drop to one hook, edited in the rig
  view and copied to every tower in one step. A lantern body glows all
  round, with its LEDs (a hanging cluster or tape) seen through clear or
  diffusing glass.
- **Fixtures tab** — a Power folder for modeling power sources/circuits and
  assigning fixtures to them, plus a per-universe DMX address usage grid.
- **Connections tab** — the I/O manager rebuilt around a strict tree
  hierarchy (host → protocol → interface → target → port → universe), with
  right-click menus scoped to exactly what applies at each level, IP-first
  patching, rerouting a line's universes to a different interface in one
  step, and "portable" patches: opening a workspace on a machine missing the
  network it was built for keeps the mapping intact (instead of losing it)
  without broadcasting to the wrong place. Ctrl+Z undoes the last
  patch/universe change made here.
- **Control-surface engine** — a device-agnostic engine for hardware
  control surfaces (role/page vocabulary, context-aware LED feedback), with
  an OpenDeck PMJ Black 1 overlay underway; APC40 mk2 and Xbox controller
  support planned on the same engine.
- **Consistent startup window** — app icon/name/version, a scrolling log of
  what's loading, and a progress bar cover the whole boot sequence (plugin/
  fixture/profile loading, opening a workspace passed on the command line,
  autosave recovery) on every platform, replacing the old indeterminate,
  macOS-only progress dialog. The main window now only ever appears once
  everything is actually ready.
- **Real-time DMX output timing** — on macOS the DMX timer thread asks the
  OS for real-time scheduling, fixing missed output ticks on a busy
  machine. On Windows it has a thread of its own with "Pro Audio"
  priority; on Linux it asks for real-time priority, which a stock install
  doesn't grant (it then runs at normal priority).
- **Backstage color themes** — six selectable app-wide color themes (View →
  Theme): Default, Tan, Blue, QLC+ Original, Red Shift (keeps the blue
  channel near-zero, for working in the dark without wrecking night vision),
  and VS Code Dark.
- **Move-in-black / pre-positioning** — Mark cues to silently pre-position
  movers before a reveal, with a live dangle-detector footer chip flagging
  any fixture left un-marked.
- **Look scope** — a Scene/Look can record whether it is meant for the
  whole stage or a specific fixture group. It is kept in the show file but
  no longer shown in the Looks editor: it changes nothing that lights, and
  next to Targets it read as a second place to choose fixtures.
- Real **File → Import** for `.qxw` — merge fixtures, fixture groups, and
  functions (with their full dependency closure) from another workspace
  file into the one currently open, with automatic ID-collision remapping.
- Rebrand throughout: application, launcher, and fixture-editor binaries,
  macOS app bundle, and About box now identify as qlcconsole, with clear
  in-app attribution to QLC+ and its original authors.
- **Inventory-first workflow** — fixtures can be added to an inventory with
  no address, then placed, grouped and programmed before they are patched
  (they send no DMX until then). A docked Inventory panel in Lighting Studio
  drags them onto trusses, risers and towers; the **Patch** dialog patches
  or re-addresses a selection in one go (keeping their spacing or packed),
  and fixtures can be returned to the inventory in Design mode. Drop
  fixtures or a group on a universe in Fixture Manager to patch them there.
- **Network design** — place Art-Net/sACN nodes and wireless DMX
  transmitters/receivers on the plot (from a catalog of common gear, or
  your own saved models); the Network overlay draws each port's cable run
  through its fixtures, and **More → Network Report…** lists nodes, ports,
  universes and run lengths, with Copy and Save CSV. Unpatched fixtures can
  be placed on the nearest node port with room.
- **WLED output** — Wi-Fi LED devices running WLED get one universe each,
  by IP, sent as WLED's own JSON state only when the look changes (about ten
  times a second at most). Devices that don't answer, or are on weak Wi-Fi,
  are reported in the footer; while the rig view is open it shows what each
  device's LEDs are actually doing. Looks can pick WLED's own effects for
  the device to run, and **160 WLED effects** play in qlcconsole itself —
  every 1D effect, the 23 sound-reactive ones on the audio input. Tried on
  real devices only briefly so far.
- **Scene transitions** — a scene can have a Transition in and out that
  reaches each fixture by where it stands: wipes across, up/down or
  front-to-back, from/to the centre, dissolve, or along each bar, set on
  the scene's canvas in the Programming tab.
- **Effect browser** — the look editor's effect picker is a searchable
  browser with categories, a Recent list and a live 16-light preview of
  each effect. The RGB Matrix effects hidden behind same-named scripts are
  listed too ("Plasma (RGB Matrix)"), including the bottom-up Fire.
- **Readiness footer** — the "Ready" chip becomes "Not ready (N)" and lists
  unpatched fixtures, fixture types with no light output declared, address
  clashes, duplicate names, unreadable or duplicate definition files,
  universes with fixtures but no output, WLED devices not answering, files
  in cloud storage not on this computer, and fixtures with no definition
  here. Select rows (shift-click for a range) and fix them from the list.
  See [the feature guide](docs/features/other-improvements.md#readiness-footer).
- **Cloud-storage safety** — online-only files in a synced folder
  (Synology Drive, iCloud, OneDrive, Dropbox) are skipped at startup
  instead of waited on, with a footer warning and **Download Now**. A
  **show cache** on this computer keeps every non-shipped definition a show
  uses; before a show loads, each comes from the library, the cache, or a
  cloud fetch you can Skip.
- **Fixture definition repair** — a definition that won't load opens in
  the Fixture Editor's repair view, showing where it breaks and offering
  tested repairs; a Problems panel checks definitions as you edit, and each
  definition shows whether it is Included or your own (Local).
- **Stage targets** gain kinds (Person, Drum kit, Area, Structure), can
  follow the truss, platform or tower they're bound to, and scenes say
  "can't reach" when a head's pan/tilt range can't get there.
- **Layers panel** — rename any row with Enter, Select All Similar, fixture
  groups listed under the structures their fixtures are on, and plot
  selection mirrored in the list.
- **Plot** — Select All (⌘A), one undo per drag, and one lock per layer
  (everything locked is outlined red).
- Fixture names are unique: renaming to a taken name is refused, a
  duplicate is numbered on add or import, and older shows' duplicates can
  be numbered from the footer or Fixture Manager.
- A batch of network fixtures gets one IP each, counting up from the first.
- The look editor warns when a colour look is nearly dark (a hue picked
  from black), and a palette being edited is tried on the open look so the
  rig follows.
- Programming tab: search over Fixtures & groups, and "← Back to <scene>"
  from a fixture group's layout view.

- **In-app help** — F1 opens the guide for whatever is in front (each tab,
  the Rig Overview, Fixture Properties, the Patch dialog, the look editor,
  the power dialogs); the Help menu lists Getting Started, What's New,
  Keyboard and Mouse, Effects and Troubleshooting, with search across every
  guide. The guides are bundled into the app, and a test checks every link
  in them.
- New guides: Getting Started (startup and the ways a show comes together),
  What's New, Keyboard and Mouse, Effects, Troubleshooting.
- **Text** effect — words on a pixel grid, scrolling or still, in the look's
  colours; effect scripts can declare a `"text"` setting (a text box in the
  look editor). The RGB Matrix Text algorithm gains a **Centered** style.
- **Step Test Pattern** effect — strips counted, steps numbered and named,
  and a spinner that stops if output freezes.
- **Patch Others Like This** / the Patch dialog's **Match** — like
  structures (four towers, four steps) patched alike: each fixture at its
  counterpart's address, in its own structure's universe.
- **Mount on → Deck** — the selection stood on the deck under each (or a
  named one), upright, on its top, nothing floating.
- The Rig Overview follows the Lighting Studio's layers.

### Changed
- The version you see is the release: the About box, `--version` and
  Finder say **0.1.0**, with the build (`4.14.2+qlcconsole.<N>`, what a saved
  show records) and the commit beside it (see [RELEASE.md](docs/dev/RELEASE.md)).
- **Qt 6.8 or later only**; Qt 5 is no longer supported (the last tree that
  built on it is tagged `qt5-last`).
- Opening the app goes straight into qlcconsole — no window asking whether
  to open the Fixture Editor (Fixtures → Fixture Editor…; a double-clicked
  definition still opens in it).
- Showing and hiding layers, and their labels, work in Operate mode; locking
  stays a Design-mode change.
- A look stacks one way: top to bottom, the lower wins; an effect's colour
  replaces the base; dimmer effects scale and multiply; a Colour or Dimmer
  under an effect is that effect's only.
- Main tab order regrouped to follow the build workflow: Hardware →
  Inputs/Outputs → Lighting Studio → Functions → Programming → Shows →
  Virtual Console → Simple Desk.
- Function Manager, Virtual Console, the Programming tab, and the Show
  Editor each replaced their long rows of individual "New X" buttons with a
  compact "Add ▾"/"Edit ▾" dropdown; a View → Toolbar Style menu switches
  every toolbar at once between icons+text, icons-only, and text-only.
- Lock is now the layer's lock: locking any object locks its layer. Older
  shows' per-object locks move onto a locked layer named "Locked" on open.
- When two local definition files describe the same fixture, the most
  recently changed one is used.
- View → Rig Overview… opens its window without switching to the Lighting
  Studio tab.
- The effect script called "Fire" is now "Firelight" (looks using
  it keep it), so the RGB Matrix Fire is reachable again.

- A drag in the Lighting Studio only moves a fixture; **Shift** held as you
  drop hangs it on the truss or pipe, or stands it on the deck, it's over
  (the outline turns green while it would). Inventory drops still place.
  A mounted fixture is only offered a truss or pipe at its own height.
- **Functions** has no tab — Window → Functions (⇧⌘4) opens it in a window
  of its own.
- ⇧⌘R closes the Rig Overview when it's in front; ⌘W closes it too.
- Orientation is offered for anything that pans or tilts, bar-shaped or not,
  and Test orientation names its centred pose (straight up / down / out).
- Fixtures with a structure above them draw faded and dashed in the Top
  view; the rulers band any selection and mark the middle of what's dragged.
- The Connections Devices header is one row.
- Opening a show with many universes is much faster: a 94-universe show
  loads in about 9 s (was 34 s), in a tenth of the memory.
- A fixture whose definition isn't on this computer draws in the rig view
  as one small box (not a wall of red heads); the footer says which folder
  to copy the definition into, and **Fetch Definitions** looks there again.
- Off a Mac: the themes are readable (buttons, lists and splitter handles
  follow the theme), and the help spells keys Ctrl / Alt / Shift.
- Linux: the app icon shows at every size, and on Wayland.
- Effects on big pixel rigs: about 8 ms a tick for 96 × 64 pixels (was 68);
  the rig view about 9 ms a frame on a 200-fixture show (was 51).

### Fixed
- **Lights behind a closed curtain glowed through it in the Rig Overview.**
  Steps just upstage of the closed main drape showed their haze glow on the
  drape and on the floor in front of it, and the pools their light made on
  the back of the cloth. Opaque scenery and platforms now hide a light's
  glow, and pools on the far side of a drape stay there; where the drape is
  open the glow shows through the gap, and a scrim is still see-through.
- **Saving a fixture definition could stall for minutes on a busy Mac:**
  it flushed every disk instead of the one file. It now writes the file
  whole (or not at all) and flushes only that file.
- **Universe patches were lost when a show was opened away from its
  network.** Opening a show on a computer without the interface it was
  patched to (a laptop off the show VLAN) and saving it wrote the show
  without those patches — every Art-Net universe on that interface gone,
  however often it was re-patched. Patches that can't be opened are now
  kept, shown as offline ("not present — kept, will reconnect"), saved back
  unchanged, and reconnect by themselves when the network appears; inputs,
  feedback and patches to plugins not installed are kept the same way.
  Art-Net, E1.31 and OSC patches also **follow the network** rather than
  one interface address: the same show opens patched on any console on the
  show network, through whichever interface (or route) reaches it.
- A workspace whose last-active tab was Lighting Studio could come up with
  the whole 2D plot empty on a fresh launch — trusses, layers, and every
  fixture missing — even though the save was completely intact.
- Selecting a truss no longer drags along a fixture you click immediately
  afterward, and dragging a fixture bound to a truss no longer drags the
  truss along with it.
- A fixture dropped near (not exactly centered on) a truss can now be
  placed anywhere across the truss's width while still touching it,
  matching how fixtures are actually rigged, instead of always snapping to
  dead center.
- A show file with two fixtures on overlapping addresses dropped the
  second on load, with every group, scene and cue that used it. It now
  loads unpatched and flagged, and is saved back as it was.
- A fixture whose definition was missing was saved as "Generic", losing
  the real fixture for good. It now keeps and saves its manufacturer, model
  and mode, saving warns first, and Fetch Definitions restores it.
- Startup could hang for as long as cloud storage took to answer, or for
  good when it couldn't be reached.
- A steady effect could flash: the output sometimes caught it between
  frames and sent a blank one.
- An unpatched fixture in a running scene could crash the app.
- A gobo look sent nothing, and a new gobo look had no wheel to pick from.
- A look dropped on the canvas now lands where it was aimed, and a colour
  change to a look reaches every scene that uses it.
- Creating a palette or function in a new folder renamed the workspace's
  first look to the folder's name.
- Add Fixture gave every fixture in a network batch the same IP.
- Lanterns on hangers that kept an earlier mount's face drew on their side;
  a fixture on a hanger now always hangs straight.
- A light at the foot of a tower, moved under the bar on top of it, was
  hung on the bar.
- A copy of a fixture's physical data recompiled a regular expression and
  wrote a guessed power figure into the copy.
- **Don't Save** left the unsaved show's autosave behind, so every start
  offered the discarded work back.
- Two static looks on one channel kept the higher value (Blue then Red came
  out magenta-ish); a second Colour look moved a colour wheel; an Aim or a
  Dimmer after a movement effect did nothing; Breathe did nothing on movers
  with only a head dimmer.
- The speed master's beat blinked in the footer with nothing playing.
- The Xbox controller profile was installed where the HID plugin never
  looked.
- A crash under heavy load: with a busy show running, scenes and effects
  starting and stopping could corrupt memory and bring the app down (found
  in a 24-hour soak). Writes past the end of a universe are refused too.
- Lighting Studio's **Add Target**, **Add Person**, **Copy** and **Paste**
  did nothing.
- The patch grid didn't follow universes being added or removed, and the
  Function Manager's buttons didn't follow the selection.
- Windows: a slow tick could pile up hundreds of timer threads until the
  app stopped responding.
- Windows: the app felt sluggish — every output check walked every network
  interface; and USB devices plugged in while running weren't noticed.
- Art-Net send-failure warnings flickered on and off for a target that
  never answered; and Connections read a merging node port as "SHORT
  DETECTED".
- Engine: a fader's priority could be raised but never lowered, and an
  overriding 16-bit channel wrote only its low byte, to the coarse address.
  Nothing in 0.1.0 hit either yet; fixed ahead of the features that will.
- Rig Overview: an RGB fixture with no dimmer channel (pixel bars, many
  par cans) drew far too dark, or black, when dimmed: its level was counted
  twice.
- macOS: pressing the empty canvas in Structure Studio's Angled view to orbit
  crashed the app. Qt 6.11 draws its move cursor (and the wait/busy ones)
  from a colour-profiled picture that it frees too early (QTBUG-147602); the
  move cursor is now the open hand (closed while dragging) on macOS, and
  wait/busy the arrow. Linux and Windows are unchanged.
- macOS: the same Qt 6.11 fault (QTBUG-147602) could crash the app wherever
  one of its own pictures -- an icon, a gobo, a help picture -- was handed to
  AppKit, since 508 of the 660 bundled PNGs carried a colour profile. The
  profiles are removed (the pixels are unchanged, and the app never used
  them), and the test gate now fails if one comes back.

### Known issues
- **Windows:** on heavy shows (around 90 universes with thousands of
  pixel fixtures) the engine couldn't keep its tick rate. A fix is in
  (the test VM now ticks that show at about 8 ms on average) but it hasn't
  had a long soak on a heavy show yet. Moderate shows run normally.
- **macOS:** over a long run the on-screen app's memory grows with no crash
  or slowdown — about 50 MB an hour in the first 24-hour soak; in the
  second, 312 → 492 MB over the 8-hour real-show phase. Being tracked
  down.
- **Linux:** DMX output timing runs at normal priority unless the system
  grants real-time priority (CAP_SYS_NICE or an rtprio limit).
- The universal Mac app has no OLA plugin.
- Not yet tried against the real thing: QLab / MIDI Show Control end to
  end, Art-Net trouble reporting on a failing node, and opening a show's
  carried definitions on a machine without them.

[0.2.1]: https://github.com/sandinak/qlcconsole/releases/tag/v0.2.1
[0.2.0]: https://github.com/sandinak/qlcconsole/releases/tag/v0.2.0
[0.1.0]: https://github.com/sandinak/qlcconsole/releases/tag/v0.1.0
