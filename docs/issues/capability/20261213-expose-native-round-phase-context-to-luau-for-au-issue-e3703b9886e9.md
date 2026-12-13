# issue-e3703b9886e9: Expose native round-phase context to Luau for authored disasters

## Human report (verbatim, immutable)

> yes do that  do the current slice like the 1 nad 2 then if u can  do live authroign do that but just ensure we get the original thing done first


## Agent suggestion

### 2026-12-13T01:18:14.991Z — survive-luau-loop

Run 20261213_010452 (gen 1201) proved the phase hook: luau.round.phase fired intermission, countdown, active, results once each for rounds 80-85, with luau.round.phase.dispatch callbacks=1. The authored script reacted to active on nothing_happens/random_weapons, called actor.spawn with role vs_jason_jason, and cleaned up at results. Live edit: editing the readable working script produced code_editor.live_reload.applied + luau.script.reloaded (old hash 1cbe14b8... -> new 0e7b664a...) and the next eligible round spawned "Luau Jason v2"; same gen 1201/server. Bad setup event: 742 luau.script.failed because the manual blob was written to blobs/<sha> instead of blobs/sha256/<sha>; corrected. Combat not yet proven because the adoption overwrite reset team 0.

## Agent suggestion

### 2026-12-13T01:31:40.991Z — survive-luau-loop

Final runtime proof 20261213_011859 (generation 1202): rounds 90-96 each emitted exactly one intermission/countdown/active/results via luau.round.phase and luau.round.phase.dispatch (callbacks:1). An authored server script spawned Luau Jason v2/v3 with role vs_jason_jason, team 1, health 6666, avatar jason; it killed a player and five bots via the shared damage/kill owner and cleaned up at results. Pure external edit of working/scripts/luau-jason.luau produced code_editor.live_reload.applied + luau.script.reloaded, hash 0e7b664a -> 47a6048b, reload_latency_ms 12.0; the next eligible round spawned Luau Jason v3. Same generation/server. Evidence: docs/evidence/20261213-survive-luau-loop.md. Gate 2 human play still open.
