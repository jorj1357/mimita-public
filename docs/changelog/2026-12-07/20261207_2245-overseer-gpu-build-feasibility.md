# 2026-12-07 — Build CPU/GPU acceleration review

Reviewed the user question about raising compiler concurrency and using the GPU. No build policy, source, configuration, or runtime process was changed. Added the evidence and a proposed discriminating benchmark to issue `issue-136d4553ff92`.

## Evidence

- DLL attempt `game-dll-20261207T223516124087Z-c1a458` published generation 1103 successfully in 59.64 s; request metadata is not present in its timing JSON.
- It used 9 jobs, compiled 2 of 730 TUs, skipped 729, and spent 50.642 s compiling `src/physics/physical-entity.cpp`; link took 0.946 s.
- Its resource sidecar reports mean host CPU 48.478%, peak 89.426%, minimum available memory 3,709,689,856 bytes, 58 samples at 1 s. Matched prebuild baseline, host commit charge/limit, and journal-aligned gameplay metrics are unavailable.
- An unaligned hardware snapshot showed RTX 4050 Laptop GPU at 15% utilization and 824/6141 MiB VRAM. This does not establish build-time GPU load or available GPU acceleration.
- The shared Rocket League server process was left untouched; no matched client/runtime proof was established by this review.

## Conclusion and next step

A single-TU-heavy build gives little benefit from more parallel jobs. CPU parallelism can help when several expensive TUs are ready together, but this sample's CPU peak was already about 89%; do not raise the global job cap from a user-visible 78% snapshot alone. Conventional C++ TU compilation in this pipeline has no observed GPU offload path. The issue proposal asks the build owner to compare current auto jobs against one modestly higher cap on a matched multi-heavy-TU attempt, measuring wall time, per-process memory, available RAM/commit, failures, and live responsiveness; investigate GPU only if profiling identifies an offloadable stage.

## Check

Falsifiable check: on matched representative multi-heavy-TU batches, the higher cap must reduce wall time without crossing established memory or gameplay responsiveness limits. GPU feasibility requires a build-aligned profile showing an identified stage with a supported GPU implementation. No such proof exists yet.
