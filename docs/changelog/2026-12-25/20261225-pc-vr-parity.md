# Seamless PC VR parity goal

- Session ID: work-2a02129c2fc4
- Owner: quest-vr-parity
- Context: ctx-93e866d5e54c
- Goal: issue-8109043933b1
- Status: Draft and investigation handoff. No implementation or headset proof.

# Decision record

- Problem and evidence: The existing PC VR issue covers stereo presentation and input. The user wants the complete supported desktop experience to work on launch, including debugging.
- Options considered: A stereo-only acceptance was rejected because it leaves workflows inaccessible. A separate VR game implementation was rejected because it duplicates action and feature owners.
- Chosen option: Add a full parity goal linked to the existing presentation and input issues. Update the draft and agent prompt.
- Why this option: The goal remains measurable per desktop capability while the existing work stays reusable.
- Falsifiable check: Launch with a ready runtime and compare every supported desktop capability with a physical VR run, including creator and debug workflows.
- Specification decision: docs/specs/vr/pc-vr-openxr.md, R-VR-PC-01 and Decision log.

# Review and validation

- Source/spec review only. The proposed events and startup policy need owner review.
- The coordinator reports the goal ready for investigation with five ordered tasks. Readiness is not runtime proof.
- No engine or configuration changes and no build or hardware test.

# Exact changes

The diffs quote prior and new text with line ranges. New issue text is quoted
below. Issue suggestions are append-only and managed by the coordinator.

## docs/specs/vr/pc-vr-openxr.md

````diff
--- docs/specs/vr/pc-vr-openxr.md before
+++ docs/specs/vr/pc-vr-openxr.md after
@@ -4,17 +4,19 @@
 
 ## Purpose and scope
 
-MiMITA on Windows can enter and leave immersive PC VR through a compatible
-OpenXR runtime and Quest Link. The same game, simulation, settings and action
-owners serve desktop and VR. Head motion controls the stereo view, each hand
+Launching MiMITA on Windows opens an immersive PC VR session automatically
+when a compatible OpenXR runtime and headset are ready. The user can play,
+create, configure, inspect and debug every capability available in the
+corresponding desktop build. Head motion controls the stereo view, each hand
 has an independent pose, and controller controls can be rebound in settings.
+The same game, simulation, settings and action owners serve both presentations.
 Standalone Android packaging is a separate target.
 
 Tracking and presentation do not grant authority over server simulation.
 The desktop path must remain usable without a runtime or connected headset.
 The existing input contract is in `docs/specs/input/input-router.md`.
-Tracking issue: `issue-c5d14c0342a9`. Shared input issue:
-`issue-22e043046cd0`.
+Full parity goal: `issue-8109043933b1`. Presentation and input work:
+`issue-c5d14c0342a9`. Shared input issue: `issue-22e043046cd0`.
 
 ## Evidence contract
 
@@ -92,11 +94,16 @@
 
 ## Session and presentation
 
-The terminal accepts `vr 1` to request entry and `vr 0` to request exit.
-Repeated requests for the current state are harmless. Report the current state
-and a specific reason when entry fails. The desktop remains usable after any
-failure or exit. No headset, no runtime, unsupported graphics binding and
-session loss are distinct outcomes.
+Normal launch requires no terminal command or ADB action. In automatic mode,
+try VR when the runtime and headset are ready. When VR is unavailable, start
+the desktop experience and show a concise reason. Preserve a user preference
+to launch desktop only. Do not repeatedly prompt or enter VR after a failure
+without a deliberate retry. The terminal also accepts `vr 1` to request entry
+and `vr 0` to request exit for diagnosis and manual control. Repeated requests
+for the current state are harmless. No headset, no runtime, unsupported graphics
+binding and session loss are distinct outcomes. The desktop remains usable after
+any failure or exit. The exact startup preference and detection policy require
+owner review.
 
 The presentation owner checks runtime extensions and graphics requirements
 before creating the session. The OpenGL path requires
