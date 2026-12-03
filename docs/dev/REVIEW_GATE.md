# The Show Review gate

`showreviewshows_test` (engine/test/showreviewshows) runs Show Review, the
`--review` command-line engine with the repo's own resources, over every show
file git tracks: `docs/course/shows`, `resources/samples/Sample.qxw`,
`test-workspaces`, and the shows under the test directories. Each show has a
file in `engine/test/showreviewshows/expected/` named after its repo path
(`/` written `__`, `.txt` added) with one line per open finding:

    PWR-12 warning fx:3,fx:4

That is the check id, its severity and what it is about (sorted), with no
wording, ids of runs or times, so rewording a message does not move it.
FILE-03 (this computer's copy of an embedded definition differs) is left out:
it depends on the user's own fixtures folder.

A show that newly warns, stops warning or changes what a finding is about
fails the gate with the lines gained (`+`) and lost (`-`) per show. A show
with a blocker fails outright. A new show with no file, and a file whose show
is gone, fail too.

## Changing the lists on purpose

Decide first whether the new finding is a real problem in the show (fix the
show or the check) or intended (a lesson that is broken on purpose, a rig
that patches no output). Then regenerate and read the diff:

    QLC_REVIEW_UPDATE=1 ./showreviewshows_test    # in build/engine/test/showreviewshows
    git diff engine/test/showreviewshows/expected

On the gate pool the copy is thrown away, so the test also prints every file
between `=== EXPECTED name.txt` and `=== END` lines in the log
(`GATE_ENV="QLC_REVIEW_UPDATE=1"` with `QLC_TEST_ONLY="engine/test/showreviewshows"`).
Say why each moved line moved in the commit message.
