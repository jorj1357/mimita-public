# issue-b3d7a9a0efb8: Redesign melee and Lua-authored NPC combat behavior

State at 2026-12-13 · planning only · no build or runtime run

## What is missing

The user wants melee behavior and NPC combat reconsidered together, NPCs that
can combine melee, rocket launching and rocket jumps, fun as the primary goal,
and game/NPC behavior authored through Lua so routine behavior changes do not
require editing C++. This packet proposes a staged plan. It does not claim that
the current behavior is fun, that NPC behavior is already script-owned, or that
the runtime has been inspected in play.

## Observed in repository

- `docs/specs/weapons/melee/melee-weapons.md` specifies a shared physical melee
  contact/damage architecture and player/NPC equivalence. It also contains
  separate Mode 1 continuous-contact and Mode 2 click-triggered active-hitbox
  concepts; these are distinct behavior choices, not interchangeable terms.
- `docs/specs/npc-behavior/npc-behavior.md` assigns targeting, combat intent,
  and movement-technique selection to `npc-behavior`; its technique section
  requires legal actions to be executed by the host. It already documents
  rocket-jump eligibility and `npc.rocket-jump`, `npc.technique`, and
  `npc.technique-blocked` evidence.
- `docs/specs/mods/luau-scripting.md` defines server/client/editor contexts and
  reviewed capabilities. Its 2026-12-10 Decision log says Luau should own
  game behavior across modes while C++ owns reusable mechanisms. It also
  requires failure containment and source identity.
- `config/luau/capabilities.json` currently includes actor reads, actor damage,
  actor spawn/remove/heal, player weapon grant/equip/state, and actor
  grab/release/throw, plus `on_tick` and `on_attack` callbacks. The exact
  practical ability to author NPC movement, weapon firing, and melee intents
  remains to be established by tracing each binding to its consumer and
  exercising it in a pinned game.
- Source owners found by targeted search include:
  - NPC behavior ABI and module: `src/npc/npc-behavior-module.cpp`,
    `src/modules/api/npc-behavior-api.h`.
  - NPC host decisions and application: `src/npc/npc.cpp`,
    `src/npc/npc-combat.cpp` (`NpcCombat::tryFire`,
    `NpcCombat::trySelfLaunch`), `src/npc/npc-traversal.cpp`.
  - Melee client contact claims: `src/combat/melee-client.cpp`.
  - Server melee claim validation and damage: `src/network/server-packet-handlers.cpp`.
  - Shared physical actor contact path: `src/network/server-physical-contact-actors.cpp`.
  - NPC melee action path: `src/network/server-melee-actions.cpp`.
  - Luau capability implementation: `src/luau/luau-script-host.cpp`.
- No MiMITA process was returned by `python devscripts/evidence-watch.py list
  --json` during this activation. There is no current-generation gameplay
  observation in this packet.

## Spec conflict to resolve before behavior implementation

`docs/specs/npc-behavior/npc-behavior.md` currently makes NPC policy decisions
in C++/the hot `npc-behavior` module. The Luau spec's later decision says Luau
owns behavior across modes. These statements conflict on policy ownership.
Resolve them in a reviewed decision log before migrating a policy. The proposed
boundary is: Luau authors goals, tactical choice, and sequencing; existing C++
owners expose bounded observations and validated actions, and remain the sole
owners of collision, movement/physics execution, weapon legality, authoritative
damage, networking, and animation evaluation. Do not add a second NPC policy
path alongside the module.

## Inferred

- The first high-value milestone is not a whole-game rewrite. It is one visible
  duel/TDM-style encounter where an NPC changes behavior from Luau and legally
  uses existing melee, ranged-weapon, and rocket-jump paths.
- "Better than humans" should mean selectable opponent styles and strong
  decision-making, while the game remains readable and enjoyable. Accuracy,
  reaction time, and information advantage should be explicit profile/mode
  choices rather than hidden advantages.
- Animation snapping/jitter should be linked to its existing animation owner
  and incorporated when an NPC attack or movement state exposes a concrete
  animation need. It should not be hidden inside a combat-policy rewrite.

## Unknown / needs a check

- Which melee style is the first reference: physical contact, click-triggered
  active hitbox, or a different authored mode? Existing specs describe more
  than one.
- Which melee weapon and mode have a current, human-visible regression or
  friction we can reproduce? No live run was available here.
- Does a server Luau script currently have a legal API to request NPC movement,
  equip/fire an NPC weapon, or trigger a melee action? Manifest entries alone do
  not prove that end-to-end path.
- Can the existing scenario runner isolate post-setup actions by explicit
  experiment marker and stable actor IDs for the proposed encounter?
