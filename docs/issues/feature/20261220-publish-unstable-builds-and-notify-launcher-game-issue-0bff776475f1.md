# issue-0bff776475f1: Publish unstable builds and notify launcher, game and Discord

## Human report (verbatim, immutable)

> so the issue  like sub issue would be 
> 
> i can push things frmo my pc on to unstable branch on github, and if u have a launcher etc  todo figure out this then it auto gets that
> 
> how to do that?
> How to make it so mimta.exe is the updater it checks fo rudpates on startup or checks idk whenever 
> event based? not sure how to event based or if polling is that big a deal? like 1 per 60 sec check? or idk  id like to not do polling 
> 
> so i download one mimita.exe 
> this mimtia exe will auto check github for stable releasese like v2.0.8 and on or etc
> and also auto cehck unstable branch pushes like im pushing to unstable branch means  1. discord is auto updated and auto ping the role like new mimita update, and 2. if  u ahve mimita open right now then it will show a notifiaciton in the game like press J to get  K to ignore etc , and 3. if its not open then it will inform u on next startup,
> and then we do the version info thing in the main menu


## Task linked

### 2026-12-20T16:27:22.162Z — launcher-update-events

Task: launcher-publish-notify (step 1)

## Agent suggestion

### 2026-12-20T16:27:53.775Z — launcher-update-events

Proposed flow: GitHub Actions push on unstable builds via approved authority; publish verified manifest and artifact before emitting release-ready. Server relay deduplicates by channel and build ID, sends authorized Discord role ping, and broadcasts a small event to connected clients via SSE or WebSocket. Verify webhook signatures and keep secrets off clients. On startup and reconnect fetch current manifest; use optional jittered conditional checks as fallback, honoring rate limits and retry headers. A raw push can be announced separately as building. GitHub documents webhook preference and conditional GET: https://docs.github.com/en/rest/using-the-rest-api/best-practices-for-using-the-rest-api .

## User context

### 2026-12-20T17:01:29.517Z — launcher-update-assets

<!-- user-context:ctx-5ce0d324b5e3 -->
Context: `ctx-5ce0d324b5e3`
Source reference: `codex-launcher-assets-20261220-01`

> how do we implemetn that  does the issue have enouhg to implement and test it and stuff 
> 
> so then in the future i jsut push changes from this device to that unstable branch and then  ppl with the .exe can get the latest changes 
> 
> how does it work? how does it know what the changes even are? what abt like assets and mp3s and stuff 
> idk  confusing

## Agent suggestion

### 2026-12-20T17:01:30.701Z — launcher-update-assets

Observed 2026-12-20: devscripts/package-release.py runtime_files includes assets, config, shaders and Characters plus required runtime files, with explicit exclusions. Read-only inventory of this checkout using runtime_files (placeholder executable) found 2040 entries, 398935569 source bytes, 66 MP3s totaling 8130883 bytes. 141 entries are absent from HEAD, including 52 assets and 28 MP3s. This is a local inventory, not a published archive measurement. Examples assets/fister/sounds/crack.mp3 and glfw3.dll. A push cannot carry uncommitted or ignored files. Audit each missing file as tracked source, licensed external dependency or generated build output; do not blindly add secrets. The current packager rejects prerelease version metadata; launcher fetchReleaseInfo uses releases/latest and a fixed fallback ZIP name. Implement a shared signed manifest and channel-aware selection. Start with full ZIPs including shipped assets; hash the ZIP and per-file inventory, stage and verify before activation. Client compares build identity, not source diffs. Optional delta downloads can follow later. Test a changed and added MP3, removed asset, clean committed checkout, interrupted download, bad signature/hash, offline launch and rollback. Publish only from an approved pinned build through the root dev-loop. Never overwrite user projects or running game files.

## User context

### 2026-12-20T17:34:31.789Z — opencode

<!-- user-context:ctx-3e12dc680eae -->
Context: `ctx-3e12dc680eae`
Source reference: `ses_d6b7b0ab3ffeP2n6qodmfgvRpF:msg_29484f54a001S1p2KGzwZxYWdX`

