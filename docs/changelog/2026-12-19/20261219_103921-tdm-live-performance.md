# TDM live performance investigation

## Result

Added an isolated TDM performance profile and scenario, a comparison scenario, and the agent workflow. Three live runs completed and failed timing checks. The repeat also failed pose checks. No gameplay fix is claimed.

## Decision record

The player reported choppy movement and low performance. Live events showed wall-clock tick production below target, frame overruns and pose warnings. The standard TDM control also failed. Changing gameplay immediately would require an unproven attribution. We chose repeatable scenarios and a measured comparison to identify the next profiling target. A controlled CPU capture and repeat can falsify the suspected NPC-stage contribution.

## Validation

Runs 20261219_153208, 20261219_153428 and 20261219_153606 used generation 1392. The repeat passed AI and event presence checks and failed timing and pose assertions. See [the evidence report](../../evidence/tdm-runtime-performance-20261219.md). Isolated processes were stopped by the scenario runner. No new build was requested. Impact appearance and human acceptance remain unverified.

## Changed files and exact additions

For new files, no prior text existed. For existing files, the text below was appended. The shared issue index may also contain concurrent changes.


### devscripts/dev-profiles/tdm-projectile-performance.json — lines 1–18

No prior text. Added

~~~text
{
  "name": "tdm-projectile-performance",
  "launch_mode": 41,
  "launch_visibility": "visible",
  "map": "dust2cyberiav4",
  "map_selection": "configured",
  "allowed_maps_file": "config/gamemode-good-maps.json",
  "mode": "team_deathmatch",
  "gamemode": "tdm",
  "weapon_set": 36,
  "npc_count": 5,
  "auto_map_rotation": false,
  "discord_notification": false,
  "host_player_name": "",
  "client_name": "AI Performance",
  "server_name": "TDM Performance Server",
  "server_bind": "127.0.0.1:0"
}
~~~


### devscripts/scenarios/tdm_projectile_performance_v1.json — lines 1–101

No prior text. Added

~~~text
{
  "schema_version": 1,
  "id": "tdm_projectile_performance_v1",
  "description": "Measure live TDM timing and pose behavior with the client under AI control. Isolated run; short smoke test of timing budgets.",
  "launch": {
    "profile": "tdm-projectile-performance",
    "launch_mode": 41,
    "map": "dust2cyberiav4",
    "run_scope": "isolated",
    "reuse_matching_run": false,
    "visibility": "visible",
    "visible_reason": "User requested a visible AI-controlled gameplay run"
  },
  "setup": [
    {
      "id": "wait_active",
      "wait_for_event": "network.mode.start",
      "where": {
        "stage": "active"
      },
      "timeout_seconds": 150
    },
    {
      "id": "enable_ai",
      "command": "player_control",
      "args": [
        "ai"
      ]
    }
  ],
  "steps": [
    {
      "id": "observe",
      "wait_seconds": 60
    },
    {
      "id": "restore_human",
      "command": "player_control",
      "args": [
        "human"
      ]
    }
  ],
  "assertions": [
    {
      "type": "event_count_at_least",
      "event": "player.control.mode",
      "minimum": 2
    },
    {
      "type": "event_count_at_least",
      "event": "player.ai.action",
      "minimum": 1
    },
    {
      "type": "event_present",
      "event": "anim.pose.step.check"
    },
    {
      "type": "event_present",
      "event": "client.frame.gate"
    },
    {
      "type": "event_present",
      "event": "performance.server-tick-window"
    },
    {
      "type": "event_field_all_at_most",
      "event": "client.frame.gate",
      "field": "max_ms",
      "value": 8.334
    },
    {
      "type": "event_field_all_at_most",
      "event": "performance.server-tick-window",
      "field": "over_100ms_count",
      "value": 0
    },
    {
      "type": "event_field_all_at_most",
      "event": "performance.server-tick-window",
      "field": "over_16667ms_count",
      "value": 0
    },
    {
      "type": "event_field_all_at_least",
      "event": "server.tick.rate",
      "field": "hz",
      "value": 59.9
    },
    {
      "type": "event_absent",
      "event": "anim.pose.tick_pair_mismatch"
    },
    {
      "type": "event_absent",
      "event": "anim.arm.oscillation"
    }
  ],
  "timeout_seconds": 300
}
~~~