@@ -142,6 +149,49 @@
 Gameplay receives only actions allowed by the active context. Server input
 uses existing authoritative action and tick paths.
 
+## Desktop capability parity
+
+Use the supported Windows desktop build as the baseline. Inventory each
+user-visible capability and its owner, entry point, input, output, persistence,
+and proof scenario. Include gameplay and modes, menus and settings, chat,
+multiplayer, replay, map and entity editing, creator workspaces, live edits and
+save/load wherever the baseline supports them. Include terminal commands,
+diagnostic categories, scenario controls, logs and live reload used by developers.
+Track desktop features that are themselves incomplete separately.
+
+Every supported desktop capability must have a usable VR route with the same
+result and permissions. Reuse the existing command, GUI and action owners.
+Provide a visible VR surface for menus, text, terminal output and editor panels.
+Support controller pointing, selection, scrolling and text entry. Preserve
+physical keyboard and mouse access where available. Make file selection,
+saving and error messages usable without removing the headset. Allow an
+explicit desktop fallback for recovery and external OS dialogs. A desktop
+mirror or a single stereo scene does not establish feature parity.
+
+Maintain a capability matrix with desktop and VR paths, evidence, status,
+blockers and owner. A capability is proven only when the same scenario passes
+in both modes with matching results. Track new desktop capabilities in the
+matrix as they land. Report gaps and hardware limitations explicitly. Full
+parity requires every supported baseline row to pass or an explicit user
+decision on a limitation.
+
+## Debugging and recovery
+
+A developer can open the existing terminal in VR, read and enter commands,
+inspect the active session and input state, adjust settings, and access the
+canonical client/server journals. Use existing diagnostics and dev-loop
+controls. Preserve command permissions and server authority. Show actionable
+errors for runtime, graphics, tracking and binding failures. Provide a reliable
+way to exit VR or recover desktop control when tracking or the session is lost.
+Hot reload and live edits must retain the existing ownership and proof rules.
+
+Proposed additional events are `vr.launch.resolved` with requested mode,
+resolved mode, runtime and reason, emitted once per launch decision, and
+`vr.capability.checked` with capability ID, scenario, baseline result, VR
+result, run ID and evidence reference, emitted by the validation workflow once
+per completed case. Diagnostic events must link to the existing journal
+and owner events. A missing capability result fails parity reporting.
+
 ## Numbers and timing
 
 Proposed defaults for review are trigger press 0.55 and release 0.45.
@@ -173,8 +223,11 @@
    remapping through the shared owner. Verify focus loss and reconnect.
 4. Exercise menu and terminal context isolation, invalid configuration and
    session failure. Verify desktop launch and input with VR disabled.
-5. Attach journals, frame timing, visible observations and remaining gaps to
-   the issue. Component checks establish math and schema behavior only.
+5. Run the capability matrix against the same pinned desktop and VR build.
+   Exercise player, creator and developer workflows through their real owners.
+   Verify saved changes survive reload and commands return the same results.
+6. Attach journals, frame timing, visible observations and remaining gaps to
+   the parity issue. Component checks establish math and schema behavior only.
 
 ## History and open decisions
 
@@ -204,3 +257,12 @@
 Reference the Khronos OpenXR specification at
 https://registry.khronos.org/OpenXR/specs/1.1/html/xrspec.html for action
 spaces, view location and graphics binding requirements.
+
+### 2026-12-25 — Seamless desktop parity
+
+The user requested launch-and-use PC VR with the full supported desktop
+experience, including debugging. Automatic entry when ready, desktop recovery,
+and a capability-by-capability parity inventory replace a stereo-only
+acceptance goal. Keep manual commands for diagnosis. Record unresolved
+hardware and interaction decisions in the issue for owner review.
+Context `ctx-93e866d5e54c`, issue `issue-8109043933b1`.
````

## docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md

````diff
--- docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md before
+++ docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md after
@@ -1,36 +1,64 @@
-# PC VR OpenXR agent prompt
+# Investigate MiMITA PC VR parity
 
