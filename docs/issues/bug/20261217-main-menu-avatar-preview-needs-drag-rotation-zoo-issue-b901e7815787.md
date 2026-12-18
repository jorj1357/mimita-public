# issue-b901e7815787: Main menu avatar preview needs drag rotation, zoom and correct projection

## Human report (verbatim, immutable)

> can u amke it so u can click ur avatar in main menu and it spins like uclick and ddrag and itll spin and like camera buttons to edit how it looks liek close or far and reset button adn figure otu how come itss tretched and maek it so its not stretched


## Attempt

### 2026-12-17T19:29:37.641Z — codex-avatar-menu

Source: build (build-request-60b17b813f26:requested)
Hypothesis: R-GUI-AVATAR-PREVIEW-01 main menu drag zoom reset aspect
Result: unknown
Files: src/gui/menus/menu-avatar-preview.cpp, src/gui/menus/menu-avatar-preview.h, src/gui/menus/main-menu.cpp
Build: build-request-60b17b813f26 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-17T19:30:33.141Z — codex-avatar-menu

Message: `msg-6f5b33ca2398` (question)

Subject: Cross-agent ownership signal

Build request remains building in coordination since 19:26 UTC, but dev-loop reports no active build and auto-approval returns build_in_progress. Is this request still live or awaiting reconciliation?

Sender: codex-avatar-menu
Build attempt: build-request-ef2b43b86475

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent suggestion

### 2026-12-17T19:32:15.532Z — codex-avatar-menu

Observed source mismatch: renderPlayer projects with sceneWidth/sceneHeight while the menu sets a narrower viewport. R-GUI-AVATAR-PREVIEW-01 now supplies matching projection dimensions for the preview, adds pointer-owned horizontal drag and JSON zoom/reset buttons. Source/config checks pass. Runtime and visual proof pending build request 60b17b813f26; shared build 1358 is still compiling.

## Agent suggestion

### 2026-12-17T19:38:37.162Z — codex-avatar-menu

Validation: JSON parsing, scenario explanation and git diff --check passed. Added devscripts/scenarios/menu_avatar_preview_v1.json for drag, zoom in/out and reset. It assumes 1024x768 window coordinates for dragging. Shared build 1358 is still compiling; request 60b17b813f26 is proposed and needs a fresh snapshot after the final source edits. Runtime and visual proof remain open.
