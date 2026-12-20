# Normal-play projectile revolver and shotgun

## Result

Added Projectile Revolver, Projectile Shotgun and Team Deathmatch Projectile.
Both definitions use 1000 m/s and 0.1 m radius. The shotgun uses 15 pellets.
The original hitscan and Bloodtest definitions and TDM set remain unchanged.
The new shotgun opts into NPC pellet spawning through the shared direction
builder. Existing NPC definitions retain their previous behavior.

# Decision record

Problem: New JSON-only projectile definitions were absent from the legacy
network family mapping. Live run 20261219_044512 also showed one NPC projectile
per shotgun shot. The user requested separate normal-play variants.

Alternatives. Rejected because hardcoding both new IDs would repeat the
network mapping. Rejected because enabling pellet spawning for every NPC
projectile shotgun would change existing Bloodtest behavior. Chosen option
uses the existing projectile behavior family and an explicit NPC pellet opt-in.

Why this option: It reuses shared projectile and pellet owners while preserving
existing definitions and NPC behavior.

Falsifiable check: The new set replaces only the two TDM entries; each new
definition has the requested speed and radius; a pinned NPC shotgun volley
contains indices 0–14 and contacts use the projectile path.

The durable decision is in [the specification](../../specs/weapons/projectile/normal-play-variants.md).

## Evidence

Generation 1384, run 20261219_044512, accepted both equipped definitions and
recorded two revolver spawns at configured 1000 m/s. The initial NPC shotgun
sample recorded 764 contacts, including 477 actor contacts and 53 resolved
hits. The follow-up build published generation 1386 with revision
f89038f31d06cc84d029b8e5651a8ff7a86ebc2b4e39f822c35a1ef7cedcbd18.
Run 20261219_052724 recorded four 15-pellet NPC volleys and 27 world contacts.
No actor contact occurred in that short follow-up. Revolver actor contact and
human visual acceptance remain unverified. Spawn speed_mps logged a vector
dimension; issue-609886f10c89 tracks that diagnostic defect.

The original shared build attempt 0b80b4 had no terminal summary. Successor
017f5b published the same revision in 38.422 s. Its postmortem reports 5.031 s
object scan and 9.094 s link, with peak CPU 98% and minimum free RAM 1881 MB.
The build reused cached objects. The earlier attempt included other agents'
header changes. The postmortem recommends checking cache/index prewarm and
avoiding concurrent load. No further build was requested.

Evidence is preserved in docs/evidence/projectile-variants-20261219.json.
Both isolated runs were stopped through the dev-loop. Existing processes were
left alone. The build note's initial Bloodtest risk was avoided by the opt-in.

## Changed paths

| Path | Change |
|---|---|
| `config/weapons/projectile_revolver/config.json` | New revolver definition |
| `config/weapons/projectile_shotgun/config.json` | New shotgun definition |
| `config/weaponsets.json` | New TDM set |
| `src/network/network-weapons.cpp` | Shared projectile family routing |
| `src/network/server-npcs.cpp` | Opt-in NPC pellet spawning |
| `docs/specs/weapons/projectile/normal-play-variants.md` | Behavior and decision |
| `docs/evidence/projectile-variants-20261219.json` | Pinned runtime results |
| `docs/issues/README.md` | Generated issue index rows |
| `docs/issues/feature/20261219-add-normal-play-projectile-revolver-and-shotgun--issue-262045b7fd88.md` | Feature record |
| `docs/issues/bug/20261219-projectile-spawn-speed-diagnostic-reports-vector-issue-609886f10c89.md` | Diagnostic defect record |

## Changed files and exact text

The following new files had no prior text. Their complete additions follow.

### config/weapons/projectile_revolver/config.json — lines 1–178

No prior text. Added

