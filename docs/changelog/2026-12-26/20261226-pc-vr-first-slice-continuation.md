# PC VR first-slice continuation handoff

- Session ID: work-f08471827cae
- Owner: quest-vr-continuation
- Issue: issue-8109043933b1
- Contexts: ctx-983bf4554426
- Status: Documentation handoff created. No code, build or headset test performed.

# Decision record

## Change: Preserve the first-slice evidence and continuation instructions

- Problem and observed evidence: the previous agent reported a working resident OpenXR slice and exhausted its context. The issue still has both completion gates open and the historical runs prove desktop fallback only.
- Options considered: repeating the entire report in chat would lose durable ownership and next steps. Marking the issue complete would misrepresent missing headset and parity proof.
- Chosen option: add a cold-start handoff linked to the existing issue, specification and historical evidence.
- Why: the next agent can resume from the current task state without repeating the investigation or overstating proof.
- Falsifiable check: the handoff identifies the issue, nine open tasks, historical artifact and run identities, missing physical proof and the separate completion gates.
- Specification: docs/specs/vr/pc-vr-openxr.md

# Validation

- Reviewed issue state and predecessor changelog. No build or physical headset validation was performed.

# Changed files

## docs/handoffs/2026-12-26-pc-vr-first-slice-continuation.md

Previously absent. Added the following text verbatim.

````markdown
# MiMITA PC VR continuation

## Start here

Continue `issue-8109043933b1` in `C:\mimita-v9`. The previous agent completed a specification correction and a first resident OpenXR slice. Full VR parity is unfinished. Do not restart the design from scratch or close the issue based on the build.

Read `docs/ROUTER.md` and its selected documents, then `docs/specs/vr/pc-vr-openxr.md`, `docs/specs/vr/pc-vr-capability-matrix.md`, and `docs/changelog/2026-12-26/20261226-pc-vr-openxr-spec-first-slice.md`. Read the current issue with `python devscripts/agent-coord.py issue brief issue-8109043933b1 --cold`. Follow the repository coordination and build gates in `AGENTS.md`.

## User goal

Plug a supported VR headset into the PC and launch MiMITA normally. With a working runtime, enter VR seamlessly. `vr status` explains the actual mode, headset/runtime and session state, and failures. `vr 1` enters VR and `vr 0` returns to desktop. Provide an in-headset way to open the console, enter commands and exit VR. Keep the PC view visible and allow PC controls while VR is active. Desktop operation and recovery must remain usable when the headset is absent or lost.

The end goal includes supported desktop gameplay, menus, settings, creator/editor workflows, multiplayer, terminal, logs and live debugging in VR. Physical head and hand poses, aiming, trigger actions and sticks feed the shared action/binding system. Remapping and keyboard/mouse support remain available. Treat OS dialogs or a trip back to desktop as gaps unless the user explicitly accepts them.

## Evidence boundary

The predecessor reported EXE `2026-12-26T03:38:38.587791Z`, SHA-256 `5bba56f3d08bdf662ec2b2f77bbea14029adc1bac06bb20050c028f2d57cf7cc`, game generation `1598`. These are historical identities. Pin and verify current artifacts before testing.

- `logs/2026-12-26/20261226_033939`: no-HMD auto launch produced `vr.session.failed` at `system_get`, `xr_result=-35`, `reason=hmd_unavailable`, then one `vr.launch.resolved` for desktop at 391.96 ms.
- `logs/2026-12-26/20261226_033640`: `vr.bridge.init` accepted capability 30 with size 56. Desktop preference persisted; manual `vr 1` failed without a session transition.
- `logs/2026-12-26/20261226_033727`: desktop preference relaunched without a session failure; preference was reset to auto.
- Build attempt `game-dll-20261226T033100865538Z-74eded` has its postmortem in `.dev/build-timings/`. A successful build and these runs prove the limited paths above. They provide no physical headset, world stereo, controller, UI or parity proof.

The issue currently reports both `gate1_passed=false` and `gate2_recorded=false`. Check live state again. Gate 1 requires the technical evidence and review in the issue. Gate 2 requires a separately recorded human headset review. Neither is satisfied by a build or simulated events.

## Source state and next work

The first slice includes `src/host/vr-openxr.*`, `src/host/abi/vr-capability.h`, `src/game/vr-bridge-module.*`, `src/terminal/vr-commands.cpp`, `config/vr.json` and the OpenXR loader under `external/openxr/`. The host owns the resident OpenXR session across game reloads. The current eye images are placeholder clears. Inspect `xrEndFrame` results and distinguish image preparation from successful submission before using a submission event as proof. Catalog `vr.bridge.init` or remove it if it is purely temporary.

The issue's ordered tasks remain open. Check ownership and claim only work you can continue.

1. `task-vr-01-baseline-matrix` — reconcile the desktop capability inventory with actual owners and all `CAP-*` rows. Keep incomplete desktop features in `INC-*`. The coordinator's last next action was to claim this task.
2. `task-vr-02-openxr-launch-session` — verify the first slice against the current tree, launch modes, persistence, failure and recovery. Physical session proof is outstanding.
3. `task-vr-03-stereo-lifecycle` — replace clear frames with the real world and UI render path. Use runtime view poses and projections, one simulation/UI update per frame, runtime `shouldRender` from `xrWaitFrame`, and correct zero-layer `xrEndFrame` and focus/loss/reload behavior. Verify successful submission and actual headset imagery.
4. `task-vr-04-shared-vr-input-bindings` — route controller poses, aim, trigger and sticks through shared actions and `config/input/binds.json`. Trace hard-coded GLFW consumers and migrate them without breaking desktop inputs. Prove remapping and independent hands.
5. `task-vr-05-vr-ui-text` — implement pointer hit testing, click, text entry, on-screen keyboard, console access and VR exit. Verify the PC mirror and concurrent PC controls while VR is running.
6. `task-vr-06-gameplay-social-multiplayer` — exercise paired desktop/VR gameplay, modes, chat and multiplayer.
7. `task-vr-07-creator-editor-persistence` — exercise editing, file selection, saving and reopening in VR. Track any desktop-only workflows.
8. `task-vr-08-debug-logs-hotreload` — prove in-headset commands, logs, diagnostics, live debugging and safe hot reload.
9. `task-vr-09-paired-proof-gates` — validate every supported capability against paired runs, with pinned identities, event references and explicit unresolved rows. Record technical and human reviews separately.

## Proof and operating notes

Use the spec's existing-versus-proposed event tables. For each event, establish the real producer, trigger, fields, rate, count and falsifier. Look for device/runtime identity and available display properties, session transitions, successful frame submissions, independently tracked hands, action mapping, UI selection/text and command results. Use bounded counters and sampled diagnostics for high-rate frames; do not emit a journal line every tick. Record missing runtime properties as unavailable. Include frame timing, refresh rate, GPU and baseline when assessing proposed performance targets.

Pin EXE hash, game generation, run IDs and journal paths for every proof. A clear frame, input sample or desktop fallback alone cannot prove world rendering, aiming or headset usability. Exercise actual behavior and record failures and recovery. If no physical headset is available, continue independently verifiable work and leave hardware proof explicitly blocked. Do not claim human acceptance on the user's behalf.

Use the root dev-loop and approved build protocol. Queue compiler-input change notes before saves, coordinate file edits, use the shared build train where applicable, and inspect each build postmortem. Preserve other agents' and the user's processes and edits. Record attempts and proof in the existing issue. Keep the issue open until the applicable gates are satisfied.
````
