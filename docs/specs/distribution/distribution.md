# Creation, Sharing, and Distribution

**Purpose:** define how people can create, save, share, and discover MiMITA
experiences without requiring a central service or pressuring people to post.
**Audience:** game, creator-tool, networking, and community contributors.
**Status:** product direction and staged specification.
**Does not:** promise a social network, automatic posting, monetization, or a
federated storage system in the first release.

## Product intent

MiMITA should be enjoyable alone and become more social when other people join.
Sharing should follow from making something a person likes, not from login
streaks, view-count rewards, referrals, or pressure to publish. The project
should remain usable when its central website or database is unavailable.

The game should eventually let a player host or join a session using the
networking already inside MiMITA, then make a replay or video from that
experience. A newcomer should be able to get from opening the game to a
shareable creation quickly; the initial usability target is a five-minute path
for a simple replay clip, subject to measurement with new users.

## Near-term creation and sharing

- Keep replay capture, editing, and export inside the MiMITA application. See
  [Replay](../replay/replay.md) and the future
  [Video Editor](../creator-tools/video-editor.md) specification.
- Let users save and export locally without signing in, connecting to a
  website, or uploading anything.
- Make external sharing an explicit user action. Show what will be exported
  and where it will go before opening an external site or upload flow.
- Keep publishing optional. Do not add automatic room-code posts, automatic
  livestreams, recurring upload reminders, view-count rewards, or login
  rewards as default behavior.
- Make costs, licenses, required services, and export limitations visible
  before a user commits to an effect or export.

## Longer-term discovery and distribution

Possible future work includes user-published replay or game pages, searchable
community-made content, portable room invitations, federated discovery, and
volunteer-hosted sessions or storage. These are separate capabilities with
their own privacy, abuse, moderation, availability, and licensing
requirements. They are not prerequisites for local creation or direct
connection by room code.

No cryptocurrency, tradable hosting reward, or real-world-value token is
approved by this document. Any such proposal requires a separate public
decision covering legal, financial, abuse, and sustainability consequences.

## First-run installation and compatible native revisions — 2026-12-14

The downloadable `mimita.exe` is the launcher/updater entry point. On first
launch it installs a versioned application under the user's local MiMITA data
directory, records the active version, and keeps the previous working version
available for rollback. Startup checks a signed release manifest and offers a
clear update/install action with version, size, source, and verification state.
An update downloads to a new version directory, verifies signature and hashes,
then switches the active pointer and launches the new executable; it never
overwrites the only runnable copy. An interrupted or invalid update leaves the
previous version launchable. Local development builds are distinct from
official releases and cannot silently replace them.

When a host runs a different native/game-DLL revision, clients receive a
verified revision identity plus a concise change manifest and may accept,
decline, or keep their current compatible version. The session negotiates a
declared compatibility profile before joining; a client never downloads or
executes an unverified DLL solely because a host offered it. Revisions can be
selected as upgrades, downgrades, or sidegrades/forks where publisher and
platform permit. Official community-reviewed releases and local/private
revisions have distinct trust labels and provenance. Rejection preserves the
current install and offers compatible-session choices or explains why no join
is possible. Content-addressed project storage remains the owner of world/media
assets; this section does not treat native code as ordinary media.

Good events: `distribution.install.started/verified/activated/rolled_back`,
`distribution.revision.offered/accepted/rejected`, and
`distribution.compatibility.negotiated` include version/revision IDs, signer,
manifest hash, client choice, compatibility result, and active version.
Bad events identify signature/hash failure, interrupted staging, incompatible
join, or rollback failure. Acceptance exercises a clean install, update,
interrupted update, invalid signature, rollback, and client accept/decline
against a host on another revision. No release trust or successful install is
claimed from a manifest download alone.

Decision log (2026-12-14, issue `issue-495b31431059`): make the downloaded
executable a versioned launcher/updater and treat host-proposed native revisions
as separately verified, explicitly accepted compatibility choices.
Rationale: newcomers need a clear install path while keeping the prior runnable
version and user choice. Falsifier: a failed update removes the prior install,
or a client executes a host revision without a verified manifest and explicit
acceptance.

## Ownership and dependencies

- Replay recording and export own replay data and render fidelity.
- Creator tools own local editing projects and export settings.
- Networking owns sessions and room discovery.
- Moderation owns conduct reporting and enforcement for public spaces.
- Distribution owns user-controlled publication and content discovery.

