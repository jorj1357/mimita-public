# Trial 256 MB compile job estimate

- Session ID: work-c959c47e472e
- Owner: compile-ram-estimate
- Status: source and capacity checks passed; live build pending

# Decision record

## Change: Compile RAM estimate
- Problem and observed evidence: build game-dll-20261222T035927319612Z-383bb5 reduced capacity from 3 to 1 under the 768 MB estimate. User requested a 256 MB trial.
- Options considered:
  1. Keep 768 MB, rejected because the user requested a higher concurrency trial.
  2. Use 256 MB, chosen.
- Why this option: permits more concurrent compilers with the same reserve and hard cap.
- Falsifiable check: next build reports higher worker capacity at matched available RAM. Compare duration and paging.
- Rollback: restore the constant and spec formula to 768.

# Specification alignment
Updated docs/specs/dev-loop/build-performance-budget.md decision log and formula.

# Exact implementation changes
- devscripts/dev_loop/build_resource_sampler.py:16 changed 768 to 256.
- docs/specs/dev-loop/build-performance-budget.md:131 changed divisor from 768 to 256 and added decision log entry.

# Validation
Capacity checks passed at 1536, 2560, 4096 and 8192 MB. Live available RAM of 3663 MB yielded capacity 8 in a separate Python check. Existing build worker retains its loaded policy. No new build was started.