````text
{
  "id": "projectile_revolver",
  "display_name": "Projectile Revolver",
  "slot": 36,
  "animation_profile": null,
  "animation": null,
  "animations": {
    "fire": {
      "duration": 0.12,
      "position_offset": [
        -0.06,
        0.02,
        -0.08
      ],
      "rotation_offset": [
        -6.0,
        1.5,
        1.0
      ],
      "recover": true
    },
    "reload_pose": {
      "position": [
        0.04,
        -0.12,
        -0.04
      ],
      "rotation": [
        -18.0,
        5.0,
        8.0
      ]
    }
  },
  "beam_thickness": null,
  "beam_world_thickness": null,
  "behavior_type": "projectile",
  "components": null,
  "grenade_effect": null,
  "custom_params": {
    "distanceFalloffStart": 240.0,
    "minDamageFraction": 1.0,
    "falloffExponent": 1.1,
    "limbDamageMultiplier": 0.75,
    "minAngleFactor": 0.45,
    "shootPoseTime": 0.12,
    "equipPoseTime": 0.18,
    "splashRadius": 0.0,
    "gravity": 9.81,
    "drag": 0.0,
    "upBias": 0.0,
    "maxBounceCount": 0.0,
    "explodeOnPlayerImpact": 1.0,
    "explodeOnWorldImpact": 1.0,
    "explodeOnLifetime": 0.0,
    "projectileVisualSphere": 1.0,
    "projectileVisualRadius": 0.1
  },
  "damage": 15.0,
  "damage_animation_mode": null,
  "damage_scale": null,
  "enemy_impulse_multiplier": 1.0,
  "fire_delay": 0.008,
  "fire_mode": "semi_auto",
  "headshot_multiplier": 3.0,
  "hitscan": false,
  "magazine_size": 6,
  "melee_contact": {
    "enabled": false,
    "use_weapon_collision_hitbox": false,
    "claim_tolerance_m": 0.75,
    "target_radius_m": 0.9,
    "max_reach_m": 0.0,
    "claim_batch_ticks": 6,
    "occlusion": true,
    "damage_scale": 1.0,
    "force_scale": 1.0
  },
  "model": {
    "path": "assets/objects/weapons/mimita-revolver-v1.glb"
  },
  "network_mode": null,
  "pellet_count": 1,
  "penetration_count": null,
  "penetration_scale": null,
  "pose_id": "revolver",
  "projectile_base_radius": 0.1,
  "projectile_density": null,
  "projectile_lifetime": 2.0,
  "projectile_mass": 0.008,
  "projectile_radius": 0.1,
  "projectile_shape": 0,
  "projectile_speed": 1000.0,
  "recoil": 10.0,
  "recoil_definition": {
    "enabled": true,
    "pitch_per_shot": 1.5,
    "yaw_per_shot": 1.35,
    "roll_per_shot": 1.0,
    "accumulation_per_shot": 1.0,
    "max_accumulation": 0.0,
    "recovery_delay": 0.28,
    "recovery_rate": 0.25,
    "camera_scale": 1.0,
    "camera_ads_scale": 0.85,
    "camera_recovery_rate": 10.0,
    "viewmodel_back_per_shot": 0.18,
    "viewmodel_pitch_per_shot": 1.0,
    "viewmodel_yaw_per_shot": -1.0,
    "viewmodel_roll_per_shot": 3.0,
    "viewmodel_recovery_rate": 10.0,
    "viewmodel_ads_scale": 0.8,
    "arm_pitch_per_shot": -1.0,
    "arm_yaw_per_shot": -2.25,
    "arm_roll_per_shot": -0.8,
    "arm_recovery_rate": 10.0,
    "arm_ads_scale": 0.85
  },
  "reload_time": 1.0,
  "render": null,
  "reserve_ammo": null,
  "self_impulse_multiplier": 1.0,
  "shooter_knockback": 1.0,
  "shooter_knockback_vertical": 0.25,
  "sound": {
    "shoot": "revolvershoot",
    "reload": "revolverreload",
    "hit": "player_hurt",
    "dry_fire": "ui/click",
    "equip": "weapon/revolver/revolverequip",
    "pitch": 0.9,
    "retrigger": true
  },
  "spread": 0.0,
  "square_spread": null,
  "uses_physics_projectile": true,
  "victim_knockback": 0.1,
  "victim_knockback_per_damage": 1.0,
  "victim_knockback_vertical_fraction": 0.1,
  "viewmodel": {
    "enabled": true,
    "position": [
      0.0,
      0.0,
      0.0
    ],
    "rotation_degrees": [
      0.0,
      0.0,
      0.0
    ],
    "attachment": {
      "position": [
        -0.2,
        0.0,
        0.0
      ],
      "rotation_degrees": [
        0.0,
        0.0,
        0.0
      ]
    },
    "scale": [
      1.0,
      1.0,
      1.0
    ]
  },
  "world_impact": {
    "mass_kg": 0.008,
    "density_kg_m3": 7800.0,
    "diameter_m": 0.2,
    "speed_mps": 1000.0,
    "penetration_m": 0.0
  },
  "world_impact_profile": null
}
````

### config/weapons/projectile_shotgun/config.json — lines 1–158

No prior text. Added

