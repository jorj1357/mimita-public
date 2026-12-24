import { useEffect, useRef, useState } from "react"
import { Link } from "react-router-dom"
import { buildEvidence, slowestBuild } from "../data/portfolio-evidence"
import "../styles/portfolio.css"

const EMAIL = "ta999003@gmail.com"
const GAMEPLAY_VIDEO = "/portfolio-gameplay.mp4"

export function ContactMenu() {
  const [copyState, setCopyState] = useState("idle")
  async function copyEmail() {
    try {
      if (navigator.clipboard?.writeText) {
        await navigator.clipboard.writeText(EMAIL)
      } else {
        const field = document.createElement("textarea")
        field.value = EMAIL
        field.style.position = "fixed"
        field.style.opacity = "0"
        document.body.appendChild(field)
        field.select()
        const copied = document.execCommand("copy")
        field.remove()
        if (!copied) throw new Error("Copy failed")
      }
      setCopyState("copied")
    } catch {
      setCopyState("error")
    }
  }
  return (
    <details className="contact-menu">
      <summary>Email me</summary>
      <p>{EMAIL}</p>
      <button type="button" className={copyState === "copied" ? "copy-button copied" : "copy-button"} onClick={copyEmail}>
        {copyState === "copied" ? "Copied!" : "Copy email"}
      </button>{" "}
      <a href={"mailto:" + EMAIL}>Open email app</a>
      <span role="status">{copyState === "error" ? " Copy failed. Select the email above to copy it." : ""}</span>
    </details>
  )
}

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
  const [open, setOpen] = useState(false)
  return (
    <details onToggle={event => setOpen(event.currentTarget.open)}>
      <summary>RocketGPU physics recreation</summary>
      {open && <SilentVideo src="/portfolio-rocketgpu.mp4" label="RocketGPU recreation" />}
      <p><a href="https://www.youtube.com/watch?v=34ySPE79eVc">Full recreation video (new page)</a></p>
      <p>I spent about two weeks comparing a Rocket League physics recreation with recorded replays. The goal was exact position and velocity values for each scored tick.</p>
      <p>The pinned D01 v5 report recorded 2,428,246 of 2,459,970 exact fields and 357 of 398 exact segments. Some comparisons were still different. Targeted segments and tick-zero restoration had separate exact checks.</p>
      <div className="flow-diagram">Replay → Restore state → Simulate → Compare fields</div>
    </details>
  )
}

function BuildTimes() {
  return (
    <details>
      <summary>Five fastest recorded C++ DLL builds</summary>
      <p>Successful, non-empty builds in the local timing records. These are build wall times, excluding time before the build starts and after publication.</p>
      <p>Development laptop profile · Intel i5-13420, 16 GB RAM, RTX 4050. The timing records do not pin hardware for each run.</p>
      <div className="build-chart" aria-label="Build wall times in seconds">
        {buildEvidence.map(row => (
          <div key={row.generation}>
            <span>Gen {row.generation}</span>
            <i style={{ width: (row.seconds / Math.max(...buildEvidence.map(item => item.seconds)) * 100) + "%" }} />
            <span>{row.seconds.toFixed(1)} s</span>
          </div>
        ))}
      </div>
      {buildEvidence.map((row, index) => (
        <details className="build-entry" key={row.generation}>
          <summary>{index + 1}. Generation {row.generation} · {row.seconds.toFixed(1)} s</summary>
          <p>{row.date.slice(0, 10)} · UTC</p>
          {row.changes.map((change, i) => <p key={i}>{change}</p>)}
          <ul>{row.paths.map(path => <li key={path}><code>{path}</code></li>)}</ul>
          <p>Selected recorded phases</p>
          <dl className="phase-list">
            {Object.entries(row.phases).map(([phase, seconds]) => (
              <div key={phase}><dt>{phase.replaceAll("_", " ")}</dt><dd>{seconds.toFixed(3)} s</dd></div>
            ))}
          </dl>
          <p className="metric-note">Record · <code>{row.record}</code></p>
        </details>
      ))}
      <p>Phase values are reported by the build worker. They may not sum to the wall time. Reload activation time needs a separate measurement.</p>
      <details>
        <summary>Slowest successful recorded build · {(slowestBuild.seconds / 60).toFixed(1)} min</summary>
        <p>Generation {slowestBuild.generation} · {slowestBuild.date.slice(0, 10)} UTC · {slowestBuild.fileCount} changed paths</p>
        {slowestBuild.changes.map((change, i) => <p key={i}>{change}</p>)}
        <p className="metric-note">Record · <code>{slowestBuild.record}</code></p>
      </details>
    </details>
  )
}