Do not couple a basic local export to a central account, database, or social
network. Do not move credentials, browser profiles, or platform tokens into
game configuration or shared content.

## Accessibility and quality

The sharing flow must be usable with keyboard and controller navigation where
the platform allows it. Important export status must be readable without
sound, color alone, or a high frame rate. Export runs must not freeze gameplay
or editing input.

Measure the time and errors for a first-time user to select a replay, make a
simple edit, export it, and understand the resulting file. Treat missed
controls, unclear export failures, and unexplained costs as usability defects.
Do not optimize the flow for views or posting frequency.

## Future sync and storage

Local files are the first durable copy of personal creations. Multi-device
sync, federated storage, volunteer hosting, and content discovery need a
separate design for identity, ownership, moderation, integrity, and recovery.
Until then, local scores and edits are not globally verified or ranked.

## Related specifications

- [MiMITA vision and principles](../../architecture/vision-mentality/vision.md)
- [Accessibility and portability](../../architecture/accessibility/accessibility.md)
- [Replay](../replay/replay.md)
- [Video Editor](../creator-tools/video-editor.md)
- [Live voice generation](../live-voice-generation/live-voice-generation.md)
- [Persistent data and rewards](../data-saving/data-saving.md)

### One coherent game package — 2026-11-28

> “thinking how to package game into a nice bow to sell as 1 unit? if even selling?”
>
> “that should be a free mode not gated and just added there for fun”

Interpretation: package MiMITA as one coherent game and creator experience, with its distinct modes available from a shared product entry point. The user's note explicitly leaves the sales model undecided. It does establish that Zombie Tower and the cooperative infinite dungeon should be freely available modes rather than paid gates. This direction does not settle the price of the broader package, storefront strategy, or whether all content ships in one purchase; those remain open product decisions. Modes should feel like part of MiMITA, not a set of unrelated products that fragment the player base.

## Single download, release updates and discovery

Decision, 2026-12-17, user context `ctx-db500acd5e57`. Offer one Windows
launcher download that installs and launches MiMITA, checks GitHub Releases
for official updates, and presents release notes and help links. Keep the
existing launcher as the owner of this flow.

### Installation and updates

- The first run asks for the installation location and shortcut preferences.
  Default to the user's local application data directory under MiMITA.
  Subsequent launches use the installed launcher.
- Resolve the latest eligible stable release from the public GitHub repository
  `jorj1357/mimita-public`. Publish a versioned manifest and game archive
  with each release. Include version, asset URL, size, SHA-256, compatibility
  identity and release notes. Authenticate the manifest with a trusted publisher
  signature before trusting its hashes or URLs.
- Stage downloads outside the active version, verify the manifest and archive,
  validate extracted paths and required files, then activate the new version
  atomically. Example layout
  `%LOCALAPPDATA%\MiMITA\versions\v2.0.8\` with an active-version pointer.
- Preserve user projects and settings across upgrades. Keep the previous
  working version for rollback. Interrupted downloads, invalid signatures,
  disk-full errors and unavailable GitHub must leave the active install usable.
- After a successful update, launch the new game when the user requested play.
  Do not replace a running game. Offer an explicit restart after closing it.
  The launcher may check in the background without forcing a restart.

### Release notes and help

- Show the installed version and a concise What is new panel in the launcher.
  Show unread release notes once in the game main menu after activation, with
  a dismiss action and a link to full notes. Track the last acknowledged version
  locally. Sanitize rendered release text and support offline cached notes.
- Link to `https://mimita.fun/wiki`, getting-started and creator guides,
  the configured official Discord invite, and the website. Use a visible
  fallback when a guide or invite is unavailable. Keep a prominent Create a
  Game entry that opens the creator guide and explains how to start a project.
- Keep the website wiki as the owner of guides and command reference. Link
  directly to relevant articles from the launcher and in-game help. Release
  notes come from the published release metadata, with a link to full history.

### Verification

Exercise a clean install, upgrade, interrupted download, invalid signature,
unsafe archive path, offline launch, rollback, and game already running.
Verify the installed version, launch target, preserved user data and notes
acknowledgment across restarts. Verify website links independently.

Existing source `launcher/main.cpp` contains version folders, GitHub download,
activation and changelog handling, and `installer/setup.iss` defines an
optional installer. These source references do not establish release signing,
successful installation or in-game notes delivery. Audit those gaps before
implementation. The signature format, key rotation and exact guide URLs remain
implementation decisions.

