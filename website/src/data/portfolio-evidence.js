// Generated from successful, non-empty game-DLL build timing records on 2026-12-23.
export const buildEvidence = [
  {
    "seconds": 15.223,
    "generation": 1521,
    "date": "2026-12-23T01:38:04.268Z",
    "changes": [
      "Name bound custom-joint mesh extra part after joint so animation editor parts/keyframes drive bound mesh"
    ],
    "paths": [
      "src/entities/player-loader.cpp"
    ],
    "phases": {
      "changed_source_preflight": 8.309,
      "coherence_validation": 0.078,
      "compile": 0.499,
      "link": 1.426,
      "object_cache_scan": 1.194,
      "publish": 0.38,
      "toolchain_setup": 0.971
    },
    "record": ".dev/build-timings/game-dll-20261223T013804131988Z-2f68db.json"
  },
  {
    "seconds": 18.937,
    "generation": 1465,
    "date": "2026-12-22T00:09:02.084Z",
    "changes": [
      "Propagate InputFrame.crouchHeld into InputState so local prediction applies Luau crouch_speed like server authority"
    ],
    "paths": [
      "src/sim/simulate-tick.cpp"
    ],
    "phases": {
      "changed_source_preflight": 7.219,
      "coherence_validation": 0.125,
      "compile": 0.656,
      "link": 1.969,
      "object_cache_scan": 1.75,
      "publish": 0.469,
      "toolchain_setup": 1.063
    },
    "record": ".dev/build-timings/game-dll-20261222T000901883904Z-a9952b.json"
  },
  {
    "seconds": 20.035,
    "generation": 1496,
    "date": "2026-12-22T19:16:28.225Z",
    "changes": [
      "Suppress editor wheel camera over any registered UI owner; bounded entity_visibility.fade.sample evidence"
    ],
    "paths": [
      "src/debug/entity-visibility.cpp",
      "src/game/game-input-module.cpp"
    ],
    "phases": {
      "changed_source_preflight": 7.134,
      "coherence_validation": 0.13,
      "compile": 1.069,
      "link": 3.15,
      "object_cache_scan": 1.963,
      "publish": 0.442,
      "toolchain_setup": 1.25
    },
    "record": ".dev/build-timings/game-dll-20261222T191628020737Z-ed1176.json"
  },
  {
    "seconds": 20.166,
    "generation": 1497,
    "date": "2026-12-22T19:20:52.113Z",
    "changes": [
      "Preserve live entity_visibility master across valid fade-policy config reloads; master_default applies on first load only"
    ],
    "paths": [
      "src/debug/entity-visibility.cpp"
    ],
    "phases": {
      "changed_source_preflight": 6.928,
      "coherence_validation": 0.132,
      "compile": 1.074,
      "link": 3.193,
      "object_cache_scan": 1.78,
      "publish": 0.469,
      "toolchain_setup": 1.387
    },
    "record": ".dev/build-timings/game-dll-20261222T192051834238Z-7c4212.json"
  },
  {
    "seconds": 21.078,
    "generation": 1464,
    "date": "2026-12-22T00:04:30.154Z",
    "changes": [
      "Emit camera.policy.restored from camera policy state tracking even when Play Test exit activates the map editor"
    ],
    "paths": [
      "src/engine/engine-tick-camera.cpp"
    ],
    "phases": {
      "changed_source_preflight": 9.641,
      "coherence_validation": 0.141,
      "compile": 0.578,
      "link": 1.953,
      "object_cache_scan": 1.844,
      "publish": 0.484,
      "toolchain_setup": 0.953
    },
    "record": ".dev/build-timings/game-dll-20261222T000429924218Z-50603e.json"
  }
]

export const slowestBuild = {
  "seconds": 2875.172,
  "generation": 1437,
  "date": "2026-12-20T21:18:33.557Z",
  "changes": [
    "Continue header-identity cache rebuild for map-config layout fix"
  ],
  "fileCount": 11,
  "record": ".dev/build-timings/game-dll-20261220T211833318041Z-bf5bf7.json"
}
