# Dev-loop build overview

Session `work-876a9a836a04`, owner `dev-loop-dashboard-ux`.
User context `ctx-e8a4f6c1fd06`. Rule `R-DASHBOARD-BUILD-OVERVIEW-01`.

# Decision record

- Problem and observed evidence: The dashboard presented configured worker
  capacity as compile jobs and hid the requested overview among technical
  panels. The live worker already reports active translation units.
- A second build-state collector was rejected because duplicated state could
  disagree with the worker. Fixed ten-job concurrency was rejected because
  resource pressure requires a lower limit.
- Chosen option: Read the worker's active sources and capacity, show a compact
  overview and host process samples, and adjust admission under pressure.
- Why this option: Existing owners remain authoritative and the user can see
  actual activity alongside the ten-job limit.
- Falsifiable check: Two active sources with capacity ten must display 2/10.
  Sustained CPU pressure must reduce admission and critical RAM must interrupt
  only owned compilers, whose units must be retried.
- Specification decision: `docs/specs/dev-loop/dashboard.md`,
  `R-DASHBOARD-BUILD-OVERVIEW-01`.

# Exact changes

| File | Lines | Change |
| --- | --- | --- |
| `devscripts/dev_loop/gui.py` | 1226–1278, 2307–2390, 2908–2980, 3019–3115, 4821–4920 | Overview, host sampling, navigation and panel sizing |
| `devscripts/game_build_worker.py` | 10, 220–266, 759–779, 1017–1030, 3138–3290 | Admission, owned compiler preemption and retry |
| `devscripts/quality/test_dashboard_compile_load.py` | 1–66 | New focused tests |
| `docs/specs/dev-loop/dashboard.md` | 1215 onward | Behavior contract and decision |

`devscripts/dev_loop/gui.py` changed the first section at line 3019.
Prior text

```text
    cards_host = collapsible_section(body, 0, "BUILD", "build")
```

Replacement

```text
    cards_host = collapsible_section(body, 0, "BUILD OVERVIEW", "overview", default_open=True)
```

New helpers and controls begin at lines 1226, 2307, 2908 and 4821.
They add process sampling, independent sizing, pointer navigation and the
overview. There was no prior text for the new helpers.

`devscripts/game_build_worker.py` changed admission at line 3224.
Prior text

```text
                next_capacity, sample = memory_aware_jobs(args.jobs)
```

Replacement

```text
                ceiling, sample = memory_aware_jobs(args.jobs)
```

New policy and retry handling begin at lines 760, 1018 and 3265.
The header at line 10 now identifies the rule and ten-job limit.
Other changes already present in this shared file are outside this session.

`docs/specs/dev-loop/dashboard.md` adds the rule and decision at line 1215.
There was no prior text for this addition.

`devscripts/quality/test_dashboard_compile_load.py` is new. Line 1 begins
`"""Check dashboard count semantics and the pure compile admission policy."""`.
There was no prior text for this file.

# Validation

The dashboard was restarted once and the live host box showed active jobs and
CPU/RAM samples. The final overview key and output placement require another
GUI restart to apply. Pointer gestures and final visual acceptance remain
unverified. Focused count, pressure and tracked-process tests pass. Four
existing dashboard status tests fail on separator text in both HEAD and the
modified version. No C++ build was requested. The running build used its
previous worker code.
