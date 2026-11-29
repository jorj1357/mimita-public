# issue-1e01f275c858: Investigate and add persistent map editor lights using dynamic lighting

## Human report (verbatim, immutable)

> canu make it so  we ahve a issue for agetns to investigate and  make it so map editor u can place lights  inside maps so u can see, reusingn dynaimc light system


## Triage

### 2026-11-24T18:43:23.447Z — map-editor-lights-issue

Summary: Agent investigation and implementation of persistent authored lights in the map editor, reusing shared dynamic lighting under existing limits
Owner: (unchanged)
Priority: medium

## User quote

### 2026-11-29T17:47:38.005Z — map-rpg-issue-intake

Via map-rpg-issue-intake; supports unspecified:

> every single map should be able to have like its own editable ambient and lighting. You should be able to have like toggle on and off like a day night cycle. ... ensure that we have the Skybox editor, lighting editor, fog editor, rain editor

## Context

### 2026-11-29T17:48:53.162Z — map-rpg-issue-intake

reproduction: User requests per-map skybox, lighting, fog, rain, ambient and day/night editing; exact map/runtime not specified.
expected_behavior: Environment controls belong to the map/project and survive save/reopen; supported changes are visible in runtime.
acceptance: Pinned project save/reopen verifies selected skybox/light/fog/rain/ambient/day-night controls persist and affect the intended map only.
paths: ['src/mapeditor', 'src/worldproject', 'docs/specs/entity-editor/entity-editor.md', 'docs/specs/world-projects/world-projects.md']
evidence: {'source': 'user clarification', 'observed': 'Per-map environment editing requested', 'unknown': ['current environment owners and persistence coverage']}
risk: Global environment settings could unintentionally affect unrelated maps; keep ownership project-scoped as intended by the existing specs.
proof_expectation: Pinned editor save/reopen and runtime visual evidence.
context_id: ctx-14a6956a806c
