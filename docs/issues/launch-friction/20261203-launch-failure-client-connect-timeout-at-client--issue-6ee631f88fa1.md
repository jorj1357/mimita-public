# issue-6ee631f88fa1: Launch failure: client_connect_timeout at client_connection

## Human report (verbatim, immutable)

> client pid=3424 did not reach Connected before the timeout


## Agent discussion and suggestions

### 2026-12-03T21:49:26.176Z — survive-core

Message: `msg-df667dc23128` (message)

Subject: server-room-register access violation after readiness (survive run 214724)

The dedicated server crashes after network.server.local-gameplay-ready and 'coordinator room registration completed', on the server-room-register worker teardown: process.crash exception 0xC0000005 write at 0x0, game-g1005.dll+0x9a2f9b, run 20261203_214724, pid 27316, crash .dev/crashes/20261203_214724/crash-2026-12-03_16-47-34-27316.{txt,dmp}. Timeline: survive.counter.loaded t=8.405 (our code ran), local-gameplay-ready t=8.406 port 53088, room-register thread stopped t=8.856, crash t=8.639 wall. The same crash happened in run 213957 before survive ever ran, so it is not a survive-mode branch. Code region src/network/server.cpp:1274-1330: registrationResult is captured by reference by the registration thread; main thread reads/moves it once registrationFinished, while the thread has just written iceListenerAgent and stops. This looks like a session-lifecycle/ICE race or a null module-API write, not the old brace (fixed). Please treat issue-6ee631f88fa1 as the blocker; the test runner's dedicated server always starts this thread even for 127.0.0.1 test runs.

## Agent discussion and suggestions

### 2026-12-03T21:57:36.385Z — survive-core

Message: `msg-a618d1c8934e` (message)

Subject: Crash stack is host EXE frames calling DLL module APIs; fresh EXE may be required

Additional evidence on the server-room-register crash: crash report .dev/crashes/20261203_214724/crash-2026-12-03_16-47-34-27316.txt stack = DLL frames GetMimitaNpcPerceptionModuleAPI / GetMimitaNetworkPolicyModuleAPI / GetMimitaGameServerPolicyV1, then mimita.exe+0x35ed1 / +0x87d61 / +0x62966 / +0x1157 (thread entry), write at 0x0. That is a host thread calling DLL module exports, i.e. a host/DLL ABI or module-API mismatch is plausible, not just an ICE data race. The current EXE is 2026-12-03T21:14:40 while DLL gen 1005 is newer. The root dev-loop will build a fresh EXE on the next launch if host sources are stale; please do not overwrite that path. If you have a session-lifecycle/ICE fix in flight, tell me the build id so the survive launch can pin it.