> Implement MiMITA's complete Windows Stable/Unstable automatic updater.
> 
> Read AGENTS.md and docs/ROUTER.md first. Follow the root dev-loop build authority and agent coordination rules.
> 
> Primary issue:
> issue-0bff776475f1
> Parent:
> issue-693dc91ad59b
> 
> Specification:
> docs/specs/distribution/distribution.md
> 
> END GOAL
> Developer: Edit → commit → push to unstable.
> Player: Open → automatically get latest verified build → play.
> Already playing: J updates and restarts, K continues playing.
> 
> Implement these steps:
> 
> 1. Release packaging
> - Reuse devscripts/package-release.py.
> - Support unstable builds identified by commit SHA.
> - Include executable, required DLLs, assets, MP3s, textures, shaders and configs.
> - Exclude private credentials, user data and development-only files.
> - Detect missing assets and Git LFS pointer files.
> - Generate a manifest containing build ID, channel, UTC timestamp, commit, notes, archive size and SHA-256 hashes.
> - Verify publisher signatures before accepting updates.
> 
> 2. Automatic publishing
> - Trigger on authorized pushes to the unstable branch.
> - Build the exact pushed commit through the approved build authority.
> - Test and package the build.
> - Publish the verified artifact to GitHub Releases.
> - Advance the unstable release pointer only after success.
> - Failed builds must never become available to players.
> - Send one Discord update notification per published build.
> - Preserve independent stable releases such as v2.0.8.
> 
> 3. Launcher and game
> - Extend launcher/main.cpp rather than creating a second updater.
> - Add Stable and Unstable channel selection.
> - Check the selected channel at startup.
> - Support direct game launch through the same update logic.
> - Notify running games when a verified release is available.
> - Prefer server-side events with reconnect and low-frequency conditional checks as fallback.
> - J downloads, verifies, stages, safely restarts.
> - K dismisses this particular update.
> - Preserve unsaved work and multiplayer sessions.
> - Display installed build, channel, timestamp and release notes in the main menu.
> - Offline launch must work with the last installed version.
> 
> 4. Storage and rollback
> - Players never clone Git.
> - Use version folders under %LOCALAPPDATA%\MiMITA.
> - Keep current and previous working builds.
> - Activate only after verification.
> - Preserve user projects and settings.
> - Provide one-click rollback.
> - Start with complete archives. Changed-file downloads can follow later.
> 
> 5. Prove it
> - Use two pinned Windows builds.
> - Change an MP3, add a texture, remove an old asset.
> - Publish the second build through the unstable path.
> - Verify an old installation discovers and installs it.
> - Verify the actual updated assets load.
> - Test J, K, restart, offline startup and rollback.
> - Test invalid signatures, interrupted downloads, duplicate notifications and failed publication.
> - Record build IDs, hashes, runtime journals and results.
> 
> BUILD RULES
> - Use the existing root dev-loop and approved build requests.
> - Never invoke compilers or build.py directly.
> - Queue required build notes before compiler-input edits.
> - Preserve other agents' changes.
> - Do not claim runtime success from compilation alone.
> - Do not publish publicly or change production credentials without authorization.
> 
> Existing tracked tasks:
> launcher-release-inventory
> launcher-publish-unstable
> launcher-channel-client
> launcher-update-e2e
> 
> Update the issue with evidence and complete the tasks in dependency order.
> 
> Finish with exact proof of what works, what remains blocked,
> and the single command or action the developer uses to publish.

## Agent suggestion

### 2026-12-20T18:33:15.672Z — updater-stage1

Local Stage 1 release-pipeline slice implemented and tested (local mock only). Files: devscripts/release_manifest.py, devscripts/release_inventory.py, devscripts/release_publish.py, devscripts/package-release.py, devscripts/quality/test_release_pipeline.py. Spec: docs/specs/distribution/distribution.md Stage 1 contract; docs/operations/distribution/windows-code-signing.md. Proof: python -m unittest devscripts.quality.test_release_pipeline -v -> 22 tests passed; evidence docs/evidence/distribution/20261220-stage1-local-mock.json records local mock A/B build IDs, commits, archive/manifest SHA-256, sequence 1/2, changed MP3/added texture/removed asset, Discord retry/dedup, failure isolation and recovery. Not proven: real Windows dev-loop build, compiled launcher/game, installed update/rollback, runtime asset loading, main-menu UI, production publication. Next blockers: root dev-loop exact-commit release build and launcher build authority; then launcher/game Stage 1 implementation.