The single launcher reuses the existing update owner to avoid competing
installers. The design fails acceptance if a failed update prevents launching
the previous version or if help links point to missing destinations.

## Stable and unstable launcher channels

Decision, 2026-12-20, user context `ctx-69e060daa1e4`. The launcher must offer
Stable and Unstable. Stable follows published versioned releases. Unstable follows
the latest explicitly published development build, identified by its commit.
The default for a new installation is Stable. Show the selected channel, installed
identity, available identity, notes and source before installing or switching.

### Publication and selection

- Stable publishes a non-draft, non-prerelease GitHub Release such as `v2.0.8`
  in `jorj1357/mimita-public`. Resolve the latest eligible stable release.
- Unstable publishes a GitHub prerelease such as `unstable-<full-commit-sha>`
  from the `unstable` branch. Resolve the newest eligible published prerelease
  explicitly marked `unstable` in its manifest. A branch push alone does not
  make a downloadable build available. Do not build source on the player's PC.
- Both channels publish a signed manifest and complete game archive. The
  manifest identifies channel, version or commit, platform, archive URL, size,
  SHA-256, compatibility identity and release notes. Verify the trusted signer
  and channel before accepting the archive. Do not use GitHub's `latest`
  release endpoint to resolve unstable builds.
- Stable never selects prereleases. Unstable never silently falls back to
  stable. If no eligible build exists, explain that and keep the installed game
  launchable. A channel switch requires an explicit user action and may install
  an older version or different commit.

### Windows paths and activation

Use the launcher's configured installation root. The following example uses
`%LOCALAPPDATA%\MiMITA` as that root.

```text
%LOCALAPPDATA%\MiMITA\launcher\MimitaLauncher.exe
%LOCALAPPDATA%\MiMITA\versions\v2.0.8\mimita.exe
%LOCALAPPDATA%\MiMITA\versions\unstable-<full-commit-sha>\mimita.exe
%LOCALAPPDATA%\MiMITA\active-version.txt
%LOCALAPPDATA%\MiMITA\install-config.json
```

Preserve the existing stable version folder convention and use a distinct
immutable folder for each unstable commit. Store the selected channel in the
launcher configuration and the active folder identity in `active-version.txt`.
Keep the previous verified installation for rollback across channel switches.
Stage and verify before changing the active pointer. Preserve user projects and
settings on either channel. Cache notes by channel and build identity.

### Evidence and acceptance

Emit `distribution.channel.resolved`, `distribution.install.verified` and
`distribution.install.activated` with channel, build identity, manifest hash,
previous identity and active identity where applicable. Emit
`distribution.channel.rejected` for an ineligible channel or invalid manifest.
Verify stable excludes prereleases, unstable selects the latest eligible
published commit, switching works in both directions, and an interrupted or
invalid download leaves the previous game launchable. One successful activation
must point to the verified build and display its matching notes. Runtime proof
and release publishing remain unverified by this specification.

## Stage 1 updater contract — 2026-12-20

Decision, 2026-12-20, issue `issue-0bff776475f1` (approved Stage 1 plan;
main-menu status request also recorded in `issue-109f3f65aecd`). Implement the
Windows Stable/Unstable updater in two stages. Stage 1 uses complete verified
archives, startup checks and low-frequency conditional checks while playing.
Stage 2 may add server-sent events if measured needs justify them, reconnect and
event replay, differential downloads, additional platforms, and deeper recovery
diagnostics. Stage 1 must not depend on Azure or on production credentials for
local mock proof.

### Signed release manifest and canonical bytes

A manifest is UTF-8 JSON with `schema: 1` and these required fields:
`channel`, `build_id`, `commit`, `build_utc`, `publisher`, `channel_sequence`,
`previous_build_id`, `platform`, `compatibility`, `notes`, `notes_url`,
`archive` (`asset_name`, `size`, `sha256`), and `files` (ordered entries with
`path`, `size`, `sha256`). Stable builds use `v<major>.<minor>.<patch>` build
IDs and include `version`. Unstable builds use `unstable-<full-commit-sha>` and
do not claim a stable version. The archive includes `mimita.exe`, required
runtime DLLs, the whole-game DLL and a package-local game manifest, configs,
shaders, textures, audio/MP3s, and other runtime assets. User data, credentials,
profiles, saves, replays, source, tests, and development-only files are
excluded. Missing required files, missing referenced assets, Git LFS pointers,
unsafe paths, and wrong-channel or mismatched-version inputs are rejected before
publication.