````text
{
  "id": "projectile_shotgun",
  "display_name": "Projectile Shotgun",
  "slot": 37,
  "animation_profile": null,
  "animation": null,
  "animations": {
    "fire": {
      "duration": 0.14,
      "position_offset": [
        -0.08,
        0.03,
        -0.18
      ],
      "rotation_offset": [
        -8.0,
        3.0,
        2.0
      ],
      "recover": true
    },
    "reload_pose": {
      "position": [
        0.15,
        -0.35,
        -0.08
      ],
      "rotation": [
        -32.0,
        10.0,
        22.0
      ]
    }
  },
  "beam_thickness": null,
  "beam_world_thickness": null,
  "behavior_type": "projectile",
  "components": null,
  "grenade_effect": null,
  "custom_params": {
    "distanceFalloffStart": 30.0,
    "minDamageFraction": 0.02,
    "falloffExponent": 2.0,
    "limbDamageMultiplier": 0.75,
    "minAngleFactor": 0.15,
    "shootPoseTime": 0.14,
    "equipPoseTime": 0.22,
    "splashRadius": 0.0,
    "gravity": 9.81,
    "drag": 0.0,
    "upBias": 0.0,
    "maxBounceCount": 0.0,
    "explodeOnPlayerImpact": 1.0,
    "explodeOnWorldImpact": 1.0,
    "explodeOnLifetime": 0.0,
    "projectileVisualSphere": 1.0,
    "projectileVisualRadius": 0.1,
    "npcProjectilePellets": 1.0
  },
  "damage": 5.0,
  "damage_animation_mode": null,
  "damage_scale": null,
  "enemy_impulse_multiplier": 1.0,
  "fire_delay": 0.008,
  "fire_mode": "semi_auto",
  "headshot_multiplier": 2.0,
  "hitscan": false,
  "magazine_size": 2,
  "melee_contact": {
    "enabled": false,
    "use_weapon_collision_hitbox": false,
    "claim_tolerance_m": 0.75,
    "target_radius_m": 0.9,
    "max_reach_m": 0.0,
    "claim_batch_ticks": 6,
    "occlusion": true,
    "damage_scale": 1.0,
    "force_scale": 1.0
  },
  "model": {
    "path": "assets/objects/weapons/mimita-shotgun-v1.glb"
  },
  "network_mode": null,
  "pellet_count": 15,
  "penetration_count": null,
  "penetration_scale": null,
  "pose_id": "shotgun",
  "projectile_base_radius": 0.1,
  "projectile_density": null,
  "projectile_lifetime": 2.0,
  "projectile_mass": 0.03,
  "projectile_radius": 0.1,
  "projectile_shape": 0,
  "projectile_speed": 1000.0,
  "recoil": 10.0,
  "recoil_definition": null,
  "reload_time": 1.0,
  "render": null,
  "reserve_ammo": null,
  "self_impulse_multiplier": null,
  "shooter_knockback": 20.0,
  "shooter_knockback_vertical": null,
  "sound": {
    "shoot": "shotgunshoot",
    "reload": "shotgunreload",
    "hit": "player_hurt",
    "dry_fire": "ui/click",
    "equip": "weapon/shotgun/shotgunequip",
    "pitch": 0.8,
    "start_seconds": 0.01,
    "end_seconds": 0.1,
    "retrigger": true
  },
  "spread": 10.0,
  "square_spread": true,
  "uses_physics_projectile": true,
  "victim_knockback": 0.1,
  "victim_knockback_per_damage": 0.2,
  "victim_knockback_vertical_fraction": 0.01,
  "viewmodel": {
    "enabled": true,
    "position": [
      0.0,
      0.0,
      0.5
    ],
    "rotation_degrees": [
      0.0,
      0.0,
      0.0
    ],
    "attachment": {
      "position": [
        0.0,
        0.05,
        -1.5
      ],
      "rotation_degrees": [
        0.0,
        0.0,
        -90.0
      ]
    },
    "scale": [
      1.0,
      1.0,
      1.0
    ]
  },
  "world_impact": {
    "mass_kg": 0.03,
    "density_kg_m3": 7800.0,
    "diameter_m": 0.2,
    "speed_mps": 1000.0,
    "penetration_m": 0.0
  },
  "world_impact_profile": null
}
````

### docs/specs/weapons/projectile/normal-play-variants.md — lines 1–51

No prior text. Added

````text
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
````

### docs/evidence/projectile-variants-20261219.json — lines 1–64

No prior text. Added

