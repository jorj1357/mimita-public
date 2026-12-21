# issue-0c9546f23738: Playable in-game creator workflow and portable account data

## Human report (verbatim, immutable)

> make a whole good map in ingame map editor
> make custom weapons like projectile revolver, projectile shotgun, rocket launcher, and a melee all from ingame tools and scripts
> like the models are made in the map editor and scripts and behaviro from in game editor
> make custom animations for the actors like walk jump get hurt attack shoot  etc
> make custom visuals like vfx like  if somthing hits something else, spawn a part thats non collide and 0.5 alpha and disappears over time  at the point of impact


## Agent suggestion

### 2026-12-20T17:17:01.468Z — codex-creator-umbrella

Scope and decisions: reuse the creative-platform and decentralized-sharing parent issues; split implementation into map authoring, reusable scripted game content and effects, multipart actor/animation authoring, controller ownership, and account-scoped saves. Spectators remain connected and can chat without owning an actor. Actor control is an authorized account/session assignment at a server tick. Use stable IDs rather than file paths.

Storage options are unresolved. Separate account identity from device keys and save data. Never share private keys with Discord, Git or mirrors. Evaluate encrypted user-owned backups, trusted host or optional managed storage, and opt-in replicated encrypted storage. Measure availability, recovery, version conflicts, quota, abuse and operating cost. Zero cost to the operator requires someone else to fund or host storage. No subscription or reward scheme is approved by this issue. A permanent purchase cannot promise indefinite hosting without a funding plan.

First proof: create and reopen a map and reusable scripted content, animate a multipart actor, observe an authored noncolliding fading impact visual, switch spectator/controller, and restore account A's save on a second device while account B remains isolated. Record editor and runtime evidence. Scope each child with its own acceptance and preserve existing engine authority.
