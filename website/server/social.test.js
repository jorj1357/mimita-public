import test from "node:test"
import assert from "node:assert/strict"
import express from "express"
import request from "supertest"
import { PGlite } from "@electric-sql/pglite"
import { readFile } from "node:fs/promises"
import { createSocialRouter } from "./social.js"
import { hashToken } from "./authCore.js"
import { sessionSecret } from "./session.js"

async function setup() {
    const db = new PGlite()
    await db.exec(`
        CREATE TABLE users(id BIGSERIAL PRIMARY KEY, username TEXT, display_name TEXT, avatar_url TEXT,
            supporter_tier TEXT DEFAULT 'free', role TEXT DEFAULT 'user', last_seen_at TIMESTAMPTZ,
            deleted_at TIMESTAMPTZ);
        CREATE TABLE sessions(id BIGSERIAL PRIMARY KEY, user_id BIGINT, token_hash TEXT, revoked_at TIMESTAMPTZ,
            expires_at TIMESTAMPTZ DEFAULT NOW() + INTERVAL '1 day');
        CREATE TABLE friendships(id BIGSERIAL PRIMARY KEY, requester_id BIGINT, addressee_id BIGINT, status TEXT,
            accepted_at TIMESTAMPTZ);
        CREATE TABLE blocks(id BIGSERIAL PRIMARY KEY, blocker_id BIGINT, blocked_id BIGINT);
        CREATE TABLE game_stats(user_id BIGINT, total_xp INT DEFAULT 0, gold INT DEFAULT 0,
            lifetime_player_kills INT DEFAULT 0, lifetime_deaths INT DEFAULT 0);
        INSERT INTO users(id, username, display_name) VALUES (1,'alice','Alice'),(2,'bob','Bob'),(3,'carol','Carol');
        INSERT INTO friendships(requester_id, addressee_id, status, accepted_at) VALUES (1,2,'accepted',NOW());
        INSERT INTO sessions(user_id, token_hash) VALUES
            (1,'${hashToken("alice-token", sessionSecret)}'),
            (2,'${hashToken("bob-token", sessionSecret)}'),
            (3,'${hashToken("carol-token", sessionSecret)}');
    `)
    await db.exec(await readFile(new URL("./migrations/011_discord_social.sql", import.meta.url), "utf8"))
    const coordinatorRoom = {
        exists: true, status: "online", ready: true, room_code: "ROOM123", server_name: "Test",
        map: "rl_arena", gamemode: "sandbox", players: 1, max_players: 8, password_protected: false,
        protocol_version: 7
    }
    const calls = []
    const fetchImpl = async (url, options = {}) => {
        calls.push({ url: String(url), body: options.body })
        if (String(url).includes("/ice/verify-host")) {
            const body = JSON.parse(options.body || "{}")
            return { ok: true, json: async () => body.host_session_id === "host-secret"
                ? { ok: true, ...coordinatorRoom } : { ok: false, error: "host-not-authorized" } }
        }
        if (String(url).includes("/ice/lookup")) {
            return { ok: true, json: async () => coordinatorRoom }
        }
        if (String(url).includes("discord.com/api/v10/oauth2/token")) {
            const params = new URLSearchParams(options.body || "")
            if (params.get("grant_type") === "refresh_token" && params.get("refresh_token") === "bad-refresh") {
                return { ok: false, status: 400, json: async () => ({ error: "invalid_grant" }) }
            }
            return { ok: true, json: async () => ({
                access_token: "discord-access", refresh_token: "discord-refresh", expires_in: 604800
            }) }
        }
        if (String(url).includes("discord.com/api/v10/users/@me")) {
            return { ok: true, json: async () => ({ id: "999", username: "alice_d" }) }
        }
        return { ok: true, json: async () => ({}) }
    }
    const app = express()
    app.use(express.json())
    app.use("/api/social", createSocialRouter({
        auth: (req, res, next) => {
            const tokenMap = { "alice-token": 1, "bob-token": 2, "carol-token": 3 }
            const bearer = String(req.headers.authorization || "").replace(/^Bearer\s+/i, "")
            const id = Number(req.header("test-user")) || tokenMap[bearer] || 0
            if (!id) return res.status(401).json({ success: false })
            req.user = { id }
            next()
        },
        query: (sql, args) => db.query(sql, args),
        fetchImpl,
        env: { DISCORD_CLIENT_SECRET: "test-secret", SOCIAL_TOKEN_KEY: "test-key" },
        coordinatorUrl: "http://coordinator.local"
    }))
    const call = (method, path, token) => {
        const req = request(app)[method]("/api/social" + path)
        return token ? req.set("Authorization", `Bearer ${token}`) : req
    }
    return { db, call, calls, coordinatorRoom }
}

