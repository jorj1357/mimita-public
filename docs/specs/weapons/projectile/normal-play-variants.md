# Normal-play projectile variants

## R-PROJECTILE-VARIANTS-01

The normal-play projectile revolver and shotgun are separate definitions from
both the hitscan weapons and Bloodtest weapons. Both use the existing shared
projectile simulation and authoritative contact path. The revolver emits one
projectile and the shotgun emits its configured spread of pellets. Each uses
1000 m/s launch speed and 0.1 m projectile radius. The TDM Projectile set
replaces only the two corresponding TDM entries.

## Existing owners and ordering

Per-weapon JSON owns tuning, models, sound and presentation. The weapon
registry loads the definitions, the network projectile family routes shots,
and the existing projectile/contact owners resolve travel and impacts.
The weapon-set registry owns selection. Preserve the original TDM set.

## Proof contract

For each variant, observe projectile spawn with the selected definition,
1000 m/s speed and 0.1 m radius, followed by server-confirmed contact.
The shotgun emits the configured pellet count. A hitscan resolution for either
variant, duplicate damage or a rejected projectile route is a failure.
Verify the new set contains the same ordered entries as TDM with two replacements.
Runtime proof and visual acceptance remain open until exercised in game.

## Decision log

2026-12-19 — User requested separate normal-play projectile revolver and shotgun
and a TDM-derived set. Use the normal weapons' tuning and presentation as the
baseline, with the requested speed and radius. Retain existing Bloodtest and
hitscan definitions. Route through the shared projectile family to avoid a
second contact implementation. Context ctx-4898a293b064.

## NPC projectile parity

The live run 20261219_044512 showed NPC projectile shotguns spawning one body
per shot while the player path uses the configured pellet count. The shared
NPC projectile owner supports an opt-in custom parameter
`npcProjectilePellets`. When enabled it uses the player pellet-direction
builder and the existing pellet_count and spread. Without the opt-in, existing
NPC behavior remains unchanged, including Bloodtest.

Proof requires an NPC shot to produce the configured number of projectiles
with the same muzzle origin and distinct directions, followed by normal
authoritative contact. Watch tick cost and journal volume during TDM.

2026-12-19 — Enable shared pellet generation for the new shotgun. An opt-in
preserves existing Bloodtest NPC behavior while allowing future definitions
to use the same mechanism. Context ctx-4898a293b064.
