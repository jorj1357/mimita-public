# Creator specs: model/texture editor, in-game animation, world overrides, inventory, Luau

- Timestamp: `2026-11-29T22:40:00Z`
- Agent: `rpg-spec-author`
- User context: `ctx-ca79fa5a6f79` (handoff-requesting user; latest request
  "write specs" with all recommended defaults confirmed)
- Issue: `issue-f671d8d149fd`
- Result: specification only. No gameplay code, build, or runtime proof was
  produced. Every document is `Status: DRAFT` and states its own acceptance and
  migration phases.

## New specifications

- `docs/specs/creators/model-and-texture-editor.md` — in-game GLB import, node
  tree, part/collision mapping, texture import, per-face assignment, UV
  transform, material layers, preview, save/undo, export. Freehand painting is
  explicitly deferred to a later phase (P6) and is not authorized now.
- `docs/specs/world-projects/world-overrides.md` — per-world overlay keys,
  precedence `world override > global override > base library`, pinned
  revisions, stale/conflict/re-base behavior, live switch, late join, and the
  forbidden-domain boundary (no collision, damage formula, networking,
  anti-cheat, or profile authority overrides).
- `docs/specs/mods/luau-scripting.md` — DRAFT, human-gated. Sandbox, server and
  client contexts, capability API table, trigger volumes, budgets, approval of
  shared scripts, and failure isolation. No interpreter exists; no
  implementation is authorized.
- `docs/specs/gui/inventory.md` — rewritten from a 31-line note into the real
  screen contract: layout, sorting/search, one input model for keyboard/mouse/
  gamepad/touch, profile-revision binding, equip/drop transactions, stale/
  rejected/unknown states, and the accuracy indicators.

## Upgraded to the magic-wand evidence standard

- `creators/materials-and-surface-sounds.md` — good/bad/accuracy tables; texture
  and UV authoring routed to the model/texture editor; appearance shares the
  existing material id namespace in an `appearance` object without touching
  destruction fields; decision log.
- `creators/npc-dialogue-and-shop.md` — dialogue/shop/drop/pickup good, bad, and
  accuracy contracts (gold delta exact, idempotent operations, conservation,
  chat rate); decision log.
- `creators/monster-authoring.md` — top-level evidence contract for the editor
  tabs and a complete in-game monster acceptance (import → rig → clips → attack
  spheres → sounds → preview → play); decision log.
- `animations/animation-editor.md` — evidence contract for preview, scrub,
  keyframes, and override save; UV/skinned work forwards to the model/texture
  editor; decision log.
- `animations/animation-and-weapon-pose-editor.md` — evidence contract for the
  shell, IK, pose, and hit-volume modes (reachability, tether, active-only
  volumes); M5 UV half routed to the model/texture editor.

## Routing and plan pointers

- `docs/ROUTER.md` — new routes for model/texture editing, in-game animation,
  per-world overrides, materials, inventory/shop/drop/chat, and Luau.
- `docs/specs/gamemodes/rpg.md` — decision log and a "Creator workflow scope"
  section; the slice prose now points at the owned specs.
- `docs/specs/gamemodes/rpg-vertical-plan.md` — slice table and slice 7 now name
  their specs; the "gaps" list records the closed items.

## Decisions recorded (user-confirmed 2026-11-29)

1. Model/texture v1: import, part/collision mapping, texture/UV/material
   assignment and layers; freehand painting later; no mesh sculpting.
2. Animation v1: existing keyframe + gizmo + one-bone IK contract; skinned/
   segmented rig later (M5); monster authoring builds on it.
3. Luau: spec only, DRAFT, human gate before implementation.
4. World overrides: appearance/animation/material/surface/preset/weapon
   presentation/dialogue/shop/spawn/whitelisted rules may be overridden; never
   collision, damage formulas, networking, anti-cheat, or profile authority.
5. Materials: no per-texel painting in v1; assignment/UV/layers only.

## Not done

No implementation, no build, no run. The RPG goblin verification handoff
(`docs/handoffs/2026-11-29-rpg-goblin-verification-handoff.md`) is unaffected and
still awaits its build once the packet-size blocker is cleared.
