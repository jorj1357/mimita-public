import { Link } from "react-router-dom"
import { useEffect } from "react"
import "../styles/portfolio.css"

const chapters = [
  {
    when: "Before 2017 · approx.",
    title: "Building in Roblox",
    text: "I made Roblox worlds mostly through modeling and building. My old username was spongebobhotrod.",
  },
  {
    when: "Around 2020",
    title: "Videos and first music",
    text: "I started making YouTube videos and experimenting with music in BandLab. Roblox was also a place to joke around with other players.",
  },
  {
    when: "Around 2021",
    title: "Rhythm games",
    text: "I remember playing a lot of osu! Its music and fast timing helped shape my interests.",
  },
  {
    when: "Around 2022",
    title: "Jorj1357",
    text: "I started producing in FL Studio under the name jorj1357. Sharing songs taught me how to explain and promote something I made.",
  },
  {
    when: "Around 2022–2023",
    title: "First programming projects",
    text: "A Roblox RPG taught me to make Lua interfaces, save and load data, and send events to a server.",
  },
  {
    when: "2024",
    title: "First $100+ month",
    text: "My music earned over $100 in a month for the first time. It made the work feel real.",
  },
  {
    when: "Around 2025",
    title: "Games and bigger goals",
    text: "I worked on Infinite Dungeon Slayer and other Roblox experiments. I also explored business and philosophy through authors including Alex Hormozi, Naval Ravikant, Peter Thiel and Marcus Aurelius.",
    link: { href: "https://www.roblox.com/games/126120811396387/INFINITE-DUNGEON-SLAYER", label: "Infinite Dungeon Slayer ↗" },
  },
  {
    when: "Late 2025–2026",
    title: "MiMITA becomes the focus",
    text: "I chose a larger goal: build a real-time game engine and creator tools. I want people to keep control of their work and data, even if I stop running the project.",
    link: { href: "https://github.com/jorj1357/mimita-public", label: "MiMITA public source ↗" },
  },
]

export default function PortfolioHistory() {
  useEffect(() => { window.scrollTo(0, 0) }, [])
  return (
    <main className="portfolioPage history-page" id="top">
      <header className="portfolio-header">
        <Link to="/jorj1357/portfolio">← Portfolio</Link>
        <Link to="/jorj1357">Jorj1357 socials</Link>
      </header>
      <p className="portfolio-label">Tyler Ali ≈ jorj1357</p>
      <h1>How I got here</h1>
      <p className="portfolio-lead">From Roblox builds and music to a real-time game engine.</p>
      <p>Dates marked “around” are my best recollection.</p>

      <section className="history-metrics">
        <h2>Music snapshots</h2>
        <p>
          <a href="https://open.spotify.com/artist/4Hdu6WV1G7zlNAs22Uv9Qn" target="_blank" rel="noreferrer">Spotify artist ↗</a>
          {" · "}about 69.9k monthly listeners in a{" "}
          <a href="https://spotifytracked.com/artist/4Hdu6WV1G7zlNAs22Uv9Qn" target="_blank" rel="noreferrer">tracker snapshot ↗</a>
        </p>
        <p>
          <a href="https://www.youtube.com/watch?v=LuMg9-ks1kQ" target="_blank" rel="noreferrer">Better Off Alone ↗</a>
          {" · "}33,767 views in an indexed YouTube snapshot.
        </p>
        <p className="metric-note">Sources checked Dec 23, 2026. Snapshots may lag current counts.</p>
      </section>

      <section className="history-metrics">
        <h2>MiMITA footage and evidence</h2>
        <details>
          <summary>August 27, 2026 · Multiplayer stream</summary>
          <p>Playing with another person in a live MiMITA session.</p>
          <a href="https://www.youtube.com/live/HKVqqFbNoRI?t=2223">Watch the stream at 37:03 ↗</a>
        </details>
        <details>
          <summary>December 26, 2026 · Multiplayer clip file</summary>
          <video controls playsInline preload="none" src="/portfolio-multiplayer-20261226.mp4" />
        </details>
        <details>
          <summary>Creator tools demonstration</summary>
          <video controls playsInline preload="none" src="/portfolio-creator-tools.mp4" />
        </details>
      </section>

      <section className="history-timeline" aria-label="Creative timeline">
        {chapters.map(chapter => (
          <article key={chapter.title} className="history-entry">
            <p className="history-date">{chapter.when}</p>
            <h2>{chapter.title}</h2>
            <p>{chapter.text}</p>
            {chapter.link && <p><a href={chapter.link.href} target="_blank" rel="noreferrer">{chapter.link.label}</a></p>}
          </article>
        ))}
      </section>

      <section>
        <h2>What guides me</h2>
        <p>Explain the reasons for a decision. Listen to people who disagree. Keep data portable and give creators choices.</p>
      </section>
      <footer className="portfolio-footer">
        <Link to="/jorj1357/portfolio">Back to portfolio</Link>
        <a href="#top">Top ↑</a>
      </footer>
    </main>
  )
}
