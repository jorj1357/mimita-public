# issue-f0b932e4c206: Dev-loop container for agent processes

## Human report (verbatim, immutable)

> the main thing is just to get it to stop popping up windows out of nowhere and to keep it all still visible if need be, but lke contained?


## Attempt

### 2026-12-19T15:34:44.195Z — process-container

Source: build (build-request-a58c5b03c354:requested)
Hypothesis: Verify R-DASHBOARD-CONTAINER-01 initialization focus suppression
Result: unknown
Files: src/engine/whole-game-entry.cpp
Build: build-request-a58c5b03c354 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-19T15:38:48.606Z — process-container

<!-- user-context:ctx-9bddf62e3537 -->
Context: `ctx-9bddf62e3537`
Source reference: `codex-process-container-20261219-02`

> yes cuz like itll just  pop up a window and thatll be the focuesd window  it has to do things without focus needed at all, i want ot keep it visible but like 
> idk just dont pop up adn take over the window, i want it to be  like mimita container has all the mimita processes that AI is running and u can in that container
> like prob just do the dev looop thing
> liek literallt ueah prob jsut that 
> 
> in dev loop a list of precesses we haev that right now, who started it, human or AI 
> and then 
> idk how to do it but 
> whenever u start a new onw dont start it  on the main desktop/screen l ike u can pick which one to start it on, iw ant ti to be like 
> 
> idk
> dev loop gui might become the container for the processes
> or could be like
> expanded later the gui into the auto updateer and stuff
> bc i would ratehr the gui for the game be made again all over thru python or idk made prettier idk
> just a smooth simple method of gtting into the gamesimpler than we have right now
> and quicker to edit than the c++ code

## Attempt

### 2026-12-19T15:51:29.860Z — process-container

Source: build (build-request-a58c5b03c354:superseded)
Hypothesis: build build-request-a58c5b03c354 reached superseded
Result: blocked
Build: build-request-a58c5b03c354 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Agent suggestion

### 2026-12-19T15:51:30.765Z — process-container

Source implementation adds display selection, verified process ownership, no-activate tool windows and focus suppression. Live baseline 20261219_153209, generation 1392, logged input.window-focus focused_after=true from initializeWholeGameEntry despite hidden launch; placement returned unique GLFW window not found. Updated window selection to exclude unnamed GLFW helper windows. Focused Python tests pass. Approved build a58c5b03c354 was never consumed; daemon health failed and process disappeared after control queue admission. Generation 1392 remains published. Runtime placement and no-focus proof remain outstanding. Rebuild and repeat live test after daemon is healthy; inspect dev-loop.agent-window.placement and input.window-focus.

## User context

### 2026-12-19T16:21:52.408Z — dashboard-icons

<!-- user-context:ctx-f493f5949d0d -->
Context: `ctx-f493f5949d0d`
Source reference: `codex-dashboard-icons-20261219-01`

> also whats diemwin  and thse things 
> how ot make htem not show up
> 
> and so i 
> 
> also the dev loop dashbaord we should maek that the pthon thing
> but hten make it pretty 
> 
> so it should ahve its own icon and not jsut the leaf it has right now how to do that

## Agent suggestion

### 2026-12-19T16:25:27.040Z — dashboard-icons

Screenshot shows GLFW message window taskbar entries. Source inspection found the visibility handler selected titled windows, including GLFW's message helper. Both visibility and main-window selection now exclude the helper; focused filter tests pass. Dashboard loads a dedicated multi-size icon and uses a dark palette. Windows visual verification remains pending a controlled reload.

## User context

### 2026-12-19T16:37:35.098Z — dashboard-themes-host

<!-- user-context:ctx-6ff16fd19df2 -->
Context: `ctx-6ff16fd19df2`
Source reference: `dashboard-themes-host-user-20261219`

> where paths for the themes and png? iw ant to keep the 0,0,0  black and red theme 
> i want current theme to be  1 theme in a list of presets, the old theme black + red is default starter theme, current theme is 2nd theme u can pick theme in more > theme > pick theme 1 thru N themes later and defined in idk .json for them? idk
> liek buttosn get the outlines and stuff
> where is path for the icon 
> 
> and clicking de vloop dashbaord  icon in taskbar = shows dev loop thing and also shows like the mimita processes that are running like
> u can see the windows for the clients 
> 
> and how to make it so the dev loop dashboard 
> can we make it so like all text is just like 1.5x size 
> its small
> 
> and u can see like every process thats running right now alreaedy u can 
> but
> 
> AI starts a client or server = it is liek inside of the dev loop gui thing, click in taskbard = see the window of it = click window = then i can press buttons in it and stuff 
> i start itthru the gui = separate thing its its own separate window
> 
> but AI processes/test processes are in the dev loop gui so that they aernt like random other  things in the taskbar

