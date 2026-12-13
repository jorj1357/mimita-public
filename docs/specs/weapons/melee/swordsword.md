# Swordsword

**Status:** Desired behavior contract. The source and live runtime have not been
verified against this complete contract.

## Purpose

Define how Swordsword looks, animates, contacts actors, deals damage, and works
for both players and NPCs across three selectable combat modes. Modes 1 and 2
use ordinary health-and-damage rules. Mode 3 uses the existing SSBM-style
percent/knockback rules when selected by that game mode.

**Audience:** gameplay and networking implementers, animation authors, and
reviewers validating Swordsword behavior.

**This document does not define** the generic collision solver, network packet
formats, animation file schema, or the general damage/team policy. It defines
how Swordsword uses those shared systems.

This document owns Swordsword-specific behavior. Reusable physical-contact and
authoritative damage rules remain in [`weapons.md`](weapons.md) and
[`networking.md`](../networking/networking.md). Shared animation asset and
playback rules remain in [`animations.md`](../animations/animations.md).

## Decision log

### 2026-12-13 — Preserve Mode 1 and add swing/lunge and SSBM-style modes

Decision: SwordSword has three selectable behavior modes. Mode 1 preserves the
existing continuous physical-contact behavior. Mode 2 is a click-triggered
swing with a second-click lunge when the second primary click occurs within 30
client action ticks. Mode 3 is a 3D SSBM-style sword-fighter move set inspired
by Marth. All modes use the same generic weapon attack request, shared
animation/contact systems, and authoritative result path; no mode gets a
weapon-specific packet or damage owner. The in-game animation editor must be
able to author and preview the move poses and make blade/hit-volume overlap
readable. The user request and implementation gaps are tracked by
`issue-b3d7a9a0efb8`. Exact lunge impulse/reach, Mode 3 move list, selection UI,
and presentation treatment remain open tuning/authoring decisions.

## Mode 1 — Existing continuous physical contact

- Use the model currently assigned to Swordsword in the active weapon
  definition. This mode does not require a new model.
- The sword is a real, continuously damaging physical weapon. Its visible blade
  and actor-contact shape follow the same weapon transform.
- Clicking selects an animation. It does not create or enable damage: contact
  can damage a target even when no attack button is pressed.
- A single left-click slash adds an additive forward impulse of 3 m/s to the
  wielder in the aim direction. Repeating the click adds the impulse again.
- The double-left heavy slash adds no impulse; it only changes the attack
  animation and applies a 2x damage multiplier during its active window.
- Normal movement and physical responses to world or actor collisions still
  apply. Contact knockback is applied to the target.

## Mode 2 — Click swing and double-click lunge

- A primary click starts a Swordsword slash immediately through the generic
  weapon attack request. The active hit volume follows the authored sword/arm
  motion and damages only during its active action window.
- A second primary click within **30 client action ticks** of the first starts
  the lunge action through the same generic request. It interrupts/replaces the
  current slash animation at the second click's action tick, adds a small
  forward impulse, extends the arm, and moves the sword farther forward so its
  attack reaches farther.
- The first slash begins immediately; a lunge does not wait for a delayed
  single-click confirmation. A contact already confirmed during the first slash
  remains valid when the second click starts the lunge.
- The lunge impulse and additional sword reach are authored move data. They
  must be tuned in the editor/runtime; this spec does not invent numeric values.
- Client recognition uses the fixed client action clock, not render frames. The
  server validates the two request ticks and action identity through the common
  attack path. A script or client cannot grant damage or impulse directly.

## Mode 3 — 3D SSBM-style sword fighter

- SwordSword can be equipped by a dedicated 3D SSBM-style sword-fighter move
  set inspired by Marth. The mode uses the existing SSBM move/action, movement,
  percent, knockback, cancellation, hit-confirmation, and replication owners.
- Each move's authored animation defines the windup, active, recovery, and
  return timeline; its attached hit volume follows the animated weapon/limb and
  is checked only in the active window.
