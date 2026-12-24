# Which gate step loses memory

macOS loses memory while gates run ("belongs to no program", `docs/dev/POOL_FAILURES.md`). These scripts look for the step.

Unowned memory = anonymous pages + pages stored in the compressor - the sum of every process's footprint. Swap is not
added, because the compressor's count seems to include pages already swapped out; `gate-mem.sh` does add it. The value is
rough. Read the change, and compare it with an idle control.

On the Mac being measured (no sudo, nothing changed):

- `memsample.sh OUT.csv 30`: one CSV line every 30 s. `touch OUT.csv.stop` ends it.
- `buckets.sh`: one snapshot (vm_stat, zprint, ioclasscount, processes, open files).
- `pertest2.sh BUILD_DIR OUT IDLE:60 SPAWN:1500 ui/test/showscale:2 ...`: unowned memory before and after each item.
- `serial1.sh`: an example that runs `pertest2.sh` over the timing-sensitive tests; its gate id is that day's.
- `after.sh GATE_ID`: `buckets.sh` at each phase of a running gate, at its end and 15 minutes later.

On what is already logged (`collect.sh DIR name=dest ...` first, then `python3 X.py DIR`):

- `phase.py`: loss in a gate's build, test and alone phases. `slot.py`: per timing-sensitive test, by its time slot.
- `bytest.py`: loss with and without each test in partial runs. `an.py`, `an2.py DIR name`: per restart, per gate cluster.
- `owned.py SNAPSHOT...`: the unowned part, split into resident and compressed.