-Continue `issue-c5d14c0342a9` in the shared MiMITA checkout. Read
-`AGENTS.md`, `docs/ROUTER.md`, the issue brief with `--cold` and
-`--prompt`, `docs/specs/vr/pc-vr-openxr.md`, and
-`docs/specs/input/input-router.md`. Read the binding, renderer, camera,
-cross-platform, logging and hot-reload contracts selected by the router.
-The generic input issue is `issue-22e043046cd0`.
+Continue `issue-8109043933b1` in the shared MiMITA checkout. The goal is
+simple for the user. Launch MiMITA with a ready Quest Link/OpenXR runtime and
+use everything supported by the same Windows desktop build in VR. Include
+developers and creators. A stereo scene is an early milestone.
 
-Your first task is to review and make the draft precise enough for a cold
-implementation agent. Trace the actual command registration, render thread,
-camera transforms, input sampling, binding persistence and fixed-tick action
-consumers. Record exact paths, functions and current evidence. Inspect the
-OpenXR runtime and graphics binding requirements against the target PC.
-Separate verified facts from assumptions and unresolved hardware questions.
+## Read first
 
-Refine the spec's rule IDs, event fields, timing, numeric tolerances, failure
-states and ownership. Resolve overlapping claims with the existing input
-contract. Give each proposed event its producer, trigger, rate limit, fields,
-expected counts and a falsifier. Include independent left/right grip and aim
-poses, analog trigger remapping, context priority, lost tracking, focus loss,
-reconnect, recenter, repeated entry/exit and failed startup.
+Read AGENTS.md, docs/ROUTER.md, the cold issue brief and
+`docs/specs/vr/pc-vr-openxr.md`. Read the shared input contract
+`docs/specs/input/input-router.md`, bindings spec, cross-platform program and
+matrix, terminal command architecture, logging, creator workspace, networking
+and hot-reload specs selected by the router. Review
+`issue-c5d14c0342a9` for presentation/input and
+`issue-22e043046cd0` for shared input ownership.
 
-Update the issue with ordered tasks and dependencies. Start with a minimal
-stereo scene on Quest Link, then connect the existing world and input owner,
-then settings and desktop regression. State what each task proves and what
-remains unproven. Pin executable hash, DLL generation, runtime, GPU, headset,
-profile, run ID and journals. Require visible headset observation and a real
-controller pass for VR acceptance. Record blocked hardware honestly.
+```powershell
+python devscripts/agent-coord.py issue brief issue-8109043933b1 --cold
+python devscripts/agent-coord.py issue brief issue-8109043933b1 --prompt
+```
 
-Use the root dev-loop and approved build train for any later implementation.
-Follow coordination and spec-first gates. Keep the existing desktop path
-working without a runtime. Do not change standalone Android scope here.
-Record unresolved product decisions in the spec and issue. Review the draft
-with the relevant owners before implementation. Append evidence and rejected
-approaches to the issue, then prepare the next cold handoff if work remains.
+## Investigate and refine
+
+1. Trace actual Windows launch, renderer, camera, input, UI, text, command,
+   persistence, network and debug owners. Record paths, functions, call chains,
+   current build identity and evidence. Check Quest Link and the active OpenXR
+   runtime on the target PC. ADB authorization alone does not prove PC VR.
+2. Inventory every supported desktop capability. Include modes and gameplay,
+   menus, settings, accessibility, chat, multiplayer, replay, map/entity and
+   creator editors, live edits, save/load, terminal, diagnostics, journals and
+   dev-loop workflows. Record the desktop entry point, VR path, owner, scenario,
+   evidence, status and blockers for each row. Separate incomplete desktop
+   features from supported baseline capabilities.
+3. Review the draft with the relevant owners. Define automatic startup when
+   VR is ready, a desktop-only preference, clear fallback and session recovery.
+   Investigate runtime detection and avoid repeated prompts. Keep manual
+   `vr 1` / `vr 0` available for diagnosis. Resolve open decisions about
+   graphics binding, spatial transforms, UI/text entry, hand bindings and
+   performance using evidence.
+4. Specify exact event producers, fields, triggers, rate limits, expected
+   counts and falsifiers. Correlate launch, session, view, pose and normalized
+   input events with each capability's existing owner events. Show independent
+   hands, remapping, focus loss, recenter and recovery. Define how developers
+   open the terminal, read logs, inspect state and use existing debug controls
+   while wearing the headset.
+5. Update the issue with ordered tasks, dependencies, acceptance, risks and
+   proof links. Begin with launch and stereo, then input and UI, then feature
+   inventory and paired parity scenarios. Keep every unproven row open.
+   Add explicit decisions for any platform limitation.
+
+## Proof and completion
+
+Use the root dev-loop and approved build process for later implementation.
+Pin executable hash, game generation, runtime, GPU, headset, profile, run IDs
+and client/server journals. Compare the same scenario in desktop and VR.
+Require physical headset observation and real controller tests. Exercise
+text entry, settings persistence, editing and save/reload, multiplayer and
+debug workflows. Verify desktop launch without a headset and safe recovery.
+
+A passing build, ADB connection, desktop mirror or synthetic test cannot close
+the parity issue. Document blocked hardware and untested rows. No engine edits
+are needed for the investigation and spec refinement phase. Follow spec-first
+and coordination gates before implementation.
````

