# Discord and social service design intake

- Session ID: codex-discord-20261227
- Owner: codex-discord-planning
- Status: design intake

# Requested behavior

Opt-in player crash reports, Twitch and YouTube streamer alerts, Discord Rich Presence and discoverability. Explore in-game friends, central service costs and ethical monetization.

# Decision record

- Record requests in related issues for design review. Immediate implementation was rejected because the user is still exploring architecture and monetization. Issue intake was chosen to preserve the requirements without selecting a service architecture.
- Check that both issue discussions contain the requested scope and identify open decisions.

# Specification alignment

Existing owners include docs/specs/debug-logging/bug-report-discord-mirror.md and docs/specs/website/website.md. No implementation or deployment was performed.

# Exact implementation changes

## File: `docs/issues/capability/20261224-connect-mimita-friends-game-presence-and-opt-in--issue-c658bdbc80f1.md`

Lines 14-18. No prior text in this appended section. Added verbatim

```text
## Agent suggestion

### 2026-12-27T02:11:55.941Z — codex-discord-planning

User requests in codex-discord-20261227:3 and :4 add Discord Rich Presence, discoverability, possible in-game friends, and exploration of centralized storage efficiency and ethical monetization. User also wants opt-in role streamer notifications for both Twitch and YouTube (context :1 and :2). Reuse accepted website friendships where applicable; authenticated short-lived gameplay presence needs separate design. Keep streamer registration voluntary and assess YouTube live detection and quotas. Discord server discovery and game activity recognition are distinct. No central architecture or monetization choice has been approved.
```

## File: `docs/issues/feature/20261220-in-game-bug-reports-to-mimita-support-and-discor-issue-109f3f65aecd.md`

Lines 114-118. No prior text in this appended section. Added verbatim

```text
## Agent suggestion

### 2026-12-27T02:11:55.505Z — codex-discord-planning

User clarified in codex-discord-20261227:2 that automatic crash reports should cover all players who opt in. Extend the existing manual support workflow only after checking the analytics consent and website Discord mirror owners. Recommend a separate explicit crash consent, sanitized bounded reports, server-held webhook, deduplication and rate limits. No automatic upload when disabled. This is design intake, no implementation verified.
```

# Validation

Issue suggestion commands succeeded. No build or live Discord configuration was performed.
