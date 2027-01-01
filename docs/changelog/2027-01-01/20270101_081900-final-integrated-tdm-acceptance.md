# Final integrated TDM acceptance — Luau snapshot, terminal evidence, and world-project replacement fixes

Session: `creator-authoring`
Issues: `issue-734b62c71cd1`, `issue-968b4a30abcf`, `issue-eb1310e3795e`,
`issue-3eb6fc359e3d` (follow-ups: `issue-1540e405a223`, `issue-55883d1dde58`)
Status: fixes and final default-timing two-client TDM acceptance proven on
pinned generation 1793, run `20270101_081122`; human visual acceptance open

# Decision record

**Problem and observed evidence.** The gen-1790 TDM slice accepted the Luau HUD
and authored-project map candidate surface only with isolated fixture tuning
(`60/40/45` timings) and noted two transport/log defects plus two harness
gaps: (1) `issue-968b4a30abcf` — late-joining client-02 rejected a Luau
snapshot with `content hash mismatch` because a single assembly slot was
shared by interleaved snapshot kinds; (2) `issue-eb1310e3795e` — the 25 KB
`worldproject script-save` command was truncated by the 16 KB host log field
cap, so operator evidence could not prove `requested`/`delivered`; (3) during
the gen-1792 final run, `issue-3eb6fc359e3d` reproduced as
`code_editor.script.save_rejected {reason="cannot replace file: Resource device"}`
with working `tdm-client.luau` absent while `scripts.json` stayed baseline:
`WorldProjectStore::writeAtomic` staged a `.write-*.luau` temp inside the
watched readable directory, deleted the destination first, and ignored the
delete error while server-gui reconciliation adopted the temp file (40
`code_editor.external_file.detected` events); (4) `issue-1540e405a223` —
`start_second_client` omitted `MIMITA_GAME_DLL`/`MIMITA_GAME_READY`, so
client-02 hot-swapped from gen 1792 to newly published gen 1793 mid-match;
(5) the acceptance driver pressed `L` even though test clients launch with
`--unlock-cursor`, re-locking the cursor; a 60 s optional reload wait then
crossed a natural second map-vote rotation.

**Options considered.**

1. Retry the flaky save and late join without changing owners. Rejected because
   deterministic snapshot/evidence failures occurred under interleaving/load
   and the replacement failure deleted the readable script (data loss) while
   violating the world-project atomic-write spec.
2. Add a second snapshot queue, a second log truncation path, or a second
   atomic-write helper. Rejected because duplicating an existing owner
   (`multiplayer-tick.cpp` snapshot assembly, `terminal.cpp` command events,
   `MimitaPaths::writeTextAtomic`) would drift.
3. Keep the isolated fixture timings and vote-watcher shortcuts for the final
   proof. Rejected because default-timing acceptance and a real
   authored-project vote click through the autonomous operator were required.
4. **Chosen:** per-kind bounded snapshot assemblies with unique-byte coverage
   and hash verification; producer-side deterministic bounded command
   arguments plus request-id correlation fallback in the operator; reuse
   `MimitaPaths::writeTextAtomic` (non-`.luau` staging + atomic replace retry
   preserving the destination) for all world-project writes; add an operator
   restore of the valid edited script after the invalid-retention probe; make
   cursor-unlock adaptive to observed cursor state; wait on the rejoining HUD
   state hash/title instead of an optional reload event; and for the final
   run pin client-02 with the documented `issue-1540e405a223` environment
   workaround while leaving the root test-harness fix filed. Update the
   networking, terminal, debug-logging, TDM, and world-project specs with the
   decisions before implementation.

**Why this option:** Each change stays in the existing single owner and
removes a duplicate or race instead of adding a workaround path; the final
proof uses repo default timings, real pointer/menu input through the operator,
and zero fixture tuning.

**Falsifiable check:** On pinned gen 1793 run `20270101_081122`, both clients
must launch through the normal menu with default 180/5/8 TDM timings, show
zero `luau.snapshot.rejected`/`superseded`, exhibit bounded terminal args for
the 25,197-byte live save (request `parallel-ccc2cacd20f948fb`,
`<omitted 25128 bytes fnv1a64=9937a565e236a716>`), reload valid live edits on
both clients while rejecting invalid source and retaining the prior hash,
resolve the operator pointer click on `tdm_vote_4` to
`project:creator_tdm_map_proof_v1` and an applied map swap, complete two
client-02 reconnects (edited and baseline) on the project map, preserve the
prior readable script/manifest under a forced replace failure, show zero
temp-file adoption events, and show all three processes pinned to gen 1793
with zero generation swaps. All checks passed (34/34 operator steps
evidenced; verdict `pass`).