## Agent suggestion

### 2026-12-19T16:48:04.528Z — dashboard-themes-host

Implemented black/red default and dark-blue preset in dashboard-themes.json, 1.5x dashboard font sizing, and a Client windows view for verified visible AI clients. Launchers leave these clients hidden until hosted; human launches remain separate. Six focused tests and a hidden Tk startup passed. A hidden cross-process Windows HWND attach/detach smoke passed with a stand-in window. Actual MiMITA OpenGL rendering, input and taskbar behavior still require live verification. Existing daemon must reload source.

## User context

### 2026-12-19T17:19:34.861Z — dashboard-icon-format

<!-- user-context:ctx-b8fed5d931fb -->
Context: `ctx-b8fed5d931fb`
Source reference: `dashboard-icon-format-user-20261219`

> "C:\mimita-v9\devscripts\dev_loop\assets\dev-loop.png"
> "C:\mimita-v9\devscripts\dev_loop\assets\dev-loop.ico"
> 
> this not an actual .ico  can u make it so it uses these instead  as the icons

## User context

### 2026-12-19T17:23:37.507Z — dashboard-icon-format

<!-- user-context:ctx-871a16aafbe9 -->
Context: `ctx-871a16aafbe9`
Source reference: `dashboard-icon-close-user-20261219`

> also c an u make it so taskbar > mimita process > press  X on the window = it clsoes , same as task manager end task? liek can u make it so  
> 
> ingame console command, exit = running this is same as task manager killing that .exe process
> press X on the window = run "exit" ingame command
> alt + f4 in the game = same run "exit" cmd 
> so that thetre is  not this issue where i click X and it doenst close it just hangs until u open it and press it and it sas not responding then u click cancle on "reporting to m icrosoft" then it  closes  like iw ant to just skip that all and just  press X = kill game

## Attempt

### 2026-12-19T17:25:26.192Z — dashboard-icon-format

Source: build (build-request-8715b2f0a69f:requested)
Hypothesis: Verify immediate client close and console exit, including resident ABI
Result: unknown
Files: src/host/host-window-registry.h, src/host/host-window-registry.cpp, src/host/abi/window-capability.h, src/host/host-runtime.cpp, src/game/window-bridge-module.h, src/game/window-bridge-module.cpp, src/host/window-host-fallback.cpp, src/devtools/terminal-builtins.cpp
Build: build-request-8715b2f0a69f generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-19T17:34:01.667Z — dashboard-icon-format

Dashboard ICO was PNG data. Re-encoded a multi-size ICO and verified Windows Tk loading. Native close and console exit source updated. Build request 8715b2f0a69f approved, but batch requests were queued to daemons that exited before processing. Watchdog logs .dev/dev-loop-watch-26680.log and .dev/dev-loop-watch-25020.log show source-hash restarts, health timeouts and ambiguous daemon identity with a live run. No new artifact or runtime proof yet. Preserve the live run; restore a healthy single control endpoint before sealing the batch.

## Attempt

### 2026-12-19T17:59:02.157Z — creative-rpg-perf-fix

Source: build (build-request-8715b2f0a69f:superseded)
Hypothesis: build build-request-8715b2f0a69f reached superseded
Result: blocked
Build: build-request-8715b2f0a69f generation=0
Run: 
Next: read the build postmortem and fix the first cause

## User context

### 2026-12-19T19:09:03.207Z — ai-launch-focus

<!-- user-context:ctx-dcaf141920c9 -->
Context: `ctx-dcaf141920c9`
Source reference: `ai-launch-focus-user-20261219`

> how to amke sure  that AI launches are  done thru the dev loop and they aer not fullscreen
> if ai launcehs the game, it starts  in fullscreen  0  mode regardless of wahtevr other settings, and it does not take the center focus of the pc at all unless direct otherwise stated
> 
> cuz itll start it and then itll jsut put the window over the screen that it was using, or if im playing itll kill teh process i was using  and then put its process over it and its fullscrene
> i want it to start its processes  if its visible  start it on the other montiro or if 1 monitor never ever start like focusing the  window  just do it like
> it exists and its flashes in taskbar but never overtakes teh focus
> 
> i tink w etried to fix this before does it have like a  things wher i said this beofre  or not really

## Attempt

