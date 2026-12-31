import SiteSound from "../components/SiteSound"
import { useSiteSound } from "../audio/useSiteSound"
import { setSiteSound } from "../audio/site-sound"
import { useEffect, useLayoutEffect, useMemo, useRef, useState } from "react"
import { Link } from "react-router-dom"
import { makePortfolioOrnaments, portfolioMotion } from "../data/portfolio-motion"
import { codeExamples } from "../data/portfolio-code-examples"
import "../styles/portfolio.css"

const EMAIL = "ta999003@gmail.com"
const GAMEPLAY_VIDEO = "/portfolio-multiplayer-20261226.mp4"
const DUST2_VIDEO = "/portfolio-dust2-lucki.mp4"

// Prepared local clips are added automatically by prepare-portfolio-clip.py.
const preparedClips = import.meta.glob("../assets/portfolio-clips/*.mp4", {
  eager: true, query: "?url", import: "default"
})

// R-PORTFOLIO-ART-04. Keep each panel's artwork fixed while Mode 4 is open.
const PANEL_ART_SELECTOR = [
  ".portfolio-header", ".portfolio-title", ".portfolio-block h2",
  ".portfolio-block > p", ".featured-projects article",
  ".featured-projects details > p", ".portfolio-feature", ".silent-video",
  "figure figcaption",
].join(", ")

function useStaticPanelArtwork(root, mode) {
  useLayoutEffect(() => {
    if (mode !== 4 || !root.current) return
    const panels = [...root.current.querySelectorAll(PANEL_ART_SELECTOR)]
    const pairs = []
    for (let a = 0; a < 7; a++) {
      for (let b = a + 1; b < 7; b++) pairs.push([a, b])
    }
    for (let i = pairs.length - 1; i > 0; i--) {
      const j = Math.floor(Math.random() * (i + 1))
      ;[pairs[i], pairs[j]] = [pairs[j], pairs[i]]
    }
    panels.forEach((panel, index) => {
      const pair = pairs[index % pairs.length]
      panel.dataset.panelArt = pair.join(",")
      pair.forEach((asset, layer) => {
        const prefix = `--panel-art-${layer}`
        panel.style.setProperty(`${prefix}-image`, `url("/portfolio-ornaments/ornament-${asset}.webp")`)
        panel.style.setProperty(`${prefix}-x`, `${15 + Math.random() * 70}%`)
        panel.style.setProperty(`${prefix}-y`, `${20 + Math.random() * 60}%`)
        panel.style.setProperty(`${prefix}-angle`, `${Math.random() * 360}deg`)
        panel.style.setProperty(`${prefix}-width`, `${70 * (0.5 + Math.random())}%`)
      })
    })
    return () => panels.forEach(panel => {
      delete panel.dataset.panelArt
      for (let layer = 0; layer < 2; layer++) {
        for (const key of ["image", "x", "y", "angle", "width"]) {
          panel.style.removeProperty(`--panel-art-${layer}-${key}`)
        }
      }
    })
  }, [root, mode])
}

function PortfolioOrnaments({ motionEnabled, mode }) {
  const [count, setCount] = useState(portfolioMotion.lowPowerImages)
  const ornaments = useMemo(() => makePortfolioOrnaments(
    mode >= 3 ? Math.ceil(portfolioMotion.maxImages / portfolioMotion.mode3.countDivisor) : portfolioMotion.maxImages,
    Math.random, mode
  ), [mode])
  useEffect(() => {
    const small = window.matchMedia("(max-width: 720px)")
    function update() {
      const lowPower = navigator.hardwareConcurrency && navigator.hardwareConcurrency <= 4
      const divisor = mode >= 3 ? portfolioMotion.mode3.countDivisor : 1
      const limit = !motionEnabled ? portfolioMotion.reducedMotionImages
        : small.matches ? (lowPower ? portfolioMotion.lowPowerImages : portfolioMotion.mobileImages)
        : portfolioMotion.maxImages
      setCount(Math.ceil(limit / divisor))
    }
    update()
    small.addEventListener("change", update)
    return () => {
      small.removeEventListener("change", update)
    }
  }, [motionEnabled, mode])
  return (
    <div className={`portfolio-ornaments${motionEnabled ? "" : " motion-paused"}${mode === 2 ? " overlay-mode" : ""}`} aria-hidden="true" style={{ "--ornament-opacity": portfolioMotion.opacity }}>
      {ornaments.slice(0, count).map((o, i) => (
        <span className="portfolio-fall" key={i} style={{
          "--x": o.x + "%", "--still-y": o.y + "%", "--size": o.size + "vmin",
          "--drift": o.drift + "vw", "--duration": o.duration + "s", "--delay": o.delay + "s",
          "--angle": o.angle + "deg", "--spin-duration": o.spinDuration + "s",
          "--spin-direction": o.spinDirection
        }}>
          <img className={o.asset === 1 || o.asset === 3 ? "" : "invert-ornament"}
            src={`/portfolio-ornaments/ornament-${o.asset}.webp`} alt="" loading="lazy" decoding="async" />
        </span>
      ))}
    </div>
  )
}

