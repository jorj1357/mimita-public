# Measure player header dependencies and separate clip types

- Task ID: player-header-reduction
- Session ID: codex-player-header-reduction-20261222
- Owner: player-header-reduction
- Issue: issue-196c3045b4cb
- Status: source and analysis changed, build verified

# Decision record

- Problem and evidence. The compiler dependency graph showed 260 affected
  sources for `src/entities/player.h`. A lexical scan found 139 direct source
  includes and 11 direct header includes. The graph contained 26 stale source
  records, so the affected count needs a fresh build for confirmation.
- A project-wide module migration was rejected because compiler support and build ordering need investigation. Automatic include deletion was rejected because lexical matches miss macros and inferred types.
- Chosen option. Extract the existing clip declarations into
  `animation-clip-types.h` and have the sampler include it directly.
  Extend the dependency graph tool with read-only usage reports.
- Why this option: The sampler needs clip data and currently receives the entire player
  definition. Narrow ownership lets future clip edits avoid that dependency.
- Falsifiable check: Compare the moved declaration bytes, compile through the
  approved root dev-loop, and inspect the refreshed affected-source graph.
  The initial header move itself causes a broad one-time rebuild.
- Decision log. [Header hygiene](../../architecture/headers/header-hygiene.md)
  records `R-HEADER-USAGE-01`.

# Changed files

| File | Change |
| --- | --- |
| `src/entities/player.h` | Include extracted clip types. |
| `src/entities/animation-clip-types.h` | Own the existing clip declarations. |
| `src/entities/animation-clip-sampling.h` | Include clip types directly. |
| `devscripts/dependency_graph.py` | Report direct header usage. |
| `devscripts/quality/test_dependency_graph_gate.py` | Test usage reporting. |
| `docs/architecture/headers/header-hygiene.md` | Record the rule and decision. |

## Measurements

- Of 139 direct source includes, 113 named `Player`, two named other
  declarations only, and 24 named none of the detected declarations.
  These are lexical mentions and cannot establish whether an include is needed.
- Of 11 direct header includes, three named other declarations only.
  `animation-clip-sampling.h` named `AnimClip`, `player-avatar-animations.h`
  named `AvatarAnimationSet`, and `player-animation-config.h` named
  `AnimClip` and `PlayerProceduralConfig`.
- The player header also owns body mesh and model loading data, movement
  states, animation configuration and a large public `Player` definition.
  Direct by-value fields require complete definitions.
- The all-header scan reported 712 project headers. Examples include
  `physics-types.h` at 335 affected sources and `weapon-types.h` at 306.
  The forced `pch.h` had 698 affected sources and should remain stable.
- Run `python devscripts/dependency_graph.py --usage src/entities/player.h`
  for declaration counts, or add `--usage-json` for direct consumer details.
  Run `--usage-top 20` for the largest headers and `--usage-top 0` for all
  headers in the graph.

## Next separation candidates

- `src/void-death/void-death.h` and
  `src/physics/movement/physics-freeze.h` declare functions taking
  `Player&`. Replace their player includes with a forward declaration and
  include the full definition in implementation files that access members.
  Their current affected sets contain 14 and two sources respectively.
- `src/combat/death-system.h` also uses `Player&` in declarations. Check
  its replay and GLM dependencies directly before removing the include. Its
  affected set contains 30 sources.
- `src/entities/player-avatar-animations.h` uses `AvatarAnimationSet`
  and `AvatarRig`. Extract the animation set declarations to a narrow header
  and include the rig definition directly. Its affected set contains 27 sources.
- These sets overlap and other include paths may still reach `player.h`.
  Measure the refreshed graph after each batch. A by-value `Player` field,
  such as in `npc.h`, needs a broader ownership change.
- A textual include-graph simulation removing the three function-declaration
  includes above reduced the estimated player closure from 254 to 251.
  Other paths still reach the player header. This estimate excludes unresolved
  and conditional includes and needs compiler verification.

## Validation

- The moved clip declarations matched the original checked-in text.
- A textual include graph estimated 256 sources reaching `player.h` before
  the sampler change and 254 after. The two removed paths were
  `animation-clip-sampling.cpp` and `animation-overrides.cpp`. This estimate
  ignores conditional and unresolved includes. The compiler graph is decisive.
- The usage report ran for the player header, physics header and all 712
  graph headers. A small fixture checked relative includes and ignored comments
  and string literals. The six dependency graph unit tests passed.
- Approved request `build-request-c40d9436eb32` published generation 1493
  successfully. Attempt `game-dll-20261222T183021759946Z-4933a8` compiled
  252 sources and skipped 540. Total 1355.239 s, compile phase 1320.003 s,
  link 4.336 s. The postmortem reports player.h fanout 250. The fresh graph
  reported 258 affected sources, 139 direct source includes and 10 direct
  header includes, with 32 stale source records. Counts from the two
  inventories have different scopes and should not be directly subtracted.
- Postmortem: `.dev/build-timings/game-dll-20261222T183021759946Z-4933a8.json`.
  The longest translation unit was server-gamemode.cpp at 84.14 s.
  CPU averaged 88.06% and minimum free memory was 444.8 MiB. Resource
  evidence is recorded in issue-df0adc4dcad8. Future savings require
  reducing the dependency closure and measuring individual compile costs.
- Build success establishes compilation and linking. No gameplay acceptance
  run was performed for this behavior-neutral declaration move.
