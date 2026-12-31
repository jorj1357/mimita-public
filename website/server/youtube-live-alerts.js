// R-YOUTUBE-DISCORD-LIVE-01
import { readFile, writeFile, rename, unlink } from "node:fs/promises"
import { randomUUID } from "node:crypto"
import { announcementConfig, announcementPayload } from "./youtube-announcements.js"

const SEARCH_MS = 20 * 60 * 1000
const TICK_MS = 5 * 60 * 1000
const VIDEO_ID = /^[A-Za-z0-9_-]{11}$/

export function liveAlertConfig(env) {
    if (env.MIMITA_YOUTUBE_LIVE_ALERTS_ENABLED !== "true") return null
    return announcementConfig({
        ...env,
        MIMITA_YOUTUBE_ANNOUNCEMENTS_ENABLED: "true",
        MIMITA_YOUTUBE_STATE_PATH: env.MIMITA_YOUTUBE_LIVE_STATE_PATH
    })
}

export function liveVideos(items, channelId, now = Date.now()) {
    if (!Array.isArray(items)) throw new Error("invalid_videos")
    return items.flatMap(item => {
        const snippet = item?.snippet
        const details = item?.liveStreamingDetails
        const started = Date.parse(details?.actualStartTime)
        if (!VIDEO_ID.test(item?.id || "") || snippet?.channelId !== channelId ||
            item?.status?.privacyStatus !== "public" || snippet.liveBroadcastContent !== "live" ||
            !Number.isFinite(started) || started > now || details?.actualEndTime ||
            typeof snippet.title !== "string" || !snippet.title.trim()) return []
        const thumbnail = ["maxres", "standard", "high", "medium", "default"]
            .map(size => snippet.thumbnails?.[size]?.url).find(value => {
                try {
                    const url = new URL(value)
                    return url.protocol === "https:" && ["i.ytimg.com", "img.youtube.com"].includes(url.hostname)
                } catch { return false }
            }) || `https://i.ytimg.com/vi/${item.id}/hqdefault.jpg`
        return [{ id: item.id, title: snippet.title, time: started, thumbnail }]
    })
}

export function liveAlertPayload(video, roleId) {
    const payload = announcementPayload(video, roleId)
    payload.content = `<@&${roleId}> 🔴 MiMITA is live on YouTube!`
    payload.embeds[0].description = `Live since <t:${Math.floor(video.time / 1000)}:F>`
    return payload
}

async function readLiveState(path, channelId) {
    let state
    try { state = JSON.parse(await readFile(path, "utf8")) }
    catch (error) {
        if (error.code === "ENOENT") return { channelId, lastSearchAt: null, sent: [], pending: [] }
        throw new Error("invalid_state")
    }
    if (state.channelId !== channelId ||
        !(state.lastSearchAt === null || Number.isFinite(state.lastSearchAt)) ||
        !Array.isArray(state.sent) || !Array.isArray(state.pending) ||
        [...state.sent, ...state.pending].some(id => typeof id !== "string" || !VIDEO_ID.test(id)))
        throw new Error("invalid_state")
    return state
}

async function saveLiveState(path, state) {
    const temporary = `${path}.${randomUUID()}.tmp`
    try {
        await writeFile(temporary, JSON.stringify(state), { mode: 0o600, flag: "wx" })
        await rename(temporary, path)
    } finally { await unlink(temporary).catch(() => {}) }
}

export function createYoutubeLiveAlerts(config, { fetchImpl = fetch, log = console.log, now = Date.now } = {}) {
    let running = false
    let timer
    async function request(url, options, stage) {
        try {
            const response = await fetchImpl(url, { ...options, signal: AbortSignal.timeout(10000) })
            if (!response.ok) throw Object.assign(new Error("request_failed"), { stage, status: response.status })
            return await response.json()
        } catch (error) {
            if (error.stage) throw error
            throw Object.assign(new Error("request_failed"), { stage, status: "network_or_response" })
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
            const state = await readLiveState(config.statePath, config.channelId)
            const time = now()
            if (state.lastSearchAt !== null && state.lastSearchAt > time + SEARCH_MS)
                throw new Error("invalid_state")
            if (state.lastSearchAt === null || time - state.lastSearchAt >= SEARCH_MS) {
                state.lastSearchAt = time
                await saveLiveState(config.statePath, state)
                stage = "search"
                const result = await youtube("search", { part: "snippet", channelId: config.channelId,
                    type: "video", eventType: "live", maxResults: "50" }, stage)
                if (!Array.isArray(result.items)) throw new Error("invalid_search")
                const ids = result.items.map(item => item?.id?.videoId)
                    .filter(id => typeof id === "string" && VIDEO_ID.test(id))
                state.pending = [...new Set([...state.pending, ...ids])].filter(id => !state.sent.includes(id))
                stage = "state"
                await saveLiveState(config.statePath, state)
                log(JSON.stringify({ event: "youtube.live.search", count: ids.length }))
            }
            while (state.pending.length) {
                const batch = state.pending.slice(0, 50)
                stage = "videos"
                const result = await youtube("videos", { part: "snippet,status,liveStreamingDetails", id: batch.join(",") }, stage)
                const videos = liveVideos(result.items, config.channelId, time)
                for (const video of videos) {
                    if (!batch.includes(video.id) || state.sent.includes(video.id)) continue
                    stage = "discord"
                    const message = await request(config.webhook, {
                        method: "POST", headers: { "Content-Type": "application/json" },
                        body: JSON.stringify(liveAlertPayload(video, config.roleId))
                    }, stage)
                    if (!message?.id) throw new Error("unconfirmed_delivery")
                    state.sent = [...new Set([...state.sent, video.id])].slice(-500)
                    state.pending = state.pending.filter(id => id !== video.id)
                    stage = "state"
                    await saveLiveState(config.statePath, state)
                    log(JSON.stringify({ event: "youtube.live.sent", videoId: video.id }))
                }
                state.pending = state.pending.filter(id => !batch.includes(id))
                stage = "state"
                await saveLiveState(config.statePath, state)
            }
        } catch (error) {
            log(JSON.stringify({ event: "youtube.live.failed", stage: error.stage || stage,
                status: error.status || "invalid_or_unavailable" }))
        } finally { running = false }
    }
    function start() {
        if (timer) return
        void poll()
        timer = setInterval(() => { void poll() }, TICK_MS)
        timer.unref()
    }
    function stop() {
        if (timer) clearInterval(timer)
        timer = undefined
    }
    return { poll, start, stop }
}

export function startYoutubeLiveAlerts(env = process.env) {
    const config = liveAlertConfig(env)
    if (!config) {
        if (env.MIMITA_YOUTUBE_LIVE_ALERTS_ENABLED === "true")
            console.error("[YOUTUBE LIVE] Invalid or incomplete configuration")
        return
    }
    const worker = createYoutubeLiveAlerts(config)
    worker.start()
    return worker
}