## User context

### 2026-12-20T19:21:24.535Z — opencode

<!-- user-context:ctx-381a09e33c2f -->
Context: `ctx-381a09e33c2f`
Source reference: `ses_d6b7b0ab3ffeP2n6qodmfgvRpF:msg_294e6cf3b0019yKvr8GoMn17Np`

> Continue implementing MiMITA Stage 1. Read AGENTS.md and the existing distribution spec, issue-0bff776475f1, and release pipeline changes first.
> 
> Priority order:
> 
> 1. Extend the authorized dev-loop build path for exact-commit release builds and launcher builds, following existing approval rules.
> 2. Implement Stable/Unstable selection in the existing launcher.
> 3. Verify signed manifests, stage updates, and activate verified builds.
> 4. Add game-to-launcher communication and the turquoise J/K prompt.
> 5. Make J download and safely restart. K dismisses that build.
> 6. Add installed-game direct launch handoff without affecting developer builds.
> 7. Add startup-success handshake, automatic rollback, quarantine, and bounded retries.
> 8. Preserve shared user data across versions.
> 9. Add the main-menu version display and reusable 60 Hz outline animation.
> 10. Prove everything with actual Windows builds A, B, and C.
> 
> Use local test keys and the existing publication mock where production credentials are unavailable.
> 
> Do not stop after unit tests. Request builds through the authorized dev-loop and test the installed launcher and running game.
> 
> Keep production publishing, Discord credentials, and signing secrets separate until authorized.
> 
> Update issue evidence with what actually passed. Leave unproven tasks open.

## Attempt

### 2026-12-20T19:25:30.606Z — updater-stage1-cont

Source: build (build-request-a0950889f2a1:requested)
Hypothesis: Build launcher through root dev-loop after adding launcher-build action
Result: unknown
Files: launcher/main.cpp, launcher/build.bat, devscripts/dev_loop/launcher_build.py
Build: build-request-a0950889f2a1 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-20T19:25:59.853Z — updater-stage1-cont

Stage 1 continuation progress: added root dev-loop launcher-build action (devscripts/dev_loop/launcher_build.py, CLI --request launcher-build, dev-loop.py handling) gated by an approved coordination build request and the daemon build-idle guard. No launcher build has run yet: request build-request-a0950889f2a1 is proposed waiting for active build build-request-2063b401d7da, and daemon restart to load the action is deferred to avoid disrupting that active build. Exact-commit release-build action, launcher Stable/Unstable implementation, signed-manifest client verification/staging, game IPC/J/K prompt, direct-launch handoff, startup handshake/rollback, shared user data, main-menu status/outline, and A/B/C Windows runtime proof remain unimplemented/unproven. Previous local release-pipeline mock tests (22) still pass.

## Agent suggestion

### 2026-12-20T19:40:31.103Z — updater-stage1-cont

Launcher build authority proof: build-request-a0950889f2a1 auto-approved (auto:peers_idle), dev-loop restarted to load launcher-build action, and --request launcher-build succeeded. Evidence .dev/launcher-builds/2026-12-20T19-39-36.961Z/result.json: return_code=0, duration 29.75s, artifact MimitaLauncher.exe size 1604608 bytes, sha256 a88093b47b08b757de7ed9497c68a2b64e91f52d4b3f19e60e9f589a7018d521. This proves the launcher build path only; launcher Stage 1 channel/signed-manifest/update behavior and game integration remain unproven.

## Attempt

### 2026-12-20T19:58:19.378Z — build-request-recovery

Source: build (build-request-a0950889f2a1:superseded)
Hypothesis: build build-request-a0950889f2a1 reached superseded
Result: blocked
Build: build-request-a0950889f2a1 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-20T21:06:34.247Z — updater-stage1-impl

