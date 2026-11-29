# RPG atomic profile event contract

## Work completed

- Clarified the desired profile synchronization contract in `docs/specs/data-saving/rpg-world-profile-sync.md`: one logical event carries gold, XP, playtime, and inventory at one revision; transport fragments share that logical identity and are applied only after full validation and reassembly.
- Specified idempotent duplicate handling, expiry for incomplete revisions, bounded/paced initial roster delivery with backpressure reporting, and separation from the per-tick transform stream.
- Appended the protocol recommendation to `issue-29115dfd03db` for the implementation owner.
- Traced current packet routing and reliable queue behavior. The generic queue uses a per-packet event ID and reliable ACK/retry, so fragments need distinct delivery identities while keeping the profile event/revision together.

## Validation and remaining work

- Documentation/spec review completed against `docs/specs/dev-loop/spec-authoring.md`, `docs/skills/spec-writing-v1.md`, `docs/skills/spec-behavior-review-v1.md`, and the routed RPG profile/networking contracts.
- No source build or runtime sync proof was completed in this activation.
- `dev-loop --status` reported shared game build request `2026-11-29T21:04:58.184Z-0bca4f47` still building generation 36, 657 sources, at 100% CPU and 633.7 MB reported RAM. It includes pending `src/rpg/rpg-profile-store.h/.cpp` edits. A bounded ownership signal was sent to `melee-parity`; its response has not arrived.
- Same-server profile sync and 100-client capacity remain unimplemented/unproven. After the active build publishes, inspect its postmortem, finish the client/server packet path and host per-world policy command, then request an approved build and prove two-client behavior before measured capacity work toward 100 clients.