function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, className = "portfolio-preview silent-video", fitViewport = false, children }) {
  const video = useRef(null)
  const userPaused = useRef(false)
  const soundEnabled = useSiteSound()
  const [playing, setPlaying] = useState(false)
  const [inView, setInView] = useState(false)
  const [locallyMuted, setLocallyMuted] = useState(false)
  const muted = !soundEnabled || locallyMuted || !inView

  useEffect(() => {
    const element = video.current
    try { element.volume = 0.1 } catch { /* Some mobile browsers own volume. */ }
    const observer = new IntersectionObserver(([entry]) => {
      setInView(entry.isIntersecting)
    }, { threshold: 0.15 })
    observer.observe(element)
    return () => observer.disconnect()
  }, [])

  useEffect(() => {
    const element = video.current
    function update() {
      if (inView && !document.hidden && motionEnabled && !userPaused.current) {
        element.play().catch(() => {})
      } else {
        element.pause()
      }
    }
    update()
    document.addEventListener("visibilitychange", update)
    return () => document.removeEventListener("visibilitychange", update)
  }, [inView, motionEnabled])

  function togglePlayback() {
    const element = video.current
    if (element.paused) {
      userPaused.current = false
      element.play().catch(() => {})
    } else {
      userPaused.current = true
      element.pause()
    }
  }

  function toggleSound() {
    const element = video.current
    if (!soundEnabled) {
      setSiteSound(true)
      setLocallyMuted(false)
      element.muted = false
      element.play().catch(() => {})
    } else {
      setLocallyMuted(!locallyMuted)
      element.muted = !locallyMuted
      if (locallyMuted) element.play().catch(() => {})
    }
  }

  function onVolumeChange() {
    const element = video.current
    if (!soundEnabled && !element.muted) element.muted = true
    else if (soundEnabled && inView && element.muted !== locallyMuted) {
      setLocallyMuted(element.muted)
    }
  }

  const player = (
    <video ref={video} src={src} poster={poster} controls playsInline muted={muted}
      loop autoPlay={motionEnabled} preload="metadata" aria-label={label}
      onVolumeChange={onVolumeChange} onPlay={() => setPlaying(true)}
      onPause={() => setPlaying(false)} />
  )

  return (
    <figure className={className}>
      {fitViewport ? <div className="portfolio-video-stage">{player}</div> : player}
      <figcaption>
        {children || label}
        <span className="portfolio-video-actions">
          <button type="button" onClick={togglePlayback}>{playing ? "Pause video" : "Play video"}</button>
          {hasAudio ? (
            <button type="button" onClick={toggleSound} aria-pressed={!muted}
              aria-label={`${muted ? "Unmute" : "Mute"} ${label}`}>
              {muted ? "Unmute sound" : "Mute sound"}
            </button>
          ) : <span>Audio unavailable</span>}
        </span>
      </figcaption>
    </figure>
  )
}

