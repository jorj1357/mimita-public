# RocketGPU replay data acquisition preflight

- Task: `Execute first Rocket League full-state replay experiment`
- Agent: `rocketgpu-reference-execution`
- Session ID: session-4df6392f0eb4
- Issue: `issue-e5a086b0a441`
- User context: `ctx-8550d983173d`
- Status: Acquisition preflight recorded; no replay was run.

## Findings

Read the suite's README, scoring implementation, manifest, and v3/v4/v5
release metadata, plus catSim's published benchmark and full-state adapter.
The suite's per-tick truth and controls are suitable reference material, but a
full-state start includes RocketGPU-specific body, broadphase, contact-manifold,
and timer fields. catSim has an explicit translator for these fields, including
contact ordering and wheel order. MiMITA cannot restore those bytes directly;
it needs a MiMITA-owned mapping to its own state/contact owners.

The repository has no local suite archive or RocketGPU Python module. The v3
release asset is 878,388,736 bytes with published SHA-256
`b9714966e50b8c5af31b943a9648e4548893bd367855f7c69e60a3db5dbbfd0e`. The
v4/v5 archives are additional files, not needed for an initial physics-only
recording. The connected GitHub reader returned release metadata but documents
that binary downloads are unsupported; local GitHub CLI access failed to
connect to `api.github.com`, and the browser rejected the asset with
`ERR_BLOCKED_BY_CLIENT`. No reference recording was decoded. `evidence-watch.py
list --json` found no MiMITA process, and no `rocketgpu_py` module is installed.

These findings and the concrete data handoff were appended to the existing
Rocket League physics issue. No C++/config file was edited, no build was
requested, and no runtime or accuracy result is claimed. The existing
`rocket_landing_rear_wheels_v1` remains a MiMITA scenario, not a matched
RocketGPU replay.

## Decision record

- **Problem and evidence:** The requested first comparison requires at least
  one authentic recording's inputs, truth states, and initial state. The pinned
  v3 release is not present, and all available acquisition paths in this
  environment failed or are metadata-only. No local process can supply a
  runtime journal.
- **Options considered:**
  1. Implement a parser or tune MiMITA against the authored landing scenario
     without the reference data. Rejected because that would not be a
     cross-engine replay or identify a reference divergence.
  2. Copy catSim's private-state translator into MiMITA before mapping
     MiMITA's state/contact owners. Rejected because the engines have different
     layouts and this would assume equivalence rather than prove it; it would
     also cross license and implementation boundaries without need.
  3. Record the precise acquisition blocker, pin the small initial data target,
     and defer source changes until a real recording can be inspected. Chosen
     because it preserves the existing physics path and makes the next action
     falsifiable.
- **Chosen action:** Request the v3 archive, or an extracted selected
  `data/*.npz` plus matching manifest and hash, in the ignored local path
  `.dev/references/rocketgpu/`. Continue by verifying its SHA-256, inspecting
  candidate landing segments, mapping their state and inputs to MiMITA owners,
  and then running the production physics without reference corrections.
  The accuracy interpretation and decision remain in
  `docs/specs/vehicles/rocketsim-parity.md` §2d.
- **Falsifiable check:** The next run must identify the dataset/recording hash,
  segment and first tick; record inputs and mapped start state; score each
  physics tick with no trajectory correction; and persist the first divergent
  field plus the runtime/build identity. If no comparable rear-wheel-first
  segment exists, report `NOT_COVERED` and run the separately specified matched
  authored setup.

## Validation and limits

- Confirmed upstream v3 release size and digest from GitHub release metadata.
- Confirmed suite schema and catSim field translation from upstream source.
- `evidence-watch.py list --json`: zero processes.
- No download, parser execution, simulation, build, or runtime proof occurred.
- `git status` could not enumerate the complete checkout because Git could not
  access the `external/libjuice` submodule directory; no source edit was made.
- Validation: `git diff --check` passed for this changelog. Across the issue
  record, the check reports trailing whitespace on a preserved verbatim user
  quote; the quote was left intact. `python devscripts/changelog.py --validate
  docs/changelog/2026-12-10/20261210_2216-rocketgpu-replay-data-access.md` and
  `--check --session-id session-4df6392f0eb4` passed.
