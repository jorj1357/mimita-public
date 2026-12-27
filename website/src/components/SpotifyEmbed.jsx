import { useState } from "react"

export default function SpotifyEmbed({ id, title }) {
  const [loaded, setLoaded] = useState(false)
  return (
    <div className="spotify-embed">
      {loaded ? (
        <iframe
          title={`Spotify player · ${title}`}
          src={`https://open.spotify.com/embed/track/${id}`}
          width="100%" height="152" frameBorder="0"
          allow="autoplay; clipboard-write; encrypted-media; fullscreen; picture-in-picture"
          loading="lazy"
        />
      ) : (
        <button type="button" onClick={() => setLoaded(true)}>Load player · {title}</button>
      )}
      <a href={`https://open.spotify.com/track/${id}`} target="_blank" rel="noreferrer">
        <img src="/spotify logo v1-optimized.webp" alt="" loading="lazy" /> Spotify ↗
      </a>
    </div>
  )
}
