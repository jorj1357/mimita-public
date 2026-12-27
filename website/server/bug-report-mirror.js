export async function mirrorBugReport(category) {
    const url = process.env.MIMITA_BUG_DISCORD_WEBHOOK_URL
    if (!url) return
    try {
        const response = await fetch(url, {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({
                content: `MiMITA bug report: ${category}`,
                allowed_mentions: { parse: [] }
            }),
            signal: AbortSignal.timeout(5000)
        })
        if (!response.ok) console.error("[BUG MIRROR] Discord status", response.status)
    } catch {
        console.error("[BUG MIRROR] Discord delivery failed")
    }
}
