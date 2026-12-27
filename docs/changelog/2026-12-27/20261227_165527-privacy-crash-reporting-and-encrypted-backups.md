# Privacy, crash reporting and encrypted backups

# Task
- Session ID: session-180cb76c5158
- Owner: codex-privacy-ops
- Issue: issue-6ed35f7f4d87
- Status: partial
- Branch: codex/creative-studio

# Decision record

## Change: Minimal analytics and private crash reports
- Problem and observed evidence: The database held 398122 weapon events. The user requested account creation, page visits and opted-in crash reports only.
- Options considered: Keeping identifiers and filtering the dashboard was rejected because unnecessary data would still be collected. The chosen option filters at both client and API owners.
- Why this option: It limits collection even for older clients and discloses the Discord destination before consent.
- Falsifiable check: Paused events create no analytics rows. An opted-in crash reaches the private channel without identifiers once the website release is active.
- Rollback: Revert only the scoped privacy changes after review.

## Change: Encrypted backups
- Problem and observed evidence: The old scheduled schema export did not contain account rows.
- Options considered: Uploading unencrypted dumps was rejected because unencrypted archives expose account data. Verified encrypted archives were chosen.
- Why this option: The Drive account is checked and each upload is downloaded and compared before success.
- Falsifiable check: A recent success marker and a byte-identical decrypted archive exist on the verified Drive account.
- Rollback: Disable the new timer and preserve the archives and encryption keys.

## Change: Coturn logging
- Problem and observed evidence: Archived syslog was dominated by Coturn entries.
- Options considered: Stopping the relay was rejected because stopping it would interrupt multiplayer. Quiet logging was chosen.
- Why this option: It preserves relay functionality and retains a root-only configuration rollback.
- Falsifiable check: After a drained restart, Coturn listens on 3478 and routine peer messages cease.
- Rollback: Restore the exact root-only configuration backup and restart after draining relays.

# Evidence and limits
- DLL generation 1649 published successfully. Postmortem .dev/build-timings/game-dll-20261227T165218610497Z-b79569.json, 33.832 seconds, 2 compiled. This proves compilation only.
- Website focused crash tests (3) and frontend build passed. Python storage/backup tests (12) passed. Full live crash delivery and gameplay acceptance remain unverified.
- Private #crash-reports and its webhook were created. Moderator permission and denial for @everyone were checked. The user must enter the webhook through the hidden prompt in deploy/configure-crash-webhook.py. Computer-use policy blocked launching a terminal for automated entry. The credential is not staged or active.
- The encrypted database backup was uploaded to the verified contact@ravgrowth.com Drive account and compared byte for byte after decryption. The daily timer is enabled. Recovery keys are in Windows Credential Manager and the VPS rclone configuration. An independent offline copy and an isolated restore rehearsal remain outstanding. No retention deletion was enabled.
- Coturn's quiet configuration was staged using commit 8c057a72548c00d0e3204a48ff9ec932d5a49a92. Restart was skipped while relay sockets were present. Archived mixed syslog entries for Coturn were removed while preserving unrelated entries. Active mixed logs and the legacy monorepo were preserved.
- The website privacy changes are local. The legacy live checkout cannot be updated through the current website release preflight. The documented isolated runtime activation and rollback procedure remains to be implemented and validated. No game source was transferred.
- No live database rows were deleted. Historical analytics retention remains a separate decision.

# Specification alignment
- docs/specs/website/analytics-privacy.md
- docs/specs/website/database-backups.md
- docs/specs/website/vps-storage.md
- docs/operations/website-agent-deployment.md

# Changed files

| File | Scope |
| --- | --- |
| `src/analytics/analytics-config.cpp` | Exact changes below |
| `src/analytics/analytics-consent.cpp` | Exact changes below |
| `src/analytics/analytics-events-impl.cpp` | Exact changes below |
| `src/analytics/analytics-events.cpp` | Exact changes below |
| `src/analytics/analytics-manager.cpp` | Exact changes below |
| `src/debug/crash-handler.cpp` | Exact changes below |
| `website/server/analytics.js` | Exact changes below |
| `website/server/gameAnalytics.js` | Exact changes below |
| `website/server/crash-discord.js` | Exact changes below |
| `website/server/crash-discord.test.js` | Exact changes below |
| `website/server/rateLimit.js` | Exact changes below |
| `website/server/server.js` | Exact changes below |
| `website/src/components/Layout.jsx` | Exact changes below |
| `deploy/configure-mimita-backup.py` | Exact changes below |
| `deploy/test_configure_mimita_backup.py` | Exact changes below |
| `deploy/mimita-database-backup.sh` | Exact changes below |
| `deploy/configure-crash-webhook.py` | Exact changes below |
| `deploy/vps_storage_config.py` | Exact changes below |
| `deploy/test_vps_storage_config.py` | Exact changes below |
| `docs/specs/website/analytics-privacy.md` | Exact changes below |
| `docs/specs/website/database-backups.md` | Exact changes below |
| `docs/specs/website/vps-storage.md` | Exact changes below |
| `docs/operations/website-operations.md` | Exact changes below |

# Exact implementation changes
The entries below quote changed lines from the starting revision and current files. The shared server file includes only this session's edited declaration. Other agents' changes are excluded.


## File: `src/analytics/analytics-config.cpp`

No prior text at line 1.