function PortfolioClip({ project, videoId, label, motionEnabled, start = 0 }) {
  const src = preparedClips[`../assets/portfolio-clips/${project}.mp4`]
  const url = `https://www.youtube.com/watch?v=${videoId}${start ? `&t=${start}s` : ""}`
  return (
    <div className="portfolio-clip">
      {src ? (
        <PortfolioVideo src={src} label={label} motionEnabled={motionEnabled} />
      ) : (
        <figure className="portfolio-clip-preview">
          <a href={url}>
            <img src={`https://i.ytimg.com/vi/${videoId}/mqdefault.jpg`}
              alt={`${label} on YouTube`} loading="lazy" />
          </a>
          <figcaption><a href={url}>Watch {label} on YouTube ↗</a></figcaption>
        </figure>
      )}
      {src && <p><a href={url}>Original video ↗</a></p>}
    </div>
  )
}

function RocketProject() {
  return (
    <details>
      <summary>How I did it</summary>
      <p>I spent about two weeks comparing the simulation against recorded Rocket League replays.</p>
      <p>The pinned D01 v5 report recorded 2,428,246 of 2,459,970 exact fields and 357 of 398 exact segments.</p>
      <p>Some comparisons still differed. Targeted segments and tick-zero restoration had separate checks. Also the fps is buns because I was compiling C++ during the footage. And because my code sucks but hey. Awareness is the first step to recovery.</p>
      <p><a href="https://www.youtube.com/watch?v=34ySPE79eVc">Full recreation video ↗</a></p>
    </details>
  )
}

function MiMITACodeExamples() {
  return (
    <div className="portfolio-code-examples">
      <h4>MiMITA C++ code examples</h4>
      <p>Open an example to see the problem, the code and the trade-off.</p>
      {codeExamples.map(example => (
        <details key={example.path}>
          <summary>{example.title} · {example.topic}</summary>
          <p><strong>Problem</strong> {example.problem}</p>
          <p><strong>Decision</strong> {example.decision}</p>
          <pre tabIndex={0} aria-label={example.title + " source code"}><code>{example.code}</code></pre>
          <p><strong>Scope</strong> {example.limit}</p>
          <p><a href={`https://github.com/jorj1357/mimita-public/blob/${example.revision}/${example.path}#L${example.line}-L${example.lastLine}`}>
            {example.path}:{example.line}–{example.lastLine} ↗
          </a></p>
        </details>
      ))}
    </div>
  )
}

