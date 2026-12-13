// 2026-12-13 14:30 EST
/* purpose
* record read-only source comparison of MiMITA native physics with pinned RocketSim and vendored Bullet
* preserve accumulated findings and the CatSim checkout/revision blocker for continuation
*/

# Native physics parity research: initial source audit

## Task

- Owner: physics-parity-research
- Status: Incremental source research saved; implementation plan is a recommendation only.
- Date: 2026-12-13
- MiMITA base revision: `3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8`
- RocketSim revision: `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`
- Bullet reference: vendored `libsrc/bullet3-3.24` in the pinned RocketSim checkout.
- CatSim reference: `v0.1.3` public release identity; exact commit unavailable, local checkout absent, outbound API fetch failed.

## Evidence

- Read the three requested vehicle parity documents and routed vehicle/research guidance.
- Confirmed MiMITA's custom world solver has a cached warm-start path and 8 iterations (`src/physics/physical-entity.cpp:210-280,380-550`).
- Confirmed the wheel implementation computes wheel data in two passes (`src/vehicles/vehicle-system.cpp:2989-3024,3533-3590`) and inspected exact RocketSim interleaving (`src/Sim/Car/Car.cpp:102-143`; `src/Sim/btVehicleRL/btVehicleRL.cpp:215-233`).
- Corrected an early hypothesis: `clipInv=10` matches RocketSim's low-dot fallback at `src/Sim/btVehicleRL/btVehicleRL.cpp:164-179`; the relevant differences are damping/impulse handling and operation order, not that constant by itself.
- `evidence-watch list --json` returned no current MiMITA processes. Existing runtime reports are labeled historical only.
- CatSim public README reports version 0.1.3 and measured replay claims; no CatSim source algorithm comparison was possible.

## Decision record

Problem: the requested systematic comparison spans three references, while the local repository already contains extensive unrelated dirty changes and CatSim's path is missing.

Options considered:
1. Edit physics code or build a candidate while researching — rejected because the user explicitly assigned read-only research.
2. Wait for all references before preserving notes — rejected because accumulated findings should be reviewable and CatSim access is blocked.
3. Save only current source-verified findings, distinguish inference/runtime evidence, and list remaining work/blockers — chosen.

Why chosen: it preserves source-grounded information now, avoids disturbing unrelated work, and gives a continuation agent a prioritized path without presenting unavailable CatSim internals as facts.

Falsifiable check: a continuation with CatSim's exact source revision available can fill the remaining source-line matrix; every source difference in this audit can be checked against the recorded revisions and cited ranges. No parity or runtime fix is claimed here.

## Artifacts

- `docs/research/physics-parity/README.md` — revisions, 11-topic comparison, numerical examples, confidence labels, prioritized plan, assertion list, and open questions.

## Non-actions

No gameplay source/config edits, builds, integration, or runtime process control were performed.
