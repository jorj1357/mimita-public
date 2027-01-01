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

## User context

### 2026-12-27T16:04:06.320Z — social-issue-handoff

<!-- user-context:ctx-ba49b22ccd7f -->
Context: `ctx-ba49b22ccd7f`
Source reference: `codex-play-update-01a2b827-user-3`

```text
play together = make this a issue for another agent to look at and total get good, research for the issue to ma ke it so connection and plauing togetehr is simple ez for end user
and use K bc we have that as it already

2 = also make this a initial issue so another agetn can plan arn research best metho dto do this and alll the events that prove that it works thru events.jsonl  so we focus on getting end user experience proven thru events that fire when things that we awnt to have happen are happening and mutation testing etc

what to do for update auto updating things? i ened to do the signing code tihngs?
```

## Agent suggestion

### 2026-12-27T16:04:07.049Z — social-issue-handoff

Research handoff for ctx-ba49b22ccd7f. Reuse this existing updater issue and docs/specs/distribution/distribution.md R-UPDATE-AUTO-01 / R-UPDATE-DEFER-01. User wants minimal clicks, selected Stable/Unstable, optional auto-download, visible status and Luau-authored GUI. No production signing keys should be generated, exposed or deployed without the appropriate rollout authorization.

Observed source: launcher/updater_stage1.h resolveSelectedFeed and runManagedGameFlow check published signed releases and stage automatically; checks recur at roughly 15 minutes. launcher/main.cpp production managed path requires trust. config/distribution/trusted-keys.json and launcher/trusted_keys.generated.h currently contain zero trusted keys. src/update/update-client.cpp evaluateStagedRestart defers during play/editor and requests exit at a safe main menu; renderPrompt is native C++. No persisted auto-download toggle was found. Local mock GitHub feed and restart deferral proof exist in docs/evidence/distribution/20261221-production-feed-resolver-proof.json and 20261221-restart-deferral-proof.json. These do not prove production signing, publication, or an actual user update.

Research next: trace publisher -> signed manifest and archive -> GitHub Release -> launcher trust -> stage -> game state -> safe activation -> startup handshake/rollback. Decide explicit opt-in/default for auto-download and restart policy. Use Luau for UI composition and settings via narrow native capabilities, retaining launcher ownership of signature verification, extraction and activation. A branch push needs a successful authorized publish of an unstable-<sha> prerelease. Stable uses versioned releases. No private signing key in repo or client. Plan production key generation/storage, reviewed public key embedding, key rotation, CI/builder secrets and rollback. Verify actual rollout separately.

Proposed events: reuse distribution.channel.resolved, distribution.install.verified/activated/rolled_back and distribution.update.restart_deferred/restart_requested. Inspect existing distribution events before adding any. Require channel, installed and offered build IDs, verification result, setting, safe state, reason and run identity. Add bounded events only where missing for check, download progress/completion, disabled auto-download and rejected manifests. Bad outcomes include wrong channel, invalid signature/hash accepted, unsafe restart, repeat downloads after dismissal and offline launch failure.

Prove with two signed builds and local mock feed, both channels, auto-download on/off persisted across restart, live play/editor deferral, menu activation, bad signature/hash, interrupted download, disk-full and offline rollback. Mutation checks deliberately bypass signature validation, channel filtering, auto-download preference or safe-restart guard in isolated tests and require the corresponding assertions to fail. Never ship mutants or use production secrets. Record build identity, run IDs, events.jsonl and first failure. Verify actual Windows release separately after authorization.

## Research finding (current_code)

### 2026-12-27T16:05:32.988Z — social-issue-handoff

Finding: `finding-d3c825270e84` (observed)

Launcher manages verified staging and game handles safe restart.

Data: {
  "call_chain": "resolveSelectedFeed -> stageVerifiedBuild -> activateStagedBuild",
  "collected_utc": "2026-12-27T16:05:32.793Z",
  "commit": "4f04f81a4bf5f797a9b998c0992c434fdf8ae728",
  "dirty": false,
  "file_sha256": "e2526450ccacae53a19f8299a123179a040da329a431ce0b03d4266ed2c6d58f",
  "function": "runManagedGameFlow",
  "line": 749,
  "line_sha256": "d37bee7374be987ebfd1bb289062a0ab0137e2b08679477a28707670f9ba487f",
  "line_text": "if (channel.empty()) channel = \"stable\";",
  "path": "launcher/updater_stage1.h"
}

## Research finding (event)

### 2026-12-27T16:05:33.834Z — social-issue-handoff

Finding: `finding-1bce1ca2664f` (hypothesized)

Verify selected channel, auto-download preference, signature rejection and safe restart.

Data: {
  "bad": [
    "wrong channel activated",
    "invalid signature accepted",
    "restart during play",
    "download while disabled"
  ],
  "collected_utc": "2026-12-27T16:05:33.684Z",
  "commit": "4f04f81a4bf5f797a9b998c0992c434fdf8ae728",
  "dirty": false,
  "existing": [
    "distribution.update.restart_deferred",
    "distribution.update.restart_requested"
  ],
  "file_sha256": "336ecd71b2802a7d684250bc733b4571965b36e6425ae51324fc83d404884768",
  "function": "evaluateStagedRestart",
  "line": 306,
  "line_sha256": "da2ea479c80ff7d72e4e0273d60dc6bbfc848b1b7ab9920115110bd7d826c42b",
  "line_text": "void evaluateStagedRestart()",
  "path": "src/update/update-client.cpp",
  "proposed": [
    "check result and preference",
    "verified staging and activation"
  ]
}

## Research finding (test)

### 2026-12-27T16:05:34.499Z — social-issue-handoff

Finding: `finding-306b9914ccdb` (hypothesized)

Use local signed test builds and fault injection before production rollout.

Data: {
  "collected_utc": "2026-12-27T16:05:34.390Z",
  "commit": "4f04f81a4bf5f797a9b998c0992c434fdf8ae728",
  "dirty": false,
  "file_sha256": "4afd7139aa34d706c4f61bc15a9d4cd78f3b7a2869d1f17b5753044fb16bed62",
  "limitation": "Mock GitHub and test signing key only",
  "line": 1,
  "line_sha256": "021fb596db81e6d02bf3d2586ee3981fe519f275c0ac9ca76bbcf2ebb4097d96",
  "line_text": "{",
  "mutations": [
    "bypass signature validation",
    "select wrong channel",
    "ignore auto-download setting",
    "bypass safe restart guard"
  ],
  "path": "docs/evidence/distribution/20261221-production-feed-resolver-proof.json"
}

## User context

### 2026-12-27T16:19:10.446Z — opencode

<!-- user-context:ctx-695dda500e98 -->
Context: `ctx-695dda500e98`
Source reference: `ses_d47b3863bffed24sapEHA3esKz:msg_2b84c79c200170BadaR0BhGIHD`

```text
Research and expand issue-0bff776475f1 until another agent can implement and verify the complete automatic update experience without guessing.

END GOAL

MiMITA closed, no launcher running
- Nothing checks for updates.
- No background service or polling process is needed.

MiMITA starting
- Automatically check the selected Stable or Unstable release channel.
- Show the installed version and whether a newer version exists.
- If auto-download is enabled, download and verify automatically.
- Get the player into the game with as few buttons as possible.
- If offline, launch the last working installed version.

MiMITA actively playing
- Detect a newly published release with a lightweight check.
- Show "New Unstable version available" or the equivalent Stable message.
- If auto-download is enabled, download and verify in the background.
- Keep the current game running.
- Investigate whether safe live activation is genuinely supported.
- If a restart is needed, defer until a safe point and offer a simple restart.
- Never interrupt multiplayer or unsaved editing.
- If auto-download is disabled, offer a manual update action.
- Show clear progress, ready, failed and deferred states.

Read AGENTS.md, docs/ROUTER.md and the distribution, hot-reload and relevant Luau GUI specs.

YOUR TASK
Research and expand the issue. Do not implement or publish a production release yet.

1. Trace the existing publisher, GitHub release feed, launcher, signature verification, download, staging, game state, restart handshake and rollback.
2. Identify what already works and what remains missing.
3. Distinguish a GitHub branch push from a fully published signed release.
4. Research the simplest reliable update detection method, including startup checks and low-frequency conditional checks while running.
5. Evaluate live updates versus restart for EXEs, native DLLs, assets and Luau scripts. Explain which changes can safely apply live.
6. Plan persistent settings for channel, auto-download and restart behavior.
7. Prefer Luau-authored GUI and settings presentation with narrow native APIs. Keep signing, verification and installation under the trusted launcher owner.
8. Audit existing signing code and production trust configuration. Explain exactly what I must do for production key generation, secure storage, public key embedding, publisher configuration and release authorization.
9. Never store private signing keys in GitHub or distribute them to players.

EVENT PROOF
Map every user-visible step to existing or proposed events.jsonl events with exact fields and ownership.

Prove:
- Startup check happened.
- Selected channel was respected.
- Newer published build was found.
- Auto-download preference was respected.
- Download and verification succeeded.
- Update was staged.
- Restart was deferred during play or unsaved editing.
- Safe activation selected the correct build.
- New build started successfully.
- Failure preserved the previous working installation.
- No MiMITA process means no update checks.

Include bounded progress and clear error reasons. Correlate launcher and game events with build IDs and timestamps.

TEST PLAN
Use local signed test releases and mock GitHub feeds first. Cover Stable/Unstable, startup, active play, auto-download on/off, offline launch, interrupted downloads, disk full, invalid signatures, corrupt archives, wrong channels and failed startup rollback.

Include mutation testing that bypasses signature verification, ignores the selected channel, ignores auto-download settings or restarts during gameplay. Each mutation must fail the appropriate proof.

Separate local proof from production Windows release proof.

Deliver a complete cold-agent issue with ordered tasks, exact owners, alternatives, recommended flow, event contracts, measurable acceptance criteria, test commands, security risks, signing setup and remaining decisions.

Preserve existing issue history. Do not mark the issue complete from source inspection or build success alone.
```

