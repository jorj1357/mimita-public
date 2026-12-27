import test from "node:test"
import assert from "node:assert/strict"
import { mkdtemp, readFile, rm, writeFile } from "node:fs/promises"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { announcementConfig, announcementPayload, publicVideos, createYoutubeAnnouncements } from "./youtube-announcements.js"

const roleId = "1586620478766846103"
const channelId = "UC5oN_NI8lQ7dHSvby6TPcPw"
const env = {
    MIMITA_YOUTUBE_ANNOUNCEMENTS_ENABLED: "true",
    MIMITA_YOUTUBE_API_KEY: "test-key",
    MIMITA_YOUTUBE_DISCORD_WEBHOOK_URL: "https://discord.com/api/webhooks/123456789012345678/test-token",
    MIMITA_DISCORD_STREAMER_ROLE_ID: roleId,
    MIMITA_YOUTUBE_STATE_PATH: join(tmpdir(), "youtube-state.json")
}

function item(id, date, title = "MiMITA update") {
    return { snippet: { title, thumbnails: { high: { url: "https://i.ytimg.com/example.jpg" } } },
        contentDetails: { videoId: id, videoPublishedAt: date }, status: { privacyStatus: "public" } }
}

test("configuration requires explicit enablement, secrets and a Discord destination", () => {
    assert.equal(announcementConfig({ ...env, MIMITA_YOUTUBE_ANNOUNCEMENTS_ENABLED: "false" }), null)
    assert.equal(announcementConfig({ ...env, MIMITA_YOUTUBE_DISCORD_WEBHOOK_URL: "https://example.com/api/webhooks/123/a" }), null)
    assert.equal(announcementConfig({ ...env, MIMITA_YOUTUBE_STATE_PATH: "relative.json" }), null)
    assert.equal(announcementConfig(env).channelId, channelId)
    assert.match(announcementConfig(env).webhook, /wait=true/)
})

test("payload contains the real title, thumbnail, role and both time formats", () => {
    const [video] = publicVideos([item("ShuaunYqXJw", "2026-12-27T12:34:56Z", "MiMITA development")], Date.parse("2026-12-28T00:00:00Z"))
    const payload = announcementPayload(video, roleId)
    assert.equal(payload.embeds[0].title, "MiMITA development")
    assert.equal(payload.embeds[0].url, "https://www.youtube.com/watch?v=ShuaunYqXJw")
    assert.equal(payload.embeds[0].image.url, "https://i.ytimg.com/example.jpg")
    assert.match(payload.embeds[0].description, /<t:1798374896:F>/)
    assert.match(payload.embeds[0].description, /2026-12-27T12:34:56.000Z/)
    assert.deepEqual(payload.allowed_mentions, { parse: [], roles: [roleId] })
    assert.equal(payload.content.includes(`<@&${roleId}>`), true)
})

test("private, deleted, malformed and future videos are skipped", () => {
    const items = [item("ShuaunYqXJw", "2026-01-01T00:00:00Z"),
        item("abcdefghijk", "2026-01-01T00:00:00Z", "Private video"),
        item("abcdefghijl", "2099-01-01T00:00:00Z"), item("bad", "2026-01-01T00:00:00Z")]
    assert.deepEqual(publicVideos(items).map(v => v.id), ["ShuaunYqXJw"])
})

test("baseline, retry, ordering and restart deduplication", async () => {
    const dir = await mkdtemp(join(tmpdir(), "mimita-youtube-test-"))
    try {
        const config = { ...announcementConfig(env), statePath: join(dir, "state.json") }
        let items = [item("aaaaaaaaaaa", "2026-01-01T00:00:00Z")]
        let fail = false
        const sent = []
        const events = []
        const fetchImpl = async (url, options) => {
            if (String(url).includes("/channels?"))
                return { ok: true, json: async () => ({ items: [{ contentDetails: { relatedPlaylists: { uploads: "uploads" } } }] }) }
            if (String(url).includes("/playlistItems?"))
                return { ok: true, json: async () => ({ items }) }
            if (fail) return { ok: false, status: 429 }
            sent.push(JSON.parse(options.body).embeds[0].url)
            return { ok: true, json: async () => ({ id: "discord-message" }) }
        }
        const makeWorker = () => createYoutubeAnnouncements(config, { fetchImpl, log: value => events.push(JSON.parse(value)) })
        const worker = makeWorker()
        await worker.poll()
        assert.equal(sent.length, 0)
        assert.equal(events[0].event, "youtube.announcements.baseline")
        items = [item("ccccccccccc", "2026-01-03T00:00:00Z"),
            item("bbbbbbbbbbb", "2026-01-02T00:00:00Z"), ...items]
        fail = true
        await worker.poll()
        assert.equal(events.at(-1).status, 429)
        assert.deepEqual(JSON.parse(await readFile(config.statePath, "utf8")).ids, ["aaaaaaaaaaa"])
        fail = false
        await worker.poll()
        assert.deepEqual(sent, ["https://www.youtube.com/watch?v=bbbbbbbbbbb", "https://www.youtube.com/watch?v=ccccccccccc"])
        await makeWorker().poll()
        assert.equal(sent.length, 2)
        await writeFile(config.statePath, "broken")
        await makeWorker().poll()
        assert.equal(events.at(-1).stage, "state")
        assert.equal(sent.length, 2)
    } finally { await rm(dir, { recursive: true, force: true }) }
})
