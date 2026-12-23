# Host Public creation room handoff

## Request

User context `ctx-4948d11abb79` asks for Host Public on a creation to
register a room-code server listed in the Community Server Browser, allowing
other people to join the creation the host made.

## Existing work

Start with `issue-9c242c68ef4b` and
`docs/issues/feature/20261222-host-selected-creation-as-a-public-server-issue-9c242c68ef4b.md`.
The issue is done. Its recorded run `20261222_064346`, generation 1489,
registered a room and joined with a second local client through the public
browser using ICE. The second client applied the creation map snapshot.
Cross-machine and human visual acceptance were not recorded.

The current contract is in
`docs/specs/world-projects/world-projects.md` under Host Public. The normal
room registration and join contracts live in `docs/specs/networking/networking.md`.
Inspect the current implementation and evidence before deciding whether a
new gap exists. Preserve the previous proof and avoid a duplicate issue.

## Investigation and implementation

1. Read the cold issue brief and current specs. Trace the creation selection,
   public session launch, registration, room-code display, browser listing,
   join and authoritative project snapshot through their existing owners.
2. Compare the current path with the user's requested experience. Record
   exact owners, observed events, missing evidence, risks and acceptance in
   the issue. Distinguish public registration from a visible browser row.
3. Verify on a pinned run with a selected creation and a second client. Record
   the published code, browser entry, join, and matching project/map and script
   revisions. Preserve unrelated sessions and use the root dev-loop.
4. If a gap is confirmed, update the relevant spec first for any cross-owner
   change and implement the smallest fix through the existing owners. Follow
   the build-note and approval gates, then repeat the live proof. Report
   cross-machine and human review separately.

## Acceptance

Host Public publishes a usable room code and the selected creation appears
in the Community Server Browser. Another client can join that entry or code
and loads the host's selected project. Failed registration is visible and
cannot be mistaken for a public room. Play Local remains local. Leaving the
hosted session releases the room through the existing lifecycle.

Implementation and issue/spec updates belong to the assigned investigating
agent. The handoff author owns this document and its changelog.

## Investigation outcome

The agent traced the existing public registration, browser list and join
owners. The issue contains the source paths and the earlier two-client result.
No defect was confirmed, so no game code changed.

An isolated generation-1489 run `20261222_162007` started and stopped cleanly.
The computer-use window list could not see the isolated window, preventing a
fresh visible browser-row and join check. The previous run journals have been
pruned. Cross-machine joining and human visual acceptance remain unverified.
