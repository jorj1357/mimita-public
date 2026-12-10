# Payload cart collision: sweep fix prepared, runtime proof blocked

Date: 2026-12-09
Issue: `issue-87d8c9c7ffb1`
Related control issue: `issue-80dfb9ab9c5c`
Related workflow issue: `issue-91e3384b219b`
Rule: `R-ENTITY-POSE-03/04`

## Decision record

Problem and evidence: the Payload server called `payloadResolveActorAgainstCart` after movement but tested only the actor's final position for overlap/support. An actor crossing the cart between 60 Hz positions could finish outside it and pass through. The existing evidence only showed a client sweep event; it did not establish server-side blocking. The original issue had sat open since 2026-11-21, its owner heartbeat expired on 2026-12-08, and fourteen review entries repeated the proof gap without triggering implementation.

Options considered: (1) keep endpoint overlap and add another client sweep, rejected because neither resolves authoritative tunneling; (2) sweep previous-to-current actor position against cart geometry on the server, chosen because it catches crossing and leaves the server as the collision owner; (3) report success from source inspection or build, rejected because neither proves runtime behavior.

Chosen change: extend cart resolution to take prior actor position, sweep through the cart's previous/current local transforms, resolve at first contact, preserve tangential movement, and remove only inward velocity. Player and NPC server paths pass their prior position. Add bounded `payload.cart.blocked` evidence. The canonical behavior and event contract were added to the Payload and replicated-pose specs.

Falsifiable check: on a pinned Payload runtime, drive an actor from one side of the cart through its full width in one tick. The server journal must show `payload.cart.blocked` with the actor/cart IDs, `contact_kind=sweep`, and authoritative pose; the resolved position must remain outside the cart with no inward velocity. A static-world control run must still move normally. Until this passes, the behavior remains unproven.

## Files

- `src/gamemode/payload-runtime.cpp`
- `src/gamemode/payload-runtime.h`
- `src/network/server-gamemode.cpp`
- `docs/specs/networking/replicated-entity-pose.md`
- `docs/specs/gamemodes/payload.md`
- Existing issue thread: `docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md`

## Validation and current status

`git diff --check` passed. The dependency graph reported 36 affected sources for `payload-runtime.h`. Repository-wide `spec-lint.py` reports four errors in unrelated existing specs; no new error was reported for the edited rule. A build request (`build-request-c20d74e6d4e1`) was auto-approved, but the root dev-loop failed authenticated daemon recovery before creating a build attempt (generation remains 0). No executable was built or run, so there is no runtime proof or human acceptance. The source change is prepared but not verified; keep the issue and proof task open.

The prior work did not become a fix because reviews did not trigger ownership/escalation, the owner expired, and the evidence row counted an event's presence as proof without checking actor/cart blocking. A separate automatic intake gap is recorded in `issue-91e3384b219b`: later mentions should append idempotently to the canonical issue, with ambiguous matches surfaced for routing rather than silently lost. This turn manually appended both user quotes to the existing cart issue and linked context `ctx-375bf6388325`.
