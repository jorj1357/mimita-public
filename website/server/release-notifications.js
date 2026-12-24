import { Router } from "express"
import { pool } from "./db.js"
import { authenticate } from "./session.js"

const CHANNELS = ["stable", "unstable"]
const REPOSITORY = "jorj1357/mimita-public"

export function selectPublishedReleases(releases) {
    const selected = {}
    if (!Array.isArray(releases)) return selected
    for (const release of releases) {
        if (!release || release.draft || !release.published_at) continue
        const tag = release.tag_name || ""
        const channel = !release.prerelease && /^v\d+\.\d+\.\d+$/.test(tag)
            ? "stable" : release.prerelease && /^unstable-[a-f0-9]{40}$/i.test(tag) ? "unstable" : ""
        if (!channel || !Number.isFinite(Date.parse(release.published_at))) continue
        if (!selected[channel] || Date.parse(release.published_at) > Date.parse(selected[channel].publishedAt)) {
            selected[channel] = {
                channel, buildId: tag, publishedAt: release.published_at,
                url: `https://github.com/${REPOSITORY}/releases/tag/${encodeURIComponent(tag)}`
            }
        }
    }
    return selected
}

export function createReleaseFeed(fetchImpl = fetch, now = Date.now) {
    let cached, expires = 0, pending
    return async function getFeed() {
        if (cached && now() < expires) return cached
        if (!pending) {
            pending = (async () => {
                const response = await fetchImpl(
                    `https://api.github.com/repos/${REPOSITORY}/releases?per_page=100`,
                    { headers: { Accept: "application/vnd.github+json", "User-Agent": "MiMITA-Website" },
                      signal: AbortSignal.timeout(8000) }
                )
                if (!response.ok) throw new Error("release feed unavailable")
                const result = selectPublishedReleases(await response.json())
                // Unstable releases can fill the first page and hide the latest stable.
                if (!result.stable) {
                    const stableResponse = await fetchImpl(
                        `https://api.github.com/repos/${REPOSITORY}/releases/latest`,
                        { headers: { Accept: "application/vnd.github+json", "User-Agent": "MiMITA-Website" },
                          signal: AbortSignal.timeout(8000) }
                    )
                    if (stableResponse.ok) Object.assign(result, selectPublishedReleases([await stableResponse.json()]))
                    else if (stableResponse.status !== 404) throw new Error("stable release feed unavailable")
                }
                cached = result
                expires = now() + 300000
                return result
            })().finally(() => { pending = null })
        }
        return pending
    }
}

export function createReleaseNotificationsRouter({
    auth = authenticate, query = (sql, args) => pool.query(sql, args),
    getFeed = createReleaseFeed()
} = {}) {
    const router = Router()
    router.use(auth)
    async function preferences(userId) {
        const result = await query(
            "SELECT channel, enabled, acknowledged_build_id FROM release_notification_preferences WHERE user_id = $1",
            [userId])
        return Object.fromEntries(CHANNELS.map(channel => {
            const row = result.rows.find(item => item.channel === channel)
            return [channel, { enabled: Boolean(row?.enabled), acknowledgedBuildId: row?.acknowledged_build_id || "" }]
        }))
    }
    router.get("/preferences", async (req, res, next) => {
        try { res.json({ success: true, preferences: await preferences(req.user.id) }) }
        catch (error) { next(error) }
    })
    router.patch("/preferences/:channel", async (req, res, next) => {
        const { channel } = req.params
        if (!CHANNELS.includes(channel) || typeof req.body?.enabled !== "boolean")
            return res.status(400).json({ success: false, message: "invalid preference" })
        try {
            await query(`INSERT INTO release_notification_preferences (user_id, channel, enabled)
                VALUES ($1, $2, $3) ON CONFLICT (user_id, channel)
                DO UPDATE SET enabled = EXCLUDED.enabled`, [req.user.id, channel, req.body.enabled])
            res.json({ success: true })
        } catch (error) { next(error) }
    })
    router.get("/", async (req, res, next) => {
        try {
            const prefs = await preferences(req.user.id)
            if (!CHANNELS.some(channel => prefs[channel].enabled)) return res.json({ success: true, notifications: [] })
            let feed
            try { feed = await getFeed() }
            catch { return res.status(503).json({ success: false, message: "release feed unavailable" }) }
            const notifications = CHANNELS.filter(channel =>
                prefs[channel].enabled && feed[channel] && prefs[channel].acknowledgedBuildId !== feed[channel].buildId
            ).map(channel => feed[channel])
            res.json({ success: true, notifications })
        } catch (error) { next(error) }
    })
    router.post("/acknowledge", async (req, res, next) => {
        const { channel, buildId } = req.body || {}
        if (!CHANNELS.includes(channel) || typeof buildId !== "string" || buildId.length > 80)
            return res.status(400).json({ success: false, message: "invalid notification" })
        try {
            let feed
            try { feed = await getFeed() }
            catch { return res.status(503).json({ success: false, message: "release feed unavailable" }) }
            if (feed[channel]?.buildId !== buildId)
                return res.status(409).json({ success: false, message: "release changed" })
            const result = await query(`UPDATE release_notification_preferences
                SET acknowledged_build_id = $3 WHERE user_id = $1 AND channel = $2 AND enabled = TRUE
                RETURNING channel`, [req.user.id, channel, buildId])
            if (!result.rowCount) return res.status(404).json({ success: false, message: "subscription not found" })
            res.json({ success: true })
        } catch (error) { next(error) }
    })
    return router
}
