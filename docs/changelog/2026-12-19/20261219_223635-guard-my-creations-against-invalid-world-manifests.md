# Guard My Creations against invalid world manifests

- Task: session-05be3174a5d7
- Owner: creations-crash
- Status: partial, runtime verification pending
- Issue: issue-a4f235f4261b

## Evidence

Run `20261219_221939`, client-03 PID 15200, generation 1407, accepted the My Creations button at 22:24:48.517Z. The next render reported `type must be string, but is null` and repeated the failure 2274 times. Journal `logs/2026-12-19/20261219_221939/client-03/events.jsonl`.

The world manifest reader can throw on null string fields. The specific manifest and exception stack remain unconfirmed.

## Changed files

| Path | Change |
|---|---|
| `src/worldproject/world-project-store.cpp` | Return invalid manifest errors and skip invalid entries during listing. |
| `src/project/project-catalog.cpp` | Preserve warnings and record catalog scan results. |
| `src/gui/gui-main.cpp` | Show warnings alongside valid projects. |
| `devscripts/scenarios/creations_menu_crash_v1.json` | Exercise the button in a running client. |
| `docs/specs/creators/monster-authoring.md` | Record R-CREATIONS-01 and decision. |

# Decision record

Problem: A click was followed by repeated JSON type exceptions. The world manifest reader has an uncaught conversion path.

- Delete invalid projects rejected because deletion risks data loss.
- Catch every render exception rejected because catching hides the failing owner and leaves the menu stuck.
- Chosen option: catch JSON conversion errors at manifest read and continue listing valid projects.
- Why this option: it preserves stored data and exposes the error to the browser.
- Falsifiable check: on the updated generation, click My Creations and observe `creator.catalog.scanned` with no `game.frame.render-failed`.

## Validation

`git diff --check` and scenario JSON parsing passed. Build request `build-request-cbf5a7087e98` was approved, but control acknowledgments did not produce a build attempt or matching journal event. Compilation and runtime behavior remain unverified. The source fix has not been published. Spec behavior review found the uncaught manifest conversion path; the live cause needs confirmation on the updated build.

