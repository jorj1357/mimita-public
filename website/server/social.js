/* purpose
 * Own the authorized Discord social layer on the website:
 * verified account links + encrypted token vault, short-lived presence leases,
 * deduplicated counts, friend presence projection and opaque join references.
 * Does NOT own Discord SDK rendering, gameplay transport, coordinator rooms or
 * server admission; join resolution always feeds the existing coordinator/ICE
 * and game-server handshake owners.
 */
import { Router } from "express"
import crypto from "crypto"
import { pool } from "./db.js"
import { authenticate, sessionSecret } from "./session.js"
import { hashToken } from "./authCore.js"
import { createRateLimit } from "./rateLimit.js"

export const SOCIAL_TTL_MS = 45_000
export const SOCIAL_HEARTBEAT_MS = 15_000
export const JOIN_REF_TTL_MS = 120_000
export const DISCORD_CLIENT_ID = "1587117401999278202"
const DISCORD_API = "https://discord.com/api/v10"

export const FRIEND_PRESENCE_QUERY = `SELECT u.id, u.username, u.display_name, u.avatar_url, u.supporter_tier, u.role,
        f.accepted_at,
        COALESCE(u.last_seen_at > NOW() - INTERVAL '5 minutes', FALSE) AS website_active,
        l.discord_user_id,
        p.id AS presence_id, p.state, p.room_code, p.server_name, p.map, p.gamemode,
        p.players, p.max_players, p.share_details, p.allow_friends_join,
        p.allow_discord_join, p.protocol_version, p.expires_at
    FROM friendships f
    JOIN users u ON (
        (u.id = f.addressee_id AND f.requester_id = $1)
        OR (u.id = f.requester_id AND f.addressee_id = $1)
    )
    LEFT JOIN discord_account_links l ON l.user_id = u.id AND l.revoked_at IS NULL
    LEFT JOIN social_presence_sessions p ON p.id = (
        SELECT s.id FROM social_presence_sessions s
        WHERE s.user_id = u.id AND s.left_at IS NULL AND s.expires_at > NOW()
          AND s.visibility = 'visible'
        ORDER BY (s.state = 'playing') DESC, s.last_heartbeat_at DESC
        LIMIT 1
    )
    WHERE f.status = 'accepted'
      AND u.deleted_at IS NULL
      AND ($2::boolean = TRUE OR NOT EXISTS (
          SELECT 1 FROM blocks b
          WHERE (b.blocker_id = $1 AND b.blocked_id = u.id)
             OR (b.blocker_id = u.id AND b.blocked_id = $1)
      ))
    ORDER BY (p.state = 'playing') DESC, f.accepted_at DESC`

export const ACCEPTED_FRIEND_SQL = `SELECT 1 FROM friendships f
    WHERE f.status = 'accepted'
      AND ((f.requester_id = $1 AND f.addressee_id = $2) OR (f.requester_id = $2 AND f.addressee_id = $1))
      AND NOT EXISTS (
          SELECT 1 FROM blocks b
          WHERE (b.blocker_id = $1 AND b.blocked_id = $2)
             OR (b.blocker_id = $2 AND b.blocked_id = $1)
      )
    LIMIT 1`

function sha256(value) {
    return crypto.createHash("sha256").update(String(value)).digest("hex")
}

function tokenKey(env) {
    const material = env.SOCIAL_TOKEN_KEY || sessionSecret || "development-only-change-me"
    return crypto.createHash("sha256").update(material).digest()
}

export function encryptSecret(plain, env = process.env) {
    if (!plain) return ""
    const iv = crypto.randomBytes(12)
    const cipher = crypto.createCipheriv("aes-256-gcm", tokenKey(env), iv)
    const enc = Buffer.concat([cipher.update(String(plain), "utf8"), cipher.final()])
    return [iv.toString("base64"), cipher.getAuthTag().toString("base64"), enc.toString("base64")].join(":")
}

export function decryptSecret(value, env = process.env) {
    if (!value) return ""
    const [ivText, tagText, dataText] = String(value).split(":")
    if (!ivText || !tagText || !dataText) return ""
    try {
        const decipher = crypto.createDecipheriv("aes-256-gcm", tokenKey(env), Buffer.from(ivText, "base64"))
        decipher.setAuthTag(Buffer.from(tagText, "base64"))
        return Buffer.concat([decipher.update(Buffer.from(dataText, "base64")), decipher.final()]).toString("utf8")
    } catch {
        return ""
    }
}

