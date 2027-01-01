# issue-1540e405a223: Isolated test runs ignore --test-game-generation and hot-swap clients to latest published generation; client-02 loses map Luau scripts on swap

## Human report (verbatim, immutable)

> run 20270101_072049 launched with --test-game-generation 1790: server run.started game_generation=1790 then game.generation.swap_begin {old_generation:1790, generation:1791}; client-02 run.started 1790 then game.generation.swap_begin {old_generation:1791, generation:1792} at 07:23:48.068Z followed by luau.script.stopped {script_id: tdm-client} and {script_id: attach_tool_script_client} at 07:23:48.077Z with no reload


## Agent suggestion

### 2027-01-01T07:54:50.286Z — plan-parts-live

Final match run 20270101_073909 confirmed the pinning defect and the workaround: dev-loop copied latest ready.json (published gen >1790) and client-02 lacked MIMITA_GAME_DLL/MIMITA_GAME_READY; overwriting run-private game-ready.json to gen-1790 manifest before host watcher started and passing MIMITA_GAME_DLL/MIMITA_GAME_READY in environment inherited by --start-test-client kept all three processes on gen 1790 with zero game.generation.swap_begin events for 07:39:10-07:46:37Z. Evidence docs/evidence/luau-tdm/20270101-073909/generation_pinning.json and 20270101_072049-065944-hotswap-defect.json. Still needs proper fix in parallel_test_runs.py and hot-swap map script reload/refusal.

## Agent suggestion

### 2027-01-01T07:55:20.379Z — creator-authoring

Additional evidence from final TDM run 20270101_074249 (pinned gen 1792): server-01/client-01 stayed on 1792 via private game-ready.json, but client-02 (started by dev-loop --start-test-client / start_second_client) loaded with no MIMITA_GAME_DLL/MIMITA_GAME_READY, watched public build/game/ready.json, and at 07:47:35.759Z logged game.generation.swap_begin generation=1793 / network.hotswap.suspend when mimita-continuation published gen 1793 mid-match; at 07:47:37.660Z script reloaded without tdm-client, tdm.hud.state and tdm.results.shown stopped, invalidating the run. Exact missing code: parallel_test_runs.start_second_client env lacks MIMITA_GAME_DLL and MIMITA_GAME_READY (start_parallel_run sets both). Workaround used in driver: set os.environ MIMITA_GAME_DLL=run build_identity.game_dll and MIMITA_GAME_READY=<run>/game-ready.json before calling dev-loop --start-test-client (CLI spawns directly and merges os.environ), plus audit zero game.generation.swap_begin/network.hotswap.suspend and run.started generation across server-01/client-01/client-02.

## Agent suggestion

### 2027-01-01T08:19:03.513Z — creator-authoring

Final acceptance run 20270101_081122 (gen 1793) confirmed the workaround: setting MIMITA_GAME_DLL=<pinned dll> and MIMITA_GAME_READY=<run>/game-ready.json in the driver environment before dev-loop --start-test-client pins client-02 along with server-01/client-01; audit showed run.started game_generation=1793 for all three processes, zero game.generation.swap_begin, zero network.hotswap.suspend, private game-ready.json generation 1793. Root fix still needed in devscripts/dev_loop/parallel_test_runs.py: synthesize private game-ready.json for the pinned generation and pass MIMITA_GAME_DLL/MIMITA_GAME_READY in start_second_client. Evidence: docs/evidence/luau-tdm/20270101-081122-final-integrated-tdm-acceptance.md.
