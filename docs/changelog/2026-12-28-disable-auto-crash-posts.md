# Task

- Owner: crash-summary-disable
- Issue: issue-99d779b91335
- Status: local website change verified, deployment pending

# Changes

- Reject legacy crash_detected events at the website receiver.
- Preserve page visits, local crash diagnostics and Discord social integration.
- Update R-ANALYTICS-PRIVACY-01 and test the HTTP receiver with a configured webhook.

# Decision record

Problem and evidence. The receiver forwards crash summaries to Discord immediately. The user requested disabling automatic posts.

- Disabling only the client was rejected because older clients would still send posts.
- Removing local crash diagnostics was rejected because they remain useful for support.

Chosen option. Reject crash events at the website receiver, with HTTP 202 for legacy uploads.

Why this option. The receiver controls webhook delivery for all client versions. The existing webhook helper remains for bootstrap compatibility.

Falsifiable check. Submit crash-only and mixed batches with a webhook configured. Verify zero outbound requests and no crash storage while page visits still work.

The decision is recorded in docs/specs/website/analytics-privacy.md.

# Validation

- The focused HTTP test passed with a mocked database and network.
- No website deployment or live Discord verification was performed.
