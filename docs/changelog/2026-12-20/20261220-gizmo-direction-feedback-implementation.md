# Gizmo direction and transform feedback

- Session ID: work-5a4cd2b05988
- Owner: codex-gizmo-implementation
- Issue: issue-59e539d742ba
- Status: source implemented, build and runtime proof blocked

# Decision record

R-MAP-EDITOR-GIZMO-01 requires a drag toward a visible axis tip to move in the positive direction. The shared ray/axis calculation used the opposite sign for its origin vector, reversing the parameter.

1. Inverting mouse Y was rejected because the error also affects other axis orientations.
2. Reversing the final transform was rejected because it would conceal the projection error and affect other consumers.
3. Correcting the axis parameter and displaying the applied signed delta was chosen to keep movement, scale and feedback aligned.

The falsifiable check is opposite real pointer drags producing matching signed transforms. Revert the projection correction and feedback changes if the pinned runtime proof disproves the behavior.

# Changes

- Corrected signed axis projection and parallel fallback.
- Added live move, scale and rotation measurement feedback.
- Added direction evidence and devscripts/scenarios/gizmo_direction_v1.json.
- Proposed the signed contract in proposal-115d35d30f44 because the shared spec was leased.

# Verification

- Scenario explanation and git diff --check passed.
- Build request build-request-4c01c58e456a remains queued with awaiting_root_dispatch. The root control endpoint timed out and the batch seal failed before a build started.
- No build generation or live visual proof exists for this change. The user must see the published generation after root dispatch succeeds.
- Recurrence recorded on issue-2791810bc8df. GUI audit deferred at user request.
