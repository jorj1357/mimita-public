# issue-5534074d9309: Long-horizon VR, cross-platform, live creator, and distributed volunteer-node program

## Human report (verbatim, immutable)

> also implemeting VR,cross platform support video editr, audio editor replay export works again, replay editor making edits that is super cool code editor for  like map eidtor making it so u can combinen exisitng c++ funcitons together in a sadnbox kinda so u can make ur own games distirubted data storage, so we dont have 1 single point of failure for sharing data, and a volunteer/node model so that in the tfuture if u want to host a mimita node, u can, and so u can host ur own  servers and ur own  mods and ur own version of the game, and anyone can edit whatever gamemode live, and all tihs stuff works live too


## User quote

### 2026-11-29T17:26:57.053Z — issue-intake

Via issue-intake; supports unspecified:

> And I think we should work on the distributed data storage today.

## User quote

### 2026-11-29T17:26:57.625Z — issue-intake

Via issue-intake; supports unspecified:

> The goal is to get it so like when, like Juggernaut Horde I think should work with a hundred players, 100 NPCs. And then like, and then like other, like more humans too.

## Context

### 2026-11-29T17:27:50.772Z — issue-intake

reproduction: User asks to work on distributed data storage; no specific storage surface, topology, retention target, or failure scenario was specified in this report.
expected_behavior: Distributed data storage direction is advanced through a scoped design/implementation step that composes existing world/content storage and platform plans.
acceptance: Issue owner identifies the target storage surface and measurable durability/availability/consistency acceptance before implementation; work is linked to existing world-project/distribution specs.
paths: ['docs/specs/world-projects/world-projects.md', 'docs/specs/distribution/distribution.md', 'docs/specs/networking/networking.md']
context_id: ctx-ca87f99c19c6

## User quote

### 2026-11-29T17:47:37.191Z — map-rpg-issue-intake

Via map-rpg-issue-intake; supports unspecified:

> We might be able to do folders like right now because you'd be able to right click on a folder and then click like add script. And then in that script you can just write stuff with Lua. ... expand the primitives that are already in the game ... day night cycle ... portals ... four-dimensional geometry ... it's just in the repo.

## Context

### 2026-11-29T17:48:52.589Z — map-rpg-issue-intake

reproduction: User envisions editable, scriptable projects with folders and Lua-like scripts, dynamic environment changes, and reusable built-in primitives; exact supported scripting runtime is undecided.
expected_behavior: Creators can use documented safe project primitives and supported environment controls; any scripting surface is planned against explicit capability and sandbox boundaries.
acceptance: Existing primitive/editor issue scopes are reconciled; scripting and built-in primitive requests are captured as separate design slices with API, sandbox, persistence, and versioning acceptance before implementation.
paths: ['docs/specs/entity-editor/entity-editor.md', 'docs/specs/world-projects/world-projects.md', 'docs/specs/distribution/distribution.md']
evidence: {'source': 'user planning request', 'observed': 'User requests project folders/scripts, Lua, environment changes, reusable in-repo primitives, and map revisions/forks', 'unknown': ['current primitive inventory', 'scripting support and security model', 'project package/version compatibility']}
risk: Exposing C++ functions to arbitrary scripts without sandboxing, capability control, or compatibility rules risks crashes and unsafe world behavior.
proof_expectation: Design/spec review for script authority and primitive ownership; later live editor/runtime proof for any implementation slice.
context_id: ctx-14a6956a806c
