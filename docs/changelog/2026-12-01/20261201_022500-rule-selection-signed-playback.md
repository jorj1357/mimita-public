# Rule selection and signed event playback

- Recorded: 2026-12-01T02:25:00Z
- Agent: `codex-rule-checkbox-speed`
- User context: `ctx-bc1c07805f8b`
- Issue: `issue-de0206b583ff`

## Work completed

- Added a checkbox chooser for the graph rule catalog, including current custom
  editor rules. Applying the checked set updates the JSON editor for the next
  run. Widened the chooser so the longer action labels fit more clearly.
- Added signed playback speed, one-rewrite `Step Event`, a 1–999,999 rewrite
  ceiling, preset persistence for rule selection and speed, forward replay of
  cached future events, and reverse graph-delta playback without deleting the
  append-only journal.
- Updated the research spec with the meaning of signed speed, event-order and
  journal behavior, UI proof events, and acceptance expectations.

## Evidence

- `python -m py_compile devscripts/emergence-toy.py` succeeded after the GUI
  changes.
- The updated toy window opened and displayed the controls. The rule chooser
  opened and showed individual checkboxes for catalog rules and the current
  custom editor rule.
- The computer-control window targeting was unreliable after opening the
  chooser, so applying a selection and interactively stepping, accelerating,
  and rewinding could not be observed in this pass. No runtime playback proof
  is claimed. Existing manual-run journals were not treated as proof for these
  new controls.
- No MiMITA build was needed; this is a Python research GUI.

## Remaining proof

Use the open toy window to apply a rule subset, run a short bounded sequence,
rewind to the initial graph, and confirm its graph hash matches the initial
hash. Inspect the same run's `events.jsonl` for rule-selection, rate-change,
cursor-move, pause, and ordered per-rewrite events. Repeat at a multiplier above
1 to verify the requested number of distinct rewrite events while confirming
the GUI remains responsive.
