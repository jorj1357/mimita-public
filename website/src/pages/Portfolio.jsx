import { useEffect, useRef, useState } from "react"
import { Link } from "react-router-dom"
import "../styles/portfolio.css"

const EMAIL = "ta999003@gmail.com"
const GAMEPLAY_VIDEO = "/portfolio-multiplayer-20261226.mp4"

function SilentVideo({ src, poster, label }) {
  const video = useRef(null)
  const [playing, setPlaying] = useState(false)
  const [autoplay] = useState(() => typeof window !== "undefined" && !window.matchMedia("(prefers-reduced-motion: reduce)").matches)
  useEffect(() => {
    const element = video.current
    const reducedMotion = window.matchMedia("(prefers-reduced-motion: reduce)")
    function start() {
      if (!reducedMotion.matches && !document.hidden) element.play().catch(() => {})
    }
    start()
    document.addEventListener("visibilitychange", start)
    return () => document.removeEventListener("visibilitychange", start)
  }, [])
  function toggle() {
    if (video.current.paused) video.current.play().catch(() => {})
    else video.current.pause()
  }
  return (
    <figure className="portfolio-preview silent-video">
      <video ref={video} src={src} poster={poster} playsInline muted loop autoPlay={autoplay} preload="auto"
        aria-label={label} onPlay={() => setPlaying(true)} onPause={() => setPlaying(false)} />
      <figcaption>{label} · <button type="button" onClick={toggle}>{playing ? "Pause video" : "Play video"}</button></figcaption>
    </figure>
  )
}

function Networking() {
  return (
    <details>
      <summary>Networking</summary>
      <p>Libjuice helps establish a UDP connection using ICE. MiMITA sends player input to the server and receives authoritative world snapshots.</p>
      <p>Local prediction makes your own movement feel immediate. Other players can be drawn between older snapshots so motion stays smooth when packets arrive unevenly.</p>
      <p>Rewind means looking up an earlier world state for a time-sensitive interaction. The server owns the result. The displayed state and the latest server state can differ in time.</p>
      <h3>Example timeline</h3>
      <p>These times illustrate one possible connection. Actual delay varies.</p>
      <dl className="network-timeline">
        <div><dt>0 ms</dt><dd>Alice sends an interaction and sees local feedback.</dd></div>
        <div><dt>50 ms</dt><dd>The server receives the input, uses its recorded state and publishes the authoritative result.</dd></div>
        <div><dt>100 ms</dt><dd>Bob receives the result. Clients reconcile their display with server state.</dd></div>
      </dl>
      <p>A roughly 100 ms interpolation buffer is an example, not a fixed MiMITA guarantee. It trades some visual delay for smoother motion.</p>
      <h3>References and code</h3>
      <ul>
        <li><a href="https://github.com/paullouisageneau/libjuice">libjuice repository</a></li>
        <li><a href="https://www.rfc-editor.org/rfc/rfc8445">ICE protocol, RFC 8445</a></li>
        <li><a href="https://github.com/ValveSoftware/source-sdk-2013">Valve Source SDK 2013</a></li>
        <li><a href="https://github.com/jorj1357/mimita-public/tree/HEAD/src/network">MiMITA networking source</a></li>
      </ul>
      <p className="metric-note">Local source owners include <code>src/network/ice/ice-agent.cpp</code> and <code>src/network/multiplayer-interpolation.cpp</code>. Valve is a comparison reference.</p>
    </details>
  )
}

function RocketProject() {
  return (
    <details>
      <summary>How I did it</summary>
      <p>I spent about two weeks comparing the simulation against recorded Rocket League replays.</p>
      <p>The pinned D01 v5 report recorded 2,428,246 of 2,459,970 exact fields and 357 of 398 exact segments.</p>
      <p>Some comparisons still differed. Targeted segments and tick-zero restoration had separate checks.</p>
      <p><a href="https://www.youtube.com/watch?v=34ySPE79eVc">Full recreation video ↗</a></p>
    </details>
  )
}

