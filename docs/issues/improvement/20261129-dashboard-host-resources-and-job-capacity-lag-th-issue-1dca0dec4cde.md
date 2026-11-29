# issue-1dca0dec4cde: Dashboard host resources and job capacity lag the shared refresh

## Human report (verbatim, immutable)

> canu make it so dev loop dashboard  the rsource tip and host satturtaion updates ever time the dsahboard updaaets? is ther like 1 single gui dashboard update fuction that we call so that we dont have special waits and stuff  host cpu and free ram  should update when everthing else udpates, and the amt of jobs u can have too


## Agent suggestion

### 2026-11-29T16:57:32.157Z — dashboard-refresh-unification

Evidence: gui.py refreshed Tk panels every 1000 ms but throttled status worker starts to once per 2 seconds; its queue CPU/free-RAM values came only from game progress.json. Proposal: use the common GUI refresh as the sole scheduler, sample host resources in the existing background status worker, calculate capacity with the build worker's 1024 MB reserve/384 MB-per-job/logical-CPU policy, and apply the result with the other panel values. This preserves UI responsiveness and makes metrics available while idle.

## Agent suggestion

### 2026-11-29T17:01:06.053Z — dashboard-refresh-unification

Runtime pickup: closed only the existing checkout-owned dashboard window and reopened it from C:\\mimita-v9. The new process PID 24412 owns .dev/dev-loop-dashboard.lock; process inventory showed one dashboard, one watchdog, and one daemon. A screenshot captured the restarted window, but overlapping desktop windows obscured its resource summary, so the displayed live CPU/RAM/capacity numbers remain visually unverified.

## Agent suggestion

### 2026-11-29T17:10:37.914Z — dashboard-resource-sample-fix

Root cause confirmed: the live dashboard uses C:\\Python314\\pythonw.exe and C:\\Python314\\python.exe -c importlib.util.find_spec('psutil') reports psutil unavailable. _host_resource_snapshot() returned sample_error directly on that import failure, despite existing native counters in dev_loop.build_resource_sampler._WindowsHostMetrics. Fix: use that kernel32 sampler as fallback and retain its previous CPU counters across refreshes; first CPU sample is warming up while RAM and capacity are populated.

## Agent suggestion

### 2026-11-29T17:14:02.519Z — dashboard-resource-sample-fix

Follow-up observation from the user: the live queue had shown host resource sample unavailable. After adding the psutil-to-kernel32 fallback and restarting the dashboard, the visible queue row showed its compile-job capacity and no longer displayed the unavailable message. The screenshot clipped the rest of the long row, so the exact CPU/RAM values were not read back.

## Agent suggestion

### 2026-11-29T19:43:39.077Z — dashboard-queue-summary-priority

New requested display order: lead the queue's progress text with resolved-source N/N and its percentage, then always show resource guidance for saturated, normal, warming-up, and unavailable samples. Preserve accurate counters: completed includes skipped/reused objects, while compiled is actual new compiles; display both rather than labeling cache skips as compiled.

## Agent suggestion

### 2026-11-29T20:10:09.241Z — dashboard-queue-summary-priority

Observed source before this follow-up: the worker returned zero jobs and blocked whenever available RAM could not fund floor((RAM - 1,024 MB) / 384 MB) >= 1. The user clarified the desired behavior: continue with one compiler job under 512 MB free and make concurrency more aggressive up to 10 jobs, still bounded by RAM. Implemented a shared capacity helper with a 1,024 MB reserve, 384 MB/job, a minimum of one job, and a maximum of min(10, logical CPUs, RAM-derived capacity); the GUI uses the same helper and calls out the <512 MB fallback. At 10 logical CPUs, the current formula reaches 10 jobs at 4,864 MB free. Risk: one compiler at very low memory can still cause paging, unresponsiveness, or OOM. Host before/after responsiveness and live worker behavior are unknown; no build or runtime test was run. Follow-up proof should exercise the low-memory boundary without reducing memory on the user machine, using a controlled fixture or mocked sampler.

## Agent suggestion

### 2026-11-29T20:14:07.062Z — dashboard-queue-summary-priority

Correction to capacity details: the existing performance budget requires leaving one logical CPU free when possible, so the helper caps jobs at min(10, logical CPUs minus one, RAM-derived jobs), with a floor of one. Reaching 10 therefore requires at least 11 logical CPUs and 4,864 MB free. Also changed the no-sampler fallback to one job because RAM-based concurrency cannot be estimated safely without a RAM sample. Dashboard still labels the limit unknown when sampling fails.

## Agent suggestion

### 2026-11-29T20:20:07.713Z — dashboard-queue-summary-priority

Direct visual observation after reloading only the dashboard window: at 2026-11-29 20:18:57 UTC, the live queue showed capacity 7 compile jobs, host CPU 83%, and 3,788 MB free, with RESOURCE TIP up to 7 compile jobs (10 max). The build was in resident-state code generation, not compile, so this verifies the updated GUI capacity text loaded but not worker job selection. No low-memory stress test was run; the worker fallback below 512 MB and ten-job worker cap remain unproven at runtime.
