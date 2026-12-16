# Third-party licenses and notices

**Status:** inventory recorded by C15 (`issue-9e9f2c635018`, Agent 1,
2026-12-15) from locally inspected license files/headers and the audited
external-reuse investigation. This is an engineering notice inventory, not
legal advice. See `docs/specs/creator-tools/creative-platform-licensing.md`
and `docs/investigations/2026-12-15-creative-platform-license-decisions.json`
for reuse decisions, owner gates, and unverified/outstanding items.

## MiMITA

MiMITA is distributed under the **MIT License** (`LICENSE`; standard MIT text
under “actual license”; `README.md` links this notice file). Existing copyright
and attribution notices in bundled components remain in force.

## Vendored source trees / submodules (`external/`)

| Component | Path | Version / pin | License | License evidence |
|---|---|---|---|---|
| flecs | `external/flecs` | submodule | MIT | `external/flecs/LICENSE` |
| Luau | `external/luau` | submodule `3d91c9d5c280c95bfc4be63aac46012cf861d394` (`release/748`) | MIT | `external/luau/LICENSE.txt` |
| manifold | `external/manifold`, `external/manifold-prebuilt` | submodule/prebuilt | Apache-2.0 | `external/manifold/LICENSE` |
| libjuice | `external/libjuice` | submodule | MPL-2.0 | `external/libjuice/LICENSE` |
| Recast/Detour | `external/recastnavigation` | vendored | zlib-style | `external/recastnavigation/License.txt` |
| miniz | `external/miniz` | vendored | MIT | `external/miniz/LICENSE` |
| RVO2 | `external/rvo2` | vendored | Apache-2.0 | `external/rvo2/LICENSE` |
| blink | `external/blink` | submodule | BSD-3-Clause-style (3 clauses) | `external/blink/LICENSE.md` |
| cr | `external/cr` | submodule | MIT | `external/cr/LICENSE` |
| MicroPather | `external/micropather` | vendored | permissive license declared in `readme.md`/source (zlib-style; verify exact text before redistribution) | `external/micropather/readme.md`, source headers |

**RocketSim reference (not in shared checkout):** `external/rocketsim/README.mimita.md`
records an external reference pin at `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`
(MIT; Bullet 3.24 zlib). The actual source checkout is outside this repository
and is not redistributed by this tree; an optional built RocketSim static library
must carry its own MIT/Bullet-zlib notices when shipped.

## Bundled headers (`include/`)

| Component | Header(s) | Version | License | Evidence / notes |
|---|---|---|---|---|
| miniaudio | `include/miniaudio.h` | v0.11.23 (2025-09-11) | Public Domain (Unlicense) OR MIT-0 | header banner/license statement; single TU `src/audio/miniaudio-impl.cpp` |
| stb_image | `include/stb_image.h` | v2.30 | Public Domain (Unlicense) OR MIT | license text at end of header |
| stb_image_write | `include/stb_image_write.h` | v1.16 | Public Domain (Unlicense) OR MIT | license text at end of header |
| stb_image_resize2 | `include/stb_image_resize2.h` | v2.10 | Public Domain (Unlicense) OR MIT | header license statement |
| stb_vorbis | `include/stb_vorbis.c` | bundled | Public Domain (Unlicense) OR MIT | license text at end of file |
| nlohmann/json | `include/nlohmann/json.hpp` | 3.12.0 | MIT | SPDX identifier in header |
| tinygltf | `include/tinygltf/tiny_gltf.h` | bundled | MIT | license block in header |
| cgltf | `include/cgltf.h` | 1.14 | MIT | license notice in header |
| tiny_obj_loader | `include/tiny_obj_loader.h` | bundled | MIT | license block in header |
| QOI | `include/qoi.h` | bundled | MIT | SPDX identifier in header |
| GLFW | `include/glfw/glfw3.h` | 3.4 | zlib/libpng-style | copyright/license block in header |
| zlib | `include/zlib.h`, `include/zconf.h` | bundled | zlib license | copyright/permission notice in header |
| nanosvg | `include/nanosvg/nanosvg.h`, `nsvgrast.h` | bundled | zlib-style (Mikko Mononen; includes Anti-Grain Geometry attribution) | license block in header |
| GLAD loader | `include/glad/glad.h` | glad 0.1.36 generator output | license not restated in generated header — verify upstream glad license/notice before redistribution | header generator banner |
| raylib/raymath/rlgl headers | `include/raylib.h`, `raymath.h`, `rlgl.h` | v5.5 (bundled headers; not used by game sources in inspected build) | zlib (verify notice in header) | header banner; track if ever linked |
| dr_flac / dr_mp3 / dr_wav | `include/dr_flac.h`, `dr_mp3.h`, `dr_wav.h` | bundled headers | Public Domain (Unlicense) OR MIT-0 (verify header footer) | header license footer |

Other `include/stb_*` single-file headers are bundled under stb's
public-domain/MIT dual license; verify individual header notices if newly used
in a distributed binary.

## Bundled external executable

### `tools/ffmpeg.exe`

- **Usage:** separate executable, invoked only as an external subprocess
  through `CreateProcessW` (`src/replay/replay-export-ffmpeg.cpp`,
  `src/video/outro-ffmpeg.cpp`, `src/replay/replay-export-subprocess.cpp`); it is
  not linked into `mimita.exe` and ships visibly at `tools/ffmpeg.exe`.
- **Observed local build:** FFmpeg n9.0 built with MSYS2/MinGW GCC 16.2.0 and
  configured `--enable-gpl --enable-libx264 --enable-static` (no
  `--enable-version3`/`--enable-nonfree` from audited metadata), therefore a
  **GPL-enabled external binary** including libx264; upstream FFmpeg is LGPL/GPL
  depending on build flags.
- **Obligation:** redistributing a GPL-enabled `ffmpeg.exe` requires satisfying
  the GPL source/notice/license obligations for the exact bundled binary and its
  libraries (including corresponding source/offer as required), or replacing it
  with a compliant external option. **Owner/legal decision is required before
  redistributing this binary**; C15 records the gate, this inventory does not
  assert compliance of the existing binary. Never link this GPL build into the
  MIT game binary.

## Licence rules and outstanding items

1. Do not copy or link GPL/GPLv3/GPLv2-only code into the MIT codebase without
   owner-approved compatible licensing/obligations (see C15 decision).
2. LGPL dynamic libraries (FFmpeg LGPL-only shared libs, MLT) require explicit
   owner approval plus notices, relinkability/replacement rights, and sharing of
   modifications to LGPL files; not approved by default.
3. New external libraries/processes require an updated entry here and in
   `docs/investigations/2026-12-15-creative-platform-license-decisions.json`
   before integration.
4. Outstanding verification: exact MicroPather/GLAD/raylib header notices,
   FFmpeg binary source/notice compliance decision, complete transitive
   dependency notices for bundled binary/trees, and any future selected
   candidate integration (OTIO/MLT/Godot/ImGui/OpenFX/Syncthing/Yjs/Automerge).
5. This file is checked by `devscripts/check-third-party-licenses.py`.
