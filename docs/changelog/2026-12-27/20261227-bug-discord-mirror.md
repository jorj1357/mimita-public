# Discord bug report mirror

- Rule: R-BUG-MIRROR-01
- Status: source implemented; deployment and live delivery unverified.

## Decision record
Download failures previously displayed a local error. Website feedback was stored in the database. A client-embedded webhook was rejected because it exposes credentials. A separate report database was rejected because the request asks to avoid accumulating reports. The website forwards bounded categories using a server environment webhook, with existing website feedback mirrored after saving. See [spec](../../specs/debug-logging/bug-report-discord-mirror.md). This can be falsified by submitting an accepted category with a configured webhook and checking for one Discord message and no report database insert.

## Evidence
Node syntax checks passed for the server and mirror module. Launcher compilation and actual Discord delivery remain unverified. Automatic download reports contain only the failure category. Other game bug producers and verification/extraction failure wiring remain open.
