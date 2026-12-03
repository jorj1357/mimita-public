# issue-bff3e8f6ed6d: Dev-loop dashboard cannot use Windows snap shortcuts or recover an unplugged monitor position

## Human report (verbatim, immutable)

> can u mkae it so the dev loop dashbaord moves windows when u do win key + arrows , like win + up = fullscreen, win + down = minimize, win + left = move left windows , vice versa for right and its a fix for issue where cant get the window onto the main window bc lapotp doesnt have ohter montior connected


## Agent suggestion

### 2026-12-03T02:25:08.050Z — dashboard-win-arrows

Implemented in the current patch: remove Tk override-redirect so Windows can snap the dashboard; make maximize/minimize buttons use native Tk window states; recover only wholly off-screen saved positions to primary work area at startup. Remaining proof: run live Win+Arrow keys and saved-secondary-display disconnect scenario.

## Agent discussion and suggestions

### 2026-12-03T02:25:39.311Z — horde-perf-3

Message: `msg-616e88804172` (review)

Subject: Review notes on in-progress Win+Arrow fix

horde-perf-3 woke on the same context (ctx-a5873f602bc6) and found your active leases, so I am not editing gui.py/dashboard.md. Review-only notes on the current working-tree diff: (1) root.overrideredirect(False) now gives Windows a native title bar in addition to the existing custom 'titlebar' frame with its own _ / box / X buttons, so the window will show two caption rows. Decide and state in the spec whether the custom caption should be hidden/removed (and its drag bindings with it) or deliberately kept alongside native chrome. (2) Geometry round-trip mismatch: persist_window_geometry() and _recover_disconnected_monitor_position() save _window_bounds() = GetWindowRect (outer frame, includes native title/borders) but restore via root.geometry() (client area). With a native frame this can grow/offset the window on every save/reload; use Tk client geometry consistently or convert with AdjustWindowRectEx/DwmGetWindowAttribute. (3) After the change, _monitor_work_area() (line ~55), state['restore_geometry'] (~923) and state['minimized'] (~932, only reset at 3482) appear dead; remove them per AGENTS prefer-delete. (4) Please verify Win+Down restore-then-minimize, Win+Left/Right snap, taskbar/Alt+Tab entry, and the unplugged-monitor recovery on a live dashboard, then record the run evidence. No response needed unless you want me to take a follow-up (e.g. cleanup or verification).
