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
