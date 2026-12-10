# Community Server Presets

Status: TARGET CONTRACT — implementation is tracked by
`issue-b3a7c1b697ff`.

## Purpose and scope

Let a player understand the community server choices by playstyle, inspect the
map, mode, and automatic weapon selection a preset will use, and launch that
server with one launch action. This contract covers the community menu and its
use of server presets. It does not own server discovery, matchmaking, mode
rules, weapon rules, or the authoritative server lifecycle.

**Audience:** GUI, configuration, mode, and server-launch contributors.

**Does not:** define the rules of any gamemode, make a missing gamemode
available, or replace custom server creation.

## Existing owners / reuse map

| Concern | Existing owner | Reuse |
|---|---|---|
| GUI presentation and layout | `GuiLayout` and `config/gui/community-menu.json` | JSON defines all visible labels, groups, controls, and button placement. |
| Community menu and button results | `src/gui/menus/online-menu.cpp` | Resolve selection and return the selected preset action; do not implement server lifecycle here. |
| Preset data and validation | `config/server-presets.json`, `src/network/server-presets.cpp` | Extend the existing preset source rather than creating a second catalog. |
| Server launch and host join | `launchServerPresetAndJoin` in `src/gui/gui-main.cpp` | All preset launches use this shared path. |
| Modes and automatic weapon policy | gamemode and weapon configuration | Presets select the mode and automatic weapon policy; they do not copy mode/weapon rules. |

## Terms

- **Preset**: a named server setup that resolves one map, one gamemode, and the
  existing automatic weapon selection policy, plus its existing server launch
  options.
- **Category**: one of `Casual`, `Competitive`, or `Competitive++`.
- **Launch action**: the final user action that starts the selected preset and
  joins the local host to that server.

## Evidence contract

### R-COMMUNITY-PRESET-01 — Categorized preset launch

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Community server menu and local preset launch | `docs/specs/gui/community-server-presets.md`; `src/gui/menus/online-menu.cpp`, `src/gui/gui-main.cpp` | - | 2026-12-08 |

Each selectable preset appears under exactly one playstyle category. Its
visible summary matches the preset's configured map, gamemode, and automatic
weapon selection. Selecting a preset and invoking its launch action passes the
same resolved settings to `launchServerPresetAndJoin` as the command-line
`server_start_preset <id>` path. The server remains the authority for the
resolved match state.

Numbers: no gameplay tuning values; each preset's map, mode, and weapon policy
are configuration-owned.

Good events: `community.preset.selected` includes `preset_id`, `category`,
`map`, `mode`, and `weapon_set_policy`; `community.preset.launch_requested`
includes the same fields; existing authoritative server/room/match events
confirm the launched room's map and mode.

Bad events: `community.preset.invalid` for a missing/invalid preset;
`community.preset.launch_rejected` with a reason; or a confirmed room whose
map, mode, or weapon policy differs from the selected preset.

Falsifier: launch any displayed preset and observe a confirmed room with a map,
mode, or weapon policy different from the summary, or find one preset displayed
in more than one category.

## Desired behavior

The community server creator presents three clearly named categories:

| Category | Intended modes |
|---|---|
| Competitive++ | Duels, TDM, and Counter Strike modes intended for tightly controlled competitive play. |
| Competitive | Payload, King of the Hill / control points, CTF, Bomb Tag, and other intense team modes with less direct player control. |
| Casual | Other community modes, including Zombie Tower. |

The catalog is data-defined. A category can contain any number of presets, and
adding a preset does not require a new feature-specific drawing path. A preset
entry supplies its stable ID, display name, category, map, mode, and automatic
weapon policy. The GUI renders these values from the loaded preset data and
does not maintain a competing copy.

The initial visible examples are:

- **Duels**: map `mimita-duels-map-v3`, mode `duel`, automatic weapon
  selection, category `Competitive++`.
- **Team Deathmatch**: map `dust2cyberiav4`, mode `tdm`, automatic weapon
  selection, category `Competitive++`.
- **Counter Strike** and **Fun Counter Strike**: map `dust2cyberiav4`, their
  matching modes, automatic weapon selection, category `Competitive++`.
- **Payload**: map `mimita-pipes`, mode `payload`, automatic weapon selection,
  category `Competitive`.
