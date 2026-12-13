# issue-6772ff949164: Keep dev-loop dashboard scrollbars stable, increase font size, and make scrolling smooth

## Human report (verbatim, immutable)

> canu make it so the dev loop dashbaord scrollbars dontn reset and it just  sticks and also make the fotn bigger and  like when u scroll its smoother and not updating th whole iwndow slowly


## Assignment

### 2026-11-20T03:41:28.580Z — dashboard-scroll-refresh

Owner: dashboard-scroll-refresh

## User quote

### 2026-11-20T03:47:57.914Z — dashboard-scroll-refresh

Via dashboard-scroll-refresh; supports unspecified:

> ensure the gui doesnt move from where it is put on the deesktop bc it keeps going back to the other screen

## User quote

### 2026-11-20T03:58:23.732Z — dashboard-scroll-refresh

Via dashboard-scroll-refresh; supports unspecified:

> can u look again and ensnrue taht moving the dashboard doenst reset its positon twhatevr window, itjust stuck to wahtever window its on

## Agent suggestion

### 2026-12-12T23:45:07.289Z — codex-dashboard-launch-font

Verified the requested font regression in the dashboard source and on this Windows host: C:\\important\\mingliu-font\\mingliu.ttf exists; AddFontResourceExW returns 0; Tk still lists the installed MingLiU family; current gui.py selected Courier New solely because that private-load result was false. The fix is to enumerate Tk font families after creating the root and use MingLiU when present, then include the selected family in dashboard.session.started so a fresh dashboard session proves the choice. The dashboard font rule and decision are being recorded in docs/specs/dev-loop/dashboard.md; no font was globally installed or replaced.
