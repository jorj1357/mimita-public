# Dashboard button outlines
- Date: 2026-12-24
- Status: live outlines observed, hover and leave captured

# Decision record
The first restarted dashboard showed that Tk highlight settings did not visibly outline buttons on Windows. A red frame around the shared button provides a two-pixel border. Per-button styling was rejected because it duplicates the styling owner. Check the full border and hover/leave colors in the live dashboard.

# Changes
- devscripts/dev_loop/gui.py: shared outlined button frame, red pressed text and focus underline.
- docs/specs/dev-loop/dashboard.md: R-DASHBOARD-BUTTON-01 border contract.
- Existing default theme uses #282828 hover.

# Validation
Python compilation passed. Restart GUI was invoked after the frame change. Live screenshots show outlines on titlebar, section, process and launch buttons. Captures are in dashboard-button-evidence/ beside this record. Hover and leave were exercised using the section toggle and a blank dashboard area. Other themes and disabled/keyboard behavior were not visually checked. No game build was requested.
