# Animation editor continuation — next agent handoff

- **From:** `anim-attack-editor` (after the 1a/1b/return/active-window/preview
  sequence)
- **Date:** 2026-11-30
- **Checkout:** `C:\mimita-v9`, shared branch
- **Tracker:** `issue-f671d8d149fd`; build blocker `issue-32c0f38eb701`;
  pose-jitter bug `issue-1510df0047db`
- **Specs:** `docs/specs/animations/animations.md`,
  `docs/specs/animations/animation-editor.md`,
  `docs/specs/animations/animation-and-weapon-pose-editor.md`,
  `docs/specs/creators/monster-authoring.md`,
  `docs/specs/creators/weapon-authoring.md`

## Proven already (do not redo)

| Slice | Generation / run | Proof |
|---|---|---|
| 1a editor shell + `anim_target` + spec events + save round-trip | gen 916, `20261129_234413` | `evidence-889ec30c875f`, `task-proof-fcfba738a436` |
| 1b dense keys + per-phase weapon attachment tracks | gen 926, `20261130_053640` | `evidence-af9179ced71d`, `task-proof-5913a7203eef` |
| Return-to-idle phase (parse/timing/client emission/`action.phase.resolved`) | gen 929, `20261130_055742_anim-return-proof` | `evidence-28fe404afb8d`, `task-proof-67fe8108854f` |
| Active-only contact damage for authored melee | gen 931, `20261130_060945_anim-gate-proof` | `evidence-bd18d2e73d2d`, `task-proof-fcd3e948a423` |
| In-world preview actor (render + 1 Hz event) | gen 935, `20261130_063451` | `evidence-bc111241c5f2` |
| Attack timeline editor (phases + spheres + save + non-damaging preview) | gen 945, `20261130_152233_anim-attack-proof` | `evidence-6cc1b575abab`, `task-proof-a49b204ab5fb` |

Key runtime facts:

- Claws attack phases are windup 6 / active 8 / recovery 12 / return 8.
- All 13 claw contact-damage events in the gate run fell inside
  `[action_start+6, +14)`; zero outside.
- Attack definition saved to `config/attacks/<avatar>/<attack>.json` with
  phases and active spheres; the preview draws only inside the active window.

## Immediate next task — animation pose jitter (user report 2026-11-30)

Report: "client anim pos and server anim pos jittering between them like every
tick making jittering and not smooth to look at".

Investigation so far (facts, no stage pinned yet):

- The live fixed-tick loop **does** set the presentation alpha
  (`setAnimationRenderAlpha(simClock.alpha())` in
  `src/engine/engine-tick-replay.cpp`), so interpolation is active; fractional
  alpha values appear in runtime samples.
- `playerRenderPartTransform` rejects interpolation when the previous-to-current
  part step exceeds 8 m and returns the raw pose; runtime samples show that
  firing (8 m and 253 m) with `used_previous:false`, producing one-frame snaps
  at boundaries.
- Remote actor root motion is interpolated separately in
  `multiplayer-interpolation` (delayed, monotonic render tick); limb poses come
  from the fixed animation tick. The two can disagree even when each is smooth.
- Local prediction reconciliation was clean in the sampled run (0 corrections).

Next steps: add the spec's `anim.pose.interpolation.sampled`,
`anim.pose.step.check`, `anim.pose.tick_pair`, `anim.pose.snap`,
`anim.pose.tick_pair_mismatch` events; run a pinned walking scenario at a render
rate above 60; isolate in this order — stale previous pose → root/pose tick
mismatch → local reconciliation under latency → catch-up tick alpha
bookkeeping. Then reset the previous pose on respawn/teleport and prove the
per-frame step distribution before/after. Human look required.

Spec + regression:
`docs/specs/animations/animations.md` § "No unintended pose jitter
(2026-11-30)" and `docs/regressions/animations/pose-jitter-REG-2026-11-30.md`.

## Remaining work after the jitter fix

1. **Server consumption of attack definitions**: wire
   `config/attacks/<avatar>/<attack>.json` to the shared combat owner and the
   actor preset (active spheres, server-owned damage). Client authoring only
   today.
2. **Per-phase body/weapon pose inside the attack definition**: merge the
   action phase pose contract into the attack file (currently phases + spheres
   only; pose lives on the weapon/action path).
3. **Override-aware marker retiming**: the melee clip-timeline index
   (`src/combat/weapon-melee-config.cpp`) reads library JSON directly. Retimed
   markers need an actor-aware, override-aware timeline source. Contract is
   recorded in `animations.md`; do not make it preview-only.
4. **Human visual pass**: preview actor, red active arm, sphere preview, and
   return-to-idle motion.

## Build / environment

- Test runs are currently blocked by a pending EXE build whose link fails:
  `undefined reference to ActorCollisionConfig::instance()`,
  `ActorCollisionConfig::pollHotReload`, `NpcDifficultyConfig::instance()`,
  `NpcDifficultyConfig::pollReload()` from `src/network/server.cpp`
  (`issue-32c0f38eb701`). Proof runs used
  `python devscripts/dev-loop.py --request start-runtime --runtime <name>
  --runtime-launch-mode <mode>`.
- Runtime client command queue:
  `logs/<date>/<run>/dev-loop/agent-command-client-01.jsonl` (not the `.dev`
  queue).
- Named-runtime runtimes do not all show a `run.json`; use the run directory
  name and the client journal.
- Build queue is congested; request through `agent-coord build request --auto`,
  approve per policy, then `dev-loop --request agent-build`. Regenerate the
  packet codegen immediately before sealing.

## Ownership traps

- `src/mapeditor/map-editor.cpp` — animation/attack editor (this work).
- `src/combat/weapon-pose.*`, `src/combat/weapon-melee-config.*`,
  `src/combat/melee-client.cpp`, `src/network/multiplayer-interpolation.cpp`,
  `src/network/server-physical-contact-actors.cpp` — animation/combat owners;
  coordinate before editing if another agent is active.
- `src/network/server-npcs.cpp`, `src/npc/*` — `horde-npc-stationary-fix`.
- `src/rpg/*`, packet schema, `multiplayer-tick.cpp` — `rpg-profile-sync`.
- `config/gamemodes/payload.json`, payload runtime — payload agent.
- `userdata/` is gitignored; do not put authored content there.

## Commands used for the proofs

```text
python devscripts/dev-loop.py --request start-runtime --runtime <name> --runtime-launch-mode 41
# queue: mapeditor 1, anim_editor 1, anim_target preview, attack_edit claw_test,
# attack_phase active 10, attack_sphere_add claw, attack_sphere_center claw 0 0 1.5,
# attack_sphere_radius claw 0.6, attack_sphere_window claw 0 10, attack_save,
# anim_scrub 8
python devscripts/dev-loop.py --request stop-runtime --runtime <name>
python devscripts/agent-coord.py proof record issue-f671d8d149fd --kind integration \
  --generation <gen> --run-id <run> --event attack.saved --client-journal <journal>
```
