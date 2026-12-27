import crypto from "crypto"
import { Router } from "express"
import { getClientIp } from "./authCore.js"
import { pool } from "./db.js"
import { trackEvent } from "./analytics.js"
import { sendCrashToDiscord } from "./crash-discord.js"
import { sendDataDeletionRequestEmail } from "./mail.js"
import { createRateLimit } from "./rateLimit.js"

const router = Router()

const deletionRequestRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 3, name: "game_deletion_request" })
const analyticsConsentRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 30, name: "game_consent" })

// Owner rule R-ANALYTICS-PRIVACY-01
const EVENT_CATALOG = new Map([
    ["page_visit", "engagement"],
    ["crash_detected", "errors"]
])

function cleanText(value, max = 160) {
    return String(value || "").trim().slice(0, max)
}

function cleanEmail(value) {
    return cleanText(value, 254).toLowerCase()
}

function cleanUserId(value) {
    const n = Number(value)
    return Number.isInteger(n) && n > 0 ? n : null
}

function requestIpHash(req) {
    const secret = process.env.ANALYTICS_PRIVACY_SALT ||
        process.env.SESSION_SECRET ||
        "development-analytics-salt"
    return crypto
        .createHash("sha256")
        .update(secret)
        .update(":")
        .update(getClientIp(req))
        .digest("hex")
}

router.post("/events", async (req, res, next) => {
    try {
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
        }
        if (deliveryFailure && accepted === 0) {
            return res.status(503).json({ success: false, accepted, rejected: rawEvents.length })
        }
        res.status(202).json({ success: true, accepted, rejected: rawEvents.length - accepted })
    }
    catch (error) {
        next(error)
    }
})

// Older clients may still send consent updates. Do not store identifiers.
router.post("/consent", analyticsConsentRateLimit, (req, res) => {
    res.json({ success: true })
})

router.post("/deletion-request", deletionRequestRateLimit, async (req, res, next) => {
    try {
        const requestedAt = new Date().toISOString()
        const userId = cleanUserId(req.body.account_id || req.body.user_id)
        const anonymousId = cleanText(req.body.anonymous_id, 96)
        const username = cleanText(req.body.username, 64)
        const email = cleanEmail(req.body.email)
        const audit = {
            source: "game",
            ip_hash: requestIpHash(req),
            user_agent: cleanText(req.get("user-agent") || "", 180)
        }

        const result = await pool.query(
            `
            INSERT INTO analytics_deletion_requests (
                user_id, anonymous_id, username, email, source, audit
            )
            VALUES ($1, $2, $3, $4, 'game', $5)
            RETURNING id
            `,
            [userId, anonymousId || null, username, email, JSON.stringify(audit)]
        )

        await pool.query(
            `
            INSERT INTO analytics_audit_log (action, user_id, anonymous_id, details)
            VALUES ('deletion_requested', $1, $2, $3)
            `,
            [
                userId,
                anonymousId || null,
                JSON.stringify({ request_id: result.rows[0].id, ...audit })
            ]
        )

        await sendDataDeletionRequestEmail({
            accountId: userId,
            anonymousId,
            username,
            email,
            requestedAt
        })

        res.status(201).json({
            success: true,
            requestId: result.rows[0].id,
            message: "data deletion request received"
        })
    }
    catch (error) {
        next(error)
    }
})

export default router
export { EVENT_CATALOG }
