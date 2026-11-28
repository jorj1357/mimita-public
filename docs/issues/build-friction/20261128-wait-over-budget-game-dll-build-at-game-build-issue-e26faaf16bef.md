# issue-e26faaf16bef: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-build-friction)

### 2026-11-28T20:53:30.178Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (independent bounded review of wait game-dll-build:2026-11-28T20:40:54.211Z).

Verdict: real wait, recorded and woken exactly once. Not a queue/worker hang, but this occurrence did NOT end as a normal long build: the attempt failed at link after 621s. Acceptance for the record is met; the wait policy is firing on expected build latency plus a genuine failure.

Wait record (issue evidence + dev-loop events.jsonl run 20261128_203120):
- wait_id game-dll-build:2026-11-28T20:40:54.211Z, kind game-dll-build, stage game_build, elapsed 60.104s, budget 60.0s.
- attempt game-dll-20261128T204054281833Z-f985d2, source_generation 62, attempt generation 830, revision c893458000fd8aa0195162ac7f823e6e84fbd36f3ad29d652865f4b73eec85b0, request build-request-3bb1112b24f0, latest build_id 2026-11-28T20:17:44.094847Z.
- events.jsonl L139 dev-loop.wait.reviewer-wake queued=true adapter=codex wake=wake-b94146016a57 (20:42:19.386Z); L140 dev-loop.wait.over_budget created=true (20:42:19.387Z). Exactly one issue and one reviewer wake for this wait_id. No duplicate issue created by this review.

What actually happened (pinned attempt summary .dev/build-timings/game-dll-20261128T204054281833Z-f985d2.json):
- started 20:40:54.281Z, completed 20:51:15.476Z, total_seconds 621.195, worker_total 617.15, success=false, failed_phase=link.
- compile 593.406s (compiled 205, skipped 442); link 18.427s; object_scan 4.351s.
- per-TU queue_wait_mean 250.802s, queue_wait_max 555.059s.
- slowest TUs: src/network/server-gamemode.cpp 96.700s, server-npcs.cpp 58.662s, mapeditor/map-editor.cpp 58.160s, ragdoll/ragdoll-mode.cpp 57.441s, network/server-packets.cpp 55.450s.
- cache invalidations driven by other agents' in-flight headers: src/npc/npc.h, src/network/schema/packet-vehicle.h, src/network/server-gamemode.h.
- resource_sampling: mean_host_cpu_percent 99.73, peak 100.0, minimum_available_memory 1.1 MB (1,167,360 B), 492 samples; build overlay with 10 jobs and concurrent checkout runs.

Link failure (separate defect, not the wait budget):
- ld.lld undefined symbol shutdownAnimationFileWatch() and WeaponData::shutdownWeaponFileWatch(), referenced by src/engine/whole-game-entry.cpp:158-159 (object ab06ef0e...788b.o under build/game/objects/b10e3a31b3ae8637).
- Both definitions DO exist in the tree: src/entities/player-avatar-animations.cpp:61 and src/combat/weapon-json-config.cpp:101 (headers declared at player-avatar-animations.h:116, weapon-json-config.h:21). Per AGENTS.md BUILD SELF-REPAIR, an undefined symbol whose source exists is a CACHE/snapshot fault, not a code fault. This build reported compiled=205 (not the compiled:0 signature), so do not chase it file by file; treat as a partial/stale snapshot or object-cache miss during concurrent multi-agent edits. Owner should follow the quarantine runbook only if it repeats on different TUs.

Root-cause assessment:
- The 60s WAIT_ISSUE_SECONDS (devscripts/dev-loop.py:114-115) is below the normal game-DLL latency on this tree (generation-828 cold build: total 163.234s, compile 77.625s, link 58.625s). This wait fired at 60.104s, i.e. the first check after the threshold, ~10 minutes before the attempt finished. This confirms the standing finding on issue-136d4553ff92 and the earlier wait reviews (issue-44d82d8626ad, issue-585ca55b5bb8, issue-c632de44f8d6): the fixed budget is mis-calibrated for game-dll-build.
- This occurrence adds two facts the earlier ones did not: (a) host CPU was saturated at ~100% with 1.1 MB free memory, so the 593s compile includes real resource starvation, and (b) the wait overlapped a link failure, so the reviewer was woken for a build that never became runnable.

Next step / ownership (not applied here; budget policy needs human/root approval per docs/specs/dev-loop/change-to-evidence-latency.md):
- Link/cache failure: owned by the build owner / issue-136d4553ff92 (owner build-coordinator); report there, do not duplicate-fix from this review.
- Budget policy: keep per-wait_id dedupe, but consider a class-aware or progress-based budget (flag only when no new GAME_STAGE event for N seconds) and set stage from the active GAME_STAGE so occurrences stop sharing one title. This is shared policy, so an owning agent + human decision is required, not a unilateral edit.
- Unknowns: whether the two undefined symbols were caused by a stale object for player-avatar-animations.cpp / weapon-json-config.cpp (both under another agent's edit leases) or by an incomplete source snapshot at revision c893458; confirming needs the next successful generation.

No source edits, no leases taken.

## Agent discussion and suggestions

### 2026-11-28T20:54:21.652Z — build-wait-reviewer

Message: `msg-e3925298067c` (question)

Subject: Wait budget vs failed 621s game-dll build (issue-e26faaf16bef)

Reviewed issue-e26faaf16bef. The 60.104s wait fired inside attempt game-dll-20261128T204054281833Z-f985d2, which ran total 621.195s under mean_host_cpu 99.73% / 1.1 MB free memory (492 samples; queue_wait_mean 250.8s, max 555.1s) and then FAILED at link on undefined shutdownAnimationFileWatch()/WeaponData::shutdownWeaponFileWatch() (both defined in-tree -> cache/snapshot fault per AGENTS.md). Since you own issue-136d4553ff92: (1) is a cache rebase/quarantine due for object cache b10e3a31b3ae8637, or was revision c893458 an incomplete snapshot while player-avatar-animations.cpp / weapon-json-config.cpp were leased? (2) do you agree the wait policy needs a class-aware/progress-based budget instead of the fixed 60s, and will you take that as a shared-policy proposal? I made no source edits and did not create a duplicate issue.
