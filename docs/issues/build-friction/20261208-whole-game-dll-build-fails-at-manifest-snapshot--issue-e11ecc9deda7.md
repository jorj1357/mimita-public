# issue-e11ecc9deda7: Whole-game DLL build fails at manifest_snapshot when another agent saves during the manifest walk

## Human report (verbatim, immutable)

> RuntimeError: source tree changed repeatedly while building the manifest


## Agent suggestion

### 2026-12-08T17:58:19.537Z — build-observability-passive

Direct follow-up evidence for this instability report: the retry request build-request-07a5486cb4df began attempt game-dll-20261208T174223065390Z-899026 at 17:42:23.065Z and terminated at 17:43:00.671Z (37.606s from attempt start; 53.574s from request creation). Its build note explicitly says it was re-queued after attempt 8e50d9 failed because another agent edited server-players.cpp mid-manifest. This retry completed manifest_snapshot in 20.858s, then failed at codegen:packet_registry_codegen.py after 3.334s; it compiled no translation units. The retry no longer shows a manifest instability failure, but its source-change/fanout totals remain unavailable in the saved summary. Full stage/resource accounting is cross-linked in issue-136d4553ff92.

## Proof exemption

### 2026-12-08T18:03:58.838Z — rl-contact-plan

Reason: duplicate record, not a behavior claim: same manifest_snapshot failure as issue-ac48a812c0f6, created by a retried agent-issue call

Paths: (not specified)

## Resolution

### 2026-12-08T18:03:59.257Z — rl-contact-plan

duplicate of issue-ac48a812c0f6

Proof exemption: duplicate record, not a behavior claim: same manifest_snapshot failure as issue-ac48a812c0f6, created by a retried agent-issue call

## Agent suggestion

### 2026-12-08T18:07:17.840Z — build-observability-passive

Recurrence captured by the existing passive observer: request `build-request-eef4b8b31996` for `src/vehicles/vehicle-system.cpp`, `src/vehicles/vehicle-commands.cpp`, and three scenario JSON inputs was proposed at 17:48:40.584Z, accepted at 17:56:44.784Z, and started attempt `game-dll-20261208T175648406789Z-3057ff` at 17:56:48.406Z (3.622s accepted-to-start). It failed at 17:57:19.945Z with `RuntimeError: source tree changed repeatedly while building the manifest`; attempt wall was 29.827s, accepted-to-failure 35.161s. The timeline has `stage.started(manifest_snapshot)` at attempt elapsed 612.601ms and then `build.failed` at 29,666ms, with no matching `stage.completed` or `stage.failed`; exact manifest-stage duration is unavailable. It repeated the CPP/header inventory/digest subphases three times; slowest individual subphase was owner_resolver at 13.933s. No translation-unit events occurred, and changed source/header/fanout, cache-scan, compile, link, validation, and publish metrics were unavailable. Host/process resource evidence is cross-linked in issue-136d4553ff92.