````text
{
  "rule": "R-PROJECTILE-VARIANTS-01",
  "initial": {
    "identity": {
      "run_id": "20261219_044512",
      "game_generation": 1384,
      "game_dll_sha256": "b08d8b7684cdd2143935a2c584c2a8371af8882ef4324ee62e2b6f3e60e1b9be",
      "executable_sha256": "f6f5e1f9d7f69d1917fe7fa200e67431abfd52b392f2b4d6648ad5d0f9fbe06f"
    },
    "server_journal": "logs\\2026-12-19\\20261219_044512\\server-01\\events.jsonl",
    "client_journal": "logs\\2026-12-19\\20261219_044512\\client-01\\events.jsonl",
    "counts": {
      "shotgun_npc_projectiles": 921,
      "shotgun_contacts": 764,
      "shotgun_actor_contacts": 477,
      "shotgun_resolved_hits": 53,
      "revolver_spawns": 2
    },
    "shotgun_observed_impact_speed_mps_range": [
      998.8998413085938,
      1001.04931640625
    ],
    "limitations": [
      "NPC path created one projectile per shot before opt-in change.",
      "Revolver actor contact was not observed.",
      "Spawn speed_mps diagnostic reports 3; configured speed is 1000. See issue-609886f10c89."
    ]
  },
  "followup": {
    "identity": {
      "run_id": "20261219_052724",
      "game_generation": 1386,
      "game_dll_sha256": "9b20c78cbce6106cc9ae84fe9d22ecc9db4c4f83e440146637aba06316c4d734",
      "executable_sha256": "f6f5e1f9d7f69d1917fe7fa200e67431abfd52b392f2b4d6648ad5d0f9fbe06f"
    },
    "server_journal": "logs\\2026-12-19\\20261219_052724\\server-01\\events.jsonl",
    "client_journal": "logs\\2026-12-19\\20261219_052724\\client-01\\events.jsonl",
    "counts": {
      "pellets": 60,
      "contacts": 27
    },
    "volley_sizes": [
      15,
      15,
      15,
      15
    ],
    "all_volley_indices_0_through_14": true,
    "limitations": [
      "Short run observed world contacts; no actor contact was captured in this follow-up.",
      "Distinct directions are established by shared builder source; the journal records pellet indices, not velocities."
    ]
  },
  "build": {
    "attempt_id": "game-dll-20261219T052123167756Z-017f5b",
    "generation": 1386,
    "revision": "f89038f31d06cc84d029b8e5651a8ff7a86ebc2b4e39f822c35a1ef7cedcbd18",
    "success": true,
    "seconds": 38.422,
    "postmortem": ".dev/build-timings/game-dll-20261219T052123167756Z-017f5b.json",
    "prior_attempt": "game-dll-20261219T045657281724Z-0b80b4",
    "prior_attempt_terminal_summary": "unavailable"
  }
}
````

### docs/issues/feature/20261219-add-normal-play-projectile-revolver-and-shotgun--issue-262045b7fd88.md — lines 1–56

No prior text. Added

````text
# issue-262045b7fd88: Add normal-play projectile revolver and shotgun with TDM set

## Human report (verbatim, immutable)

> can u make  2 new weapons , revolver normal projectile adn shotgun normal projectile, separate from bloodtest vrsions, like revolver projectile is big like 0.1 radius adn like 1,000 m/s same with shotgun, and they are just projectiles instead of hitscan, and then amke new weaponset that is like tdm weaponset but these wepaons instead of  hitscan revovler/shotgun


## Attempt

### 2026-12-19T04:39:57.962Z — projectile-variants

Source: build (build-request-1f1c75305ea5:requested)
Hypothesis: Publish R-PROJECTILE-VARIANTS-01 network routing
Result: unknown
Files: src/network/network-weapons.cpp
Build: build-request-1f1c75305ea5 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-19T04:41:16.013Z — projectile-variants

<!-- user-context:ctx-789c3942295b -->
Context: `ctx-789c3942295b`
Source reference: `codex-projectile-variants-20261218-request`

> can u make  2 new weapons , revolver normal projectile adn shotgun normal projectile, separate from bloodtest vrsions, like revolver projectile is big like 0.1 radius adn like 1,000 m/s same with shotgun, and they are just projectiles instead of hitscan, and then amke new weaponset that is like tdm weaponset but these wepaons instead of  hitscan revovler/shotgun

## Agent suggestion

### 2026-12-19T04:44:55.919Z — projectile-variants

Build game-dll-20261219T044236784176Z-4743c2 published generation 1384. Postmortem .dev/build-timings/game-dll-20261219T044236784176Z-4743c2.json: 115.363s total, compile 46.975s, link 17s, queue max 23.044s, 3 compiled/784 skipped. Peak CPU 100%, minimum free RAM 480 MB. Largest measured phase compile; shared build already included peer source, avoid another build and run isolated proof after publication. Runtime acceptance pending.

## Agent discussion and suggestions

### 2026-12-19T04:57:08.780Z — projectile-variants

Message: `msg-dcfb052c4519` (message)

Subject: Shared build includes NPC projectile change

My NPC pellet change was saved before your queued request; request coalesced to build-request-b222e75ab1df. Please confirm the sealed manifest includes src/network/server-npcs.cpp or let me know if it needs the next train.

## Agent suggestion

### 2026-12-19T04:57:37.420Z — projectile-variants

Run 20261219_044512 on generation 1384 confirmed both weapons equip, two revolver spawns at configured 1000 m/s, and 764 shotgun contacts including 477 actor contacts from NPCs. The NPC owner created only one projectile per shot. Added opt-in npcProjectilePellets for the new shotgun using the existing pellet builder; legacy Bloodtest definitions remain unchanged. Needs a new live run to prove 15 per shot.

## Agent suggestion

### 2026-12-19T05:29:27.758Z — projectile-variants

