# Search and Reference Coverage

Status: ACTIVE. Owner: dev-loop / agent coordination.
Companions: `AGENTS.md` gate 0f, `docs/architecture/code-ownership/code-ownership.md`,
`docs/regressions/README.md`, `config/coverage/reference-domains.json`,
`devscripts/check-reference-coverage.py`.

## Purpose

Make “I searched for it” auditable and make a missing consumer fail a check
instead of depending on an agent remembering to look. The contract applies to
every named thing an agent may search for: controls, actions, config keys,
events, packets, terminal commands, map keys, and ownership entries.

The immediate trigger was a real miss: an agent searched for the R3 look-behind
control with a non-recursive shell command, got no output, and reported the
feature as missing. The implementation was already in
`src/engine/engine-tick-camera.cpp`. The camera consumed `pad.lookBehind()`;
the vehicle input path did not. A recursive search found it immediately.

## Scope

In scope:

- repository search behavior and negative-claim evidence;
- declared-name coverage manifests and the generic checker;
- control/action coverage as the first supported domain;
- known-gap recording and review expectations.

Out of scope:

- proving that a consumer is the *correct* owner (the reviewer still reads the
  listed file and checks the owning spec);
- runtime behavior proof (the control sweep and runtime journals own that);
- code search index infrastructure beyond the existing recursive grep/rg.

## Evidence contract

The tool is a development check, not a gameplay subsystem. Its evidence is the
report and exit status:

Good:

- `coverage.check.completed` with `items`, `consumed`, `known_gap`, `missing`,
  `no_proof`, `duration_ms`.
- A consumed item names at least one candidate consumer file.
- A known gap carries an issue id and a reason.
- Exit status 0 when no unexpected item is missing.

Bad:

- `coverage.item.missing` for an item that is not a declared known gap.
- `coverage.item.no_proof` when `--require-proof` is active and the declared
  proof event has no occurrence.
- An agent claims “not implemented” without a recursive search record.
- A source binding exists but no consumer is named anywhere.

Accuracy indicators:

- The check completes in under 10 seconds for the full repository.
- Every item in the manifest appears exactly once in the report.
- Re-running the same manifest produces the same status set.
- Adding a fake key to a covered source makes the check fail.

## Current state

- The repository has many named contracts but no generic “declared name has a
  consumer” check.
- The existing `vehicle-controls` domain finds 28 items: 27 consumed and 1
  known gap (`passBall`, the freeplay D-pad pass).
- `lookBehind`, `swivelX`, and `swivelY` are consumed by
  `src/engine/engine-tick-camera.cpp`; they are camera-owned, not vehicle-owned.
- Regression records are manual, append-only files under `docs/regressions/`.
  There is no automatic regression tracker.

## Terms

- **Reference item:** a named value that must be consumed somewhere, such as
  `throttle`, `lookBehind`, `passBall`, `vehicle.input.local`, or a packet name.
- **Source:** the config or required list that declares the item.
- **Consumer:** a code location that reads or handles the item.
- **Proof event:** an optional runtime event that demonstrates the item reached
  the runtime path.
- **Known gap:** a missing item that is explicitly declared, has an issue id,
  and is visible in the report. A known gap does not fail the normal check.
- **Domain:** a group of related reference items with their own sources and
  consumer roots.

## Search discipline

Every agent follows these rules before making a negative claim.

1. Use the recursive grep tool or `rg`. Do not use
   `Select-String -Path <directory>` without `-Recurse`. Empty output from a
   non-recursive search is not evidence.
2. Search the owner roots, not only the subsystem you suspect. The default
   roots are `src`, `config`, and `docs`.
3. Search at least two forms: the config/action key and the likely consumer
   symbol. Include synonyms when the name is ambiguous.
4. Include a positive control: a known query that must match in the same scope.
5. Record the command, roots, hit count, and positive-control result in the
   issue, handoff, or changelog.
6. Say “No references found by `<command>` over `<roots>`” until the search is
   complete. Do not say “not implemented” from a partial search.
7. When one part of a control works and another does not, enumerate every
   consumer of the input owner, for example
   `rg -n "GamepadInput::instance|pad\\." src`. Different consumers can own
   different controls.

Required search record:

```text
claim: <what was searched for and what was concluded>
command: <exact recursive command(s)>
roots: <src, config, docs, specific files>
hits: <count and meaningful paths>
positive control: <query + hit count that proves the scope is valid>
remaining uncertainty: <what the search cannot prove>
```

## Reference coverage contract

The checker reads `config/coverage/reference-domains.json`. A domain declares:

```json
{
  "id": "vehicle-controls",
  "description": "what this domain covers",
  "sources": [
    { "file": "config/input/gamepad.json", "path": ["bindings"], "extract": ["keys"] },
    { "glob": "config/vehicle-profiles/*.json", "path": ["bindings"], "extract": ["keys", "values"] }
  ],
  "required_items": [
    { "name": "passBall", "known_gap": "reason", "issue": "issue-id" }
  ],
  "consumer_roots": ["src"],
  "proof_roots": ["src"],
  "ignore": ["comment"]
}
```

The checker:

1. extracts item names from each source (JSON keys, string values, or required
   items);
2. scans the consumer roots once for the domain;
3. reports each item as `consumed`, `known-gap`, `missing`, or `no-proof`;
4. exits nonzero when an unexpected item is missing, or when `--strict` is set
   and a known gap or missing proof remains.

The first match is a **candidate consumer**, not proof of correct ownership.
The owning spec or the control ownership table names the intended owner; the
reviewer checks that the candidate includes it.

## Control coverage

The first domain is `vehicle-controls`. It extracts logical action keys and
physical binding names from `config/input/gamepad.json` and the vehicle
profiles.

Commands:

```text
python devscripts/check-control-coverage.py
python devscripts/check-reference-coverage.py --domain vehicle-controls --verbose
```

Required control ownership:

| Action group | Binding owner | Intended consumer | Proof |
|---|---|---|---|
| throttle, brake, reverse | vehicle profile + `gamepad.json` | `src/vehicles/vehicle-system.cpp` `readLocalInput` | `vehicle.input.local` |
| steer, pitch, yaw, roll | vehicle profile + `gamepad.json` | `src/vehicles/vehicle-system.cpp` | `vehicle.input.local` |
| jump, boost, powerslide, air roll | vehicle profile + `gamepad.json` | `src/vehicles/vehicle-system.cpp` | `vehicle.input.local` |
| ball cam | vehicle profile + `gamepad.json` | `pollLocalBallCam` | `vehicle.ballcam` |
| R3 look behind | `gamepad.json` | `src/engine/engine-tick-camera.cpp` | `vehicle.camera.applied` |
| right-stick swivel | `gamepad.json` + `config/cameras/vehicle-camera.json` | `src/engine/engine-tick-camera.cpp` | `vehicle.camera.applied` |
| D-pad left pass | `gamepad.json` (missing) | freeplay pass path (missing) | `arena.ball.pass` |

`passBall` is a declared known gap until the freeplay pass is implemented.
The report must keep showing it; a known gap must not disappear silently.

## Adding another domain

Use the same manifest, not a new one-off script.

1. Name the domain and the public contract it covers.
2. Declare the source files and the JSON path/extract rule, or list
   `required_items`.
3. Set the consumer roots and extensions.
4. Add an optional `proof_event` or per-item proof.
5. Run the checker and inspect the candidate consumers.
6. Declare genuine gaps with an issue id and reason; do not hide them with a
   broad ignore list.

Candidate future domains:

- runtime event names in `docs/specs/**`;
- packet names in `src/network/**`;
- terminal commands in `docs/architecture/terminal-commands/**` versus
  `Terminal::registerCommand`;
- map keys in `config/maps/**` versus the map loader;
- public config limits and their owner in `src/`.

## Ordering and authority

- `AGENTS.md` requires the search record and the coverage check.
- The owning spec names the intended owner and proof event.
- The manifest declares the source of names and the candidate roots.
- The checker only reports candidates and missing items.
- A human or the owning agent decides whether a candidate is the correct owner.
- Runtime proof remains separate: a string reference is not a passing control.

## Failure modes

- **Non-recursive search:** reject the claim; rerun recursively.
- **Empty output from a valid search:** report “no references found” with the
  command and positive control; do not claim absence.
- **Noisy candidate matches:** the reviewer reads the candidate; the owning
  spec/table decides.
- **Known gap without an issue:** reject the manifest entry.
- **Manifest path missing:** the check fails loudly; do not fall back to a
  global guess.
- **New binding with no consumer:** the check fails unless a known gap is
  declared.

## Performance budget

The full repository check should complete in under 10 seconds on the normal
development host. The corpus is read once per domain; item matching uses a
substring prefilter before the regex. If a domain exceeds the budget, split the
consumer roots or reduce the source set rather than adding sleeps or caching
outside the repository.

## Acceptance

- `python devscripts/check-control-coverage.py` reports 28 items, 27 consumed,
  1 known gap, 0 missing.
- The report names `src/engine/engine-tick-camera.cpp` for `lookBehind`.
- `passBall` is reported as a known gap with `issue-e5a086b0a441`.
- Adding a fake binding to a temporary source/root makes the check exit
  nonzero.
- An agent can follow the search record template and reproduce the claim from
  the command and roots alone.
- The control ownership table matches the candidate consumers.

## History

- 2026-12-03: Created after an agent missed the existing R3 look-behind
  implementation. The failed search used `Select-String -Path src` without
  `-Recurse`; the recursive search found `pad.lookBehind()` in
  `src/engine/engine-tick-camera.cpp`. The same change adds the generic
  reference-coverage checker and the vehicle-controls manifest.
- Related issues: `issue-4b39c4193cd7` (trigger convention), `issue-e5a086b0a441`
  (RL mode capability).

## Open decisions

- Should `--require-proof` become mandatory for control domains after the
  runtime control sweep exists?
- Should known gaps fail CI after their issue is scheduled, or remain warnings
  until the implementation lands?
- Should the checker verify the exact owner table rather than only a candidate
  consumer? The current design keeps ownership review human-readable.

## Review checklist

- Read `AGENTS.md` gate 0f and this spec.
- Run `python devscripts/check-control-coverage.py`.
- Confirm `lookBehind` maps to the camera, not the vehicle.
- Confirm `passBall` remains a visible known gap.
- Confirm a fake missing item fails.
- Confirm the control ownership table matches the candidate consumers.
- Confirm the search record template is used in the issue/handoff.

## Migration phases

1. Add the generic checker and manifest; run it read-only.
2. Add the control ownership table and the known gap.
3. Add the AGENTS rule and the router link.
4. Add domains for events, packets, commands, and maps.
5. Make `--require-proof` mandatory for domains whose runtime sweep exists.

## Decision log

| Date | Decision | Rationale | Context |
|---|---|---|---|
| 2026-12-03 | Use one generic reference-coverage engine plus a manifest, not per-control scripts. | The same miss can happen to events, packets, commands, and map keys. | User request after the R3 miss. |
| 2026-12-03 | A consumer match is a candidate, not proof of correct ownership. | Text search cannot understand behavior; the owning spec decides. | Control ownership ambiguity between vehicle and camera. |
| 2026-12-03 | Known gaps remain visible and require an issue id. | Avoid hiding a missing control behind an ignore list. | `passBall` is specified but not implemented. |
