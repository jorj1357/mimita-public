# issue-eb1310e3795e: Host log field truncation hides long script-save commands from operator evidence

## Human report (verbatim, immutable)

> In run 20270101_045237 terminal.command.received for a 25KB worldproject script-save was logged as {'truncated': 'True', 'original_bytes': '30984', 'event': 'terminal.command.received'}; the edit succeeded and both clients reloaded, but operator phase failed with requested/no_evidence_for_requested.


## Assignment

### 2027-01-01T06:33:47.994Z — creator-authoring

Owner: creator-authoring

## Agent suggestion

### 2027-01-01T07:02:11.844Z — creator-authoring

Build evidence for issue-968b4a30abcf + issue-eb1310e3795e fixes: first request build-request-fa91076e6f03 failed before compile because config/hot-reload/packet-ledger.json was stale (packet_registry_codegen.py check); refreshed ledger check ok. Re-requested build-request-3710527ee571, attempt game-dll-20270101T064429900417Z-2c6589, published generation 1791 (build/game/generation-1791/game-g1791.dll SHA-256 4ec8c0f60c9f1f95d23235c3612ae609777888a28bd394534e2a79ae3be59f95, 6 TUs, exit 0). Postmortem embedded in .dev/build-timings/game-dll-20270101T064429900417Z-2c6589.json: total 99.309 s, compile 63.906 s, link 14.387 s, publish 0.825 s; largest cause compile, slowest TU src/network/multiplayer-tick.cpp 63.416 s (suggestion: inspect top TUs/reduce includes or split TU). Resource sidecar mean host CPU 67.74%, min available memory ~1008 MB; capacity throttled during compile. Runtime proof run in progress.

## Agent suggestion

### 2027-01-01T07:28:20.332Z — creator-authoring

Build evidence: approved request build-request-660fdd872d67, attempt game-dll-20270101T072243256054Z-9ae226 published generation 1792 (build/game/generation-1792/game-g1792.dll SHA-256 897ece2e130652be75c24383ab3ee2f0ba0319343e315eedde33c44238bd04b4), 2 TUs compiled, exit 0. Postmortem .dev/build-timings/game-dll-20270101T072243256054Z-9ae226.json: total 64.133 s, compile 31.649 s, link 11.621 s, publish 2.441 s; main observation resource pressure mean host CPU 85.35% peak 98.4%, min available memory 2374 MB; worker capacity reduced 7->2; suggestion move concurrent builds/tests off critical path or schedule off-peak. Runtime proof in progress.

## Resolution

### 2027-01-01T08:19:02.538Z — creator-authoring

Fixed: producer-bounded terminal command args + operator request-id correlation fallback + test; gen 1791 build, runtime proven gen 1793 run 20270101_081122 (25,197-byte save bounded on received/resolved, operator step evidenced). Evidence docs/evidence/luau-tdm/20270101-081122-final-integrated-tdm-acceptance.md; proof evidence-7f87f472d934.

Evidence: docs/evidence/luau-tdm/20270101-081122-final-integrated-tdm-acceptance.md (integration, proven)

## Agent suggestion

### 2027-01-01T08:19:02.566Z — creator-authoring

Fixed and runtime-proven on pinned generation 1793, run 20270101_081122. Implementation: src/devtools/terminal.cpp bounds command arguments at the producer (256-byte arg cap, 4096 total, deterministic '<omitted N bytes fnv1a64=...>' summary) for terminal.command.received/resolved; devscripts/dev_loop/operator.py falls back to the queued request_id correlation when legacy/truncated command fields lack a command name; devscripts/quality/test_agent_evidence.py adds test_truncated_long_command_evidence_keeps_correlation_stages (all 5 tests pass). Specs: docs/architecture/terminal-commands/terminal-commands.md, docs/specs/debug-logging/debug-logging.md. Build: gen 1791 request build-request-3710527ee571. Runtime: run 20270101_081122 operator step tdm_live_edit_valid sent a 25,197-byte worldproject script-save as request parallel-ccc2cacd20f948fb; both terminal.command.received and .resolved carry arguments ['script-save','tdm-luau','tdm-client','scripts/tdm-client.luau','<omitted 25128 bytes fnv1a64=9937a565e236a716>'] with command=worldproject and request_id intact; operator packet reported requested/delivered/consumed present and step evidenced; both clients loaded edited e3415588... Proof record evidence-7f87f472d934 (proven). Evidence: docs/evidence/luau-tdm/20270101-081122-final-integrated-tdm-acceptance.md.
