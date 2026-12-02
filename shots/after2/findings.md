# transport (fix/053-transport-bench9 a98727cf2)
Verdict: PASS with must-fix: restore a readable TC source combo.
- Transport visible in every mode at 3 sizes; follow-MTC greys A/B/No count/Play/Cycle yet leaves them visible; clock and buttons on one row in a bordered panel; 1024x640 own row under main bar is acceptable and findable.
- fix UX-36: "TC 0…" source combo elided to a stub at all sizes, even 1920 (must fix).
- nit UX-36: "Len…" at 1024x640.
- nit UX-36: Follow MTC is icon only at 1024x640 (state is pressed look only).
Not verifiable from shots: tooltip text, dark theme panel contrast, Cycle on-state (no shot shows it on; off state is a dim bowtie glyph, reads as hourglass only loosely), To Start greyed while playing (no playing shot).
Checked: UX-34, UX-36, UX-37, UX-23, UX-09
