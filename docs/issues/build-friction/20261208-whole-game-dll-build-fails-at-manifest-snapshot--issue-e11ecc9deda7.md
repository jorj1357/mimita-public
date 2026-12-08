# issue-e11ecc9deda7: Whole-game DLL build fails at manifest_snapshot when another agent saves during the manifest walk

## Human report (verbatim, immutable)

> RuntimeError: source tree changed repeatedly while building the manifest


## Agent suggestion

### 2026-12-08T17:58:19.537Z — build-observability-passive

Direct follow-up evidence for this instability report: the retry request build-request-07a5486cb4df began attempt game-dll-20261208T174223065390Z-899026 at 17:42:23.065Z and terminated at 17:43:00.671Z (37.606s from attempt start; 53.574s from request creation). Its build note explicitly says it was re-queued after attempt 8e50d9 failed because another agent edited server-players.cpp mid-manifest. This retry completed manifest_snapshot in 20.858s, then failed at codegen:packet_registry_codegen.py after 3.334s; it compiled no translation units. The retry no longer shows a manifest instability failure, but its source-change/fanout totals remain unavailable in the saved summary. Full stage/resource accounting is cross-linked in issue-136d4553ff92.
