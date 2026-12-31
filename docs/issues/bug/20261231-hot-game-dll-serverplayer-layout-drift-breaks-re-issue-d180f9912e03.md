# issue-d180f9912e03: Hot game-DLL ServerPlayer layout drift breaks reliable event sessions until cold EXE rebuild

## Human report (verbatim, immutable)

> Two-client run 20261231_072414: client-02 logged 879 network.reliable.session-mismatch events (expected_session 3248488448, actual per event e.g. 3247555212) and received no map.geometry.snapshot after revision 3; build 1735 runs had 0 mismatches while generation 1747+ had 46+.


## Agent suggestion

### 2026-12-31T08:04:58.676Z — game-authoring

Resolved for the proof run: cold EXE batch attempt exe-build-20261231T023924-4be4f2e7 published artifact 2026-12-31T07-40-12.041170Z (SHA D0284707...) and rebuilt host_host-server-session-events.o with current ServerPlayer layout; game DLL generation 1752 published after precedence fix. Two-client run 20261231_080134 (Luau region) and 20261231_080347 (ladder late join) both show 0 network.reliable.session-mismatch and both clients apply config revisions [3,4,5]. Remaining risk: dev-loop still classifies game headers such as movement-types.h as game-only even when cold host sources include them, so a future layout change can drift again without a cold rebuild.