- Player input or a Luau NPC decision selects a move identity. The selected move
  travels through the same generic weapon attack request and shared contact
  referee. The move set defines the action; character identity does not create
  another attack packet, collision path, or damage formula.
- Mode 3's percentage and knockback results are owned by the SSBM mode. Modes 1
  and 2 retain their ordinary health rules.
- The in-game animation editor is a complete authoring path for Mode 3 moves;
  Blender import/export uses the same clip and phase format as another route.

The exact move list, move timings, cancels, special moves, and fighter asset are
open for authoring/play review. Do not claim a particular move or character
asset is implemented from this behavior contract alone.

## Weapon animations and input

The equipped weapon definition selects the poses or clips. Any player or NPC
holding Swordsword uses the Swordsword animation set, regardless of avatar
identity or game mode. Do not require Captain Falcon's avatar or a Melee-mode
role to play these animations.

Players and NPCs use the same animation selection and playback path. A player
button press and an NPC's equivalent AI action resolve to the same Swordsword
animation state. The visible pose and sword transform must be available to the
same actor simulation that supplies the blade contact shape.

Avatar rigs may use a retarget map to fit a shared weapon clip to their body,
but avatar identity does not choose a different weapon move set or prevent a
compatible actor from using Swordsword animations.

Mode 1 retains its existing controls. Mode 2 uses primary click for the slash
and a second primary click within 30 client action ticks for the lunge. Mode 3
maps its input to the equipped SSBM move set; its controls are owned by the
SSBM mode, not by a second SwordSword control map.

| Mode 1 input | Existing Swordsword animation |
|---|---|
| Left click once | Forward slash + 3 m/s aim-direction impulse |
| Left click twice within the existing shared double-click window | Heavy slash, 2x damage while active, no impulse |
| Right click once | Wide left-to-right sweep |
| Right click twice within the existing shared double-click window | Defensive pose, held while RMB remains down |

The shared input/action system owns double-click recognition; Swordsword does
not create a competing timer. In Mode 2, its double-click window is exactly 30
client action ticks. Mode 1 keeps the existing shared window. Mode 2 and Mode 3
actions are usable on the ground and in the air unless the selected move defines
a legal movement restriction.

The defensive pose is a held, front-arc melee block. The sword must physically
touch the incoming melee contact for the block to succeed. While the pose is
held, incoming melee contact inside the front arc is blocked, including contact
from other melee weapons. The pose ends when RMB is released. NPCs enter and
leave the same pose state using their AI action state rather than keyboard
input.

Animation assets still need to be authored for the four input outcomes and the
normal equipped pose. Use the shared animation format and runtime; do not add a
Swordsword-only animator. Animation playback does not decide whether contact
damages a target.

## Contact geometry by mode

Mode 1 Swordsword contact is always active, including during its idle pose,
during each attack animation, and when the wielder is running, falling,
rotating, or being knocked back. There is no attack-active window for Mode 1
damage. Modes 2 and 3 use the move's authored active window; windup, recovery,
idle, and return do not deal attack damage.

Mode 1 uses a capsule along the actual blade, from blade base to blade tip, with
the configured blade thickness. Sweep the blade between its previous and
current fixed-tick transforms so fast movement and rotation do not pass through
an actor between samples. Modes 2 and 3 use the authored move hit volume
attached to the animated limb/sword and sweep it over the authored active ticks.
Every mode tests against shared player/NPC body shapes. Do not substitute the
wielder's root position, an owner-centered radius, a hitscan ray, or a
weapon-specific damage owner.

Use the shared physical-contact weapon system described in
[`weapons.md`](weapons.md). The weapon's existing world-collision configuration
may remain as it is; this feature does not require adding a new
`weaponcollisions.json` entry.

## Damage, force, and sound

Every valid contact uses the shared authoritative actor-damage path and normal
health, death, and kill handling. All four attacker/target pairings are
supported:

- Player damages player.
- Player damages NPC.
- NPC damages player.
- NPC damages NPC.

