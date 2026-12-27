// Owner spec: docs/specs/website/youtube-discord-announcements.md#r-youtube-discord-01
import { readFile, writeFile, rename, unlink } from "node:fs/promises"
import { isAbsolute } from "node:path"
import { randomUUID } from "node:crypto"

const POLL_MS = 300000
const CHANNEL_ID = "UC5oN_NI8lQ7dHSvby6TPcPw"
const VIDEO_ID = /^[A-Za-z0-9_-]{11}$/
const ROLE_ID = /^\d{17,20}$/
const CHANNEL_PATTERN = /^UC[A-Za-z0-9_-]{22}$/

export function announcementConfig(env) {
    if (env.MIMITA_YOUTUBE_ANNOUNCEMENTS_ENABLED !== "true") return null
    const { MIMITA_YOUTUBE_API_KEY: apiKey, MIMITA_YOUTUBE_DISCORD_WEBHOOK_URL: webhook,
        MIMITA_DISCORD_STREAMER_ROLE_ID: roleId, MIMITA_YOUTUBE_STATE_PATH: statePath } = env
    const channelId = env.MIMITA_YOUTUBE_CHANNEL_ID || CHANNEL_ID
    let url
    try { url = new URL(webhook) } catch { return null }
    if (!apiKey || !ROLE_ID.test(roleId || "") || !CHANNEL_PATTERN.test(channelId) ||
        !statePath || !isAbsolute(statePath) || url.protocol !== "https:" ||
        url.hostname !== "discord.com" || url.port || url.username || url.password ||
        !/^\/api(?:\/v\d+)?\/webhooks\/\d+\/[A-Za-z0-9._-]+$/.test(url.pathname)) return null
    url.search = "?wait=true"
    url.hash = ""
    return { apiKey, webhook: url.toString(), roleId, statePath, channelId }
}

export function publicVideos(items, now = Date.now()) {
    if (!Array.isArray(items)) throw new Error("Invalid playlist response")
    const videos = []
    for (const item of items) {
        const snippet = item?.snippet
        const id = item?.contentDetails?.videoId
        const time = Date.parse(item?.contentDetails?.videoPublishedAt)
        const title = snippet?.title
        if (!VIDEO_ID.test(id || "") || typeof title !== "string" ||
            !title.trim() || ["Private video", "Deleted video"].includes(title) ||
            (item.status?.privacyStatus && item.status.privacyStatus !== "public") ||
            !Number.isFinite(time) || time > now) continue
        const thumbnails = snippet.thumbnails || {}
        const thumbnail = ["maxres", "standard", "high", "medium", "default"]
            .map(size => thumbnails[size]?.url).find(value => {
                try {
                    const url = new URL(value)
                    return url.protocol === "https:" && ["i.ytimg.com", "img.youtube.com"].includes(url.hostname)
                } catch { return false }
            }) || `https://i.ytimg.com/vi/${id}/hqdefault.jpg`
        videos.push({ id, title, time, thumbnail })
    }
    return videos.sort((a, b) => a.time - b.time || a.id.localeCompare(b.id))
}

export function announcementPayload(video, roleId) {
    if (!ROLE_ID.test(roleId) || !VIDEO_ID.test(video.id) || !Number.isFinite(video.time))
        throw new Error("Invalid announcement")
    const seconds = Math.floor(video.time / 1000)
    const iso = new Date(video.time).toISOString()
    const url = `https://www.youtube.com/watch?v=${video.id}`
    return {
        content: `<@&${roleId}> 🔔 New MiMITA content!`,
        allowed_mentions: { parse: [], roles: [roleId] },
        embeds: [{
            title: video.title.slice(0, 256), url, color: 0x5865f2,
            description: `Published <t:${seconds}:F>\nUTC (ISO 8601) \`${iso}\``,
            image: { url: video.thumbnail },
            timestamp: iso,
            footer: { text: "MiMITA • YouTube" }
        }]
    }
}

