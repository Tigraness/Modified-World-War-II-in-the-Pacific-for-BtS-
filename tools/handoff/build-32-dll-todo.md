# Build 32: DLL changes waiting for Tigran's go

Tigran, 22 Dec 2026: "put all the DLL changes on to do list so we can do it all in once, when I ask for it."
The first list (great people names, Ruijin, helicopters) was built in e17468c. This is the next one.

## 1. A log of worker deaths and captures
Tigran, 22 Dec 2026: "Would be nice to log total worker deaths and captures".

New log `Logs/WW2_Workers.log`, only when logging is on in the ini, no scanning, no effect on play. "Workers" are the
5 worker units; UNITCLASS_WORKER is only the Laborer, so test for the worker ability, not that class.
- One line per event: turn, owner, unit, tile, and what happened:
  - `malaria`: died finishing a job on jungle, with the job (`CvUnit::build`, the `bWW2Malaria` branch)
  - `captured`: by whom, and which unit the captor got (end of `CvUnit::kill`, after `initUnit`)
  - `captured, then disbanded`: the computer captor threw it away (two places there: `AI_captureUnit` says no, or the
    new unit is killed at once because of danger)
  - `killed`: by whom (in `CvUnit::kill`, when there is a killer and no capture)
  - `lost`: no killer, for example disbanded, or its nation or ship went down
- Take care that one loss gives one line: `kill(true)` only marks the unit, and `kill` runs again later.
- Once a turn, and at the end of the game, a line per nation with running totals of each kind.
- `tools/autorun/summarize_logs.py` puts the totals in summary.md.

Why the DLL: the game tells Python only that an enemy killed a unit. It does not say that a worker was captured, and
the event for other losses is switched off (USE_ON_UNIT_LOST_CALLBACK is 0).