The signature is ECDSA P-256/SHA-256. The canonical signed bytes are the UTF-8
encoding of the manifest with only the value at `signing.signature` removed:
all object keys sorted recursively, compact `,` and `:` separators, no
insignificant whitespace, no trailing newline, Unicode emitted as UTF-8 without
ASCII escaping, and array order preserved. `signing.algorithm` and
`signing.key_id` remain covered by the signature. A launcher verifies the
manifest signature with an embedded trusted public key selected by `key_id`
before trusting URLs, hashes, notes, or publisher identity. Signing private
keys and Discord credentials never enter the repository or client installs.

### Transactional channel sequence and publication recovery

`channel_sequence` is an explicit monotonic publication order per channel,
independent for Stable and Unstable. A publisher reserves
`last_published_sequence + 1` under a durable channel lease, signs that
sequence into the manifest, creates a draft release, uploads the archive and
signed manifest, and verifies the uploaded bytes. Only after every check does it
commit the new sequence, advance the channel's latest build, and atomically
enqueue the Discord notification. A failed build, upload, verification, or
publication aborts the lease without advancing the sequence or exposing the
draft. Recovery inspects interrupted leases: an unverified draft is deleted; an
already-published, verified release with a matching lease is finalized once
without allocating a second sequence or notification; an ambiguous or
mismatched release is rejected. The previous published build remains available
throughout.

### Publisher identity, Discord, and developer evidence

The signed manifest records the authorized GitHub publisher (`provider`, `login`,
optional `id`). Production publication runs only after an authorized push to
`unstable`; the exact pushed commit is built through the root dev-loop from an
immutable source snapshot, then tested, packaged, signed, and published without
manual upload. Failed jobs post a developer-visible status/evidence link and do
not announce in Discord. Successful publication sends one Discord message with
the configured role ping. Notifications use a durable outbox keyed by channel
and build ID, with bounded retries and deduplication so duplicate webhook or
delivery events do not send a second message.

### Startup handshake, progress, and rollback

Activation is allowed only after manifest, archive, path, file-hash, required
file, and game-DLL verification. The launcher keeps the current and previous
verified working builds. When launching a newly activated build it records a
pending-start record with a token, previous known-good build, attempt count, and
configurable timeout. The game reports bounded startup progress
(`distribution.startup.progress`) and, after successful initialization and
first rendered main-menu frame, writes an atomic startup-ready record with the
token and build ID. Progress events reset or extend the timeout only within a
bounded policy.

If the process exits abnormally, times out before ready, or never reports ready,
the launcher automatically restores the previous known-good build, records the
failure, and quarantines the failed build from automatic reinstall. One
automatic rollback attempt is allowed per failed build activation. If the
previous build also fails, automatic recovery stops and diagnostics are shown.
A newer build can prompt again; retrying a quarantined build requires explicit
user action. This path is distinct from the existing post-startup crash dialog.
A one-click rollback is also available. Offline startup launches the last
verified working build.

### Running-game updates and safe restart

While playing, the launcher performs low-frequency conditional checks for the
selected channel (with jitter, ETag/If-None-Match, backoff, and `Retry-After`),
in addition to the startup check. A verified newer published build produces one
turquoise in-game notification: J downloads and stages while gameplay continues;
K dismisses that build ID; a newer build can prompt again. Activation happens
only after the game exits normally. The game defers restart while a multiplayer
session is active or unsaved editor work exists; it never force-closes the
session or discards work. Directly launching an installed player `mimita.exe`
hands off to the same launcher update logic with an environment/argument marker
that prevents loops; developer and dev-loop launches are not redirected.

### Main-menu identity and build-behind status

The main menu displays the installed channel, build UTC timestamp, short commit,
publisher, release notes, and status relative to the selected channel. Status
uses explicit `channel_sequence` ordering: `behind = max(0,
latest.channel_sequence - installed.channel_sequence)` for builds on the same
channel. Legacy or unsigned builds without comparable sequence metadata show
status unavailable. Colors: green at 0 behind, yellow at 1–9, orange at 10–99,
red at 100–999. At 1000 or more, text is black and the outline animates between
white and black using a reusable client-tick function, not render FPS: tick 1
starts white, tick 59 reaches black, and tick 60 repeats at white. Release notes
and last status are cached for offline display.

### Stage 2 readiness and compatibility

