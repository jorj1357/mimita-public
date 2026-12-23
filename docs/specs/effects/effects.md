9 6 2026

- End goal  
  - DOCUMENT ALL THIS IN CHANGELOGS, AND CHECK REGRSSIONS, AND DONT DO THINGS THAT ARE REGRESSIONS   
    - Log regression once u figure this out so we know exactly what made it do bad behavior and what fixed it and how to not do that again   
  - Effects exist in the world,   
    - and are called with the same exact paths for in game as they are for replay,   
    - so exporting the replay shows exactly what u saw in the game  
    -  from a tick to tick perspective   
  - Writing this because currently  
    - There is a backface culling issue 9 6 2026 1114 idk why need to investigate  
      - Needs to be fixde, then written in regressions  why it failed  
      - I see the backsides of  effects, but the front side is culled and i cant see the front  
      - Need it to be flippewd   
    - No effects show in exported replays   
      - No damage numbrs  
      - No getting shot/hit effects  
      - No server disagree effects/text from those effects  
      - No dash, landing, walking, moving, world impact spark effects   
    - unconfirmed/other  
      - Chat might not show? Not sure . whole chat needs to show in the replay, and show the typing indicator in the chat at top left , and also a typing indicator above the users head   
      - Link to chat spec [journal v38 MiMITA plan v6](https://docs.google.com/document/d/1uTxOkciwKHtSzBm4rKxxMqMshNGttK9TOk8ju3uBu-E/edit?tab=t.w7dhicb7w67a)   
- Effects for everything   
  - Walking  
  - Jumping  
  - Air jump  
  - Dash  
  - Hitting the ground  
  - Shooting someone   
    - Damage numbers  
    - A elongated sphere that is like along the direction u hit them from  
  - Firing a gun  
    - White sphere that exists for 1 single tick  
      - Hot reloadable  
    - Actual dynamic lighting that exists super quick  
      - HOT RELOADABLE AS WELL\!\!\!\!  
    - Tracer   
      - Defined here hot reloadable, for now defined here 9 6 2026 1115 C:\\mimita-priv-v8\\config\\weapon-tracers.json  
    - Shooting sound  
      - Current: plays a new sound every time  
      - Desired:   
        - One sound, that just goes from   
        - Imagine   
        - Fired at tick 12, tick 15, and tick 16  
        - Old: mkes a new sound that plays entirely each tick, so u hear overlapping  
        - New:  
        - One single sound, that   
        - Tick 12: start playing at 0 sec  
        - Tick 12-14: playing,  
        - Tick 15: go back to 0 sec, and plau again  
        - Tick 16: go back to 0 sec , and play again  
        - Tick 16and on: if no firing again, just let it finish its sound  
  - Firing rocket launcher/missile  
    - Same as above, but smoke/stylized low poly smoke for it , and rocket launcher projectile, and explosion is a big red spehre that exists for like 3 ticks matbe, so it shows super qcik the hitbox of the rocket launcher   
  - Melee  
    - Reuse the stretched spheres and damage numbrs that show rigt now, for each hit  
    - Melee also should be limited only by the tick rate, u can hit 1 time per tick with no cooldown. So u can hit 60 times in 1 second, that should be allowed and legal and encouraged, so u can see the client sided hit effects, super fast  
      - But server doesnt receive all this at once, it receives batched, so it doesn thave to work sooo ohard  
      - And other clients just predict the damage i think? Idk needs more work, and better networking spec doc [journal v38 MiMITA plan v6](https://docs.google.com/document/d/1uTxOkciwKHtSzBm4rKxxMqMshNGttK9TOk8ju3uBu-E/edit?tab=t.o3bdxu8eurs)  here  
  - Hitting the world  
    - Collisions from like , future physical objects \= debris happens  
    - Projectiles hit the world \= debris and effects, scaled with how fast it hit the surface and how direct the angle is it hit it from   
    - Plr bod parts should also have these hit effects as well from hitting the world, like little shockwaves or dust plumes or sparks should show   
- Replays  
  - Effects seem to not show in replays, why?  
    - 9 6 2026 1116 something to do with bakcface culling and stuff we did ?   
    - Check git diff but honestly not sure 

# **MiMITA Effects, Replay Determinism & Regression Specification**

**Date:** 09-06-2026  
**Status:** Desired behavior \+ current issues \+ regression requirements

---

# **1\. End Goal**

MiMITA effects must have **one implementation path**.

There must NOT be separate implementations such as:

```
LiveGunEffect
ReplayGunEffect
LiveExplosion
ReplayExplosion
```

Instead:

```
Gameplay / Client Experience
        ↓
Effect Event
        ↓
Shared Effects System
        ↓
Visible Effect
```

A replay records the event:

```
Replay
    ↓
Same Effect Event
    ↓
Same Shared Effects System
    ↓
Same Visible Effect
```

The fundamental rule is:

> **Same event \+ same tick \+ same seed \+ same configuration \= same visuals.**

The replay should reproduce what that specific player's client actually experienced, **not reconstruct a separate approximation of it**.

For V1, replays represent the recorded player's POV.

A future replay mode may reconstruct the server-authoritative version of events, but that is separate and out of scope here.

MiMITA does not currently need a full ECS or complicated new architecture just to accomplish this. Implement the smallest event system necessary to satisfy this behavior.

---

# **2\. Shared Event Architecture**

Effects should be generated from events rather than recording every individual visual object into the replay.

Example:

```
tick = 1042
event = PlayerHit
attacker = PlayerA
victim = PlayerB
damage = 35
position = X,Y,Z
direction = X,Y,Z
seed = 92841
```

That event goes through the shared effects system:

```
PlayerHit Event
      ↓
Effects System
      ├── damage number
      ├── stretched hit sphere
      ├── particles
      ├── sound
      └── other configured visuals
```

The replay records the event and enough information to reproduce it.

It should NOT need to record:

```
particle 1 moved here
particle 2 moved here
particle 3 moved here
...
```

Instead:

```
event + tick + seed + configuration
```

should reproduce the effect.

Random effects should eventually use deterministic seeds.

MiMITA does not currently have to already possess a global seed system. Add the smallest deterministic mechanism needed for effects.

Presentation systems should remain logically separate:

```
Effects
Audio
Chat
UI
Typing indicators
```

But all of them should follow the same replay principle:

> **Record the event/state needed to reproduce what the player experienced, then replay it through the same normal implementation.**

Do not create separate replay-only versions of these systems.

---

# **3\. Effect Definitions**

The effects system should support at least these gameplay events.

## **Movement**

```
Walking
Jumping
Air jump
Dash
Landing / hitting ground
```

## **Player Hit**

When a player is hit:

```
damage number
stretched / elongated sphere in hit direction
configured hit effects
```

These should use the existing stretched-sphere/damage-number behavior where appropriate rather than unnecessarily creating another system.

Damage-number size is damage-scaled and hot-reloadable through
`config/hitfx.json`:

```text
damage 1    -> small
damage 100  -> larger
damage 200+ -> largest configured tier
```

The scale is piecewise linear between configurable low/mid/high damage anchors
and low/mid/high size multipliers. Healing and percentage displays keep their
own presentation and do not use the damage tier scale. A shotgun shot shows one
aggregate number for all pellets that hit the target; it must not show one zero
number per pellet.

## **Gun Fire**

Firing a gun should support:

```
1-tick white sphere / muzzle effect
dynamic muzzle lighting
tracer
shooting sound
```

The muzzle effect and dynamic lighting must be hot reloadable.

Tracer configuration currently exists at:

```
C:\mimita-priv-v8\config\weapon-tracers.json
```

## **Gun Sound Behavior**

Do NOT create overlapping copies of the same firing sound every time a weapon fires.

Desired example:

```
Fire tick 12:
sound begins at 0 seconds

Ticks 13-14:
same sound continues

Fire tick 15:
same sound restarts from 0 seconds

Fire tick 16:
same sound restarts from 0 seconds

No more firing:
sound continues normally until finished
```

Conceptually:

```
one weapon firing sound source
        ↓
new shot
        ↓
restart that source at t=0
```

## **Rocket / Missile**

Rocket firing uses the normal shared weapon effects where applicable, plus:

```
rocket projectile
stylized low-poly smoke trail
rocket-specific effects
explosion
```

The explosion should initially show a large red sphere representing the explosion/hit volume for a very short tick-based duration, approximately 3 ticks unless later tuned.

## **Melee**

Reuse:

```
stretched hit sphere
damage number
hit effects
```

Melee may produce one legitimate client-side hit per simulation tick.

At 60 Hz:

```
maximum temporal resolution = 60 hits/second
```

Do not add an arbitrary visual cooldown merely to reduce the frequency.

Networking/batching for extremely rapid melee events belongs in the networking specification rather than being independently invented here.

## **World Impacts**

World collisions should eventually generate effects based on information such as:

```
impact velocity
impact direction
surface normal
impact angle
object/material
```

This applies to:

```
projectiles hitting world
physical objects hitting world
player body parts hitting world
future debris/destruction
```

Possible effects include:

```
debris
dust
sparks
shockwaves
impact particles
```

---

# **4\. Replay Desired Behavior**

The exported replay should reproduce the recorded player's experience **tick by tick**.

If the player saw an effect during live gameplay at tick `T`, replaying tick `T` should produce that same effect through the same shared system.

This includes:

```
movement effects
jump effects
air-jump effects
dash effects
landing effects

weapon firing effects
muzzle effects
dynamic lights
tracers
weapon sounds

damage numbers
player-hit effects
world-hit effects

rocket projectiles
rocket smoke
explosions

melee effects

server-disagree effects/text

chat
typing indicators
```

Chat must reproduce the entire chat history/timeline relevant to the replay.

Typing state should also reproduce:

```
typing indicator in top-left chat UI
typing indicator above player's head
```

Chat behavior is defined separately in the MiMITA chat specification and should be reused rather than reimplemented specifically for replay.

## **Predicted Client Events**

The replay represents **what the recorded client experienced**.

Example:

```
Tick 500:
client predicts rocket hit
→ hit effect appears

Tick 506:
server disagrees
→ disagreement/correction effect appears
```

Replay should reproduce:

```
Tick 500:
predicted hit effect

Tick 506:
server-disagree effect
```

Do NOT silently rewrite this into the server's final version of reality.

A future server-perspective replay mode can do that separately.

---

# **5\. Current Known Problems — 09-06-2026**

These are **observations**, not automatically confirmed root causes.

## **Effect Face/Culling Problem**

Observed at approximately 09-06-2026 11:14:

```
OBSERVED:

Some effects appear to have their visible orientation reversed.

The backside can be seen.
The expected front-facing side appears culled/invisible.
The desired behavior appears to require the opposite orientation.
```

Current hypothesis:

```
HYPOTHESIS — UNCONFIRMED

Possible causes include:

- face winding
- normals
- backface culling state
- transform handedness
- effect geometry generation
- renderer state
- another rendering change
```

Do NOT write:

```
ROOT CAUSE:
backface culling
```

until investigation proves that.

The root cause is currently:

```
ROOT CAUSE:
UNKNOWN / UNCONFIRMED
```

Investigation should include relevant recent Git diffs and comparison against the last known-good version.

Once the exact cause is demonstrated:

1. Fix it.  
2. Determine the responsible change/code path.  
3. Document the root cause.  
4. Document why the fix works.  
5. Add an automated regression test.  
6. Record the last-known-good and first-known-bad commits where possible.

## **Effects Missing From Exported Replays**

Currently observed missing or potentially missing:

```
damage numbers
getting-shot/player-hit effects
server-disagree effects/text
dash effects
landing effects
walking/movement effects
world-impact sparks/effects
other gameplay effects
```

Chat replay behavior is currently unconfirmed and must be tested.

Do not assume the culling problem caused the replay problem.

Treat these as separate hypotheses until evidence demonstrates a shared cause.

---

# **6\. Determinism & Tick Rules**

Effect timing must be based on simulation/replay ticks rather than rendered frames.

At the current 60 Hz simulation rate:

```
1 second = 60 ticks
```

Example:

```
effect begins = tick 500
effect lifetime = 3 ticks

visible:
500
501
502

finished:
503
```

A machine rendering at:

```
30 FPS
60 FPS
144 FPS
300 FPS
```

should still observe the same underlying effect timeline.

Rendering frequency may differ.

Simulation/replay state must not.

## **Deterministic Randomness**

Randomized visual effects should receive a deterministic seed.

Conceptually:

```
EffectEvent {
    tick
    type
    position
    direction
    seed
    ...
}
```

Therefore:

```
same event
+ same tick
+ same seed
+ same configuration
=
same generated effect
```

Do not build a giant ECS or engine rewrite solely to accomplish this.

Start with the smallest deterministic event mechanism that works.

---

# **7\. Automatic Effect Tests**

Every important effect should have a small deterministic test/demo scenario.

Conceptually:

```
tests/effects/
    walking
    jump
    air-jump
    dash
    landing

    gun-fire
    player-hit
    world-hit

    rocket-fire
    rocket-trail
    rocket-explosion

    melee-hit
    server-disagree

    chat
    typing-indicator
```

This structure is conceptual. Exact repository paths should follow the existing repository architecture rather than creating unnecessary organization.

Each effect should be tested at three levels.

## **Level 1 — Event Test**

Prove that the correct event happened.

Example:

```
Fire weapon at tick 100

EXPECTED:
GunFire event exists at tick 100.
```

## **Level 2 — State Test**

Prove the effect system created the expected effect state.

Example:

```
GunFire event at tick 100

EXPECTED:
muzzle effect exists
tracer exists
sound restart occurs
dynamic light exists
```

Then replay the same event:

```
EXPECTED:
same effect types
same tick
same position
same direction
same seed
same lifetime
same relevant configuration
```

## **Level 3 — Visual Test**

Render a tiny deterministic known-good scene.

Compare the result against a known-good visual reference or another robust visual assertion.

This is particularly important for bugs such as:

```
front face invisible
back face visible
incorrect winding
wrong effect orientation
missing effect
incorrect color
incorrect position
```

Do not rely exclusively on screenshot comparison.

Event and state tests should catch structural problems even when minor rendering differences make image comparison noisy.

---

# **8\. Regression Logging**

Every regression that can reasonably be understood should become permanent project knowledge.

A regression entry should contain:

```
REGRESSION ID

DATE/TIME

OBSERVED BAD BEHAVIOR

EXPECTED BEHAVIOR

LAST KNOWN GOOD COMMIT

FIRST KNOWN BAD COMMIT

ROOT CAUSE

RESPONSIBLE FILES / CODE PATH

FIX

AUTOMATED TEST ADDED

HOW THE TEST WOULD HAVE CAUGHT IT

PROOF THE FIX WORKS
```

If information is unknown, explicitly write:

```
UNKNOWN
UNCONFIRMED
NOT YET ISOLATED
```

Never invent the answer merely to complete the regression entry.

## **Regression Lifecycle**

```
Bug observed
    ↓
Record observation
    ↓
Reproduce
    ↓
Investigate
    ↓
Find demonstrated root cause
    ↓
Fix
    ↓
Add regression test
    ↓
Verify live behavior
    ↓
Verify replay behavior
    ↓
Document cause + fix
    ↓
Regression permanently protected
```

A hypothesis is not a root cause.

For example:

```
BAD:

ROOT CAUSE:
Backface culling.

GOOD:

OBSERVED:
Front-facing portion invisible while backside visible.

HYPOTHESIS:
Possibly culling/winding/normals.

ROOT CAUSE:
UNCONFIRMED.
```

Once demonstrated, replace `UNCONFIRMED` with the actual cause and evidence.

The goal is to log **as many meaningful regressions as reasonably possible**, especially recurring failures or failures in shared systems.

---

# **9\. No-Regression Change Rule**

A code change is not successful merely because the feature being edited now works.

Before changing shared effects/replay/rendering code:

```
run relevant regression tests
        ↓
establish known-good baseline
        ↓
make change
        ↓
run tests again
```

If:

```
editing gun effect
        ↓
gun effect improves
        ↓
world-hit effect breaks
```

then the gun-effect change is **NOT ACCEPTABLE**.

Do not merge/accept it merely because the requested gun behavior works.

Instead:

```
reject / undo candidate change
        ↓
investigate coupling
        ↓
determine why unrelated system broke
        ↓
simplify/fix architecture or specification
        ↓
implement again
        ↓
all tests pass
```

The desired invariant is:

```
OLD PASSING BEHAVIOR
+
NEW DESIRED BEHAVIOR
=
NEW PASSING VERSION
```

Not:

```
fix A
break B
fix B
break C
fix C
break A
```

If changing one effect repeatedly breaks unrelated effects, treat that as evidence of excessive coupling or an incorrect abstraction.

Fix the underlying architecture rather than normalizing the regression cycle.

An intentional behavior change is allowed only when the specification itself intentionally changes and the associated tests are deliberately updated.

---

# **10\. Definition of Done**

This system is complete when one deterministic gameplay test can produce a sequence such as:

```
Tick 100: walk
Tick 120: jump
Tick 140: air jump
Tick 160: dash
Tick 180: land

Tick 200: fire gun
Tick 201: hit player
Tick 202: damage number

Tick 240: projectile hits world
Tick 241: world impact effect

Tick 300: fire rocket
Tick 301+: rocket + smoke
Tick 340: explosion

Tick 400: melee hit

Tick 500: predicted hit
Tick 506: server disagreement

Tick 600: player starts typing
Tick 620: chat message sent
```

The live game produces the expected experience.

Then export/replay the exact scenario.

The replay must use the same event paths and shared systems and reproduce the player's experience at the corresponding ticks.

For deterministic effects:

```
same event
same tick
same seed
same configuration
        ↓
same visuals
```

All three test layers must pass:

```
EVENT TEST      PASS
STATE TEST      PASS
VISUAL TEST     PASS
```

Relevant existing regression tests must also pass:

```
PREVIOUS EFFECTS    PASS
REPLAY              PASS
RENDERING           PASS
CHAT/INDICATORS     PASS
NEW BEHAVIOR        PASS
```

The current face/culling issue must be:

```
reproduced
investigated
root cause demonstrated
fixed
regression logged
automated test added
verified live
verified in replay
```

The currently missing replay effects must be restored through the **shared effect/event path**, not by creating replay-specific copies.

The long-term rule is:

> **Live gameplay and replay do not have separate effects. They are two consumers of the same recorded events and the same presentation systems.**

And the regression rule is:

> **Every understood failure should make MiMITA harder to break the same way again.**

The desired development loop is therefore:

```
MAKE SOMETHING WORK
        ↓
PROVE IT WORKS
        ↓
AUTOMATE THE PROOF
        ↓
LOG WHAT WAS LEARNED
        ↓
NEVER SILENTLY BREAK THAT BEHAVIOR AGAIN
```


## Camera-inside volume overlays and radius indicators (2026-11-01)

Translucent world volumes need one shared presentation primitive. When the
camera is inside a configured volume, the renderer accumulates a full-screen
overlay from that volume's color and alpha. The same primitive is used by smoke,
fire, and Darkbang; do not create a separate screen-darkening path per grenade.

- `world` mode darkens/tints the world pass only.
- `world_hud` mode also applies the overlay after the HUD pass.
- A configured alpha of 1.0 with a black color makes the affected layer fully
  black.
- Overlay lifetimes are integer ticks. Human-facing text derives seconds as
  `ticks / 60`.
- Overlay accumulation is bounded and allocation-free per frame.

Radius-indicator spheres use the same effect primitive as other effects:

- **Frag:** red sphere at the configured splash radius (20 m default), alpha
  linearly `0.5 -> 0.0` over 30 ticks. It is presentation only; damage is one
  fixed tick.
- **Darkbang:** black sphere at the configured effect radius (6 m default),
  alpha linearly `0.5 -> 0.0` over 30 ticks. Full gameplay effect remains within
  1 m of the centre.
- **Smoke:** gray volume with the outer 5% as the fade band; when the camera is
  inside, the world-only fog overlay applies.
- **Fire:** cylinder whose color transitions from bright orange to dark red and
  whose alpha transitions from `0.7` to `0.3`.

All effect lifetimes and color/alpha phases are expressed in ticks so the same
event and configuration reproduce the same visuals in live play and replay.

## Related: generic decals and beams

Generic surface decals, server-authoritative beams, client-side bounded beam
jitter, and reusable shockwave models are defined in
[`decals-and-beams.md`](decals-and-beams.md). That contract reuses this effect
event path and does not create a second effects system.

## Configuration fields must change owned behavior

An editable JSON field is supported only when all of these are true:

1. The active file and exact key are named in this spec or its field inventory.
2. The loader reads the key with the documented type, units, valid range, and
   default; invalid values keep the last valid configuration.
3. A named runtime owner consumes the parsed value on the documented event or
   reload boundary. A parse-only struct member is not a working setting.
4. The field description says which game situation invokes the effect and what
   visible result the value controls. `config/hitfx.json` comments state that
   trigger, what the field changes, units, and how to disable the effect where
   the setting is a boolean or an explicit zero is supported.
5. A positive runtime experiment changes that owned result when the value
   changes. Unknown, misspelled, wrong-type, or unconsumed fields fail the
   checker; a successful JSON parse alone is never proof of effectiveness.

Comments in `config/hitfx.json` use the comment-tolerant nlohmann JSON parser
already used by the runtime (`ignore_comments=true`). Any offline checker must
use a comment-aware parser with equivalent string handling; stripping `//`
with a regular expression is invalid. The checker must separately report
syntax/schema status and field-to-reader-to-runtime-consumer coverage.

### R-HITFX-IMPACT-TICK-01 - Configured weapon impact tick is explicitly disableable

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Config-driven weapon impact tick in live play and replay | `docs/specs/effects/effects.md`; `EffectPartSystem::spawnImpactSphereTickCfg` and replay effect reconstruction | - | 2026-12-13 |

When a weapon impact invokes the config-driven impact tick,
`config/hitfx.json:impactTick.enabled` explicitly decides whether the tick is
created. `false` means no live effect object and no replay event is captured.
`true` means the configured color, radius, and lifetime are used. Replay of a
tagged config-driven impact tick applies the same enable policy. Directly
authored impact ticks for explosions, disaster effects, and UI/world indicators
remain owned by their existing configs and do not inherit this switch.

Numbers: `impactTick.enabled` (`config/hitfx.json`, boolean); `impactTick.radius`
(`config/hitfx.json`, world units); `impactTick.lifetime` (`config/hitfx.json`,
seconds).

Good events: with `hitfx_trace 1`, `hitfx.impact_tick.decision` has
`decision=spawned` after the effect is created and `source=live` or `source=replay`.
With the setting false, the same event has `decision=suppressed` and the
corresponding source; no tagged `impact_tick` is created or rendered.
Bad events: the decision event reports `decision=spawned` while
`config_enabled=false`, or a tagged impact tick reaches render while disabled.

Falsifier: a controlled weapon hit with `impactTick.enabled=false` creates or
renders a tagged impact tick, or disabling this setting changes an unrelated
directly configured impact tick.

This rule does not apply to direct impact ticks authored by other owners. They
must document their own trigger and configuration rather than reusing
`impactTick.enabled` accidentally.

### R-CREATIVE-EFFECT-PRESET-01 — Reusable cosmetic effect presets (2026-12-23)

One presentation-only preset owner (`effects/cosmetic-effect-presets`) exposes
`spark_burst`, `heal_glow`, `ring_pulse`, and `confetti_pop`. Map
`CosmeticEffect` attachments may set `preset` in their bounded JSON record;
client Luau may call `mimita.effect.spawn({preset=...})` under the existing
`effect.spawn` capability. Both paths spawn one bounded composite through the
existing `EffectPartSystem` spawn pool (`spark_burst` 10 boxes, `heal_glow` 8
spheres, `ring_pulse` 14 boxes, `confetti_pop` 12 boxes), capped by the pool
spawn budget, with finite lifetimes and explicit end alpha/color. Each spawn
emits `creative.effect.preset.spawned` (`preset`, `source`, `label`, position,
`spawned`, `lifetime`); unknown presets emit `creative.effect.preset.rejected`
once per zone lifetime, mark that zone exhausted, and spawn nothing. Bad
events: an unknown preset spawns particles or repeats rejection every tick, a
preset spawns unboundedly per frame, or the preset mutates
gameplay/damage/profile state.

### R-CREATIVE-EFFECT-CONTACT-REPLAY-01 — Physics-contact cosmetic triggers and replay style (2026-12-23)

An authored `CosmeticEffect` may set `trigger:"physics_contact"` (aliases
`physics`/`landing`) instead of the default actor-radius entry trigger. In this
mode the zone fires only on an actual fixed-tick landing contact inside the
radius: the movement solver must report `ground.didLand` (or the persistent
`landingCooldown` reset edge when `updateAudio` already consumed `didLand`
before Luau clientTick) and `landingImpactSpeed >= min_impact_speed` (default
0.5 m/s); entering or
standing inside the radius while grounded does not fire. Cooldown and
`max_triggers` bounds still apply, and `creative.effect.zone.triggered` adds
`trigger:"physics_contact"`, `physics_contact:true`, `landing_impact_speed`,
`airborne_seconds`, and `on_ground`. Preset particles still spawn through the
shared preset owner and `EffectPartSystem` pool.

Each preset particle is captured by the existing `captureReplayEffect` path
with its `cosmetic_<preset>` replay type, position, velocity, color, scale,
lifetime, rotation, and gravity. The replay playback generic effect branch
recognizes `cosmetic_*` types and applies the shared
`applyCosmeticReplayStyle` mapping (box mode, end color, end alpha, drag, and
gravity flag, with box half-size derived from the recorded scale) before
spawning through `EffectPartSystem`, so replay uses the same presentation
renderer. Good events: landing emits exactly one zone trigger per landing
within cooldown/caps and the replay file contains cosmetic effect events that
reproduce visible particles in playback; bad events: a trigger fires while
standing/without a landing, particles spawn on the wrong shape/color/fade, or
replay lacks the recorded cosmetic effects.

## Decision log

- 2026-12-23 — Physics-contact cosmetic zones require solver landing state
  rather than overlap alone, and cosmetic replay semantics live in the preset
  owner's style function to keep live and replay identical. Context
  `issue-848a5ba01470`.

- 2026-12-23 — The reusable cosmetic presets live in one shared owner used by
  both map zones and Luau effects so the two creation paths cannot drift.
  Context `issue-848a5ba01470`.

- 2026-12-13 — `issue-73e423aeeda7`: a field counts as editable only if its
  loader, runtime consumer, trigger situation, and observed effect are all
  documented and checked. The weapon impact tick requires an explicit enabled
  switch, and live/replay behavior follows that switch only for config-driven
  ticks. Reason: the user reported that the small sphere remains hard to disable
  and that some JSON fields appear ineffective. A successful parse or read
  marker alone cannot establish that a field changes the game.