Generation 1386 published with revision f89038f. Follow-up run 20261219_052724 recorded four NPC shotgun volleys of 15 unique pellet indices 0–14, 60 spawns and 27 world contacts. No actor contact in this short run. Evidence docs/evidence/projectile-variants-20261219.json. Postmortem game-dll-20261219T052123167756Z-017f5b: 38.422s total, 5.031s object scan, 9.094s link; peak CPU 98%, minimum RAM 1881 MB. Suggestion is inspect cache freshness/index prewarm and avoid concurrent load. Previous shared attempt had no terminal summary; successor published same revision. Existing Bloodtest remains opt-out.
````

### docs/issues/bug/20261219-projectile-spawn-speed-diagnostic-reports-vector-issue-609886f10c89.md — lines 1–5

No prior text. Added

````text
# issue-609886f10c89: Projectile spawn speed diagnostic reports vector dimension

## Human report (verbatim, immutable)

> Run 20261219_044512 recorded speed_mps=3 for projectile_revolver while configured_speed_mps=1000.
````

### Existing source and configuration

Unified diffs give old and new line ranges and exact text. NPC block indentation changed with the new loop.

```diff
diff --git a/config/weaponsets.json b/config/weaponsets.json
index e38136400..0ff71afa4 100644
--- a/config/weaponsets.json
+++ b/config/weaponsets.json
@@ -337,0 +338,16 @@
+    },
+    {
+      "id": 36,
+      "key": "tdm_projectile",
+      "name": "Team Deathmatch Projectile",
+      "description": "TDM loadout with projectile revolver and shotgun.",
+      "weapons": [
+        "projectile_revolver",
+        "projectile_shotgun",
+        "rocket_launcher",
+        "swordsword",
+        "chainsaw",
+        "mace",
+        "deathball",
+        "nothing"
+      ]
diff --git a/src/network/network-weapons.cpp b/src/network/network-weapons.cpp
index de925372a..b3d834ba9 100644
--- a/src/network/network-weapons.cpp
+++ b/src/network/network-weapons.cpp
@@ -54,6 +54,2 @@ uint8_t networkWeaponTypeForDefinition(const WeaponDefinition& definition)
-    if (definition.id == "projectile_rifle" ||
-        definition.id == "bloodtest_revolver" ||
-        definition.id == "bloodtest_shotgun" ||
-        // todo figure out why this was added i just saw jorj 2026 11 24 0324 as of  
-        definition.id == "bloodtest_ak47" ||
-        definition.id == "bloodtest_judgement")
+    // R-PROJECTILE-VARIANTS-01: projectile firearms share direct-hit routing.
+    if (definition.behaviorType == WeaponBehaviorType::Projectile)
diff --git a/src/network/server-npcs.cpp b/src/network/server-npcs.cpp
index ccf38a072..1537d1a7b 100644
--- a/src/network/server-npcs.cpp
+++ b/src/network/server-npcs.cpp
@@ -51,0 +52 @@
+#include "combat/weapon-execution.h"
@@ -1508,18 +1509,5 @@ static void broadcastNpcFiring(SOCKET sock,
-            ServerProjectile projectile;
-            projectile.id = nextProjectileId++;
-            if (nextProjectileId == 0) nextProjectileId = 1;
-            projectile.ownerPlayerId = 0; // NPC (not a player)
-            projectile.ownerNpcId = n.id; // the NPC that fired this
-            projectile.fireSerial = 0;
-            projectile.weaponType = netWeapon;
-            projectile.weaponDefNetworkId =
-                MimitaNet::weaponDefNetworkIdFor(wdef->id);
-            projectile.position = origin;
-            projectile.previousPosition = origin;
-
-            float speed = wdef->projectileSpeed > 0.0f ? wdef->projectileSpeed : 40.0f;
-            float upBias = cp("upBias", 0.0f);
-            projectile.velocity = dir * speed + glm::vec3(0.0f, 0.0f, upBias);
-
-            projectile.rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
-            if (netWeapon == NETWORK_WEAPON_GRENADE_LAUNCHER)
+            // R-PROJECTILE-VARIANTS-01: preserve legacy NPC fire unless opted in.
+            glm::vec3 pelletDirections[MAX_PELLETS_PER_BLAST]{};
+            int pelletCount = 1;
+            pelletDirections[0] = dir;
+            if (cp("npcProjectilePellets", 0.0f) > 0.0f)
@@ -1527,6 +1515,3 @@ static void broadcastNpcFiring(SOCKET sock,
-                glm::vec3 forward = glm::length(dir) > 0.0001f ? dir : glm::vec3(1.0f, 0.0f, 0.0f);
-                glm::vec3 refUp = std::fabs(forward.z) < 0.99f
-                    ? glm::vec3(0.0f, 0.0f, 1.0f)
-                    : glm::vec3(1.0f, 0.0f, 0.0f);
-                glm::vec3 right = glm::normalize(glm::cross(forward, refUp));
-                projectile.angularVelocity = right * cp("angSpeed", 6.0f);
+                const int capacity = std::clamp(wdef->pelletCount, 1, MAX_PELLETS_PER_BLAST);
+                pelletCount = WeaponExecution::buildPelletDirections(
+                    *wdef, dir, tick ^ n.id, pelletDirections, capacity);
@@ -1533,0 +1519,13 @@ static void broadcastNpcFiring(SOCKET sock,
+            for (int pellet = 0; pellet < pelletCount; ++pellet)
+            {
+                ServerProjectile projectile;
+                projectile.id = nextProjectileId++;
+                if (nextProjectileId == 0) nextProjectileId = 1;
+                projectile.ownerPlayerId = 0; // NPC (not a player)
+                projectile.ownerNpcId = n.id; // the NPC that fired this
+                projectile.fireSerial = 0;
+                projectile.weaponType = netWeapon;
+                projectile.weaponDefNetworkId =
+                    MimitaNet::weaponDefNetworkIdFor(wdef->id);
+                projectile.position = origin;
+                projectile.previousPosition = origin;
@@ -1535,24 +1533,3 @@ static void broadcastNpcFiring(SOCKET sock,
-            projectile.lifetime = weaponGrenadeTimingConfigured(*wdef)
-                ? weaponGrenadeFuseSeconds(*wdef)
-                : (wdef->projectileLifetime > 0.0f ? wdef->projectileLifetime : 5.0f);
-            projectile.radius = wdef->projectileRadius > 0.0f ? wdef->projectileRadius : 0.3f;
-            projectile.splashRadius = cp("splashRadius", 8.0f);
-            projectile.splashDamage = cp("rocketDirectDamage", 150.0f);
-            projectile.splashEdgeDamage = cp("splashEdgeDamage", -1.0f);
-            projectile.splashExponent = cp("splashExponent", 2.0f);
-            projectile.knockbackStrength = cp("knockbackStrength", 160.0f);
-            projectile.selfKnockbackMultiplier = cp("selfKnockbackMultiplier", 1.0f);
-            projectile.gravity = cp("gravity", 20.0f);
-            projectile.drag = cp("drag", 0.15f);
-            projectile.restitution = cp("bounceRestitution", 0.35f);
-            projectile.friction = cp("bounceFriction", 0.5f);
-            projectile.armingDistance = cp("armingDistance", 2.0f);
-            projectile.armingTime = cp("armingTime", 0.0f);
-            projectile.minBounceSpeed = cp("minBounceSpeed", 0.1f);
-            projectile.angularDrag = cp("angularDrag", 0.3f);
-            projectile.maxBounceCount = (int)cp("maxBounceCount", 10.0f);
-            projectile.explodeOnPlayerImpact = cp("explodeOnPlayerImpact", 1.0f) > 0.0f;
-            projectile.explodeOnWorldImpact = cp("explodeOnWorldImpact", 0.0f) > 0.0f;
-            projectile.explodeOnLifetime = cp("explodeOnLifetime", 1.0f) > 0.0f;
-            projectile.splashLineOfSight = true;
-            projectile.spawnTick = tick;
+                float speed = wdef->projectileSpeed > 0.0f ? wdef->projectileSpeed : 40.0f;
+                float upBias = cp("upBias", 0.0f);
+                projectile.velocity = pelletDirections[pellet] * speed + glm::vec3(0.0f, 0.0f, upBias);
@@ -1560,24 +1537,10 @@ static void broadcastNpcFiring(SOCKET sock,
-            ProjectileSpawnEventPacket spawn{};
-            spawn.header.type = PACKET_PROJECTILE_SPAWN_EVENT;
-            spawn.header.tick = tick;
-            spawn.projectileId = projectile.id;
-            spawn.ownerPlayerId = 0;
-            spawn.fireSerial = 0;
-            spawn.weapon = netWeapon;
-            spawn.weaponDefNetworkId = projectile.weaponDefNetworkId;
-            spawn.posX = projectile.position.x;
-            spawn.posY = projectile.position.y;
-            spawn.posZ = projectile.position.z;
-            spawn.velX = projectile.velocity.x;
-            spawn.velY = projectile.velocity.y;
-            spawn.velZ = projectile.velocity.z;
-            spawn.rotX = projectile.rotation.x;
-            spawn.rotY = projectile.rotation.y;
-            spawn.rotZ = projectile.rotation.z;
-            spawn.rotW = projectile.rotation.w;
-            spawn.angVelX = projectile.angularVelocity.x;
-            spawn.angVelY = projectile.angularVelocity.y;
-            spawn.angVelZ = projectile.angularVelocity.z;
-            spawn.spawnTick = tick;
-            spawn.lifetime = projectile.lifetime;
-            spawn.radius = projectile.radius;
+                projectile.rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
+                if (netWeapon == NETWORK_WEAPON_GRENADE_LAUNCHER)
+                {
+                    glm::vec3 forward = glm::length(dir) > 0.0001f ? dir : glm::vec3(1.0f, 0.0f, 0.0f);
+                    glm::vec3 refUp = std::fabs(forward.z) < 0.99f
+                        ? glm::vec3(0.0f, 0.0f, 1.0f)
+                        : glm::vec3(1.0f, 0.0f, 0.0f);
+                    glm::vec3 right = glm::normalize(glm::cross(forward, refUp));
+                    projectile.angularVelocity = right * cp("angSpeed", 6.0f);
+                }
@@ -1585 +1548,24 @@ static void broadcastNpcFiring(SOCKET sock,
-            projectiles[projectile.id] = projectile;
+                projectile.lifetime = weaponGrenadeTimingConfigured(*wdef)
+                    ? weaponGrenadeFuseSeconds(*wdef)
+                    : (wdef->projectileLifetime > 0.0f ? wdef->projectileLifetime : 5.0f);
+                projectile.radius = wdef->projectileRadius > 0.0f ? wdef->projectileRadius : 0.3f;
+                projectile.splashRadius = cp("splashRadius", 8.0f);
+                projectile.splashDamage = cp("rocketDirectDamage", 150.0f);
+                projectile.splashEdgeDamage = cp("splashEdgeDamage", -1.0f);
+                projectile.splashExponent = cp("splashExponent", 2.0f);
+                projectile.knockbackStrength = cp("knockbackStrength", 160.0f);
+                projectile.selfKnockbackMultiplier = cp("selfKnockbackMultiplier", 1.0f);
+                projectile.gravity = cp("gravity", 20.0f);
+                projectile.drag = cp("drag", 0.15f);
+                projectile.restitution = cp("bounceRestitution", 0.35f);
+                projectile.friction = cp("bounceFriction", 0.5f);
+                projectile.armingDistance = cp("armingDistance", 2.0f);
+                projectile.armingTime = cp("armingTime", 0.0f);
+                projectile.minBounceSpeed = cp("minBounceSpeed", 0.1f);
+                projectile.angularDrag = cp("angularDrag", 0.3f);
+                projectile.maxBounceCount = (int)cp("maxBounceCount", 10.0f);
+                projectile.explodeOnPlayerImpact = cp("explodeOnPlayerImpact", 1.0f) > 0.0f;
+                projectile.explodeOnWorldImpact = cp("explodeOnWorldImpact", 0.0f) > 0.0f;
+                projectile.explodeOnLifetime = cp("explodeOnLifetime", 1.0f) > 0.0f;
+                projectile.splashLineOfSight = true;
+                projectile.spawnTick = tick;
@@ -1587,14 +1573,24 @@ static void broadcastNpcFiring(SOCKET sock,
-            if (netWeapon == NETWORK_WEAPON_GRENADE_LAUNCHER) {
-                StructuredLogger::instance().writeEvent(
-                    StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
-                    "npc.grenade-projectile-created", std::to_string(n.id),
-                    "projectile_spawn", tick,
-                    nlohmann::json{{"actor", n.id}, {"projectile_id", projectile.id},
-                                   {"weapon", wdef->id},
-                                   {"position", {projectile.position.x, projectile.position.y,
-                                                  projectile.position.z}},
-                                   {"velocity", {projectile.velocity.x, projectile.velocity.y,
-                                                  projectile.velocity.z}},
-                                   {"lifetime", projectile.lifetime}},
-                    __FILE__, __LINE__, __FUNCTION__);
-            }
+                ProjectileSpawnEventPacket spawn{};
+                spawn.header.type = PACKET_PROJECTILE_SPAWN_EVENT;
+                spawn.header.tick = tick;
+                spawn.projectileId = projectile.id;
+                spawn.ownerPlayerId = 0;
+                spawn.fireSerial = 0;
+                spawn.weapon = netWeapon;
+                spawn.weaponDefNetworkId = projectile.weaponDefNetworkId;
+                spawn.posX = projectile.position.x;
+                spawn.posY = projectile.position.y;
+                spawn.posZ = projectile.position.z;
+                spawn.velX = projectile.velocity.x;
+                spawn.velY = projectile.velocity.y;
+                spawn.velZ = projectile.velocity.z;
+                spawn.rotX = projectile.rotation.x;
+                spawn.rotY = projectile.rotation.y;
+                spawn.rotZ = projectile.rotation.z;
+                spawn.rotW = projectile.rotation.w;
+                spawn.angVelX = projectile.angularVelocity.x;
+                spawn.angVelY = projectile.angularVelocity.y;
+                spawn.angVelZ = projectile.angularVelocity.z;
+                spawn.spawnTick = tick;
+                spawn.lifetime = projectile.lifetime;
+                spawn.radius = projectile.radius;
@@ -1602,6 +1598,16 @@ static void broadcastNpcFiring(SOCKET sock,
-            // Broadcast to ALL players (NPC has no "shooter client" to skip)
-            for (const auto& pe : players)
-            {
-                serverSendToPlayer(sock, pe.second, &spawn, sizeof(spawn));
-                ++totalPacketsOut;
-            }
+                projectiles[projectile.id] = projectile;
+
+                if (netWeapon == NETWORK_WEAPON_GRENADE_LAUNCHER) {
+                    StructuredLogger::instance().writeEvent(
+                        StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
+                        "npc.grenade-projectile-created", std::to_string(n.id),
+                        "projectile_spawn", tick,
+                        nlohmann::json{{"actor", n.id}, {"projectile_id", projectile.id},
+                                       {"weapon", wdef->id},
+                                       {"position", {projectile.position.x, projectile.position.y,
+                                                      projectile.position.z}},
+                                       {"velocity", {projectile.velocity.x, projectile.velocity.y,
+                                                      projectile.velocity.z}},
+                                       {"lifetime", projectile.lifetime}},
+                        __FILE__, __LINE__, __FUNCTION__);
+                }
@@ -1609,5 +1615,6 @@ static void broadcastNpcFiring(SOCKET sock,
-            DBG(NpcCombat, "npc=%u weapon=%s projectileId=%u "
-                "position=(%.2f,%.2f,%.2f) velocity=(%.2f,%.2f,%.2f)",
-                n.id, wdef->id.c_str(), projectile.id,
-                projectile.position.x, projectile.position.y, projectile.position.z,
-                projectile.velocity.x, projectile.velocity.y, projectile.velocity.z);
+                // Broadcast to ALL players (NPC has no "shooter client" to skip)
+                for (const auto& pe : players)
+                {
+                    serverSendToPlayer(sock, pe.second, &spawn, sizeof(spawn));
+                    ++totalPacketsOut;
+                }
@@ -1615,15 +1622,24 @@ static void broadcastNpcFiring(SOCKET sock,
-            StructuredLogger::instance().writeEvent(
-                StructuredCategory::Weapons, StructuredLevel::Important,
-                "npc.projectile-created", std::to_string(projectile.id),
-                "authoritative NPC projectile spawned", tick,
-                nlohmann::json{
-                    {"projectile_id", projectile.id},
-                    {"owner_npc_id", n.id},
-                    {"weapon", wdef->id},
-                    {"weapon_def_network_id", projectile.weaponDefNetworkId},
-                    {"lifetime", projectile.lifetime},
-                    {"explode_on_world", projectile.explodeOnWorldImpact},
-                    {"explode_on_lifetime", projectile.explodeOnLifetime},
-                    {"pass_through_world", cp("passThroughWorld", 0.0f) > 0.0f},
-                    {"pass_through_actors", cp("passThroughActors", 0.0f) > 0.0f}},
-                __FILE__, __LINE__, __FUNCTION__);
+                DBG(NpcCombat, "npc=%u weapon=%s projectileId=%u "
+                    "position=(%.2f,%.2f,%.2f) velocity=(%.2f,%.2f,%.2f)",
+                    n.id, wdef->id.c_str(), projectile.id,
+                    projectile.position.x, projectile.position.y, projectile.position.z,
+                    projectile.velocity.x, projectile.velocity.y, projectile.velocity.z);
+
+                StructuredLogger::instance().writeEvent(
+                    StructuredCategory::Weapons, StructuredLevel::Important,
+                    "npc.projectile-created", std::to_string(projectile.id),
+                    "authoritative NPC projectile spawned", tick,
+                    nlohmann::json{
+                        {"projectile_id", projectile.id},
+                        {"pellet_index", pellet},
+                        {"pellet_count", pelletCount},
+                        {"owner_npc_id", n.id},
+                        {"weapon", wdef->id},
+                        {"weapon_def_network_id", projectile.weaponDefNetworkId},
+                        {"lifetime", projectile.lifetime},
+                        {"explode_on_world", projectile.explodeOnWorldImpact},
+                        {"explode_on_lifetime", projectile.explodeOnLifetime},
+                        {"pass_through_world", cp("passThroughWorld", 0.0f) > 0.0f},
+                        {"pass_through_actors", cp("passThroughActors", 0.0f) > 0.0f}},
+                    __FILE__, __LINE__, __FUNCTION__);
+            }
```

### docs/issues/README.md

The generated index had no prior text for these new rows. Other existing edits were preserved.

Line 15 added

```text
| issue-262045b7fd88 | new | feature | normal | - | Add separate normal-play projectile definitions and a TDM-derived set. | feature/20261219-add-normal-play-projectile-revolver-and-shotgun--issue-262045b7fd88.md |
```

Line 18 added

```text
| issue-609886f10c89 | new | bug | normal | - | The spawn event logs velocity.length(), which for the GLM vector returns its dimension. | bug/20261219-projectile-spawn-speed-diagnostic-reports-vector-issue-609886f10c89.md |
```

