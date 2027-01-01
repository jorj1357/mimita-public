# Audit updater availability

## Findings

The launcher implements startup and periodic release checks, automatic staging, and safe activation. The checked-in production trust store is empty, so normal production-managed checks are disabled in this checkout. Direct game launches do not run the launcher updater.

Evidence: `launcher/main.cpp:3495`, `launcher/updater_stage1.h:1263`, `launcher/updater_stage1.h:1731`, `launcher/updater_stage1.h:1844`, `launcher/trusted_keys.generated.h:11`.

## Decision record

- Problem and evidence: determine whether automatic updating is available; the launcher has update logic but zero embedded production keys.
- Alternatives: treating source presence as production readiness would miss the trust gate; running a release test would require a trusted release and is outside this source audit.
- Choice: report source capability and production configuration separately.
- Falsifiable check: a production launcher with a reviewed embedded key and a valid newer signed release should emit check and staging events.

## Validation

Source inspection only. No build, release publication, or live update was performed.
