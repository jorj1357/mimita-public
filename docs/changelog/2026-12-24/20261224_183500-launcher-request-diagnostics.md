# Launcher request diagnostics

- Session: codex-timeout-trace
- Issue: issue-80dfb9ab9c5c
- Context: codex-timeout-trace-user-20261224
- Status: Diagnostic entry point and focused tests complete. Host reachability remains unresolved.

# Decision record

- Problem and evidence. The watchdog reported a healthy 2.5 ms probe while the command environment timed out at TCP connect after approximately 2 seconds.
- Alternatives. Increasing timeouts cannot establish connectivity. Starting another daemon risks duplicate ownership. Bypassing the root build path loses approval enforcement.
- Chosen option. Reuse the watchdog health probe and delegate once to the approved dev-loop CLI.
- Why. This identifies the failing phase and keeps build authority in one place.
- Falsifiable check. Probe-only never dispatches; an approved request is forwarded once to the canonical CLI.
- Specification: docs/specs/dev-loop/dashboard.md.

# Evidence

- Two focused tests passed and Python compilation passed.
- The local probe timed out during connect while the watchdog reported healthy.
- Model-specific causation is unverified. No launcher build was requested in this session.
