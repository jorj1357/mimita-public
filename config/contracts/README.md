# JSON configuration contracts

This directory is the explicit registry consumed by
`devscripts/check-json-contracts.py`. The checker does **not** search C++ key
literals to infer contracts. It discovers repository JSON/JSONC files,
classifies every discovered file at file level, and compares every observed
nested path in contracted files against the explicit field contracts declared
here.

## Static and runtime modes are separate

- **Static mode (default)**: `python devscripts/check-json-contracts.py`.
  Reads contracts, discovers/classifies files, parses contracted JSON/JSONC,
  validates paths/types/ranges, and reports diagnostics. It never executes
  runtime mutation tests and never runs during a build/compile step.
- **Runtime plan mode**: `python devscripts/check-json-contracts.py
  --runtime-plan` (or `--runtime-plan --format json`). Loads `runtimeTests`
  declarations from contracts and prints the planned runner path/command and
  mutation case without executing anything.
- **Runtime execution**: `python devscripts/check-json-contracts.py
  --runtime-run CASE_ID` validates the declared runner path and executes its
  declared command in the repository root, capturing exit status and output
  tails. This is the only path that runs mutation tests; static checks and
  builds never call it. Skyline schema-v2 cases invoke
  `devscripts/rl-json-runtime-proof.py --case <case>` through the root
  dev-loop's isolated test-run infrastructure.

Static inspection versus executed runtime evidence remains separate: a
declared runtime case is not a runtime proof until that command has executed
and produced a passing report.

## Files

- `classification.json`: discovery pruning (`discovery.ignoreDirectories`)
  plus explicit file-level exclusion rules (`exclusions`). Each rule has a
  `pattern`, `category`, and `reason`.
- `vehicles-rl.json`: explicit field contracts for vehicle templates loaded by
  `VehicleConfigRegistry` (`config/vehicles/octane_rl.json`, preserved legacy
  `config/vehicles/archive/skyline_rl.v1.json`, and schema-v2
  `config/vehicles/skyline_rl.json` plus
  `config/vehicles/octane_native_equivalent.json`).
- `presentation.json`: explicit field contract for
  `config/presentation/rocket-league-presentation.json` (engine audio,
  flipIndicator, dynamic `effects.*` recipes, and dynamic `cues.*` recipes).
- `README.md`: this schema and policy document.

Any `*.json` file in `config/contracts/` is loaded as registry data. Top-level
keys are `schemaVersion` (must be `1`), optional `description`, optional
`discovery`, optional `exclusions`, and optional `contracts`. Malformed JSON,
unknown keys, duplicate contract/test ids, and incomplete field contracts are
errors.

## Discovery and classification policy

Discovery recursively walks the repository root with `os.walk`, pruning
`discovery.ignoreDirectories` by directory name (for example `.git`, `build`,
`.dev`, `node_modules`, `__pycache__`, transient staging directories).
Configured extensions default to `.json` and `.jsonc`; JSONC comments
(`//` and `/* */`) are stripped by the shared `devscripts/jsonc.py` helper
before parsing. JSON `NaN`/`Infinity` constants are rejected.

Glob semantics use POSIX repo-relative paths:

- `*` matches within one path segment and does not cross `/`.
- `**` matches across path segments. `**/` also matches zero directories.
- `?` matches one non-`/` character.
- Exact strings match exact paths.

Classification precedence for each discovered file:

1. First matching contract `files` glob => `contracted`. Multiple matching
   contracts are an `ambiguous-contract` error.
2. First matching enabled exclusion rule => `excluded` with that rule's
   `category`, `reason`, `pattern`, and source file.
3. Otherwise => `unclassified` and an `unclassified-file` error.

Contract matching takes precedence over exclusions. Current exclusions cover
third-party data, generated artifacts, asset metadata, saves, journals,
replays, documentation metadata, test fixtures, developer tooling profiles,
package manifests, and active configuration not yet covered by a field
contract (`active-config-uncontracted`, kept explicit as backlog—not an
approval of those files). The registry aims for zero unclassified discovered
files; excluded files are not parsed by the JSON checker. Invalid JSON/range in
a contracted file is a failure.

Reports include every discovered file with `status`, `contract`, `exclusion`,
`selected`, field details, and file-scoped diagnostics. Text output prints the
summary and contracted coverage; use `--format json` or `--verbose` for the
full per-file classification list. Excluded-file coverage by category is also
summarized in text output.

## Field path schema

Observed paths are flattened recursively:

- Objects join keys with `.` (for example `tire.mu` or
  `physics.native.hitboxSizeM`). Non-empty object containers are not emitted;
  their leaf paths are.
- Arrays of objects emit the container path (for example `wheels`) and item
  leaf paths normalized with `[]` (for example `wheels[].hub`,
  `seats[].pose`). Each item occurrence is validated and diagnostics keep the
  real index in `display_path`/`observedPath`.
