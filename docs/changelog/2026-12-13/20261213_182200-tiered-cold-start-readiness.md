# Tiered issue readiness and cold-start contract

## Task

- Date: 2026-12-13 (UTC)
- Workflow issue: issue-0eb35083fb73
- Worked animation issue: issue-7c963343e9bf
- Status: Tiered readiness and measurement proposals recorded; no implementation or automatic enforcement.

## Decision record

- Problem: A full scientific proof packet benefits cross-system/high-risk work but would add unnecessary work to small fixes. The user wants measurable cold-agent readiness and regressions that protect completed behavior.
- Options considered: force the deep workflow onto every issue (rejected because small/local issues do not need the same cost); leave readiness purely subjective (rejected because cold handoffs need measurable criteria); define Quick/Standard/Deep tiers and separate cold-start readiness from implementation readiness (chosen).
- Rationale: each issue can be sized to risk while complex capabilities such as Rocket League and general Luau still receive baseline, multi-owner, event, mutation, regression and human gates.
- Falsifiable check: for Deep issues, 100% of applicable requirements have stable IDs and acceptance; 100% of tasks have method and acceptance; dependency graph is acyclic with one next task; all source/event/test gaps are labeled; no unexplained blocking question remains before implementation-ready. N/A items require a reason.
- Scope: readiness is a manual proposal for now. It is not a probability claim or guarantee of one-pass implementation.

## Changed work

- Appended Quick/Standard/Deep tier criteria and measurable cold_start_ready vs implementation_ready definitions to issue-0eb35083fb73.
- Classified issue-7c963343e9bf as Deep and recorded that investigation can start, while implementation readiness remains false until the live divergence and missing diagnostics are resolved.
- Linked user context ctx-c5e9021261f6 to both workflow and animation issues.
- No source, spec, build, or test changes.

## Validation and limits

- Read the current issue brief, issue/task records, issue-intake workflow and scenario evaluator contract.
- No code tests or game runtime were run. Automatic issue-size classification, hard readiness enforcement, universal suite execution, and regression-triggered reopening remain unimplemented proposals.
- Changelog validation is required before completion.