async function readState(path, channelId) {
    let state
    try { state = JSON.parse(await readFile(path, "utf8")) }
    catch (error) {
        if (error.code === "ENOENT") return null
        throw new Error("Invalid state file")
    }
    if (state.channelId !== channelId || !Array.isArray(state.ids) ||
        state.ids.some(id => typeof id !== "string" || !VIDEO_ID.test(id)))
        throw new Error("Invalid state file")
    return new Set(state.ids)
}

async function saveState(path, channelId, ids) {
    const temporary = `${path}.${randomUUID()}.tmp`
    try {
        await writeFile(temporary, JSON.stringify({ channelId, ids: [...ids] }), { mode: 0o600, flag: "wx" })
        await rename(temporary, path)
    } finally {
        await unlink(temporary).catch(() => {})
    }
}

class StageError extends Error {
    constructor(stage, status) {
        super(stage)
        this.stage = stage
        this.status = status
    }
}

export function createYoutubeAnnouncements(config, { fetchImpl = fetch, log = console.log } = {}) {
    let playlistId
    let running = false
    let timer

    async function request(url, options, stage) {
        try {
            const response = await fetchImpl(url, { ...options, signal: AbortSignal.timeout(10000) })
            if (!response.ok) throw new StageError(stage, response.status)
            return await response.json()
        } catch (error) {
            if (error instanceof StageError) throw error
            throw new StageError(stage, "network_or_response")
        }
    }

    async function youtube(resource, params, stage) {
        const url = new URL(`https://www.googleapis.com/youtube/v3/${resource}`)
        for (const [key, value] of Object.entries({ ...params, key: config.apiKey }))
            url.searchParams.set(key, value)
        return request(url, {}, stage)
    }

    async function poll() {
        if (running) return
        running = true
        let stage = "state"
        try {
            const ids = await readState(config.statePath, config.channelId)
            if (!playlistId) {
                stage = "channel"
                const channel = await youtube("channels", { part: "contentDetails", id: config.channelId }, stage)
                playlistId = channel.items?.[0]?.contentDetails?.relatedPlaylists?.uploads
                if (typeof playlistId !== "string" || !playlistId) {
                    playlistId = undefined
                    throw new StageError(stage, "missing_playlist")
                }
            }
            stage = "playlist"
            const result = await youtube("playlistItems", {
                part: "snippet,contentDetails,status", playlistId, maxResults: "50"
            }, stage)
            const videos = publicVideos(result.items)
            if (!videos.length) return
            if (!ids) {
                stage = "state"
                await saveState(config.statePath, config.channelId, new Set(videos.map(v => v.id)))
                log(JSON.stringify({ event: "youtube.announcements.baseline", count: videos.length }))
                return
            }
            for (const video of videos) {
                if (ids.has(video.id)) continue
                stage = "discord"
                const message = await request(config.webhook, {
                    method: "POST", headers: { "Content-Type": "application/json" },
                    body: JSON.stringify(announcementPayload(video, config.roleId))
                }, stage)
                if (!message?.id) throw new StageError(stage, "unconfirmed")
                stage = "state"
                ids.add(video.id)
                await saveState(config.statePath, config.channelId, ids)
                log(JSON.stringify({ event: "youtube.announcements.sent", videoId: video.id,
                    publishedAt: new Date(video.time).toISOString() }))
            }
        } catch (error) {
            log(JSON.stringify({ event: "youtube.announcements.failed",
                stage: error instanceof StageError ? error.stage : stage,
                status: error instanceof StageError ? error.status : "invalid_or_unavailable" }))
        } finally { running = false }
    }

    function start() {
        if (timer) return
        void poll()
        timer = setInterval(() => { void poll() }, POLL_MS)
        timer.unref()
    }

    function stop() {
        if (timer) clearInterval(timer)
        timer = undefined
    }

    return { poll, start, stop }
}

export function startYoutubeAnnouncements(env = process.env) {
    const config = announcementConfig(env)
    if (!config) {
        if (env.MIMITA_YOUTUBE_ANNOUNCEMENTS_ENABLED === "true")
            console.error("[YOUTUBE ANNOUNCEMENTS] Invalid or incomplete configuration")
        return
    }
    const worker = createYoutubeAnnouncements(config)
    worker.start()
    return worker
}
