import test from "node:test"
import assert from "node:assert/strict"
import { mkdtemp, readFile, rm } from "node:fs/promises"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { createSocialDiscordEvents, socialEventConfig, socialSignature, verifySocialSignature,
    validSocialEvent, socialPayload } from "./social-discord-events.js"

const event = { platform: "instagram", kind: "published", id: "abc123",
    title: "MiMITA clip", url: "https://www.instagram.com/reel/abc123/",
    time: "2027-01-01T00:00:00Z" }

test("signed events reject altered bodies, stale timestamps and untrusted links", () => {
    const secret = "x".repeat(32), stamp = "1800000000", raw = Buffer.from(JSON.stringify(event))
    const auth = "Bearer " + socialSignature(secret, stamp, raw)
    assert.equal(verifySocialSignature(secret, stamp, raw, auth, 1800000000000), true)
    assert.equal(verifySocialSignature(secret, stamp, Buffer.from("{}"), auth, 1800000000000), false)
    assert.equal(verifySocialSignature(secret, stamp, raw, auth, 1800000400000), false)
    assert.equal(validSocialEvent({ ...event, url: "https://instagram.com.evil.test/" }), false)
    assert.equal(socialEventConfig({}), null)
    assert.deepEqual(socialPayload(event).allowed_mentions, { parse: [], roles: [] })
})

test("failed delivery persists, retries and deduplicates after restart", async () => {
    const dir = await mkdtemp(join(tmpdir(), "mimita-social-"))
    try {
        const config = { statePath: join(dir, "state.json"), webhook: "https://example.test", role: "" }
        let calls = 0, fail = true
        const deps = { log: () => {}, fetchImpl: async () => {
            calls++
            return { ok: !fail, json: async () => ({ id: "123" }) }
        } }
        const worker = createSocialDiscordEvents(config, deps)
        await worker.accept(event)
        await worker.drain()
        assert.equal(calls, 1)
        fail = false
        const restarted = createSocialDiscordEvents(config, deps)
        await restarted.accept(event)
        await restarted.drain()
        await restarted.accept(event)
        await restarted.drain()
        assert.equal(calls, 2)
        assert.equal(JSON.parse(await readFile(config.statePath, "utf8"))["instagram:published:abc123"].messageId, "123")
    } finally { await rm(dir, { recursive: true, force: true }) }
})