Source: build (build-request-4d1043bedfd9:requested)
Hypothesis: Build launcher Stage 1 updater implementation through root dev-loop
Result: unknown
Files: launcher/main.cpp, launcher/updater_stage1.h
Build: build-request-4d1043bedfd9 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-20T21:09:52.213Z — updater-stage1-impl

Stage 1 implementation in progress: launcher/updater_stage1.h implements local feed resolution, canonical ECDSA P-256 manifest verification, archive/file staging, activation/rollback, startup handshake, file IPC and offline launch; launcher/main.cpp adds --test-root/--release-feed/--trusted-key/--channel/--play/--rollback and channel toggle; local mock proof scripts added. Launcher build request build-request-4d1043bedfd9 is waiting for the active game build. Game-side update client/UI subagent is implementing src/update and main-menu hooks in parallel.

## Attempt

### 2026-12-20T21:17:10.484Z — updater-stage1-impl

Source: build (build-request-44fea30ba597:requested)
Hypothesis: Build game-side Stage 1 updater hooks and existing pending game edits
Result: unknown
Files: src/update/update-client.cpp, src/update/update-client.h, src/gui/ui-animation.cpp, src/gui/ui-animation.h, src/engine/engine-tick.cpp, src/engine/engine-tick-ui-overlays.cpp, src/gui/gui-main.cpp, src/gui/menus/main-menu.cpp, src/input/input-commands.cpp, src/game/game-input-module.cpp, src/main.cpp
Build: build-request-44fea30ba597 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-20T21:17:20.948Z — updater-stage1-impl

Source: build (build-request-4d1043bedfd9:superseded)
Hypothesis: build build-request-4d1043bedfd9 reached superseded
Result: blocked
Build: build-request-4d1043bedfd9 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-20T21:23:52.060Z — updater-stage1-impl

Source: build (build-request-4d96d17566f5:requested)
Hypothesis: Rebuild launcher with managed exit close handling
Result: unknown
Files: launcher/main.cpp, launcher/updater_stage1.h
Build: build-request-4d96d17566f5 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-20T22:18:56.949Z — dev-loop-jobs

Source: build (build-request-4d96d17566f5:superseded)
Hypothesis: build build-request-4d96d17566f5 reached superseded
Result: blocked
Build: build-request-4d96d17566f5 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-20T23:16:18.345Z — updater-stage1-impl

Source: build (build-request-37f790a538c4:requested)
Hypothesis: Rebuild launcher with config-preserving user-data merge
Result: unknown
Files: launcher/main.cpp, launcher/updater_stage1.h
Build: build-request-37f790a538c4 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-20T23:21:49.464Z — updater-stage1-impl

Source: build (build-request-66e5d259f189:requested)
Hypothesis: Build resident EXE with installed direct-launch handoff
Result: unknown
Files: src/main.cpp
Build: build-request-66e5d259f189 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-20T23:21:54.518Z — updater-stage1-impl

Source: build (build-request-37f790a538c4:superseded)
Hypothesis: build build-request-37f790a538c4 reached superseded
Result: blocked
Build: build-request-37f790a538c4 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Agent suggestion

### 2026-12-20T23:22:15.286Z — updater-stage1-impl

REAL installed Windows proof PASSED (local feed + test signing key; not production publishing). Build gen 1437 game DLL fb851d8b... plus exe 8a029361...; launcher artifact 2026-12-20T23-16-24.871Z sha256 d02ec197... Proof .dev/updater-real-proof/proof.json copied to docs/evidence/distribution/20261221-real-installed-proof.json; screenshot docs/evidence/distribution/20261221-real-installed-main-menu-B.png; events docs/evidence/distribution/20261221-real-installed-events.jsonl. Steps: install A real game ready/handshake; J prompt -> staged B -> game exit -> active B -> main-menu B ready; changed menu MP3 hash/bytes verified and music.track.started logged; added proof texture rendered in screenshot (magenta/cyan pattern detected); user profiles/save preserved; failed C (invalid game.dll) auto-rollback to B with quarantine C and user save preserved; offline startup B. All steps pass. Also 25 local pipeline/publisher tests pass, including local exact-commit push extraction/signing/publication/dedup. Remaining: build resident EXE with direct-launch handoff (build gen 6 in progress), real K/dismiss and newer prompt, production GitHub push/webhook/build/publication, production credentials.

