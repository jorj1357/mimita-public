import test from "node:test"
import assert from "node:assert/strict"
import { mkdtemp, readFile, writeFile, rm } from "node:fs/promises"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { liveAlertConfig, liveVideos, liveAlertPayload, createYoutubeLiveAlerts } from "./youtube-live-alerts.js"

const channelId = "UC5oN_NI8lQ7dHSvby6TPcPw"
const roleId = "1586620478766846103"
const start = Date.parse("2026-12-28T12:00:00Z")
const env = {
    MIMITA_YOUTUBE_LIVE_ALERTS_ENABLED: "true",
    MIMITA_YOUTUBE_API_KEY: "test-key",
    MIMITA_YOUTUBE_DISCORD_WEBHOOK_URL: "https://discord.com/api/webhooks/123456789012345678/test-token",
    MIMITA_DISCORD_STREAMER_ROLE_ID: roleId,
    MIMITA_YOUTUBE_LIVE_STATE_PATH: join(tmpdir(), "live-state.json")
}
function video(id = "aaaaaaaaaaa", overrides = {}) {
    return { id, snippet: { channelId, title: "MiMITA live", liveBroadcastContent: "live",
        thumbnails: { high: { url: "https://i.ytimg.com/example.jpg" } } },
    status: { privacyStatus: "public" }, liveStreamingDetails: { actualStartTime: new Date(start).toISOString() }, ...overrides }
}

test("live configuration and verified public broadcast only", () => {
    assert.equal(liveAlertConfig({ ...env, MIMITA_YOUTUBE_LIVE_ALERTS_ENABLED: "false" }), null)
    assert.equal(liveAlertConfig({ ...env, MIMITA_YOUTUBE_LIVE_STATE_PATH: "relative" }), null)
    assert.equal(liveAlertConfig(env).channelId, channelId)
    const items = [video(), video("bbbbbbbbbbb", { status: { privacyStatus: "private" } }),
        video("ccccccccccc", { liveStreamingDetails: { actualStartTime: new Date(start).toISOString(), actualEndTime: new Date(start + 1000).toISOString() } }),
        video("ddddddddddd", { snippet: { channelId: "wrong", liveBroadcastContent: "live", title: "wrong" } }),
        video("eeeeeeeeeee", { snippet: { channelId, liveBroadcastContent: "upcoming", title: "upcoming" } })]
    const found = liveVideos(items, channelId, start + 1000)
    assert.deepEqual(found.map(v => v.id), ["aaaaaaaaaaa"])
    const payload = liveAlertPayload(found[0], roleId)
    assert.deepEqual(payload.allowed_mentions, { parse: [], roles: [roleId] })
    assert.match(payload.content, /live on YouTube/)
    assert.equal(payload.embeds[0].url, "https://www.youtube.com/watch?v=aaaaaaaaaaa")
})

test("search throttle persists across restarts and failed delivery retries once", async () => {
    const dir = await mkdtemp(join(tmpdir(), "mimita-live-test-"))
    try {
        const config = { ...liveAlertConfig(env), statePath: join(dir, "state.json") }
        let time = start + 1000, searches = 0, fail = true
        const sent = [], events = []
        const fetchImpl = async (url, options) => {
            const path = new URL(url).pathname
            if (path.endsWith("/search")) {
                searches++
                return { ok: true, json: async () => ({ items: [{ id: { videoId: "aaaaaaaaaaa" } }] }) }
            }
            if (path.endsWith("/videos")) return { ok: true, json: async () => ({ items: [video()] }) }
            if (fail) return { ok: false, status: 429 }
            sent.push(JSON.parse(options.body))
            return { ok: true, json: async () => ({ id: "message" }) }
        }
        const worker = () => createYoutubeLiveAlerts(config, { fetchImpl, now: () => time,
            log: line => events.push(JSON.parse(line)) })
        await worker().poll()
        assert.equal(searches, 1)
        assert.equal(events.at(-1).event, "youtube.live.failed")
        fail = false
        await worker().poll()
        assert.equal(searches, 1)
        assert.equal(sent.length, 1)
        time += 20 * 60 * 1000
        await worker().poll()
        assert.equal(searches, 2)
        assert.equal(sent.length, 1)
        const state = JSON.parse(await readFile(config.statePath, "utf8"))
        assert.deepEqual(state.sent, ["aaaaaaaaaaa"])
        await writeFile(config.statePath, "broken")
        await worker().poll()
        assert.equal(searches, 2)
        assert.equal(events.at(-1).event, "youtube.live.failed")
    } finally { await rm(dir, { recursive: true, force: true }) }
})
