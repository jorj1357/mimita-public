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