## Agent suggestion

### 2026-12-20T23:46:51.352Z — updater-stage1-impl

Additional real runtime proof: (1) resident EXE build gen 6 artifact 2026-12-20T23:22:33.198663Z sha256 375cfa21... includes direct-launch handoff; installed mimita.exe direct launch printed installed handoff, returned 0, spawned root launcher --play, real game wrote startup.ready B, window observed and closed: docs/evidence/distribution/20261221-real-direct-launch-proof.json. (2) Real installed game K dismiss: newer build state offered, real game consumed K, dismissed.json build_id dddd..., update-state idle 'Update dismissed for this build', launcher rc 0: docs/evidence/distribution/20261221-real-k-dismiss-proof.json. (3) Real installed A->B J update/restart, failed C rollback, offline B, music.track.started, screenshot texture, user data: docs/evidence/distribution/20261221-real-installed-proof.json and 20261221-real-installed-main-menu-B.png; events 20261221-real-installed-events.jsonl. Local exact-commit publisher tests pass (3) incl git archive exact commit, required build identity, authorized push validation, signed publish, dedup. Actual GitHub push/unstable branch publication still requires authorization/remote branch and production credentials; local mock is labeled.

## Attempt

### 2026-12-20T23:47:12.772Z — updater-stage1-impl

Source: build (build-request-66e5d259f189:superseded)
Hypothesis: build build-request-66e5d259f189 reached superseded
Result: blocked
Build: build-request-66e5d259f189 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## User context

### 2026-12-21T00:01:26.602Z — opencode

<!-- user-context:ctx-30077148a0b2 -->
Context: `ctx-30077148a0b2`
Source reference: `ses_d6b7b0ab3ffeP2n6qodmfgvRpF:msg_295e73088001iDuziikg2SrJki`

> Finish the remaining MiMITA Stage 1 work.
> 
> The real Windows local updater proof passed. Focus on the remaining
> end-to-end publishing path.
> 
> 1. Prove live multiplayer and unsaved-editor restart deferral.
> 2. Finish the authorized exact-commit release build integration.
> 3. Connect GitHub unstable pushes to the release pipeline.
> 4. Configure the production signing trust model and server-side secrets.
> 5. Connect successful publication to the Discord release notification.
> 6. Ensure failed builds never replace the last working release.
> 7. Verify the published release can be discovered and installed by a
>    real Windows launcher using the production feed.
> 8. Verify a player on the previous build gets J/K and can update.
> 9. Confirm a real source-code change, asset change, and commit identity
>    match the published build.
> 10. Update issue-0bff776475f1 with evidence and close only proven tasks.
> 
> Continue all local work that needs no production authorization.
> 
> For public publishing and production credentials, identify the exact
> actions needing authorization and provide the setup requirements.
> Keep secrets out of source control and logs.
> 
> Use the authorized root dev-loop. Do not bypass build authority.
> 
> Final proof must be one actual GitHub push to unstable followed by
> automatic publication and a successful player update.

## Agent suggestion

### 2026-12-21T00:05:07.461Z — updater-stage1-impl

Stage 1 final status after real proof: REAL installed game A->B J/restart, failed C auto-rollback B, offline B, direct-launch handoff, K dismiss, MP3 music.track.started and added texture screenshot all PASSED with local feed/test key (evidence docs/evidence/distribution/20261221-real-installed-proof.json, -main-menu-B.png, -events.jsonl, -direct-launch-proof.json, -k-dismiss-proof.json). Local webhook HMAC/actor/dedup job queue + Discord HTTP transport tests PASSED (27 Python tests total). Remaining and requiring authorization/public rollout: production GitHub Releases publisher + relay deployment + exact-commit dev-loop release-build action + production trusted key embedding/GitHub feed resolver in normal launcher + production secrets/webhook/Discord/public prerelease. Also live multiplayer-session and unsaved-editor restart deferral is not yet proven in a real session. Setup requirements in docs/operations/distribution/release-publishing.md. Issue stays open; tasks not closed.

