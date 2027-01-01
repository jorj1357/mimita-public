# Client raycast probe — collision=false exclusion on the client local weapon trace
Run `20270101_053933`, generation **1790**, project fixture
`actor_client_raycast_probe_v1` in isolated sandbox world-project root
`.dev/client-raycast-worldprojects`. Issue `issue-e449b56a4e8b`. Evidence:
`docs/evidence/playable-character/20270101_053933-client-raycast-probe.json`
and journals `logs/2027-01-01/20270101_053933/{client-01,client-02}/events.jsonl`.

## Fixture and method

- `actor_client_raycast_probe_v1` is a copy of the 8-part authored primitive
  character project (`antenna,ghost_hat,head,leftArm,leftLeg,rightArm,rightLeg,torso`;
  `ghost_hat` `collision=false`, `antenna` `collision=true`). Fixture-only
  changes for this client check:
  - `ghost_hat` node `local_position` z moved from 2.05 to **8.0** so it lies
    outside the revolver's configured `beam_thickness=2.0` m sweep distance
    from the collision=true head/antenna/torso parts; its `collision=false`
    and box size 0.8×0.8×0.25 are unchanged.
  - the server probe script claims only the host player (`host=true`, id 1)
    and poses `rightArm={0,-90,0}` so the revolver muzzle clears the floor;
    target client-02 stays unclaimed at rest pose.
  - `reset_target` uses the `teleport -20,0,2.31` fixture on client-02 before
    each shot so the target is stationary at server root `(-20,0,2.31)`,
    yaw -90.
- Because the client revolver is in `crosshair` aim mode (`aim_origin=muzzle`),
  the bullet leaves the third-person muzzle, not the camera. One calibration
  shot at a high sky point measured the muzzle local offset
  `m_local=[2.6183,-0.72,0.94]` in the root-yaw frame (calibration shot claimed
  target 0). For each probe shot the camera was aimed at a sky point `Q`
  solved from the predicted muzzle `M` and probe point `P` so that the bullet
  ray `M->Q` passes through `P` (camera ray 100 m). Both shots were then fired
  with the normal client `agent.shoot` path.

## Results

- **collision=false `ghost_hat`** (probe point `P=(-20,0,10.31)`, center of
  the high ghost_hat box):
  - `weapon.attack.local_request` and `weapon.attack.command` emitted;
    `claimed_target_id=0`, `claimed_hit_count=0`, `hit_remote=false`,
    `direction_source=shot_result`; no `anim.pose.weapon_blocked`.
  - geometry: ray-distance to `P` **0.00075 m**; ray box entry **32.188 m**
    (ray passes through the ghost_hat box). Nearest collision=true parts are
    more than 4 m below the ray, outside the 2 m sweep radius.
- **collision=true `antenna`** (probe point `P=(-20,0,4.06)`, center of the
  0.25×0.25×0.5 antenna box):
  - `claimed_target_id=2`, `claimed_hit_count=1`, `hit_remote=true`,
    primary damage 15; `primary_body_part=2` is the client claim's non-head/leg
    bucket (local trace hit part was `antenna`); no `anim.pose.weapon_blocked`.
  - geometry: ray-distance to `P` **0.0141 m**; ray box entry **31.889 m**
    (ray passes through the antenna box).
- Host player id 1 claimed with `rig_hash=0702ec12f7f62921` (layout hash
  reflects moved ghost_hat), nodes
  `antenna,ghost_hat,head,leftArm,leftLeg,rightArm,rightLeg,torso`.
- Control/negative evidence: run `20270101_052613` (first client-shot probe
  attempt) exposed that `agent.aim` sets CamForward mode, whose
  `AimSolution.direction` is not initialized in
  `src/combat/weapon-fire-raycast.cpp`, causing vertical fired direction; that
  defect is tracked separately as `issue-eb474eb43715` and was not patched in
  this script-only session. Run `20270101_053316` (revolver crosshair with
  target at default z) showed the revolver's 2 m beam hit the target's posed
  arm even when the ray missed the 0.8 m ghost_hat box, motivating the isolated
  high ghost_hat fixture and geometry check above.

## Limits

- This proves the client local weapon trace (`collideBeam`/claim) excludes a
  `collision=false` primitive part and hits a `collision=true` part while the
  fired ray geometrically crosses each box. Server damage/hit acceptance and
  server `combat.raycast` parity are separate (`20270101_033637`).
- The fixture moves `ghost_hat` to z=8.0 for isolation from revolver beam
  thickness; the default rest-pose layout and server raycast proof use the
  original z=2.05 placement.
- Human visual acceptance remains unclaimed.
