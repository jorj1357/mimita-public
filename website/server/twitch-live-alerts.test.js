import test from "node:test"
import assert from "node:assert/strict"
import { twitchAlertConfig, createTwitchLiveAlerts } from "./twitch-live-alerts.js"

test("only confirmed live streams from the configured channel are submitted", async () => {
    assert.equal(twitchAlertConfig({}), null)
    const accepted = []
    const worker = createTwitchLiveAlerts({ clientId: "id", clientSecret: "secret", login: "mimita" }, {
        accept: async event => accepted.push(event), drain: async () => {}
    }, { log: () => {}, fetchImpl: async url => {
        if (String(url).includes("oauth2")) return { ok: true,
            json: async () => ({ access_token: "token", expires_in: 3600 }) }
        return { ok: true, json: async () => ({ data: [
            { id: "123", type: "live", user_login: "mimita", title: "Playing", started_at: "2027-01-01T00:00:00Z" },
            { id: "456", type: "live", user_login: "other", started_at: "2027-01-01T00:00:00Z" }
        ] }) }
    } })
    await worker.poll()
    assert.equal(accepted.length, 1)
    assert.equal(accepted[0].kind, "live_started")
    assert.equal(accepted[0].url, "https://www.twitch.tv/mimita")
})