Stage 1 archives are complete. The manifest's per-file SHA-256 and size
inventory is the Stage 2 differential-download contract: unchanged files may be
reused after verification, changed/new files may be fetched by SHA-256, and
files absent from the target manifest are not carried into the new staging
folder. Full archives remain available for recovery. Active version folders are
never modified in place. Stage 2 server-sent events require measured need;
reconnect, replay, and conditional-polling fallback remain the Stage 2 design.
Windows executable signing (Authenticode) is separate from release-manifest
signing; see `docs/operations/distribution/windows-code-signing.md`.

Good events: `distribution.release.published`,
`distribution.release.failed`, `distribution.install.started`,
`distribution.install.verified`, `distribution.install.staged`,
`distribution.install.activated`, `distribution.install.rolled_back`,
`distribution.startup.progress`, `distribution.startup.ready`,
`distribution.startup.failed`, `distribution.update.prompted`,
`distribution.update.accepted`, `distribution.update.dismissed`,
`distribution.update.restart_deferred`, `distribution.notification.sent`, and
`distribution.notification.deduplicated`, each with channel, build identity,
manifest hash, and previous/active identity where applicable.

Acceptance: local mock tests prove canonical signing, inventory rejection,
transactional sequencing, recovery, Discord retry/dedup, and publication
failure isolation. Runtime proof on two pinned Windows builds must separately
prove clean install, asset change loading, J/K, safe restart, direct launch,
offline startup, rollback, failed-startup recovery, and preservation of
multiplayer/editor/user data. Local mock results are labeled separately from
production publication proof.

## Production publishing integration — 2026-12-21

Decision, 2026-12-21, user context `ctx-6f25b3b053cb` and issue
`issue-0bff776475f1`.

- The root dev-loop owns a `release-build` request action
  (`devscripts/dev_loop/release_build.py`). It accepts only an approved
  coordination build request, a clean checkout whose `HEAD` equals the pushed
  commit, a valid GitHub push job for `refs/heads/unstable` from an allowed
  actor/repository, and configured server-side release credentials. It queues
  the game DLL build through the root worker, builds the launcher through the
  same root authority, packages/signs from the exact commit tree, uploads and
  verifies both GitHub draft assets, publishes the `unstable-<full-sha>`
  prerelease, finalizes the channel sequence, and enqueues/delivers one Discord
  role-ping message. A failure at any stage removes the draft, leaves the
  sequence unchanged, records evidence, and sends no Discord message.
- The authorized GitHub push webhook receiver writes HMAC-verified,
  deduplicated jobs to a durable queue. `devscripts/release_service.py` is the
  only job consumer; it verifies the clean exact checkout (or fast-forwards a
  clean builder checkout only), files an auto-approved coordination request, and
  submits the root dev-loop `release-build` action. No service compiles source.
- Public trust is embedded in the launcher by review. Private signing keys stay
  outside the repository in the approved secret store/HSM, referenced by
  `MIMITA_RELEASE_SIGNING_KEY_FILE`. `devscripts/provision-release-key.py`
  generates/validates the public trust entry; `devscripts/embed-trusted-key.py`
  emits `launcher/trusted_keys.generated.h` keyed by `key_id`. The launcher
  selects the embedded public key by `manifest.signing.key_id` and rejects
  unknown/untrusted ids. Production key embedding and public rollout remain
  unauthorized until explicitly approved.
- The player launcher resolves the production GitHub Releases feed for the
  selected channel (Stable ignores prereleases; Unstable selects only published
  unstable prereleases), verifies the signed manifest, downloads the archive
  over HTTPS, checks archive size/SHA-256 and the staged file inventory, and
  preserves the previous verified build for rollback/offline launch. A
  test-only `--github-api-base` flag (allowed only with `--test-root`) lets the
  real launcher prove this resolver path against a local mock GitHub API.
- Rule `R-UPDATE-DEFER-01`: while multiplayer is active or any editor owns
  unsaved work (map editor active/dirty/playtest, GUI editor/layout unsaved,
  Luau code editor dirty buffer), a staged update must emit
  `distribution.update.restart_deferred` and must not write the exit command
  or restart. Once the game returns to the main menu with no multiplayer or
  unsaved editor work, it emits `distribution.update.restart_requested` and
  allows the launcher to activate on normal exit. Good events:
  `distribution.update.restart_deferred` during the unsafe state, followed by
  `distribution.update.restart_requested` after returning to a safe main menu;
  bad events: `distribution.update.restart_requested` or a game exit while
  unsafe, or no activation after becoming safe.

