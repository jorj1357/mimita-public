// R-SOCIAL-DISCORD-01. Confirm the configured Twitch channel is live via Helix.
export function twitchAlertConfig(env) {
    if (env.MIMITA_TWITCH_LIVE_ALERTS_ENABLED !== "true") return null
    const clientId = env.MIMITA_TWITCH_CLIENT_ID
    const clientSecret = env.MIMITA_TWITCH_CLIENT_SECRET
    const login = (env.MIMITA_TWITCH_CHANNEL_LOGIN || "").toLowerCase()
    if (!clientId || !clientSecret || !/^[a-z0-9_]{1,25}$/.test(login)) return null
    return { clientId, clientSecret, login }
}

export function createTwitchLiveAlerts(config, events, { fetchImpl = fetch, log = console.log,
    now = Date.now } = {}) {
    let token, expires = 0, timer, running = false
    async function poll() {
        if (running) return
        running = true
        try {
            if (!token || now() >= expires) {
                const response = await fetchImpl("https://id.twitch.tv/oauth2/token", {
                    method: "POST", body: new URLSearchParams({ client_id: config.clientId,
                        client_secret: config.clientSecret, grant_type: "client_credentials" }),
                    signal: AbortSignal.timeout(10000) })
                if (!response.ok) throw new Error("token")
                const data = await response.json()
                if (!data.access_token || !Number.isFinite(data.expires_in)) throw new Error("token")
                token = data.access_token
                expires = now() + Math.max(0, data.expires_in - 60) * 1000
            }
            const url = new URL("https://api.twitch.tv/helix/streams")
            url.searchParams.set("user_login", config.login)
            const response = await fetchImpl(url, { headers: {
                "Client-Id": config.clientId, Authorization: `Bearer ${token}` },
                signal: AbortSignal.timeout(10000) })
            if (response.status === 401) { token = undefined; throw new Error("token") }
            if (!response.ok) throw new Error("streams")
            const result = await response.json()
            if (!Array.isArray(result.data)) throw new Error("streams")
            for (const stream of result.data) {
                if (stream.type !== "live" || stream.user_login?.toLowerCase() !== config.login ||
                    !/^\d+$/.test(stream.id || "") || !Number.isFinite(Date.parse(stream.started_at))) continue
                await events.accept({ platform: "twitch", kind: "live_started", id: stream.id,
                    title: (stream.title || "MiMITA live").slice(0, 256),
                    url: `https://www.twitch.tv/${config.login}`, time: stream.started_at })
            }
            await events.drain()
        } catch {
            log(JSON.stringify({ event: "twitch.live.failed" }))
        } finally { running = false }
    }
    function start() {
        if (timer) return
        void poll()
        timer = setInterval(() => { void poll() }, 60000)
        timer.unref()
    }
    function stop() { if (timer) clearInterval(timer); timer = undefined }
    return { poll, start, stop }
}
