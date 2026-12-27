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