The durable decisions live in
`docs/specs/networking/networking.md`,
`docs/architecture/terminal-commands/terminal-commands.md`,
`docs/specs/debug-logging/debug-logging.md`,
`docs/specs/gamemodes/luau-authored-teamdeathmatch.md`, and
`docs/specs/world-projects/world-projects.md` (Decision logs).

## Changed paths

| Path | Change |
| --- | --- |
| `src/network/multiplayer-tick.cpp` | Per-snapshot-kind bounded Luau assembly map, unique-byte coverage bitmap, session/revision/contentHash/total validation, Welcome clears assemblies |
| `src/devtools/terminal.cpp` | Deterministic bounded terminal command arguments (`<omitted N bytes fnv1a64=...>`) for received/resolved evidence under the 16 KB host cap |
| `src/worldproject/world-project-store.cpp` | `writeAtomic` delegates to existing `MimitaPaths::writeTextAtomic` (non-`.luau` staging, atomic retry replace preserving prior destination); removed duplicate temp-name helper |
| `devscripts/dev_loop/operator.py` | Queue request-id correlation fallback for truncated/legacy command fields |
| `devscripts/quality/test_agent_evidence.py` | Test covering truncated long-command evidence correlation stages |
| `config/hot-reload/packet-ledger.json` | Refreshed generated ledger that was stale and blocking the codegen gate before build gen 1791 |
| `docs/specs/networking/networking.md` | Per-kind Luau snapshot reassembly and good/bad evidence rules |
| `docs/architecture/terminal-commands/terminal-commands.md` | Bounded terminal command argument evidence contract |
| `docs/specs/debug-logging/debug-logging.md` | Debug-log decision for bounded command evidence |
| `docs/specs/gamemodes/luau-authored-teamdeathmatch.md` | TDM acceptance decision log (default timings, authored project vote, reconnect) |
| `docs/specs/world-projects/world-projects.md` | Atomic readable-script replacement and non-`.luau` staging rule + Decision log |
| `docs/evidence/luau-tdm/20270101-081122-final-integrated-tdm-acceptance.md` | Final integrated acceptance report with timeline and audits |
| `docs/evidence/luau-tdm/20270101_081122-final-integrated-acceptance.json` | Raw driver report (verdict `pass`) |
| `docs/evidence/luau-tdm/20270101_081122-operator.json` / `.md` | 34/34 evidenced autonomous operator packet |
| `docs/evidence/luau-tdm/20270101_081122-driver.py`, `20270101_081122-plan-menu.json` | Acceptance driver and normal-menu operator plan |
| `docs/evidence/luau-tdm/20270101_081122/` and `20270101_081122-*.mp4/.json` | 42 copied final screenshots, 26 synchronized clips + sidecars, package manifest |

## Build and runtime evidence

- **Build gen 1791** (snapshot + terminal fixes): approved request
  `build-request-3710527ee571`, attempt
  `game-dll-20270101T064429900417Z-2c6589`, published `2027-01-01T06:46:10Z`
  (`build/game/generation-1791/game-g1791.dll`, SHA-256
  `4ec8c0f60c9f1f95d23235c3612ae609777888a28bd394534e2a79ae3be59f95`).
  First request `build-request-fa91076e6f03` failed pre-compile on stale
  `packet_registry_codegen.py` ledger; refreshed and re-requested. Postmortem
  `.dev/build-timings/game-dll-20270101T064429900417Z-2c6589.json`: 99.3 s,
  compile-dominated by `src/network/multiplayer-tick.cpp` 63.4 s; resource
  mean CPU 67.7%, min available memory ~1008 MB.
- **Build gen 1792** (world-project atomic replace): approved request
  `build-request-660fdd872d67`, attempt
  `game-dll-20270101T072243256054Z-9ae226`, published `2027-01-01T07:23:48Z`
  (`game-g1792.dll`, SHA-256
  `897ece2e130652be75c24383ab3ee2f0ba0319343e315eedde33c44238bd04b4`), 2 TUs,
  64.1 s total; resource pressure mean CPU 85.4% / peak 98.4%, min available
  memory 2374 MB.
- **Gen 1793** carries both prior generations forward
  (`build-request-06051b536f14`, published `2027-01-01T07:47:35Z`,
  `game-g1793.dll` SHA-256
  `f476efdf0e4220384057d23e6e8b42af1e5bc5b6c26e82d7a8e02f3fdde147c7`).
