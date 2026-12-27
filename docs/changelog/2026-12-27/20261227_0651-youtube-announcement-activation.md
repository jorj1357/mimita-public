# YouTube announcement activation

- Session ID: session-adb9dd3ca220
- Owner: codex-youtube-activation
- Status: blocked before deployment
- User context: ctx-ab9a176c2d90

# External setup

Created the MiMITA YouTube webhook in #content-announcements and a dedicated
Google Cloud project under the available ravgrowth.com organization. Enabled
YouTube Data API v3 and restricted the new API key to that API and the VPS
address. Transferred credentials over SSH into root-only temporary files.
No credential values are recorded here.

The VPS returned HTTP 200 for the YouTube uploads playlist with 50 items,
including title, thumbnail and publication time. The Discord webhook returned
HTTP 200 and matched the intended channel. No Discord message was sent.

# Deployment blocker

The VPS had 3070054400 bytes free at 06:50 UTC, below the documented 5 GiB
deployment reserve. The active API still runs from the legacy monorepo and
the isolated website release path is not established. The checkout-to-legacy
diff includes thousands of non-website paths. The deployment issue
issue-260667351e04 records this evidence.

The journal used 2.2G and the rotated syslog used 878599478 bytes. A one-hour
journal count included 48083 coturn and 6122 SSH entries. The cause of the
volume remains unverified. No logs were removed and no service was restarted.

# Decision record

The custom worker remains disabled until a reviewed website-only release can
be activated with adequate disk space. An ad hoc patch to the live monorepo
would violate the release contract. Once the reserve and release path are
ready, configure the existing credentials privately, disable the Carl-bot
YouTube feed, enable the worker and verify a real upload. Retain the existing
Carl-bot notification until that cutover.
