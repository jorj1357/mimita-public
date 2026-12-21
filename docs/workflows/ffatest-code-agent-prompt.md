# Code agent prompt for ffatest

Copy the following into the coding agent's task.

---

# Implement and verify the playable MiMITA creation “ffatest”

You own issue `issue-66dded389b23`. Continue autonomously through audit,
specification, implementation, root-dev-loop verification, Gate 1 evidence and
Gate 2 handoff. Do not stop after a build or a source-only audit.

## Read first

1. `AGENTS.md` and `docs/ROUTER.md`.
2. `docs/specs/gamemodes/headshot-ffa-luau.md` — target contract and rules.
3. This handoff.
4. `issue brief issue-66dded389b23 --cold` and the issue document
   `docs/issues/feature/20261221-implement-luau-authored-headshot-ffa-from-review-issue-66dded389b23.md`.
5. Linked original user contexts, especially `ctx-33b684b31f0e`,
   `ctx-c961cbea0832` and the existing capability audit appended by
   `opencode-ffatest-plan`.

Treat the existing audit as a starting point. Verify every path, symbol and
claim, and convert it into structured issue findings instead of redoing it from
zero.

## What ffatest is

`ffatest` is not a hardcoded C++ mode or a permanent `config/gamemodes/ffatest.json`
substitute. It is a creation authored and tuned through MiMITA’s in-game creation
and Luau workflow. In the real game the user must be able to:

- open **My Creations**, see **ffatest**, open it in **Edit**, and press **Play**;
- play a repeating, competitive, headshot-only free-for-all match;
- play human versus NPC and NPC versus NPC;
- edit mode settings and NPC behavior in Luau while running, with invalid scripts
  preserving the last valid revision;
- exit cleanly with all mode-scoped camera, movement, weapon, avatar, NPC, HUD and
  effect overrides restored.

Native engine owners provide generic, reusable, validated capabilities. Luau
owns ffatest mode rules, settings, NPC decisions and presentation tuning.

## User-facing match rules

- **Match flow:** FFA, each actor independent. 5s intermission, 3-2-1-GO
  countdown, 5-minute active round, first actor to 20 eliminations wins, timeout
  without a score-limit winner is a draw even if one actor leads, 5s results
  showing leader username/stable actor ID or tied leaders, then reset scores,
  respawn actors and repeat. Server authority owns phases/scores/results.
- **Avatars/view:** competitive boy/girl pair with equal gameplay dimensions and
  hit volumes; normal third-person remote animations; human forced first person;
  locally show only the separate equipment viewmodel and existing crosshair, no
  local body parts. Restore on exit/disconnect/script failure.
- **Head-only scoring:** hitscan from camera/head position; actual intersections
  with authoritative visible hit volumes; head hits may damage/eliminate and
  score; body hits cause zero damage and zero score; existing authority rejects
  world obstruction, self hits and duplicate confirmations; join confirmed
  result, region/eligibility, damage and score by event ID.
- **AWP/sniper preset:** magazine 999, reserve 9999, hold RMB aim, FOV 0.5x, aim
  speed 0.5x, head multiplier 5, charge reaches 100% at 60 server ticks,
  requested base damage samples 1 tick=5, 30=15, 60=65 (head 25/75/325), 60-tick
  fire delay after accepted shot (not reload delay).
- **Rifle preset:** magazine 30, reserve 9999, 0.03s vs 5-tick cadence conflict
  to resolve/flag, deterministic up-left recoil per accepted shot affecting aim,
  crouch recoil 0.6x and movement 0.5x, no random spread or airborne penalty,
  configurable accumulation/recovery.
- **Movement:** WASD/crouch/jump only; disable dash/down-dash/freeze; shared
  accel/decel; aim/crouch speed modifiers; jump preserves horizontal momentum;
  zero air friction; landing ground friction/decel; narrow landing-window bhop
  with small capped gain; no airborne accuracy penalty.
- **NPCs/eight actors:** same avatar/scoring/equipment/movement rules; NPC versus
  NPC and human versus NPC; Luau-owned configurable aim difficulty, reaction,
  strafe, crouch and jump decisions with reproducible seed; support 8 actors
  total for the expanded test.
- **Presentation/live authoring:** editable replicated firing visuals with
  visible origin/endpoint/actor attribution; cosmetic effects separate from
  authority; creation discoverable as ffatest in My Creations; scripts/settings
  persist and live reload; invalid script preserves last valid revision; cleanup
  on exit/disconnect/script failure; no manual C++ edits for ordinary tuning.

## Conflicts and open decisions

Resolve or clearly flag in the spec before implementing: rifle cadence (0.03s vs
5 ticks), AWP charge interpolation/reset/unscoped behavior, exact competitive
boy/girl asset IDs and dimension normalization, simultaneous threshold winners,
empty sessions, disconnects, respawn timing, eight-actor composition, and
movement/recoil tuning defaults.

## Known audit starting point

Existing audit says native FFA lifecycle, visible hit volumes/hitscan, weapon
definitions, first-person camera, shared movement, NPC spawn/movement input and
script last-valid reload exist. Likely missing/partial: generic Luau creation
mode registration/selection and phase ownership (Play Local hardcodes sandbox);
per-actor FFA score/draw/results HUD for Luau; mode-scoped avatar/camera/
movement/weapon/hit/NPC/effect policy with atomic validation and cleanup; full
local body hiding in first person (currently only head hidden); AWP charge;
aim/crouch movement modifiers; script-commanded NPC aim/attack and seed; replicated
scripted firing effects; actual ffatest creation/template. Verify each item and
record first missing step, owner, proposed generic capability, dependencies,
alternatives, risk/rollback and acceptance proof.

## Required shared issue workflow

1. `agent-coord.py begin` / `sync`; coordinate shared edits and leases.
2. Use structured findings on `issue-66dded389b23` (`interpretation`,
   `user_experience`, `related_issue`, `current_code`, `missing_capability`,
   `hypothesis`, `alternative`, `event`, `external_reference`,
   `implementation`, `test`). Include verified path/line/function/purpose/call
   chain/commit/collection time/dirty status. Run `issue research check` and
   `issue research complete`; keep the cold brief self-contained.
3. Update the spec decision log for resolved/flagged conflicts and missing
   generic capability contracts before native code.
4. Implement through existing owners; preserve other modes and unrelated edits.
5. Build/test only through the root dev-loop: build note, approved build request,
   pinned runs, never a direct compiler or second dev-loop.
6. Record Gate 1 as a `technical_review` finding covering evidence, coverage,
   duplication, regressions and efficiency plus verified Level 1 runtime evidence
   and passing regression attempt. Gate 2 is a separate human visual review; do
   not self-approve.

## Verification required through the root dev-loop

Record exact build IDs, generations, DLL/EXE hashes, run IDs, script hashes,
journal paths, test results and visual evidence. Verify: My Creations > ffatest
Edit and Play; avatar/first-person/viewmodel/crosshair; server-confirmed
head-only scoring and body/obstruction/self/duplicate rejection; rifle and sniper
presets and live settings reload; invalid-script recovery; NPC vs NPC and human
vs NPC; 8-actor test; intermission/countdown/5m active/first-to-20/timeout
draw/results/reset/respawn/repeating rounds; exit cleanup; existing modes
unaffected. A build alone does not complete the issue.

## Final report

Return updated capability matrix, changed paths, generic capabilities added,
build/request/run IDs, script hashes, journal paths, visual evidence, Gate 1
result, Gate 2 status, remaining decisions and exact steps to open ffatest in
game. Report unresolved gaps honestly.
