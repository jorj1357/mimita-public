# Animation editor M2/M3 handoff

- **From:** `anim-editor-impl` / `animation-m2-m3-handoff`
- **Date:** 2026-11-28
- **Checkout:** `C:\mimita-v9`, branch `checkpoint/one-checkout-condensation-20261111`
- **Current published generation:** 836
- **DLL SHA-256:** `ab0801facf9c8f6e4d7ac112476e8236c95f1e23d0ddb5ac95a4e970c1f0b022`
- **M1 proof run:** `20261128_221052` (stopped after evidence; journals preserved)
- **Handoff reason:** M1 is proven; M2/M3 are the next implementation slice and are
  larger than the remaining context of this session.

Read `AGENTS.md`, `docs/ROUTER.md`, this handoff, and
`docs/specs/animations/animation-and-weapon-pose-editor.md` before editing.

---

## 1. Current state

### Done and runtime-proven

M1 animation mode shell in the map editor:

- `src/mapeditor/map-editor.h`
- `src/mapeditor/map-editor.cpp`
- `src/entities/aim-commands.cpp`
- `config/debuglogger.json` enables the `animation` category at `important`.

Generation 836 changed:

```text
src/entities/aim-commands.cpp
src/mapeditor/map-editor.cpp
src/mapeditor/map-editor.h
```

Pinned run `20261128_221052` (Bloodtest – Slaughterhouse 1 no NPC) proves:

- `editor.anim.open` — actor `NPC Dev`, avatar `monsternormal`,
  clip `mimita_sizing_6_crouched`
- `editor.anim.play` — loop=true, duration 60
- `editor.anim.stop`
- `editor.gizmo` — key 2 move, 3 scale, 4 rotate
- `anim.editor` — toggle, play, scrub 10, stop, move, scale, rotate
- `agent.gui.scan` — 37 widgets including clip rows 0–8, play/stop/close,
  step back/forward, and four gizmo buttons
- `agent.gui.button` — panel Play, Step forward, Stop clicks injected

Proof records:

```text
evidence-e5dc4b193c00
evidence-6fb1c9969cd5
evidence-bbb6f7e8db21
evidence-3af08a7e5416
evidence-f74f2036850b
evidence-f6558cc982e6
```

### Not done

- M2: no actual part gizmo editing, keyframes, undo, or override save/reload.
- M3: no foot IK, no normal-movement arm/head aim solve, no torso lean solve,
  no weapon clearance solve.
- Gizmo buttons all use the duplicate id `map-editor-anim-gizmo`; GUI
  automation can only click the first.
- Terminal `anim_play` / `anim_stop` / `anim_scrub` call `Player` directly and
  do not emit `editor.anim.play/stop/scrub`.
- `editor.anim.scrub` is emitted at `Verbose`; the animation category is
  `important`, so panel scrub events are filtered.
- Human visual acceptance of the M1 panel layout is still pending.

---

## 2. What M2 and M3 are — and are not

**M2 is editor functionality, not runtime smoothing.**
It adds actual part manipulation, keyframes, undo, and per-avatar/clip override
save/reload.

**M3 is the IK/aim/feet layer.**
It is where these targets live:

- arms and head aim where the camera/aim target points;
- torso leans and counter-rotates;
- legs are IK, the foot bottom reaches the ground, and the foot is never
  behind the actor;
- the 0.01 m torso tether is preserved;
- the weapon does not clip into the ground.

**M3 does not replace the local-player prediction regression.**
The “no jitter / no snapping on my own body” acceptance has two owners:

1. **Prediction/reconciliation**: `issue-f9d02184d3dd`.
   The local render transform must be predicted, not the raw server transform.
2. **Pose layer**: M3.
   Foot IK, aim, tether, and fixed-tick pose evaluation remove pose-layer
   jitter.

If M3 is proven while the prediction regression is still open, do not claim the
local body is 100% snap-free. Prove M3 with pose/jitter metrics and keep the
network claim separate.

M3 is also not visible=hit. That is `issue-bddc51d31e8b`.

---

## 3. Work items in order

### Item 0 — Small fixes from M1

1. **Unique gizmo button IDs.**
   In `renderAnimationPanel`, use `map-editor-anim-gizmo-1` through
   `map-editor-anim-gizmo-4`. Keep the labels `1 Select` … `4 Rotate`.
2. **Route terminal commands through MapEditor.**
   Add public wrappers on `MapEditor` for animation play/stop/scrub, and call
   them from `anim_play`, `anim_stop`, `anim_scrub` in
   `src/entities/aim-commands.cpp`. This makes both GUI clicks and terminal
   commands emit `editor.anim.play/stop/scrub`.
