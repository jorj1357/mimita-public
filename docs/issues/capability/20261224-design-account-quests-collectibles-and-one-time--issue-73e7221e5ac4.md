# issue-73e7221e5ac4: Design account quests, collectibles and one-time achievements with separate serverless storage

## Human report (verbatim, immutable)

> and dont store on the mimita databse server i wnat to expand servless/distributed storage but not sur ehow


## User context

### 2026-12-24T17:34:31.060Z — codex-progression

<!-- user-context:ctx-29ebe02884e3 -->
Context: `ctx-29ebe02884e3`
Source reference: `codex-progression-20261224-full-request`

```text
this chat can we  makeit s o theres like

we have actuallt

idk hwo to do it

1. understand our data saving system much better
2. use it  to get quests and collectibles and challegnes and daily rewards maybe

bc i was plauing another game yersterday and i know the queests are fake but its fun

it gives somthing to do like

elimiante 100 npcs

play payload 10 times

and like achievemtns and stuff

and dont store on the mimita databse server i wnat to expand servless/distributed storage but not sur ehow

so that u just get te achievemnt 1 time

and its not liek u can just go intoa file and set  achievmetn got == ture
```

## Agent suggestion

### 2026-12-24T17:35:58.162Z — codex-progression

Draft specification: docs/specs/data-saving/quests-and-achievements.md. Proposed separate transactional service, account-scoped conditional grants and durable receipts. Existing community-host trust does not prevent fabricated host events. Provider and reward policy remain open; no runtime implementation or deployment claimed.