function validSessionId(value) {
    return typeof value === "string" && value.length > 0 && value.length <= 120 &&
        /^[A-Za-z0-9_.:-]+$/.test(value)
}

function boundedText(value, max = 80) {
    return typeof value === "string" ? value.slice(0, max) : ""
}

function boundedInt(value, max = 1_000_000) {
    const n = Number(value)
    return Number.isFinite(n) && n >= 0 ? Math.min(Math.floor(n), max) : 0
}

export function createSocialRouter({
    auth = authenticate,
    query = (sql, params) => pool.query(sql, params),
    fetchImpl = fetch,
    env = process.env,
    coordinatorUrl = env.MIMITA_COORDINATOR_INTERNAL_URL || "http://127.0.0.1:3001"
} = {}) {
    const router = Router()
    const guestRateLimit = createRateLimit({ windowMs: 60_000, max: 30, name: "social_guest", persist: false })
    const joinRateLimit = createRateLimit({ windowMs: 60_000, max: 60, name: "social_join", persist: false })
    const linkRateLimit = createRateLimit({ windowMs: 60_000, max: 20, name: "social_link", persist: false })
    const mutation = () => env.MIMITA_TEST_SOCIAL_MUTATION || process.env.MIMITA_TEST_SOCIAL_MUTATION || ""

    async function identify(req) {
        const header = req.headers?.authorization || ""
        const token = header.startsWith("Bearer ") ? header.slice(7).trim() : ""
        if (!token) return null
        const session = await query(
            `SELECT u.id FROM sessions s JOIN users u ON u.id = s.user_id
             WHERE s.token_hash = $1 AND s.revoked_at IS NULL AND s.expires_at > NOW()
               AND u.deleted_at IS NULL LIMIT 1`,
            [hashToken(token, sessionSecret)]
        )
        if (session.rowCount) return { kind: "account", userId: Number(session.rows[0].id), identity: `user:${session.rows[0].id}` }
        const guestLen = token.length <= 256
        if (!guestLen) return null
        const guest = await query(
            "SELECT 1 FROM social_guest_sessions WHERE token_hash = $1 AND expires_at > NOW() LIMIT 1",
            [sha256(token)]
        )
        if (guest.rowCount) return { kind: "guest", userId: null, identity: `guest:${sha256(token).slice(0, 32)}`, guestHash: sha256(token) }
        return null
    }

    async function requireAccount(req) {
        const id = await identify(req)
        return id && id.kind === "account" ? id : null
    }

    function publicFriend(row, leakPrivate = false) {
        const fresh = row.presence_id != null && row.state != null
        const share = fresh && (Boolean(row.share_details) || leakPrivate)
        return {
            id: Number(row.id),
            username: row.username,
            display_name: row.display_name || row.username,
            avatar_url: row.avatar_url || "",
            supporter_tier: row.supporter_tier || "free",
            role: row.role || "user",
            website_active: Boolean(row.website_active),
            discord_linked: Boolean(row.discord_user_id),
            discord_user_id: row.discord_user_id || null,
            online: fresh,
            state: fresh ? row.state : "offline",
            playing: fresh && row.state === "playing",
            mode_shared: share && row.state === "playing",
            map: share && row.state === "playing" ? (row.map || "") : "",
            gamemode: share && row.state === "playing" ? (row.gamemode || "") : "",
            server_name: share && row.state === "playing" ? (row.server_name || "") : "",
            players: share && row.state === "playing" ? Number(row.players || 0) : 0,
            max_players: share && row.state === "playing" ? Number(row.max_players || 0) : 0,
            join_available: Boolean(fresh && row.state === "playing" && row.room_code &&
                row.allow_friends_join && row.share_details !== false),
            protocol_version: fresh ? Number(row.protocol_version || 0) : 0
        }
    }

    async function friendPresence(identity) {
        const rows = await query(FRIEND_PRESENCE_QUERY, [
            identity.userId, mutation() === "show_blocked_friend"])
        const friends = rows.rows.map(row => publicFriend(row, mutation() === "leak_private_details"))
        const onlineFriends = friends.filter(f => f.online)
        const playingFriends = onlineFriends.filter(f => f.playing)
        return {
            friends,
            mimita_friends_online: onlineFriends.length,
            friends_playing_mimita: playingFriends.length,
            playing_joinable: playingFriends.filter(f => f.join_available).length
        }
    }

    async function globalCounts() {
        const mut = mutation()
        const countExpr = mut === "double_count_reconnect" ? "COUNT(*)" : "COUNT(DISTINCT identity)"
        const expiryClause = mut === "stale_lease_counts" ? "" : "AND expires_at > NOW()"
        const result = await query(
            `SELECT ${countExpr}::int AS online_players
             FROM social_presence_sessions
             WHERE left_at IS NULL ${expiryClause} AND visibility = 'visible'`
        )
        const online = Number(result.rows[0]?.online_players || 0)
        const now = await query("SELECT NOW() AS now_utc")
        return { online_players: online, as_of_utc: new Date(now.rows[0].now_utc).toISOString(), freshness_ttl_ms: SOCIAL_TTL_MS }
    }

    async function verifyHostRoom(roomCode, hostSessionId) {
        try {
            const response = await fetchImpl(`${coordinatorUrl}/api/coordinator/ice/verify-host`, {
                method: "POST",
                headers: { "Content-Type": "application/json", "X-Mimita-Social": env.MIMITA_COORDINATOR_INTERNAL_TOKEN || "" },
                body: JSON.stringify({ room_code: roomCode, host_session_id: hostSessionId }),
                signal: AbortSignal.timeout(4000)
            })
            if (!response.ok) return { ok: false, error: "coordinator_unavailable" }
            const data = await response.json()
            if (!data?.ok) return { ok: false, error: data?.error || "room-not-found" }
            return { ok: true, room: data }
        } catch {
            return { ok: false, error: "coordinator_unavailable" }
        }
    }

    async function coordinatorLookup(roomCode) {
        try {
            const response = await fetchImpl(`${coordinatorUrl}/api/coordinator/ice/lookup`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({ code: roomCode }),
                signal: AbortSignal.timeout(4000)
            })
            if (!response.ok) return { ok: false, error: "coordinator_unavailable" }
            const data = await response.json()
            if (!data?.exists) return { ok: false, error: "room-not-found" }
            if (data.status === "offline") return { ok: false, error: "room-expired" }
            return { ok: true, room: data }
        } catch {
            return { ok: false, error: "coordinator_unavailable" }
        }
    }

    async function discordTokenRequest(params) {
        const clientId = env.DISCORD_CLIENT_ID || DISCORD_CLIENT_ID
        const secret = env.DISCORD_CLIENT_SECRET || ""
        if (!secret) return { ok: false, status: 503, error: "discord_not_configured" }
        const body = new URLSearchParams(params)
        const basic = Buffer.from(`${clientId}:${secret}`).toString("base64")
        const response = await fetchImpl(`${DISCORD_API}/oauth2/token`, {
            method: "POST",
            headers: {
                "Content-Type": "application/x-www-form-urlencoded",
                Authorization: `Basic ${basic}`
            },
            body: body.toString(),
            signal: AbortSignal.timeout(8000)
        })
        const data = await response.json().catch(() => ({}))
        if (!response.ok) {
            const error = data?.error === "invalid_grant" ? "invalid_grant" : "discord_token_failed"
            return { ok: false, status: response.status === 400 && data?.error === "invalid_grant" ? 401 : 502, error }
        }
        return { ok: true, data }
    }

    router.get("/counts", async (req, res, next) => {
        try {
            const counts = await globalCounts()
            const id = await identify(req)
            if (id?.kind === "account") Object.assign(counts, await friendPresence(id))
            if (id) counts.authenticated = id.kind === "account"
            res.json({ success: true, ...counts })
        } catch (error) { next(error) }
    })

    router.post("/guest", guestRateLimit, async (req, res, next) => {
        try {
            const token = crypto.randomBytes(32).toString("base64url")
            await query(
                "INSERT INTO social_guest_sessions(token_hash, expires_at) VALUES ($1, NOW() + INTERVAL '24 hours')",
                [sha256(token)]
            )
            res.json({ success: true, guest_token: token, expires_in: 86400 })
        } catch (error) { next(error) }
    })

    router.post("/presence/heartbeat", async (req, res, next) => {
        try {
            const id = await identify(req)
            if (!id) return res.status(401).json({ success: false, message: "presence token required" })
            const b = req.body || {}
            if (!validSessionId(b.session_id)) return res.status(400).json({ success: false, message: "invalid session" })
            const state = b.state === "playing" ? "playing" : "menu"
            const visibility = b.visibility === "invisible" ? "invisible" : "visible"
            const roomCode = boundedText(b.room_code, 32).toUpperCase()
            const hostSessionId = boundedText(b.host_session_id, 160)
            const hostHash = hostSessionId ? sha256(hostSessionId) : ""
            const map = boundedText(b.map, 80)
            const gamemode = boundedText(b.gamemode, 80)
            const serverName = boundedText(b.server_name, 120)
            const players = boundedInt(b.players, 999)
            const maxPlayers = boundedInt(b.max_players, 999)
            const protocol = boundedInt(b.protocol_version, 1_000_000)
            const shareDetails = b.share_details !== false && visibility === "visible"
            const allowFriends = b.allow_friends_join !== false && visibility === "visible"
            const allowDiscord = b.allow_discord_join !== false && visibility === "visible"
            await query(
                `INSERT INTO social_presence_sessions
                 (identity, user_id, session_id, state, room_code, host_session_id_hash, map, gamemode,
                  server_name, players, max_players, share_details, allow_friends_join, allow_discord_join,
                  visibility, protocol_version, last_heartbeat_at, expires_at, left_at)
                 VALUES ($1,$2,$3,$4,$5,$6,$7,$8,$9,$10,$11,$12,$13,$14,$15,$16,NOW(),NOW() + ($17 * INTERVAL '1 millisecond'),NULL)
                 ON CONFLICT (identity, session_id) DO UPDATE SET
                   user_id = EXCLUDED.user_id, state = EXCLUDED.state, room_code = EXCLUDED.room_code,
                   host_session_id_hash = EXCLUDED.host_session_id_hash, map = EXCLUDED.map,
                   gamemode = EXCLUDED.gamemode, server_name = EXCLUDED.server_name,
                   players = EXCLUDED.players, max_players = EXCLUDED.max_players,
                   share_details = EXCLUDED.share_details, allow_friends_join = EXCLUDED.allow_friends_join,
                   allow_discord_join = EXCLUDED.allow_discord_join, visibility = EXCLUDED.visibility,
                   protocol_version = EXCLUDED.protocol_version, last_heartbeat_at = NOW(),
                   expires_at = NOW() + ($17 * INTERVAL '1 millisecond'), left_at = NULL`,
                [id.identity, id.userId, b.session_id, state, roomCode, hostHash, map, gamemode,
                 serverName, players, maxPlayers, shareDetails, allowFriends, allowDiscord,
                 visibility, protocol, SOCIAL_TTL_MS]
            )
            if (visibility === "invisible" && id.userId) {
                // Invisible is an account-level privacy choice for all devices.
                await query(
                    "UPDATE social_presence_sessions SET visibility = 'invisible' WHERE user_id = $1 AND left_at IS NULL",
                    [id.userId]
                )
            }
            if (visibility === "invisible" || state !== "playing" || !allowFriends) {
                await query(
                    `UPDATE social_join_references SET revoked_at = NOW()
                     WHERE host_user_id = $1 AND revoked_at IS NULL`,
                    [id.userId]
                )
            }
            if (id.kind === "account" && state !== "playing") {
                // Menu state should not keep a stale playable host reference alive.
                if (b.keep_join_ref !== true) {
                    await query(
                        "UPDATE social_join_references SET revoked_at = NOW() WHERE host_user_id = $1 AND revoked_at IS NULL",
                        [id.userId]
                    )
                }
            }
            res.json({ success: true, online_players: (await globalCounts()).online_players, ttl_ms: SOCIAL_TTL_MS })
        } catch (error) { next(error) }
    })

    router.post("/presence/leave", async (req, res, next) => {
        try {
            const id = await identify(req)
            if (!id) return res.status(401).json({ success: false, message: "presence token required" })
            const sessionId = req.body?.session_id
            if (!validSessionId(sessionId)) return res.status(400).json({ success: false, message: "invalid session" })
            await query(
                `UPDATE social_presence_sessions SET left_at = NOW(), expires_at = NOW()
                 WHERE identity = $1 AND session_id = $2`,
                [id.identity, sessionId]
            )
            if (id.kind === "account") {
                await query(
                    "UPDATE social_join_references SET revoked_at = NOW() WHERE host_user_id = $1 AND revoked_at IS NULL",
                    [id.userId]
                )
            }
            res.json({ success: true })
        } catch (error) { next(error) }
    })

    router.get("/friends/presence", async (req, res, next) => {
        try {
            const id = await requireAccount(req)
            if (!id) return res.status(401).json({ success: false, message: "signed in MiMITA account required" })
            const counts = await globalCounts()
            const presence = await friendPresence(id)
            res.json({ success: true, ...counts, ...presence })
        } catch (error) { next(error) }
    })

    router.post("/join-references", auth, linkRateLimit, async (req, res, next) => {
        try {
            const b = req.body || {}
            const roomCode = boundedText(b.room_code, 32).toUpperCase()
            const hostSessionId = boundedText(b.host_session_id, 160)
            if (!roomCode || !hostSessionId) {
                return res.status(400).json({ success: false, message: "room_code and host_session_id required" })
            }
            if (b.password_protected) {
                return res.json({ success: false, error_code: "private_password_room" })
            }
            if (b.share === false || b.allow_discord_join === false) {
                return res.json({ success: false, error_code: "sharing_disabled" })
            }
            const verify = await verifyHostRoom(roomCode, hostSessionId)
            if (!verify.ok) {
                const status = verify.error === "coordinator_unavailable" ? 503 : 409
                return res.status(status).json({ success: false, error_code: verify.error })
            }
            const room = verify.room
            const token = crypto.randomBytes(24).toString("base64url")
            const refId = sha256(token).slice(0, 16)
            await query(
                `INSERT INTO social_join_references
                 (token_hash, ref_id, room_code, host_user_id, host_session_id_hash, server_name, map, gamemode,
                  password_protected, players, max_players, protocol_version, allow_friends_join,
                  allow_discord_join, expires_at)
                 VALUES ($1,$2,$3,$4,$5,$6,$7,$8,$9,$10,$11,$12,$13,$14,NOW() + ($15 * INTERVAL '1 millisecond'))`,
                [sha256(token), refId, roomCode, req.user.id, sha256(hostSessionId),
                 boundedText(room.server_name || b.server_name, 120),
                 boundedText(room.map || b.map, 80),
                 boundedText(room.gamemode || b.gamemode, 80),
                 Boolean(room.password_protected),
                 boundedInt(room.players, 999), boundedInt(room.max_players, 999),
                 boundedInt(room.protocol_version || b.protocol_version, 1_000_000),
                 b.allow_friends_join !== false, true, JOIN_REF_TTL_MS]
            )
            res.json({
                success: true, join_ref: token, ref_id: refId,
                expires_in_ms: JOIN_REF_TTL_MS, refresh_after_ms: 60_000,
                room_code: roomCode, server_name: room.server_name || "",
                map: room.map || "", gamemode: room.gamemode || ""
            })
        } catch (error) { next(error) }
    })

    router.post("/join-references/revoke", auth, async (req, res, next) => {
        try {
            const roomCode = boundedText(req.body?.room_code, 32).toUpperCase()
            const result = roomCode
                ? await query(
                    `UPDATE social_join_references SET revoked_at = NOW()
                     WHERE host_user_id = $1 AND room_code = $2 AND revoked_at IS NULL`, [req.user.id, roomCode])
                : await query(
                    "UPDATE social_join_references SET revoked_at = NOW() WHERE host_user_id = $1 AND revoked_at IS NULL",
                    [req.user.id])
            res.json({ success: true, revoked: Number(result.rowCount || 0) })
        } catch (error) { next(error) }
    })

    async function admissionFromRef(ref, viewer, options = {}) {
        const mut = mutation()
        if (!ref) return { ok: false, reason_code: "not_found" }
        if (ref.revoked_at) return { ok: false, reason_code: "revoked" }
        if (mut !== "accept_expired_ref" && new Date(ref.expires_at).getTime() <= Date.now())
            return { ok: false, reason_code: "expired" }
        const allowColumn = options.discord_join ? "allow_discord_join" : "allow_friends_join"
        const hostLease = await query(
            `SELECT * FROM social_presence_sessions
             WHERE user_id = $1 AND room_code = $2 AND state = 'playing'
               AND left_at IS NULL AND expires_at > NOW() AND visibility = 'visible'
               AND ${allowColumn} = TRUE
             ORDER BY last_heartbeat_at DESC LIMIT 1`,
            [ref.host_user_id, ref.room_code]
        )
        if (!hostLease.rowCount) return { ok: false, reason_code: "room_gone" }
        if (viewer?.kind === "account") {
            const blocked = await query(
                `SELECT 1 FROM blocks
                 WHERE (blocker_id = $1 AND blocked_id = $2) OR (blocker_id = $2 AND blocked_id = $1) LIMIT 1`,
                [ref.host_user_id, viewer.userId]
            )
            if (blocked.rowCount) return { ok: false, reason_code: "blocked" }
        }
        const lookup = await coordinatorLookup(ref.room_code)
        if (!lookup.ok) {
            return { ok: false, reason_code: lookup.error === "coordinator_unavailable" ? "coordinator_unavailable" : "room_gone" }
        }
        const room = lookup.room
        if (room.ready === false) return { ok: false, reason_code: "room_gone" }
        if (mut !== "skip_full_check" &&
            Number(room.players || 0) >= Number(room.max_players || 0) && Number(room.max_players || 0) > 0) {
            return { ok: false, reason_code: "full" }
        }
        if (mut !== "skip_version_check" && options.protocolVersion &&
            Number(room.protocol_version || 0) > 0 &&
            Number(room.protocol_version) !== Number(options.protocolVersion)) {
            return { ok: false, reason_code: "incompatible_version" }
        }
        if (room.password_protected || ref.password_protected) {
            if (!options.allowPassword) return { ok: false, reason_code: "password_required" }
        }
        return {
            ok: true,
            reason_code: "ok",
            room: {
                room_code: ref.room_code,
                server_name: ref.server_name || room.server_name || "",
                map: ref.map || room.map || "",
                gamemode: ref.gamemode || room.gamemode || "",
                password_protected: Boolean(room.password_protected || ref.password_protected),
                players: Number(room.players ?? ref.players ?? 0),
                max_players: Number(room.max_players ?? ref.max_players ?? 0),
                protocol_version: Number(room.protocol_version ?? ref.protocol_version ?? 0)
            }
        }
    }

    router.post("/join/resolve", joinRateLimit, async (req, res, next) => {
        try {
            const joinRef = boundedText(req.body?.join_ref, 160)
            if (!joinRef) return res.status(400).json({ success: false, outcome: "rejected", reason_code: "not_found" })
            const viewer = await identify(req)
            const tokenHash = sha256(joinRef)
            const rows = await query(
                "SELECT * FROM social_join_references WHERE token_hash = $1 LIMIT 1", [tokenHash])
            const result = await admissionFromRef(rows.rows[0], viewer, {
                discord_join: true,
                protocolVersion: boundedInt(req.body?.protocol_version, 1_000_000),
                allowPassword: false
            })
            if (!result.ok) {
                return res.json({
                    success: false, outcome: "rejected", reason_code: result.reason_code,
                    room_code: rows.rows[0]?.room_code || "",
                    server_name: rows.rows[0]?.server_name || "",
                    password_protected: Boolean(rows.rows[0]?.password_protected)
                })
            }
            res.json({ success: true, outcome: "accepted", reason_code: "ok", ...result.room })
        } catch (error) { next(error) }
    })

    router.post("/join/request", auth, joinRateLimit, async (req, res, next) => {
        try {
            const targetId = Number(req.body?.target_user_id)
            if (!Number.isInteger(targetId) || targetId <= 0) {
                return res.status(400).json({ success: false, outcome: "rejected", reason_code: "invalid_target" })
            }
            if (targetId === Number(req.user.id)) {
                return res.json({ success: false, outcome: "rejected", reason_code: "self" })
            }
            const friend = await query(ACCEPTED_FRIEND_SQL, [req.user.id, targetId])
            if (!friend.rowCount) {
                return res.json({ success: false, outcome: "rejected", reason_code: "not_friend" })
            }
            const lease = await query(
                `SELECT * FROM social_presence_sessions
                 WHERE user_id = $1 AND state = 'playing' AND left_at IS NULL
                   AND expires_at > NOW() AND visibility = 'visible' AND room_code <> ''
                 ORDER BY last_heartbeat_at DESC LIMIT 1`,
                [targetId]
            )
            if (!lease.rowCount) return res.json({ success: false, outcome: "rejected", reason_code: "not_playing" })
            const active = lease.rows[0]
            if (!active.allow_friends_join) {
                return res.json({ success: false, outcome: "rejected", reason_code: "private" })
            }
            const refs = await query(
                `SELECT * FROM social_join_references
                 WHERE room_code = $1 AND revoked_at IS NULL AND expires_at > NOW()
                 ORDER BY created_at DESC LIMIT 1`,
                [active.room_code]
            )
            if (!refs.rowCount) return res.json({ success: false, outcome: "rejected", reason_code: "room_gone" })
            const result = await admissionFromRef(refs.rows[0], { kind: "account", userId: Number(req.user.id) }, {
                discord_join: false,
                protocolVersion: boundedInt(req.body?.protocol_version, 1_000_000),
                allowPassword: true
            })
            if (!result.ok) {
                return res.json({ success: false, outcome: "rejected", reason_code: result.reason_code })
            }
            res.json({ success: true, outcome: "accepted", reason_code: "ok", ...result.room })
        } catch (error) { next(error) }
    })

    router.get("/discord/link", auth, async (req, res, next) => {
        try {
            const result = await query(
                `SELECT discord_user_id, discord_username, linked_at FROM discord_account_links
                 WHERE user_id = $1 AND revoked_at IS NULL`, [req.user.id])
            if (!result.rowCount) return res.json({ success: true, linked: false })
            res.json({
                success: true, linked: true,
                discord_user_id: result.rows[0].discord_user_id,
                discord_username: result.rows[0].discord_username,
                linked_at: result.rows[0].linked_at
            })
        } catch (error) { next(error) }
    })

    router.post("/discord/link", auth, linkRateLimit, async (req, res, next) => {
        try {
            const code = boundedText(req.body?.code, 512)
            const codeVerifier = boundedText(req.body?.code_verifier, 256)
            const redirectUri = boundedText(req.body?.redirect_uri, 256) || "http://127.0.0.1/callback"
            if (!code || !codeVerifier) return res.status(400).json({ success: false, message: "code and code_verifier required" })
            const token = await discordTokenRequest({
                grant_type: "authorization_code",
                code,
                code_verifier: codeVerifier,
                redirect_uri: redirectUri
            })
            if (!token.ok) return res.status(token.status).json({ success: false, error_code: token.error })
            const accessToken = token.data.access_token || ""
            const refreshToken = token.data.refresh_token || ""
            const expiresIn = Number(token.data.expires_in || 604800)
            const userResponse = await fetchImpl(`${DISCORD_API}/users/@me`, {
                headers: { Authorization: `Bearer ${accessToken}` },
                signal: AbortSignal.timeout(6000)
            })
            if (!userResponse.ok) return res.status(502).json({ success: false, error_code: "discord_user_failed" })
            const discordUser = await userResponse.json()
            if (!discordUser?.id) return res.status(502).json({ success: false, error_code: "discord_user_failed" })
            const existing = await query(
                "SELECT user_id FROM discord_account_links WHERE discord_user_id = $1 AND revoked_at IS NULL LIMIT 1",
                [String(discordUser.id)])
            if (existing.rowCount && Number(existing.rows[0].user_id) !== Number(req.user.id)) {
                return res.status(409).json({ success: false, error_code: "discord_already_linked" })
            }
            await query(
                `INSERT INTO discord_account_links
                 (user_id, discord_user_id, discord_username, refresh_token_enc, access_token_enc,
                  token_expires_at, revoked_at, linked_at, updated_at)
                 VALUES ($1,$2,$3,$4,$5,NOW() + ($6 * INTERVAL '1 second'),NULL,NOW(),NOW())
                 ON CONFLICT (user_id) DO UPDATE SET
                   discord_user_id = EXCLUDED.discord_user_id,
                   discord_username = EXCLUDED.discord_username,
                   refresh_token_enc = EXCLUDED.refresh_token_enc,
                   access_token_enc = EXCLUDED.access_token_enc,
                   token_expires_at = EXCLUDED.token_expires_at,
                   revoked_at = NULL, linked_at = NOW(), updated_at = NOW()`,
                [req.user.id, String(discordUser.id), boundedText(discordUser.username, 80),
                 encryptSecret(refreshToken, env), encryptSecret(accessToken, env), expiresIn])
            res.json({
                success: true, linked: true,
                discord_user_id: String(discordUser.id),
                discord_username: boundedText(discordUser.username, 80),
                access_token: accessToken,
                expires_in: expiresIn
            })
        } catch (error) { next(error) }
    })

    router.post("/discord/token", auth, async (req, res, next) => {
        try {
            const result = await query(
                `SELECT * FROM discord_account_links WHERE user_id = $1 AND revoked_at IS NULL`,
                [req.user.id])
            if (!result.rowCount) return res.status(404).json({ success: false, error_code: "not_linked" })
            const row = result.rows[0]
            const refreshToken = decryptSecret(row.refresh_token_enc, env)
            if (!refreshToken) {
                await query("UPDATE discord_account_links SET revoked_at = NOW() WHERE user_id = $1", [req.user.id])
                return res.status(401).json({ success: false, error_code: "invalid_grant" })
            }
            const refreshed = await discordTokenRequest({
                grant_type: "refresh_token", refresh_token: refreshToken })
            if (!refreshed.ok) {
                if (refreshed.error === "invalid_grant") {
                    await query(
                        `UPDATE discord_account_links SET revoked_at = NOW(), refresh_token_enc = '', access_token_enc = ''
                         WHERE user_id = $1`, [req.user.id])
                }
                return res.status(refreshed.status).json({ success: false, error_code: refreshed.error })
            }
            const accessToken = refreshed.data.access_token || ""
            const nextRefresh = refreshed.data.refresh_token || refreshToken
            const expiresIn = Number(refreshed.data.expires_in || 604800)
            await query(
                `UPDATE discord_account_links SET refresh_token_enc = $2, access_token_enc = $3,
                   token_expires_at = NOW() + ($4 * INTERVAL '1 second'), updated_at = NOW()
                 WHERE user_id = $1`,
                [req.user.id, encryptSecret(nextRefresh, env), encryptSecret(accessToken, env), expiresIn])
            res.json({
                success: true, access_token: accessToken, expires_in: expiresIn,
                discord_user_id: row.discord_user_id, discord_username: row.discord_username
            })
        } catch (error) { next(error) }
    })

    router.delete("/discord/link", auth, async (req, res, next) => {
        try {
            const result = await query(
                "SELECT refresh_token_enc FROM discord_account_links WHERE user_id = $1 AND revoked_at IS NULL",
                [req.user.id])
            if (result.rowCount) {
                const refreshToken = decryptSecret(result.rows[0].refresh_token_enc, env)
                if (refreshToken && env.DISCORD_CLIENT_SECRET) {
                    try {
                        const clientId = env.DISCORD_CLIENT_ID || DISCORD_CLIENT_ID
                        const basic = Buffer.from(`${clientId}:${env.DISCORD_CLIENT_SECRET}`).toString("base64")
                        await fetchImpl(`${DISCORD_API}/oauth2/token/revoke`, {
                            method: "POST",
                            headers: {
                                "Content-Type": "application/x-www-form-urlencoded",
                                Authorization: `Basic ${basic}`
                            },
                            body: new URLSearchParams({ token: refreshToken }).toString(),
                            signal: AbortSignal.timeout(5000)
                        })
                    } catch { /* best effort; local unlink still completes */ }
                }
                if (mutation() !== "no_revoke_on_unlink") {
                    await query(
                        `UPDATE social_join_references SET revoked_at = NOW() WHERE host_user_id = $1 AND revoked_at IS NULL`,
                        [req.user.id])
                    await query("DELETE FROM discord_account_links WHERE user_id = $1", [req.user.id])
                }
            }
            res.json({ success: true, unlinked: true })
        } catch (error) { next(error) }
    })

    return router
}

export default createSocialRouter
