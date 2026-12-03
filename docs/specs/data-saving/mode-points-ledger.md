# Mode points ledger and currency boundaries

**Status:** DRAFT — desired behavior. No currency or ledger implementation is
authorized by this document.
**Purpose:** define one owner and one duplicate-safe contract for mode-scoped
points, starting with Survive the Disasters survival points.
**Audience:** persistence, profile, gamemode, shop, and anti-cheat contributors.
**Does not:** approve a platform-wide currency, real-world value, trading,
redemption, or the existing account-level gold/XP statistics.

## Scope / does not

This spec owns:

- non-spendable mode points;
- the server-authoritative award record;
- the local mirror used for continuity and display;
- the tool-unlock threshold check;
- the taxonomy that prevents a second points/currency ledger.

It does not own:

- account-level gold, XP, kills, deaths, or playtime
  ([data saving](data-saving.md));
- world-scoped RPG gold and inventory
  ([RPG profile sync](rpg-world-profile-sync.md));
- a future MiMITA-wide or real-world-value currency
  ([currency proposal](real-world-value-currency-proposal.md));
- a shop transaction system that spends a currency.

## Existing owners / reuse map

| Need | Existing owner |
|---|---|
| Account gold / XP / kills / deaths / playtime | `docs/specs/data-saving/data-saving.md` |
| World-scoped RPG gold and inventory | `docs/specs/data-saving/rpg-world-profile-sync.md`, `src/rpg/rpg-profile-store.*` |
| Local username/password profile | `src/profile/local-profile-system.*` |
| Future cross-mode / real-value currency | `docs/specs/data-saving/real-world-value-currency-proposal.md` (proposal only) |
| Mode points ledger | none; this spec is the owner |

Do not add a second points file, table, or packet. Extend the ledger contract
here and the storage owner in the profile/persistence code.

## Currency and point categories

One category owns one balance. Do not create a second table, file, or packet for
the same value.

| Category | Spendable | Scope | Owner |
|---|---|---|---|
| Account gold / XP / kills / deaths / playtime | no (statistics) | account | `data-saving.md` |
| **Survival points** | **no** | mode, per player | this spec |
| RPG world gold | yes, inside that world | world lineage | `rpg-world-profile-sync.md` |
| Future MiMITA-wide currency | TBD | platform | `real-world-value-currency-proposal.md` only after approval |

Survival points are not gold. They are not RPG gold. They are not a future
platform token. A mode must not call them "gold", "coins", or "tokens" in data
or code. The stable name is `survival_points`.

## Model

```text
server award record
    award_id (stable, unique)
    server_id
    mode_id = "survive_disasters"
    round_id / disaster_number
    player_identity
    amount
    reason
    created_utc
        ↓
server ledger (authoritative)
        ↓
local mirror (display / continuity only)
```

### Server authority

- The server decides whether a player survived and how many points are awarded.
- A client cannot mint, edit, or replay an award into the authoritative ledger.
- The server writes one award per `(server_id, mode_id, round_id,
  player_identity)`.
- Duplicate award requests are rejected by `award_id` and by the tuple above.
- Reconnect, retry, packet duplication, and save retry must not award twice.
- The award is monotonic. A server ledger total never decreases.

### Local mirror

- The local mirror is a readable JSON file under the per-user data root, not
  inside the source checkout.
- It stores the last server-confirmed total and the award ids/round ids already
  seen, so a reconnect can display the correct total and avoid a duplicate
  local add.
- The mirror is not proof of earning and is not used for competitive ranking.
- A missing, corrupt, or stale mirror must not block play. Report it and rebuild
  from the server when available.

Proposed shape:

```json
{
  "schema_version": 1,
  "player_identity": "local-or-account-id",
  "mode_id": "survive_disasters",
  "survival_points": 12300,
  "last_server_id": "server-...",
  "awarded_rounds": ["server-...:1482:player-..."],
  "updated_utc": "2026-12-03T00:00:00Z"
}
```

Keep `awarded_rounds` bounded (for example the last 256 ids). The authoritative
server ledger is the long-term deduplication record; the local mirror only needs
enough history to prevent an immediate double add after reconnect.

## Trust boundary

- Survival points are a casual, non-ranked progression. They are not anti-cheat
  evidence.
- A local file can be edited by its owner. Do not claim otherwise.
- The server must not accept a local balance as proof of a competitive result.
- For casual tool unlocks, the server may accept a client's local total as an
  **unlock eligibility claim** only if the mode explicitly opts into casual
  trust. The server must log the claim and must still validate the tool id
  against the mode allowlist.
- A future competitive or tradeable use requires a separate integrity design and
  must not reuse this casual path.

## Tool unlocks

