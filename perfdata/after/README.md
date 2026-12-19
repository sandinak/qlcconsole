# Show Tree speed-up: before and after

Release builds on dink (M4), 2026-12-18, run one at a time in the order
before1, after1, before2, after2, after3, before3.

- before: next fd9d55082 plus the bench
- after: claude/project-thread-voem79 b5fbda5c6 plus the same bench

after1 is not a clean run: Spotlight (mds_stores, about 2.5 cores) and Time
Machine were busy on dink. It is kept, not counted. The samples are after3's.
