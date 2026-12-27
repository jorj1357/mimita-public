# Quest live graphics diagnosis

- Session ID: work-5f559b4975cf
- Owner: quest-live-diagnosis
- Issue: issue-8109043933b1
- Status: Investigation only. No source changes, builds, or game restarts.

# Decision record

- Problem and evidence: In user-owned run `20261226_214842`, `vr 1` requested entry but the headset displayed nothing. Client journal sequences 14 and 4074 report `vr.session.failed`, stage `graphics_requirements`, reason `opengl_version_unsupported`. The launch resolved to desktop.
- Options considered: Reinstalling or changing runtimes lacks evidence because Oculus OpenXR responded to the diagnostic query. Restarting the live game would disrupt the user's session and is unnecessary for diagnosis.
- Chosen option: Query OpenXR graphics requirements independently without creating a session, then inspect the existing version check and window hints.
- Why: The query returned minimum OpenGL 4.0 and maximum tested 4.6. `src/renderer/renderer.cpp:58` requests 3.3; `src/host/vr-openxr.cpp:973` rejects versions outside that range. The actual live context version was not logged, so the exact rejected comparison remains unconfirmed.
- Falsifiable check: Log actual GL version and runtime min/max at the graphics requirements check. A matching rebuilt run should pass that check with a compatible context or report the measured mismatch.

# Evidence

- Journal `logs/2026-12-26/20261226_214842/client-01/events.jsonl`, PID 12452, EXE SHA-256 `006e0efbe08ab1a296edf948ced331eeb6c0a892a041538168e728799fadc7f5`.
- Active OpenXR runtime registry points to Meta Oculus. The independent query created and destroyed an instance successfully and did not create a session.
- Khronos documents that versions above the maximum tested version may still work. The current upper-bound rejection requires review. The failure fields do not include actual or required versions.
- Windows lists Quest 3S Bluetooth devices and Meta virtual audio/display devices. These do not independently establish an active immersive Link session.
