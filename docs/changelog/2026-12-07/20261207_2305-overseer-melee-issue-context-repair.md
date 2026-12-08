# 2026-12-07 — Visible melee issue context repair

Repaired Definition of Ready context for existing high-priority issue `issue-04079f42c6f9`; added a proof gate but did not claim behavior completion. Also recorded the measured intake/context-link recurrence in `issue-91e3384b219b` and sent issue-linked review requests to `melee-networking` and `juggernaut-npc-stuck-shooting`.

## Durable changes and verification

- Issue `issue-04079f42c6f9` previously had readiness 3/10 with seven missing fields. The coordinator now reports readiness 10/10. Appended reproduction using the existing `devscripts/scenarios/melee_tdm_ai_v1.json` as a proposed harness (not a current repro), expected behavior from contact-authority and visible-hit-volume specs, measurable acceptance, source/spec paths, historical-versus-current evidence, exact proof expectation, and risks of widening reach/occlusion.
- The issue's original human quote was present in its immutable report but absent from the coordinator's 2,270 listed context records. Imported the exact quote once with source ref `docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md#human-report`; context `ctx-4295b80b665a`, quote hash `cc8ddd5805275696c8ba5ddfd82ad2f12195effafa8a614768bf8c81f952b1f3`, now links to the issue.
- Added proof `task-proof-e7f2c5710830` for task `melee-visible-contact`; expected event `melee.contact.claim.accepted`, predicate `weapon=mace`. Result remains `unproven`; it has no build, run, or journal identity.
- Existing reviews report old or misattributed journals; the live process inventory in this activation contained only an unrelated stale Rocket League Free Play server and no melee client/run. Thus no current melee behavior is proven.
- The awareness issue now has an evidence-backed proposal to audit recent user-origin issues for exact quote links, readiness gaps, duplicates, and missing proof records, with source-anchored backfill and measurable targets.

No source, config, specification, build, or runtime process was changed. The behavior owner must run fresh pinned NPC and PvP scenarios with correctly owned client/server journals and a complete contact_id-to-damage/reconciliation chain before claiming runtime proof.
