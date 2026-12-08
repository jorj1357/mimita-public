# MiMITA roadmap

## Current priority — 2026-11-17

These are the broad outcomes the project is pursuing. The ranked issue queue
below decides the default next task by leverage; owner specifications still
define each task's behavior. Hot reload and performance remain active,
higher-priority workstreams, but they are not a gate that blocks every feature.

1. **Finish Cutover-1 and live-development cleanup.** Close the remaining
   cold/hot ownership gaps, prove safe generation swaps, and make live editing
   trustworthy rather than "mostly working."
2. **Performance.** Hold the authoritative 60 Hz server at or better than
   16.667 ms for 99.99% of ticks. Hold the client at 240 FPS for 99.99% of
   rendered frames at or below 4.167 ms. Keep frame times consistent. Treat
   999 FPS / about 1 ms as aspirational headroom, not the working gate.
3. **Shared data and project format.** Define one expandable local project and
   document format that can hold map, entity, replay, video, audio, animation,
   and code-editor data without separate incompatible silos.
4. **Creator tools and gameplay content.** Build the map/entity editor,
   replay/video/audio tools, and later worlds on the shared format.
5. **Long-horizon directions.** Distributed storage, collaboration, OS-like
   integration, and cross-platform backends remain later work.

Do not promote visible leaves over foundational blockers without an explicit,
evidence-backed queue decision. Long-horizon blockchain, cross-platform, and
OS-like integration remain backlog until their prerequisites are met or the
ranked queue is deliberately revised.

## Issue-level ranked queue (2026-12-07)

The five priorities above are product outcomes, not five gates that freeze all
other work. Maintain one visible issue queue from rank `#1` onward as the
single authority for concrete task order; it must not become a second roadmap.
Every ranked entry identifies its issue, why it has that rank, prerequisite
issues, what completing it unlocks, latest evidence, next proof, owner, and
state. Queue entries link back to one of the five priorities above.

New evidence can change the order. For example, a proven fast edit path may
move creator tooling ahead because it shortens iteration on several dependent
features. Record proposals, objections, and supporting evidence in the relevant
issue threads. When a rank changes, update this file with the old and new rank,
date, reason, dependency/unlock effect, and context or issue reference. Do not
silently move a task because it is newer or more visible.

Use these states consistently:

- **Ranked** — has a numbered place in the queue and is eligible for work in
  that order.
- **Backlog** — considered but unranked; it has no promised start date.
- **Deferred** — still wanted, but intentionally held until a specific date;
  record the reason and review date. On that date, complete it or put it back
  into the ranked queue. An indefinite hold is backlog, not deferred.
- **Dropped** — a decision that the item will not be done; record why so it is
  not repeatedly rediscovered as active work.

The first issue-level ranking review is tracked by
[`issue-4392f56334ef`](docs/issues/improvement/20261121-review-and-sort-the-new-autonomy-vehicle-and-pla-issue-4392f56334ef.md).
That review fills the issue-level ranks and dependency/unlock links while
retaining the five outcomes as broad labels.

### Queue v1 ordering principles

Order work by foundational leverage, using a roots → trunk → branches → leaves
model. A root capability supports many other capabilities; a leaf improves one
mode, asset, or interaction. Prefer work that unlocks or improves many later
issues, but do not make rank a ban on useful lower-ranked work.

For each comparison, consider in this order:

1. **Hard prerequisites and reach:** can other work be tested or used without
   this? Does it fix a shared failure such as player/object spawning, collision,
   or persistence across modes?
2. **Iteration multiplier:** does it shorten the idea-to-reality loop through
   build, hot reload, diagnosis, or AI workflow improvements, thereby speeding
   fixes across many issues?
3. **Cross-mode leverage:** how many modes, creators, and players benefit, and
   how many downstream issues become unblocked?
4. **Quality floor:** does it make the game usable enough to enjoy and validate,
   including stable performance and dependable networking? A root may outrank a
   multiplier when it is a hard blocker.
5. **Evidence, cost, and risk:** prefer a bounded slice with a quick falsifiable
   result when leverage is similar; use measured results rather than guesses.
6. **Current user pull and learning value:** keep enjoyable or exploratory work
   active when it fits capacity, creates useful evidence, or resolves a close
   priority call. State what higher-ranked work it competes with and avoid
   letting side work silently starve the roots.

Comparison examples guide discussion; they are not a permanent fixed ranking.
Shorten idea-to-reality time before broad performance tuning when it makes
performance iteration much faster. Consider AI workflow/diagnosis improvement
ahead of hand-authoring every regression check when it can reliably produce and
review those checks. Treat AI self-improvement versus a stronger base model as
a close, evidence-led comparison. Put performance ahead of network polish when
the frame/tick quality floor is not met, while keeping player spawning and
basic networking as hard roots. Put shared map/object authoring ahead of
mode-specific content once physics and spawning make its play tests meaningful.
A lower-ranked issue can still be worked on for fun or learning; record that
choice and its opportunity cost.

The queue ranks outcomes and their enabling work, not whole subjects forever.
Rocket League and other fun modes can remain active at a lower rank while their
work yields useful evidence. Hot reload and performance remain active,
higher-priority workstreams; they do not have to be “finished forever” before
content work proceeds. Pick scoped tasks from them, and do not let an open
quality workstream silently displace the queue's next foundational blocker.

