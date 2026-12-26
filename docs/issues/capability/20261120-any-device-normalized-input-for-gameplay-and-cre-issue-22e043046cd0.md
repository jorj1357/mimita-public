# issue-22e043046cd0: Any-device normalized input for gameplay and creator tools

## Human report (verbatim, immutable)

> any device supported, any input like  pc controller or mobile or tv remote etc


## Assignment

### 2026-11-20T14:56:02.478Z — context-bus

Owner: context-bus

## Agent suggestion

### 2026-12-07T20:20:16.237Z — controller-input-spec

2026-12-07 proposal: extend docs/specs/input/input-router.md with draft rule R-INPUT-GAMEPAD-SHOOTER-01. Default layout maps left stick to omnidirectional move; right stick to editable look with deadzone, curve/ramping, signed sensitivity multipliers (1.0 baseline; negative reverses); L2 aim, R2 fire, L1/R1 weapon cycle; Cross jump, Square dash, Circle down_dash, Triangle freeze, R3 crouch; D-pad Up terminal and Left pause. Uncertain look curve, double-tap dash, spare bindings, storage/UI, and controller typing remain explicit open decisions. Existing GamepadInput is vehicle-focused, so no implementation/runtime claim is made. Proposed next check: owner review of action/context routing and visible TDM acceptance events before Phase 1.

## Agent suggestion

### 2026-12-07T21:13:01.112Z — controller-regression-plan

2026-12-07 regression proposal: add one versioned controller/input conformance suite reused by each device adapter, with shared cases for neutral/deadzone, range/curve, signed sensitivity/ADS, button edges/triggers, focus/disconnect/reconnect, context isolation, remap/invalid config, and fixed-tick replay. Route changes to required suites by affected area; require control/reference coverage checks for binding or consumer changes. Use pure tests only for normalization math/schema, adapter tests for mapping, then a visible pinned dev-loop TDM run and a real-controller pass for physical mapping/feel/UI. Current gamepad_virtual/setVirtualState is vehicle-shaped and must not be presented as shooter proof. Keep proposed/component/adapter/runtime/human-reviewed status distinct; pin run evidence to build, generation, device, profile, mode, journal. Implementation/test artifacts remain proposed, no controller feature is currently proven.

## Agent suggestion

### 2026-12-25T22:33:37.417Z — quest-vr-spec

PC VR presentation and pose transport are tracked in issue-c5d14c0342a9. Reuse the shared InputRouter and bind contract; the new issue covers OpenXR session, stereo views, independent hand poses and remappable controls. Generic input ownership remains here.
