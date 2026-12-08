# issue-9672ae310802: Pre-worker packet ledger check fails after packet-referencing source edits

## Human report (verbatim, immutable)

> Two consecutive agent builds failed before compilation: stage codegen:packet_registry_codegen.py exited 1 with 'stale config/hot-reload/packet-ledger.json' after edits to src/network/multiplayer-tick.cpp and src/network/server-gamemode.cpp. Running packet_registry_codegen.py made --check pass with no change beyond the derived ledger.

