# Quest VR graphics context and live launch

- Session ID: work-737e8229b037
- Owner: quest-vr-graphics-fix
- Issue: issue-8109043933b1
- Status: Resident EXE published and launched. Headset proof blocked by Link bandwidth.

# Decision record

## Change: Request a compatible context and report runtime requirements

- Problem and evidence: User run 20261226_214842 failed before session creation at graphics_requirements/opengl_version_unsupported. A separate OpenXR query returned minimum 4.0 and maximum tested 4.6. The live context version was not logged.
- Options considered: Switching runtimes lacked evidence because Oculus responded. Rejecting all versions above the tested maximum could reject compatible drivers. Removing the check entirely would allow a below-minimum context.
- Chosen option: Request OpenGL 4.0 first, retain 3.3 desktop fallback, check the actual context against the runtime minimum and log the tested maximum as advisory.
- Why: Preserves desktop support while allowing compatible OpenXR sessions and exposing the measured reason for failure. The spec decision is in docs/specs/vr/pc-vr-openxr.md under R-VR-PC-01.
- Falsifiable check: With active Link, vr.graphics.checked must report a valid context meeting the runtime minimum, followed by a running session and successful stereo world submissions. Physical imagery and controls still require human observation.

## Change: Restore shared buildability

- Problem and evidence: Shared game build 5238f0 failed on engine-tick-render.cpp:917 because Player has no member nodes.
- Options considered: Leaving the error prevents integration. Removing the field loses diagnostic information.
- Chosen option: Use the existing geometry accessor for the node count. The change is limited to the diagnostic.
- Falsifiable check: The rendering translation unit compiles and the diagnostic reports the geometry node count.

# Validation

- EXE 2026-12-26T22:15:58.015468Z, SHA-256 027a0c4e6c0bcfcdc7b05c6bd6b6a8d51156d7ce264d971fe650174abdbaff2f. Build timing: build/build-timing.json, 103.495 s total, 18 compiled, 71 skipped. Both VR resident source files compiled and EXE linked. The optional presentation DLL phase failed; published game generation 1614 remained in use.
- User-visible launch 20261226_221823_01. Journal logs/2026-12-26/20261226_221823_01/client-01/events.jsonl: seq 14 and 5098 report system_get / XR_ERROR_FORM_FACTOR_UNAVAILABLE. vr 1 completed as a command, with session failure afterward. No graphics check or stereo submission was reached.
- Meta Horizon Link's visible USB test reported low bandwidth, 291 Mbps, USB 2. Connect via a USB 3 data port/cable or activate Air Link, then retry vr 1. No physical stereo or input proof exists yet. The launched game was left running for the user.

# Changed files

The following diffs quote the changes made in this session. Other pre-existing edits are preserved.

## docs/specs/vr/pc-vr-openxr.md, lines 83 and 716

```diff
--- a/docs/specs/vr/pc-vr-openxr.md
+++ b/docs/specs/vr/pc-vr-openxr.md
@@ -79,6 +79,16 @@
 or GL call is made from a worker thread. The desktop GLFW window and its GL
 context remain owned by `renderer.cpp`; creating XR graphics-bound resources
 happens only after `renderDeviceAcquire` has made that context current.
+
+On Windows the renderer requests an OpenGL 4.0 core context first and
+falls back to 3.3 for desktop use if creation fails. The XR owner checks the
+actual current context against the runtime minimum. The reported maximum is
+the highest tested version, so a newer compatible context is attempted with
+a diagnostic flag. Log actual, minimum and maximum-tested versions once per
+probe as `vr.graphics.checked`. Invalid or below-minimum contexts fall back
+to desktop with a graphics failure. Session creation remains authoritative
+for compatibility.
+
 
 The OpenXR loader is a vendored dependency (`external/openxr/`) loaded by the
 resident owner. The runtime is selected by the OpenXR loader from the registry,
@@ -701,3 +711,14 @@
   `vr.session.failed` with `repeat_count=2`, no `vr.session.changed`, and no
   extra `vr.launch.resolved`. No stereo view, controller, UI or parity proof was
   obtained because no headset was available.
+
+
+### 2026-12-26 — OpenGL graphics requirements on Quest Link
+
+Decision under R-VR-PC-01. Live run `20261226_214842` failed at
+`graphics_requirements`. A separate Oculus OpenXR query returned minimum 4.0
+and maximum tested 4.6. Request 4.0 with a 3.3 desktop fallback, record the
+actual context and runtime versions, and allow a newer version to be tried.
+The OpenXR maximum describes tested support. Verify with a pinned headset run
+and successful session creation and stereo submission. Issue
+`issue-8109043933b1`.
```

