# Automatic release staging and website notifications

- Session: codex-update-social
- Issues: issue-0bff776475f1, issue-c658bdbc80f1
- Context: ctx-fb98e9902e37
- Status: Local source changes and focused tests complete. Native build and production rollout remain unverified.

# Decision record

- Problem and evidence. The launcher checked the release feed every 500 ms and required acceptance to download. The published release pipeline built a launcher without uploading it. Friends already existed, but their list lacked activity labels and accounts lacked release subscriptions.
- Alternatives. Replacing a running executable risks lost work. Checking GitHub on every frame wastes requests. Publicly exposing activity or enabling pings by default would remove user control. Publishing a launcher without verifying its hash risks mismatched artifacts.
- Chosen option. Stage signed updates asynchronously, check at 15-minute intervals with jitter, and use the existing safe-restart gate. Publish the verified launcher with its hash in the signed manifest. Show website activity to accepted, unblocked friends and store opt-in release notices by channel. Decisions are recorded in the distribution and website specifications.
- Why. The current launcher, friendship tables and release publisher remain the owners of their respective behavior.
- Falsifiable check. A signed newer build stages while a game runs, never restarts during unsafe work, and activates on a safe restart. A published release has the signed launcher hash, and two accounts cannot read or acknowledge each other's subscriptions.

# Evidence

- Python release pipeline and production integration/provisioning tests: 34 passed.
- Website friend visibility and release notification tests against in-memory PostgreSQL: 3 passed.
- Website production build passed.
- Full website test suite failed across database, authentication and VIP tests; the cause was not established in this session.
- Launcher build request build-request-8ae0ba26814a was approved, but the root dev-loop control endpoint was unreachable. Stop/ensure recovery failed. No new launcher artifact or Windows runtime proof was produced.
- Production signing trust is empty. No public push, deployment, database migration, Discord delivery or real-client update was performed.
- Game presence, Discord account linking and individual Discord pings remain open under issue-c658bdbc80f1. Website activity reflects recent authenticated website use only.
