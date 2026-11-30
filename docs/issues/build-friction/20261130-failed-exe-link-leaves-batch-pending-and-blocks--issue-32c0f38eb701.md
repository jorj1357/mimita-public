# issue-32c0f38eb701: Failed EXE link leaves batch pending and blocks all isolated test runs

## Human report (verbatim, immutable)

> Test runs fail with: root dev-loop has a pending or active EXE build. state.json shows build_status failed and batch_pending true after the link failed with undefined references to ActorCollisionConfig::instance(), ActorCollisionConfig::pollHotReload, NpcDifficultyConfig::instance() and NpcDifficultyConfig::pollReload() from src/network/server.cpp.