## User context

### 2026-12-21T04:32:54.512Z — opencode

<!-- user-context:ctx-651ac5cb4b81 -->
Context: `ctx-651ac5cb4b81`
Source reference: `ses_d6b47a23affefu24DOe4H8Zx8r:msg_296dfb853001f9UULfMj1Gy5eT`

> Finish MiMITA production updater integration.
> 
> 1. Wire exact-commit builds into the authorized root dev-loop.
> 2. Implement real GitHub Releases upload and publication.
> 3. Connect the GitHub webhook receiver to the release builder.
> 4. Wire the production feed resolver into the player launcher.
> 5. Prepare production signing key provisioning and public-key embedding.
> 6. Connect Discord announcements after successful publication.
> 7. Prove restart deferral in a live multiplayer session and unsaved editor session.
> 8. Test failure recovery and duplicate webhook delivery.
> 9. Prepare deployment configuration and a short setup guide.
> 10. Request only the specific production credentials and permissions needed.
> 11. Once authorized, prove a real unstable push produces an installable release.
> 12. Verify a separate Windows client receives and installs that release.
> 
> Keep secrets out of Git and logs.
> Continue all independent work while production configuration is pending.
> Keep issue-0bff776475f1 open until production proof passes.

## User context

### 2026-12-21T04:33:07.604Z — opencode

<!-- user-context:ctx-6f25b3b053cb -->
Context: `ctx-6f25b3b053cb`
Source reference: `ses_d6b7b0ab3ffeP2n6qodmfgvRpF:msg_296dfec850014fDxAFK6W3ogbe`

> Finish MiMITA production updater integration.
> 
> 1. Wire exact-commit builds into the authorized root dev-loop.
> 2. Implement real GitHub Releases upload and publication.
> 3. Connect the GitHub webhook receiver to the release builder.
> 4. Wire the production feed resolver into the player launcher.
> 5. Prepare production signing key provisioning and public-key embedding.
> 6. Connect Discord announcements after successful publication.
> 7. Prove restart deferral in a live multiplayer session and unsaved editor session.
> 8. Test failure recovery and duplicate webhook delivery.
> 9. Prepare deployment configuration and a short setup guide.
> 10. Request only the specific production credentials and permissions needed.
> 11. Once authorized, prove a real unstable push produces an installable release.
> 12. Verify a separate Windows client receives and installs that release.
> 
> Keep secrets out of Git and logs.
> Continue all independent work while production configuration is pending.
> Keep issue-0bff776475f1 open until production proof passes.

## Attempt

### 2026-12-21T04:36:26.251Z — updater-prod

Source: build (build-request-37b2c71546a1:requested)
Hypothesis: Wire production GitHub feed resolver and trusted-key path into launcher
Result: unknown
Files: launcher/main.cpp, launcher/updater_stage1.h
Build: build-request-37b2c71546a1 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-21T04:38:19.056Z — updater-prod

Source: build (build-request-37b2c71546a1:superseded)
Hypothesis: build build-request-37b2c71546a1 reached superseded
Result: blocked
Build: build-request-37b2c71546a1 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-21T04:38:19.460Z — updater-prod

Source: build (build-request-e612538a474c:requested)
Hypothesis: Embed trusted public key header support in launcher
Result: unknown
Files: launcher/main.cpp, launcher/updater_stage1.h, launcher/trusted_keys.generated.h, devscripts/embed-trusted-key.py
Build: build-request-e612538a474c generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-21T04:40:04.542Z — updater-prod

Production integration local work: added GitHub Releases REST client (draft/upload/verify/publish/delete), release_builder pipeline connecting webhook jobs to exact commit tree + package/sign + GitHub publication + Discord outbox with draft cleanup on failure, production GitHub Releases feed resolver in launcher (Stable/Unstable signed manifest filtering), production launch wiring when trusted key embedded/file present, and embed-trusted-key.py + placeholder header. Launcher rebuilt via dev-loop request build-request-e612538a474c sha256 891901ba...; local launcher proof all 8 steps re-passed; 7 publisher/webhook/Discord tests pass. Still blocked/not implemented: dev-loop exact-commit release-build action, relay/builder deployment, production signing key/public-key embed, GitHub/Discord secrets, public unstable prerelease authorization, live multiplayer/editor deferral proof. No production push/publish proof yet; issue remains open.