## Agent suggestion

### 2026-12-27T16:27:43.875Z — updater-plan-audit

UPDATE UX EXPANSION 1/4 — TRACE, WORKING PARTS, GAPS

Scope: read-only research at commit 4f04f81a4bf5f797a9b998c0992c434fdf8ae728 (2026-12-27). No implementation or production release was performed.

PUBLISHER → RELEASE FEED → CLIENT (observed)
1. devscripts/package-release.py builds a complete inventory and calls devscripts/release_manifest.py to sign canonical UTF-8 JSON with ECDSA P-256/SHA-256. Only signing.signature is excluded; algorithm and key_id are signed.
2. devscripts/release_publish.py owns per-channel channel_sequence leases, draft upload/verification, publish, recovery and durable Discord outbox. devscripts/github_release_client.py uploads assets and verifies size/SHA-256 before publication. Stable releases are non-prerelease v<major>.<minor>.<patch>; Unstable releases are prereleases tagged unstable-<full-commit-sha>.
3. devscripts/release_webhook.py verifies HMAC and actor/branch/repository; release_service.py queues a root dev-loop release-build; release_builder.py builds the game DLL and launcher in the root authority, packages/signs, uploads/verifies, publishes and sends one Discord message. These are locally tested and documented in docs/operations/distribution/release-publishing.md, but production relay, credentials, signing key, public key embedding and publication are NOT deployed/authorized.
4. launcher/updater_stage1.h resolveSelectedFeed → resolveLocalFeed or resolveGitHubFeed → verifyManifestWithTrust → stageVerifiedBuild → activateStagedBuild; rollbackToPrevious; runManagedGameFlow. launcher/main.cpp launcherTrust() loads trusted-key.pem beside the exe, else embedded updater_trust::kTrustedKeys. Production managed flow only runs when trust exists and not tray mode; otherwise the legacy fetchReleaseInfo/performSelfUpdate path is still present.
5. src/update/update-client.cpp reads launcher-owned build-info.json/update-state.json, writes command JSON, renders a native C++ prompt, handles J/K, writes startup-ready, and logs distribution.* events. src/engine/engine-tick.cpp computes safe restart: main menu + not MP_CONTEXT.active + no map/GUI/Luau editor unsaved work.

BRANCH PUSH ≠ RELEASE
A push to unstable is only source intent / a webhook job trigger. It becomes installable only after the authorized builder succeeds, packages and signs the exact commit, uploads and verifies archive + release-manifest.json, and publishes GitHub prerelease unstable-<full-sha> with a newer channel_sequence. Failed build/upload/verification never advances the channel and must never be offered. Stable is a published non-prerelease versioned release. A branch revert is a NEW commit/release with a new sequence; an old release cannot become newer by being re-tagged.