Falsifiable check: local tests prove HTTP upload/verify/publish, duplicate
webhook dedup, draft cleanup on upload failure, interruption recovery, exact
checkout rejection, and one role-ping Discord delivery; real Windows gameplay
proof checks deferral in a live multiplayer session and an unsaved map editor
session, then restart request after leaving to the main menu. Final production
proof still requires one authorized `unstable` push, GitHub publication,
Discord message ID, and separate Windows client install/update evidence.

## Automatic staging and visible updates

### R-UPDATE-AUTO-01

For an installed launcher-managed game, check the selected signed release feed
at startup and at a low frequency during a session. Automatically stage a
newer verified release. Show the build identity and staging state in the game.
The running version remains untouched. Apply only after the game requests a
safe exit at the main menu under R-UPDATE-DEFER-01. During play or unsaved
editing, keep playing and show that restart is deferred. A normal exit may
leave the current version active; the next launch checks again. An invalid
signature, failed download, or failed verification must leave the current
installation usable. Dismissal suppresses the current build.

Good events include distribution.install.staged and
distribution.update.restart_deferred or distribution.update.restart_requested.
Bad events include an unverified activation or a restart requested while unsafe.
A feed failure must not cause repeated requests at frame rate. Check with two
signed builds, an offline launch, a rejected manifest and an active editor.

Decision, 2026-12-24, context ctx-fb98e9902e37. Automatically stage updates
for launcher-managed installs and restart only when safe. The user wants
seamless updates with visible status. Continue to respect explicit dismissal
and retain rollback. Production trust and publication remain separate gates.

### First-download launcher artifact

Decision, 2026-12-24, context ctx-fb98e9902e37. A release intended for
first-time Windows installation includes the launcher as a separate asset.
The signed manifest records its size and SHA-256. Upload and verify it before
publishing the release. Existing game archives remain available for recovery.
The website offers the stable launcher only when the published stable release
actually contains it. Windows Authenticode and production trust provisioning
remain separate rollout requirements.

## Automatic updater UX implementation contract — 2026-12-27

Decision, issue `issue-0bff776475f1`, implementation of R-UPDATE-AUTO-01 and
R-UPDATE-DEFER-01. The launcher remains the only owner of network checks,
trust, verification, staging, activation and rollback. The game and Luau UI
only present launcher-owned state and submit bounded preference/action
requests.

- Closed: no service, scheduled task, tray poll or in-game network check. No
  launcher or game process means no update check.
- Startup: the launcher reads `updater-settings.json`, starts the startup check
  asynchronously, and launches a valid installed build without waiting for the
  network check. Only a first installation (no valid build) waits for a
  verified download. Offline launch uses the active/last-good build.
- Checks: one single-flight check at startup, then approximately every 30
  minutes while the game is running with +/-10% jitter, exponential backoff
  after errors, `Retry-After` respect, 3 s request timeout and conditional
  `ETag` / `If-None-Match` on the GitHub Releases list. A 304 performs no
  manifest fetch. The newest published eligible release (by GitHub release id)
  is verified; an invalid newest release fails closed instead of falling back
  to older releases. A branch push is installable only after authorized build,
  sign, verify and publish.
- Settings: launcher-owned `%LOCALAPPDATA%\MiMITA\updater-settings.json`
  (`schema`, `channel`, `auto_download`, `restart_behavior`, `updated_utc`,
  `revision`). Defaults: `channel=stable`, `auto_download=true`,
  `restart_behavior=ask`. Values are validated independently; invalid values
  fall back safely. Channel switches are explicit and compare the selected
  channel's build identity, never cross-channel sequence numbers.
- Restart: whole EXE/DLL/asset/Luau release archives activate only on a safe
  restart or next launch. `ask` offers a restart at the safe main menu and
  never closes the game by itself; `next_launch` installs at the next launch;
  `auto_safe_menu` is opt-in. Multiplayer or any unsaved/active editor defers
  restart with bounded reasons. A normal exit keeps a staged update persisted
  for next launch. No active-version file is modified while the game runs.
- Trust: production launchers use embedded reviewed public keys only. A file
  beside the executable cannot override production trust. `--no-verify`,
  `--trusted-key`, `--release-feed`, `--release-json`, `--github-api-base`,
  `--channel` and test check intervals require `--test-root`. Verification
  covers manifest signature, channel/tag/build identity, archive size/hash,
  safe paths, per-file inventory, required executable/game DLL/manifest, disk
  space and extraction.
