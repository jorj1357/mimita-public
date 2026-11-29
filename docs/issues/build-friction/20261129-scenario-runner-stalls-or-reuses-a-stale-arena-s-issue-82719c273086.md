# issue-82719c273086: Scenario runner stalls or reuses a stale arena server, leaving the client with no vehicle

## Human report (verbatim, immutable)

> why did it stall why its taking 17 min


## Agent suggestion

### 2026-11-29T01:26:05.258Z — rocket-rl-boost-smooth-proof

Additional root cause for the stall/low-quality test evidence: the isolated test-run client starts with its GLFW window hidden. EnumWindows for run 20261129_012128 client pid 30216 returned mimita.exe hwnd 4065652 with IsWindowVisible=False (and MainWindowHandle=0). While hidden, the jitter probe collected only 148 vehicle samples in 10 s (~15 fps), so its 0.84 m second difference was frame pacing, not physics. Calling ShowWindow(hwnd, SW_SHOW)+SetForegroundWindow made IsWindowVisible=True; the next probe is expected to collect ~600-1200 samples. Suggestion: for visual or jitter-proof scenarios, launch the client visible/focused (or call ShowWindow) and record the sample rate; reject a jitter verdict with fewer than ~30 samples/s and say the window was hidden. This also explains why some scenario runs felt stalled while the game was running.
