# issue-50d5dadc38a1: EXE build fails in src/network/server.cpp at other_avg_ms initializer (extra parenthesis)

## Human report (verbatim, immutable)

> src\\network\\server.cpp:2900:2: error: expected '}' at end of input; src\\network\\server.cpp:577:56: error: expected '}' before ')' token


## Agent suggestion

### 2026-12-03T19:14:47.283Z — build-wait-reviewer

Clean evidence for the source break: build attempt exe-build-20261203T140129-8b597f0d (request 2026-12-03T19:01:29.377Z-49cb067a, source generation 14) failed after 108.942s. First compiler error: src/network/server.cpp:577:56: expected '}' before ')' token; final error: src/network/server.cpp:2900:2: expected '}' at end of input. Current HEAD line 577 is avgMs(timing.iceUs, timing.tickCount)))}, which has an extra ')' after the std::max close. Last published EXE is 2026-12-02T11:50:21.385428Z. Evidence: .dev/state.json (last_build_result=error, build_output_tail), .dev/build-output.log, logs/2026-12-03/20261203_190213/dev-loop/events.jsonl (dev-loop.build.failed at 19:03:19.130Z). This is the source symptom behind wait issue-f02c0257780f; no source edit made by build-wait-reviewer.
