# issue-4c0b6de07df4: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-16T18:35:50.380Z — vehicle-ai-closeout

BUILD FRICTION EVIDENCE (2026-12-16 ~17:58-18:04Z): shared build attempts 888, 889(d2e2c9), 890, 891 and 180400/2752c4 failed before compilation. 889 failed disk_low (912 MB free, need 2048 MB after auto-prune). 888 and subsequent attempts failed replay-world compile with missing glm/glm.hpp and then source_snapshot 'missing from source snapshot' headers (external/libjuice, external/luau). Root cause: older base snapshot game-dll-20261216T051024192551Z-b785a9 and several sibling snapshots were pruned while newer junction-overlay snapshots (e.g. dd7849/94658f/062d19) still had NTFS junctions into their source trees. Repair: recreated the missing junction-target directories/files from .dev/build-source using hardlinks (no source edits, no deletions) and filled missing 062d19 manifest files; builds 892/893 then published. Suggested fix: prune protection must cover every junction target from all existing overlay markers (including older markers and chained targets), and _create_junction_overlay_snapshot should verify base snapshot external/include/src completeness before reuse or fall back to _create_source_snapshot. Disk free after housekeeping was ~9.5 GB. Evidence timing files .dev/build-timings/game-dll-20261216T175130278162Z-94658f.json, game-dll-20261216T180050252182Z-d2e2c9.json, game-dll-20261216T180312035194Z-062d19.json, game-dll-20261216T180400366912Z-2752c4.json.
