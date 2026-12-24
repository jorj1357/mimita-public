import test from "node:test"
import assert from "node:assert/strict"
import express from "express"
import request from "supertest"
import { PGlite } from "@electric-sql/pglite"
import { readFile } from "node:fs/promises"
import { createReleaseFeed, createReleaseNotificationsRouter, selectPublishedReleases } from "./release-notifications.js"

const unstable = "unstable-" + "a".repeat(40)
const releases = [
    { tag_name: "v2.0.8", published_at: "2026-12-20T00:00:00Z", prerelease: false },
    { tag_name: unstable, published_at: "2026-12-21T00:00:00Z", prerelease: true },
    { tag_name: "v9.0.0", published_at: "2026-12-22T00:00:00Z", draft: true },
    { tag_name: "other", published_at: "2026-12-23T00:00:00Z", prerelease: true }
]

test("selects published channel releases and caches successful fetches", async () => {
    const selected = selectPublishedReleases(releases)
    assert.equal(selected.stable.buildId, "v2.0.8")
    assert.equal(selected.unstable.buildId, unstable)
    let calls = 0
    const feed = createReleaseFeed(async () => {
        calls++
        return { ok: true, json: async () => releases }
    }, () => 1000)
    assert.deepEqual(await feed(), selected)
    await feed()
    assert.equal(calls, 1)
})

test("preferences and acknowledgments are isolated by user and survive reads", async () => {
    const db = new PGlite()
    try {
        await db.exec("CREATE TABLE users(id BIGINT PRIMARY KEY); INSERT INTO users VALUES (1), (2);")
        await db.exec(await readFile(new URL("./migrations/010_release_notifications.sql", import.meta.url), "utf8"))
        const app = express()
        app.use(express.json())
        app.use("/notifications", createReleaseNotificationsRouter({
            auth: (req, res, next) => { req.user = { id: Number(req.header("test-user")) }; next() },
            query: (sql, args) => db.query(sql, args),
            getFeed: async () => selectPublishedReleases(releases)
        }))
        const call = (method, path, user) => request(app)[method]("/notifications" + path).set("test-user", String(user))
        assert.deepEqual((await call("get", "", 1)).body.notifications, [])
        assert.equal((await call("patch", "/preferences/stable", 1).send({ enabled: true })).status, 200)
        assert.equal((await call("patch", "/preferences/other", 1).send({ enabled: true })).status, 400)
        assert.equal((await call("get", "", 1)).body.notifications[0].buildId, "v2.0.8")
        assert.deepEqual((await call("get", "", 2)).body.notifications, [])
        assert.equal((await call("post", "/acknowledge", 2).send({ channel: "stable", buildId: "v2.0.8" })).status, 404)
        assert.equal((await call("post", "/acknowledge", 1).send({ channel: "stable", buildId: "v2.0.8" })).status, 200)
        assert.deepEqual((await call("get", "", 1)).body.notifications, [])
        await call("patch", "/preferences/unstable", 1).send({ enabled: true })
        assert.equal((await call("get", "", 1)).body.notifications[0].buildId, unstable)
    } finally { await db.close() }
})