- Arrays of primitives or arrays of arrays (for example `engine.torqueCurve`,
  `centerOfMass`, `steerAngleCurveDeg`) are single leaf paths whose value is
  the whole array.
- Empty arrays and empty objects are emitted as leaf paths.
- Paths are matched structurally by JSON key/array tokens, so a dynamic map key
  containing dots (for example `"boost.loop"` or `"ball.world.contact"`) is
  still one key segment.
- A contract segment that is exactly `*` is a conservative single-key wildcard
  (for example `effects.*.color` or `cues.*.asset`). `*` matches exactly one
  non-empty JSON key segment, including a key containing dots; it does not
  match `[]`, an empty key, or multiple path segments. `**` and partial
  wildcards such as `foo*` are rejected as invalid contract paths. Exact
  literal field paths take precedence over wildcard patterns; if two different
  wildcard contracts match the same observed path the checker emits an
  `ambiguous-field-contract` error.
- For wildcard fields, required-field presence is checked for every concrete
  dynamic-map key observed under the wildcard prefix (for example a missing
  `effects.<name>.enabled` is an error even if other effects contain it).
  Optional wildcard fields absent from every matching entry emit one
  informational `missing-field` diagnostic for the pattern; optional fields
  absent only from some entries are not treated as errors.
- Missing/unknown checks use normalized paths. Required fields default to
  `required: true`; absent required fields are errors, absent optional fields
  are informational `missing-field` diagnostics.

## Field contract schema

Every field contract must include all of these keys:

| Key | Meaning |
|---|---|
| `type` | One of `number`, `integer`, `boolean`, `string`, `array`, `object`, `null`, or a list of those names. `number` accepts finite JSON integers/floats (not booleans); `integer` accepts JSON integers only. |
| `units` | Human unit string such as `"m"`, `"kg"`, `"deg"`, `"rpm"`, or `null` when not applicable/unknown. |
| `range` | `null` or a range object (keys below). |
| `validation` | Human-readable loader/consumer validation rule, including clamping/fallback behavior observed by inspection. |
| `runtimeConsumer` | Concrete consumer reference (`path:owner` style) or `null` when there is no runtime consumer. `LIVE`/`RECONFIGURE` fields need a non-empty consumer or a non-consumer status. |
| `consumerStatus` | `verified`, `pending`, `unverified`, or `none`. Use `pending`/`unverified` honestly when consumption has not been confirmed; use `none` for unconsumed/unsupported fields. |
| `observableEffect` | What a user/runtime could observe when the field changes, or explicitly `None observed` / diagnostics-only. |
| `reloadMechanism` | How the file is loaded/hot-reloaded and when the new value reaches runtime. |
| `classification` | `LIVE`, `RECONFIGURE`, `UNSUPPORTED`, `DISCONNECTED`, or `METADATA`. |

Optional keys:

- `required` (boolean, default `true`): whether absence is an error. Absent
  optional fields emit informational `missing-field` diagnostics.
- `deprecated` (boolean or string reason): emits warning `deprecated-field`.
- `aliases` (list of normalized field path strings): alternative accepted
  paths. Alias use emits warning `alias-used`; aliases cannot collide with
  other fields/aliases.

Range object keys (all optional; any combination is allowed):

- `min`, `max`, `exclusiveMin`, `exclusiveMax`: numeric bounds.
- `values`: allowed value list.
- `length`, `minLength`, `maxLength`: string or array/container length checks.
- `minItems`, `maxItems`: array item count checks.
- `itemType`: type name (or list) for every array item.
- `itemLength`: required length of every array item (item must be an array).
- `itemRange`: recursive range spec applied to every array item; supports
  nested numeric ranges (for example `engine.torqueCurve` pairs).

### Classification meanings

- `LIVE`: consumed by the runtime and a hot reload updates runtime behavior
  without requiring a process restart; may include load-time fields whose new
  spec is used by subsequent runtime lookups.
- `RECONFIGURE`: consumed, but applying it to an existing entity/solver/world
  requires respawn, recreation, or explicit reconfiguration.
- `UNSUPPORTED`: parsed/stored (or present) but no runtime consumer applies it.
- `DISCONNECTED`: a declared field whose runtime consumer is currently not
  wired/broken; report honestly rather than claiming a live consumer.
- `METADATA`: documentation, validation-target, or provenance data that does
  not itself change simulation/runtime behavior.

Diagnostics intentionally separate unsupported, disconnected, unconsumed
(`runtimeConsumer` missing for a non-metadata field), deprecated, and
pending/unverified consumer findings. Do not invent a consumer to silence a
diagnostic: declare `consumerStatus: "pending"`/`"unverified"` or classify the
field honestly.

## `runtimeTests` schema

Each contract may declare `runtimeTests: []` or a list of cases. Cases are
validated when the registry loads, but never executed in static mode or by
builds.

