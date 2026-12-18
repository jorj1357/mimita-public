# issue-2af0dca8021c: Wake agents launch in bursts regardless of host pressure and stay invisible outside the session list

## Human report (verbatim, immutable)

> can u make it so that wake agents are like queued based on host pc redsource pressure like 
> idk 
> 
> idk if its even an issue 
> also need to make it so they show up int eh side rpompt automaticallt bc i dont see them unless i loko at sessions
> but i think they migth be making pc slwo? liek  6 of wake agents are aewake doginthings right now idk what theyr edoing but  idk if its even slowing buidsl down but want to get  buidl times to be high and that is a resutl of how much cpu and ram u ahve to work with so need to protec that stuff


## Agent suggestion

### 2026-12-13T19:22:26.673Z — wake-admission

Implementation evidence (2026-12-13T19:30Z, owner wake-admission), covering the four user choices from ctx-972670188299: 2 wakes normally / 0 during builds, auto-open a session tab per wake, below-normal priority (idle during builds), cleanup plus one-agent context fanout.

Landed in devscripts/agent-wake.py: admission() gate in run_once (quota, RAM floor 3072 MB = two-compile-job budget, CPU ceiling 75%, build-first block for active/pending/batch builds), FIFO by created_utc, one wake.deferred per reason per 600 s, aged CPU/RAM override after 1800 s (never for build/quota), child priority flags (0x4000 normal, 0x40 during builds), session surface that opens opencode://session/<id> through a bounded follower with wake.session.opened, issue+agent+condition dedupe, stale awaiting-send cancellation, terminal-request archiving, and a single auto-started daemon (pid file plus start lock) that drains every 5 s.

Supporting changes: devscripts/dev_loop/build_resource_sampler.py gains sample_host_once() so there is one host sampler; config/dev-loop/agent-wake-policy.json holds the numbers; devscripts/agent_coord.py wakes one agent per high-priority context instead of three; docs/specs/dev-loop/agent-wake.md gains R-WAKE-ADMISSION-01, the tab surface contract, and the decision log; agent-build-queue.md and agent-context-contract.md cross-link the budget.

Live proof while the game-DLL build was active: run --once returned only two deferred rows with wait_reason=build_in_progress:game_dll_building and zero launches; wake.deferred recorded cpu_percent=100 and available_ram_mb=2468.3; no repeated deferral events for 6 minutes after. maintenance cancelled wake-34c46b85e416, wake-40fba39a8ec0, wake-cc269a49fda6 (stale awaiting-send) and archived 854 terminal requests. resume spawned daemon pid 18812 at idle priority 0x40. Unit tests: 28 pass. spec-lint: 0 errors. Changelog: docs/changelog/2026-12-13/20261213_192124-wakes-queue-on-host-pressure-open-visible-tabs-and-yield-to-builds.md.

Still unverified: the auto-opened tab itself (blocked by policy while the build runs). Next check: after the build publishes, the daemon should launch at most two wakes, a visible tab should appear, and wake.session.opened should carry the session id. The planned dev-loop [WAKES] status line and dev-loop drain hook were dropped because devscripts/dev-loop.py is leased by survive-luau-loop until 20:19Z; wake counts stay available from agent-wake.py status.

## Agent suggestion

### 2026-12-13T19:46:22.697Z — wake-admission

Visibility mechanism proof (2026-12-13T19:44:31Z): opened `opencode://session/ses_d8f8722c8ffeN2ODy941JY8PeR` through the same `_open_url` helper the follower uses. The desktop app log recorded "deep link received via second-instance { urls: [ 'opencode://session/ses_d8f8722c8ffeN2ODy941JY8PeR' ] }" at 14:44:31.849 local, with no confirmation dialog and no error. This is the exact route the new `follow` command uses for every autonomous wake; the end-to-end automatic case (two deferred wakes launching after the current build) is still pending because the build is still compiling (422/739 TUs at 19:44Z, 2 jobs). Human confirmation that the tab is visible is requested. No gate failure observed: the daemon started at 19:24:40Z (pid 31724) launched zero wakes while building, and the 4-in-0.2s burst at 19:07:15Z came from the pre-gate process (pid 25488).

## Agent suggestion

### 2026-12-13T22:10:28.093Z — luau-editor-spec

Duplicate-activation occurrence (2026-12-13T22:06-22:10Z, agent luau-editor-spec): the same wake-8725d34a8fb3 was processed by two distinct OpenCode sessions. brain_check.latest_user_context shows the identical prompt stored twice as separate user contexts at 22:06:31Z: ctx-4b7b066eaa4d from source_session ses_d8e8e8a5effe... and ctx-71d502694517 from ses_d8e8e8a6fffe.... Both sessions then appended a review of the same linked issue issue-1d8c82e7b1ee (22:08:34Z and 22:09:52Z). No duplicate issue was created, but the second review was ~78s of duplicated work and repeats most of the first; its only unique evidence was a correction of the cited attempt (game-dll-20261213T184928955535Z-8876c5 timed out at attempt_timeout with compiled=0 and empty flags_identity; the 739 invalidations exist only in that attempt's .jsonl). This matches acceptance items 5/6 (a second add for the same issue+agent must merge; one high-priority context must wake one agent) and is not explained by adapter fallback (two different sessions, not one retried wake). Smallest useful next check: make the wake claim keyed on wake id plus a durable session/adapter identity so a second activation sees status=active and exits without spawning a review, and dedupe stored user contexts by prompt quote_hash before linking. This note reports the occurrence only; the fix belongs to issue-2af0dca8021c's owner. Cross-ref issue-1d8c82e7b1ee.

## Agent suggestion

### 2026-12-17T02:11:05.966Z — forensics-analysis

Forensic wake reliability addendum (2026-12-16): current wake store has 747 requests: 163 delivered, 300 failed, 226 cancelled, 58 queued; 14,211 wake.daemon.error events (WinError 32/5/13 on fixed .json.tmp + Errno 28 no space), 17 daemon PIDs in error events, 37,698 total events. .dev/state.json has stale batch_pending=true while game_build status=published/active_batch=null, deferring all 58 queued wakes forever with build_in_progress:batch_build_pending. 741/747 wakes manual; 2 build-published + 2 build-failed both failed delivery. Exact source: agent-wake.py:78-84 fixed temp, :131-151 batch_pending, :166-209 admission, :212-226 double write, :734-788 ensure_daemon race. Use new wake reliability issue (unique atomic temp, single-instance lock, authoritative build_state ignoring stale flag, request write minimization, reviewer wake flood cap, tests) as prerequisite for automatic continuation issue.
