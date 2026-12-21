# Gold reference: AI to a live Luau creation

## User feedback

On 2026-12-21, the user described this as the first time they had seen an AI
request turn into something running inside MiMITA through Lua. They described
the experience as powerful and asked us to continue in this direction.

> when hot reload  it crashes but it did run  can u add a gold docuemnt reference that sas this was first tim e i saw like  ask ai to do it and it was put into the game adn ir just worked too  like in lua so we should continue this  bc powerful feeling

Context: `ctx-571ffb1067f9`. The preceding interaction concerned a server Luau
script that creates unanchored blocks and replaces the oldest after reaching
ten. The user reports that it ran and that hot reload crashed.

## Design lesson

Continue making the path from a plain-language request to editable, running
Luau creations short and visible. Preserve the ability to inspect and change
the script in the game. Treat reliable hot reload and clear failure reporting
as part of that experience.

## Evidence and limits

This is the user's first observed success, according to their report. It does
not establish the first such run in project history. No matching script hash,
build identity, run journal or crash report was supplied with the feedback.
The earlier assistant had not verified a live run. The reported hot-reload
crash remains unverified and unresolved.

## Related references

- [In-game code editor](../specs/creator-tools/code-editor.md)
- [Luau scripting](../specs/mods/luau-scripting.md)
- [Live editing architecture](../specs/hotreload/live-editing-and-hot-reload-architecture.md)
- [Reported hot-reload crash](../issues/bug/20261221-live-luau-script-hot-reload-reportedly-crashes-a-issue-d130ab3e3277.md)
