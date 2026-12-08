# 2026-12-08 roadmap todo intake and status crosswalk

## Decision record

**Problem.** The creator supplied a broad dated todo list and asked for an ongoing way to track intended work against work that exists. The repository already has dedicated specs and issues for several themes, but no single index for this list.

**Options considered.** (1) Create new issues for every bullet immediately (rejected: several canonical issues already exist, and some topics need discovery before they can be scoped); (2) add a second ranked roadmap (rejected: `ROADMAP.md` owns ordering); (3) create one unowned issue that preserves the grouped intent and cross-links the existing canonical owners, with open gaps clearly labeled (chosen).

**Chosen action.** Created `issue-bf0c615a0c1c`, “2026-12-08 MiMITA roadmap: preserve intent and track delivery.” It captures 13 grouped workstreams and a preliminary status crosswalk. Existing issue/spec records are references, not evidence that every desired outcome is complete. The new issue explicitly keeps the headless-by-default preference separate from visible human acceptance and requires status changes to cite evidence.

**Falsifiable check.** A later roadmap review can check whether all 13 categories remain represented, each has a canonical owner or is marked discovery-needed, and status labels advance only when linked implementation/runtime/human evidence supports them. `ROADMAP.md` remains the only ranked queue.

## Initial crosswalk recorded

- Rocket League: `issue-e5a086b0a441`; recovery plan exists, behavior and acceptance gaps remain. Skill tiers and team sizes are still open.
- RPG: `issue-f671d8d149fd`; grasslands entry, rewards, and shop slices have runtime evidence; the full mode remains open.
- Luau and C++ creator boundary: `issue-5534074d9309`; the contract exists, implementation phases remain.
- Headless and visible tests: `issue-84b95fcaa40a`; preference is recorded, broad test-entry audit remains.
- Animation jitter: `issue-1510df0047db`; investigation and regression work remain.
- Performance: the 240 FPS / 60 Hz target exists in `ROADMAP.md`; universal passing evidence is not claimed.
- Clip-to-upload, stream showcases, expanded creator sub-editors, physics toys, release contents, updater, durable decentralized data, broad autonomy, and no-single-server networking are listed for owner discovery and queue placement.

## Validation

- Read `docs/ROUTER.md`, `ROADMAP.md`, `docs/workflows/issue-intake-and-triage.md`, the Rocket League recovery plan, Luau spec, animation spec, and performance contract.
- Confirmed the cited issues in current repository records/changelogs. This was an initial crosswalk, not a full implementation audit.
- No source, config, spec, build, or runtime behavior changed.
- Issue readiness: 10/10, no missing fields.
