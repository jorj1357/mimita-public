# Scenario runner capability audit

**Investigated commit:** `0a323033c75859ac50b73a7f9282f7a4371ac076`  
**Working tree:** already contained unrelated dirty files. This investigation changed no production source.  
**Build/runtime identity:** source-only evaluator fixtures; no executable or game-DLL build, no Survive runtime run. Runtime verification remains **UNTESTED**.

The machine-readable matrix and paired fixture results are [scenario-runner-capability-matrix.json](2026-12-12-scenario-runner-capability-matrix.json) and [scenario-runner-fixtures.json](2026-12-12-scenario-runner-fixtures.json). The fixtures directly exercised the existing `_evaluate_assertions` function with synthetic event records. They prove evaluator semantics only; they do not prove live events are emitted or gameplay works.

## Existing path and invocation

`devscripts/dev-loop.py` defines accepted assertion types at lines 6451–6465 and validates scenario definitions at 6509–6560. `_evaluate_assertions(assertions, records, scenario_id)` evaluates records at approximately lines 6947 onward. `run_scenario_file` writes one `scenario.assert` journal event per result and a terminal `scenario.finished` at lines 7728–7753.

The existing command forms are:

```powershell
python devscripts/dev-loop.py --scenario-explain --scenario-file devscripts/scenarios/command_proof_smoke_v1.json
python devscripts/dev-loop.py --scenario-file <scenario.json>
```

The first command was executed and parsed/explained the scenario successfully; it did not run gameplay. The second is the runtime command shape, but was not launched because no pinned Survive executable/run was available and current build state was stale with pending source changes. `python devscripts/quality/test_dev_loop_scenario_contract.py` ran successfully: 14 tests. `python devscripts/perf-goal-gate.py --self-test --json` passed: 26 injected performance-gate failure mutations were rejected.

## Experiment results

Every supported evaluator assertion below has a passing and failing synthetic fixture. Each fixture record stores assertion ID, syntax, expected result/value, actual result/value, build identity, and evidence location. Build identity is explicitly source-only, with no runtime build.

| Capability | Existing expression | Result |
|---|---|---|
| Event presence | `{"type":"event_present","event":"fixture.spawn"}` | A001: pass at count 1; fail at count 0. |
| Event absence | `{"type":"event_absent","event":"fixture.error"}` | A002: pass at count 0; fail at count 1. |
| Exact field equality | `{"type":"event_field_equals","event":"fixture.spawn","field":"actor_id","equals":42}` | A003: pass at 42; fail at 41. |
| Numeric comparison | `event_field_all_at_least`, `value: 60` | A004: pass at 60; fail at 59.9. `any`, `all`, and `last` are available for bounds and inclusive ranges. |
| Tolerance | `event_field_all_between`, `minimum: 0.999`, `maximum: 1.001` | A005: pass at 1.0004; fail at 1.002. This is an interval workaround, not a tolerance/epsilon contract. |
| Exact event count | Pair `event_count_at_least: 2` and `event_count_at_most: 2` | A006+A007: pass at 2; fail at 3. |
| Setup exclusion | Add a `where` filter such as `{"experiment_id":"E1"}` | A008: a setup-plus-experiment record passes; setup-only fails. Requires consistently marked events; no explicit phase boundary exists. |
| Independent cross-observation | `{"type":"map_ids_agree"}`; also specialized `spawn_in_bounds` | A009: matching server/client map identifiers pass; mismatched client map fails. This is not a general arbitrary state observer. |
| Client FPS predicate | `event_field_all_between` over `performance.benchmark.summary.min_fps` | A010: pass at 239.2; fail at 232. No actual Survive FPS run was measured. |
| Server tick predicate | `event_field_all_between` over `server.tick.rate.actual_hz` | A011: pass at 60; fail at 58. No actual Survive server run was measured. |

Unsupported probes were rejected during validation: `event_ordered`, `cross_event_field_equals`, and `causal_relationship`. Thus event sequencing, generic entity identity joins, and explicit causal-edge assertions cannot currently be expressed in a scenario file.

## Persistence, regression, and instrumentation

The runner writes `scenario.assert` records followed by `scenario.finished`; current implementation fields include assertion index, type, pass/fail, expected, actual, and terminal verdict. The canonical JSONL contract at `docs/specs/debug-logging/canonical-jsonl.md:88-105` calls for assertion identity plus expected, actual, tolerance, and pass state. The current emitter lacks a stable caller-defined `assertion_id` and tolerance field. Source support for persistence exists, but actual on-disk scenario assertion history for this investigation does not: no live scenario was run.

Scenario execution is one scenario file per invocation. No general regression manifest/suite was identified. `devscripts/perf-goal-gate.py --self-test --json` has a specialized set of 26 performance failure mutations; that is useful existing mutation infrastructure, but it does not mutate arbitrary scenario assertions. `devscripts/quality/test_dev_loop_scenario_contract.py` is evaluator regression coverage, not a multi-scenario runtime regression suite.

FPS data is produced by `src/perf/perf.cpp:136-147`; server tick-rate data is produced in `src/network/server.cpp:741,2131`. Those event names and fields can be asserted numerically. A predicate fixture is not a runtime result: both require the right benchmark/map/mode, duration, process identity, and journal. No such Survive measurement was taken here.

## Minimal implementation issue

An evidence-backed proposal was appended to existing issue `issue-3100aa7b5807` (“Issue context completeness and readiness”), which already tracks executable issue-quality/proof expectations. The proposal asks for a focused subtask using the current `dev-loop.py` evaluator, scenario journal, and regression specifications; it does not propose a second test framework.

Recommended acceptance for that focused subtask:

1. Add stable assertion IDs and persist ID, expected, actual, tolerance, result, and event references in `scenario.assert`.
2. Add experiment-phase scoping so setup events cannot satisfy experiment assertions even when event producers lack a marker.
3. Add ordered event-chain, cross-event entity-ID equality, and causal-parent predicates in the existing scenario schema/evaluator.
4. Add paired good/bad fixtures for missing/out-of-order events, mismatched IDs, broken causal links, and setup decoys; assert bad fixtures fail and restored fixtures pass.
5. Add a multi-scenario regression manifest/entry point through the existing dev-loop and report per-scenario PASS/FAIL/INCONCLUSIVE in its journals.
6. Keep runtime FPS/tick verification tied to pinned run/build identity and actual source-produced journal records.

Files and current syntax, commands, limitations, and fixture outcomes are in the JSON matrix for issue preparation without repeating repository discovery.
