import test from "node:test"
import assert from "node:assert/strict"
import express from "express"
import request from "supertest"
import { pool } from "./db.js"

test("legacy crash reports never trigger Discord or storage", async t => {
    const previous = process.env.MIMITA_CRASH_DISCORD_WEBHOOK_URL
    process.env.MIMITA_CRASH_DISCORD_WEBHOOK_URL = "https://discord.com/api/webhooks/123/test-token"
    t.after(() => {
        if (previous === undefined) delete process.env.MIMITA_CRASH_DISCORD_WEBHOOK_URL
        else process.env.MIMITA_CRASH_DISCORD_WEBHOOK_URL = previous
    })
    const network = t.mock.method(globalThis, "fetch", async () => ({ ok: true }))
    const database = t.mock.method(pool, "query", async () => ({ rows: [] }))
    const { default: gameAnalytics } = await import("./gameAnalytics.js")
    const app = express()
    app.use(express.json())
    app.use(gameAnalytics)

    const crash = { event_name: "crash_detected", app_version: "1.2.3", properties: { exception_code: 3221225477 } }
    const onlyCrash = await request(app).post("/events").send({ events: [crash, crash] })
    assert.equal(onlyCrash.status, 202)
    assert.deepEqual(onlyCrash.body, { success: true, accepted: 0, rejected: 2 })
    assert.equal(network.mock.callCount(), 0)
    assert.equal(database.mock.callCount(), 0)

    const mixed = await request(app).post("/events").send({ events: [crash, { event_name: "page_visit" }] })
    assert.equal(mixed.status, 202)
    assert.deepEqual(mixed.body, { success: true, accepted: 1, rejected: 1 })
    assert.equal(network.mock.callCount(), 0)
    assert.ok(database.mock.callCount() > 0)
})
