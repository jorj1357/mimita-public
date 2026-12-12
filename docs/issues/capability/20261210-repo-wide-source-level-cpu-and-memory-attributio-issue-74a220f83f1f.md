# issue-74a220f83f1f: Repo-wide source-level CPU and memory attribution with test-linked reports

## Human report (verbatim, immutable)

> can u do that next thing liek \nhow do we see what line of code like whole repo wide language agnostic what line in what file is doign what amount of work like contriubutes N% of cpu usage and N% of ram usage from  this iso 8601 time to this iso 8601 time and this si how we got that like link to the test and stuff adn what to do about it


## Agent suggestion

### 2026-12-10T18:23:05.868Z — repo-work-attribution

can u do that next thing liek 

how do we see what line of code like whole repo wide language agnostic what line in what file is doign what amount of work like contriubutes N% of cpu usage and N% of ram usage from  this iso 8601 time to this iso 8601 time and this si how we got that like link to the test and stuff adn what to do about it

## Agent suggestion

### 2026-12-10T18:28:07.780Z — repo-work-attribution

The review-ready contract is now at docs/specs/performance/repo-source-attribution.md and routed from docs/ROUTER.md. It remains DRAFT because profiler owners need to settle runtime adapters, allocation/live-byte method, acceptable overhead, event names, host support and retention before source edits. It reuses the existing WPR capture and C++ DWARF source-line example, perf-watch/perf-attribution runtime scopes, system-resource-measurement sampler, and perf-allocator aggregate counts. It states that CPU line shares are sampled estimates and that OS RSS/private bytes cannot be truthfully split among lines; line-level memory is only tracked live allocations where the adapter observes allocation and free events. Existing related issues: issue-ed3ac775283d (process/game CPU investigation), issue-b9edd402e658 (host/process resource sampling), issue-acf28dc22c85 (dashboard CPU). No code, build, or runtime behavior changed.