3. **Raise scrub event level.**
   Change `editor.anim.scrub` from `Verbose` to `Important`, or document that
   the animation category must be `verbose` for that event.

**Proof:** `editor.anim.play`, `editor.anim.stop`, and `editor.anim.scrub`
appear from both a `agent.gui_button` click and the terminal command.

### Item 1 — M2 editable clips

**Data**

```text
config/animations/overrides/<avatar>/<clip>.json
```

Suggested shape:

```json
{
  "version": 1,
  "avatar": "monsternormal",
  "clip": "mimita_sizing_6_walk",
  "base_clip_sha256": "...",
  "tick_rate": 60,
  "tracks": {
    "leftArm": {
      "rotation": [ { "tick": 0, "quat": [0,0,0,1] } ],
      "translation": [ { "tick": 0, "offset": [0,0,0] } ],
      "scale": [ { "tick": 0, "value": [1,1,1] } ]
    }
  }
}
```

Rules:

- base clip is read-only;
- merge base + override deterministically;
- record the base clip hash;
- atomic save and hot reload;
- one owner for the merge. Inspect `AvatarAnimationRegistry` and `Player` and
  choose either the registry merge or the per-tick pose overlay; do not create
  both.

**Editor state**

- selected actor, part, clip, tick;
- draft keyframe list and selected keyframe;
- dirty flag;
- undo/redo stack for keyframe edits;
- numeric fields plus 2/3/4 gizmo.

**Gizmo**

- 2 move, 3 scale, 4 rotate in part-local space;
- reuse the map editor gizmo where practical, or implement a part-local gizmo
  with the same hit-test and undo shape;
- one undo entry per gesture;
- `Esc` cancels.

**Timeline**

- add/delete/move keyframes;
- interpolation per key: step, linear, bezier;
- copy/paste/mirror/reset pose;
- playhead and loop region.

**Proof**

- Move `leftArm` at tick 10, save, reload, and restart; the override persists.
- Undo restores the previous keyframe.
- Base clip file is byte-identical after save.
- `editor.anim.save` and `editor.anim.reload` events appear.

### Item 2 — M3 procedural / IK

**Config**

```text
config/animations/procedural/<avatar>.json
```

Start with:

```json
{
  "version": 1,
  "footIk": {
    "enabled": true,
    "footRadius": 0.08,
    "forwardBiasM": 0.06,
    "maxBehindM": 0.0,
    "groundOffsetM": 0.0,
    "maxHipAngleDeg": 35.0,
    "responseSeconds": 0.08
  },
  "aim": {
    "enabled": true,
    "armWeight": 1.0,
    "headWeight": 0.8,
    "torsoYawWeight": 0.35,
    "torsoPitchWeight": 0.25,
    "headPitchLimitDeg": 55.0
  },
  "clearance": {
    "enabled": true,
    "minMuzzleClearanceM": 0.25
  }
}
```

**Layer order** (must match the spec):

```text
base clip -> clip mask -> aim -> weapon pose -> foot IK -> tether -> secondary
```

**Foot IK**

- target = bottom point/sphere of the foot;
- query ground under/ahead of the hip; use the existing world/collision query
  and cache per tick;
- one-bone hip rotation for the six-part body;
- forward bias so the foot is under/ahead of the actor;
- hard no-behind constraint: foot local forward >= hip forward - epsilon;
- tether translation <= 0.01 m; the step comes from rotation;
- foot aligns to ground normal within a limit;
- no per-frame IK; evaluate at fixed tick and interpolate for render.

**Aim**

- target = camera forward or a world point;
- project to the shoulder;
- one-bone arm points at the target;
- head pitch clamp;
- torso yaw/pitch fraction;
- head counter-rotates to stay up;
- blend with clip/weapon pose via `aimWeight` and `weaponWeight`.

**Tether**

- torso is the anchor;
- head/arms/legs <= 0.01 m translation;
- tether runs after IK/aim;
- emit per-part max distance and over-budget count.

**Weapon clearance**

- compute muzzle and aim ray from the final pose;
- if the ray hits ground/geometry within `minMuzzleClearanceM`, raise the arm or
  clamp pitch;
- if still blocked, block fire and emit a warning;
- preview the clearance capsule in the editor.

**Editor**

Add a Procedural/IK mode to the map editor:

- foot target/ground debug, forward bias, max behind;
- aim weight/head/torso;
- tether budget and line;
- muzzle clearance;
- save/reload procedural JSON;
- live sliders and debug draw.

**Proof**