async function heartbeat(call, token, body) {
    return call("post", "/presence/heartbeat", token).send({
        session_id: "sess-1", state: "menu", visibility: "visible", ...body
    })
}

test("presence leases deduplicate accounts, expire, honor invisible and friend privacy", async () => {
    const { db, call } = await setup()
    try {
        assert.equal((await heartbeat(call, "alice-token", {})).status, 200)
        await heartbeat(call, "alice-token", { session_id: "sess-2", state: "playing", room_code: "ROOM123",
            map: "rl_arena", gamemode: "sandbox", players: 1, max_players: 8 })
        await heartbeat(call, "bob-token", { state: "playing", room_code: "ROOM123", map: "secret_map",
            gamemode: "secret_mode", share_details: false, players: 2, max_players: 8 })
        await heartbeat(call, "carol-token", {})
        let counts = (await call("get", "/counts")).body
        assert.equal(counts.online_players, 3)
        let friends = (await call("get", "/friends/presence", "bob-token")).body
        assert.equal(friends.mimita_friends_online, 1)
        assert.equal(friends.friends_playing_mimita, 1)
        assert.equal(friends.friends[0].join_available, true)
        // Carol sees nobody online among accepted friends (no friendship row).
        friends = (await call("get", "/friends/presence", "carol-token")).body
        assert.equal(friends.friends.length, 0)
        // Invisible hides from global and friend counts.
        await heartbeat(call, "alice-token", { visibility: "invisible" })
        counts = (await call("get", "/counts")).body
        assert.equal(counts.online_players, 2)
        // Expire Bob by moving clock in row; counts drop without waiting.
        await db.query("UPDATE social_presence_sessions SET expires_at = NOW() - INTERVAL '1 second' WHERE user_id = 2")
        counts = (await call("get", "/counts")).body
        assert.equal(counts.online_players, 1)
        // Leave is immediate.
        await call("post", "/presence/leave", "carol-token").send({ session_id: "sess-1" })
        counts = (await call("get", "/counts")).body
        assert.equal(counts.online_players, 0)
        // Private details are never projected.
        await db.query("UPDATE social_presence_sessions SET expires_at = NOW() + INTERVAL '45 seconds' WHERE user_id = 2")
        await heartbeat(call, "alice-token", { visibility: "visible" })
        friends = (await call("get", "/friends/presence", "alice-token")).body
        assert.equal(friends.friends[0].map, "")
        assert.equal(friends.friends[0].gamemode, "")
        assert.equal(friends.friends[0].join_available, false)
    } finally { await db.close() }
})

