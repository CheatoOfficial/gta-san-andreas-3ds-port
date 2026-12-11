# Campaign log

Every unattended measurement this campaign produces, appended automatically by `3ds-work/auto-commit.ps1` and pushed to
`main`. One line per event: `DONE` results carry the frame timing and texture counters, `FAIL` lines name what did not
produce evidence, `STALL` lines record a run that had to be killed.

The full machine transcript lives in `3ds-work/auto-summary.txt` (git-ignored); this file is the durable, reviewable
digest. Analysis, verdicts and preset changes stay in the documents they belong to - `3DS_PRESETS.md`,
`3DS_VALIDATION.md`, `HANDOFF.md`.

<!-- results below are appended by the campaign -->