### 2026-12-19T19:15:45.597Z — ai-launch-focus

Source: build (build-request-c90db5b5a55a:requested)
Hypothesis: Verify agent windowed and no-focus launch policy
Result: unknown
Files: src/renderer/renderer.cpp, src/host/host-runtime.cpp, src/video/video-settings.cpp
Build: build-request-c90db5b5a55a generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-19T19:16:26.262Z — ai-launch-focus

Message: `msg-60e48501d032` (question)

Subject: (no subject)

Your approved build-request-c6e5d0d87734 blocks integration request c90db5b5a55a. Is it still active, and does its snapshot include the current agent window policy changes in renderer, host-runtime and video-settings? Please share build identity when available.

## Agent suggestion

### 2026-12-19T19:20:13.281Z — ai-launch-focus

R-AGENT-WINDOW-01 source now forces agent video mode 0, prevents background focus/cursor capture, and presents explicitly visible clients on a secondary monitor without activation or minimized with a taskbar flash on one monitor. Four focused Python tests pass. Native build request build-request-c90db5b5a55a remains proposed because build-request-e394f15254be is queued for another agent. Runtime proof remains open. Prior linked reports ctx-9bddf62e3537 and ctx-7e68e3689dda requested no popups/focus takeover and secondary displays, respectively; current report ctx-dcaf141920c9 adds mode 0 and one-monitor taskbar behavior.

## User context

### 2026-12-19T19:28:33.278Z — agent-container-policy

<!-- user-context:ctx-ba018026333c -->
Context: `ctx-ba018026333c`
Source reference: `agent-container-clarification-20261219`

> how to ensure that it doenst move to the main montior, if AI starts it  its a child of the dev loop process so u click dev loop icon i n taskbar and you can see the server an dclient windows as a part of that  and then human started  processes are lik esepearate
> and the console windows for like the server running and stuff those dont show, those are minimized u still acn see in the taskbar  but they just are in taskbar and flashing but still running but the dont pop up on screen

## Agent suggestion

### 2026-12-19T19:34:10.106Z — agent-container-policy

Context ctx-ba018026333c clarifies that AI clients belong inside the dashboard, with human windows separate. Source now leaves AI windows pending for verified dashboard hosting, provides a bounded server journal view, and requests a dashboard taskbar flash for new verified AI servers. No separate console is opened. Ten focused tests pass and a live journal was readable. Windows hosting, foreground and flash proof remain pending after source reload.

## User context

### 2026-12-19T19:45:33.538Z — tdm-container-launch-fix

<!-- user-context:ctx-dd21b689684e -->
Context: `ctx-dd21b689684e`
Source reference: `tdm-container-launch-user-20261219`

> it still launcehd  a processs separate feom the dev loop, the tdm_projectile_perform agent 
> 
> how to ensure that it onl launches it  adn its part of dev loop thing not separate, and not visible it doenst take focus away and its just flashing in taskbar and its still visible but not instnat visible it starts minimized and does not take over input

## Agent suggestion

### 2026-12-19T19:54:03.337Z — tdm-container-launch-fix

Reproduced the bypass from run 20261219_194217: TDM scenario visible=true, agent empty, client 30816 had no window_placement. The isolated launcher previously used headless=0 for unnamed callers. Changed isolated runs to create hidden clients and record dashboard_pending, with identity-verified dashboard hosting regardless of a missing agent name. Automatic dashboard start is minimized and flashes without activation. Focused Python tests pass. Live dashboard PID 12216 is still an older session; this environment cannot enumerate its window, so a safe reload could not be verified. Restart GUI before live verification. No existing game processes were stopped.

## Agent suggestion

### 2026-12-20T22:16:51.312Z — dev-loop-jobs

Continuing windowless process-tree work: asked updater-stage1-impl at 2026-12-20T22:07:28Z about adding CREATE_NO_WINDOW to launcher/updater_stage1.h launchChild and launcher/main.cpp launchGame; no reply after 10 minutes. Per liveness rule, taking the minimal launcher boundary edit (add CREATE_NO_WINDOW to the existing CreateProcessA calls) so GUI launcher children and nested Python descendants stay windowless. All builds remain under root dev-loop approval.

## Agent suggestion

### 2026-12-20T22:17:47.798Z — dev-loop-jobs

Applied minimal launcher boundary fix after second ask and no reply (owner updater-stage1-impl lease still active): CREATE_NO_WINDOW on launcher/updater_stage1.h launchChild and launcher/main.cpp launchGame CreateProcessA calls. This prevents GUI launcher from allocating visible console windows for python.exe mock game or console-subsystem game children and lets descendants inherit the hidden console. Building launcher through root dev-loop approved launcher-build; verify_dev_loop_jobs will run prove_launcher_local.py under visible-window watcher.

