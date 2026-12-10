# Isolate arm follow response for weapon ADS

## Task

- Task ID: issue-1510df0047db
- Session ID: session-970ca7e6eae6
- Owner: arm-jitter-ads-json
- Focus: animation / ADS / user-visible jitter
- Status: source change implemented; build blocked at a known unrelated packet-ledger precompile gate; Bloodtest runtime proof pending
- Date: 2026-12-09
- Rule: `R-ARM-AIM-01`
- Build request: `build-request-731411a8bd2a`
- Previous reproduction attempt: `20261209_013203` ended before gameplay at `network.client.connect.timed-out`; it did not observe arms.

## Requested behavior

The user clarified that arm jitter occurs while aiming in with a weapon, not during normal movement. A separate JSON value must tune only weapon ADS arms. Preserve the normal response.

# Decision record

### Change: give weapon ADS arms an independent follow-response setting

- Problem and observed evidence: Existing code used `armAimFollowResponseSeconds` for normal aim and ADS alike. The previous live trial never reached gameplay, so its result is unknown. The user's correction is recorded in `issue-1510df0047db`.
- Options considered:
  1. Keep one shared value: rejected because changing normal arm motion affects movement the user says is already stable.
  2. Select a weapon ADS value while `adsWanted` is true: rejected because switching at the input edge drops the ADS response while the visible pose is still blending out.
  3. Select an ADS-only value for arms while `adsWanted || adsPose.blend > 0.001`: chosen; the head and all non-ADS arms keep the normal value.
- Why this option: It follows the existing ADS state owner, scopes tuning to the reported condition, and makes the active choice visible in `anim.pose.aim`.
- Falsifiable check: `anim.settings.loaded` reports normal `0.08` and ADS `0.16`; `anim.pose.aim` reports per-arm response `0.16` while ADS is requested/blending and `0.08` after blend-out. Changing only the ADS JSON key leaves normal arms at `0.08`. A visible Bloodtest hold-RMB aim-down run must show reduced jitter without unacceptable lag.
- Rollback: Set `adsArmAimFollowResponseSeconds` to the normal value, or remove its selector and parser changes; preserve the user's prior unrelated edits.

## Specification alignment

- Spec: `docs/specs/animations/animations.md`, rule `R-ARM-AIM-01` and Decision log dated 2026-12-09.
- Settings: `config/animations/settings.json`.
- Required events: `anim.settings.loaded`, `weapon.ads.pose`, `anim.pose.aim`.
- The prior broad 0.16 trial remains as history and is explicitly superseded by the ADS-only decision.

## Exact implementation changes

- `config/animations/settings.json`: keep `armAimFollowResponseSeconds: 0.08`; add `adsArmAimFollowResponseSeconds: 0.16`.
- `src/entities/player-avatar-animations.h/.cpp`: add, load (fallback to normal for older config), clamp, and report the ADS setting.
- `src/entities/player-animation.cpp`: select the ADS response only for arms during requested ADS and its visible blend-out; report state and per-arm active values.
- No gameplay collision, aim target, tick schedule, replication, packet, or weapon alignment behavior changed.

## Validation

- Config values and source wiring reviewed.
- Header fan-out: 23 sources from `dependency_graph.py --affected src/entities/player-avatar-animations.h`.
- Build note queued before compiler-input save; corrected note lists all three compiler files.
- Approved root dev-loop integration request: `build-request-731411a8bd2a`.
- Build request `build-request-731411a8bd2a`; attempt `game-dll-20261209T055808451407Z-d88256` failed before compilation at `codegen:packet_registry_codegen.py` (exit 1, 275.585 ms; attempt total 4.593 s). No TU compiled and no DLL published. Snapshot included all three ADS compiler inputs. `build/game/current.json` remains generation 1128. The expected `game-generation.ready.postmortem` file is absent; embedded summary has no compile/link/publish timings and is attributed to a different queued build note. Full timing: `.dev/build-timings/game-dll-20261209T055808451407Z-d88256.json` and `.jsonl`.
- Runtime: pending. No MiMITA process was found at intake; the previous trial timed out before gameplay. The failed build sampled a shared RPG pair, which was left untouched. No visual acceptance claimed.

## Measurement hypothesis

At the reported downward aim angle, the ADS-only 0.16 s follow reduces left/right arm step oscillation during held RMB compared with the existing 0.08 s path, while normal non-ADS response remains 0.08 s. Capture exact run, executable, DLL generation, journal paths, and event fields; compare a comparable before run if available. The prior attempted run is not a valid behavioral baseline because it never entered gameplay.

## Still unverified

- Build publication and generation identity.
- Runtime config load and response selection in that exact generation.
- Visible steadiness at the reported angle and acceptable aim lag.
- Human acceptance.

## Changed source/config paths

| Path | Before | After | Why |
|---|---|---|---|
| `config/animations/settings.json` | One shared `0.08` response | Normal `0.08`; weapon ADS `0.16` | Make the reported ADS condition independently tunable |
| `src/entities/player-avatar-animations.h` | No ADS response setting | Add ADS-only response field | Carry config through the runtime settings owner |
| `src/entities/player-avatar-animations.cpp` | Load/clamp/log normal response only | Load fallback, clamp, and log both values | Preserve old configs and make runtime settings observable |
| `src/entities/player-animation.cpp` | Every aim correction used the normal response | Weapon ADS arms use ADS value during request/blend-out; head and normal aim keep normal value | Scope behavior to the user's reported condition |




## Failed build diagnosis and next step

The build resource summary sampled 2026-12-09T05:58:08.451Z–05:58:13.038Z UTC (4.587 s, six 1-second samples): 12 logical CPUs; host CPU mean 91.129% (10.94 logical-CPU equivalents), peak 97.854% (11.74 equivalents); minimum free memory 2,129,423,384 bytes (about 2030.8 MiB). Per-process CPU and top competing processes were unavailable, so high host load is observed but its cause is unknown. The sampler observed shared RPG run 20261209_054929 (server PID 13668, client PID 24460), with 8 NPCs and 1 player; the run journals and sampler artifacts are recorded in issue-1510df0047db.

A read-only python devscripts/packet_registry_codegen.py --check reports stale config/hot-reload/packet-ledger.json. Generating to temporary output confirms the 86 packet rows match except for server_line fields in 36 rows; this is consistent with line-number drift from concurrent packet-source edits. Signals went to the paths' reported owners. No network source or ledger file was edited here. Before another build, wait for ownership resolution and reconcile only the derived ledger; avoid starting while the shared host remains near 98% CPU.


Validation commands:

- `python devscripts/changelog.py --validate docs/changelog/2026-12-09/20261209_0605-weapon-ads-arm-follow-setting.md` — passed.
- `git diff --check -- src/entities/player-animation.cpp src/entities/player-avatar-animations.cpp src/entities/player-avatar-animations.h config/animations/settings.json docs/specs/animations/animations.md` — passed (only line-ending warnings).
- Settings file parsed after stripping its supported `//` comment lines — passed; normal `0.08`, ADS `0.16`.
- `python devscripts/packet_registry_codegen.py --check` — failed on unrelated generated packet-registry and packet-ledger staleness; failure and exact attempt are recorded above.
