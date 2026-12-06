# issue-0767dde510b1: Interpolate moving-object transforms without snapping

## Human report (verbatim, immutable)

> as well as smooth, interpolation for moving objects like the paload cart, no snappingn no jittering needs to be smooth


## Deferred

### 2026-11-21T15:28:43.138Z — payload-arcade-collision-fix

Reason: Queued follow-up after the active Payload Arcade collision repairs and runtime proof attempt; retain as a claimable issue for subsequent work.
Until: (not set)

## Agent suggestion

### 2026-12-06T17:42:09.763Z — payload-cart-contact-probe

Cross-link: the cart contact/stuck report is issue-2debbc25f833. New evidence for this interpolation issue from run 20261206_170635 (generation 1065): physical entity state broadcasts at 30 Hz (src/network/physical-entity-replication.cpp:196-202) but the client interpolation window is computed from the previous window, not the inter-packet interval (src/network/multiplayer-physical-entities.cpp:524-528 span = clamp(renderPoseEndMs - renderPoseStartMs, 20, 100)), so the window stays at 20 ms while poses arrive every 33.3 ms. Each cycle lerps at 1.67x speed for 20 ms, extrapolates for 13.3 ms, then resets on the next pose; a late packet extrapolates up to 250 ms (physical-entity.cpp:2024-2035) and then snaps. Also the pose actors collide with is not the drawn pose: the primary solver bakes entity.transform (physical-entity.cpp:3067-3116) while the legacy sweep uses physicalEntityRenderTransform (physics-collision-glb-sweep-slide.cpp:283-292). Measured test: sample physicalEntityRenderTransform per frame at 240 FPS against the 30 Hz transform while the cart advances at constant route speed; per-frame delta should be uniform within 10 percent.
