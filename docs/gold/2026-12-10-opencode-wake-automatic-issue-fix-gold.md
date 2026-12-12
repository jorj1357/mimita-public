# OpenCode wake: one observation reaches an active fix

## Direct user quote

> gold reference doc  opencode wake method i was speaking about how rocket elauge mode has blood showing up for no reason, pc felt slow, check task manage,r like 5 bun processes, check  opencode sessions,i ts a woken agent that is activelt fixing this issue rigiht now  and it found what was wrong and i iddnt even ask  fro ti to get fixed,
> this is the direction iw ant to go in i want to  note this as super huge and good like just speaking about somthign 1 single time gets an auto agent applied to it to fix it especiallt for sometihng like simple like established system like blood it makes sense so it is ver much  auto doable so i wnat to conitue this path
> liek speaking about somethign just kinda off the top of m head and then mutliple things that might somewhat relate e.g. teh blood or other presentiaiotn things and hten it gets auto fixed or at elast auto trial/error attemtp fixed
>
> even better if this is in a agent brain issue tracker like which agent is working on it  and when all in iso8601 time so that
> like so we have miliseconds bc agnets move think fast so we need milisecodns to be able to distinguish what happened when
> but this is good lets do mroe liek this
>
> as well as the thing where i sa somethign 1 time anad then u  sa if i repeated it or not like
> its getting much quicker better like ai workflow  like i said that like 2 times only that i was repeating mself and then i send liek 1sentence to gpt 6 luna medium liek a da  or 2 ago and then agents all agents even opencode not part of chatgpt noticed it
>
> cna u also for gold refernce doc making  make it so the direct quote of whoever said it  is at the top then  AI inference and reasoninga nd stuff and waht to learn from it etc.

**Source:** This user's message in this conversation, 2026-12-10. Quote is preserved verbatim, including original spelling and line breaks.
## What the records directly show

- The user reported unexplained blood/damage feedback and a slow-feeling PC during Rocket League mode.
- Existing issue `issue-d1f8fbc9e984` contains the linked report, investigation, assignments, proposals, and time-stamped updates. The issue says a runtime journal showed vehicle-chassis contact applying damage to its seated driver; the blood feedback was a downstream symptom.
- The issue's current entries show multiple agents coordinated around config and server-side fixes, with the remaining patch, build, and runtime proof tracked there. This is an active workflow, not proof that the fix has passed final runtime acceptance.
- The user specifically observed a wake-triggered OpenCode agent working without a separate request to fix the issue. This document records that observation as user-reported; it does not independently inspect Windows Task Manager or the OpenCode UI.

## AI inference

The useful behavior is a closed path from a rough, one-time observation to captured context, an issue with an owner, an agent wake, root-cause evidence, a proposed correction, and runtime proof still tracked to completion. Similar cosmetic symptoms can reveal a deeper shared cause, so triage should connect presentation symptoms to the producing gameplay event instead of applying a visual-only patch by default.

The user's “PC felt slow” and “about five bun processes” observations are a separate performance clue. They are not yet confirmed by process samples, PID ownership, or CPU/memory measurements, and should not be attributed to this blood issue without evidence.

## What to learn and repeat

1. Preserve the user's raw request and stable source reference once; link it to the best existing issue or create one complete issue.
2. Search for a matching issue before asking the user to repeat themselves. Report only the count of distinct, relevant messages linked to that issue, with issue/context IDs and current proof state.
3. For a clear, reversible, established behavior defect, route and wake an available agent promptly. Keep automatic routing distinct from automatic permission to change shared authority or skip build/runtime safeguards.
4. Keep an append-only issue timeline showing, in UTC ISO 8601 with millisecond precision, when the report arrived, which agent owns it, what evidence it found, the current step, and whether build/runtime proof is complete.
5. Diagnose from the first incorrect event in the real runtime chain. For this incident, the issue's current evidence points from vehicle contact damage to blood feedback; prove each step with the pinned journal and run identity.
6. Treat performance clues as a linked but separate investigation until process evidence establishes their relationship. Record process IDs, role, normalized CPU, memory, duration, live mode, workload, and journal/artifact paths.
7. Keep the user-facing loop short: acknowledge the observation, name the tracked issue and agent, state the measured cause, and say whether the fix has runtime proof or remains in progress.

## Evidence boundaries and next learning

The repository evidence supports that issue-linked coordination and agent activity were already operating on the blood report, and the issue contains a measured root-cause investigation. The user's experience that this was a wake-driven, unsolicited fix attempt is recorded faithfully but is not independently proven here from OpenCode session logs. The reported Bun processes and slowdown are also unverified.

A stronger gold example would capture, in one trace, the source context ID, wake ID and adapter, wake queued/claimed/launched timestamps, agent and issue IDs, first root-cause journal event, change/build identity, runtime proof events, and measured before/after process resource usage. Keep UTC timestamps at millisecond precision; use monotonic elapsed time for latency calculations.

## References

- Active incident: `docs/issues/bug/20261210-rocket-league-freeplay-applies-unexplained-damag-issue-d1f8fbc9e984.md` (`issue-d1f8fbc9e984`).
- Wake implementation and issue tracking should remain under the routed coordination and wake specifications; this reference documents the observed success pattern and does not change those contracts.

