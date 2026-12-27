// Owner rule R-ANALYTICS-PRIVACY-01
export function crashSummary(raw = {}) {
    const version = typeof raw.app_version === "string" &&
        /^[A-Za-z0-9][A-Za-z0-9._+-]{0,63}$/.test(raw.app_version)
        ? raw.app_version : "unknown"
    const code = raw.properties?.exception_code ?? raw.event_data?.exception_code
    return {
        version,
        reason: Number.isInteger(code) && code > 0 && code <= 0xffffffff
            ? "Unhandled Windows exception" : "Previous run ended uncleanly",
        exception: Number.isInteger(code) && code > 0 && code <= 0xffffffff
            ? `0x${code.toString(16).toUpperCase()}` : null
    }
}

export function createCrashReporter({ env = process.env, fetchImpl = fetch, now = Date.now } = {}) {
    let nextAllowed = 0
    return async raw => {
        let url
        try { url = new URL(env.MIMITA_CRASH_DISCORD_WEBHOOK_URL) } catch { return "unconfigured" }
        if (url.protocol !== "https:" || url.hostname !== "discord.com" || url.port ||
            url.username || url.password || !/^\/api(?:\/v\d+)?\/webhooks\/\d+\/[A-Za-z0-9._-]+$/.test(url.pathname)) {
            return "unconfigured"
        }
        const time = now()
        if (time < nextAllowed) return "rate_limited"
        nextAllowed = time + 30000
        const summary = crashSummary(raw)
        url.search = ""
        url.searchParams.set("wait", "true")
        try {
            const response = await fetchImpl(url.toString(), {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({
                    content: `MiMITA crash summary\nBuild: ${summary.version}\n${summary.reason}` +
                        (summary.exception ? `\nException: ${summary.exception}` : ""),
                    allowed_mentions: { parse: [] }
                }),
                signal: AbortSignal.timeout(5000)
            })
            if (response.ok) return "delivered"
            console.error("[CRASH DISCORD] delivery failed status=", response.status)
        } catch {
            console.error("[CRASH DISCORD] delivery failed")
        }
        nextAllowed = 0
        return "failed"
    }
}

export const sendCrashToDiscord = createCrashReporter()
