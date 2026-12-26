# Dashboard pointer scrolling
- Date: 2026-12-24
- Status: implemented and manually exercised

# Decision record
The old global wheel handler ran after Tk class bindings and selected canvases by screen rectangles. This could send a wheel event to multiple views or to a covered canvas. A separate handler per widget was rejected because nested ownership would remain inconsistent. The shared handler resolves the visible widget's ancestors and runs before class bindings. It highlights the matching scrollbar and uses small increments. R-DASHBOARD-SCROLL-01 in docs/specs/dev-loop/dashboard.md records the contract.

Falsifiable check. Scroll over a nested pane and confirm its content moves while the outer header stays fixed. Scroll over a collapsed section header and confirm the outer dashboard moves. The highlighted scrollbar should follow the pointer's viewport.

# Changes
- devscripts/dev_loop/gui.py: shared scrollbar highlighting, pointer-based wheel routing and early bind tags.
- docs/specs/dev-loop/dashboard.md: R-DASHBOARD-SCROLL-01 contract and decision.

# Validation
Python compilation passed. In a restarted dashboard, scrolling over the build pane moved its contents while its header remained in place. Scrolling over a collapsed section moved the outer dashboard. The corresponding scrollbar highlight was visible. High-resolution wheel devices, popup lists and all nested sections remain unverified.
