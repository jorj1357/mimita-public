# Production updater integration, feed-resolver proof, and restart deferral proof

- Session: `updater-prod`
- Issue: `issue-0bff776475f1`
- Status: local production-updater integration implemented and proven with local
  HTTP/GitHub mocks and real Windows game/launcher; production publication
  remains blocked on explicit credentials/authorization; issue stays open.

# Decision record

- Problem and evidence. Stage 1 had a local signed-feed updater and real
  installed launcher proof, but production roots were missing: GitHub Releases
  draft/upload/verify/publish, authorized webhook delivery to a builder, an
  exact-commit release-build action in the root dev-loop, a production GitHub
  feed resolver with keyed public-key trust, Discord publication wiring, and
  real multiplayer/unsaved-editor restart deferral proof. Leaving these paths
  unimplemented was rejected because missing publication roots could not
  produce an installable signed release from a verified real `unstable` push.
  Building directly from a dirty checkout or a second CI/compiler was rejected
  because bypassing the root dev-loop breaks build authority; fetching a
  mutable public-key file at runtime was rejected because trust anchors must be
  embedded and reviewed; publishing before upload/asset verification was
  rejected because failed builds or uploads must never replace the last
  working release.
- Chosen option: keep the root dev-loop as the only builder and add an approved
  `release-build` action that validates a clean exact-commit checkout, the
  push event/actor/repository and production env, runs the game + launcher
  builds, packages/signs from the exact commit tree, uploads/verifies GitHub
  draft assets, publishes the `unstable-<full-sha>` prerelease, finalizes the
  transactional channel sequence, and delivers one Discord role-ping outbox
  message. A webhook receiver queues HMAC-verified deduplicated jobs; a builder
  service claims them and submits the root dev-loop action. The launcher
  resolves production GitHub Releases for Stable/Unstable, selects an embedded
  public key by `signing.key_id`, verifies the signed manifest/archive/staged
  inventory, and preserves the previous verified build. Restart deferral checks
  active multiplayer and unsaved editor state (map editor active/dirty/playtest,
  GUI editor/layout unsaved, Luau code editor dirty buffer) before writing the
  exit command.
- Why this option: it preserves one compiler/build authority, single-writer
  sequence leases, offline/rollback safety, and secret confinement while making
  every failure observable and recoverable and enabling exact-commit
  publication after authorization.
- Falsifiable check: mock GitHub HTTP upload/verify/publish and cleanup tests,
  webhook duplicate/dirty/actor tests, interruption recovery, failed
  launcher/upload tests leaving sequence 0 and no Discord, role-ping dedup
  checks, and real launcher/game feed-resolver and multiplayer/editor deferral
  proofs pass; any failed upload/build advances the sequence, sends Discord,
  exits while unsafe, or accepts a dirty/wrong-commit or untrusted-key input
  falsifies the change.

# Changes

| Path | Change |
| --- | --- |
| `devscripts/github_release_client.py` | GitHub Releases REST client: draft, upload, asset verification, publish, delete, asset download; no token logging. |
| `devscripts/release_builder.py` | Exact-commit package/sign/publish, failure draft cleanup, Discord role-ping payload, GitHub interruption recovery, asset verification. |
| `devscripts/release_service.py` | Builder worker claimant with clean exact checkout/optional safe sync, auto-approved build request, root dev-loop submission, durable failure state. |
| `devscripts/dev-loop.py` | Root `release-build` request action, exact-commit release helper hooks, publication thread, coordination updates, daemon restart preserving game pair. |
| `devscripts/dev_loop/release_build.py` | Release descriptor validation, environment credential checks, launcher+GitHub+Discord finalization, failure evidence, recovery entry. |
| `devscripts/dev_loop/launcher_build.py` | Optional allowed statuses for root release-flow launcher build while keeping CLI approval gate. |
| `devscripts/dev_loop/cli.py` | `--request release-build`, `--release-commit`, `--release-job` options. |
| `devscripts/release_webhook.py` | Request body-size bound (413) plus existing HMAC/actor/dedup queue behavior. |
| `devscripts/embed-trusted-key.py` | Embeds reviewed public keys from JSON/legacy input as keyed public-key table; rejects private material. |
| `devscripts/provision-release-key.py` | Generates P-256 keypairs outside the repository, manages public trust config, validates keys. |
| `config/distribution/trusted-keys.json` | Empty reviewed public-key trust map placeholder until production authorization. |
| `launcher/trusted_keys.generated.h` | Empty public-key embedding placeholder, compatible keyed namespace. |
| `launcher/updater_stage1.h` | Keyed trust verification, GitHub Releases channel resolver, pagination/User-Agent, API base test override, archive staging checks. |
| `launcher/main.cpp` | Embedded keyed trust loading, production managed flow trigger, `--github-api-base` test-only override. |
| `src/engine/engine-tick.cpp` | Defer staged restart while multiplayer or unsaved editor work exists, including map/GUI/Luau editors. |
| `devscripts/quality/test_release_production_integration.py` | HTTP client, webhook→service, exact-commit publish, role-ping, failure isolation, recovery tests. |
| `devscripts/quality/test_release_provisioning.py` | Key generation/trust/embed gating and CLI option tests. |
| `devscripts/quality/prove_launcher_github_feed.py` | Real installed launcher/game mock-GitHub feed resolver A→B proof with draft/stable decoys and asset/user-data checks. |
| `devscripts/quality/prove_restart_deferral.py` | Real isolated multiplayer and unsaved editor deferral scenarios plus safe main-menu restart request check. |
| `docs/specs/distribution/distribution.md` | Production integration decision log, `R-UPDATE-DEFER-01`, acceptance/events. |
| `docs/operations/distribution/release-publishing.md` | Setup guide, architecture, failure/recovery/duplicate guarantees, exact credential request. |
| `docs/operations/distribution/release-deployment.env.example` | Environment variable names only (no secrets). |

