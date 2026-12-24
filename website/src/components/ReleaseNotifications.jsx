import { useEffect, useState } from "react"
import { apiRequest } from "../lib/api"

export function ReleasePreferences() {
    const [prefs, setPrefs] = useState(null)
    const [message, setMessage] = useState("")
    const [busy, setBusy] = useState(false)
    useEffect(() => {
        apiRequest("/api/release-notifications/preferences")
            .then(data => setPrefs(data.preferences))
            .catch(() => setMessage("Could not load release preferences."))
    }, [])
    async function toggle(channel, enabled) {
        setBusy(true)
        try {
            await apiRequest(`/api/release-notifications/preferences/${channel}`, {
                method: "PATCH", body: JSON.stringify({ enabled })
            })
            setPrefs(current => ({ ...current, [channel]: { ...current[channel], enabled } }))
            window.dispatchEvent(new Event("mimita-release-preferences-changed"))
            setMessage("Release preference saved.")
        } catch { setMessage("Could not save release preference.") }
        finally { setBusy(false) }
    }
    return <section>
        <h3>Release notifications</h3>
        {["stable", "unstable"].map(channel => <label key={channel} className="authToggle">
            <input type="checkbox" disabled={!prefs || busy} checked={prefs?.[channel]?.enabled || false}
                onChange={event => toggle(channel, event.target.checked)} />
            {channel} release pings
        </label>)}
        {message && <p role="status">{message}</p>}
    </section>
}

export default function ReleaseNotifications() {
    const [notifications, setNotifications] = useState([])
    useEffect(() => {
        let active = true
        async function refresh() {
            if (document.hidden) return
            try {
                const response = await fetch("/api/release-notifications", { credentials: "include" })
                if (!response.ok) return
                const data = await response.json()
                if (active) setNotifications(data.notifications || [])
            } catch {}
        }
        refresh()
        const timer = window.setInterval(refresh, 300000)
        document.addEventListener("visibilitychange", refresh)
        window.addEventListener("mimita-release-preferences-changed", refresh)
        return () => {
            active = false
            window.clearInterval(timer)
            document.removeEventListener("visibilitychange", refresh)
            window.removeEventListener("mimita-release-preferences-changed", refresh)
        }
    }, [])
    async function dismiss(item) {
        try {
            await apiRequest("/api/release-notifications/acknowledge", {
                method: "POST", body: JSON.stringify({ channel: item.channel, buildId: item.buildId })
            })
            setNotifications(current => current.filter(n => n.buildId !== item.buildId))
        } catch {}
    }
    if (!notifications.length) return null
    return <details className="releaseNotifications">
        <summary>Updates ({notifications.length})</summary>
        <div style={{ position: "absolute", zIndex: 20, background: "#171717", padding: "1rem" }}>
            {notifications.map(item => <div key={item.buildId}>
                <a href={item.url} target="_blank" rel="noreferrer">{item.channel} {item.buildId.slice(0, 18)}</a>
                {" "}<button type="button" onClick={() => dismiss(item)}>Dismiss</button>
            </div>)}
        </div>
    </details>
}