- Foot bottom on flat and sloped ground; no foot behind the hip.
- Arms/head follow camera yaw/pitch in normal movement, not only ADS.
- Torso leans; head stays up.
- Tether verdict <= 0.01 m.
- Weapon does not clip ground; a blocked muzzle blocks fire.
- `anim.proc.*`, `anim.ik.*`, and `anim.pose.*` events in a pinned run.

---

## 4. File ownership and coordination

Likely files:

```text
src/mapeditor/map-editor.h
src/mapeditor/map-editor.cpp
src/entities/aim-commands.cpp
src/entities/player-animation.cpp
src/entities/aimbody-config.h/.cpp
src/entities/player-avatar-animations.h/.cpp
config/animations/**
config/aimbody.json
config/debuglogger.json
```

Other active work at handoff includes `body-rig-ads-cont` (body sockets, rig,
ADS, damage modes) and several vehicle/TDM agents. Run:

```text
python devscripts/agent-coord.py sync --agent <name>
python devscripts/agent-coord.py board
```

before editing. Use `edit begin`/`edit commit` for every shared file. If
`body-rig-ads-cont` holds `player-animation.cpp` or `aimbody-config`, coordinate;
do not overwrite its ADS/body work.

M3 touches the pose pipeline that body-rig work also touches. Prefer adding a
new `procedural` layer owner and calling it from the existing pipeline rather
than rewriting the pipeline.

---

## 5. Build and run

The root dev-loop is the only builder. Do not invoke a compiler or a second
loop.

1. Queue a build note **before** the first compiler-input save:

```text
python devscripts/build-note.py --agent <name> --changes "..." --why "..." \
  --expected-seconds 180 --header-fanout <n> \
  --files <path> [--files <path> ...]
```

2. File an approved request:

```text
python devscripts/agent-coord.py build request --auto --agent <name> \
  --kind integration --why "..." --expected-seconds 180 \
  --paths <path> [<path> ...] --issue <issue>
```

3. Build through the root dev-loop:

```text
python devscripts/dev-loop.py --request agent-build --build-request <id>
```

Build policy at handoff:

- host CPU/RAM pressure is **advisory**;
- jobs are aggressive-memory-aware with minimum 1;
- the CLI prints `BUILD JOBS: N jobs cpu=... ram_mb=... policy=...`;
- the dashboard shows jobs and a pressure tip;
- low RAM can force 1 job and make a build slow; do not treat that as a failure.

4. Start a pinned run:

```text
python devscripts/dev-loop.py --start-test-run \
  --test-launch-mode 61 --test-game-generation <generation>
```

5. Drive commands:

```text
python devscripts/dev-loop.py --command "mapeditor 1" --run-id <run> \
  --client client-01 --expected-run-id <run>
python devscripts/dev-loop.py --command "anim_editor 1" --run-id <run> ...
```

6. GUI automation:

```text
agent.gui_scan
agent.gui_button map-editor-anim-play click
agent.gui_button map-editor-anim-step-forward click
agent.gui_button map-editor-anim-stop click
```

7. Inspect the exact client journal and record proof:

```text
python devscripts/agent-coord.py proof record --agent <name> \
  --kind integration --generation <gen> --run-id <run> \
  --client-journal <path> --event <event> --issue <issue>
```

8. Stop only your own test run:

```text
python devscripts/dev-loop.py --stop-test-run <run>
```

---

## 6. Known limits

- Six-part body; one-bone IK. No elbows or knees yet. Segmented limbs and
  skinned mesh/UV work are M5 spec-only.
- M3 does not fix server correction snapping. That is `issue-f9d02184d3dd`.
- M3 does not prove visible=hit. That is `issue-bddc51d31e8b`.
- Human visual acceptance of the M1 panel and M3 pose is still required.
- `editor.anim.scrub` is Verbose until Item 0 raises it.
- The M1 panel was proven on avatar `monsternormal`; test another avatar before
  claiming all-avatar support.
- Current generation 836 is the M1 baseline. If the source advances, verify the
  generation’s `changed_sources` includes your files before testing.

---

## 7. Acceptance for this handoff

- Unique `map-editor-anim-gizmo-1..4` IDs.
- Terminal and GUI paths both emit `editor.anim.play/stop/scrub`.
- M2: a keyframe edit saves as an override, reloads, and survives restart;
  undo works; base clip unchanged.
- M3: feet on ground, no foot behind the actor, arms/head aim at the camera,
  torso leans, tether <= 0.01 m, weapon clearance blocks ground clipping.
- Pose jitter is measured separately from local prediction snapping.
- All proof is in pinned journals with generation/DLL SHA/run IDs.