Survival points are never spent.

```json
{
  "tool_id": "skateboard",
  "required_survival_points": 500,
  "mode_id": "survive_disasters"
}
```

- Unlock is idempotent: unlocking the same tool twice is one unlock.
- If the player has fewer points, the server returns `insufficient_points` and
  the exact remainder.
- Unlocking never subtracts points.
- Bots do not use the player unlock ledger. Their tools come from their actor
  preset/role.
- The unlock catalog is mode data, not a client-only list. The client may show
  locked/unlocked state, but the server validates the effective loadout.

## Events

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `mode.points.awarded` | one accepted survivor award | `award_id`, `server_id`, `mode_id`, `round_id`, `player`, `amount`, `total` | the server awarded once |
| `mode.points.mirror.saved` | local mirror write completes | `player`, `mode_id`, `total`, `path`, `revision` | the mirror is durable |
| `mode.points.mirror.recovered` | mirror loaded and reconciled | `player`, `mode_id`, `mirror_total`, `server_total`, `source` | reconnect chose a safe total |
| `mode.tool.unlock.accepted` | points threshold met | `player`, `tool`, `required`, `total`, `unlock_id` | the unlock is authoritative |
| `mode.tool.unlock.already_owned` | duplicate unlock request | `player`, `tool`, `unlock_id` | idempotency held |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `mode.points.duplicate_rejected` | same award tuple or id | `award_id`, `round_id`, `player` | duplicate protection held |
| `mode.points.award_failed` | server could not record | `award_id`, `reason` | the award must be retried or surfaced |
| `mode.points.mirror.corrupt` | mirror unreadable | `path`, `reason` | play continues without it |
| `mode.points.mirror.save_failed` | write failed | `path`, `reason` | the mirror is stale |
| `mode.tool.unlock.insufficient_points` | below threshold | `player`, `tool`, `required`, `total` | the gate worked |
| `mode.tool.unlock.invalid_tool` | unknown or disallowed tool | `player`, `tool` | the server rejected a bad claim |

## Accuracy indicators

- Exactly one award per survived round per human player.
- Award total increases by exactly the configured amount.
- No award for a dead player, a bot, a spectator, or a duplicate round.
- No unlock subtracts points.
- A restart followed by reconnect does not lose a confirmed award or double it.
- Mirror reconciliation never lowers a server-authoritative total.

## Failure modes

- Server ledger unavailable: keep the in-memory total, queue the award, report
  `award_failed`; do not silently drop.
- Local mirror unavailable: play continues; rebuild when possible.
- Corrupt mirror: quarantine it, report the path/reason, load the server total.
- Duplicate replay: reject and log, never add.
- Clock change: award identity uses server id and round id, not wall-clock time.
- Mode change: no cross-mode conversion. A future cross-mode design requires a
  new spec.

## Acceptance

1. Survive a disaster: exactly +100 survival points once.
2. Die during the disaster: +0.
3. Duplicate result packet or reconnect: still +100 once.
4. Restart and reload: the confirmed total is restored.
5. 500-point tool: unlock at 500, no subtraction, duplicate unlock is idempotent.
6. A local edit to the mirror does not create a server award.
7. No survival point is ever written into account gold or RPG world gold.

## Open decisions

- Where the authoritative server ledger lives for a dedicated server and how a
  player identity is resolved without an account.
- Whether casual tool unlocks accept a local claimed total or require a
  server-confirmed total.
- Cross-server continuity for survival points.
- The final tool catalog and point thresholds.

## Related specifications

- [Persistent player data](data-saving.md)
- [RPG world profiles](rpg-world-profile-sync.md)
- [Real-world-value currency proposal](real-world-value-currency-proposal.md)
- [Survive the Disasters](../gamemodes/survive-the-disasters.md)

## Decision log

- 2026-12-03 — Survival points are non-spendable, server-tracked, and mirrored
  locally. RPG gold stays separate. Future MiMITA-wide currency stays separate
  and unapproved. Context `ctx-6914372d2adf`.
- 2026-12-03 — First core implementation (`issue-397c6c6d0e90`): the
  authoritative ledger lives at
  `%LOCALAPPDATA%/Mimita/ServerState/<mode>-points.json` with a stable generated
  `server_id` from the counter store and a `MIMITA_MODE_STATE_ROOT` override for
  isolated runs. Guest identity is the normalized player name plus a short
  hash; registered players use `acct-<accountId>`. Dedup key is
  `server_id:mode_id:round_id:player`. The first shop pad records a lifetime
  unlock and announces it; it does not equip a weapon until the per-player
  hotbar owner exists. The client mirror packet is deferred; the server ledger
  and notification totals are authoritative for the first playable.