- **Bomb Tag**: map `mimita-duels-map-v3`, mode `bombtag`, automatic weapon
  selection, category `Competitive`.
- **Zombie Tower**: map `zombietower6`, mode `zombie_tower`, automatic weapon
  selection, category `Casual`.

Each preset has a single launch action. Activating it starts that exact preset
through the shared server launch path and joins the local player as host. The
existing custom server form remains available for users who want to choose
individual settings. Preset launch must not silently fall back to the custom
form or sandbox if loading, validation, or launch fails; show the failure reason
and leave the current session intact.

Categories and preset selection must be usable with keyboard navigation and
must communicate category through text, not color alone. All visible
preset-related GUI remains JSON-defined and hot-reloadable.

## Failure and ordering rules

1. Load and validate the preset catalog before exposing launch actions.
2. A missing, malformed, or unknown preset is unavailable and reports a
   categorized diagnostic; the last valid catalog remains in use on reload.
3. The preset summary is read from the same resolved object used to construct
   launch settings.
4. The launch button emits a request only after the selected preset resolves.
5. Room registration, host connection, and authoritative match activation are
   separate milestones. A click or process launch is not proof of success.
6. Existing custom server launch and command-line preset launch continue to
   use their current owners.

## Performance budget

- Read and validate the preset file at most once each time the community menu
  becomes active; never read it from the per-frame rendering path.
- Preset list construction is bounded by the number of configured entries.
- Invalid data keeps the last valid preset catalog available and produces one
  categorized diagnostic per failed load attempt.

## Current state and evidence

- `config/server-presets.json` now carries category, display name, and
  `weapon_set_policy: "auto"` for its GUI presets; Duel, TDM, Payload, and
  Bomb Tag entries were added alongside the existing entries.
- `config/gui/community-menu.json` now defines the categorized preset controls
  and summary in addition to the existing custom server form.
- `src/terminal/network-commands.cpp` loads JSON presets and calls the shared
  `launchServerPresetAndJoin` path.
- The GUI uses the preset data contract and the shared launch helper, but the
  resulting code has not yet been built or exercised in a live runtime.
- The repository currently has no configured King of the Hill/control-points
  or CTF gamemode; those category entries cannot launch until those modes have
  their own valid mode and map configuration.
- No runtime proof for this contract has been captured.

## Acceptance

- Every catalog entry has one valid category and valid map/mode references.
- Every current configured preset shows its specified map, mode, category, and
  automatic weapon policy. King of the Hill/control points and CTF remain
  unavailable until those modes exist as valid configurations.
- The preset's displayed summary equals the exact values passed into the
  launch path.
- A real dev-loop GUI run launches one preset and its exact journal confirms
  room registration, host connection, authoritative map/mode, and weapon
  policy. Build success alone does not satisfy this criterion.
- Invalid selection is visible, rate-limited in diagnostics, and does not alter
  a current session.
- The existing custom server creator and terminal preset command still work.

## Review checklist

- `docs/specs/gui/guiv2.md` — shared JSON GUI and interaction contract.
- `docs/specs/gamemodes/gamemodes.md` — mode identity and shared match rules.
- `docs/architecture/json-configuration/json-configuration.md` — config
  ownership, validation, and reload contract.
- `src/network/server-presets.cpp` and `src/terminal/network-commands.cpp` —
  existing catalog and command launch behavior.
- `src/gui/menus/online-menu.cpp` and `src/gui/gui-main.cpp` — community UI and
  shared GUI launch path.

## Decision log

### 2026-12-08 — Use categorized JSON server presets

Decision: present server choices as data-defined Casual, Competitive, and
Competitive++ presets, and route their launch through the existing shared
preset-launch path. Keep custom server creation available.

Rationale: the user asked for recognizable mode groupings and a one-action
launch, while the repository already owns JSON server presets and a shared
launch path. Reusing these keeps displayed setup and actual server setup tied
together.

Evidence/context: `issue-b3a7c1b697ff`, user context `ctx-5e4f5f2bb4fb`.

Agreed by: user intent and current GUI/network owner review.

## Implementation and proof history

- Tried and did not work: not yet applicable; feature implementation has not
  been validated.
- Currently working: specification and issue intake; no build or runtime proof.
- Open gaps: actual GUI, category metadata, weapon policy, owner-level events,
  and pinned runtime evidence remain tracked by `issue-b3a7c1b697ff`.