```json
{
  "id": "unique-case-id",
  "file": "config/vehicles/skyline_rl.json",
  "field": "visual.renderScale",
  "description": "Optional human description",
  "mutation": {"path": "visual.renderScale", "value": [1.0, 1.0, 1.0]},
  "expect": {"event": "vehicle.render_config.applied"},
  "runner": {
    "path": "devscripts/future-runtime-driver.py",
    "command": ["python", "devscripts/future-runtime-driver.py", "--case", "unique-case-id"]
  }
}
```

Required per case: non-empty unique `id`, `file` matching one of the
contract's `files` patterns, `field` present in the contract fields/aliases,
non-empty object `mutation`, and `runner` with non-empty `path` and/or
`command` (string or string list). `description` and `expect` are optional.
The runtime-plan output includes the resolved runner path and whether that
path currently exists; it does not execute the runner.

## Diagnostics and exit status

Exit status is `0` when there are no error diagnostics, nonzero otherwise.
Errors include invalid JSON/JSONC or non-object root in a contracted file,
unknown fields in contracted files, missing required fields, type/range
violations, unclassified files, and invalid/ambiguous registry or contract
definitions. Warnings include deprecated/alias/unsupported/disconnected/
unconsumed/unverified-consumer findings and unmatched contract patterns.
Optional missing fields are info. Runtime `--runtime-run` returns nonzero until
a runtime driver is implemented.

Diagnostic codes: `invalid-json`, `invalid-root`, `unknown-field`,
`missing-field`, `invalid-type`, `invalid-range`, `deprecated-field`,
`alias-used`, `unconsumed-field`, `unsupported-field`, `disconnected-field`,
`unverified-consumer`, `unclassified-file`, `ambiguous-contract`,
`ambiguous-field-contract`, `unmatched-contract-pattern`,
`file-filter-no-match`, `git-changed-failed`, `invalid-registry`,
`invalid-registry-json`, `invalid-contract`.

## CLI

```text
python devscripts/check-json-contracts.py
python devscripts/check-json-contracts.py --format json
python devscripts/check-json-contracts.py --file config/vehicles/skyline_rl.json
python devscripts/check-json-contracts.py --file "config/vehicles/*.json"
python devscripts/check-json-contracts.py --changed
python devscripts/check-json-contracts.py --changed --base origin/main
python devscripts/check-json-contracts.py --verbose
python devscripts/check-json-contracts.py --runtime-plan
python devscripts/check-json-contracts.py --runtime-plan --format json
python devscripts/check-json-contracts.py --self-test
```

`--changed` collects repo-relative changed/untracked JSON/JSONC paths from
git (unstaged, staged, and untracked via `git ls-files --others
--exclude-standard`), optionally adding `git diff BASE...HEAD` with `--base`.
If a registry file under `config/contracts/` changed, all discovered files are
checked because contract/classification changes can affect coverage. No
changed JSON/JSONC files is a successful no-op. `--file` matches exact
repo-relative paths or globs and is repeatable; unmatched filters are errors.

## Adding a contract

1. Add contract JSON under `config/contracts/` (or append a contract to an
   existing registry file) with a unique `id`, `files` globs, and explicit
   `fields`.
2. Give every field all required metadata keys; use the real loader/consumer
   owner discovered by inspection and mark `pending`/`unverified` when not
   confirmed. Never claim runtime mutation proof from static inspection.
3. Add or adjust an explicit exclusion rule if a discovered file is
   intentionally outside contracts, including a category and reason.
4. Run the static checker and `--self-test`. Static checks validate schema,
   paths, types, ranges, and honest classification metadata; they do not prove
   runtime consumption or mutation behavior.

## Current limits

- Static validation does not prove a field is consumed at runtime; it checks
  declared metadata and schema/range for observed values. Classification and
  `consumerStatus` require continued inspection and future runtime proof.
- Runtime mutation execution is intentionally explicit (`--runtime-run`) and
  can launch an isolated game run; ordinary builds and static checks do not
  execute it. Full-repository runtime coverage is still incremental beyond
  the schema-v2 Skyline cases.
- Excluded files are classified but not parsed or schema-checked; invalid JSON
  in an excluded/generated file is outside this check by policy.
- Cross-field semantic invariants (for example `redlineRpm > idleRpm`, beam
  angle sums, or vehicle template id matching filename) are described in
  `validation` text but only per-field type/range/list/vector constraints are
  enforced by the generic range engine.
- Present values in arrays of objects are validated per item occurrence, but
  "missing field" detection is by normalized field path across the document
  (not one missing diagnostic per array item when another item contains it).
- `--changed` only considers git-reported JSON/JSONC paths; if a generator edits
  a file without changing git state or a contract is invoked from outside a
  git worktree, use full or `--file` checking.
- Some legacy vehicle fields are classified conservatively (`RECONFIGURE`)
  where runtime code reads some values live but other state is copied at spawn;
  this avoids overstating hot-reload coverage.
