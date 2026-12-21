# Restart watcher menu

- Session `restart-watcher-menu`
- Status menu and component tests complete, live dashboard verification blocked

# Decision record

- Problem and evidence. Restart watcher was nested under More → Behavior. The user requested direct access from More and a live click.
- Alternatives. Keeping the nested item was rejected because navigation requires another step. Duplicating the action was rejected because duplicate entries could drift.
- Chosen option. Register the existing callback directly on the More menu.
- Why this option: The existing verified restart path remains the only owner of watcher replacement.
- Falsifiable check: Invoke the Tk menu item and verify the callback fires once. Verify the live watcher PID changes after a dashboard click.
- Specification `docs/specs/dev-loop/dashboard.md`.

# Changes

| Path | Change |
| --- | --- |
| `devscripts/dev_loop/gui.py` | Place Restart watcher directly under More. |
| `devscripts/quality/test_dashboard_resource_budget.py` | Invoke the Tk menu item and check the CLI target. |

# Verification

- 37 focused tests passed, including the Tk menu invocation.
- Windows Computer Use failed with `Managed execution requires a usable CODEX_CLI_PATH`. The live dashboard could not be restarted or clicked.
- The equivalent CLI refused to restart because watcher PID 26776 was unavailable in this session. Live PID replacement remains unverified.
