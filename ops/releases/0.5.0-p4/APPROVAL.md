# 0.5.0-p4: installation and approval

`manifest.json` in this folder was written on 2026-12-16 before the install, and is kept unchanged: its digest is
cited by the candidate's archive and handoff records. Its notes ("NOT INSTALLED") describe that moment. What
happened after:

- **Installed 2026-12-16 13:47 UTC** on the owner's approval: the AU only, the archived bytes (installed tree
  `59e1ffd1e40217541266416b14be0dd4d04d7bbe09ccdee3be986238c7d08244`, equal to `au.tree.txt`). auval passed and
  reported 0.5.0 (0x500) with the 19 parameters as in 0.4.2 ([auval record](../../../docs/evidence/auval-p4-0.5.0.txt)).
  No VST3 was installed.
- **Approved 2026-12-17** by the owner after the audition in Logic Pro: "I have auditioned and approved FRACTURE
  0.5.0 in Logic Pro." ([P4-AUDITION-CHECKLIST.md](../../../docs/P4-AUDITION-CHECKLIST.md), Outcome).
- **Checked 2026-12-17:** the archived AU (tree `59e1ffd1…`, binary `e5e59031…`) and VST3 (tree `14b8a411…`, binary
  `2f3bf98f…`) and the installed AU still match this folder's records.

An audition approval, not a release decision: these bytes are not signed for distribution or notarized (the AU
carries only the linker's ad-hoc signature and fails `codesign --verify --strict`), and they are never published.
The public release is a new candidate built and qualified in P5.
