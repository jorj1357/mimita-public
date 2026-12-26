# Luau source colors in the in-game editor

- Session: creator-parts-spawner
- Issue: issue-b527d09f98fb
- Context: ctx-947c979091b7
- Rule: R-EDITOR-SYNTAX-01
- Status: Built and visually checked for comments, keywords and numbers. Multiline and string visual acceptance remain open.

## Decision record

The source view previously drew each line in one color. The user asked for language coloring to make scripting easier to read. The source and screenshot showed the single-color view.

Keeping one color would leave the reported problem unchanged. A separately formatted buffer would complicate cursor positions and revision tracking. The chosen approach uses presentation spans over the original Luau source and colors from the existing layout JSON. The decision is recorded in [the code editor specification](../../specs/creator-tools/code-editor.md).

The check is to open a script with keywords, numbers, comments and multiline strings, observe their colors, and verify that editing preserves the source.

## Changes

- `src/luau/luau-code-editor.cpp` tokenizes source for display and reports the visible span count.
- `config/gui/code-editor.json` supplies keyword, string, comment and number colors.
- `docs/specs/creator-tools/code-editor.md` records the rule and decision.

## Evidence

- Build `game-dll-20261225T050340501175Z-6e7fb7`, generation 1572, published in 74.018 seconds. Two translation units compiled and 792 were skipped. The editor translation unit took 20.565 seconds. The postmortem suggests checking scan/index freshness. See `.dev/build-timings/game-dll-20261225T050340501175Z-6e7fb7.json`.
- Isolated run `20261225_050529` emitted `code_editor.scratchpad.rendered` with language `luau`, four colored spans and draw submission true. The [framebuffer capture](../../../logs/2026-12-25/20261225_050529/client-01/screenshots/3961-luau-syntax-colors.png) shows comments, keywords and numbers in distinct colors. The later multiline capture did not show the editor, leaving that visual check open.
- The isolated run was stopped. The user's project files and shared running game were left unchanged.
- Actor part materials and falling-object appearance remain open under issue-584a0c67d3b3 and issue-df8a47013261. The user's existing project contains a monster spawner script; its gameplay was not exercised in this run.