export default function Portfolio() {
  useEffect(() => {
    const previousTitle = document.title
    document.title = "Tyler Ali ≈ jorj1357 | Portfolio"
    return () => { document.title = previousTitle }
  }, [])

  return (
    <main className="portfolioPage" id="top">
      <div className="portfolio-screen">
        <header className="portfolio-header">
          <Link to="/">← Back to MiMITA.fun</Link>
          <Link to="/jorj1357/history">History ↗</Link>
        </header>
        <section className="portfolio-title" aria-labelledby="portfolio-name">
          <h1 id="portfolio-name">jorj1357 ≈ Tyler Ali</h1>
          <p>C++ engineer · real-time systems maker</p>
        </section>
        <figure className="portfolio-feature">
          <video controls autoPlay={typeof window !== "undefined" && !window.matchMedia("(prefers-reduced-motion: reduce)").matches} muted loop playsInline preload="metadata"
            src={GAMEPLAY_VIDEO} poster="/portfolio-gameplay-poster.jpg"
            aria-label="MiMITA multiplayer gameplay" />
          <figcaption>MiMITA · Multiplayer gameplay</figcaption>
        </figure>

        <section className="portfolio-block">
          <h2>Who are you</h2>
          <p className="portfolio-statement">I'm Tyler Ali, also known as jorj1357.</p>
          <p>I build real-time games and tools in C++, and I make music.</p>
        </section>

        <section className="portfolio-block featured-projects" id="projects">
          <h2>What do you do</h2>
          <article>
            <h3>MiMITA</h3>
            <p>A multiplayer game engine with custom collisions, networking and in-game creation tools.</p>
            <details>
              <summary>How it works and who made what</summary>
              <ul>
                <li>Dust2 map and rocket launcher modeled in Blender.</li>
                <li>Networking uses libjuice and ICE. The collision system is custom.</li>
                <li>C++ GUI with live JSON editing, and an avatar editor in the game.</li>
                <li>Other weapon models were sourced from Sketchfab.</li>
                <li>Smoke uses PNG particles emitted at intervals on the client.</li>
              </ul>
              <Networking />
              <p><a href="https://github.com/jorj1357/mimita-public">Public source ↗</a></p>
            </details>
            <figure className="portfolio-project-video">
              <video controls playsInline preload="metadata" src="/portfolio-creator-tools.mp4" aria-label="MiMITA creator tools" />
              <figcaption>Creator tools · Building inside MiMITA</figcaption>
            </figure>
          </article>
          <article>
            <SilentVideo src="/portfolio-rocketgpu.mp4" label="RocketGPU physics recreation" />
            <h3>Rocket League recreation</h3>
            <p>I compared a physics recreation against recorded replays, tick by tick.</p>
            <RocketProject />
          </article>
          <article>
            <h3>jorj1357</h3>
            <p>My music artist project, with tracks released on streaming platforms.</p>
            <details><summary>Music and releases</summary>
              <p><a href="https://open.spotify.com/artist/4Hdu6WV1G7zlNAs22Uv9Qn">Spotify ↗</a> · <Link to="/jorj1357">Artist page</Link></p>
            </details>
          </article>
          <article>
            <h3>3cage</h3>
            <p>Another music project I released for a shorter time.</p>
            <Link to="/3cage">Artist page ↗</Link>
          </article>
          <article>
            <h3>Roblox games</h3>
            <p>Early games I built, including Infinite Dungeon Slayer and multiplayer tag games.</p>
            <details><summary>Games and links</summary>
              <a href="https://www.roblox.com/games/126120811396387/INFINITE-DUNGEON-SLAYER">Infinite Dungeon Slayer ↗</a>
              <p>Knife Tag and Bomb Tag with dashing are also part of my early work.</p>
            </details>
          </article>
          <p><Link to="/jorj1357/history">Explore the history and evidence →</Link></p>
        </section>

        <section className="portfolio-block" id="contact">
          <h2>How can I talk to you</h2>
          <p>Personal · <a href={"mailto:" + EMAIL}>{EMAIL}</a></p>
          <p>MiMITA · <a href="mailto:hello@mimita.fun">hello@mimita.fun</a></p>
          <p><a href="https://github.com/jorj1357/mimita-public">GitHub ↗</a> · <Link to="/jorj1357/history">History</Link></p>
        </section>
      </div>
    </main>
  )
}
