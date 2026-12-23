import { useState } from "react"
import { Link } from "react-router-dom"
import { buildEvidence, slowestBuild } from "../data/portfolio-evidence"
import "../styles/portfolio.css"

const EMAIL = "ta999003@gmail.com"
// Add a video to website/public and set this to "/portfolio-gameplay.mp4".
const GAMEPLAY_VIDEO = "/mimita-preview-small-compressed.mp4"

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

function Gameplay() {
  const [autoplay] = useState(() => typeof window !== "undefined" && !window.matchMedia("(prefers-reduced-motion: reduce)").matches)
  return (
    <figure className="portfolio-preview">
      {GAMEPLAY_VIDEO ? (
        <video src={GAMEPLAY_VIDEO} controls playsInline muted loop autoPlay={autoplay} preload="metadata" aria-label="MiMITA gameplay" />
      ) : (
        <div className="video-placeholder">Gameplay video placeholder</div>
      )}
      <figcaption>MiMITA preview · Replace with your Badhouse recording when ready.</figcaption>
    </figure>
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
      <p>I want routine review to need less of my time as evidence improves, while people keep the choice to create and work.</p>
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
      <details>
        <summary>Networking</summary>
        <p>Libjuice helps peers establish connections through ICE. The game sends input to the server, which simulates and sends state back.</p>
        <p>Prediction can make local movement feel immediate. When authoritative state arrives, the client can correct and replay pending input. Lag compensation can use past state for time-sensitive checks.</p>
        <div className="flow-diagram">Input → Server simulation → State → Client correction</div>
      </details>
      <details>
        <summary>Physics and collisions</summary>
        <p>A triangle has three points and three edges. Mesh faces can be checked against other faces. Simple shapes such as spheres and capsules can make common collision checks cheaper.</p>
        <div className="shape-examples">
          <figure><svg viewBox="0 0 100 76" aria-hidden="true"><path d="M50 8 L12 64 L88 64 Z" /><circle cx="50" cy="8" r="3" /><circle cx="12" cy="64" r="3" /><circle cx="88" cy="64" r="3" /></svg><figcaption>Triangle face</figcaption></figure>
          <figure><svg viewBox="0 0 100 76" aria-hidden="true"><circle cx="50" cy="38" r="28" /></svg><figcaption>Sphere</figcaption></figure>
          <figure><svg viewBox="0 0 100 76" aria-hidden="true"><rect x="28" y="5" width="44" height="66" rx="22" /></svg><figcaption>Capsule</figcaption></figure>
        </div>
      </details>
      <details><summary>AI workflow</summary><Workflow /></details>
      <details>
        <summary>Python</summary>
        <p>I use Python to run checks, collect evidence and test ideas. A useful test should fail when the behavior is wrong.</p>
      </details>
      <details>
        <summary>Flow</summary>
        <p>Flow includes the interface, visuals and how intuitive each action feels. I play and use the tools repeatedly to find small points of confusion.</p>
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

export default function Portfolio() {
  return (
    <main className="portfolioPage" id="top">
      <header className="portfolio-header">
        <Link to="/">Back to MiMITA.fun</Link>
      </header>
      <h1>Tyler Ali <small>· jorj1357</small></h1>
      <p className="portfolio-lead">C++ Game &amp; Engine Engineer</p>
      <p>I build real-time game systems, from networking and collisions to creator tools.</p>
      <Gameplay />
      <ContactMenu />
      <hr />
      <SkillDetails />
      <hr />
      <section>
        <h2>Projects</h2>
        <article>
          <h3>1. MiMITA</h3>
          <p>My main project is a multiplayer game engine and a set of tools for making worlds, games and media.</p>
          <p><Link to="/about">About MiMITA (new page)</Link>{" · "}<a href="https://www.youtube.com/@mimita_move/search?query=trailer" target="_blank" rel="noreferrer">Search MiMITA trailers (new tab)</a></p>
          <details>
            <summary>RocketGPU physics recreation</summary>
            <p>I spent about two weeks comparing a Rocket League physics recreation with recorded replays. The goal was exact position and velocity values for each scored tick.</p>
            <p>The pinned D01 v5 report recorded 2,428,246 of 2,459,970 exact fields and 357 of 398 exact segments. Some comparisons were still different. Targeted segments and tick-zero restoration had separate exact checks.</p>
            <div className="flow-diagram">Replay → Restore state → Simulate → Compare fields</div>
          </details>
        </article>
        <article>
          <h3>2. jorj1357</h3>
          <p>Music was a fun way to learn production, sharing and promotion. It helped lead me toward MiMITA.</p>
          <Link to="/jorj1357">Music and socials (new page)</Link>
        </article>
        <article>
          <h3>3. 3cage / Roblox / In Slop We Trust</h3>
          <p>Early experiments in building games, modeling and animation.</p>
          <Link to="/3cage">3cage socials (new page)</Link>
        </article>
      </section>
      <hr />
      <section>
        <h2>About Tyler</h2>
        <p>I want to give people tools to create, understand more and feel in control of what they make. I enjoy challenging projects and coordinating people and agents around a shared goal.</p>
        <Link to="/jorj1357/portfolio/about">More about me (new page)</Link>
      </section>
      <hr />
      <footer className="portfolio-footer">
        <ContactMenu />
        <a href="https://github.com/jorj1357/mimita-public" target="_blank" rel="noreferrer">GitHub (new tab)</a>
        <Link to="/jorj1357">jorj1357 music (new page)</Link>
        <a href="#top">Top ↑</a>
      </footer>
    </main>
  )
}
