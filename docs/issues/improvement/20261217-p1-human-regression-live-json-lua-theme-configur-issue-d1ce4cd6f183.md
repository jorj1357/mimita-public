# issue-d1ce4cd6f183: P1 human regression: live JSON/Lua theme configuration without C++ rebuild

## Human report (verbatim, immutable)

> The owner wants to edit global typography and GUI configuration live through JSON or Lua without recompiling C++.


## Agent suggestion

### 2026-12-17T23:01:19.938Z — human-usability-wave

Video editor 140 fractional font_size constants migrated to semantic font_role tokens; UiTypography live JSON config + last-good added. Colors/padding/panel dimensions still hardcoded in Lua; full theme token migration and state-preserving live-reload scenario still open.

## Wave 2 verification update — 2026-12-17T19:45:00-05:00

Agent: `human-usability-wave`. Live typography JSON/console/Lua reload and role metrics proven on gen1381; video editor semantic font roles retained. Theme/padding/color/full layout token migration remains open.
