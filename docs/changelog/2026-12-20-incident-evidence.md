# Automatic incident evidence

## Decision record

Problem and evidence: The map editor incident recorded 19,572 render failures
with std::bad_alloc, but the exit report retained only ordinary final events.
The actual termination cause and allocation site remain unknown.

Options considered: Rely on native crash dumps alone, which misses caught
exceptions and forced exits. Scan the entire journal on every exit, which can
delay shutdown on large journals. Use a bounded scan in the exit-report owner.

Chosen option: Attach the latest failure and recovery state to watcher reports
and daemon exit events. Preserve the observed reason and leave causality unknown
when the evidence only establishes a preceding symptom. The spec decision is in
docs/specs/dev-loop/delivery-reliability.md, R-DEVLOOP-EXIT-REPORT-01.

Falsifiable check: A failure followed by ordinary events appears in the exit
report. A later recovery marks it recovered. Missing journals do not prevent
reporting and the scan stays within its byte budget.

## Evidence

The focused incident tests and dev-loop reliability/watch tests passed.
The existing incident journal yielded std::bad_alloc and count 19572.
Python compilation passed. No game binary was changed or built. The running
watcher and daemon have not been restarted for a live verification.

## Limits

Native crash dumps remain best effort. This change does not identify the
original allocation site, explain external process termination, or capture
a throw-site stack for caught exceptions.
