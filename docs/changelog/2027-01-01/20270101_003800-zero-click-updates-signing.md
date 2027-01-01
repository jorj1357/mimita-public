# Zero-click updates and Windows signing

- Session ID: updater-flow-20270101
- Owner: updater-flow
- Issue: issue-0bff776475f1
- Status: PARTIAL
- Date: 2027-01-01 UTC
- Branch: codex/creative-studio
- Rule: R-UPDATE-AUTO-01

## Decision record

- Problem and observed evidence: The user wants authorized Unstable pushes to
  reach opted-in players automatically and Windows-signed releases. The
  production launcher trust map was empty and the publisher did not sign
  Windows artifacts.
- Options considered: Manual publishing and restart were rejected because
  they require clicks. Trusting a key supplied beside the launcher was
  rejected because it lets an attacker replace the trust root.
- Chosen option: Use the existing verified push queue and release builder,
  embed a reviewed public key, and sign Windows artifacts before hashing.
- Why this option: It preserves existing release admission and rollback
  controls and keeps Windows signing separate from manifest authentication.
- Falsifiable check: A signed release with a matching embedded key installs
  and restarts at a safe menu; a mismatched key or failed Windows signature
  aborts publication. Editing and active play defer restart.
- Specification: docs/specs/distribution/distribution.md, Zero-click Unstable
  releases and Windows signing.

## Evidence

- Game DLL generation 1780 includes the changed updater UI header. Attempt
  game-dll-20270101T002437831903Z-a74725; postmortem in
  .dev/build-timings/game-dll-20270101T002437831903Z-a74725.json.
- Launcher build-request-3b987517604f succeeded. Artifact and build identity
  are in .dev/launcher-builds/2027-01-01T00-31-16.638Z/. The executable
  contains the new key ID.
- Production integration tests passed 9/9, Windows signing tests 3/3 and
  provisioning tests 4/4. Signing tests use mocked tools.
- Azure Basic account mimita-signing was created in East US. The signed-in
  user was assigned Identity Verifier on that account with authorization.
- The private key is outside the repository with restricted access. Only the
  public key was added to source.

## Remaining proof

- Complete Microsoft identity validation and create a Public Trust profile.
- Configure an authorized publisher identity and signing tools, webhook,
  GitHub release credentials and publisher service.
- Publish an authorized commit and prove real Windows signatures and two
  verified releases with safe automatic restart. No public release was made.