- Rollback: last-good is authoritative (legacy previous fallback), failed
  startup is quarantined, one automatic rollback attempt is made, user data is
  forwarded, and a second failure stops with diagnostics.
- Game UI: narrow Luau capabilities `update.get_snapshot`,
  `update.set_preferences` and `update.request` expose read/request only;
  `scripts/apps/update-settings.luau` presents status/settings. The native
  prompt remains a fallback and enforces the safety guard. No Luau capability
  can write install files, read keys, verify signatures, download, or bypass
  safe restart gating.

Events (launcher journal under the install root, plus game `events.jsonl`):
all include UTC ISO-8601, owner/role/pid, launcher session id, channel and
applicable installed/candidate/active build IDs and sequences. Lifecycle:
`distribution.launcher.session.started|exited`. Checks:
`distribution.update.check.started|completed` (trigger startup|periodic|manual,
result, http_status, etag_used, cache_hit, candidate/installed IDs and
sequences, retry_after_seconds, reason_code, duration_ms).
Channel: `distribution.channel.resolved|rejected`. Settings:
`distribution.update.settings.changed|invalid`. Decision and offer:
`distribution.update.available`, `distribution.update.decision` (auto_stage,
offer_manual, manual_stage, suppress_dismissed, suppress_quarantined,
already_staged) and `distribution.update.prompted|dismissed|
restart_offered|restart_deferred|restart_requested`. Install:
`distribution.install.started|progress|verified|staged|failed|activated`
(progress bounded to 5% buckets; failures carry phase, bounded reason_code,
message, retryable and active_unchanged). Startup/rollback:
`distribution.startup.confirmed|failed`, `distribution.install.quarantined`,
`distribution.install.rolled_back|rollback_failed`. Bounded reason codes
include offline, timeout, rate_limited, no_eligible_release, trust_store_empty,
manifest_unsigned, untrusted_key_id, bad_signature, wrong_channel,
build_id_mismatch, archive_size_mismatch, archive_hash_mismatch,
unsafe_archive_path, disk_full, download_interrupted, extract_failed,
inventory_missing/size_mismatch/hash_mismatch, activation_failed,
startup_exit_before_ready, startup_timeout, rollback_unavailable,
multiplayer_active, map_editor_active, map_editor_unsaved, gui_editor_unsaved,
luau_buffer_unsaved, main_menu_not_active and user_dismissed. Absence of checks
while closed is proven by no check event in the closed interval plus process/
service inspection; a dead process cannot emit an event.

## Manual publishing on the developer PC and later release notifications

Decision, 2026-12-27, context `ctx-cac248882579`, issue `issue-0bff776475f1`.
The developer wants their own PC to build and publish, with a manual Build &
Publish action in Dev Loop and visible progress through the whole process.
Release-ready notifications are desired later for faster player detection.
This records the direction for implementation and does not authorize a public
release or production key creation.

The Dev Loop panel should show the selected channel, pushed commit, last
published build and current step. The action targets an exact authorized pushed
commit and uses the existing release-build authority and build queue. Show
preflight, game and launcher builds, packaging, signing, upload verification,
publication and Discord delivery status. Show failures and retry from a safe
boundary. Public publication requires an authorized action. Automatic publishing
on push remains a later opt-in choice.

Create and secure the production signing key on the chosen publisher PC before
the first production signed release. Embed only its public key in the bootstrap
launcher. Keep the private key outside the repository and client packages.

Later, a release-ready notification service may announce a successfully
published, verified build ID and channel to connected launchers. A push or an
in-progress build is insufficient. Evaluate a small authenticated publisher
endpoint and an outbound client subscription with reconnect and deduplication.
Keep the signed release feed authoritative and retain periodic checks as fallback.
Clients must verify every manifest and archive regardless of notification origin.
No service or polling runs on a player's PC while MiMITA and its launcher are
closed. Record latency from publish to detection and failures without exposing
publisher credentials.

### Luau updater presentation and failure retry (2026-12-27)

