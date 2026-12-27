# Bug report Discord mirror

Decision log (2026-12-27, user request): Mirror MiMITA bug reports and download failures to Discord without accumulating a separate database of automatic reports. Keep webhook credentials on the website server. A direct client webhook would expose credentials.

## Contract

R-BUG-MIRROR-01: The launcher submits a bounded failure category when a download fails. The website accepts rate-limited reports and forwards them to the configured Discord webhook without storing report bodies. Existing website bug feedback is mirrored after its normal save. Delivery is best effort and must not block gameplay or installation. Disable mentions in forwarded messages. Never include download URLs, credentials or local paths.

Proof: a configured webhook receives one report per accepted submission; invalid requests and rate limits prevent forwarding. A missing webhook or failed delivery leaves the original workflow usable. Observe delivery failures in server logs without secrets. Offline clients cannot deliver until connectivity returns; no persistent retry is promised.
