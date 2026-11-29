# Playtest report captured as agent brain issues

- Timestamp: `2026-11-29T17:30:00Z`
- Agent: `issue-intake`
- User context: `ctx-ca87f99c19c6` (full report preserved verbatim and linked to related issues)
- Result: recorded the user's playtest report, created new issues for distinct gaps, and appended the relevant observations to existing issue threads. No implementation, build, or runtime validation was performed.

## New issues

- `issue-73dd62d8fcae`: NPC spawn volleys, wall trapping and jitter; appended the Juggernaut Horde standing still, delayed movement, capsule/body jitter, wall/out-of-world trapping, circle walking, both teams, and 100-NPC workload details. Added current repro/evidence limits to issue context.
- `issue-75ec0a36e872`: NPC avatar body selection mismatches clothing textures.
- `issue-e1bed8c25516`: open the inventory through an in-game command.
- `issue-3316a95380a2`: console text input leaks bound keys such as F into gameplay.
- `issue-7451c3a8f6bb`: reconcile client-visible hits and server-authoritative damage.
- `issue-7869c134f6ba`: long-distance decal flicker.

## Existing issue threads updated

- `issue-2d4032ac8044`: appended the request for smooth NPC arm aiming tied to target direction.
- `issue-ba939787ffa3`: appended GLB material selection, editable properties, and numbered editor gizmo/tool requests.
- `issue-60e46e12db9b`: appended Vehicle Free Play/RL Arena controller/vehicle observations and the small FOV concern.
- `issue-41547751ca1c`: appended wheel bounce, friction, settling and FOV expectations.
- `issue-a4958b2df5e5`: appended the user's wheel support/jitter/settling requirement.
- `issue-2ba48bb85d4a`: appended ball impacts rubberbanding and ball jitter observations.
- `issue-bddc51d31e8b`: appended the user's damage mismatch report.
- `issue-5534074d9309`: appended the request to work on distributed data storage and the 100-NPC/Horde target.

## Evidence and limits

The report is preserved verbatim in the shared brain as context `ctx-ca87f99c19c6` and linked to the issues above. User observations are recorded as observations; suspected performance/culling and procedural-animation causes remain unverified. The report did not identify exact run/build/process/journal IDs, so those are explicitly marked unknown. No issue was marked behavior-complete.