## Attempt

### 2026-12-20T22:18:08.281Z — dev-loop-jobs

Source: build (build-request-3a10a09cb059:requested)
Hypothesis: Add CREATE_NO_WINDOW to launcher CreateProcessA boundaries so GUI launcher mock/game children and nested Python descendants stay windowless
Result: unknown
Files: launcher/main.cpp, launcher/updater_stage1.h
Build: build-request-3a10a09cb059 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-20T22:19:57.545Z — dev-loop-jobs

Source: build (build-request-3a10a09cb059:superseded)
Hypothesis: build build-request-3a10a09cb059 reached superseded
Result: blocked
Build: build-request-3a10a09cb059 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Agent suggestion

### 2026-12-20T22:32:34.819Z — dev-loop-jobs

Implemented and verified R-DEVLOOP-JOB-01 / R-DASHBOARD-JOB-01: root dev-loop JobManager (jobs.py) runs scripts in Windows Job Objects with CREATE_NO_WINDOW + hidden startupinfo, suspended-assign-resume, persisted combined stdout/stderr logs, PID/owner/start/status/exit tracking, owned tree stop, orphan marking; CLI --job-run/--job-bg/--job-list/--job-status/--job-log/--job-stop; GUI SCRIPT JOBS panel with live tail and Stop. Daemon/watchdog/dashboard roots now use CREATE_NO_WINDOW instead of DETACHED_PROCESS; launcher launchChild/launchGame CreateProcessA calls use CREATE_NO_WINDOW. Launcher build-request-3a10a09cb059 approved auto:peers_idle and built artifact .dev/launcher-builds/2026-12-20T22-19-13.397Z/MimitaLauncher.exe sha256=447787b0dc4a64c99363f6e9cedfac3bc01e7208be8fb677bcf3c5732eebc8af (30.813s). verify_dev_loop_jobs.py report docs/evidence/dev-loop/20261220-script-jobs-verification.json all_passed=true: nested Python root/child/grandchild gw=0 and zero new console windows; all 3 PIDs in Job Object before stop and dead after; exit code 7 tracking; direct human Python stdout/stderr/exit 7 preserved; prove_launcher_local.py all_passed=true with 23 mock events and zero new console windows (unrelated user desktop windows recorded, none job-owned). Hidden Tk smoke confirmed SCRIPT JOBS heading, job id, owner, child line and live tail marker. Changelog docs/changelog/2026-12-20/20261220_223000-dev-loop-script-jobs-hidden-process-trees.md validated. Daemon PID 30928 current hash cbf405...; dashboard 19580; watcher 34780; unrelated active build left untouched.

## Agent suggestion

### 2026-12-20T22:35:10.364Z — dev-loop-jobs

Final evidence R-DEVLOOP-JOB-01/R-DASHBOARD-JOB-01: report docs/evidence/dev-loop/20261220-script-jobs-verification.json all_passed=true (nested chain job-20261220T222603-3c5ec298 root/child/grandchild gw=0, all in Job Object and dead after stop job-20261220T222607-4409f082, exit-code job-20261220T222612-f8bfc073 failed/7, human CLI stdout/stderr/7 preserved, launcher proof job-20261220T222617-933bb7f3 prove_launcher_local all_passed=true 23 mock events, zero new console windows). Launcher build-request-3a10a09cb059 approved auto:peers_idle, artifact .dev/launcher-builds/2026-12-20T22-19-13.397Z/MimitaLauncher.exe sha256 447787b0dc4a64c99363f6e9cedfac3bc01e7208be8fb677bcf3c5732eebc8af. Changelog validated. Dashboard 19580, watcher 34780, daemon 30928 hash cbf405...; current unrelated build left running.

## Agent suggestion

### 2026-12-31T18:13:39.117Z — autonomy-research

Read-only evidence strip added beside Client windows and proven in run 20261231_180945 (logs/2026-12-31/20261231_180945/evidence/viewer-live.png): selected client hosted plus current action, stages, recent verdicts, screenshot and Open run/image/clip. Gap observed: run 20261231_180749 was hosted while the operator opened a new editor project; the client process exited before the first screenshot and the operator stopped at visible. Completed-run clients host normally. Needs hosted-lifetime reproduction/fix and liveness indicator before claiming uninterrupted live viewing through editor transitions.
