# Record manual publishing and release-ready notification direction

- Session work-8cc2240498ed
- Scope documentation and planning

## Decision record

The user wants to publish from their PC and see each release step in Dev Loop.
They also want faster release detection later. A dedicated builder was rejected
because the user intends to build on their own PC. Immediate automatic publishing
was deferred until the manual flow is proven.

The distribution spec records a manual release panel and a future release-ready
notification service. The check is that a later implementation can trace one
authorized pushed commit through publication and that clients only act on a
verified published release. No production authority was granted.

## Evidence

- User context `ctx-cac248882579` and issue `issue-0bff776475f1`.
- No code, signing keys, credentials or releases were changed.
