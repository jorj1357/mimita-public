# issue-7425e50880e8: Expose per-object spawn enabled state

## Human report (verbatim, immutable)

> and when u put a new spawn and respawn in the map edior like u can pick whcih spawns are enabled/disabled, objects should have that property themselves if its enabled, but u can disable all spawns but some of them so that  u can spawn where u want to spawn


## Agent suggestion

### 2026-12-21T21:18:01.543Z — texture-selection

Live run 20261221_211348, generation 1447: map-editor.object.enabled recorded spawn_b false then true. Saved version 998c108809962a0f5b3eb4b587a208f00e58edeff2e0280111a289ef3132ef59 contains spawn_a enabled and spawn_b disabled. Journal logs/2026-12-21/20261221_211348/client-01/events.jsonl. Actual server respawn selection and visual inspector remain unverified.