The built-in Luau app `scripts/apps/update-settings.luau` (embedded in
`src/luau/updater-ui-script.generated.h`) runs in its own client runtime
(`updater-ui-runtime`) while the game is open. It opens automatically when the
launcher state has an active prompt, reports `banner_shown` / `settings_opened`
through the narrow `update.ui_report` capability, and submits preference or
action requests through `update.set_preferences` / `update.request`. The
existing Settings menu Extra tab opens the same app through
`UpdateClient::openSettingsUi()`; terminal `update_ui [open|close|status]`
exposes the same transition for scenarios. While the live Luau app has
reported the current state it owns presentation and the native prompt yields;
if the script fails to load or stops reporting, the native prompt renders and
handles J/K as a fallback. No duplicate prompt is drawn.

Events: `distribution.ui.settings.requested` (settings menu), 
`distribution.ui.reported` (bounded phase/state/build dedup; fields include
channel, candidate/build IDs, auto_download, restart_behavior, safe,
safety_reasons), and `distribution.ui.action` (set_preferences/request action
summary). All flow through the game `events.jsonl` with the existing
launcher_session_id/update correlation fields.

Failed feed verification and staging clear the selected channel's ETag cache
so a transient corrupt archive, interrupted download or rate-limit failure is
retried on the next check instead of becoming a permanent 304. Disk-full
preflight rejects before any archive GET and leaves the active pointer
unchanged. Partial `.part`/staging files are removed on failure.

## Release Publishing panel and future push notifications (2026-12-27)

Decision, issue `issue-0bff776475f1`. The existing Dev Loop dashboard owns a
RELEASE PUBLISHING panel showing the latest pushed unstable commit
(`origin/unstable`), latest published release, selected full commit SHA, fixed
unstable channel, current step index, elapsed seconds, bounded error text and
the eight-stage checklist: verify authorized pushed commit, build game EXE and
DLL, build launcher, package assets and Luau scripts, sign manifest, upload and
verify, publish release, notify Discord. Buttons are Build & Publish Unstable
(root dev-loop exact-commit release-build), Mock Publish (local test key) and
Safe Retry; secrets are never read into UI labels and worker errors are
redacted before display.

The real button submits the existing root dev-loop `release-build` action for
the exact selected pushed commit after creating an auto-approved coordination
build request and a verified push-job file. The dev-loop remains the only
compiler and publisher. Artifacts are extracted from the exact commit tree;
builder-local toolchain runtime dependencies (glfw3.dll, MinGW runtime DLLs)
are staged only when absent and their hashes are recorded in the signed
manifest. Empty `.gitkeep` files are excluded. Luau `scripts/` are now included
in release archives when present in the committed tree.

Mock mode uses the same `release_builder.package_and_publish_built_commit`
pipeline with a generated test key, a committed local mock source tree, mock
GitHub client and mock Discord sender. It must never use production keys or a
public webhook. Failure injection verifies the GUI shows the bounded error and
that Retry creates a fresh run which succeeds without reusing a partial
release.

Future milestone (not implemented now): release-ready push notifications to
running clients. Keep the existing startup and periodic conditional updater
checks (approximately 30 min with ETag/backoff) as the correctness fallback.
A future optional server-sent event/relay notification must be idempotent per
channel build ID, must not be required for offline/startup correctness, and
must never carry trust decisions; clients still fetch and verify the signed
manifest/archive from GitHub. No always-on service is required for the current
milestone.

## Zero-click Unstable releases and Windows signing

Decision, 2027-01-01, user context `codex-updater-flow-20270101-1`,
issue `issue-0bff776475f1`. An authorized push to `unstable` should produce
a verified release without a publisher button press. Players explicitly opting
into seamless Unstable updates should download in the background and restart
at a safe main menu. Playing, multiplayer and unsaved editor work defer restart.
Stable and existing explicit restart preferences remain unchanged.

The existing verified push queue and root dev-loop release-build remain the
publisher owners. Enable automatic consumption only on the authorized
publisher host, with the existing actor, repository, exact-commit and build
admission checks. Duplicate deliveries must not publish twice. Failed builds,
signing or verification leave the prior release available.

Windows Public Trust signing is a separate publisher step. Sign the built
game and launcher with the configured Azure Artifact Signing profile before
packaging or hashing them for the release. Verify Authenticode signatures and
fail closed on signing errors. Preserve build identities and record the
post-signing hashes in the signed release manifest. Do not put Azure credentials
in the launcher or game. The ECDSA manifest signing key remains independent
and only its public key is embedded in the launcher.

Acceptance requires two verified releases, one automatic download and safe
restart, a deferred restart during play or editing, rejection of a tampered
release, and offline fallback. Verify Windows signatures separately from
manifest verification. Production publication and identity verification require
the publisher's authorization.