After, lines 1
````text
// Owner rule R-ANALYTICS-PRIVACY-01
````

Before, lines 33
````text
        readValue(root, "consent_shown", config.consentShown);
````

After, lines 34
````text
        readValue(root, "crash_discord_consent_shown", config.consentShown);
````

No prior text at line 62.

After, lines 63
````text
    root["crash_discord_consent_shown"] = config.consentShown;
````


## File: `src/analytics/analytics-consent.cpp`

No prior text at line 1.

After, lines 1
````text
// Owner rule R-ANALYTICS-PRIVACY-01
````

Before, lines 26
````text
    line("Help improve Mimita by anonymously sending crash reports and gameplay analytics.", 560.0f, 380.0f);
````

After, lines 27
````text
    line("Optionally send minimal crash summaries to the MiMITA Discord.", 560.0f, 380.0f);
````


## File: `src/analytics/analytics-events-impl.cpp`

No prior text at line 1.

After, lines 1
````text
// Owner rule R-ANALYTICS-PRIVACY-01
````

No prior text at line 7.

After, lines 8
````text
#include <cstdint>
````

No prior text at line 10.

After, lines 12
````text
#include <fstream>
````

Before, lines 26-35
````text
    return buf;
}

std::string isoNow()
{
    std::time_t t = std::time(nullptr);
    std::tm tm{};
    gmtime_s(&tm, &t);
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
````

Removed.

Before, lines 66
````text
void AnalyticsManager::track(const std::string& eventName, const json& properties)
````

After, lines 59
````text
void AnalyticsManager::track(const std::string& eventName, const json&)
````

Before, lines 71-85
````text
    json event;
    event["event_name"] = eventName;
    event["event_category"] = AnalyticsEvents::categoryFor(eventName);
    event["anonymous_id"] = mConfig.anonymousId;
    event["session_id"] = mSessionId;
    event["client_event_id"] =
        mSessionId + "-" + std::to_string(++mEventCounter);
    event["username"] = mUsername;
    event["app_version"] = MIMITA_VERSION_STRING;
    event["occurred_at"] = isoNow();
    event["properties"] = properties.is_object() ? properties : json::object();
    if (!mAccountId.empty())
        event["account_id"] = mAccountId;

    mUploader.enqueue(event);
````

After, lines 64-77
````text
    // Crash summaries intentionally omit player and session identifiers.
    if (eventName == "crash_detected") {
        std::uint32_t code = 0;
        std::ifstream marker("config/analytics-crash-code.bin", std::ios::binary);
        marker.read(reinterpret_cast<char*>(&code), sizeof(code));
        json details = {{"reason", "previous_run_unclean_shutdown"}};
        if (marker.gcount() == sizeof(code) && code != 0)
            details["exception_code"] = code;
        mUploader.enqueue({
            {"event_name", eventName},
            {"app_version", MIMITA_VERSION_STRING},
            {"properties", details}
        });
    }
````

Before, lines 156-163
````text
    json body;
    body["anonymous_id"] = mConfig.anonymousId;
    body["username"] = mUsername;
    body["analytics_enabled"] = mConfig.analyticsEnabled;
    body["permanently_disabled"] = mConfig.permanentlyDisabled;
    if (!mAccountId.empty())
        body["account_id"] = mAccountId;
    AnalyticsUploader::postJson(mConfig.consentEndpoint, body);
````

After, lines 148
````text
    // Consent is stored locally. No identifier or consent event is uploaded.
````


## File: `src/analytics/analytics-events.cpp`

No prior text at line 1.

After, lines 1
````text
// Owner rule R-ANALYTICS-PRIVACY-01
````

Before, lines 10-31
````text
constexpr std::array<EventCategory, 23> kEvents{{
    {"account_created", "account"},
    {"login", "account"},
    {"logout", "account"},
    {"failed_login", "errors"},
    {"session_start", "gameplay"},
    {"session_end", "gameplay"},
    {"session_duration", "gameplay"},
    {"jump", "movement"},
    {"dash", "movement"},
    {"air_jump", "movement"},
    {"wall_jump", "movement"},
    {"map_loaded", "engagement"},
    {"map_completed", "engagement"},
    {"weapon_used", "engagement"},
    {"settings_opened", "ui"},
    {"outfit_editor_opened", "ui"},
    {"replay_viewed", "ui"},
    {"first_launch", "retention"},
    {"day_1_return", "retention"},
    {"day_7_return", "retention"},
    {"day_30_return", "retention"},
````

After, lines 11
````text
constexpr std::array<EventCategory, 1> kEvents{{
````

Before, lines 33
````text
    {"disconnect", "errors"}
````

Removed.


## File: `src/analytics/analytics-manager.cpp`

No prior text at line 1.

After, lines 1
````text
// Owner rule R-ANALYTICS-PRIVACY-01
````

No prior text at line 134.

After, lines 135-137
````text
    // Do not reuse a code from an earlier launch or an opted-out player.
    std::error_code markerError;
    std::filesystem::remove("config/analytics-crash-code.bin", markerError);
````


## File: `src/debug/crash-handler.cpp`

No prior text at line 12.

After, lines 12
````text
// Owner rule R-ANALYTICS-PRIVACY-01
````

No prior text at line 829.

After, lines 830-837
````text
    // Best effort, local only. The next launch can report this code after consent.
    HANDLE codeFile = CreateFileA("config\\analytics-crash-code.bin", GENERIC_WRITE,
        0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (codeFile != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(codeFile, &code, sizeof(code), &written, nullptr);
        CloseHandle(codeFile);
    }
````


## File: `website/server/analytics.js`

Before, lines 104
````text
export async function trackEvent(eventName, data = {}) {
````

After, lines 104-106
````text
// Owner rule R-ANALYTICS-PRIVACY-01
export async function trackEvent(eventName) {
    if (eventName !== "account_created" && eventName !== "page_visit") return
````

Before, lines 111-117
````text
            [
                eventName,
                JSON.stringify(data.event_data || {}),
                data.user_id || null,
                data.ip_address || null,
                data.page_url || null
            ]
````

After, lines 113
````text
            [eventName, "{}", null, null, null]
````


## File: `website/server/gameAnalytics.js`

No prior text at line 6.

After, lines 6
````text
import { sendCrashToDiscord } from "./crash-discord.js"
````

No prior text at line 14.

After, lines 15
````text
// Owner rule R-ANALYTICS-PRIVACY-01
````

Before, lines 15-37
````text
    ["account_created", "account"],
    ["login", "account"],
    ["logout", "account"],
    ["failed_login", "errors"],
    ["session_start", "gameplay"],
    ["session_end", "gameplay"],
    ["session_duration", "gameplay"],
    ["jump", "movement"],
    ["dash", "movement"],
    ["air_jump", "movement"],
    ["wall_jump", "movement"],
    ["map_loaded", "engagement"],
    ["map_completed", "engagement"],
    ["weapon_used", "engagement"],
    ["settings_opened", "ui"],
    ["outfit_editor_opened", "ui"],
    ["replay_viewed", "ui"],
    ["first_launch", "retention"],
    ["day_1_return", "retention"],
    ["day_7_return", "retention"],
    ["day_30_return", "retention"],
    ["crash_detected", "errors"],
    ["disconnect", "errors"],
````

Removed.

Before, lines 39-58
````text
    ["page_view", "engagement"],
    ["download", "conversion"],
    ["game_open", "gameplay"],
    ["feedback_submit", "engagement"],
    ["donation", "conversion"],
    ["replay_save", "engagement"],
    ["replay_share", "social"],
    ["friend_request", "social"],
    ["discord_join", "social"]
])

const BLOCKED_KEYS = new Set([
    "password",
    "pass",
    "token",
    "session",
    "cookie",
    "chat",
    "message",
    "text"
````

After, lines 18
````text
    ["crash_detected", "errors"]
````

Before, lines 86-137
````text
function sanitizeProperties(value, depth = 0) {
    if (!value || typeof value !== "object" || Array.isArray(value) || depth > 2) {
        return {}
    }

    const out = {}
    for (const [rawKey, rawValue] of Object.entries(value)) {
        const key = cleanText(rawKey, 48)
        if (!key || BLOCKED_KEYS.has(key.toLowerCase())) continue

        if (rawValue === null || rawValue === undefined) {
            continue
        }
        if (typeof rawValue === "number" && Number.isFinite(rawValue)) {
            out[key] = rawValue
        }
        else if (typeof rawValue === "boolean") {
            out[key] = rawValue
        }
        else if (typeof rawValue === "string") {
            out[key] = cleanText(rawValue, 240)
        }
        else if (typeof rawValue === "object" && !Array.isArray(rawValue)) {
            out[key] = sanitizeProperties(rawValue, depth + 1)
        }
    }
    return out
}

function normalizeGameEvent(raw) {
    const eventName = cleanText(raw.event_name || raw.name, 80)
    if (!EVENT_CATALOG.has(eventName)) return null

    const data = {
        source: "game",
        category: cleanText(raw.event_category || EVENT_CATALOG.get(eventName), 48),
        anonymous_id: cleanText(raw.anonymous_id, 96),
        session_id: cleanText(raw.session_id, 96),
        client_event_id: cleanText(raw.client_event_id, 128),
        username: cleanText(raw.username, 64),
        app_version: cleanText(raw.app_version, 64),
        occurred_at: cleanText(raw.occurred_at, 64),
        ...sanitizeProperties(raw.properties || raw.event_data || {})
    }

    return {
        eventName,
        userId: cleanUserId(raw.account_id || raw.user_id),
        data
    }
}

````

Removed.

Before, lines 140-153
````text
        const rawEvents = Array.isArray(req.body.events)
            ? req.body.events
            : [req.body]
        const events = rawEvents.slice(0, 64)
            .map(normalizeGameEvent)
            .filter(Boolean)

        for (const event of events) {
            await trackEvent(event.eventName, {
                event_data: event.data,
                user_id: event.userId,
                ip_address: null,
                page_url: null
            })
````

After, lines 48-63
````text
        const rawEvents = Array.isArray(req.body?.events) ? req.body.events : [req.body]
        let accepted = 0
        let crashSent = false
        let deliveryFailure = false
        for (const raw of rawEvents.slice(0, 64)) {
            const name = raw && (raw.event_name || raw.name)
            if (!EVENT_CATALOG.has(name)) continue
            if (name === "page_visit") {
                await trackEvent("page_visit")
                accepted++
            } else if (name === "crash_detected" && !crashSent) {
                crashSent = true
                const result = await sendCrashToDiscord(raw)
                if (result === "delivered") accepted++
                else deliveryFailure = true
            }
````

Before, lines 155-160
````text

        res.status(202).json({
            success: true,
            accepted: events.length,
            rejected: rawEvents.length - events.length
        })
````

After, lines 65-68
````text
        if (deliveryFailure && accepted === 0) {
            return res.status(503).json({ success: false, accepted, rejected: rawEvents.length })
        }
        res.status(202).json({ success: true, accepted, rejected: rawEvents.length - accepted })
````

Before, lines 167-221
````text
router.post("/consent", analyticsConsentRateLimit, async (req, res, next) => {
    try {
        const anonymousId = cleanText(req.body.anonymous_id, 96)
        if (!anonymousId) {
            return res.status(400).json({
                success: false,
                message: "anonymous_id required"
            })
        }

        const enabled = req.body.analytics_enabled !== false
        const permanentlyDisabled = req.body.permanently_disabled === true
        const userId = cleanUserId(req.body.account_id || req.body.user_id)
        const username = cleanText(req.body.username, 64)

        await pool.query(
            `
            INSERT INTO analytics_consent (
                anonymous_id, user_id, username, analytics_enabled,
                permanently_disabled, source, updated_at
            )
            VALUES ($1, $2, $3, $4, $5, 'game', NOW())
            ON CONFLICT (anonymous_id)
            DO UPDATE SET
                user_id = COALESCE(EXCLUDED.user_id, analytics_consent.user_id),
                username = EXCLUDED.username,
                analytics_enabled = EXCLUDED.analytics_enabled,
                permanently_disabled = EXCLUDED.permanently_disabled,
                updated_at = NOW()
            `,
            [anonymousId, userId, username, enabled, permanentlyDisabled]
        )

        await pool.query(
            `
            INSERT INTO analytics_audit_log (action, user_id, anonymous_id, details)
            VALUES ('consent_updated', $1, $2, $3)
            `,
            [
                userId,
                anonymousId,
                JSON.stringify({
                    analytics_enabled: enabled,
                    permanently_disabled: permanentlyDisabled,
                    source: "game",
                    ip_hash: requestIpHash(req)
                })
            ]
        )

        res.json({ success: true })
    }
    catch (error) {
        next(error)
    }
````

After, lines 75-77
````text
// Older clients may still send consent updates. Do not store identifiers.
router.post("/consent", analyticsConsentRateLimit, (req, res) => {
    res.json({ success: true })
````


## File: `website/server/crash-discord.js`

No prior text at line 1.

After, lines 1-52
````text
// Owner rule R-ANALYTICS-PRIVACY-01
export function crashSummary(raw = {}) {
    const version = typeof raw.app_version === "string" &&
        /^[A-Za-z0-9][A-Za-z0-9._+-]{0,63}$/.test(raw.app_version)
        ? raw.app_version : "unknown"
    const code = raw.properties?.exception_code ?? raw.event_data?.exception_code
    return {
        version,
        reason: Number.isInteger(code) && code > 0 && code <= 0xffffffff
            ? "Unhandled Windows exception" : "Previous run ended uncleanly",
        exception: Number.isInteger(code) && code > 0 && code <= 0xffffffff
            ? `0x${code.toString(16).toUpperCase()}` : null
    }
}

export function createCrashReporter({ env = process.env, fetchImpl = fetch, now = Date.now } = {}) {
    let nextAllowed = 0
    return async raw => {
        let url
        try { url = new URL(env.MIMITA_CRASH_DISCORD_WEBHOOK_URL) } catch { return "unconfigured" }
        if (url.protocol !== "https:" || url.hostname !== "discord.com" || url.port ||
            url.username || url.password || !/^\/api(?:\/v\d+)?\/webhooks\/\d+\/[A-Za-z0-9._-]+$/.test(url.pathname)) {
            return "unconfigured"
        }
        const time = now()
        if (time < nextAllowed) return "rate_limited"
        nextAllowed = time + 30000
        const summary = crashSummary(raw)
        url.search = ""
        url.searchParams.set("wait", "true")
        try {
            const response = await fetchImpl(url.toString(), {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({
                    content: `MiMITA crash summary\nBuild: ${summary.version}\n${summary.reason}` +
                        (summary.exception ? `\nException: ${summary.exception}` : ""),
                    allowed_mentions: { parse: [] }
                }),
                signal: AbortSignal.timeout(5000)
            })
            if (response.ok) return "delivered"
            console.error("[CRASH DISCORD] delivery failed status=", response.status)
        } catch {
            console.error("[CRASH DISCORD] delivery failed")
        }
        nextAllowed = 0
        return "failed"
    }
}

export const sendCrashToDiscord = createCrashReporter()
````


## File: `website/server/crash-discord.test.js`

No prior text at line 1.

After, lines 1-37
````text
import test from "node:test"
import assert from "node:assert/strict"
import { crashSummary, createCrashReporter } from "./crash-discord.js"

const env = { MIMITA_CRASH_DISCORD_WEBHOOK_URL: "https://discord.com/api/webhooks/123/test-token" }

test("crash summaries contain only bounded diagnostic fields", () => {
    assert.deepEqual(crashSummary({ app_version: "1.2.3", username: "private",
        properties: { exception_code: 3221225477, path: "private" } }), {
        version: "1.2.3", reason: "Unhandled Windows exception", exception: "0xC0000005"
    })
    assert.deepEqual(crashSummary({ app_version: "@everyone\nsecret" }), {
        version: "unknown", reason: "Previous run ended uncleanly", exception: null
    })
})

test("Discord delivery excludes private fields and is rate limited", async () => {
    const calls = []
    const send = createCrashReporter({ env, now: () => 1000, fetchImpl: async (url, options) => {
        calls.push({ url, options })
        return { ok: true }
    } })
    assert.equal(await send({ app_version: "1.2", username: "private", session_id: "secret" }), "delivered")
    assert.equal(await send({}), "rate_limited")
    assert.equal(calls.length, 1)
    assert.match(calls[0].url, /wait=true/)
    assert.doesNotMatch(calls[0].options.body, /private|secret|session_id/)
    assert.deepEqual(JSON.parse(calls[0].options.body).allowed_mentions, { parse: [] })
})

test("unconfigured or non-Discord endpoints never receive data", async () => {
    let calls = 0
    const fetchImpl = async () => { calls++; return { ok: true } }
    assert.equal(await createCrashReporter({ env: {}, fetchImpl })({}), "unconfigured")
    assert.equal(await createCrashReporter({ env: { MIMITA_CRASH_DISCORD_WEBHOOK_URL: "https://example.com/" }, fetchImpl })({}), "unconfigured")
    assert.equal(calls, 0)
})
````


## File: `website/server/rateLimit.js`

Before, lines 9
````text
        name = "default"
````

After, lines 9-10
````text
        name = "default",
        persist = true
````

Before, lines 56
````text
        persistRateLimit(key, now, windowMs)
````

After, lines 57
````text
        if (persist) persistRateLimit(key, now, windowMs)
````


## File: `website/server/server.js`

Before, line 106
````text
const gameAnalyticsRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 120, name: "game_analytics" })
````
After, line 106
````text
const gameAnalyticsRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 120, name: "game_analytics", persist: false })
````


## File: `website/src/components/Layout.jsx`

Before, lines 16
````text
        credentials: "include",
````

After, lines 16
````text
        credentials: "omit",
````

Before, lines 19-20
````text
          event_name: "page_visit",
          event_data: { page_url: location.pathname }
````

After, lines 19
````text
          event_name: "page_visit"
````


## File: `deploy/configure-mimita-backup.py`

No prior text at line 1.

After, lines 1-92
````text
#!/usr/bin/env python3
"""Provision the MiMITA encrypted Drive remote from secrets on stdin."""
# Owner rule R-MIMITA-DB-BACKUP-01

import configparser
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tempfile
import urllib.request


def run(command, data=None):
    result = subprocess.run(command, input=data, capture_output=True, text=True,
                            timeout=60, check=False)
    if result.returncode:
        raise RuntimeError("command_failed")
    return result.stdout


def verify_drive():
    run(["rclone", "about", "gdrive:", "--json"])
    config = json.loads(run(["rclone", "config", "dump"]))
    token = json.loads(config["gdrive"]["token"])["access_token"]
    request = urllib.request.Request(
        "https://www.googleapis.com/drive/v3/about?fields=user(emailAddress)",
        headers={"Authorization": "Bearer " + token})
    with urllib.request.urlopen(request, timeout=15) as response:
        identity = json.load(response).get("user", {}).get("emailAddress", "")
    if identity.lower() != "contact@ravgrowth.com":
        raise RuntimeError("drive_identity_mismatch")


def provision(keys):
    if os.geteuid() != 0:
        raise RuntimeError("root_required")
    if set(keys) != {"password", "salt"} or any(
        not isinstance(value, str) or not re.fullmatch(r"[A-Za-z0-9_-]{40,64}", value)
        for value in keys.values()
    ):
        raise RuntimeError("invalid_keys")
    config_path = Path(run(["rclone", "config", "file"]).splitlines()[-1])
    info = config_path.lstat()
    if (not config_path.is_absolute() or not stat.S_ISREG(info.st_mode)
            or info.st_uid != 0 or stat.S_IMODE(info.st_mode) != 0o600):
        raise RuntimeError("unsafe_config_permissions")
    verify_drive()
    # Token refresh may update the file, so inspect it after verification.
    info = config_path.lstat()
    if (not stat.S_ISREG(info.st_mode) or info.st_uid != 0
            or stat.S_IMODE(info.st_mode) != 0o600):
        raise RuntimeError("unsafe_config_permissions")
    original = config_path.read_bytes()
    parser = configparser.ConfigParser(interpolation=None)
    parser.read_string(original.decode("utf-8"))
    if "gdrive" not in parser or "gdrive-crypt" in parser:
        raise RuntimeError("remote_missing_or_already_present")
    obscured = {name: run(["rclone", "obscure", "-"], value + "\n").strip()
                for name, value in keys.items()}
    if any(not re.fullmatch(r"[A-Za-z0-9_-]+", value) for value in obscured.values()):
        raise RuntimeError("obscure_failed")
    addition = ("\n[gdrive-crypt]\ntype = crypt\nremote = gdrive:mimita-encrypted-backups\n"
                "filename_encryption = standard\ndirectory_name_encryption = true\n"
                f"password = {obscured['password']}\npassword2 = {obscured['salt']}\n")
    fd, temporary = tempfile.mkstemp(prefix=".mimita-rclone-", dir=config_path.parent)
    try:
        with os.fdopen(fd, "wb") as stream:
            stream.write(original + addition.encode("utf-8"))
            stream.flush()
            os.fsync(stream.fileno())
        os.chmod(temporary, 0o600)
        current = config_path.lstat()
        if (current.st_dev, current.st_ino, current.st_mtime_ns, current.st_size) != (
                info.st_dev, info.st_ino, info.st_mtime_ns, info.st_size):
            raise RuntimeError("config_changed")
        os.replace(temporary, config_path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


if __name__ == "__main__":
    try:
        provision(json.load(sys.stdin))
        print("encrypted_remote_configured")
    except Exception as error:
        print("backup_configuration_failed", type(error).__name__, file=sys.stderr)
        sys.exit(1)
````


## File: `deploy/test_configure_mimita_backup.py`

No prior text at line 1.

After, lines 1-32
````text
import importlib.util
import io
import json
from pathlib import Path
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location(
    "configure_backup", Path(__file__).with_name("configure-mimita-backup.py"))
backup = importlib.util.module_from_spec(spec)
spec.loader.exec_module(backup)


class DriveIdentityTests(unittest.TestCase):
    def test_expected_account_is_accepted(self):
        config = json.dumps({"gdrive": {"token": json.dumps({"access_token": "test"})}})
        response = io.BytesIO(b'{"user":{"emailAddress":"contact@ravgrowth.com"}}')
        with patch.object(backup, "run", side_effect=["{}", config]), \
             patch.object(backup.urllib.request, "urlopen", return_value=response):
            backup.verify_drive()

    def test_wrong_account_is_rejected(self):
        config = json.dumps({"gdrive": {"token": json.dumps({"access_token": "test"})}})
        response = io.BytesIO(b'{"user":{"emailAddress":"other@example.com"}}')
        with patch.object(backup, "run", side_effect=["{}", config]), \
             patch.object(backup.urllib.request, "urlopen", return_value=response):
            with self.assertRaisesRegex(RuntimeError, "drive_identity_mismatch"):
                backup.verify_drive()


if __name__ == "__main__":
    unittest.main()
````


## File: `deploy/mimita-database-backup.sh`

No prior text at line 2.

After, lines 2
````text
# Owner rule R-MIMITA-DB-BACKUP-01
````

Before, lines 42
````text
rclone config userinfo gdrive: 2>/dev/null | grep -Fq 'contact@ravgrowth.com' || fail drive_account_unverified
````

After, lines 43-59
````text
# Refresh the OAuth token, then check the Drive account without printing it.
rclone about gdrive: --json >/dev/null 2>&1 || fail drive_refresh_failed
rclone config dump | node -e '
  let input = "";
  process.stdin.setEncoding("utf8");
  process.stdin.on("data", chunk => input += chunk);
  process.stdin.on("end", async () => {
    try {
      const token = JSON.parse(JSON.parse(input).gdrive.token).access_token;
      const response = await fetch("https://www.googleapis.com/drive/v3/about?fields=user(emailAddress)", {
        headers: { Authorization: "Bearer " + token }, signal: AbortSignal.timeout(15000)
      });
      const data = await response.json();
      process.exit(response.ok && data.user?.emailAddress?.toLowerCase() === "contact@ravgrowth.com" ? 0 : 1);
    } catch { process.exit(1); }
  });
' >/dev/null 2>&1 || fail drive_account_unverified
````

Before, lines 54
````text
rclone check --download "$latest" "$remote_archive" >/dev/null 2>&1 || fail encrypted_upload_verification_failed
````

After, lines 71
````text
rclone cat "$remote_archive" 2>/dev/null | cmp -s "$latest" - || fail encrypted_upload_verification_failed
````

Before, lines 56-58
````text
# Retention runs only after the new encrypted copy was verified.
rclone delete --min-age 30d --include 'mimita-*.dump' "$remote_dir" >/dev/null 2>&1 || fail remote_retention_failed
find "$backup_dir" -maxdepth 1 -type f -name 'mimita-*.dump' ! -name "$filename" -delete
````

After, lines 73
````text
# Preserve existing backups until a retention policy is separately approved.
````


## File: `deploy/configure-crash-webhook.py`

No prior text at line 1.

After, lines 1-54
````text
#!/usr/bin/env python3
"""Securely stage the approved MiMITA crash webhook on the VPS."""
import getpass
import re
import subprocess
import sys

WEBHOOK = re.compile(r"https://discord(?:app)?\.com/api/webhooks/[0-9]+/[A-Za-z0-9_-]+")
REMOTE = r'''
import os, re, stat, sys
url = sys.stdin.read(2048).strip()
if os.geteuid() != 0 or not re.fullmatch(r"https://discord(?:app)?\.com/api/webhooks/[0-9]+/[A-Za-z0-9_-]+", url):
    raise SystemExit(1)
path = "/root/mimita-crash-discord.env"
data = ("MIMITA_CRASH_DISCORD_WEBHOOK_URL=" + url + "\n").encode()
try:
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600)
except FileExistsError:
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW)
    with os.fdopen(fd, "rb") as f:
        info = os.fstat(f.fileno())
        if not stat.S_ISREG(info.st_mode) or info.st_uid != 0 or stat.S_IMODE(info.st_mode) != 0o600 or f.read(2048) != data:
            raise SystemExit(1)
else:
    with os.fdopen(fd, "wb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
'''


def main():
    if not sys.stdin.isatty():
        print("Run from an interactive terminal.", file=sys.stderr)
        return 1
    url = getpass.getpass("Discord crash webhook URL (hidden): ").strip()
    if not WEBHOOK.fullmatch(url):
        print("Invalid Discord webhook URL.", file=sys.stderr)
        return 1
    # Encode the public helper only. The secret travels over SSH stdin.
    import base64
    encoded = base64.b64encode(REMOTE.encode()).decode()
    command = f"python3 -c 'import base64;exec(base64.b64decode(\"{encoded}\"))'"
    result = subprocess.run(["ssh", "-T", "-o", "BatchMode=yes", "mimita-vps", command],
                            input=url, text=True, capture_output=True, timeout=60)
    if result.returncode:
        print("Staging failed. Existing credentials were left unchanged.", file=sys.stderr)
        return 1
    print("Webhook staged in /root/mimita-crash-discord.env. Activation requires the website release.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
````


## File: `deploy/vps_storage_config.py`

No prior text at line 40.

After, lines 40-58
````text


def quiet_coturn_logging(text: str) -> tuple[str, bool]:
    """Disable routine Coturn output while preserving unrelated settings."""
    lines = text.splitlines(keepends=True)
    managed = {"verbose", "syslog", "log-file", "no-stdout-log"}
    seen = set()
    kept = []
    for line in lines:
        value = line.strip()
        key = value.split("=", 1)[0].strip() if value and not value.startswith("#") else ""
        if key in managed:
            if key in seen:
                raise ValueError("duplicate_coturn_logging_directive")
            seen.add(key)
        else:
            kept.append(line)
    updated = "".join(kept).rstrip("\r\n") + "\nlog-file=/dev/null\nno-stdout-log\n"
    return updated, updated != text
````

Before, lines 208
````text
def apply_coturn() -> None:
````

After, lines 227
````text
def apply_coturn(quiet: bool = False) -> None:
````

Before, lines 217
````text
    updated, changed = remove_coturn_verbose(path.read_text(encoding="utf-8"))
````

After, lines 236-237
````text
    transform = quiet_coturn_logging if quiet else remove_coturn_verbose
    updated, changed = transform(path.read_text(encoding="utf-8"))
````

No prior text at line 353.

After, lines 373
````text
    choices.add_argument("--coturn-quiet", action="store_true")
````

No prior text at line 361.

After, lines 382-383
````text
        elif args.coturn_quiet:
            apply_coturn(quiet=True)
````


## File: `deploy/test_vps_storage_config.py`

No prior text at line 4.

After, lines 4
````text
    quiet_coturn_logging,
````

No prior text at line 12.

After, lines 13-23
````text
    def test_quiet_coturn_preserves_settings_and_is_idempotent(self):
        source = "realm=mimita.fun\nsyslog\nverbose\n# keep\n"
        changed, applied = quiet_coturn_logging(source)
        self.assertTrue(applied)
        self.assertEqual(changed, "realm=mimita.fun\n# keep\nlog-file=/dev/null\nno-stdout-log\n")
        self.assertEqual(quiet_coturn_logging(changed), (changed, False))

    def test_quiet_coturn_rejects_duplicate_settings(self):
        with self.assertRaisesRegex(ValueError, "duplicate_coturn"):
            quiet_coturn_logging("syslog\nsyslog\n")

````


## File: `docs/specs/website/analytics-privacy.md`

No prior text at line 1.

After, lines 1-72
````text
# Analytics privacy

## Intent

Collect as little player information as possible. Keep account creation and
page visit counts. Send opted-in crash diagnostics to the MiMITA Discord crash
channel. Pause gameplay and interface activity tracking.

## Existing owners

- `src/analytics/` creates and uploads game events.
- `website/server/gameAnalytics.js` validates incoming game event names.
- `website/server/analytics.js` stores events and calculates dashboard metrics.
- PostgreSQL owns stored events and account records.

## Required behavior

The game does not enqueue or transmit weapon use, map loads, session starts,
session ends or duration, outfit editor opens, settings opens, or other gameplay
activity analytics. The website rejects these events from older clients without
storing them. Account creation and page visits retain only fields needed for
counts. Account operations and gameplay remain functional.

When a player has explicitly enabled crash reporting, the game may send a
bounded crash summary through the website to the configured Discord webhook.
Existing analytics consent does not authorize Discord delivery. Ask again with
the destination disclosed before enabling it.
The summary contains the build version and a coarse reason or exception code
when known. It excludes usernames, account and session IDs, IP addresses,
paths, memory dumps, and free-form logs. An unclean shutdown is labeled as such.
The website does not insert crash summaries into analytics tables. Delivery
failures are reported by category without logging the payload or webhook URL.
The analytics endpoint may rate-limit requests in memory. Its rate limiter must
not persist IP addresses or request counts to the database.

Run `python deploy/configure-crash-webhook.py` in a local interactive terminal
and paste the Discord webhook URL at the hidden prompt. The helper stages a
root-only file on the VPS. The reviewed website activation must explicitly load
that file into the API process environment and verify delivery. Never include it
in the release archive or print its contents.

Optional analytics must have a specific purpose, collect the minimum fields
needed for that purpose, and respect the player's consent. Changes to the set
of collected events and their retention require a recorded decision. Existing
records are preserved until a separate data-retention decision authorizes a
deletion or aggregation operation.

## Evidence

### R-ANALYTICS-PRIVACY-01

Verify that paused actions produce zero queued or stored events, including from
older clients. Account creation and page visits still increment their counts.
An opted-in crash summary produces one confirmed Discord delivery and zero
analytics rows. A disabled report produces no delivery. Failed delivery emits
a sanitized failure category. Any paused event, personal field, or stored
crash summary fails the check.

## Decision log

- 2026-12-27, context `ctx-b3917c7b30a1`, issue `issue-6ed35f7f4d87`.
  Stop weapon usage analytics. The user considers it unnecessary and intrusive.
  The live database contained 398122 weapon events. The broader list of
  permitted metrics and historical retention period remain open decisions.
- 2026-12-27, issue `issue-6ed35f7f4d87`, context recorded by
  `codex-desktop:privacy-ops-20261227-1615`. Pause gameplay and interface events,
  retain account creation and page visits, and route opted-in crash summaries
  to Discord. Historical retention remains a separate decision.
- 2026-12-27, issue `issue-6ed35f7f4d87`. The user approved a private staff
  crash channel and webhook. Restrict access to moderators and administrators.
  Stage the webhook through a hidden terminal prompt and SSH stdin, keeping the
  credential outside the release archive. Activation requires the website release.
````


## File: `docs/specs/website/database-backups.md`

No prior text at line 1.

After, lines 1-37
````text
# MiMITA database backups

## Purpose and owners

The VPS makes a full PostgreSQL archive of the website database each day.
`website/server/backup-database.mjs` creates and checks the archive.
`deploy/mimita-database-backup.sh` schedules the upload through systemd and
verifies the encrypted copy. PostgreSQL remains the live data owner.
`deploy/configure-mimita-backup.py` provisions the encrypted remote from keys
supplied through standard input.

## Required behavior

Verify the Google Drive account is `contact@ravgrowth.com` using the Drive
account endpoint before uploading. Require the root-owned encrypted rclone
remote backed by that Drive account. Keep the encryption recovery key in a
separate credential store accessible to the operator. Never print credentials.

Create a full archive including table data in the private local backup directory.
Check its format and required table data. Upload through the encrypted remote,
then compare the downloaded copy with the local archive. Mark success only after
verification. Preserve existing backups on any failure and on success. Retention
deletion requires a separate decision. A restore rehearsal uses an isolated
database and is recorded separately from archive verification.

## Evidence

`R-MIMITA-DB-BACKUP-01` requires a recent success marker, a readable archive
with account table data, and a matching decrypted remote copy. Wrong account,
missing key, insufficient disk, invalid archive, or upload mismatch must fail
without deleting backups. Never log credentials or account rows.

## Decision log

- 2026-12-27, context `ctx-10a9cc7a3edd`. The user requested automatic database
  uploads to the specified Drive account. Use encrypted copies and retain
  existing backups until a retention policy is explicitly approved.
````


## File: `docs/specs/website/vps-storage.md`

No prior text at line 1.

After, lines 1-19
````text
# VPS storage and relay logging

Coturn remains available for multiplayer relay. Its routine session and peer
logs should be disabled. Service manager startup and failure messages may remain.
Apply configuration through the guarded storage helper, preserving a root-only
rollback copy. Restart only after checking for active relay sockets.

## Evidence

Verify the service and listener after restart. Verify new peer/session messages
stop reaching syslog and the journal. Preserve unrelated log entries. Existing
mixed active logs rotate normally.

## Decision log

- 2026-12-27, issue `issue-6ed35f7f4d87`. The user requested pausing Coturn
  logging and cleaning its old logs. Send routine output to `/dev/null`, disable
  stdout logging, and preserve the relay service and a configuration rollback.
  Removing Coturn would interrupt connectivity.
````


## File: `docs/operations/website-operations.md`

No prior text at line 100.

After, lines 100-104
````text
The backup contract is in `docs/specs/website/database-backups.md`. Verify the
Drive account through the Drive account endpoint. The Google Drive rclone
backend may not implement `rclone config userinfo`. Preserve existing backups
until the operator approves a retention policy.

````

Before, lines 109-110
````text
scheduled uploader verifies the encrypted copy before it applies the 30-day
Drive and one-local-copy retention rules.
````

After, lines 114-115
````text
scheduled uploader verifies the encrypted copy. Existing backups remain until
the operator approves a retention policy.
````

Before, lines 148
````text
python3 deploy/vps_storage_config.py --coturn
````

After, lines 153
````text
python3 deploy/vps_storage_config.py --coturn-quiet
````

Before, lines 155
````text
contents. If Coturn fails to start, restore it using
````

After, lines 160-161
````text
contents. Quiet mode sends routine output to `/dev/null` and disables stdout
logging. Service manager failures may still be recorded. If Coturn fails to start, restore it using
````

Before, lines 235-236
````text
dedicated encrypted Google Drive backup remote and verify the remote copy before
retention cleanup. Keep one verified local archive and 30 daily Drive copies.
````

After, lines 241-242
````text
dedicated encrypted Google Drive backup remote and verify the remote copy.
Preserve existing backups until the operator approves retention cleanup.
````


# Reversal
Revert only the quoted changes after checking current ownership. For production, disable the new backup timer or restore the recorded Coturn configuration as appropriate. Preserve existing backups, credentials and unrelated changes.


# Human acceptance
Live Discord delivery, restoration and website activation require separate verification.
