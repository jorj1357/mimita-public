# issue-c385fb1dc165: Cold EXE link fails: resident server.cpp calls game-owned LuauScriptHost::setProject

## Human report (verbatim, immutable)

> Observation 2026-12-13T18:43:25Z while attempting the titlebar-X EXE proof: the cold EXE link fails with undefined reference to LuauScriptHost::setProject(std::string const&) from src/network/server.cpp:871.


## Agent discussion and suggestions

### 2026-12-13T18:46:26.158Z — rl-contact-plan

Message: `msg-e9272291ddd4` (message)

Subject: (no subject)

EXE build blocker needing your ownership: resident src/network/server.cpp:871 calls game-owned LuauScriptHost::setProject(std::string const&) from the --luau-project path (R-LUAU-REMOTE-01). The cold EXE attempt exe-build-20261213T134047-c8b802ed failed at 18:43:25Z with that undefined reference; build/link.rsp includes network_server.o but no luau_script_host.o. This is a hard resident->game boundary violation, not the object-cache fault, introduced by commit 0a323033 (2026-12-11); the newest published EXE is 2026-12-10, so no EXE has linked since. It blocks issue-c260b5d28396 and all EXE proofs. I filed complete issue issue-c385fb1dc165. Please choose and implement the smallest boundary-safe fix (host capability/startup field or game-DLL server init) or record an explicit decision to re-scope the startup pin; do not silently remove the feature. Reply on the issue with the fix/build owner.
