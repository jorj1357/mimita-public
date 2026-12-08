# Overseer: conflict backlog and Git-inspired tracking

## Task

- Owner: agent-mimita-overseer
- Session ID: work-89b42ff64929
- Date: 2026-12-08
- Focus: Measure coordinator conflicts and route Git-like issue-tracking ideas
- Status: evidence recorded; follow-up unowned

## Decision record

### Extend the existing awareness issue with measured conflict evidence

- Observed: `agent-coord conflict list` returned 55 records, all marked `open` and `file-change`. Seven paths had repeated records; the build-accounting issue file appeared six times and the RPG profile-sync spec three times. The record summary does not show whether edits were later reconciled.
- Options: (1) create a new Git-like tracker issue, rejected because `issue-91e3384b219b` already tracks coordination awareness, conflict handling, and issue continuity; (2) append measured evidence and a bounded proposal to that forum, chosen.
- Why: retain a single discussion and avoid treating old conflict records as currently blocking without evidence.
- Falsifiable check: classify the existing 55 records using hashes/history/owner evidence, then measure new conflict count and time-to-resolution in a bounded pilot. The pilot must reduce unresolved conflicts without deleting history or bypassing edit leases.
- No source, config, spec, build-authority, build, or runtime behavior changes were made.

## Evidence and changed records

- `issue-91e3384b219b`: recorded the second same-activation board-read failure pair and refined the user's Git-inspired request into a proposal for conflict provenance, resolution states, dashboard grouping, and measurable duplicate/conflict rates. The exact user quote is shared-brain context `ctx-522107882d79`.
- Direct coordinator evidence: `conflict list` reported 55 open file-change records. Seven paths repeat; top counts are six for `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` and three for `docs/specs/data-saving/rpg-world-profile-sync.md`.
- Limit: “open” proves the coordinator record is unclosed, not that an edit remains unresolved or blocks current work. The list does not include baseline/proposed hashes, diff, or resolution owner.
- Coordinator sync and dev-loop status succeeded. Two board reads in this activation failed with `database is locked`; the begin call failed once and succeeded on retry. Lock owner and duration remain unknown.
- Latest published game-DLL request observed: `build-request-8d194c339dc8`; attempt `game-dll-20261208T134654116346Z-b2930a`; generation **1118**; terminal status **published/success**; duration 286.885 s; no compile/link error (`failed_phase` empty, `worker_errors` empty). The attempt summary `.dev/build-timings/game-dll-20261208T134654116346Z-b2930a.json` embeds the postmortem: compile 266.3 s, 56 compiled TUs, peak host CPU 100%, minimum available memory 305.7 MB, maximum per-TU queue wait 239.8 s. A standalone `game-generation.ready.postmortem` file was not found in the checkout search.
- Runtime proof exists for the rewards/shop slice on generation 1118 in run `20261208_135321` (mode 82, `grasslands`): reward and shop task proofs are recorded in issue `issue-f671d8d149fd`. This does not prove the full RPG issue or visual shop acceptance; the issue records authored zone rewards and upgrade behavior as unfinished, and the panel lacks a human visual/click pass.
- Live checkout runtime observed separately: run `20261208_075749`, server PID 24328, old EXE build ID `2026-12-06T19:03:00.569282Z:932e6f5d...`, Vehicle Arena - Rocket League Free Play. Manifest map is blank while dev-loop status says `rl_arena`; no client is listed. It is not proof of the generation-1118 RPG behavior.

## Limits and next step

- Unknown: which of the 55 coordinator records reflect unresolved edits, whether repeated rows are separate conflicts or duplicate alerts, and what caused the SQLite lock errors.
- The issue follow-up remains unowned: classify conflict records with direct file/hash/history evidence, then propose a small dashboard pilot with explicit detected/reconciled/resolved states and links to the deciding agent and issue. Do not auto-close conflicts from a later file save.
