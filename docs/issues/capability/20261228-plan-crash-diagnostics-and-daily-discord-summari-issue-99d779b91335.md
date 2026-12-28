# issue-99d779b91335: Plan crash diagnostics and daily Discord summaries

## Human report (verbatim, immutable)

> what is the thing that sends like mimita crash summary  run ended uncleanly why is it sending? can we  it sends more info liek why bc in discord it just sends like  one thing and idk why it failing
> 
> can we do like aggregate like 24h or request a sepcific refresh but 24h is the 1 time it does it matbe? idk
> 
> lets plan this out first spec wise


## Agent suggestion

### 2026-12-28T18:11:16.394Z — crash-summary-plan

Proposed specification for review (DRAFT, no implementation authorized).

Observed: website/server/crash-discord.js immediately posts build/reason/optional exception and globally cools down for 30s per process. src/analytics/analytics-manager.cpp marks a run unclean at startup and clean at shutdown; analytics-events-impl.cpp reports the previous state on an enabled launch. A missing exception means the cause is unknown. A forced exit or power loss can produce the same marker. No specific player's cause was verified. Current enabled() shares analytics consent although analytics-privacy.md requires separate crash consent.

Proposed contract
- One automatic Discord summary per completed UTC day across the service. Group by failed build, exit classification, exception code and bounded module/relative offset when directly available. Count reports, not unique players. No empty daily posts. Schedule, retry and restart must not duplicate a daily post; an ambiguous webhook response requires reconciliation or operator review.
- Classify confirmed exception, unclean exit with unknown cause, and known intentional shutdown separately. Only report abnormal exits. Preserve previous-run build identity where available; do not substitute the next launch's build. Show unknown for missing fields. Do not infer a fault from an unclean marker.
- Include count, first/last UTC time, build, exception name/code, safe module and relative offset, bounded approved operation category and availability of evidence when captured. No usernames, IDs, IPs, paths, raw stack addresses, dumps, text logs or input. Sanitize client and server. Richer stack collection needs separate review.
- Staff can request a read-only refresh for a selected build, group or time range up to 24h. It returns the same aggregate without sending another public channel message. Manual posting is a separate explicit decision. Enforce staff authorization and audit access without storing player identifiers.
- Require distinct crash-to-Discord consent, off by default for existing analytics-only users, and stop collection on opt-out. Keep only aggregate counts and bounded fields in a dedicated store, separate from analytics. Proposed retention 7 days, subject to approval. Bound distinct groups, input size and retries; expose overflow and failures to staff.
- Evidence: reconcile accepted reports to group counts; prove one scheduled post per day across restart, zero when opted out, authorized refresh with zero extra posts, correct unknown classification and build after upgrade, no private fields. Check retry, rate limiting, clock boundaries and failed or ambiguous Discord delivery.
- Open decisions: approve UTC day versus rolling 24h, 7-day retention and storage, exact diagnostic allowlist, whether an explicit staff send is needed, and handling of old clients without separate consent. Suggested default is UTC daily plus read-only staff refresh.

Owners to review: docs/specs/website/analytics-privacy.md and R-ANALYTICS-PRIVACY-01, R-CRASH-EVIDENCE-01 in debug logging, src/analytics/, src/debug/crash-handler.cpp, website/server/gameAnalytics.js and crash-discord.js. Amend the privacy evidence contract before implementation. No deployment or runtime proof claimed.

## User context

### 2026-12-28T18:14:29.983Z — crash-summary-plan

<!-- user-context:ctx-f7f168a545e3 -->
Context: `ctx-f7f168a545e3`
Source reference: `codex-desktop:01a2bdd6-4886-7331-81e3-c3d688dd08ff:followup-1`

```text
idk if we  need the crashes maybe to print to discord unless we 
idk

planning mode  help to think long temr like

crash report to discord so we know like if someoen sas  game crashed we know why
but 
seems weird or burning vps usage? and small enough now that we dotn need?
rather i get discord integraion to work and sutff
```

## Agent suggestion

### 2026-12-28T18:14:30.817Z — crash-summary-plan

Revised planning recommendation after ctx-f7f168a545e3. Defer the daily aggregation proposal. Prioritize Discord social integration (presence, joining, friends) under issue-c658bdbc80f1 / issue-d93a6284563b. Crash webhooks and the Social SDK have separate owners. Current webhook makes an outbound request on an accepted report, with a process-local 30s cooldown. Actual VPS load, report volume and cost are unmeasured. Daily aggregation would add storage, scheduling and delivery/retry handling. Recommend local diagnostics and a user-initiated support report for now; consider opt-in automatic reporting only when support volume justifies it. Any change to current delivery or consent needs explicit approval. Revisit using measured request volume, CPU, memory, outbound traffic, support cases and retention requirements. No implementation requested.

## User context

### 2026-12-28T18:21:20.722Z — crash-summary-disable

<!-- user-context:ctx-db083cd000f6 -->
Context: `ctx-db083cd000f6`
Source reference: `codex-desktop:01a2bdd6-4886-7331-81e3-c3d688dd08ff:followup-2`

```text
can u disable auto crash posts
```

## Agent suggestion

### 2026-12-28T18:23:02.689Z — crash-summary-disable

User authorized disabling automatic crash posts (ctx-db083cd000f6). Local website receiver now rejects crash_detected without Discord requests or storage, including older clients. Focused HTTP test passed with a configured webhook and mixed page-visit batch. Local diagnostics and social integration remain unchanged. Website deployment is unverified; the dormant webhook helper remains for bootstrap compatibility. Consider retiring obsolete webhook setup tooling during a separate cleanup.

## User context

### 2026-12-28T18:36:23.494Z — crash-summary-deploy

<!-- user-context:ctx-1e3bc28f26fd -->
Context: `ctx-1e3bc28f26fd`
Source reference: `codex-desktop:01a2bdd6-4886-7331-81e3-c3d688dd08ff:deploy-request`

```text
can u  deploy the change
```

## Agent suggestion

### 2026-12-28T18:44:07.780Z — crash-summary-deploy

Deployment verified for ctx-1e3bc28f26fd. Release 9a468def1f2fad3f3eb7df066b4c95812ebc0a04 is active, receiver SHA-256 1a0772b3d6eee74afe287a554bf9cbd21efe59d70ab812b4cfb2e9bf4f65ec7e. Manifest SHA-256 f1bcc3311cfb6f2277a8a61368b71a40c2eb609aa9de23a0d717a5c4bd398eea. Live crash event returned 202 accepted=0 rejected=1. API online, homepage and readiness 200, invalid sign-in 401, PostgreSQL ready. Free space 5377380352 bytes. Previous release retained. Full npm test failed on unrelated tests including username normalization; focused test passed. Scoped helper corrected public probe and isolated generated files before activation.
