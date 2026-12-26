# Quest ADB setup and VR feasibility

- Session ID: work-13ea19ebcd5b
- Owner: quest-dev-setup
- Date: 2026-12-25 UTC
- Context: ctx-ded227ee8aa5
- Status: ADB installed and scripts checked. Headset authorization and live device tests remain open.

# Decision record

- Problem and observed evidence: Windows had two ADB copies at 36.0.2 and no visible Quest. The official Google archive supplied 37.0.3.
- Options considered: Requiring Android Studio was rejected because ADB works independently. Starting with standalone VR was rejected because the user requested PC VR first and the Windows renderer is reusable.
- Chosen option: Install the official Platform-Tools archive at a stable external path and provide direct ADB scripts. Review PC VR first.
- Why this option: It keeps the engine unchanged and provides a repeatable device workflow.
- Falsifiable check: An authorized Quest must appear in `adb devices -l`, and the scripts must read its properties and save a log. This check remains pending physical connection.
- Specification decision: `docs/specs/cross-platform/cross-platform-support-program.md:336`.

# Exact repository change

The specification had no prior row at line 336. Added

```text
| 2026-12-25 | Prefer PC VR first for the Quest 3S feasibility work | Reuse the Windows renderer and simulation for the first headset prototype; standalone remains a separate Android port | `ctx-ded227ee8aa5` |
```

This changelog is a new file. No engine source or configuration changed.

# Evidence

- Official archive from `https://dl.google.com/android/repository/platform-tools-latest-windows.zip` had SHA-256 `89D108360A3BF2924D3BEA837239EDACCC22FD6FF5BEFD3787C4348A9FE4F09D`. This is the locally measured hash.
- `C:\tools\android\platform-tools\adb.exe version` reported 37.0.3-16887417. `devices -l` returned an empty device list. Windows PnP showed no matching Quest or Android device.
- Scripts and feasibility review live in `C:\tools\quest-dev`. All six PowerShell files parsed without errors. Missing APK, invalid package and missing-device cases returned exit 1. Device log capture and installation were not proven.
- Source search used `rg -n -i '\b(xrCreateInstance|xrCreateSession|XR_KHR_opengl_enable|android_main|ANativeActivity)\b' src config docs` with zero hits. The positive control `rg -n -i '\b(glfwCreateWindow|glfwMakeContextCurrent)\b' src config docs` returned four lines.
