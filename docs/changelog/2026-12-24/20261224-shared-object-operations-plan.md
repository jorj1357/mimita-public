# Shared object operations plan

- Rule R-MAP-EDITOR-OBJECT-OPERATIONS-01
- Issue issue-0ab11baa2e13, linked from issue-1fde7fee00b1

## Decision record

Problem: source inspection found folder-only Explorer drops and
attachment-specific reparenting. Rope endpoints have separate storage.
Options: a GUI-only fix leaves command and Luau paths inconsistent. Replacing
all storage would duplicate existing owners and risk saved IDs. Choose shared
validation and dispatch over the existing owners. Verify each registered kind
through GUI and commands, including rotated parents and rejected cycles.

## Changes

- docs/specs/entity-editor/entity-editor.md:2524 onward
  Before: no R-MAP-EDITOR-OBJECT-OPERATIONS-01 section.
  After: "### R-MAP-EDITOR-OBJECT-OPERATIONS-01 — Shared object operations"
  plus operation, relationship, validation and evidence requirements.
- New generated issue issue-0ab11baa2e13 records the implementation order.
  Parent issue issue-1fde7fee00b1 links to it.

## Evidence and limits

- Source inspection only. No runtime code or builds changed.
- Shared operations and full GUI/runtime proof remain to be implemented.