Decision log — 2026-12-07, user contexts `ctx-9cc8f58f9aeb` and
`ctx-6f811417a3b6`, issue `issue-4392f56334ef`: use one ranked issue queue
under this roadmap; require rank rationale and dependency/unlock links; allow
evidence-backed reordering; reserve “Deferred” for a date-bound hold. Rank by
foundational leverage (roots before trunks, branches, leaves), then iteration
speed, breadth, quality floor, evidence/cost, and user pull/learning value.
Unranked ideas are backlog; items we decide not to build are dropped. Broad
outcomes are labels, not gates preventing lower-ranked work; record tradeoffs so
side work does not silently starve foundations.

---

2026 11 03 1542

grenades  getting me caught on the world
not good
weaon colisions

also bouncing off the world with weapon colisions not ideal but idk 
im not sure 
maybe need to do like 
capsules?
idk what to do there bro 

2026 11 03 1238 jorj roadmap general

since zombie tower total finish is blocked on map editor friction, next thing i believe it map editor? idk

things i could do:

1. make map editor in mimita better

2. make video editor 

3. make content with video eidor 

4. make infinite world system like minecraft

5. make cops vs robbers vehicle games

6. make multi plauer vehicle game like GTA?

7. make infintie dungeon slayer with the monsters that exist right now, get npc behavior to be good and work across the big tower thing idk 

8. make need for madness mode

9. make it so npcs dont get stuck IN WALLS AND MKAE IT SO I DONT GET SNAGGED THRU THE SCENARIO RECORDER CMD im doign tha bro 

### other spam idk 2026 11 03 1507 jorj 

2026 10 17 1150 jojr todo make this better idk hwo to even bro 

2026 10 06 0952 roadmap general 

here is hte main google doc for it, idk as of 2026 10 06 0952 might be updated more mihgt be updated less? 

https://docs.google.com/document/d/1uTxOkciwKHtSzBm4rKxxMqMshNGttK9TOk8ju3uBu-E/edit?tab=t.b379z7ml2j1z

but ok roadmap , todo make it better

## 2026-10-17 goal: specification-first implementation handoffs

I want to work through behavior with AI until the specification is accurate,
understandable to me, and detailed enough for another contributor to implement
without guessing. The spec-writing and review workflow is the goal; it does not
change which game feature is the current priority. See the
[specification-first workflow goal](docs/jorj-docs/20261017_200233-goal-specification-first.md)
for the intended process and completion criteria.

# stage 1: already done

1. make initial game
++ i can run around
++ i can shoot ppl
++ i cna play online
++ its fun 
++ INSTANT RESPAWN BRO plz 

# stage 0: current

## stage 0.1 npcs, 2026 10 06 0954:
1. make NPC behavior use external libraries instead of trying and sucking at doing it all m yself 
2. then, use that for counter strike mode (which i want to make accurate, even if i think its kinda not fun)
3. then, tweak and ensure counter strike mode is accurate so its just edge cases (Heh what) and play testing

## stage 0.2 netowrking fairness? 2026 10 06 0955
idk if i wanan do this rn bc its boring kinda but i will do it anyway 
the issue was, playing against meowcity, and i wasnt host, i got shot with rocket launcher
meowcity is so cool btw
but i get shot like 0.5 meters to m left, but i die. like, visual mismatch, not good, bc of ping
so , we need to make it so it feels as if there is 0 ping Mkay

## stage 0.3 monster editor, models, animations, sounds, behaviors/attacks 2026 10 06 0957
1. monster format unification, and monster editor

reuse as much primitives as we can!!! 
actor presets, movement presets, weapon sets, etc

but, make it ez as possible to add a new monster. new name, sounds, textures, weapons/attacks, etc 

2. animation import
quote: [hi](.\docs\jorj-docs\20261006plan.md)
"2. animation import: 0 tick, 15 tick 30 tick 45 tick = repeat over and over,
crawl and slash and walk and run and sprint and jump and hover and fly etc "

3. texturing actual freaking works
blender textures good 

4. cmobine all to do zombie tower!!!!!

2026 10 06 1001: just check this  [Trolled](.\docs\jorj-docs\20261006plan.md)
needs better roadmap bc this lowk is right next to the 
public facing readme
sooooo
pshhhh whatver 

### whats in v2.1.0
todo 2026 10 06 1633 jorj expand

core
1. ragdoll on death and navigable map in ragdoll mode with G

core but not here yet
1. counter strike mode that is up to standard and is difficult not just ez 
2. zombie tower!!!!!! with anims, models, sounds, music, etc!!!
boss creator, monster creator , etc 
also go hard on visuals!!!! this is old roblox, bad textures, bad sound quality, old roblox sounds, choppy ish animations, difficult but fun and rewarding 

3. infinite dungeon slayer!!!! reuse zomb tower things, infinite world generation
4. vehicles!!!!!!! drivable vehicles, and expand to be skatebaord and bmx???
5. payload!!!! combine all previous , espeically npc behavior, make it fun like tf2
6. bomb tag!!!!! npc behavior should make it difficult with like a bunch of npcs
7. juggernaut.... thats awesomeeeee do this do do this 
8. DUELS: first to 20, instant respawn, restricted weapon set, competitive rules, this is like, the actual tryhard mode, 1v1
9. fully made destructible world: todo, do this here? or later? when would we even use it? idk but i want it
10. portal guns and gravity gun Heheh

side
1. new maps, sounds, little tweaks etc

### whats after v2.1.0, e.g. v2.2.0?

core
1. stabilize editors and creation for others, so
u can make ur own maps
ur own lua scripts calling API things
make ur own mods and share with others 
much more things config editable 



# stage 1: immediate future

# stage 2: after stage 1

# stage 3: far future/potential todos
