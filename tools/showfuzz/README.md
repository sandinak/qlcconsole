# showfuzz: damaged files, over and over

Feeds the engine files that are damaged, cut off, far too long or plain wrong,
hundreds a second, under a memory checker, and lists every different fault it
finds. It covers everything the engine reads from a file: shows, a show
imported into another one, fixture definitions (`.qxf`, `.d4`), effect and RGB
Matrix scripts, controller profiles, channel modifiers, bundles and presets,
Eos files and magic sheets, MIDI files, venues, desk files, the crash-resume
record, pictures and sound.

It never runs in the gate and is built only when asked for.

## Build

Clang 16 or later on Linux (Apple's clang has no libFuzzer; Homebrew's `llvm`
has).

```sh
cmake -S . -B build-fuzz -G Ninja -DQLC_SHOWFUZZ=ON \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Debug -DQLC_AI_ASSIST=OFF \
  -DCMAKE_CXX_FLAGS="-O1 -g1 -fsanitize=address,undefined,fuzzer-no-link -fno-omit-frame-pointer"
CCC_OVERRIDE_OPTIONS="#+-Wno-error" cmake --build build-fuzz --target showfuzz
```

The Linux build stops on any warning, which is set for GCC: clang warns about
other things, and `CCC_OVERRIDE_OPTIONS` (clang's own) lets those pass.

## Run

```sh
tools/showfuzz/showfuzz.py build-fuzz                               # every kind, a minute each
tools/showfuzz/showfuzz.py build-fuzz --kinds show,qxf --seconds 1800
```

Each kind starts from the repo's own files, never from a real show. A line for
each different fault says what went wrong, where in our code, how many files
do it, and names one. What it grew is kept in `/tmp/showfuzz/KIND/corpus`, so
the next run goes on from there. One file again, with the app's own messages:

```sh
SHOWFUZZ=show SHOWFUZZ_LOUD=1 build-fuzz/tools/showfuzz/showfuzz FILE
```

## When it finds one

1. Fix it where the file is read, for every file like it, not only this one.
2. Put the shortest file that did it into that reader's own unit test, as text:
   the gate runs that, not this.
3. Run the kind again.

## How it changes a file

`mutate.h` knows XML: it changes a value to one that is often wrong (`-1`, the
largest number there is, `nan`, `../../x`, nothing), copies an element inside
itself, takes one out, swaps two, cuts the file short. Everything else is
libFuzzer's own, with the seeds' names as its dictionary.

## In the app itself

`ui/test/roundtrip` goes further than reading: it opens each show, saves it,
opens that and saves it again. The gate does four shows; this does every one
and leaves both saves in the folder (made first), with what the first save of
an older show says in another way (`OLD`):

```sh
ROUNDTRIP_ALL=/tmp/saves build/ui/test/roundtrip/roundtrip_test nothingIsLost -maxwarnings 0
```

Damaged shows, opened, played and saved in the app, ways 0 to 49 (about a
second each; run a few ranges side by side):

```sh
ROUNDTRIP_DAMAGED=0,50 build/ui/test/roundtrip/roundtrip_test damagedShowsNeverStopTheApp
```

A save cut short at every file call it makes: a full disk, a folder that
can't be written, the app killed there. The show on disk must be the old one
or the new one, whole, and a save that failed must say so (Linux):

```sh
gcc -shared -fPIC -o /tmp/cutshort.so tools/showfuzz/cutshort.c -ldl
LD_PRELOAD=/tmp/cutshort.so build/ui/test/roundtrip/roundtrip_test aSaveCutAnywhereKeepsAWholeShow
```