- What skill/fairness envelope and fun proxies should distinguish a challenging
  opponent from an unreadable or repetitive one?
- Which animation pose/transition APIs, if any, should be exposed to authored
  behavior without making Luau the owner of pose evaluation?

## Hypotheses

1. Moving NPC choice/sequencing into Luau and keeping native execution shared
   will reduce behavior-edit iteration from a C++ DLL cycle to a script save and
   activation cycle. Falsifier: the selected behavior still requires a policy
   change in C++ or live activation takes longer than the measured native edit
   path.
2. A varied NPC using existing melee, ranged, and movement actions is more fun
   to play against than a single repetitive tactic. Falsifier: human review
   rejects the experience or the NPC repeats the same tactic despite legal
   alternatives.
3. A bounded, well-described native action API can support script-authored
   tactics without bypassing the authoritative weapon/melee path. Falsifier:
   accepted Luau actions produce damage/contact results not owned by the normal
   server validators.

## Smallest next check

Run a read-only capability trace for the selected live NPC mode: map each
existing Luau API entry to its host implementation and authoritative consumer;
then inspect one current visible duel/TDM journal for melee contacts, weapon
actions, and NPC technique events. Record the exact generation, run ID, mode,
actor IDs, journal, and the first missing link. If no matching journal exists,
start an isolated run through the root dev-loop using an already published
artifact; do not build during planning.

## Proposed phases

1. **Choose the melee reference and baseline.** Reproduce one melee encounter
   visibly and identify whether the gap is contact truth, attack timing,
   readability, counterplay, movement, or feedback. Preserve the shared
   authoritative damage path. Make one measurable feel contract, not a broad
   list of weapon-specific fixes.
2. **Settle policy ownership.** Amend NPC and Luau specs together so one
   authoritative behavior policy owns NPC tactical decisions. Define the
   decision input record, legal action request record, tick ordering, fallback,
   script failure behavior, revision activation, and proof events.
3. **Close the minimum capability gap.** Add only the generic, reviewed Luau
   action surface required by a scenario (for example, request a movement
   input/technique or weapon action). Reuse movement, weapon, melee, and damage
   owners; do not create alternate mechanics or direct damage shortcuts.
4. **Prove one hybrid NPC.** In a visible encounter, a Luau-authored NPC makes
   a profile-appropriate choice among melee, ranged fire, and rocket jump when
   eligible. Save a script edit during the run, observe the new choice at a
   safe tick, and prove no C++ policy edit or rebuild was needed.
5. **Redesign melee in slices.** Based on the baseline, specify one reference
   weapon/mode's anticipation, action window, contact, recovery, counterplay,
   and readable result. Reuse shared hit validation and player/NPC equivalence.
   Add further weapons only after this slice passes.
6. **Expand NPC styles and game rules.** Add authorable archetypes, coordinated
   tactics, and mode rules through common script APIs. Each missing capability
   becomes a separately reviewed native primitive proposal; animation jitter
   remains linked to the animation owner and gets its own evidence-driven slice.

## First-slice proof contract

Every event must carry the canonical run/tick envelope and stable actor IDs.
Script decision events must also carry project/script ID, source hash or
revision, selected policy, candidate/eligibility facts, and the causal source
event. The experiment begins only after an explicit scenario start marker and
named actors are active; spawn, warmup, and setup events cannot satisfy results.

| Category | Required observation |
|---|---|
| Good | `luau.script.loaded` and activation identify the exact script revision; a script decision leads to a native-accepted melee or weapon action; eligible rocket jump reaches `npc.rocket-jump`; accepted contact leads to the authoritative melee result. |
| Bad | C++ silently selects the action after a Luau decision is expected; an illegal/blocked action changes authoritative state; setup events satisfy the experiment; the same tactic dominates despite legal alternatives; script failure stalls the tick or loses the last-good behavior. |
| Accuracy | Save-to-active latency; selected/eligible/accepted action counts by tactic and profile; melee contact-to-authoritative-result timing; damage/knockback agreement with shared owner; frame-time and server-tick windows; zero authority bypasses. |
| Negative control | Disable the relevant Luau tactic or deliberately mutate its selection condition; the expected action event must disappear and its assertion must fail, then restore and pass. |
| Human acceptance | Observe the exact pinned executable in play and record whether the NPC feels fun, readable, challenging, and fair; automated proxies do not substitute for this. |