### devscripts/scenarios/tdm_performance_control_v1.json — lines 1–101

No prior text. Added

~~~text
{
  "schema_version": 1,
  "id": "tdm_performance_control_v1",
  "description": "Control run with the standard TDM profile for comparison of timing and pose evidence.",
  "launch": {
    "profile": "tdm-validation",
    "launch_mode": 41,
    "map": "dust2cyberiav4",
    "run_scope": "isolated",
    "reuse_matching_run": false,
    "visibility": "visible",
    "visible_reason": "User requested a visible AI-controlled gameplay run"
  },
  "setup": [
    {
      "id": "wait_active",
      "wait_for_event": "network.mode.start",
      "where": {
        "stage": "active"
      },
      "timeout_seconds": 150
    },
    {
      "id": "enable_ai",
      "command": "player_control",
      "args": [
        "ai"
      ]
    }
  ],
  "steps": [
    {
      "id": "observe",
      "wait_seconds": 60
    },
    {
      "id": "restore_human",
      "command": "player_control",
      "args": [
        "human"
      ]
    }
  ],
  "assertions": [
    {
      "type": "event_count_at_least",
      "event": "player.control.mode",
      "minimum": 2
    },
    {
      "type": "event_count_at_least",
      "event": "player.ai.action",
      "minimum": 1
    },
    {
      "type": "event_present",
      "event": "anim.pose.step.check"
    },
    {
      "type": "event_present",
      "event": "client.frame.gate"
    },
    {
      "type": "event_present",
      "event": "performance.server-tick-window"
    },
    {
      "type": "event_field_all_at_most",
      "event": "client.frame.gate",
      "field": "max_ms",
      "value": 8.334
    },
    {
      "type": "event_field_all_at_most",
      "event": "performance.server-tick-window",
      "field": "over_100ms_count",
      "value": 0
    },
    {
      "type": "event_field_all_at_most",
      "event": "performance.server-tick-window",
      "field": "over_16667ms_count",
      "value": 0
    },
    {
      "type": "event_field_all_at_least",
      "event": "server.tick.rate",
      "field": "hz",
      "value": 59.9
    },
    {
      "type": "event_absent",
      "event": "anim.pose.tick_pair_mismatch"
    },
    {
      "type": "event_absent",
      "event": "anim.arm.oscillation"
    }
  ],
  "timeout_seconds": 300
}
~~~


### docs/workflows/runtime-scenario-validation.md — lines 381–390

No prior text at the insertion point. Added

~~~text
## Agent live performance loop

1. Reuse or add a dev-loop profile and isolated scenario for the reported mode, map and workload. Explain the scenario before launching it.
2. Run it through the root dev-loop against a pinned published artifact. Keep the window visible by default without stealing focus.
3. Enable the client AI with `player_control ai`. Restore human control at the end. Verify the controller actually emitted actions.
4. Read the server and client journals for the same run. Compare expected budgets with actual tick production in wall time, tick durations, frame-time percentiles, and pose changes. Report missing evidence and identity mismatches.
5. Find the first stage that deviates. Make one evidence-backed change through the owning system, then build through the approved root dev-loop path if needed.
6. Repeat the same workload on the new pinned artifact. Add or extend scenario assertions for the observed failure and retain regression coverage. Report before and after measurements and leave human visual acceptance open.

The `tdm-projectile-performance` profile and `tdm_projectile_performance_v1` scenario provide a starting point. A short run checks timing bounds; full acceptance requires the duration and budgets in the owning performance specs. Missing events mean the check is unproven.
~~~


### docs/specs/dev-loop/agent-self-improvement.md — lines 529–535

No prior text at the insertion point. Added

~~~text
## Live performance investigations