WHAT ALREADY WORKS (local/mock evidence only)
Signed manifest canonicalization/verifier, complete archive inventory and per-file hashes, channel filtering, mock GitHub feed resolution in the real launcher, staging without replacing a running game, offline launch of active version, startup-ready handshake, one automatic rollback attempt, J/K prompt, multiplayer/editor deferral proof, and lazy 15-minute check while the game is running. docs/evidence/distribution/* and devscripts/quality/test_release_* cover parts of this. None proves production trust, production publication, or a real player update.

MISSING / DEFECTIVE FOR THE REQUESTED EXPERIENCE
G1 Trust not active and unsafe fallbacks exist. config/distribution/trusted-keys.json and launcher/trusted_keys.generated.h contain zero keys, so productionManaged is false and the legacy updater path handles real installs. Expressing trust via a writable install-dir trusted-key.pem, and accepting --no-verify outside a strictly test-rooted build, must not remain in production.
G2 Two update owners. Legacy fetchReleaseInfo/performSelfUpdate and tray mode bypass the signed release flow. One release/update owner is required; tray/start-menu launch must enter the same flow.
G3 No startup check. For an installed active build the first check runs only after startup.ready (nextCheck=0 in runManagedGameFlow), not while MiMITA starts; a quick exit may never check. No installed-version/newer-version presentation exists before launch.
G4 No persisted auto-download or restart preference. A newer build always calls beginStage(); there is no disabled path, manual update offer, or restart policy. channel.txt is the only updater setting.
G5 Channel switching is wrong across channels. newer = latestSeq > installedSeq assumes the installed build belongs to the selected channel. Switching Stable↔Unstable compares unrelated channel sequences and can suppress or wrongly trigger an update. There is no explicit channel-switch action or visible selector.
G6 Feed checks are expensive and not resilient. resolveGitHubFeed fetches up to five release pages and every candidate manifest on every check; no ETag/If-None-Match cache, timeout budget, Retry-After, backoff, or single-flight protection. An invalid/untrusted newest manifest can be skipped in favor of an older signed release instead of failing closed for that published sequence.
G7 Verification/install robustness incomplete. No free-space preflight, decompression size budget, bounded/partial download cleanup, corrupt-archive distinction, or durable staging metadata across launcher exit. rollback uses previous-version.txt rather than last-good-version.txt; startup attempts/timeout are minimal and pending-start has no attempt count.
G8 UI/events are not suitable for proof. Prompt/settings are native C++ only; no Luau capability surface. Launcher appendEvent writes a separate logs/distribution-events.jsonl with "utc" = GetTickCount64() (not UTC), no session/check/transfer/launch correlation, and many spec events are never emitted. Game prompt is ASCII-sanitized fixed text with no progress/bytes/reason code/simple restart button.
G9 No safe immutable release activation while a build is running, and no proof for interrupted downloads, disk full, bad hashes/signatures, corrupt ZIP, wrong channel, channel switch, failed startup rollback, auto-off, offline or no-process periods.

LIVE UPDATE ASSESSMENT (recommend restart-only for whole-release updates)
- Launcher EXE and mimita.exe resident host: Windows locks the running image; replacing them live is unsafe and unsupported. Restart or apply while the launcher/game is closed.
- Native game DLL: the dev loop has a special same-PID generation swap for developer builds. It is not a player release mechanism and is not safe for arbitrary release DLLs during multiplayer; peers would diverge. Do not reuse dev hot reload for release updates.
- Assets/config/shaders: some subsystems hot-reload, but mutating files in an active version violates immutable version folders and can make clients in one multiplayer world disagree. Mount nothing into the active install.
- Luau scripts/UI: project scripts use the separate live-edit contract, which requires server-authoritative revision agreement and saved-state compatibility. A whole release archive is not an authorized live project revision. A future content-only live channel needs its own spec and multiplayer negotiation.
Therefore live work in this feature is limited to status/UI updates and verified staging in the background. Gameplay code/content changes take effect only on a safe restart or next launch.

## Agent suggestion

### 2026-12-27T16:28:24.589Z — updater-plan-audit

UPDATE UX EXPANSION 2/4 — RECOMMENDED FLOW, SETTINGS, OWNERSHIP

DETECTION (simplest reliable design; no server/daemon required)
- No MiMITA or launcher process => no updater code runs. Do not register a service, scheduled task, tray autostart updater, or network check in the game. Only the launcher process checks, and it exits with the game/session.
- Startup: read settings and active/last-good state first; show installed channel/version immediately. Start one bounded feed check concurrently (connect+read timeout 3 s; configurable for tests, not user setting). If a verified installed build exists, launch it without waiting for the network; the check continues in the launcher parent and updates UI/state. First install (no runnable build) must wait for download/verify, showing progress.
- Feed protocol: conditional GET on /repos/jorj1357/mimita-public/releases?per_page=100 with ETag/If-None-Match; persist ETag + release id/tag/manifest asset metadata per repository. 304 => completed/not_modified, no manifest downloads. On changed list, skip drafts and unrelated tags; fetch release-manifest.json only for new/changed eligible release assets, cache verified manifest metadata by release/tag/asset identity. Verify signature before hashes/URLs/notes. If the newest published eligible channel_sequence has an invalid/untrusted/tampered manifest, fail closed with a clear error; do not silently choose an older signed release. Verify tag/build_id/channel match. No client GitHub token.
- While playing: one single-flight timer in the launcher, default 30 min with per-install jitter (+/-10%), exponential backoff after network/rate-limit errors (e.g. 30m -> 1h -> 2h -> 6h cap), honor Retry-After, coalesce manual checks. Conditional 304s avoid manifest traffic. Keep CPU/socket work off the game tick; launcher already owns the child process. Server-sent events/relay push is a later optimization only if measured latency requires it; it cannot replace startup/offline correctness.
- Rate-limit/binary reality: GitHub unauthenticated API is low-rate; conditional 304 responses do not count against the primary rate limit. Never fetch five pages and every manifest every 15 minutes as today. A response budget/metadata cache update belongs in the launcher.

RECOMMENDED PLAYER FLOW
A. Closed -> player opens launcher (or direct installed mimita.exe hands off to launcher once). Launcher session starts, no other process checks.
B. Startup shows selected channel, installed version/build, and check state. Offline/feed failure: launch last verified working build; show non-blocking offline/quarantine status; do not require a click if a valid build exists.
C. Newer verified release found. If auto_download=true: stage in background while current build launches; if no installed build, wait for stage. If auto_download=false: do not download; show candidate version and one manual "Download update" action; player can still play current build.
D. During play: Luau status/banner shows "New Stable/Unstable version available", then bounded progress, ready, failed-reason or deferred-reason state. J or button accepts/starts manual action; K dismisses that build ID only. Current game keeps running and active version files are never touched.
E. Staged: never auto-close during play/multiplayer/unsaved editing. At a safe main menu (GAME_MENU + GUI_MENU_MAIN + !MP_CONTEXT.active + no dirty/active editors) offer one primary "Restart to update" action (Enter/U or button; J can remain an alias during transition). Under restart_behavior=ask (recommended default), clicking it requests normal safe exit; otherwise a normal exit plus next launcher start activates the staged verified build before launch. Under next_launch, no in-game restart action. Under auto_safe_menu (explicit opt-in), request restart automatically only when safe, with visible countdown/choice before exit.
F. Activation happens only with game closed: verify staged manifest/inventory again (or durable verification record with hash), atomically switch active pointer while keeping current previous/last-good, preserve user data, start new build with pending-start token. On startup-ready, mark last-good. On crash/timeout before ready, restore last-good once, quarantine failed build, emit events. A second failure stops automatic recovery and shows diagnostics. One-click rollback uses last-good, not merely previous-version.
G. Ordinary exit: launcher exits; no timer survives. Next launch checks again and may activate a previously staged build.

PERSISTENT SETTINGS (launcher-owned, one writer)
Path under the launcher root: %LOCALAPPDATA%\MiMITA\updater-settings.json (exact root follows currentRoot()). Atomic write + schema version; the launcher alone writes it. Game/Luau submits validated preference commands; launcher validates and confirms. Separate non-user state: feed-cache.json, update-state.json (sanitized snapshot for game), pending-start/startup-ready, dismissed.json, quarantine, active/previous/last-good pointers, staged metadata. Never put trust keys in settings.
Schema example:
{ "schema": 1, "channel": "stable"|"unstable", "auto_download": true|false, "restart_behavior": "ask"|"next_launch"|"auto_safe_menu", "updated_utc": "ISO-8601", "revision": <int> }
Defaults: channel=stable; auto_download=true (matches existing R-UPDATE-AUTO-01); restart_behavior=ask. Missing/corrupt/invalid field falls back to default for that field, logs settings.invalid, keeps last valid backup; an unsupported schema never enables unsafe behavior. Channel switch is explicit, persisted, and requires user action: when installed channel != selected channel, target is the latest verified build on selected channel (do not compare unrelated channel_sequence values); never silently fall back to the other channel; retain last verified working build for rollback.
Channel/tray/direct launch must use the same settings and flow. Remove the legacy self-update path from user installs or make it delegate to this owner.

OWNERSHIP BOUNDARY (trusted launcher vs game/UI)
- Launcher (launcher/updater_stage1.h, launcher/main.cpp, devscripts/dev_loop/launcher_build.py for launcher artifacts): sole owner of settings, network/feed/ETag, trust store, signature verification, archive download/hash/extraction/path checks, disk checks, staging, active/previous/last-good pointers, activation, startup handshake, rollback, quarantine, cleanup and authoritative state/event journal. Production launcher trusts embedded public keys only.
- Game native owner (src/update/update-client.{h,cpp}, src/engine/engine-tick.cpp safety, src/input/game-input-module.cpp, src/game/game-input-module.cpp, src/gui/gui-main.cpp, src/engine/engine-tick-ui-overlays.cpp): read launcher snapshot/build-info, compute authoritative safety state, forward commands to launcher, expose narrow read model to Luau, retain a minimal native fallback if Luau UI is unavailable. Game never verifies signatures, downloads, extracts, edits install pointers, or decides trust.
- Luau presentation owner (scripts/apps/update-settings.luau + reusable banner/prompt component; src/luau/luau-script-host.cpp; src/luau/luau-app-ui.*; config/luau/capabilities.json + generated docs/stubs): authored GUI, banners, progress, error/deferred copy and settings controls. The launcher standalone has no Luau host; do not add Luau to the launcher for this. The pre-game installer/check shell remains minimal native Win32 and must work before any game exists.
- Narrow native Luau API proposal (all presentation/read/request only; no path, URL, file, process, trust or install parameter):
  update.get_snapshot() -> validated immutable snapshot: installed {channel,build_id,version,sequence}, selected_channel, settings {auto_download,restart_behavior}, state {idle|checking|available|downloading|verifying|staged|ready_to_restart|deferred|failed|offline, candidate_build_id, channel, percent, bytes_done, bytes_total, reason_code, safe, safety_reasons, can_accept, can_restart}, source/checked_utc.
  update.set_preferences({channel?, auto_download?, restart_behavior?}) -> validates enum/bool, increments command id, sends request to launcher; does not write files.
  update.check_now(), update.accept(build_id), update.dismiss(build_id), update.restart_now(build_id).
  All actions are requests; launcher re-validates build_id against its own state and writes the outcome event. Native safety guard and launcher activation rules remain authoritative even if Luau UI is wrong or absent. Capability denial uses existing luau.api.denied / creative.capability.denied conventions.

## Agent suggestion

### 2026-12-27T16:28:59.656Z — updater-plan-audit

UPDATE UX EXPANSION 3/4 — EVENT CONTRACT AND PROOF MAPPING

CORRELATION / ENVELOPE (apply to every distribution.* event in both journals)
Fields common where applicable: utc (ISO 8601 UTC, milliseconds, Z — replace launcher GetTickCount64); owner (launcher|game|publisher); process_role; pid; launcher_session_id (new per launcher process); update_id (stable id for one offered candidate: channel + manifest_sha256); check_id; transfer_id; launch_id (new per game child); command_id (new per game command); channel; installed_build_id; installed_sequence; candidate_build_id; candidate_sequence; active_build_id; previous_build_id; manifest_sha256; reason_code; message (sanitized, bounded). Use null/omit when not applicable. `build_id` may remain as a backward-compatible subject alias, but new proof reads the explicit role fields. Game events are written to the game's canonical events.jsonl; launcher events to its canonical journal under the install root with the same schema. Propagate launcher_session_id, launch_id, update_id and channel via child environment/snapshot so launcher and game records join by ID + UTC.

STATE/ERROR VOCABULARY
UI states: idle, checking, available, downloading, verifying, staged, ready_to_restart, deferred, failed, offline.
Reason codes (bounded enum, never free-form-only): offline, timeout, tls_failure, rate_limited, no_eligible_release, trust_store_empty, manifest_unsigned, untrusted_key_id, bad_signature, wrong_channel, build_id_mismatch, archive_size_mismatch, archive_hash_mismatch, unsafe_archive_path, unsupported_archive, disk_full, disk_unwritable, download_interrupted, extract_failed, inventory_missing, inventory_size_mismatch, inventory_hash_mismatch, activation_failed, startup_exit_before_ready, startup_timeout, rollback_unavailable, rollback_failed, user_dismissed, multiplayer_active, map_editor_active, map_editor_unsaved, gui_editor_unsaved, luau_buffer_unsaved, main_menu_not_active, restart_policy_next_launch, restart_policy_ask.

EVENT → USER-VISIBLE STEP (all proposed unless marked EXISTING; names that already exist stay unchanged)
1. No process/no checks: distribution.launcher.session.started {launcher_session_id, launcher_pid, launcher_version, trigger=startup|direct_handoff|manual}; distribution.launcher.session.exited {launcher_session_id, exit_code, duration_ms, checks_performed}. Absence of checks cannot be self-emitted: proof asserts no check event has utc inside the closed-process window and OS/process inspection finds no launcher/game/service/scheduled task. Owner launcher.
2. Startup check: distribution.update.check.started {check_id, trigger=startup|periodic|manual, channel, installed_build_id, installed_sequence}; distribution.update.check.completed {check_id, trigger, channel, result=update_available|up_to_date|not_modified|no_eligible_release|offline|rate_limited|error, http_status, etag_used, cache_hit, candidate_build_id?, candidate_sequence?, installed_sequence, retry_after_seconds?, reason_code?, duration_ms}. Exactly one completed per started; bounded. Owner launcher.
3. Selected channel respected: distribution.channel.resolved (EXISTING NAME, define fields) {selected_channel, requested_channel, source=settings|command_line_test|default, installed_channel, installed_build_id, feed_repository}; distribution.channel.rejected {requested_channel, candidate_channel, candidate_build_id, reason_code=wrong_channel|manifest_channel_mismatch|ineligible_channel}; check.completed.channel and update.available.channel must equal selected_channel. Owner launcher.
4. Newer published build found: distribution.update.available {update_id, channel, installed_build_id, installed_sequence, candidate_build_id, candidate_sequence, manifest_sha256, archive_sha256, archive_bytes, publisher_login, notes_present}. Emitted only after manifest signature, channel/tag/build_id match and sequence ordering pass. Owner launcher.
5. Auto-download preference respected: distribution.update.settings.changed {previous_channel, channel, previous_auto_download, auto_download, previous_restart_behavior, restart_behavior, source=launcher_ui|game_luau|default, command_id}; distribution.update.decision {update_id, channel, candidate_build_id, auto_download, restart_behavior, decision=auto_stage|offer_manual|suppress_dismissed|suppress_quarantined, reason_code?, safe}. When auto_download=false, no distribution.install.started with trigger=auto may follow; only an explicit command may produce trigger=manual. Owner launcher.
6. Download and verification: distribution.install.started (EXISTING NAME) {transfer_id, update_id, trigger=auto|manual, candidate_build_id, channel, manifest_sha256, archive_sha256, archive_bytes, installed_build_id}; distribution.install.progress {transfer_id, candidate_build_id, phase=download|extract|verify, bytes_done, bytes_total, percent_bucket (0..100 step 5), attempt, rate_limited_events=false} — at most once/second per transfer and only on phase/bucket change; distribution.install.verified (EXISTING NAME) {transfer_id, candidate_build_id, channel, manifest_sha256, archive_sha256, signature_key_id, files_count, total_bytes, duration_ms, result=ok}; distribution.install.failed (EXISTING NAME, extend fields) {transfer_id?, candidate_build_id, channel, phase=feed|manifest|download|disk|extract|archive_hash|inventory|activate|startup, reason_code, message, retryable, bytes_done?, bytes_needed?, installed_build_id, active_unchanged=true}. Owner launcher.
7. Staged: distribution.install.staged (EXISTING NAME) {update_id, candidate_build_id, channel, candidate_sequence, installed_build_id, installed_sequence, manifest_sha256, archive_bytes, ready_to_restart=true}. Staging must have verified inventory, no active-pointer change. Owner launcher.
8. In-game notify/progress/ready/deferred/offered/restart request: distribution.update.prompted (EXISTING) {update_id, candidate_build_id, channel, installed_build_id, auto_download, reason=verified_release_available} once per candidate; distribution.update.dismissed (EXISTING) {candidate_build_id, channel, scope=build, command_id} once; distribution.update.restart_deferred (EXISTING) {update_id, candidate_build_id, channel, installed_build_id, safe=false, safety_reasons:[multiplayer_active|map_editor_active|map_editor_unsaved|gui_editor_unsaved|luau_buffer_unsaved|main_menu_not_active], since_utc, command_id?} on entering unsafe staged state or reason-set change (dedup, never per frame); distribution.update.restart_offered {update_id, candidate_build_id, safe=true, restart_behavior, reason=main_menu_safe} when the simple action is shown; distribution.update.restart_requested (EXISTING) {update_id, candidate_build_id, safe=true, reason=user_restart_button|safe_menu_auto, command_id}. restart_requested or an exit command while unsafe is a bad event. Owner game.
9. Safe activation and successful new start: distribution.install.activated (EXISTING NAME, extend fields) {update_id, channel, active_build_id, previous_build_id, active_sequence, manifest_sha256, game_running_at_activation=false, trigger=next_launch|safe_exit_restart}; distribution.startup.progress (EXISTING) {launch_id, active_build_id, stage, percent, elapsed_ms} bounded; distribution.startup.ready (EXISTING game event) {launch_id, active_build_id, token_present, elapsed_ms}; distribution.startup.confirmed (new launcher observation) {launch_id, active_build_id, token, elapsed_ms, last_good_updated=true}. The game game.generation.activated / build identity events remain the deeper proof that the new code/content is running. Owner launcher for activated/confirmed, game for startup progress/ready.
10. Failure preserves previous installation: distribution.install.failed with active_unchanged=true; distribution.startup.failed (EXISTING) {launch_id, active_build_id, phase, reason_code=startup_exit_before_ready|startup_timeout, exit_code?, elapsed_ms, attempt}; distribution.install.rolled_back (EXISTING) {from_build_id=failed_build, to_build_id=last_good_build, channel, reason_code=startup_exit_before_ready|startup_timeout, automatic=true, user_data_preserved=true}; distribution.install.rollback_failed (EXISTING) {from_build_id, intended_to_build_id, reason_code=rollback_unavailable|rollback_failed, message}; distribution.install.quarantined {candidate_build_id, reason_code, one_automatic_attempt=true}. No install.activated for the failed build. Owner launcher.
11. Publisher-side (separate journal/proof): existing distribution.release.published/failed carry channel, build_id, commit, channel_sequence, manifest_sha256, archive_sha256, release_tag, url. These prove branch push → release; never substitute for client events.

CORRELATION EXAMPLE
One launcher_session_id spans startup check, manual accept, download, stage, deferred/offered/request, activation and relaunch; update_id is stable across all events for the candidate; launch_id changes for each game process and appears in game startup/ready and launcher startup.confirmed. A proof joins by these IDs and checks UTC ordering: check.completed < available < decision < started < verified < staged < restart_deferred* < restart_offered < restart_requested < install.activated < game startup.ready < startup.confirmed. Failure proof requires no activated after failed and either unchanged active pointer + a later successful offline launch event for installed_build_id, or rolled_back to last-good + startup.ready. Launcher today emits separate tick-based timestamps and no IDs; fixing this is part of the feature, not optional evidence polish.

## Agent suggestion

### 2026-12-27T16:30:01.883Z — updater-plan-audit

UPDATE UX EXPANSION 4/4 — TASKS, ACCEPTANCE, TESTS, SIGNING, DECISIONS

ORDERED TASKS (do not skip ahead; keep existing issue history and tasks)
T1 Spec + event contract (owner: distribution spec + debug-logging/canonical-jsonl; files docs/specs/distribution/distribution.md, docs/specs/debug-logging/canonical-jsonl.md). Add Decision log entries for default settings, restart policy, conditional-check protocol, restart-only release activation, launcher-vs-Luau ownership, and exact event names/fields/reason codes from blocks 2-3. Define state machine and invariants before code. Exit: reviewed spec; no implementation ambiguity.
T2 Consolidate trust and one update owner (owner launcher/security; launcher/main.cpp, launcher/updater_stage1.h). Remove legacy user-path fetchReleaseInfo/performSelfUpdate duplication (or delegate it), make tray/start-menu/direct launch use the managed flow, reject --no-verify unless --test-root, do not load trusted-key.pem from writable install dir in production, fail closed when trust store empty or newest eligible manifest is invalid. Exit: production binary can trust embedded keys only; tests prove fallback/override rejected.
T3 Persistent settings + launcher shell (owner launcher; updater_stage1.h/main.cpp and launcher-gui config). Add updater-settings.json read/validate/atomic write; channel selector, auto-download toggle, restart behavior, manual Check now/Download update/Rollback actions; make startup check non-blocking when a valid build exists; remove cross-channel sequence comparison; explicit channel switch. Exit: settings survive restart, invalid settings fall back safely, manual/offline launches work.
T4 Feed client + scheduler (owner launcher). Add response cache/ETag, timeouts, single-flight, 30-minute jittered checks while running, exponential backoff/Retry-After, manifest/release metadata cache, fail-closed newest eligible sequence, bounded requests, and check events. No service/scheduled task, no game network. Exit: mock server request counts and timing prove conditional/backoff/no-process behavior.
T5 Install/verify/activation/rollback hardening (owner launcher). Add preflight free space, compressed/decompressed size budgets, safe extraction and corrupt-archive handling, resumable or cleanly restartable partial downloads with cleanup, durable staged metadata, last-good-based rollback, attempt count/timeout, quarantine, orphan GC, preserved user data and old-build launchability on every failure. Exit: all fault-injection and two-build E2E cases pass with events.
T6 Game safety + narrow capability + Luau UI (owner game update + Luau GUI; src/update, src/engine/engine-tick.cpp, input call sites, src/luau/luau-script-host.cpp, src/luau/luau-app-ui.*, config/luau/capabilities.json, scripts/apps/update-settings.luau). Expose update.get_snapshot and request-only preference/action capabilities; author status banner, progress/error/deferred copy, simple safe restart action and settings panel in Luau; keep minimal native fallback and native safety enforcement. Exit: Luau UI drives all visible states without writing files/network/trust; mutation that bypasses safety still cannot request unsafe restart.
T7 Publisher/trust rollout preparation (owner release/publisher + human authority; devscripts/provision-release-key.py, embed-trusted-key.py, package-release.py, release_builder.py, release_service.py, release_publish.py, docs/operations/distribution/*). No private key in GitHub; embed reviewed public key, ship a launcher that trusts it, ensure published feed includes conditional/cache-compatible metadata. Exit: prepared config and reviewable diff; production activation remains separately authorized.
T8 Proof harness + mutation suite (owner QA; devscripts/quality). Build local signed two-build mock feed proof covering the matrix below, record persisted reports/commands/journals; add four mutants and require each designated proof to fail. Exit: local proof green, mutants killed, then one separately authorized production proof.

ALTERNATIVES REJECTED
- Server push/SSE/webhook to clients first: requires an always-on authenticated relay and reachable clients; startup/offline still need HTTP, and SSE would still poll on reconnect. Conditional HTTP in the launcher is smaller and reliable; revisit only if measured update-detection latency requires it.
- Live replacing EXE/game DLL/assets/scripts: Windows locks loaded images; dev DLL swap is developer-only; multiplayer needs one agreed content revision. Restart/next-launch activation only for whole releases.
- Embedding Luau in launcher: duplicates a runtime before game install; keep launcher minimal native, use Luau inside the game.
- Signing in GitHub Actions/repository secrets: violates the no-private-key-in-GitHub rule; sign on the controlled builder with HSM/secret-store custody.
- Delta updates first: complete signed archives are already reliable; per-file hashes can enable deltas later.
- Default auto-download off: conflicts with existing R-UPDATE-AUTO-01 seamless goal; default on, explicit off with manual action.

MEASURABLE ACCEPTANCE (local proof unless marked production)
1. Closed: over a 10-minute observation with no launcher/game, zero distribution.update.check.* events are written and process/service/task inspection shows no updater process or listening socket. No check timer exists in game or OS.
2. Startup: with a valid installed build and a feed timeout, the launcher starts the game without waiting for feed completion (launch decision < 1 s after local state read; check has 3 s timeout); check.started/completed exist; offline launch reaches game startup.ready. With no install, progress is visible and first launch waits for verified stage.
3. Channel: Stable selects no prerelease; Unstable selects only published prerelease unstable-<sha>; wrong-channel manifest is rejected before download; switching channels explicitly selects the target channel build regardless of the other channel’s sequence; no silent fallback.
4. Check efficiency: one single-flight check; 304 causes zero manifest fetches; periodic interval >= 30 min minus jitter; 429/5xx backs off and honors Retry-After; no more than configured requests per check; no per-frame checks.
5. Preference: auto_download=true stages with no input; false causes zero archive GETs and shows manual action; manual accept downloads with trigger=manual. Settings persist across restart; invalid schema/values never enable auto or change trust.
6. Verification/stage: invalid signature, unknown key_id, wrong channel, archive size/hash mismatch, unsafe path, corrupt archive, file hash mismatch and disk-full each produce install.failed with a bounded reason_code, active pointer unchanged, no active files modified, temporary/staging artifacts cleaned, and last-good still launches offline. Valid release emits install.verified/staged with hashes and progress events rate-limited to <= 1/s.
7. Safety: staged update while in multiplayer or any unsaved/active editor emits restart_deferred with reasons and never writes exit/restart/terminates the game; when safe, restart_offered appears and only user action (or explicitly selected auto_safe_menu) yields restart_requested. Normal exit activates on next launcher start when restart_behavior permits. User data hash inventory is unchanged across update/rollback.
8. Activation/startup/rollback: activated build ID/sequence/hash equals offered verified candidate and no other build; game startup.ready + launcher startup.confirmed use the same launch_id; failed startup (exit before ready and timeout) restores last-good exactly once, quarantines failed candidate, and a second failure yields diagnostics with no loop. Offline launch of both old and new succeeds.
9. Events: every step in block 3 has UTC timestamps and launcher_session_id/update_id/launch_id correlation; proof report lists ordered event IDs and journal paths; no free-form-only errors.
10. Production (separate, only after human authorization): one authorized unstable push produces exact-commit build, signed prerelease, one Discord message, and a separate previous-build Windows client updates through production trust; Authenticode status reported separately. Never label local mock proof as production proof.

TEST MATRIX + COMMANDS
Existing baseline: `python -m unittest discover -s devscripts/quality -p "test_release_*.py"` and the existing proof scripts `python devscripts/quality/prove_launcher_local.py`, `prove_launcher_github_feed.py`, `prove_restart_deferral.py` (use their documented arguments; they use test keys/mock GitHub only).
New local suite (proposed): `python devscripts/quality/test_update_settings.py`, `python devscripts/quality/test_update_feed.py`, `python devscripts/quality/test_update_safety.py`, `python devscripts/quality/test_update_install_faults.py`, then `python devscripts/quality/prove_update_experience.py --matrix local` through the root dev-loop for real launcher/game runs. Cover the full requested matrix: Stable/Unstable, startup blocking/non-blocking, active play, auto on/off, manual accept/check, dismiss persistence, offline, interrupted/truncated download with cleanup/retry, disk full, invalid signature/unknown key, corrupt archive, wrong channel, channel switch, same-build/no-op, failed startup exit and timeout rollback, second failure stop, user data preservation, direct launch handoff, no-process interval. Use a local mock GitHub API (ETag/304/429/Retry-After/fault injection), two local signed test releases, a test key, and isolated temp roots; never production credentials.
Mutation tests (proposed `python devscripts/quality/test_update_mutations.py --mutants all`): generate test-only mutants of the real decision/verification code from the pinned source, prove the mutant actually changed behavior and is not shipped/packaged, then run the matching proof and require failure: M1 verifier accepts bad signature => invalid-signature proof must fail; M2 channel filter accepts other channel => wrong-channel proof must fail; M3 auto-download decision ignores false => disabled-auto proof must fail (archive GET/download observed); M4 safety predicate ignores multiplayer/unsaved => deferral proof must fail (exit/restart observed while unsafe). Record mutant patch hash, proof name, first failing assertion and journal; production source must retain no runtime bypass switch. Build any compiled mutant only through authorized root dev-loop rules, marked test-only.

PRODUCTION SIGNING SETUP — EXACT HUMAN ACTIONS (do not perform during implementation)
1. Choose production key ID/custodian and a builder host separate from GitHub. Generate an ECDSA P-256 keypair outside the repo (devscripts/provision-release-key.py generate --key-id <id> --private-key <outside-path> --public-key <outside-path>, or HSM equivalent). Current generate writes unencrypted PKCS#8 PEM and does not set Windows ACLs; manually restrict to the builder service account or use an HSM/encrypted store. Record key_id, public-key SHA-256 and custodian; never print/copy private key material into GitHub, repo, client, archive, logs or evidence. The builder reads only MIMITA_RELEASE_SIGNING_KEY_FILE; if using an HSM, a signing adapter is still needed because the current script expects PEM bytes.
2. Review and commit ONLY the public PEM: `python devscripts/provision-release-key.py trust --key-id <id> --public-key <pub>`, then `check`; review config/distribution/trusted-keys.json. Run `python devscripts/embed-trusted-key.py --output launcher/trusted_keys.generated.h`, inspect key_id/PEM, build the launcher through the root dev-loop, and ship that launcher via the first-download launcher asset/installer. Old launchers with zero embedded keys cannot verify signed updates; a manual bootstrap launcher is required. Keep a previously trusted key during rotation until clients have the new launcher.
3. On the non-GitHub builder/relay host, configure the MIMITA_RELEASE_* environment from the secret store (repository, allowed actors, fine-grained GitHub token limited to contents/releases on jorj1357/mimita-public, key id/path, Discord webhook/role, webhook HMAC secret, state DB). Deploy the HTTPS webhook receiver (push events only, size limit, no header/body logging), queue, release_service and root dev-loop release-build; protect unstable branch and allowlist the actor. These credentials are server-side, not in client builds.
4. Explicitly authorize the first push to origin unstable and public prerelease. Verify exact commit, game/launcher build evidence, signed manifest/archive, GitHub verified assets, one Discord message ID, channel sequence, and website stable-launcher gating (only offer stable launcher when the published stable release contains it). Plan key rotation/revocation before shipping; compromise may require a manual bootstrap rollout. Authenticode (OV/EV/cloud) is a separate SmartScreen decision, not a substitute for manifest signing.

REMAINING HUMAN DECISIONS
- Confirm default auto_download=true and default restart_behavior=ask (recommended); choose whether auto_safe_menu is offered at all.
- Choose production key custody (DPAPI-protected file/service account vs HSM/cloud) and Authenticode approach.
- Confirm production check interval/jitter (recommended 30 min while running) and whether metered-connection behavior is required.
- Confirm production relay host/account and who authorizes first unstable/stable publication. Keep issue open until local proof + authorized production Windows proof exist; do not close from source inspection, compilation, or mock evidence alone.

## User context

### 2026-12-27T16:45:48.622Z — opencode

<!-- user-context:ctx-74ec4844b50d -->
Context: `ctx-74ec4844b50d`
Source reference: `ses_d47b3863bffed24sapEHA3esKz:msg_2b864df43001rF7M4krU1lEX0E`

```text
Implement the automatic updater improvements in issue-0bff776475f1.

Read AGENTS.md, docs/ROUTER.md, the issue's latest research sections and all relevant routed specs first. Follow the shared dev-loop build authority and coordination rules.

END USER EXPERIENCE

1. MiMITA closed
   - No MiMITA updater service, background process or scheduled polling.

2. Opening MiMITA
   - Immediately start checking the selected Stable or Unstable channel.
   - Show installed version and update status.
   - Launch the last working installed version without waiting for network checks.
   - First installation can wait for the verified download.
   - Offline launch must work.

3. Playing MiMITA
   - Detect newer published releases automatically.
   - Show "New Unstable version available" or the Stable equivalent.
   - Auto-download and verify in the background when enabled.
   - Keep gameplay running normally.
   - Show bounded download progress and update-ready status.
   - Restart only when safe and consistent with the user's preference.
   - Preserve multiplayer sessions and unsaved editor work.

4. Update settings
   - Stable / Unstable channel selector.
   - Auto-download default ON.
   - Restart behavior default ASK.
   - Optional next-launch and automatic safe-menu restart.
   - Persist settings across launches.
   - Explicit channel switches must work independently of channel sequence numbers.

IMPLEMENTATION

Fix the trust flaws identified in the issue first.
- Prevent untrusted local files from overriding production embedded trust.
- Restrict verification bypass options to isolated test configurations.
- Production releases must always pass signature and archive verification.
- Preserve the last known good installation and rollback correctly.

Improve update detection.
- Use startup checks and approximately 30-minute checks while running.
- Use conditional requests with ETags, jitter, backoff, timeouts and Retry-After.
- Allow only one check or download at a time.
- Resolve published releases for the selected channel.
- A GitHub branch push becomes installable after the authorized publisher successfully builds, signs, verifies and publishes its release.

Use Luau for in-game update GUI and settings presentation.
- Reuse existing GUI and Luau capabilities.
- Add narrow native capabilities where necessary.
- Keep verification, downloading, staging, activation and rollback owned by the launcher.
- Keep standalone launcher UI minimal.
- Whole EXE/DLL releases activate through a safe restart.
- Preserve separate development hot-reload behavior.

EVENT PROOF

Define and implement bounded events in events.jsonl for:
- Startup check started and completed.
- Channel selected and resolved.
- Latest build found or no update needed.
- Auto-download enabled or disabled.
- Download started, progress, completed or failed.
- Signature and archive verification passed or failed.
- Update staged.
- Restart deferred with reason.
- Restart requested at a safe point.
- Correct build activated.
- New build startup succeeded.
- Rollback restored the last known good build.
- Offline launch succeeded.

Reuse existing events where possible. Include UTC timestamps, correlation IDs, channel, installed/offered/active build IDs and bounded reason codes. Never log secrets.

TEST AND PROVE

Use the root dev-loop and isolated Windows runs.

Test:
- Stable and Unstable updates.
- Startup with network available and unavailable.
- Auto-download ON and OFF.
- Settings persistence.
- Switching channels.
- Updating while playing.
- Updating with unsaved editor work.
- Safe menu restart.
- Invalid signatures and corrupt archives.
- Interrupted downloads and disk-full failures.
- Failed startup and rollback.
- No update checks when MiMITA and its launcher are closed.
- Rate limits and repeated failed checks.

Use local signed test builds and a mock GitHub feed first.

Mutation testing must demonstrate that the proof catches:
- Signature verification bypass.
- Wrong channel selection.
- Ignored auto-download preference.
- Unsafe restart during gameplay.
- Rollback to an invalid installation.

Record exact build IDs, run IDs, journal paths, expected events and actual events. Exercise the real user-facing flow repeatedly.

PRODUCTION SIGNING

Audit and document the exact remaining production setup.
- Explain how to generate and securely store the publisher's ECDSA P-256 private key.
- Embed only the reviewed public key in the launcher.
- Configure the authorized release publisher securely.
- Document bootstrap installation for existing launchers without trusted keys.
- Document key rotation and recovery.

Use test keys for development. Do not generate, publish or expose production credentials or publish a public release without authorization.

COMPLETION

Update the relevant specs and issue with implementation decisions and evidence.

Do not mark the issue complete from compilation alone.

Finish with:
1. What changed and exact files.
2. What the player can now do.
3. Runtime and mutation test results.
4. Events and journal paths proving each behavior.
5. Remaining production signing steps for me.
6. Any unproven behavior or blockers.
```

## Attempt

### 2026-12-27T17:06:49.232Z — updater-impl

Source: build (build-request-22f52c14a8f8:requested)
Hypothesis: Launcher updater trust/settings/checks/restart plus game client update state
Result: unknown
Files: launcher/updater_stage1.h launcher/main.cpp src/update/update-client.cpp src/update/update-client.h src/engine/engine-tick.cpp src/luau/luau-script-host.cpp config/luau/capabilities.json scripts/apps/update-settings.luau docs/specs/distribution/distribution.md docs/operations/distribution/release-publishing.md
Build: build-request-22f52c14a8f8 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-27T17:37:14.722Z — updater-impl

IMPLEMENTATION UPDATE 2026-12-27 — automatic updater UX

Implemented:
- launcher/main.cpp: bounded detailed HTTP GET with ETag/Retry-After; production trust embedded-only (removed writable trusted-key.pem override); --no-verify/--trusted-key/--release-feed/--release-json/--github-api-base/--channel/check-interval require --test-root. Production launcher without test root exits 1 on --no-verify and --trusted-key (verified with built artifact).
- launcher/updater_stage1.h: updater-settings.json (channel, auto_download default true, restart_behavior default ask); startup async check; 30-minute conditional checks with jitter/backoff/Retry-After; per-channel ETag cache (channel switch proof caught and fixed a cross-channel 304 bug); single-flight check/stage; newest published eligible release selected by release id and fail-closed on invalid manifest; disk preflight; bounded progress; persisted staged.json activates next launch; last-good rollback; UTC ISO timestamps and launcher_session_id/update_id/check/transfer/launch correlation; bounded reason codes; settings/check/accept/dismiss/exit commands.
- src/update/update-client.{h,cpp} and src/engine/engine-tick.cpp: snapshot parsing; default ASK never auto-closes, offers safe restart; next_launch and opt-in auto_safe_menu; exact unsafe reasons; native fallback progress/error/restart text; settings command writer.
- Luau: update.get_snapshot, update.set_preferences, update.request capabilities in src/luau/luau-script-host.cpp + config/luau/capabilities.json + regenerated docs/stub; scripts/apps/update-settings.luau presentation. Launcher remains sole trust/install owner.
- Docs: distribution spec implementation contract, release-publishing bootstrap/rotation/recovery, changelog 2026-12-27/20261227_1720-automatic-updater-ux.md.

Local proof (real launcher, mock GitHub feed, local test key, mock game):
- Launcher artifact: .dev/launcher-builds/2026-12-27T17-33-12.654Z/MimitaLauncher.exe sha256 d3976bdd562aa084834ec276095d93a82eaee96ae12945edc858e7336bebe762.
- Evidence: docs/evidence/distribution/20261227-update-ux-local-proof.json (all 9 steps pass): first Stable/Unstable install, auto-download OFF with zero archive GET before manual accept, auto ON at startup with wrong-channel decoy, explicit channel switch from unstable sequence 3 to stable sequence 1, invalid signature fail closed, 429+Retry-After, failed-startup rollback to last-good, offline launch, no check events while no process. Journal: .dev/updater-ux-proof/install-root/logs/distribution-events.jsonl.

Real game runtime proof (generation 1653, EXE artifact 2026-12-27T06:05:07.267768Z):
- docs/evidence/distribution/20261227-restart-deferral-proof.json: all scenarios pass. Multiplayer deferred (safety_reasons playing,main_menu_not_active,multiplayer_active; zero restart_requested); unsaved map editor deferred (map_editor_active,map_editor_unsaved; zero restart_requested; no exit command); auto_safe_menu requests exit only after returning to safe menu (run 20261227_173621, journal logs/2026-12-27/20261227_173621/client-01/events.jsonl). Deferral runs: 20261227_173539, 20261227_173605.

Not yet proven / remaining:
- Mutation suite not yet executed for signature bypass, wrong channel, auto-download bypass, unsafe restart and invalid rollback. The local proof assertions are structured so each mutant should fail its corresponding step; game unsafe-restart mutant requires a second game DLL build.
- Disk-full/corrupt-archive/interrupted-download fault injection and Luau UI runtime launch are not covered by the executed proof (disk preflight, error mapping and capabilities are implemented; Luau app script is present but not auto-launched in-game; native fallback prompt is what ran).
- Production key generation/embedding/publication remains unauthorized and unproven; no production credentials/releases created.
Issue remains open.

## User context

### 2026-12-27T17:54:04.745Z — opencode

<!-- user-context:ctx-e47a3a06dc2e -->
Context: `ctx-e47a3a06dc2e`
Source reference: `ses_d47b3863bffed24sapEHA3esKz:msg_2b8a35f39001oPkbjs5hjmc65v`

```text
Finish the remaining automatic updater work in issue-0bff776475f1.

Read AGENTS.md, docs/ROUTER.md, the full issue, distribution specs and latest evidence. Follow root dev-loop build authority.

Complete these three remaining areas.

1. Luau GUI integration
- Make the Luau updater UI actually open/display when an update is detected.
- Make settings accessible through the existing settings menu.
- Show channel, installed/latest version, download progress, ready, deferred and failed states.
- Support auto-download ON/OFF and restart preferences.
- Reuse existing Luau GUI capabilities and native update ownership.
- Avoid duplicate native and Luau prompts.
- Preserve a native fallback if Luau fails.
- Prove actual Luau rendering and settings interactions through events.jsonl.

2. Mutation testing
- Prove tests detect signature verification bypass.
- Prove wrong-channel selection is caught.
- Prove ignored auto-download preferences are caught.
- Prove unsafe restart during gameplay/editor use is caught.
- Prove invalid rollback selection is caught.
- Use isolated test mutations. Never leave broken code in the shared tree.
- Record each mutant and the specific failing assertion.

3. Failure testing
- Exercise disk-full, corrupt archive and interrupted download.
- Verify partial downloads cannot activate.
- Verify the previous working installation remains launchable.
- Verify retry/recovery succeeds when the failure is removed.
- Test real user-facing feedback and bounded error events.

Use existing local test signing keys and mock feeds.
Do not provision production keys or publish releases.

Run real launcher/game proof through the authorized workflow.
Verify events.jsonl from both launcher and game, with matching IDs.
Record exact build IDs, run IDs, journal paths and outcomes.

Update issue-0bff776475f1, specs and changelog.
Keep production signing and public Windows rollout explicitly unverified.

Do not mark complete until all three areas pass.
```

## User context

### 2026-12-27T18:01:45.555Z — release-flow-planning

<!-- user-context:ctx-cac248882579 -->
Context: `ctx-cac248882579`
Source reference: `codex-release-flow-01a2b827-user-5`

```text
add a release-ready notification service later for faster detection - i want this 

when do i get the priv key or signign things?

i agree manual build + publis thing too and it has steps of th ewhole process
```

## Agent suggestion

### 2026-12-27T18:02:57.641Z — release-flow-planning

Decision from ctx-cac248882579. Use the developer's PC as the publisher. Plan a manual Dev Loop Build & Publish panel with exact pushed commit, channel, last published identity, current stage, elapsed time and failure/retry status. Reuse the root release-build authority. Show preflight, game/launcher build, package, sign, upload verification, publish and Discord delivery. Public publishing remains an authorized action. Provision the production signing key securely once on the publisher before the first real release; ship only its public key in the bootstrap launcher. Never expose secrets in logs or GUI.

Later add release-ready notifications for faster detection. Emit only after a verified release is publicly available. Research authenticated publisher notification, client subscription, reconnect, dedup and channel filtering. Keep signed feed verification and periodic checks as fallback. No player-side service while MiMITA is closed. Track publish-to-detection latency. Automatic publish on push remains optional future work.

## Attempt

### 2026-12-27T18:24:41.060Z — updater-finish

Source: build (build-request-f4256530b4ec:requested)
Hypothesis: Fix updaterUiTick namespace linkage and rebuild Luau updater UI
Result: unknown
Files: src/luau/luau-script-host.cpp
Build: build-request-f4256530b4ec generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-27T18:40:18.388Z — updater-finish

FOLLOW-UP 2026-12-27 — Luau UI integrated; UI runtime proof passed; failure/mutation proofs still pending

Implemented:
- Dedicated Luau updater UI runtime (LuauScriptHost::updaterUiTick + updater-ui-runtime project) using embedded scripts/apps/update-settings.luau (src/luau/updater-ui-script.generated.h). Opens automatically on update prompt or ui_open request; report phases via update.ui_report; buttons submit update.set_preferences/update.request.
- Settings menu Extra tab now has UPDATE & RESTART SETTINGS calling UpdateClient::openSettingsUi(); terminal `update_ui [open|close|status]` for scenario/manual access.
- Native prompt yields while live Luau UI reports current state; falls back if script does not report. Removed duplicate prompt path.
- New events: distribution.ui.settings.requested, distribution.ui.reported (bounded phase/state/build dedup), distribution.ui.action. update.get_snapshot adds ui_open/luau_active.
- Launcher failure handling: truncated Content-Length downloads now fail; temp .zip/.part cleaned on size/hash failure; selected-channel ETag cache cleared after failed check/staging so retries do not become 304.
- Added prove_update_ui.py and failure steps (corrupt archive/retry, interrupted download/retry, disk-full preflight/retry) in prove_update_experience.py; added update_mutation_patches.py for 5 isolated mutants.

Runtime proof PASSED:
- Game generation 1661 (build/game/generation-1661/game-g1661.dll).
- Run 20261227_183921, verdict PASS, client journal logs/2026-12-27/20261227_183921/client-01/events.jsonl.
- Evidence docs/evidence/distribution/20261227-luau-update-ui-proof.json.
- Assertions passed: distribution.ui.reported phase=banner_shown (1), phase=settings_opened (1), distribution.ui.action action=set_preferences (1), restart_deferred (2), restart_requested 0, no crash. Luau click on auto-download button wrote update-command.json {"action":"set_settings","auto_download":false,"channel":"unstable","restart_behavior":"ask"}, proving real UI rendering and settings interaction through events.jsonl + command file.

Not yet passed (explicit blockers):
- Launcher artifact was not rebuilt after the truncated-download/cache-retry fixes because the shared root dev-loop was continuously occupied by another agent's long game-DLL build; therefore expanded failure proof was not executed against the fixed launcher.
- Mutation runs were not executed; patches are prepared in devscripts/quality/update_mutation_patches.py.
- Luau app tested via scenario with conditioned launcher state; full launcher+game combined run with real feed and settings UI remains to run after launcher rebuild.
Do not mark issue complete.

## User context

### 2026-12-27T18:47:16.661Z — opencode

<!-- user-context:ctx-cee5ce942f15 -->
Context: `ctx-cee5ce942f15`
Source reference: `ses_d47b3863bffed24sapEHA3esKz:msg_2b8d40c26001Gmjs4aRTiq2S15`

```text
Finish the automatic updater verification, then implement the Dev Loop Release Publishing GUI.

Read AGENTS.md, docs/ROUTER.md, issue-0bff776475f1, the distribution spec and latest evidence. Follow the root Dev Loop build authority.

PHASE 1 — Finish updater proof

The Luau GUI already passed runtime proof on generation 1661. Preserve that work.

1. Build the latest launcher through the approved root Dev Loop.
2. Run failure tests for corrupt archives, interrupted downloads and disk full.
3. Verify failures preserve the last working installation and retry succeeds.
4. Run all five mutation tests covering signature verification, channel selection, auto-download preference, rollback and unsafe restart.
5. Use isolated test mutations. Do not temporarily break shared source files.
6. Prove a complete real launcher → game → Luau GUI update using local signed test releases and mock GitHub.
7. Verify matching launcher and game events.jsonl evidence.

Record actual results, build IDs, run IDs, journal paths and each mutant's failing assertion.

PHASE 2 — Dev Loop Release Publishing GUI

My own PC is the release builder.

Add a Release Publishing panel to the existing Dev Loop GUI with

- Latest pushed unstable commit
- Latest published release
- Selected commit and channel
- Build & Publish Unstable button
- Current step and elapsed time
- Progress, errors and safe retry

Show the entire process

1. Verify authorized pushed commit
2. Build game EXE and DLL
3. Build launcher
4. Package assets and Luau scripts
5. Sign manifest
6. Upload and verify
7. Publish release
8. Notify Discord

Reuse the existing release-build pipeline and root Dev Loop authority. Keep release artifacts tied to the exact pushed commit. Preserve my working changes and other agents' processes.

PHASE 3 — Verify locally

Exercise the actual GUI through local mock publishing with test signing keys.

Prove each stage through events.jsonl and release evidence. Test failures and retries. Ensure the GUI never exposes secrets.

Do not publish publicly or generate production keys.

PHASE 4 — Future work

Keep release-ready push notifications as a later milestone. Record the design in the spec. Periodic updater checks remain the fallback.

COMPLETION

Update issue-0bff776475f1, relevant specs and changelog.

Report
- What now works
- Exact files changed
- GUI runtime proof
- Mutation and failure-test results
- Build IDs, run IDs and journal paths
- Remaining production signing steps

Do not claim completion from compilation alone.

Stop before production signing and public publication so I can set those up with the user.
```

## Attempt

### 2026-12-27T18:52:42.035Z — updater-finish

Source: build (build-request-e4b919f08232:requested)
Hypothesis: Launcher artifact for already-published snapshot proof
Result: unknown
Files: launcher/main.cpp,launcher/updater_stage1.h
Build: build-request-e4b919f08232 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T19:13:00.257Z — updater-finish

Source: build (build-request-8ac298a975c2:requested)
Hypothesis: Test-only updater mutation hooks and latest launcher artifact
Result: unknown
Files: launcher/main.cpp,launcher/updater_stage1.h,src/engine/engine-tick.cpp
Build: build-request-8ac298a975c2 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-27T20:05:33.439Z — updater-finish

FOLLOW-UP 2026-12-27 — failure/retry, combined launcher→game→Luau, release publishing GUI verified; mutations pending launcher rebuild

Verified evidence:
1. Failure/retry proof PASS: docs/evidence/distribution/20261227-update-ux-local-proof-final.json using launcher .dev/launcher-builds/2026-12-27T18-52-50.211Z/MimitaLauncher.exe sha256 a07da17433349bcb4585d869c8720f096915db46d7885d11428a078632ebacaa; journal .dev/updater-ux-proof-final/install-root/logs/distribution-events.jsonl. Includes corrupt archive (archive_hash_mismatch, active unchanged, retry installed), interrupted download (no partial activation/cleanup, retry installed), disk-full preflight (zero archive GET, active unchanged, retry installed), plus invalid signature, auto on/off, wrong-channel decoy, channel switch, rollback, offline, no-process.
2. Combined real launcher → real game → Luau UI proof PASS: docs/evidence/distribution/20261227-combined-launcher-game-luau-proof.json. Launcher session session-103470078-17248-1, active A unstable-111... → published B unstable-222..., staged/activated B, real game journal reports distribution.ui.reported banner_shown and restart_requested safe_menu_auto with same launcher_session_id; B launched successfully; launcher rc 0. Journals under .dev/combined-update-proof/install-root/versions/*/logs/.../events.jsonl and launcher journal .dev/combined-update-proof/install-root/logs/distribution-events.jsonl.
3. Dev Loop Release Publishing GUI implemented and proven in real Tk widgets: devscripts/dev_loop/gui.py RELEASE PUBLISHING section, release_publishing.py, release_publishing_worker.py. Evidence docs/evidence/distribution/20261227-release-publishing-gui-proof.json: runs 20261227_194621_16664 passed, 20261227_194631_24296 failed injected upload_verify with safe error displayed, 20261227_194638_29360 Retry passed; all 8 stages completed in final run; package includes assets and scripts/apps/update-settings.luau; events .dev/release-publishing/events.jsonl. Real button submits root dev-loop release-build; mock uses test key/FakeGitHub/MockDiscordSender committed mock tree.
4. Packaging fixes: optional committed scripts/ included, .gitkeep excluded, local toolchain runtime DLLs staged when absent; release_builder local builder dependency handling.