The existing reference was also corrected at line 94.

```diff
-`xrGetOpenXRGraphicsRequirementsKHR`
+`xrGetOpenGLGraphicsRequirementsKHR`
```

## docs/specs/debug-logging/debug-logging.md, line 2595

Previously absent, added the following text.

```text
2026-12-26 graphics probe addition (R-VR-PC-01): `vr.graphics.checked`
once per successful OpenXR graphics-requirements query, with `actual_gl`,
`minimum_gl`, `maximum_tested_gl`, `valid_version`, `meets_minimum` and
`newer_than_tested`. A newer-than-tested version is attempted; an invalid
or below-minimum context produces `vr.session.failed`.
```

## src/renderer/renderer.cpp, lines 58–83

```diff
-    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
-    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
+    // R-VR-PC-01: Prefer a context meeting current OpenXR minimum requirements.
+    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
+    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
@@
     window = glfwCreateWindow(w, h, title, nullptr, nullptr);
+    if (!window) {
+        // Retain desktop support on systems without an OpenGL 4 context.
+        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
+        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
+        window = glfwCreateWindow(w, h, title, nullptr, nullptr);
+    }
```

## src/host/vr-openxr.cpp, lines 969–990

```diff
+        // R-VR-PC-01: Check the current context against the runtime minimum.
```

```diff
--- a/src/host/vr-openxr.cpp
+++ b/src/host/vr-openxr.cpp
@@ -970,7 +970,20 @@
         glGetIntegerv(GL_MAJOR_VERSION, &major);
         glGetIntegerv(GL_MINOR_VERSION, &minor);
         const XrVersion glVersion = XR_MAKE_VERSION(major > 0 ? major : 0, minor > 0 ? minor : 0, 0);
-        if (glVersion < req.minApiVersionSupported || (req.maxApiVersionSupported != 0 && glVersion > req.maxApiVersionSupported)) {
+        const bool validVersion = major > 0 && minor >= 0;
+        const bool meetsMinimum = validVersion && glVersion >= req.minApiVersionSupported;
+        const bool newerThanTested = req.maxApiVersionSupported != 0 && glVersion > req.maxApiVersionSupported;
+        const auto versionString = [](XrVersion v) {
+            return std::to_string(XR_VERSION_MAJOR(v)) + "." + std::to_string(XR_VERSION_MINOR(v));
+        };
+        logEvent("vr.graphics.checked", {
+            {"actual_gl", versionString(glVersion)},
+            {"minimum_gl", versionString(req.minApiVersionSupported)},
+            {"maximum_tested_gl", versionString(req.maxApiVersionSupported)},
+            {"valid_version", validVersion}, {"meets_minimum", meetsMinimum},
+            {"newer_than_tested", newerThanTested}
+        });
+        if (!meetsMinimum) {
             emitFailed("graphics_requirements", XR_ERROR_GRAPHICS_DEVICE_INVALID,
                        "opengl_version_unsupported", "desktop");
             releaseSessionResources();
```

## src/engine/engine-tick-render.cpp, line 917

```diff
--- a/src/engine/engine-tick-render.cpp
+++ b/src/engine/engine-tick-render.cpp
@@ -914,7 +914,7 @@
                                 {"missing", actorPartStats.missing},
                                 {"model_loaded", kv.second.modelLoaded},
                                 {"render_model_key", kv.second.renderModelKey()},
-                                {"node_count", kv.second.nodes.size()},
+                                {"node_count", kv.second.geometry().nodes.size()},
                                 {"first_source_model", firstSourceModel},
                                 {"first_source_node", firstSourceNode}},
                             __FILE__, __LINE__, __FUNCTION__);
```
