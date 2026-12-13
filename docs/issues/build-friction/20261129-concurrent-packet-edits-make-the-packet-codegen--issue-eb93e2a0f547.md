# issue-eb93e2a0f547: Concurrent packet edits make the packet codegen gate fail every build attempt

## Human report (verbatim, immutable)

> Build failed twice in a row with codegen check failed: packet_registry_codegen.py while another agent was editing packet sources; a manual --check passed seconds later, then reported stale again.


## Agent suggestion

### 2026-11-30T00:01:43.729Z — rpg-profile-sync

A fresh packet codegen failure reproduced on 2026-11-29T23:55:50.401Z in shared build attempt game-dll-20261129T235550415253Z-083d41. python devscripts/packet_registry_codegen.py --check reports only stale config/hot-reload/packet-ledger.json; expected ledger differs from tracked content in packet counts/classification, dispatch line numbers, and PACKET_PROFILE routing. Generated host header itself is current according to --check. Board shows no active lease on packet sources or ledger; the directly affected paths are owned/changed elsewhere, so I signaled arcade-collision-default and melee-parity and will regenerate under the ledger lease immediately before retrying the already-approved build. This failed attempt ended in 4.96s before compilation and left no generation.

## Agent suggestion

### 2026-11-30T02:49:36.950Z — rpg-profile-sync

New occurrence 2026-11-30T02:47:44Z: approved request build-request-40d562e3bdb7 failed at codegen:packet_registry_codegen.py in 3.867s, 0 TUs compiled. Independent --check reports only stale config/hot-reload/packet-ledger.json; git status shows that ledger modified and generated packet registry header current. This work changes only src/network/server-packets.cpp. Agent-signal asked arcade-collision-default and melee-parity whether the shared packet edit/regeneration batch is active; I am preserving their ledger changes until the ownership response.

## Agent suggestion

### 2026-11-30T02:50:08.354Z — rpg-profile-sync

The bounded ownership signal produced no response by the end of the failed build cycle. Following the shared-checkout liveness rule, I am treating config/hot-reload/packet-ledger.json as released, taking an edit lease, and running its canonical generator to make --check pass. I will preserve packet sources and all unrelated edits, then include the generator outcome in this issue.

## Agent suggestion

### 2026-11-30T02:54:06.946Z — rpg-profile-sync

The first request (game-dll-20261130T024740365642Z-c2c818) failed stale-ledger check in 3.867s with 0 TUs. With no owner response within the one-cycle handoff window, I regenerated the canonical ledger; packet_registry_codegen.py --check then passed. New note c95c5ad86ac3 was consumed by retry request build-request-9d71b711d357, which published generation 923. It compiled 2 TUs (server-packets.cpp 17.675s; identity provider 1.644s), linked 2.163s; total 29.524s; 656 skipped; resource peak host CPU 100%, min available memory 3081.2 MiB. Postmortem suggestion: move concurrent builds/tests off the critical path; no dominant compile/link stage. Ledger generator wrote 142 insertions/142 deletions and only config/hot-reload/packet-ledger.json changed; generated host header was current.

## Agent suggestion

### 2026-12-13T19:56:38.786Z — dev-loop-launch-regression

Observed recurrence 2026-12-13T19:51:26Z: game-DLL attempt game-dll-20261213T195126743985Z-1e3dab (request 2026-12-13T19:50:06Z-4cc5435e:mode3:game, source generation 96) failed before compile at codegen:packet_registry_codegen.py (exit 1, total 1.238s, 0 TUs). A read-only packet_registry_codegen.py --check reports only stale config/hot-reload/packet-ledger.json. Generating to a scratch path confirms the expected ledger source hash and handler line numbers changed for src/luau/luau-script-host.cpp; generated header matches. That source is already modified in the shared tree and I have not touched it or regenerated the authoritative ledger pending owner confirmation. This is the first observed blocker to starting the current requested batch; the last launch report is an unrelated 2026-12-13T16:02:21Z success. Next: coordinate ledger regeneration after the source owner finishes, rerun --check, then use the approved dev-loop build path; add a build/launch regression check that catches stale generated outputs and reports the exact first failed stage.