function Workflow() {
  return (
    <>
      <p>Example goal · Build an audio editor like FL Studio using Luau and reusable C++ tools.</p>
      <ol>
        <li><strong>Journal.</strong> Describe the screen, behavior, feel and reusable parts in my own words.</li>
        <li><strong>Refine.</strong> Ask AI what is missing and how to improve the idea.</li>
        <li><strong>Inspect.</strong> Have a coding agent read the repository and find the closest existing code.</li>
        <li><strong>Issue.</strong> Write a detailed task a new agent can complete with clear acceptance checks.</li>
        <li><strong>Gate 1.</strong> Implement and verify runtime events. Check that deliberately broken behavior makes the checks fail.</li>
        <li><strong>Gate 2.</strong> Review the result myself against the original goal and decide whether it feels right.</li>
        <li><strong>Postmortem.</strong> Record what slowed us down and improve the next issue.</li>
      </ol>
      <p>I want AI to handle more routine review as evidence improves, giving people more time to create and enjoy their work.</p>
    </>
  )
}

function SkillDetails() {
  return (
    <section aria-labelledby="skills-title">
      <h2 id="skills-title">What I work on</h2>
      <details>
        <summary>C++</summary>
        <p>MiMITA uses C++17 as of 2026-12-23. I work on the engine, simulation and live DLL reloads.</p>
        <BuildTimes />
      </details>
      <Networking />
      <details>
        <summary>Physics and collisions</summary>
        <p>A triangle has three points and three edges. Mesh faces can be checked against other faces. Simple shapes such as spheres and capsules can make common collision checks cheaper.</p>
        <div className="shape-examples">
          <figure><svg viewBox="0 0 100 76" aria-hidden="true"><path d="M50 8 L12 64 L88 64 Z" /><circle cx="50" cy="8" r="3" /><circle cx="12" cy="64" r="3" /><circle cx="88" cy="64" r="3" /></svg><figcaption>Triangle face</figcaption></figure>
          <figure><svg viewBox="0 0 100 76" aria-hidden="true"><circle cx="50" cy="38" r="28" /></svg><figcaption>Sphere</figcaption></figure>
          <figure><svg viewBox="0 0 100 76" aria-hidden="true"><rect x="28" y="5" width="44" height="66" rx="22" /></svg><figcaption>Capsule</figcaption></figure>
        </div>
        <p>The same ideas can describe a wheel meeting the ground, a ball meeting a surface, or two large bodies moving through space. Each needs an appropriate simulation model.</p>
      </details>
      <details><summary>AI workflow</summary><Workflow /></details>
      <details>
        <summary>Python</summary>
        <p>I use Python to run checks, collect evidence and test ideas. A useful test should fail when the behavior is wrong.</p>
      </details>
      <details>
        <summary>Flow</summary>
        <p>Flow includes the interface, visuals and how intuitive each action feels. I play and use the tools repeatedly to find small points of confusion.</p>
        <p>I can test changes in JSON presets, such as adjusting movement speed or trying a different movement preset, then play again to compare the feel.</p>
      </details>
      <details>
        <summary>Luau</summary>
        <p>The engine exposes C++ functions so creators can build with Luau. This example follows the real spawn API used in MiMITA. Gravity is enabled here for illustration.</p>
        <pre><code>{'local id = mimita.entity.spawn_part({\n    x = 0, y = 0, z = 5,\n    hx = 0.5, hy = 0.5, hz = 0.5,\n    gravity = 1.0,\n    anchored = false,\n    replicate = true,\n})\nlocal state = mimita.part.get_state(id)'}</code></pre>
        <p><code>luau.world.part_spawned</code> records a spawn. To prove a landing, also record contact or compare the part state over time. A spawn event alone cannot prove a hit.</p>
      </details>
    </section>
  )
}

function ResumePrint() {
  return (
    <section className="resume-print" aria-label="Printable résumé">
      <h1>Tyler Ali</h1>
      <p>C++ Game &amp; Engine Engineer</p>
      <p>Ypsilanti, MI · {EMAIL} · mimita.fun/jorj1357/portfolio</p>
      <h2>Summary</h2>
      <p>I build and debug real-time multiplayer systems in C++, with a focus on networking, physics, collisions and developer tools.</p>
      <h2>Selected projects</h2>
      <h3>MiMITA · Game engine and creator tools</h3>
      <ul>
        <li>Develop C++17 gameplay and networking systems for a server-authoritative multiplayer game.</li>
        <li>Work on collision behavior, Luau creator APIs and live game-DLL iteration. Inspect runtime journals to verify changes.</li>
      </ul>
      <h3>RocketGPU · Physics recreation</h3>
      <ul>
        <li>Compared simulation output against recorded Rocket League replays, scoring exact position and velocity fields per tick.</li>
        <li>The pinned D01 v5 report recorded 2,428,246 of 2,459,970 exact fields and 357 of 398 exact segments.</li>
      </ul>
      <h2>Technical skills</h2>
      <p>Languages · C++, Python, Lua/Luau, JavaScript, C</p>
      <p>Systems · Client-server networking, simulation, collision debugging, live reload</p>
      <p>Tools · OpenGL, GLFW, Blender, Linux, SQL, Krita, FL Studio</p>
      <h2>Links</h2>
      <p>GitHub · github.com/jorj1357/mimita-public</p>
    </section>
  )
}

