# RL ball authority handoff - 2026-12-04

**Owner:** RL ball authority / networking agent.
**Not owner:** `rl-input-physics` (vehicle contact and handling only).
**Issue:** `issue-e5a086b0a441`.

## User report

> "The ball also has an issue where it's like I hit it, but it doesn't, the
> server doesn't count it. So we need like networking for that."

## Current state

- The server owns the arena ball and writes `arena.ball.contact` from the
  shared physical-entity pair solver (`src/physics/physical-entity.cpp`).
- The client predicts the local ball in
  `src/network/multiplayer-physical-entities.cpp` so a hit responds on the
  client's tick, then reconciles toward the server copy.
- Vehicle input carries a client pose; the server adopts it for contact
  authority (`adoptClientVehiclePose` in `src/network/vehicle-networking.cpp`).
- The user still sees a hit that the server does not count. This means the
  client prediction and server contact are not agreeing on position, tick, or
  ball impulse.

## Required behavior

- A visible car-ball hit produces exactly one authoritative server contact.
- The client may predict the hit, but the server's contact must be the recorded
  outcome and must not be lost because the server car is a tick or a few
  centimetres behind.
- No duplicate impulse, no client-only score, no ball teleport back without a
  named reset reason.
- If the server rejects or cannot see a client hit, log it as a bounded bad
  event with the client tick, server tick, car id, ball id, and position delta.

## Files to inspect

- `src/network/multiplayer-physical-entities.cpp`
- `src/network/vehicle-networking.cpp`
- `src/physics/physical-entity.cpp`
- `src/vehicles/vehicle-system.cpp` (`ballHit` profile, car-ball impulse)
- `config/vehicle-profiles/rl_soccar.json` / `rl_soccar_freeplay.json`

## Suggested implementation order

1. Add a server-side `arena.ball.contact` evidence row that names the server
   car, server tick, contact point, ball velocity before/after, and car
   velocity before/after.
2. Add a bounded `arena.ball.hit_rejected` event when the client predicts a
   hit but the server does not produce contact within 2 ticks; include
   `car_position_delta`, `ball_position_delta`, `client_tick`, `server_tick`.
3. Compare the client predicted ball and server ball at the contact tick. If
   the server car pose is behind, extend the server reconciliation grace or
   adopt the client pose for contact only (not as permanent authority).
4. Prove with a visible two-process run: client hits the ball, server journal
   has one `arena.ball.contact`, client has the same outcome, no extra impulse.

## Acceptance

- Visible run, client and server journals pinned to the same generation/run.
- One server contact per hit.
- Client-visible ball direction matches server direction.
- No `arena.ball.hit_rejected` for a normal hit.
- No double impulse.
- Human sees and accepts the hit.

## Limits

- Do not change vehicle handling or wheel contact in this handoff.
- Do not make the client authoritative for the ball.
- Do not hide the problem by increasing the ball radius or impulse.
