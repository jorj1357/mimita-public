# Native crash evidence

## Decision record

Problem and evidence: The map editor incident recorded repeated std::bad_alloc
without an allocation site or dump. The existing resident handler already
walks the fault context and writes a minidump for unhandled exceptions.

Options considered: A game-DLL-only handler can disappear on reload. A dump-only
approach misses caught errors and external termination. Extend the resident
handler and existing log bridge to retain bounded evidence.

Decision: R-CRASH-EVIDENCE-01 in docs/specs/debug-logging/debug-logging.md
records stack, memory, recent operation labels and dump outcomes in process.crash.
Resident input records exclude printable keys and text. Game breadcrumb labels
are forwarded without their free-form payload.

Falsifiable check: A pinned controlled native crash produces the report,
minidump and journal fields, with original fault context preserved and no typed
text. Missing evidence is explicit for external termination.

## Evidence

Source review and git diff --check passed. Build request
build-request-4015da547e0b remains proposed because build-request-4c01c58e456a
is marked building. No compile or runtime proof has been obtained. The
allocation location remains unavailable without direct allocation-site capture.
The existing crash ring records sampled instrumented operation labels.