## Attempt

### 2026-12-21T04:40:04.872Z — updater-prod

Source: build (build-request-e612538a474c:superseded)
Hypothesis: build build-request-e612538a474c reached superseded
Result: blocked
Build: build-request-e612538a474c generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-21T04:49:17.497Z — updater-prod

Source: build (build-request-38bb1102dfb5:requested)
Hypothesis: Defer staged restart while multiplayer or unsaved editor work exists
Result: unknown
Files: src/engine/engine-tick.cpp
Build: build-request-38bb1102dfb5 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-21T04:51:34.571Z — updater-prod

Source: build (build-request-2309a1214fee:requested)
Hypothesis: Build launcher with keyed public-key embedding and GitHub feed resolver test override
Result: unknown
Files: launcher/main.cpp, launcher/updater_stage1.h, launcher/trusted_keys.generated.h, devscripts/embed-trusted-key.py
Build: build-request-2309a1214fee generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-21T05:07:24.788Z — updater-prod

Production updater integration local work complete (2026-12-21T05:15Z). Implemented: root dev-loop release-build action + dev_loop/release_build.py exact-commit validation/queue/publication/failure evidence; release_service.py webhook queue consumer with auto-approved build request and clean exact checkout or --sync-checkout; GitHubReleasesClient draft/upload/verify/publish/delete/asset download; release_builder package/sign/publish/recovery/Discord role-ping outbox; launcher keyed embedded public-key trust (config/distribution/trusted-keys.json + provision-release-key.py + embed-trusted-key.py, placeholder empty pending authorization), GitHub Releases Stable/Unstable feed resolver, --github-api-base test-only override; restart deferral checks added in engine-tick.cpp for multiplayer + map/GUI/Luau unsaved editor work. Real proofs: 41 focused release tests pass (test_release_pipeline 22, test_unstable_publish_local 7, test_release_production_integration 8, test_release_provisioning 4); game DLL generation 1442 via request build-request-38bb1102dfb5 (attempt game-dll-20261221T044949026199Z-5b908e, 75.8s); launcher artifact 2026-12-21T04-51-41.564Z sha256 99558d05f828ee710c8725fb9464d5e60363035d9d54fd73aa9a508081a375f6; real installed launcher/game production-feed-resolver proof against local mock GitHub API PASS docs/evidence/distribution/20261221-production-feed-resolver-proof.json (A->B J/restart, seq 2, commit/asset/user-data verified, draft/stable decoys ignored); real isolated game deferral proof PASS docs/evidence/distribution/20261221-restart-deferral-proof.json (multiplayer run 20261221_050241 deferred no exit; unsaved map editor run 20261221_050306 deferred no exit; safe-transition run 20261221_050329 deferred then restart_requested + exit command after mainmenu); daemon restarted preserving game pair (old 30928 cbf405a6..., final 25528 hash a86408899037f834a608bb9a0d325148412050193ba2ea35a189677e769698c8, watcher 29684, server 21104/client 19072 preserved); live release-build action rejects unknown request. Remaining blocked on explicit production authorization/credentials: production P-256 signing key + reviewed public key embed/launcher deploy; fine-grained GitHub token (Contents+Releases RW on jorj1357/mimita-public); GitHub webhook secret + protected unstable branch + actor allowlist + relay host; Discord webhook URL + role ID; builder/relay host access; first public unstable push/prerelease and separate production Windows client install proof. Setup guide: docs/operations/distribution/release-publishing.md and release-deployment.env.example. Issue stays open; no production push/publication or secrets created.

## User context

### 2026-12-21T05:17:01.231Z — opencode

<!-- user-context:ctx-44f926957ed3 -->
Context: `ctx-44f926957ed3`
Source reference: `ses_d6b7b0ab3ffeP2n6qodmfgvRpF:msg_2970817ea001RWU0SzZGyvEJUw`

