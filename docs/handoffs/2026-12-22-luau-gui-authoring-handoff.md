# Handoff — Luau GUI authoring

Expand issue issue-201c8e510864, “Luau GUI authoring with inspectable objects and proven interaction-to-shop flow”. This is a planning and evidence handoff. Read AGENTS.md and docs/ROUTER.md, then the GUI, interaction, shop, inventory, world profile, Luau scripting and input binding specs. Follow the existing issue coordination workflow.

## Goal

A creator can write Luau that creates a frame, parents buttons and labels inside it, sets properties and binds callbacks. Every GUI object has an identity and is inspectable in the in-game map editor Object Explorer. Determine how screen GUI trees, world-attached GUI and editor objects relate; record any decisions needed about ownership, lifetime and serialization. Reuse the shared GUI and editor owners.

## Reference experience

Walk up to a shopkeeper, see the prompt, activate the shared Interact action with the player's configured binding, and open the shop GUI. Do not hardcode F. When the player moves beyond the configured 5 or 10 metre distance, close that GUI and show a temporary message naming it and the distance. Clicking Buy calls Luau. The server validates item, price and balance, deducts gold and grants the item once, then persists the profile. Reject invalid or repeated requests without extra grants or deductions.

## Investigation and expansion

1. Inspect current issues, especially issue-e584bcd29f13 and issue-29115dfd03db. Link existing work and split interaction proof and durable inventory into separate issues only if needed. Keep this issue focused on general GUI authoring and the shop acceptance slice.
2. Trace actual GUI construction, parenting, rendering, hit testing, callbacks, Object Explorer and save/reload. Record exact owners, functions and gaps. Check existing Luau APIs before proposing new ones.
3. Trace Aim Trainer scenario targets through registration, selection, prompt rendering, configurable input action, activation and scenario change. User reports prompts absent. Inspect relevant live runs without controlling others' processes. Establish the first divergence with a pinned run and client/server journals. Earlier shop reports do not establish the Aim Trainer cause.
4. Update the relevant specs first for cross-owner behavior. Record good and bad events, correlation IDs, distance units, authority boundaries, failure cases and acceptance. Verify non-F binding, held/released input as applicable, out-of-range and missing targets, GUI click, close and reopen, and multiplayer isolation.
5. Define durable inventory requirements with existing profile storage owners. Verify complete gold/item identity and metadata after logout and restart, failed save recovery, duplicate requests and schema migration. Treat very long retention as a storage, backup and migration requirement; a restart alone cannot prove centuries of retention.
6. Add ordered implementation tasks with dependencies and concrete runtime proof. Use the root dev-loop approval process for any eventual build. Keep source, build, runtime and human acceptance evidence separate. Leave unverified behavior open.

Start with source and issue inspection. Report the first missing step and the smallest discriminating live capture. Preserve unrelated edits and running sessions.

