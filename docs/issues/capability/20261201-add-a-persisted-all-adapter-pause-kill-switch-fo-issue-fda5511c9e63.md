# issue-fda5511c9e63: Add a persisted all-adapter pause kill switch for automatic agent wake

## Human report (verbatim, immutable)

> how to stop agent waking in opencode? how does it work here in this repo what makes them wake up?


## Agent suggestion

### 2026-12-01T17:22:33.949Z — wake-kill-switch

Acceptance correction: the field should end at '...loaunched and the scheduler reason'. A stray suffix slipped in at creation. Behavior is unchanged and is proven by the 12 focused wake/build-friction tests, the scheduler pause/halt test, and the live pause/sync/resume evidence.
