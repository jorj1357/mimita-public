# issue-9f9ee451928f: Create a staged in-game animation proof lab project

## Human report (verbatim, immutable)

> can we make a new ingame lua project like  just for proving animatons work


## Agent suggestion

### 2026-12-24T02:04:42.502Z — animation-proof-project

Source/spec review complete: existing animation-editor.md owns tick scrubbing/keying/saving and weapon transforms; animation-and-weapon-pose-editor.md owns action phases and hit-volume editing; templates support server Luau plus ui.announce, interaction.add/on_activate, and project file read/write. Added animation-proof-lab template (map + script) and explicit stage spec. Script displays/marks goals only; it cannot prove animation functionality. Runtime creation/script/reload and human visual review remain unverified because evidence-watch found a recent dev-loop client with unknown mode/map and liveness unverified; I left that process untouched.

## Agent suggestion

### 2026-12-24T02:07:41.867Z — animation-proof-project

Scaffold implemented. Source review traced template loading to creatorTemplateCommand in src/mapeditor/map-editor-commands.cpp, including template scripts and map; existing APIs include project.file_read/file_write and mimita.log.warn. Static JSON/reference validation passed. Runtime launch and animation authoring proofs are still open; no existing client was controlled because its mode/map identity was unavailable.
