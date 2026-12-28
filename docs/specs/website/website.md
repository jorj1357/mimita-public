2026 10 17 1206 jorj todo database  make stotnger
and vps storage
do we have  database backups hmmmm not sure 
but need dat 

mimita website stuff

it should look like  raw html, old newgrounds, slightly misplaced elements, slightly rotated, no rounded corners, etc

needs expansioon 9 3 2026 

2026 10 06 1706 jorj - 

from  like 2026 10 01 ? in the googel doc
https://docs.google.com/document/d/1uTxOkciwKHtSzBm4rKxxMqMshNGttK9TOk8ju3uBu-E/edit?tab=t.u6dgxh4jbbox

but prob much earleir 

Generalized messaging function
Unlocks: Forum!!!!!, moderator messages u, user messages u, u message another, etc
 
Friends!!!!!
Friend request XYZ person boom 
Now we friends 
Ensure stat tracking works
Kills, deaths, friends with this person, etc
Banner replies or reactions
Just press a button to leave a happiness face react 
Uses the generalized message function!!!!
Requires: moderation, report, block/mute
User last online indicator!!!!!
Requires: 
a generalized way to 1. Get what data we already send, adn 2. Just add more data onto that currenlty working data send. For ingame and on website 
Track how mant people join and fmro what source and how much people join per dau also
In admin dashboard 


2026 10 19 1712 
like what to do about 
ithink matbe this has vps
VPS vultr stuff in it? 
cuz 
whats the  deal hmm
saving
200 accounts data
seems fine

savings 200m account data
seems more difficult
so we nee more storage
and stuf as time goes on 
guhhhhughughughg 
AND FORUms C:\mimita-v9\docs\specs\website\website-forums.md
## MiMITA Wiki: automatic public documentation

Decision, 2026-12-17, user context `ctx-6c5c797d1f71`. Add a searchable wiki
under `/wiki` and `/wiki/<slug>` on the existing website. Generate reference
content from maintained game metadata so new public commands can appear
without manually writing a page for each one. Use the existing React Router,
Markdown rendering, Express API and website styling where practical.

### Pages and navigation

- `/wiki` shows categories, search and links to getting started.
- `/wiki/commands` lists public commands by category.
- `/wiki/commands/<command>` shows the name, description, usage, aliases and
  permissions when those fields are available.
- Add links to guides for game modes, editors and Lua. Keep explanatory guides
  in reviewed Markdown files and link them to generated reference pages.
- Support direct links, browser refresh and a useful 404 for unknown pages.
  Include a sidebar, page titles, related links and copyable command examples.

### Generation

1. Inspect the existing terminal command registration metadata
   (`Terminal::registerCommand` in `src/`) and identify the public fields.
   Prefer exporting from the registered command metadata where feasible.
   Static parsing of C++ source is fragile, so do not assume every registration
   is a literal. Record any commands unavailable in the export.
2. Define a versioned JSON export with stable command IDs, name, description,
   usage, category, aliases, permission and public visibility. Missing optional
   fields remain absent. Require explicit public visibility and exclude
   internal, debug-only and privileged commands by default. Never export
   handler code, credentials or private configuration.
3. Generate a deterministic public manifest from a pinned game version.
   Store the version or commit identity with it. Validate unique IDs, valid
   slugs and required fields. Fail generation on duplicates or invalid public
   entries. Sort consistently so changes are reviewable.
4. Wire generation and validation into the website release workflow. Serve
   the validated manifest with the website. Keep the last valid published
   version if generation fails and report the failure. Do not require a
   running game server to serve wiki pages.
5. Render pages and search from the same manifest. Adding or changing a public
   command and regenerating must update the index and detail page together.
   Removed commands should have an explicit redirect when renamed or return
   404 when removed. Keep guide text separate from generated content.

### Acceptance

- A public command added to the source appears in the generated manifest,
  search, category list and its own URL after regeneration.
- A changed usage string appears consistently in the list and detail page.
- Internal and privileged entries are absent from the public output.
- Repeated generation on identical input produces identical output.
- Duplicate IDs, invalid slugs and missing required fields fail validation.
- Opening and refreshing a nested wiki URL works through the website's
  production routing configuration. Unknown pages show 404 content.
- Test generation, visibility filtering, search, routes and the website build.
  Verify the deployed route separately if a release is performed.

### Scope and open decisions

This section specifies future work. The exporter, wiki routes and publication
pipeline still need implementation and verification. Start with commands,
then add other public reference domains only after identifying their owners.
Choose the export mechanism after inspecting command registration and the
existing release pipeline. Community editing and page history are outside the
initial scope.

## Friend activity and release notifications

Decision, 2026-12-24, context ctx-fb98e9902e37. Reuse accepted friendships
and show recent website activity in the friends list. A recent authenticated
request is evidence of website activity only. Do not label it as gameplay
presence. Refresh while the friends page is visible and keep friend activity
private to authorized views. The existing last_seen_at field is throttled.

The requested game presence, Discord account linking and per-user release
notification subscriptions require a separate authenticated presence and
notification design. Discord release announcements already use a server-side
webhook and optional role mention. Proposed notifications should link to the
verified published build and honor channel-specific opt-in. Never expose
Discord credentials or accept a client-supplied identity as proof of presence.

R-FRIEND-ACTIVITY-01 requires accepted friends to see an activity label based
on the server's last_seen_at value. Missing or expired activity is shown as
offline. The acceptance check covers fresh, old and missing timestamps and
ensures pending requests do not expose activity.

### R-RELEASE-NOTIFY-01

Website accounts may opt into in-site Stable and Unstable release notices
independently. Both default off. Fetch published releases from the fixed public
MiMITA GitHub repository. Ignore drafts and mismatched tags. Store the last
acknowledged build per user and channel. Show a link to the published release
and allow dismissal. A failed feed request leaves preferences and read state
unchanged. Discord role announcements remain a separate server-side transport.

Good events are a saved preference and an acknowledged matching release.
Bad outcomes include notices for disabled channels or drafts, repeated notices
after acknowledgment, and a client changing another user's preferences.
Check with two users, both channels, feed failure and repeat acknowledgment.
This phase provides website notices. Discord account linking, direct Discord
pings, and authenticated in-game presence remain tracked in
issue-c658bdbc80f1. Decision, 2026-12-24, context ctx-fb98e9902e37.

## Authenticated social presence, links and counts

Decision, 2026-12-28, issue-d93a6284563b, agent impl-d93a628456. Add
`/api/social` owned by `website/server/social.js`: authenticated Discord account
linking (PKCE code exchange performed server-side with encrypted refresh-token
storage, no secrets in logs), explicit unlink/revoke, presence heartbeat/leave
leases (15 s heartbeat, 45 s server-clock TTL), and presence counts. MiMITA
friendships remain authoritative in `friendships`/`blocks`; website
`last_seen_at` remains website activity only and is not gameplay presence.
`GET /api/social/counts` returns distinct fresh non-invisible identity counts
and `as_of_utc`; `GET /api/social/friends/presence` adds gameplay state/join
availability only for accepted, non-blocked friends. Private/invisible/blocked
and pending users never appear as online or playing. Short-lived opaque join
references are stored hashed and revalidated at join time by the existing
coordinator/server admission path. Pre-existing streaming music and presence
rules remain unchanged.