## docs/issues/capability/20261225-seamless-pc-vr-launch-and-full-supported-desktop-issue-8109043933b1.md:1-12

No prior text. Added

````text
# issue-8109043933b1: Seamless PC VR launch and full supported desktop feature parity

## Human report (verbatim, immutable)

> just launch miimta = it works


## Agent suggestion

### 2026-12-25T23:08:46.075Z — quest-vr-parity

Investigation prompt: docs/handoffs/2026-12-25-pc-vr-openxr-agent-prompt.md. Draft target: docs/specs/vr/pc-vr-openxr.md R-VR-PC-01. Start with a supported desktop capability inventory and trace each VR route. Automatic launch when runtime/headset ready, desktop preference and recovery, spatial input, menus/text, creation, multiplayer and developer diagnostics all require paired evidence. Proposed launch and capability events supplement the existing owner events. Presentation/input dependency: issue-c5d14c0342a9. Shared input dependency: issue-22e043046cd0. Keep the issue open until every supported baseline row is proven or the user explicitly accepts a limitation.
````

## docs/issues/capability/20261225-pc-vr-presentation-and-bindable-openxr-input-for-issue-c5d14c0342a9.md:16-18

Added by coordinator

````text
### 2026-12-25T23:07:41.206Z — quest-vr-parity

Scope update from ctx-93e866d5e54c: the end goal is seamless launch and complete supported Windows desktop capability parity in PC VR, including creation, settings, multiplayer, terminal, diagnostics and live debugging. The prior stereo/input milestone is only a first slice. Use docs/specs/vr/pc-vr-openxr.md and the updated cold prompt. Require a baseline-to-VR capability matrix, automatic entry when ready, clear fallback and per-capability paired evidence. No full completion claim while supported rows remain unproven.
````

## docs/issues/capability/20261225-pc-vr-presentation-and-bindable-openxr-input-for-issue-c5d14c0342a9.md:22-24

Added by coordinator

````text
### 2026-12-25T23:08:46.302Z — quest-vr-parity

The complete seamless desktop parity goal is tracked by parent issue-8109043933b1. This issue remains the presentation and spatial input dependency. The parent adds automatic launch, full creator/player/developer workflow inventory and paired evidence.
````

## docs/issues/capability/20261204-goal-make-cross-platform-mimita-support-work-as--issue-7630cc571a8f.md:162-164

Added by coordinator

````text
### 2026-12-25T23:09:07.567Z — quest-vr-parity

PC VR full desktop parity is tracked in issue-8109043933b1. It links the existing input and presentation work and adds seamless launch plus paired player, creator and developer capability proof.
````

The changelog is new. Structured issue fields and task dependencies are stored in the coordination brain.
