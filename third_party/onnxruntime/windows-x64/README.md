# ONNX Runtime 1.24.3 Windows x64 runtime DLLs

These binaries are the ONNX Runtime CPU execution-provider runtime files used by
the MiMITA Whiskers V5 inference owner (`src/ai/model-runtime.cpp`). They are
vendored here so a clean checkout can load the committed `whiskers_v5` model
without an out-of-tree copy or environment variable. `ModelService` searches
`third_party/onnxruntime/windows-x64/onnxruntime.dll` after the optional
`models/onnxruntime/1.24.3/` and `build/deps/onnxruntime/1.24.3/` locations.

- Version: ONNX Runtime 1.24.3, Windows x64 CPU package
- License: MIT (see `../LICENSE`)
- `onnxruntime.dll` SHA-256: `e6abe8b3fe7eb38e0424fa366eb7edad2090ac2d211592c26d674f928b44f785`
- `onnxruntime_providers_shared.dll` SHA-256: `1647771b4593c729df99a4a86e66aad6a77c9e6e3c8efd97322ef42ef9b1cc0b`
- C API headers: `../include/onnxruntime_c_api.h`, `../include/onnxruntime_ep_c_api.h`