Existing event candidates include `npc.utility-decision`, `npc.technique`,
`npc.technique-blocked`, `npc.rocket-jump`, `npc.shot`,
`melee.contact.claim.accepted` / `.rejected`, `server.damage.applied`, and
`luau.script.loaded`. The next evidence pass must confirm which events have the
required fields, causal links, bounded rates, and independent state observation.

## Risks and rollback

- Preserve current NPC module behavior and melee validation as the reference
  until the Luau path passes the same scenario. Roll back by selecting the
  native reference policy/revision.
- Do not grant exact hidden information, perfect accuracy, or extra weapon
  resources implicitly; keep them explicit per profile/mode.
- Script policy must have bounded work, deterministic tick inputs, visible
  failure, and last-good behavior as defined by the Luau contract.
- Keep animation and general game-rule work as linked child slices so the
  first combat proof remains measurable.

## Do not retry

- Do not add another NPC behavior/tuning file or a second melee damage owner.
- Do not tune more numeric constants in `npc.cpp` as the long-term solution;
  the owner boundary decision must be resolved first.
- Do not treat a headless run, compile success, or event from setup as visible
  gameplay proof.
- Do not claim "better than humans" or "fun" from tactic counts alone.

## Estimate and next work

Planning estimate: 3–5 focused agent-hours for a cold-start capability/evidence
inventory and reviewed spec/issue decomposition; implementation is not
estimated until the reference melee style and first mode are selected. The
largest cost drivers are reliable live melee/NPC evidence, the C++/Luau policy
boundary, and proof event quality. The next discriminating check is the
read-only capability-to-consumer trace plus one current visible duel/TDM journal
described above.

## Decision update (2026-12-13)

The user has now resolved the policy-owner and initial melee-mode questions
that were open above. This dated update supersedes the earlier “Spec conflict to
resolve,” open questions about the first melee mode, and the estimate's
assumption that the owner boundary remains undecided. The earlier plan remains
useful for sequencing and proof requirements.

- NPC decisions across modes are authored in server Luau. Luau chooses
  perception policy, goals, target, weapon/move, timing, traversal, and action
  sequences. Native C++ is the shared base: it exposes bounded observations,
  validates requests, and executes movement, physics, weapons, contacts,
  damage, networking, and animation evaluation. Routine NPC behavior edits
  should not require C++ edits/builds. A missing primitive is added once to the
  generic C++ capability surface, then used by scripts.
- Every weapon and Luau NPC uses one generic attack request and common server
  validation/execution. Mode 1 physical contact may additionally use the
  shared contact-batch evidence path. No Chainsaw-, Mace-, SwordSword-, or
  NPC-specific attack packet/handler is part of the target.
- SwordSword Mode 1 preserves its current physical-contact behavior. Mode 2
  starts a swing on click; a second click within 30 validated client action
  ticks requests a lunge with a small authored forward impulse and extended
  sword reach. Mode 3 is a 3D Marth-inspired SSBM-style sword fighter using the
  shared move, percent, knockback, and contact owners. Exact Mode 3 moves/assets
  and Mode 2 impulse/reach values remain open.
- The in-game animation editor must be a complete authoring path for poses,
  phases, per-tick attached hit volumes, and return poses; Blender is an
  alternate compatible import/export route. The editor must show the blade,
  active volume, target body, and overlap in high contrast.
- Mace is the user's qualitative good-feel baseline. Chainsaw needs a focused
  redesign/review; no new Chainsaw mechanics or balance values have been
  selected.

Spec updates are in `docs/specs/npc-behavior/npc-behavior.md`,
`docs/specs/mods/luau-scripting.md`,
`docs/specs/weapons/melee/melee-weapons.md`,
`docs/specs/weapons/melee/swordsword.md`,
`docs/specs/weapons/weapons.md`, `docs/specs/networking/networking.md`,
`docs/specs/gamemodes/supersmashbrosmelee.md`, and the animation editor/Blender
authoring specs. These edits state target behavior only. They do not prove the
generic request path, Lua capability coverage, runtime animation, or gameplay.

## Remaining decisions and proof

- Choose exact Mode 2 impulse/reach and define server acceptance for the
  30-tick double-click interval.
- Choose Mode 3 move list, asset/rig, and the game's mode selector/config field.
- Define a Chainsaw feel hypothesis and compare it against Mace in a pinned
  live scenario before choosing new mechanics/tuning.
- Inventory each required generic Luau action capability and trace it to the
  authoritative native consumer; then prove NPC melee, ranged attacks, rocket
  launching, and rocket jumps in one human-playable scenario.
- Establish bounded good/bad runtime events for chosen/requested/executed
  actions and contact results. Capture a pinned run and human play review for
  fun/readability; this packet has no new runtime proof.
