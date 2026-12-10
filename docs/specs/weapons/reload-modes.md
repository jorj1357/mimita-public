# Reload modes

**Purpose:** define the normal and user-controlled reload contracts for
Bloodtest firearms.
**Audience:** weapon, animation, input, HUD, network, and gameplay contributors.
**Does not:** create a second ammunition, weapon-state, or server-authority
owner.

## Mode 1 — normal reload

- Press the reload input.
- The weapon plays its reload action and refills from reserve over the
  configured reload duration.
- Firing is blocked until the reload completes.
- Cancellation, ammo accounting, and cooldowns use the existing weapon runtime.

## Mode 2 — user-controlled reload

Mode 2 is a per-weapon interaction state machine owned by the shared weapon
runtime. Bloodtest's Judgment revolver uses the timed cylinder procedure below;
its timings are live-tunable mode data.

### Revolver

1. Empty the cylinder. A fire attempt produces a dry-fire sound and no shot.
2. Press **T** to enter reload mode. The weapon is locked from firing for the
   configured entry animation (Bloodtest initial target: 0.5 seconds / 30
   ticks), and spent casings are ejected through the weapon's authored
   animation/effect.
3. Press **R** once per round to load one round from reserve. Each insertion is
   locked for its configured animation (Bloodtest initial target: 0.1 seconds /
   6 ticks). R while full is ignored and does not consume reserve.
4. Press **T** again to leave reload mode. The weapon is locked for the
   configured exit animation (Bloodtest initial target: 0.5 seconds / 30 ticks).
   When the transition completes, the revolver is fireable if it has at least
   one loaded round.

### AK-47

1. Empty the magazine. A fire attempt produces a dry-fire sound.
2. Press **T** to enter load mode; the magazine is removed from the rifle. The
   transition duration is an editable weapon value in fixed ticks.
3. Press **R** to load a magazine from reserve into the rifle.
4. Press **T** again to play the magazine/equip animation. Firing becomes
   available when that animation completes; its duration is an editable weapon
   value in fixed ticks.

As with the revolver, T/R transition durations are weapon-owned, JSON-editable
values. Reserve is consumed only when R successfully loads the magazine. A full
or unavailable magazine rejects R without changing ammo.

### Shared rules

- The player controls when each step starts. Once a timed animation transition
  or round insertion begins, it completes before another incompatible weapon
  action is accepted.
- Entering reload mode does not consume reserve ammo.
- Firing is blocked during reload mode.
- Cancelling returns the weapon to its previous state without duplicating ammo.
- The server validates every transition; the client predicts the animation and
  HUD state.
- Ammo counts, magazine state, and the active mode replicate through the shared
  weapon-state path.

## HUD

- Show the current reload mode, rounds loaded, reserve, and the next valid input
  (T to enter/exit, R to load/swap).
- A dry-fire attempt shows a dry-fire indicator and plays the dry-fire sound.

## Evidence

| Event | Required fields |
|---|---|
| `weapon.reload.mode.changed` | actor, weapon, previous mode, new mode, tick |
| `weapon.reload.round.loaded` | actor, weapon, loaded, capacity, reserve after |
| `weapon.reload.magazine.swapped` | actor, weapon, magazine id, reserve after |
| `weapon.dry_fire` | actor, weapon, loaded, reason |