The server uses the real attacker and target IDs, actor kinds, and teams.
Existing game-mode and team/friendly-fire rules still decide whether a given
pair is allowed to damage each other. A permitted hit can reduce health to zero
and kill the target. Multiple overlapping body parts must not multiply damage:
Swordsword applies at most one selected damage sample per target per fixed tick,
as specified by the shared physical-contact rules.

In Modes 1 and 2, damage and target knockback scale with contact force. Contact
speed and impact angle both contribute: a fast, direct impact deals more damage
and knockback than a slow, glancing touch. The impact sound follows the same
force direction: stronger impacts are louder and lower in pitch; weaker
impacts are quieter and higher in pitch. Use one consistent force result for
damage, knockback, and sound so their feedback agrees. Mode 3 uses the SSBM
move's authored percent/knockback result through the SSBM owner.

The Mode 1 heavy double-left action multiplies contact damage by 2x only while
its active window is open. The Mode 2 lunge uses its own authored contact and
impulse values; the Mode 1 heavy multiplier does not carry into it. Mode 3 uses
SSBM percent/knockback rules when that mode is active.

When two melee weapon contact shapes meet, both attackers receive an opposing
impulse based on contact force. The contact plays a spark effect and a random
metal ricochet sound. More force means more knockback and more force
transferred to both actors. This clash response has a separate pair-scoped
cooldown: at least 6 simulation ticks (100 ms) between repeated clash
responses while the same weapon pair stays in contact. The cooldown gates the
clash impulse, spark, and ricochet together; it does not throttle damage when
a weapon also contacts an actor. Start with fast, responsive weapon styles;
slower, deliberate styles can be added later.

The clash tolerance, cooldown, knockback curve, and effect enables are owned by
`config/collision.json` under `weapon_vs_weapon`; they are not a second copy in
weapon/action configuration. Actor damage and weapon-to-actor knockback remain
owned by the weapon/action configuration. The exact weapon damage bounds, pitch
and volume ranges, Mode 1 double-click window, Mode 2 lunge impulse/reach, and
Mode 3 move values are not settled here. Mode 2's double-click selection window
is 30 client action ticks. Do not invent a second source of truth or treat
placeholder values as approved balance.

## Authority and feedback

Gameplay contact and damage run on the fixed 60 Hz simulation. The server owns
confirmed damage, knockback, health, death, and kill attribution. A client may
show immediate predicted contact feedback, then reconcile it to the server's
confirmed result without duplicating the hit sound or effect. Contact
confirmation identifies the attacker, target, weapon, and simulation tick.

## Acceptance requirements

The feature is ready for human review only after a real runtime scenario shows:

1. In Mode 1, each of the four actor pairings can damage and kill when game-mode team
   rules allow it, with the correct attacker and target credited.
2. In Mode 1, blade contact damages without an attack press, including contact caused by
   the wielder moving into a target and by the target moving into the blade.
3. In Modes 1 and 2, fast, direct contacts produce more damage and knockback, a louder sound,
   and a lower pitch than slow, glancing contacts.
4. In Mode 1, left single/double and right single/double inputs select the four
   existing animations. Holding RMB after the double-right input holds the
   defensive pose; releasing RMB returns to the normal equipped pose and never
   grants blocking behavior.
5. In Mode 1, players and NPCs holding the weapon use the same weapon-selected animation
   states, and the visible blade motion matches the swept contact shape.
6. In Mode 1, a single left-click adds 3 m/s of additive aim-direction impulse. The
   double-left heavy slash adds no impulse and deals 2x contact damage during
   its active window.
7. In Mode 1, right-click performs a wide sweep and double-right enters a held front-arc
   block that succeeds only when the sword physically meets the incoming melee
   contact.
8. Melee-versus-melee contact pushes both actors apart by contact force, plays a
   spark effect, and plays a random metal ricochet sound.
