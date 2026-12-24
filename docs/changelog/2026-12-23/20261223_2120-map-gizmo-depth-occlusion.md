# Independent map gizmo depth occlusion

## Decision record

- Problem and evidence. Map object overlays and filled gizmos used different depth policies. The user requested a gizmo-only option to keep handles visible through world geometry. Context `ctx-dc6b42b6b1b4`.
- Options considered. Global X-ray changes every overlay. Changing map object depth also changes outlines. Both have a wider effect than requested.
- Choice. Add `gizmos.map_transform.depth_occlusion` to the local visibility config. Default it to false. Route map gizmo fills and rotation lines through the same depth choice. Preserve global X-ray precedence.
- Falsifiable check. Place a gizmo behind an opaque block. With the setting false the handles remain visible. With it true the block hides them when global X-ray is off. A separate map outline retains its depth policy.
- Specification. `docs/specs/visuals/visuals.md`, `R-OVERLAY-VISIBILITY-01`.

## Evidence and limitations

- JSON configuration parses successfully.
- First build `game-dll-20261223T201515283655Z-5b5aa8` failed on a missing include, which was added.
- Retry `game-dll-20261223T201749908876Z-109854` compiled 13 translation units and reused 779. It timed out after 3605.739 seconds during linking and did not publish. Generation 1536 remains published.
- Postmortem `.dev/build-timings/game-dll-20261223T201749908876Z-109854.json`. Linker PID 20000 showed zero CPU and I/O in 1139 sampled link-phase records. The cause remains unconfirmed. Tracked in `issue-a1ae485b0002`.
- Runtime and visual proof remain open. A shared build was active at the final check, so no additional build was started.
- The shared map editor file also contains unrelated changes made during this session. Those changes were preserved.

## Review

Specification and Behavior Review v1, `docs/skills/spec-behavior-review-v1.md`. Source and configuration match the requested policy. Runtime acceptance remains open pending a successful publish and visual check.