export default function Portfolio() {
  return (
    <main className="portfolioPage" id="top">
      <div className="portfolio-screen">
        <header className="portfolio-header">
          <Link to="/">MiMITA.fun</Link>
          <nav aria-label="Portfolio navigation">
            <a href="#projects">Projects</a>
            <a href="#skills-title">Skills</a>
            <a href="#contact">Contact</a>
            <button type="button" onClick={() => window.print()}>Print résumé</button>
          </nav>
        </header>
        <section className="portfolio-hero" aria-labelledby="portfolio-name">
          <div className="portfolio-intro">
            <p className="portfolio-eyebrow">Portfolio · jorj1357</p>
            <h1 id="portfolio-name">Tyler Ali</h1>
            <p className="portfolio-lead">C++ Game &amp; Engine Engineer</p>
            <p>I build real-time multiplayer systems, physics and tools that let people create games.</p>
            <div className="portfolio-actions">
              <a href="#projects">Explore projects ↓</a>
              <ContactMenu />
            </div>
          </div>
          <div className="portfolio-hero-media">
            <SilentVideo src={GAMEPLAY_VIDEO} poster="/portfolio-gameplay-poster.jpg" label="MiMITA gameplay" />
            <a href="https://www.youtube.com/watch?v=YnvTKsPvc7E">Full gameplay with sound</a>
          </div>
        </section>
        <hr />
        <section id="projects" className="featured-projects">
          <h2>Projects</h2>
          <article>
            <h3>1. MiMITA</h3>
            <p className="project-meta">C++17 · Multiplayer · OpenGL · Luau</p>
            <p>My main project is a multiplayer game engine and a set of tools for making worlds, games and media.</p>
            <p><strong>My work</strong> · Engine and gameplay systems, server-authoritative networking, collision debugging and live iteration tools.</p>
            <p><strong>Technical focus</strong> · Keep simulation authoritative while predicting local movement for responsive controls. Use runtime journals to check the path from input to result.</p>
            <p><a href="https://github.com/jorj1357/mimita-public">View public source</a></p>
            <p><Link to="/about">About MiMITA</Link>{" · "}<a href="https://www.youtube.com/watch?v=utblLFGWnwI">MiMITA trailer</a></p>
            <Networking />
            <BuildTimes />
          </article>
          <article>
            <h3>2. RocketGPU</h3>
            <p className="project-meta">Physics simulation · Replay comparison</p>
            <p>I compared a Rocket League physics recreation against recorded replays, checking exact position and velocity fields per tick.</p>
            <p><strong>Recorded result</strong> · 2,428,246 of 2,459,970 exact fields and 357 of 398 exact segments in the pinned D01 v5 report.</p>
            <RocketProject />
          </article>
          <article>
            <h3>3. jorj1357</h3>
            <p>Music taught me production, sharing and promotion. It helped lead me toward MiMITA.</p>
            <Link to="/jorj1357">Music and socials</Link>
          </article>
          <article>
            <h3>4. 3cage / Roblox / In Slop We Trust</h3>
            <p>Early experiments in building games, modeling and animation.</p>
            <Link to="/3cage">3cage socials</Link>
          </article>
        </section>
        <hr />
        <SkillDetails />
        <hr />
        <section>
          <h2>About Tyler</h2>
          <p>I want to give people tools to create, understand more and feel in control of what they make. I enjoy challenging projects and coordinating people and agents around a shared goal.</p>
          <Link to="/jorj1357/portfolio/about">More about me</Link>
        </section>
        <hr />
        <footer className="portfolio-footer" id="contact">
          <ContactMenu />
          <a href="https://github.com/jorj1357/mimita-public">GitHub</a>
          <Link to="/jorj1357">jorj1357 music</Link>
          <a href="#top">Top ↑</a>
        </footer>
      </div>
      <ResumePrint />
    </main>
  )
}