9. In Mode 2, a single primary click starts the slash immediately; a second
   click within exactly 30 client action ticks starts the lunge, extends the
   arm/sword, and applies the authored small forward impulse through shared
   movement. Requests use the generic weapon attack path, and the server
   validates their action ticks and shared contact result.
10. In Mode 3, the sword-fighter move set plays its authored 3D moves through
    the shared SSBM action/percent path; player and Luau-controlled NPC use the
    same move and hit validation.
11. In the in-game editor, the sword pose, phase timing, lunge reach/impulse,
    and active hit volume can be authored, previewed, saved, and reloaded; a
    high-contrast overlay makes the blade, active volume, and overlap with the
    target body easy to see while scrubbing and previewing.

A successful build alone does not prove configuration loading, contact, damage,
animation visibility, or human acceptance. Record source, build, runtime
journal, and visual/gameplay review evidence separately.

## Source-review status

Source inspection on 2026-10-20 found gaps against an earlier contract. The
2026-10-27 behavior update replaces those older gaps with the rules above:

- The continuous animated blade-contact path is the authoritative owner.
- Single-left impulse and double-left heavy damage are explicit action values.
- Right-click sweep and double-right held front-arc block are explicit actions.
- Player and NPC Swordsword use the same action and contact path.

Live runtime proof is still required before claiming acceptance.

## Related specifications

- [`weapons.md`](weapons.md): shared physical-contact weapon, damage, and
  knockback behavior.
- [`networking.md`](../networking/networking.md): server authority and actor
  identity/team data for damage.
- [`animations.md`](../animations/animations.md): shared clip format, avatar
  compatibility, and playback.
- [`melee-weapons.md`](melee-weapons.md): the separate Captain Falcon Melee
  mode move-set system and shared Mode 3 rules. Its percent-based match rules
  apply only when Mode 3 is selected; Modes 1 and 2 use ordinary health.

## Historical notes

The following notes are retained as history. The behavior contract above
contains the current decisions and supersedes earlier tentative suggestions.

### 2026-10-20 user notes

```text
2026 10 20 1928 make  better hmmmmm

ok so now 
well the issue right now is  like spyknife model doens show but that doenst evne relate to this 
but

swordsword
should collide for real with plauers
and npcs
and it should be like
damaging npcs and plaers

npc vs npc, npc vs plr, plr vs plr
all should work

it shoudl be like spyknife where its acive all the time just touch them and they take dmaage with it, scaled with force so , direct angle + fast speed = more dmg more knockback lower hit sound ptich higher volume et c

left click = anim one
double left click = anim two
right click = anim 3 
double right click = defensive pose, hold right click to stay in the pose
as long as rmb is held down after the double clcik that means u are holding the pose
then go back to normal pose 

todo need to make the poses animation things etc dont have tem right now  

need to make sure that npcs cna use this weapon, 
as well as 
npc vs npc
npc vs plr
plr vs plr
all should use the same damage path
bc its actor
actor vs actor damage works 

use the current model
change it so there is no impulse when u do the attakcs

also need a entry in weaponcollisions.json  just put a big box around it 
```

### 2026-10-11 earlier notes

```text
2026 10 11 1417 jorj to do idk what  really makinga  doc for this but i feel it sbetter od  do it like this 

ok so 

swordwsword is awesome
we nede to incldue it again

but the issuesa re

1. no weapon collisions netry for it

2. dash too strong, need to be like idk 10 impulse 
3. animations not right, but htats ok, we need to add like

left click once = slash
left click twice = diffrent slash
right click once = lunge
right click twice = idk diffrent thing
maybe even like a defensive pose

and it doesnt do damage to anyone, we need to do it the same as spyknife jsut like cooler 

and wepaon collisions arent really stellar right now i think

but its whatever, what i mean by that is  jgugernatu on map juggernaut4 colisions its a super tight small map so the LMG knocks u around evrywhere , cant have that
```

The old note's lunge impulse and missing-entry ideas are historical. The
current decisions above supersede them: attacks do not propel the wielder, and
no new collision entry is required.
