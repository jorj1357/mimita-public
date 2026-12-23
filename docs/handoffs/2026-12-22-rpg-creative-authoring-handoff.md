# RPG creative authoring handoff

## Assignment

Investigate and strengthen the existing editor issues, then implement and prove the authorized creator workflows in ordered slices. Work in the shared checkout under AGENTS.md. Read the router, relevant specs, existing owner maps and current issue/lease state first. Preserve unrelated edits. Use the root dev-loop and its approval protocol for builds. Update specs before cross-owner behavior changes. Do not claim runtime completion from source inspection or compilation.

## Starting records

- issue-848a5ba01470 — Map Editor feature slices through proof, umbrella.
- issue-1fde7fee00b1 — typed object insertion and continuous Play/Pause.
- issue-b7a20b157571 — scroll labels and wheel ownership.
- issue-5810e023e925 — scalable primitive parts and physics.
- issue-1dda9a0f7b11 — live actor selection and inspection.
- issue-0c4715a0004c — minimal starter world.
- issue-d73c3dfb4d78 — reload continuity.

Read current state and avoid duplicate implementation. The user explicitly wants a usable in-game creative workflow across these features. Append findings and dependency links to existing issues. Split genuinely separate work into complete actionable issues where necessary.

## Research first

Build an evidence matrix for each capability with source owner, entry point, persistence, editor exposure, runtime behavior, proof and remaining gap. Mark confirmed, partial and unknown separately. Check live matching runs read-only before asking for a relaunch. Record exact run and generation, or their absence.

Inspect existing GUI input ownership, map editor hierarchy and insertion registry, actor and avatar presets, Luau capability registry and script host, world-project serialization, live reload, materials and rendering depth. Read the relevant RPG, GUI, entity editor, world-project, actor-preset, avatar, Luau, profile and hot-reload specs. Search for positive controls and report search coverage. Prefer existing generic owners and shared undo operations.

## Desired experience

1. Scroll every overflowing menu reliably. The topmost hovered scroll area receives the wheel, including nested frames. Popup lists fit the viewport, support click and search, dismiss on outside click, and never move the camera while consuming input. Resolve the reported premature hover opening against the existing 15-tick contract before changing it.
2. Retain project, unsaved document, camera and valid selection across supported reloads. Failed reload retains the working session. Verify script edits reach the running behavior.
3. New blank creation starts with a textured 50 x 50 x 1 floor and one editable spawn near (0, 0, 10). Trace inherited spawn markers and eliminate unintended defaults for blank creations without changing existing projects or mode templates.
4. Object Explorer supports right-click empty space to add objects, arbitrarily nested folders, grouping, reparenting, search and immediate hierarchy updates. Add supported scripts to appropriate objects through the same validated editor operations available to Luau. Preserve stable IDs and undo.
5. Add Actor lets a creator select an avatar/body and behavior preset or create reusable presets in-game. Represent actors through the existing model and actor ownership contracts. Inspect origin, limbs and cosmetics and their editable hierarchy; establish which are actual parts and which are rig or attachment data before changing schemas. Save and reopen the chosen configuration.
6. Make live transforms, rendered geometry, selection and physics agree during play. Depth-test opaque geometry; provide deliberate X-ray overlays, adjustable opacity, repeated-click selection cycling and useful view controls. Verify moving objects, not just static previews.
7. Provide live in-game GUI authoring and Luau callbacks. A persistent HUD shows level, gold and round time. Trace the client-to-server request, validation, inventory grant and replicated result through existing owners. Purchase validates cost and availability on the server, handles insufficient funds and prevents duplicate grants. Use a harmless collectible as the proof item.
8. Support an RPG loop in the editor. An actor interaction opens a shop, a button requests a purchase, server-owned gold is deducted and the item appears in inventory. A completed encounter awards gold. Include local profile persistence under the existing trust policy and test reopen. Verify multiple clients cannot modify each other's balances.
9. Provide generic Luau cosmetic effects for world contact with configurable color and lifetime, client-side rendering where appropriate, bounded resources and no authority over game state. Trace existing effect and event owners first.
10. Investigate reusable property keyframes, live property previews, asset import and skybox editing as follow-on slices. Record current capabilities and gaps with acceptance criteria. Keep imported assets project-local unless explicitly shared.

## Implementation and proof

Order work by blockers and dependencies. First restore scrolling and reload continuity, then starter world and live transforms, then hierarchy and actor/script authoring, then the playable RPG UI and persistence loop. Follow with remaining viewport and asset improvements. Use shared owners and avoid parallel duplicate state.

For each slice record a falsifiable hypothesis, exact changes, acceptance and bounded good/bad events. Request builds through the approved root dev-loop path. Inspect postmortems and exercise the actual editor and game with pinned run IDs and journals. Distinguish source, build, live and human visual proof. Leave unresolved work explicitly tracked and unclaimed unless owning it. Do not close behavior issues without verified proof or a justified exemption.

## Completion report

Return the updated issue IDs, source owners, implemented slices, remaining gaps, build and run identities, journal paths, and visible acceptance results. Record failures and next actions. The creator should be able to work primarily inside MiMITA with optional AI help.
