// R-SOCIAL-DISCORD-01. Trusted producers submit confirmed social events.
import { createHmac, randomUUID, timingSafeEqual } from "node:crypto"
import { readFile, writeFile, rename, unlink } from "node:fs/promises"
import { isAbsolute } from "node:path"

const HOSTS = {
    youtube: ["youtube.com", "www.youtube.com", "youtu.be"],
    twitch: ["twitch.tv", "www.twitch.tv"],
    tiktok: ["tiktok.com", "www.tiktok.com"],
    instagram: ["instagram.com", "www.instagram.com"]
}
const LABELS = { youtube: "YouTube", twitch: "Twitch", tiktok: "TikTok", instagram: "Instagram" }

export function socialEventConfig(env) {
    if (env.MIMITA_SOCIAL_DISCORD_ENABLED !== "true") return null
    const secret = env.MIMITA_SOCIAL_EVENTS_SECRET
    const statePath = env.MIMITA_SOCIAL_EVENTS_STATE_PATH
    let webhook
    try { webhook = new URL(env.MIMITA_SOCIAL_DISCORD_WEBHOOK_URL) } catch { return null }
    if (!secret || secret.length < 32 || !statePath || !isAbsolute(statePath) ||
        webhook.protocol !== "https:" || webhook.hostname !== "discord.com" ||
        webhook.port || webhook.username || webhook.password ||
        !/^\/api(?:\/v\d+)?\/webhooks\/\d+\/[A-Za-z0-9._-]+$/.test(webhook.pathname)) return null
    const role = env.MIMITA_DISCORD_STREAMER_ROLE_ID || ""
    if (role && !/^\d{17,20}$/.test(role)) return null
    webhook.search = "?wait=true"
    webhook.hash = ""
    return { secret, statePath, webhook: webhook.toString(), role }
}

export function validSocialEvent(value) {
    if (!value || !Object.hasOwn(HOSTS, value.platform) ||
        !["published", "live_started"].includes(value.kind) ||
        typeof value.id !== "string" || !/^[A-Za-z0-9_-]{1,120}$/.test(value.id) ||
        typeof value.title !== "string" || !value.title.trim() || value.title.length > 256 ||
        typeof value.time !== "string" || !Number.isFinite(Date.parse(value.time))) return false
    try {
        const url = new URL(value.url)
        return url.protocol === "https:" && HOSTS[value.platform].includes(url.hostname) &&
            !url.port && !url.username && !url.password
    } catch { return false }
}

export function socialSignature(secret, timestamp, raw) {
    return createHmac("sha256", secret).update(timestamp + ".").update(raw).digest("hex")
}

export function verifySocialSignature(secret, timestamp, raw, authorization, now = Date.now()) {
    if (!Buffer.isBuffer(raw) || !/^\d{10}$/.test(timestamp || "") ||
        Math.abs(now / 1000 - Number(timestamp)) > 300 ||
        !/^Bearer [a-f0-9]{64}$/.test(authorization || "")) return false
    const expected = socialSignature(secret, timestamp, raw)
    return timingSafeEqual(Buffer.from(expected), Buffer.from(authorization.slice(7)))
}

export function socialPayload(value, role = "") {
    if (!validSocialEvent(value)) throw new Error("invalid_event")
    const label = LABELS[value.platform]
    const live = value.kind === "live_started"
    const iso = new Date(value.time).toISOString()
    return {
        content: (role ? `<@&${role}> ` : "") + (live
            ? `🔴 MiMITA is live on ${label}!` : `🔔 New MiMITA content on ${label}!`),
        allowed_mentions: { parse: [], roles: role ? [role] : [] },
        embeds: [{ title: value.title.slice(0, 256), url: value.url, color: 0x5865f2,
            description: `${live ? "Live since" : "Published"} <t:${Math.floor(Date.parse(iso) / 1000)}:F>`,
            timestamp: iso, footer: { text: `MiMITA • ${label}` } }]
    }
}

export function createSocialDiscordEvents(config, { fetchImpl = fetch, log = console.log } = {}) {
    let chain = Promise.resolve()
    let timer
    const serial = fn => {
        const result = chain.then(fn)
        chain = result.catch(() => {})
        return result
    }
    async function read() {
        try {
            const state = JSON.parse(await readFile(config.statePath, "utf8"))
            if (!state || typeof state !== "object" || Array.isArray(state)) throw new Error("invalid_state")
            return state
        } catch (error) {
            if (error.code === "ENOENT") return {}
            throw error
        }
    }
    async function save(state) {
        const tmp = `${config.statePath}.${randomUUID()}.tmp`
        try {
            await writeFile(tmp, JSON.stringify(state), { flag: "wx", mode: 0o600 })
            await rename(tmp, config.statePath)
        } finally { await unlink(tmp).catch(() => {}) }
    }
    async function accept(value) {
        if (!validSocialEvent(value)) throw new Error("invalid_event")
        return serial(async () => {
            const state = await read()
            const key = `${value.platform}:${value.kind}:${value.id}`
            if (!state[key]) {
                state[key] = { event: { platform: value.platform, kind: value.kind, id: value.id,
                    title: value.title, url: value.url, time: value.time }, messageId: null }
                await save(state)
                log(JSON.stringify({ event: "social.event.accepted", key }))
            }
            return key
        })
    }
    async function drain() {
        return serial(async () => {
            const state = await read()
            for (const [key, entry] of Object.entries(state)) {
                if (entry.messageId) continue
                try {
                    const response = await fetchImpl(config.webhook, { method: "POST",
                        headers: { "Content-Type": "application/json" },
                        body: JSON.stringify(socialPayload(entry.event, config.role)),
                        signal: AbortSignal.timeout(10000) })
                    if (!response.ok) throw new Error("discord_failed")
                    const message = await response.json()
                    if (!message.id) throw new Error("unconfirmed")
                    entry.messageId = message.id
                    await save(state)
                    log(JSON.stringify({ event: "social.event.sent", key }))
                } catch {
                    log(JSON.stringify({ event: "social.event.failed", key }))
                    break
                }
            }
        })
    }
    function handler(req, res) {
        if (!verifySocialSignature(config.secret, req.get("X-MiMITA-Timestamp"),
            req.rawBody, req.get("Authorization"))) return res.status(401).json({ error: "unauthorized" })
        if (!validSocialEvent(req.body)) return res.status(400).json({ error: "invalid_event" })
        accept(req.body).then(() => {
            res.status(202).json({ accepted: true })
            void drain().catch(() => log(JSON.stringify({ event: "social.event.failed", stage: "state" })))
        }).catch(() => res.status(503).json({ error: "state_unavailable" }))
    }
    function start() {
        if (timer) return
        const tick = () => void drain().catch(() => log(JSON.stringify({ event: "social.event.failed", stage: "state" })))
        tick()
        timer = setInterval(tick, 60000)
        timer.unref()
    }
    function stop() { if (timer) clearInterval(timer); timer = undefined }
    return { accept, drain, handler, start, stop }
}
