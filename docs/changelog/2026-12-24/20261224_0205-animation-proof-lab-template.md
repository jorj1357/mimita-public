# Animation Proof Lab creator template

- Task ID: work-9a1c68479dd4
- Session ID: session-f981e53bb88c
- Owner: animation-proof-project
- Issue: issue-9f9ee451928f
- Context: ctx-52fdfe664712
- Date: 2026-12-24 (UTC)
- Status: template scaffolded; runtime and animation-goal proofs pending

# Decision record

### Change: staged animation proof project

- **Problem and observed evidence:** The user wants one in-game Lua project to
  prove animation authoring end to end across GUI creation, rigs, custom models,
  ticked clips, weapon attachment, actors, hit volumes, sounds, and custom
  movement. Existing animation specs already own the editor workflows and
  specify many of these target behaviors. Existing world templates support
  Luau scripts, interaction prompts, announcements, and project-local file I/O.
- **Options considered:**
  1. Add a separate animation implementation or editor. Rejected because
     existing animation editor specs define the shared authoring path and a
     second implementation would split ownership.
  2. Write only a prose checklist. Rejected because it would not give the
     creator an in-game, navigable project to use while proving the workflow.
  3. Add a reusable world-project template with a Luau goal board. Chosen.
- Why this option: It creates a real reopenable work surface with explicit goals
  and project-local creator confirmation while keeping actual proof in the
  editor/runtime and saved assets. It does not auto-pass goals.
Falsifiable check: Create `animation_lab` from the template, enter Play
  Test, confirm that all eleven goals can be navigated, confirm/clear one goal,
  restart the project, and verify the recorded state plus matching
  `anim.proof.goal.*` log messages. Then separately inspect each authored
  result.
- **Rollback:** Remove the `animation-proof-lab` template directory and its
  project spec, issue and changelog; no native source or runtime owner changed.

The durable decision is in
[`animation-proof-project.md`](../../specs/animations/animation-proof-project.md).

## Files

| File | Change |
|---|---|
| `docs/specs/animations/animation-proof-project.md` | Defines the project, evidence rules, ordered goals, and open gaps. |
| `docs/architecture/naming/canonical-names.md` | Registers the proof-board diagnostic names. |
| `config/world-projects/templates/animation-proof-lab/template.json` | Registers a data-only creator template with one server Luau script. |
| `config/world-projects/templates/animation-proof-lab/scene.json` | Adds the small lab floor and spawn. |
| `config/world-projects/templates/animation-proof-lab/scripts/main.luau` | Adds previous/next/confirm/clear interactions, goal announcements, and project-local progress. |
| `config/world-projects/templates/animation-proof-lab/README.md` | Documents creation and the full proof ladder. |
| `docs/issues/capability/20261224-create-a-staged-in-game-animation-proof-lab-proj-issue-9f9ee451928f.md` | Tracks runtime evidence and remaining goal proofs. |

## Validation and limits

- Python parsed `template.json` and `scene.json`; the manifest's referenced
  Luau source exists.
- `git diff --check` completed without whitespace errors; existing worktree line
  ending warnings were unrelated.
- `evidence-watch.py list --json` found no live checkout process through native
  discovery, but did report a recent dev-loop client with liveness unverified,
  empty map/mode identity, and an existing journal. It was left untouched.
- No build, template launch, in-game script run, saved animation, animation
  behavior, or human visual review is claimed. Those are tracked in
  `issue-9f9ee451928f`.