- **Final runtime acceptance (PASS):** pinned gen 1793 run
  `20270101_081122` (profile `tdm-validation`, launch mode 30, world projects
  root isolated to `.dev/tdm-final-acceptance-worldprojects` with authored
  `creator_tdm_map_proof_v1` fixture; repo default scripts unchanged).
  34/34 operator steps evidenced. Normal menu pointer path: Play -> Community
  Servers -> Competitive++ -> Team Deathmatch (`tdm_1`, `tdm`,
  `dust2cyberiav4`), GUI server `server-gui-54444826` port 1357, default
  bundled hashes (`9d05d1a4...`, `b0670ca6...`). Both clients reached active
  TDM with default timings (180 s, goal 30); HUD and Tab scoreboard captured
  on both clients. Forced-lock save rejected at `08:12:31.297Z` preserving
  readable hash `b0670ca6...` and `scripts.json` bytes with zero temp
  leftovers; operator valid 25,197-byte live save then reloaded both clients
  to `e3415588...` with bounded received/resolved args
  `<omitted 25128 bytes fnv1a64=9937a565e236a716>` correlation
  `parallel-ccc2cacd20f948fb`; invalid edit rejected on both clients at
  `08:12:36.093/.100Z` retaining `e3415588...`; valid edited restored, then
  baseline restored. Results shown on both clients at `08:15:18.200/.206Z`
  (`BLUE WINS 23-18`, goal 30, `remaining_seconds=5`). Operator pointer click
  `tdm_vote_4` requested `project:creator_tdm_map_proof_v1` at
  `08:15:23.766Z` and cast at `08:15:23.775Z` within the default 8 s window;
  `map_vote_result`/`request_map` at `08:15:31.210Z` and `map.swap.applied`
  at `08:15:31.441Z` (`project_id=creator_tdm_map_proof_v1`); both clients
  active on the project map by `08:15:32.228Z` with HUD/scoreboard captures.
  Client-02 leave/rejoin reconnect 1 on the project map at
  `08:15:50.294Z` showed `e3415588...` / `TEAM DEATHMATCH FINAL ACCEPT`;
  reconnect 2 at `08:16:07.798Z` showed baseline `b0670ca6...` /
  `TEAM DEATHMATCH` on the same map. Snapshot audit: 0 rejected, 0 superseded
  on both clients (7/11 remote project receives); temp-file adoption 0;
  all three processes `run.started generation=1793`, zero swap/hotswap
  suspend; `crashes/` empty.
- **Evidence artifacts:** `docs/evidence/luau-tdm/20270101-081122-final-integrated-tdm-acceptance.md`,
  `20270101_081122-final-integrated-acceptance.json`,
  `20270101_081122-operator.{json,md}`, `20270101_081122-driver.py`,
  `20270101_081122-plan-menu.json`, `20270101_081122-package.json` (26 clips,
  42 screenshots under `20270101_081122/`), raw journals under
  `logs/2027-01-01/20270101_081122/`.
- **Issues:** `issue-968b4a30abcf`, `issue-eb1310e3795e`, and
  `issue-3eb6fc359e3d` fixed, proof records `evidence-563e5cadb877`,
  `evidence-7f87f472d934`, `evidence-496e7d21bcf8` (proven), and closed;
  `issue-734b62c71cd1` updated with final acceptance evidence (left open for
  broader mode ownership); `issue-1540e405a223` updated with pin workaround
  evidence (root harness fix still open); `issue-55883d1dde58` (Play Test
  host crash) left open and not claimed.

## Coordination and ownership

- Work stayed in the shared checkout and root dev-loop; builds were requested
  with build notes and auto-approval, never invoked directly.
- Other agents' active runs (fun counter strike / NPC runs at 07:20-07:24Z),
  edits, and leases were preserved; only this session's isolated runs were
  started and stopped (`--stop-on-finish` and explicit stop of run
  `20270101_081122` included in the report; reload/overlap tests preserved).
- The `issue-1540e405a223` workaround was applied in the driver environment
  only; `devscripts/dev_loop/parallel_test_runs.py` peer changes were not
  overwritten.

## Remaining gaps

- Human visual acceptance of HUD/vote/results/project-map layout and
  readability remains for user review; sampled framebuffer frames are not
  human desktop acceptance.
- Root test-run generation pinning fix for `start_second_client` remains
  filed as `issue-1540e405a223`.
- Host Play Test crash `issue-55883d1dde58` remains open and tracked
  separately.
- `MimitaPaths::writeTextAtomic` reports `win32=0` on replace failure because
  it calls `GetLastError` after removing the temp file; preservation behavior
  is proven, diagnostic string accuracy remains a follow-up.
