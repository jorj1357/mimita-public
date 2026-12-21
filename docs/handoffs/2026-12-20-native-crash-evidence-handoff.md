# Native crash evidence handoff

## Identity

Agent native-crash-capture, issue issue-7508a39c4d54, checkout C:\mimita-v9.
Rule R-CRASH-EVIDENCE-01 in docs/specs/debug-logging/debug-logging.md.
Parent owns GUI and Python incident evidence.

## State

Source changes in src/debug/crash-handler.cpp and src/host/host-runtime.cpp.
The resident handler adds stack, memory, recent operation labels and dump status
to process.crash. It preserves the exception context for the minidump and uses
bounded static JSON storage. Host input records exclude printable key codes
and typed text. Existing game breadcrumb labels are forwarded without their
free-form payload. Allocation location is explicitly unavailable absent direct
instrumentation. No native compile or runtime proof yet.

## Evidence and blocker

git diff --check passed. Existing run 20261220_055709 client-01 gen1416
recorded 19572 std::bad_alloc failures without a dump. The final cause was
unknown. Build request build-request-4015da547e0b is proposed and blocked by
build-request-4c01c58e456a, attempt
game-dll-20261220T165644009961Z-795185. Its timing journal was still advancing
at 17:27Z. Do not start a second build. Source changed after request creation,
so re-evaluate the request fingerprint before submitting.

## Next actions

1. Read AGENTS.md, docs/ROUTER.md and the linked issue. Sync coordination and
   inspect the active build's terminal event and postmortem.
2. Re-evaluate request approval through agent-coord.py after the build clears.
   Use the approved root dev-loop path and ensure the resident EXE is rebuilt.
   Do not invoke a compiler directly or use owner-only build seals.
3. Launch a pinned isolated run through the root dev-loop. Exercise
   crash_test CONFIRM on that run only. Inspect process.crash, report and
   minidump, stack, memory, recent operations and GUI explanation. Verify
   original fault context, input privacy, normal shutdown and missing dump.
4. Record build identity, run ID, journal and artifact paths. Keep issue open
   until all five acceptance points have runtime proof.

## Ownership and limits

Native files above are complete at source level, GUI and incident helper belong
to parent. No external termination can guarantee in-process evidence. Catch
sites cannot recover the original allocation site after unwinding. No cache
quarantine was performed. The active build is owned by codex-gizmo-implementation.