export default function Portfolio() {
  const page = useRef(null)
  const [mode, setMode] = useState(4)
  useStaticPanelArtwork(page, mode)
  const [motionEnabled, setMotionEnabled] = useState(true)
  function toggleMotion() {
    const next = !motionEnabled
    setMotionEnabled(next)
  }

  useEffect(() => {
    const previousTitle = document.title
    document.title = "Tyler Ali ≈ jorj1357 | Portfolio"
    return () => { document.title = previousTitle }
  }, [])

  return (
    <main ref={page} className={`portfolioPage portfolio-mode-${mode}`} id="top">
      <PortfolioOrnaments motionEnabled={motionEnabled} mode={mode} />
      <div className="portfolio-screen">
        <div className="portfolio-landing">
        <header className="portfolio-header">
          <Link to="/">← Back to MiMITA.fun</Link>
          <SiteSound />
          <button type="button" className="portfolio-motion-toggle" aria-pressed={motionEnabled} onClick={toggleMotion}>
            M-M-M-M-Motion {motionEnabled ? "on" : "off"}
          </button>
          <button type="button" className="portfolio-motion-toggle"
            title="Cycle normal, full-page contrast, professional, and static artwork modes" onClick={() => setMode(current => current % 4 + 1)}>
            Mode {mode}
          </button>
        </header>
        <section className="portfolio-title" aria-labelledby="portfolio-name">
          <h1 id="portfolio-name">jorj1357 ≈ Tyler Ali</h1>
          <p>C++ engineer and real-time systems maker guy</p>
        </section>
        <PortfolioVideo className="portfolio-feature" src={DUST2_VIDEO} fitViewport
          poster="/portfolio-dust2-lucki-poster.jpg" label="MiMITA Dust2 gameplay" motionEnabled={motionEnabled}>
          This is MiMITA footage. It's Team Deathmatch mode, on the map "dust2cyberiav4". Sickest 180 no-look flick at 0:24 btw ;;;;;
          <a href="https://www.youtube.com/watch?v=YnvTKsPvc7E">Also here's the original video ↗</a>
        </PortfolioVideo>
        </div>

        <section className="portfolio-block">
          <h2>So who are you #randomkid</h2>
          <p className="portfolio-statement">My name is Tyler Ali.</p>
          <p>I build real-time games and tools in C++ like MiMITA, and I make music under the alias jorj1357.</p>
        </section>

        <section className="portfolio-block featured-projects" id="projects">
          <h2>Sooooo like what do you do</h2>
          <article>
            <h3>1. MiMITA</h3>
            <p>A C++ multiplayer game engine with custom collisions, networking and freakin awesome in-game creation tools.</p>
            <MiMITACodeExamples />
            <details>
              <summary>How it works and who made what</summary>
              <h4>What I made</h4>
              <p>I made a lot of maps, including dust2cyberiav4, funworld3, cramped, chainofjudgement, coolplace, zombietower6, mimita pipes, tdmtest3, etc. Several weapon models, (mace, chainsaw, rocket launcher, grenade launcher, large machine gun, swordsword, heavy shotgun), and the featured avatar (abusiveboy)'s hair in Blender. Some maps are still untextured. I also composed much of the game's music through my jorj1357 artist project.</p>
              <p>Most of MiMITA is C++. Kinda all of it. I work on it with AI assistance, the JSON-editable GUI, in-game editors, and live development tools. Stuff like the C++ hot reload system.</p>
              <h4>Networking</h4>
              <p>A player can run the game with <code>"path/to/mimita.exe --server"</code> to host a session. Each player runs a client that connects to that host, even the host themselves. ICE and libjuice help establish connections.</p>
              <p>I work on client-side prediction, server reconciliation and lag compensation, so movement and interactions feel responsive and don't suck, even across different connections.</p>
              <PortfolioVideo motionEnabled={motionEnabled} src={GAMEPLAY_VIDEO}
                label="MiMITA networking · Me vs KLEBNiKOV" />
              <h4>Physics and p99 240fps net_graph 1 727fps donk 1v5 mirage clutch level performance</h4>
              <p>The collision system uses broad-phase filtering to limit detailed checks. Continuous collision detection helps account for motion between simulation ticks, like if a bullet is traveling ~99,928.53 m/s at a 60hz tick rate, it comes out to be ~1665 meters in 1/60th of a second, which, without continuous collision detection, would result in tunneling, which sucks. Also NPC navigation uses Recast.</p>
              <p>I investigate device-specific performance problems, trace runtime logs and profile work that may be taking too much time. I also work on the C++ hot reload system like every other day, and the development dashboard. For example, I added borders around the buttons recently, on December 24th, 2026.</p>
              <h4>Art and sourced assets</h4>
              <p>The revolver and shotgun models came from Sketchfab. Tons of images and textures I use are found through Pinterest as references or source material for avatars and other visuals. Smoke and other effects use PNG visuals emitted at 60hz, in client ticks, so regardless of FPS, players generally see the same visuals.</p>
              <h4>Tools, and my super sick and cool AI workflow</h4>
              <p>I use Blender, Visual Studio Code, FL Studio, ChatGPT, OpenCode and notes to develop and document work. I use AI to inspect code, investigate problems and propose changes, then review evidence and test the result. I want to make tools that let people solve more problems themselves.</p>
              <p><a href="https://github.com/jorj1357/mimita-public">GitHub public source ↗</a></p>
            </details>
            <PortfolioVideo motionEnabled={motionEnabled} src="/portfolio-creator-tools.mp4" label="Using creator tools inside MiMITA like a boss" />
          </article>
          <article>
            <PortfolioVideo motionEnabled={motionEnabled} src="/portfolio-rocketgpu.mp4" label="RocketGPU physics recreation" />
            <h4>1.1 Rocket League recreation</h4>
            <p>If you can build MiMITA on your device, you can play this mode right now. I compared functions that help recreate physics against a recorded RL replay, tick by tick. The goal was to reproduce the replay's exact information, with 0 tolerances, using code.</p>
            <RocketProject />
          </article>
          <article>
            <h3>2. jorj1357</h3>
            <p>My main music artist project, with tracks released on streaming platforms.</p>
            <PortfolioClip project="jorj1357" videoId="ZsiJ1P6rYDw" label="jorj1357 video" motionEnabled={motionEnabled} />
            <details><summary>Listen to tracks</summary>
              <p><a href="https://open.spotify.com/track/1Lcf1wNp5feZOvHIjjIvqq">sometimes im inconsistent on Spotify ↗</a></p>
              <p><a href="https://open.spotify.com/track/4C4wDfpBE98WeOaNimstF1">？？ on Spotify ↗</a></p>
              <p><a href="https://open.spotify.com/track/2zU4FsPP1Hz5NJv4P4gDXk">MiMITA theme v1 on Spotify ↗</a></p>
              <p><a href="https://open.spotify.com/artist/4Hdu6WV1G7zlNAs22Uv9Qn">Spotify artist ↗</a> ;; <Link to="/jorj1357">Artist page</Link></p>
              <p><a href="https://osu.ppy.sh/beatmaps/artists/556">I can't believe I became an osu! Featured Artist ↗</a> ;; <a href="https://osu.ppy.sh/home/news/2026-08-09-new-featured-artist-jorj1357">Announcement ↗</a></p>
            </details>
          </article>
          <article>
            <h4>2.1 3cage</h4>
            <p>Another music project I worked on for a shorter time.</p>
            <PortfolioClip project="3cage" videoId="nage43yLyU8" label="3cage video" motionEnabled={motionEnabled} />
            <details><summary>Listen to 3cage</summary>
              <p>3cage was an experiment; if I focus on a specific genre, and a more professional release style, and better promotion across social media, could I reach 1,000,000 monthly listeners on Spotify before the end of 2024? I didn't. I got to ~440 max. But that's huge evidence for the belief that, with skill/value, you can gain a following/do significant things, even from absolute 0.</p>
              <p><a href="https://open.spotify.com/track/2IONszCJQJUJBjQ8fxonLn">OY OY OY on Spotify ↗</a></p>
              <a href="https://www.youtube.com/watch?v=nage43yLyU8">3cage video ↗</a>
            </details>
          </article>
          <article>
            <h4>2.2 Roblox games</h4>
            <p>Early games I built, including Infinite Dungeon Slayer (best) and Knife Tag (second best).</p>
            <PortfolioClip project="roblox" videoId="q0Uo8iWzxzU" label="Roblox games video" motionEnabled={motionEnabled} start={268} />
            <details><summary>Games and links</summary> 
              <ul>
                <li><a href="https://www.roblox.com/games/126120811396387">Infinite Dungeon Slayer ↗</a></li>
                <li><a href="https://www.roblox.com/games/90047383814688">Time Bomb but You Can Dash ↗</a></li>
                <li><a href="https://www.roblox.com/games/86943475641569">IDS: PvP ↗</a></li>
                <li><a href="https://www.roblox.com/games/131875330396600">Knife Tag ↗</a></li>
                <li><a href="https://www.roblox.com/users/30964335/profile?friendshipSourceType=PlayerSearch#!/creations">spongebobhotrod ;; My first Roblox account ↗</a></li>
              </ul>
            </details>
          </article>
        </section>

        <section className="portfolio-block" id="contact">
          <h2>How can I talk to you</h2>
          <p>Personal:: <a href={"mailto:" + EMAIL}>{EMAIL}</a></p>
          <p>MiMITA:: <a href="mailto:hello@mimita.fun">hello@mimita.fun</a></p>

        </section>
        <footer className="portfolio-header">
          <Link to="/">← O.o Back to MiMITA.fun</Link>
          <a href="#top">^_^ Back to top ↑</a>
        </footer>
      </div>
    </main>
  )
}