Still pending:
- Launcher rebuild with test-root-only --mutant hooks (games generation 1664 already has engine test hook); build request a706fbd3fe9f building, launcher-build queued. Then run prove_update_mutations.py for all 5 mutants with no shared source edits.
- Production signing/public rollout still unverified; future push-notification milestone recorded in distribution spec only.

## Attempt

### 2026-12-27T20:14:03.713Z — updater-finish

Source: build (build-request-3e789154f476:requested)
Hypothesis: Launcher with test-root updater mutation hooks for isolated mutation proofs
Result: unknown
Files: launcher/main.cpp,launcher/updater_stage1.h
Build: build-request-3e789154f476 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-27T20:20:44.095Z — updater-finish

COMPLETION EVIDENCE 2026-12-27 — updater verification + Release Publishing GUI

All requested local areas now PASS (no production keys, no public publication):

1. Failure/retry proof PASS — docs/evidence/distribution/20261227-update-ux-local-proof-final.json; launcher 2026-12-27T18-52-50.211Z sha256 a07da174...; journal .dev/updater-ux-proof-final/install-root/logs/distribution-events.jsonl. Corrupt archive/retry, interrupted download/no partial/retry, disk-full preflight/retry, invalid signature, auto on/off, wrong-channel decoy, channel switch, rollback, offline, no-process all pass.
2. Mutation proof PASS (all 5 detected, no shared source mutation): docs/evidence/distribution/20261227-update-mutations-proof.json using launcher 2026-12-27T20-14-12.924Z sha256 22909f9a... (test-root-only --mutant hooks) and game generation 1664 (test hook). Failing proof messages: signature_bypass -> invalid signature fail-closed failed; wrong_channel_selection -> auto-download on/startup check (wrong-channel decoy) failed; ignore_auto_download -> auto-download off/manual accept failed; invalid_rollback -> rollback failed; unsafe_restart -> prove_restart_deferral failed (multiplayer_deferral A-DEFERRED, A-NO-RESTART; editor A-NO-RESTART).
3. Combined real launcher -> real game -> Luau UI proof PASS: docs/evidence/distribution/20261227-combined-launcher-game-luau-proof.json; launcher session session-103470078-17248-1, A unstable-111... -> B unstable-222..., real game journal reports distribution.ui.reported banner_shown and restart_requested safe_menu_auto with same launcher_session_id; B activated/launched, launcher rc 0.
4. Dev Loop Release Publishing GUI PASS: docs/evidence/distribution/20261227-release-publishing-gui-proof.json; real Tk widgets, runs 20261227_194621_16664 passed, 20261227_194631_24296 failed inject upload_verify with safe redacted error, 20261227_194638_29360 Retry passed; all 8 stages completed; package includes assets and scripts/apps/update-settings.luau; events .dev/release-publishing/events.jsonl, status .dev/release-publishing/status.json. Real button submits root dev-loop exact-commit release-build; mock uses test key/FakeGitHub/MockDiscordSender and committed mock tree.
5. Luau GUI standalone proof remains PASS gen1661 run 20261227_183921 (also gen1664).