> Finish the remaining production integration for issue-0bff776475f1.
> 
> 1. Wire exact-commit release builds through the root dev-loop.
> 2. Finish deployment configuration for the webhook relay and builder.
> 3. Prepare secure production signing-key generation and public-key embedding.
> 4. Complete the normal launcher production feed configuration.
> 5. Verify live multiplayer and unsaved-editor restart deferral.
> 6. Identify precisely which credentials and permissions I must provide.
> 7. Continue all local work that does not require those credentials.
> 8. Once production is authorized, prove a real unstable push automatically:
>    - builds the exact commit
>    - tests and packages the game
>    - signs and publishes the GitHub prerelease
>    - announces it once on Discord
>    - updates a separate Windows player's installation
> 9. Record evidence and close only proven tasks.
> 
> Do not expose secrets in Git or logs.
> Do not bypass root dev-loop build authority.

## Agent suggestion

### 2026-12-21T05:27:50.784Z — updater-prod

Production integration local work complete pending credentials: restored devscripts/dev_loop/release_build.py full API after concurrent edit collision; 41 tests pass (test_release_pipeline 22, test_unstable_publish_local 7, test_release_production_integration 8, test_release_provisioning 4). Local evidence now includes production feed resolver proof docs/evidence/distribution/20261221-production-feed-resolver-proof.json and live multiplayer/unsaved-editor restart deferral proof docs/evidence/distribution/20261221-restart-deferral-proof.json (runs 20261221_050241/050306/050329, gen 1442). Exact-commit release-build action and builder service implemented; deployment guide docs/operations/distribution/release-publishing.md and env example present. Remaining only production authorization: production signing key/public key embed, GitHub token/webhook/branch protection, relay/builder host deployment, Discord webhook/role, public push/prerelease and separate-client production proof. Issue stays open; tasks not closed.

## Attempt

### 2026-12-21T05:32:19.322Z — payload-luau-full

Source: build (build-request-2309a1214fee:superseded)
Hypothesis: build build-request-2309a1214fee reached superseded
Result: blocked
Build: build-request-2309a1214fee generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-24T17:35:13.659Z — codex-update-social

Source: build (build-request-8ae0ba26814a:requested)
Hypothesis: Compile and validate automatic verified launcher staging
Result: unknown
Files: launcher/main.cpp, launcher/updater_stage1.h
Build: build-request-8ae0ba26814a generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T17:38:25.548Z — codex-update-social

Context ctx-fb98e9902e37 requests automatic verified staging with visible status and safe restart. Local source now stages asynchronously and throttles checks to 15 minutes plus jitter. Publisher includes a verified launcher asset in signed manifests. Production trust is empty; dev-loop control is unreachable, so new launcher build and Windows proof remain pending. Existing production rollout remains unauthorized.

## Attempt

### 2026-12-24T18:34:38.407Z — authored-actor-model

Source: build (build-request-8ae0ba26814a:superseded)
Hypothesis: build build-request-8ae0ba26814a reached superseded
Result: blocked
Build: build-request-8ae0ba26814a generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-24T19:42:07.351Z — dev-loop-connectivity

Source: build (build-request-7e13b03fc4d9:requested)
Hypothesis: Build separate launcher artifact; existing game snapshot publication does not include launcher and prior approval was superseded
Result: unknown
Files: launcher/main.cpp, launcher/updater_stage1.h
Build: build-request-7e13b03fc4d9 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T19:47:55.462Z — dev-loop-connectivity

Launcher build-request-7e13b03fc4d9 succeeded, but build_requests still reports approved after completion. The launcher-build branch checks approval without updating lifecycle. Suggest using the existing _coord_build_update around the launcher action to record building and terminal status with evidence, and reject replay of completed requests. Artifact: .dev/launcher-builds/2026-12-24T19-44-37.146Z/result.json.

## Attempt

### 2026-12-24T19:48:04.842Z — dev-loop-connectivity

Source: build (build-request-7e13b03fc4d9:superseded)
Hypothesis: build build-request-7e13b03fc4d9 reached superseded
Result: blocked
Build: build-request-7e13b03fc4d9 generation=0
Run: 
Next: read the build postmortem and fix the first cause