test("join references expire, revoke, block, and check full/incompatible/password admission", async () => {
    const { db, call, coordinatorRoom } = await setup()
    try {
        await heartbeat(call, "bob-token", { state: "playing", room_code: "ROOM123", map: "rl_arena",
            gamemode: "sandbox", players: 1, max_players: 8, protocol_version: 7 })
        const created = (await call("post", "/join-references", null).set("test-user", "2").send({
            room_code: "ROOM123", host_session_id: "host-secret", share: true
        })).body
        assert.equal(created.success, true)
        assert.ok(created.join_ref.length >= 16)
        let resolved = (await call("post", "/join/resolve", "alice-token").send({
            join_ref: created.join_ref, protocol_version: 7
        })).body
        assert.equal(resolved.outcome, "accepted")
        assert.equal(resolved.room_code, "ROOM123")
        // Full and incompatible checks.
        coordinatorRoom.players = 8
        resolved = (await call("post", "/join/resolve", "alice-token").send({ join_ref: created.join_ref })).body
        assert.equal(resolved.reason_code, "full")
        coordinatorRoom.players = 1
        resolved = (await call("post", "/join/resolve", "alice-token").send({
            join_ref: created.join_ref, protocol_version: 6 })).body
        assert.equal(resolved.reason_code, "incompatible_version")
        coordinatorRoom.password_protected = true
        resolved = (await call("post", "/join/resolve", "alice-token").send({ join_ref: created.join_ref })).body
        assert.equal(resolved.reason_code, "password_required")
        coordinatorRoom.password_protected = false
        // Blocked friend cannot see or join.
        await db.query("INSERT INTO blocks(blocker_id, blocked_id) VALUES (2, 1)")
        const blockedView = (await call("get", "/friends/presence", "alice-token")).body
        assert.equal(blockedView.friends.length, 0)
        resolved = (await call("post", "/join/resolve", "alice-token").send({ join_ref: created.join_ref })).body
        assert.equal(resolved.reason_code, "blocked")
        await db.query("DELETE FROM blocks")
        // Expired reference.
        await db.query("UPDATE social_join_references SET expires_at = NOW() - INTERVAL '1 second'")
        resolved = (await call("post", "/join/resolve", "alice-token").send({ join_ref: created.join_ref })).body
        assert.equal(resolved.reason_code, "expired")
        assert.equal(resolved.outcome, "rejected")
        // In-game friend request requires friendship and returns metadata; password prompts are allowed.
        await call("post", "/join-references", null).set("test-user", "2").send({
            room_code: "ROOM123", host_session_id: "host-secret"
        })
        const rejectedUnknown = (await call("post", "/join/request", "carol-token").send({ target_user_id: 2 })).body
        assert.equal(rejectedUnknown.reason_code, "not_friend")
        coordinatorRoom.password_protected = true
        const requested = (await call("post", "/join/request", "alice-token").send({ target_user_id: 2 })).body
        assert.equal(requested.outcome, "accepted")
        assert.equal(requested.password_protected, true)
    } finally { await db.close() }
})

test("Discord OAuth link stores encrypted tokens, refreshes, handles invalid_grant and unlinks", async () => {
    const { db, call, calls } = await setup()
    try {
        const linked = (await call("post", "/discord/link", null).set("test-user", "1").send({
            code: "abc", code_verifier: "verifier", redirect_uri: "http://127.0.0.1/callback"
        })).body
        assert.equal(linked.success, true)
        assert.equal(linked.discord_user_id, "999")
        assert.equal(linked.access_token, "discord-access")
        const stored = await db.query("SELECT refresh_token_enc FROM discord_account_links WHERE user_id = 1")
        assert.ok(stored.rows[0].refresh_token_enc)
        assert.ok(!stored.rows[0].refresh_token_enc.includes("discord-refresh"))
        assert.equal((await call("get", "/discord/link", null).set("test-user", "1")).body.linked, true)
        const refreshed = (await call("post", "/discord/token", null).set("test-user", "1")).body
        assert.equal(refreshed.success, true)
        assert.equal(refreshed.access_token, "discord-access")
        // Duplicate Discord identity cannot link another MiMITA account.
        const duplicate = await call("post", "/discord/link", null).set("test-user", "2").send({
            code: "abc", code_verifier: "verifier", redirect_uri: "http://127.0.0.1/callback"
        })
        assert.equal(duplicate.status, 409)
        // invalid_grant revokes local link.
        const fakeRefresh = await import("./social.js").then(m => m.encryptSecret("bad-refresh", {
            SOCIAL_TOKEN_KEY: "test-key"
        }))
        await db.query("UPDATE discord_account_links SET refresh_token_enc = $1 WHERE user_id = 1", [fakeRefresh])
        const invalid = await call("post", "/discord/token", null).set("test-user", "1")
        assert.equal(invalid.status, 401)
        assert.equal((await call("get", "/discord/link", null).set("test-user", "1")).body.linked, false)
        // Unlink after a fresh link completes locally.
        const relinked = (await call("post", "/discord/link", null).set("test-user", "1").send({
            code: "abc", code_verifier: "verifier", redirect_uri: "http://127.0.0.1/callback"
        })).body
        assert.equal(relinked.success, true)
        const unlinked = (await call("delete", "/discord/link", null).set("test-user", "1")).body
        assert.equal(unlinked.unlinked, true)
        const after = (await call("get", "/discord/link", null).set("test-user", "1")).body
        assert.equal(after.linked, false)
        assert.ok(calls.some(c => c.url.includes("discord.com")))
    } finally { await db.close() }
})
