# Discord social integration specification

- Session work-881b547dd839
- Scope specification and SDK prerequisites

## Decision record

The user requests Discord status, Join Game and friends. A separate join
transport would duplicate existing admission logic, and copying Discord's
friend graph would add unnecessary storage and privacy obligations. The spec
uses the existing join queue and authorized SDK relationships instead.
The check is that an authorized invite reaches the same server-confirmed
playable state and revoked authorization clears the friend view.

## Evidence

- Added `docs/specs/social/discord-integration.md` for `issue-c658bdbc80f1`.
- User context `ctx-ff9f5242c8b0`. Official SDK download and app ID are pending.
- No implementation or live Discord proof is claimed.
