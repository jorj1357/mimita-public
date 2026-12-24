import { useEffect, useState } from "react"
import { Link } from "react-router-dom"
import Layout from "../components/Layout"
import Avatar from "../components/Avatar"
import Username from "../components/Username"
import { apiRequest } from "../lib/api"

export default function Friends() {
    const [friends, setFriends] = useState([])
    const [requests, setRequests] = useState([])
    const [sent, setSent] = useState([])
    const [loading, setLoading] = useState(true)
    const [tab, setTab] = useState("friends")

    const [error, setError] = useState("")

    useEffect(() => {
        let active = true
        async function refresh() {
            if (document.hidden) return
            try {
                const [f, r, s] = await Promise.all([
                    apiRequest("/api/friends"),
                    apiRequest("/api/friends/requests"),
                    apiRequest("/api/friends/sent")
                ])
                if (!active) return
                if (f?.success) setFriends(f.friends || [])
                if (r?.success) setRequests(r.requests || [])
                if (s?.success) setSent(s.sent || [])
                setError("")
            } catch {
                if (active) setError("Could not refresh friends. Please try again.")
            } finally {
                if (active) setLoading(false)
            }
        }
        refresh()
        const timer = window.setInterval(refresh, 60000)
        document.addEventListener("visibilitychange", refresh)
        return () => {
            active = false
            window.clearInterval(timer)
            document.removeEventListener("visibilitychange", refresh)
        }
    }, [])

    async function handleAccept(friendshipId) {
        try {
            await apiRequest(`/api/friends/accept/${friendshipId}`, { method: "POST" })
            setRequests(prev => prev.filter(r => r.id !== friendshipId))
            const result = await apiRequest("/api/friends")
            if (result?.success) setFriends(result.friends || [])
        } catch {}
    }

    async function handleReject(friendshipId) {
        try {
            await apiRequest(`/api/friends/reject/${friendshipId}`, { method: "POST" })
            setRequests(prev => prev.filter(r => r.id !== friendshipId))
        } catch {}
    }

    async function handleRemove(userId) {
        try {
            await apiRequest(`/api/friends/${userId}`, { method: "DELETE" })
            setFriends(prev => prev.filter(f => f.id !== userId))
        } catch {}
    }

    function formatNumber(n) {
        if (n == null) return "0"
        return Number(n).toLocaleString()
    }

    return (
        <Layout>
            <section className="friendsPage">
                <h1 className="pageHeading">Friends</h1>

                <div className="friendsTabs">
                    <button className={`tab ${tab === "friends" ? "active" : ""}`} onClick={() => setTab("friends")}>
                        Friends ({friends.length})
                    </button>
                    <button className={`tab ${tab === "requests" ? "active" : ""}`} onClick={() => setTab("requests")}>
                        Requests ({requests.length})
                    </button>
                    <button className={`tab ${tab === "sent" ? "active" : ""}`} onClick={() => setTab("sent")}>
                        Sent ({sent.length})
                    </button>
                </div>

                {error && <p role="status">{error}</p>}
                {loading ? (
                    <p>Loading...</p>
                ) : tab === "friends" ? (
                    friends.length === 0 ? (
                        <p className="friendsEmpty">No friends yet. Visit a user's profile to add them!</p>
                    ) : (
                        <div className="friendsList">
                            {friends.map(friend => (
                                <div key={friend.id} className="friendCard">
                                    <Link to={`/users/${friend.username}`} className="friendAvatar">
                                        <Avatar user={friend} size="md" />
                                    </Link>
                                    <div className="friendInfo">
                                        <Link to={`/users/${friend.username}`}>
                                            <Username user={friend} size="md" />
                                        </Link>
                                        <div className="friendActivity">
                                            {friend.website_active ? "● Active on website" : "○ Offline"}
                                        </div>
                                        <div className="friendStats">
                                            <span>{formatNumber(friend.lifetime_player_kills)} kills</span>
                                            <span>{formatNumber(friend.lifetime_deaths)} deaths</span>
                                            <span>{formatNumber(friend.total_xp)} XP</span>
                                        </div>
                                    </div>
                                    <button className="friendRemoveBtn" onClick={() => handleRemove(friend.id)}>
                                        Remove
                                    </button>
                                </div>
                            ))}
                        </div>
                    )
                ) : tab === "requests" ? (
                    requests.length === 0 ? (
                        <p className="friendsEmpty">No pending requests.</p>
                    ) : (
                        <div className="friendsList">
                            {requests.map(req => (
                                <div key={req.id} className="friendCard">
                                    <Link to={`/users/${req.username}`} className="friendAvatar">
                                        <Avatar user={req} size="md" />
                                    </Link>
                                    <div className="friendInfo">
                                        <Link to={`/users/${req.username}`}>
                                            <Username user={req} size="md" />
                                        </Link>
                                    </div>
                                    <div className="friendActions">
                                        <button className="friendAcceptBtn" onClick={() => handleAccept(req.id)}>
                                            Accept
                                        </button>
                                        <button className="friendRejectBtn" onClick={() => handleReject(req.id)}>
                                            Reject
                                        </button>
                                    </div>
                                </div>
                            ))}
                        </div>
                    )
                ) : (
                    sent.length === 0 ? (
                        <p className="friendsEmpty">No sent requests.</p>
                    ) : (
                        <div className="friendsList">
                            {sent.map(s => (
                                <div key={s.id} className="friendCard">
                                    <Link to={`/users/${s.username}`} className="friendAvatar">
                                        <Avatar user={s} size="md" />
                                    </Link>
                                    <div className="friendInfo">
                                        <Link to={`/users/${s.username}`}>
                                            <Username user={s} size="md" />
                                        </Link>
                                    </div>
                                    <span className="friendPending">Pending</span>
                                </div>
                            ))}
                        </div>
                    )
                )}
            </section>
        </Layout>
    )
}