For gameplay performance work, follow the [agent live performance loop](../../workflows/runtime-scenario-validation.md#agent-live-performance-loop). Reuse the root dev-loop's isolated scenarios and client AI controller, inspect matching journals, and repeat a pinned run after an evidence-backed fix. Keep runtime proof and human acceptance separate.

### Decision 2026-12-19 — Live performance evidence

For gameplay performance investigations, reuse an isolated dev-loop scenario, drive the client with the existing AI controller, compare expected and actual journal values, fix the first evidenced divergence, and repeat with regression assertions. The [workflow](../../workflows/runtime-scenario-validation.md#agent-live-performance-loop) describes the sequence. This follows the user request linked to issue-1c71e7c4bbfa. Keep visual acceptance separate from timing assertions.
~~~


### docs/evidence/tdm-runtime-performance-20261219.md — lines 1–34

No prior text. Added

~~~text
# TDM runtime performance investigation

## Setup

The isolated dev-loop scenario uses TDM, dust2cyberiav4, weapon set 36, a profile requesting five NPCs and the client AI controller. The server reported nine NPCs during the measured active windows. Both processes loaded game generation 1392. The executable is pinned to artifact 2026-12-17T19:21:56.702508Z. Source freshness was not established.

## Results

Measurements below select journal records from the server's active-mode event through the following 60 wall seconds. One-second windows can overlap the boundary. Rate is total produced ticks divided by summed wall seconds. Counts are sampled window totals.

| Run | Server Hz | Dropped steps | Ticks over 16.667 ms | Ticks over 100 ms | Client frames over 4.167 ms |
|---|---:|---:|---:|---:|---:|
| 20261219_153208, set 36 | 46.66 | 671 | 590/2824 | 25 | 1821/1822 |
| 20261219_153428, standard TDM control | 56.05 | 213 | 314/3355 | 6 | 3749/3749 |
| 20261219_153606, set 36 repeat | 51.13 | 502 | 581/3063 | 10 | 1880/1880 |

The AI generated 237 actions in the first active window and 237 in the repeat. The client was unfocused in the sampled frame windows. The machine load and background scheduling were not controlled. These runs establish timing failures in this environment, with substantial variation. They do not establish a causal difference between presets.

## Where time went

In the first run, server NPC phase windows totalled 11886.2 ms over the active sample. Decision work accounted for 2545.4 ms, including 2459.6 ms of decision navigation. Physics accounted for 2630.2 ms and collision for 1844.2 ms. These are aggregate phase times and some fields overlap. The repeat emitted 131 pose tick-pair mismatch events and 18 arm oscillation events during the active window. Events show symptoms and candidate stages. They do not identify a specific function as the root cause.

## Regression checks

The updated scenario checks AI control, pose and frame event presence, frame maximum, server tick overruns, wall-clock tick rate and absence of pose mismatch and arm oscillation events. The repeat failed the timing and animation assertions. Startup records are included in the scenario assertions, which can also fail during loading. This is a short smoke check, not the full-duration performance acceptance gate. Impact visuals and per-weapon JSON edits were not verified.

## Evidence and next check

Each run has client-01, server-01 and dev-loop events.jsonl under logs/2026-12-19. Scenario results are under each run's scenario-results directory. The repeat result is tdm_projectile_performance_v1-scenario-tdm_projectile_performance_v1-5b873f6f.json. Compare the same workload with controlled host load, separate active windows from startup, and use a CPU capture to identify the expensive NPC functions before changing gameplay. Re-run the same scenario after a measured fix. Human visual acceptance remains open.

Run the scenario with
```powershell
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/tdm_projectile_performance_v1.json
```
~~~


### docs/issues/bug/20261219-projectile-variants-show-no-shots-or-damage-and--issue-1c71e7c4bbfa.md — lines 55–55

No prior text at the insertion point. Added

~~~text
Live isolated TDM performance evidence is in docs/evidence/tdm-runtime-performance-20261219.md. Set 36 runs 20261219_153208 and 20261219_153606 produced 46.66 and 51.13 wall-clock Hz over active 60-second windows, with client frame budget overruns and pose mismatch events. Standard TDM control 20261219_153428 also failed at 56.05 Hz. NPC phase timings identify decision navigation, physics and collision as candidates; CPU profiling is needed to locate the first expensive function. Load was uncontrolled and preset causation is unproven. The new scenario checks timing, pose and AI action; its repeat failed timing and pose assertions. Impact appearance remains unverified.
~~~