# Verification

- `python -m unittest devscripts.quality.test_release_pipeline devscripts.quality.test_unstable_publish_local devscripts.quality.test_release_production_integration devscripts.quality.test_release_provisioning -v` -> 41 tests passed (22 pipeline, 7 webhook/transport/builder, 8 production integration, 4 provisioning).
- Game DLL rebuild via root dev-loop request `build-request-38bb1102dfb5` (approved auto:no_peers; build note `5c2aceca4d73`): attempt `game-dll-20261221T044949026199Z-5b908e`, published generation 1442 (`build/game/generation-1442/game-g1442.dll`), 75.828 s total / 58.782 s worker, compiled 2 invalidated TUs, postmortem `.dev/build-timings/game-dll-20261221T044949026199Z-5b908e.json`. Largest cost was compile/link; cache invalidation only missing dependency file for `src/engine/engine-tick.cpp`; no corrective rebuild needed.
- Launcher rebuild via root dev-loop request `build-request-2309a1214fee`: artifact `.dev/launcher-builds/2026-12-21T04-51-41.564Z/MimitaLauncher.exe` SHA-256 `99558d05f828ee710c8725fb9464d5e60363035d9d54fd73aa9a508081a375f6`.
- Production feed resolver real proof (local mock GitHub API, test signing key, not production): `docs/evidence/distribution/20261221-production-feed-resolver-proof.json` all_passed; install A, update A→B via J/restart, installed sequence 2, commit match, new asset hash present, user data preserved, manifest hashes recorded, draft/stable decoys ignored.
- Restart deferral real proof (generation 1442, isolated real game): `docs/evidence/distribution/20261221-restart-deferral-proof.json` all_passed; multiplayer deferral run `20261221_050241` generated `distribution.update.restart_deferred` with no command file/restart; unsaved map editor deferral run `20261221_050306` same; safe-transition run `20261221_050329` deferred in multiplayer then emitted `distribution.update.restart_requested` after `mainmenu` and wrote `{action: exit, build_id: ...}`.
- Dev-loop restart evidence: old daemon PID 30928/hash `cbf405a6...` stopped via control path with verified client handoff; watchdog PID 29684 started; final daemon PID 25528/hash `a86408899037f834a608bb9a0d325148412050193ba2ea35a189677e769698c8` matches disk; server PID 21104 and client PID 19072 preserved; events in `logs/2026-12-21/20261221_041708/dev-loop/events.jsonl`. Live `--request release-build` unknown request rejected by new daemon (`last_control.status=rejected`), confirming action wiring.
- Production rollout remains blocked: no production signing key, GitHub token/webhook/branch protection, relay/builder deployment, Discord webhook/role, production public key embedding, public `unstable` push/prerelease, or separate production client install proof has been performed. Exact minimal credentials/permissions are listed in `docs/operations/distribution/release-publishing.md` and requested on `issue-0bff776475f1`; issue stays open.