Files: devscripts/dev_loop/gui.py, release_publishing.py, release_publishing_worker.py, devscripts/release_inventory.py, release_builder.py, devscripts/quality/prove_update_experience.py, prove_update_ui.py, prove_update_combined.py, prove_update_mutations.py, prove_release_publishing_gui.py, update_combined_game_wrapper.py, launcher/main.cpp, launcher/updater_stage1.h, src/engine/engine-tick.cpp, docs/specs/distribution/distribution.md, docs/operations/distribution/release-publishing.md, docs/evidence/distribution/*, changelog 2026-12-27/20261227_1720-automatic-updater-ux.md, handoff 2026-12-27-updater-proof-release-publishing-handoff.md.
Future push notifications recorded as later milestone in distribution spec; periodic checks remain fallback. Production signing/bootstrap/public Windows rollout remains unverified; user to set up keys/custodian, embed reviewed public key, bootstrap launcher, authorize first release.

## Agent suggestion

### 2026-12-30T19:04:01.774Z — social-integration-plan

Context ctx-bf59c405bbac: User proposes unstable as default, a 15-second cancellable update countdown and one simple installer. Current defaults are stable and ask; auto_safe_menu is opt-in. Recommend explicitly deciding channel default and countdown safety before changing policy. Website currently falls back to ZIP if launcher asset absent. Reuse existing launcher and immutable versions; no running executable replacement.

## Agent suggestion

### 2026-12-31T19:54:05.318Z — updater-plan

Planning proposal from user context codex-updater-plan-20261231-1: opt-in Unstable players should receive verified updates with zero clicks after an authorized push. Preserve the launcher as signing-verification, download and activation owner; keep Dev Loop as publisher tooling. Current spec requires authorized publication and defaults to ask on restart. Consider opt-in automatic publishing on push and auto_safe_menu restart for opted-in users, with deferred activation during play or unsaved edits. Direct game launches need an explicit launcher handoff if supported. Production trust is currently empty. This is a proposal pending design review, not authorization to publish or generate production keys.

## Agent suggestion

### 2027-01-01T00:30:43.975Z — updater-flow

Generation 1780 published with updater-ui-script.generated.h in changed_headers; build attempt game-dll-20270101T002437831903Z-a74725. Postmortem: worker total 229.904 s, compile 159.952 s, object scan 18.224 s; host saturation constrained capacity. Evidence .dev/build-timings/game-dll-20270101T002437831903Z-a74725.json. Suggest reducing resource contention before further builds.

## Attempt

### 2027-01-01T00:31:09.443Z — updater-flow

Source: build (build-request-3b987517604f:requested)
Hypothesis: Separate launcher executable build with approved production public key R-UPDATE-AUTO-01; published snapshot covers game DLL only
Result: unknown
Files: launcher/trusted_keys.generated.h, config/distribution/trusted-keys.json
Build: build-request-3b987517604f generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2027-01-01T00:36:02.899Z — updater-flow

Launcher build build-request-3b987517604f succeeded, 100.239 s, SHA256 0b796e7d3af099325a20b7ff5253e6876aa8b6b54dedbe93a42eb9fa02f097eb; artifact contains production key ID. Evidence .dev/launcher-builds/2027-01-01T00-31-16.638Z/. Production key now checked against reviewed public key; 9 production integration, 3 Windows signing and 4 provisioning tests pass. Azure Basic account created and Identity Verifier role assigned with user authorization; identity and certificate profile remain pending.

## Agent discussion and suggestions

### 2027-01-01T00:52:35.670Z — creator-authoring

Message: `msg-e923758042df` (question)

Subject: Release/complete approved build-request-3b987517604f

Your approved build-request-3b987517604f (kind=preview, launcher trusted keys, approved 00:31Z) is reported by agent-coord as the active build and is blocking my build-request-d520540f3a1f (auto decision=wait build_in_progress). Please seal/run it or cancel/release it so the game DLL build slot can proceed. Telemetry: creator-authoring

## Attempt

### 2027-01-01T00:54:15.455Z — creator-authoring

Source: build (build-request-3b987517604f:superseded)
Hypothesis: build build-request-3b987517604f reached superseded
Result: blocked
Build: build-request-3b987517604f generation=0
Run: 
Next: read the build postmortem and fix the first cause
