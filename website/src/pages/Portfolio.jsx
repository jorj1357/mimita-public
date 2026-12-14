import { useState } from "react"
import "../styles/portfolio.css"

const sections = [
  ["work", "Selected work"],
  ["network", "Multiplayer"],
  ["workflow", "How I build"],
  ["now", "What’s next"],
]

const buildStages = [
  {
    label: "01 / start",
    title: "Rebuild the whole thing",
    note: "Simple to understand. Slow to repeat. Every edit pays for work that did not change.",
    visual: ["main.cpp", "player.cpp", "world.cpp", "…"],
  },
  {
    label: "02 / reuse",
    title: "Keep unchanged outputs",
    note: "Track dependencies so a small edit can avoid compiling unrelated files.",
    visual: ["main.cpp", "player.cpp", "world.o ✓", "…"],
  },
  {
    label: "03 / precompile",
    title: "Share expensive headers",
    note: "Precompiled headers reduce repeated setup work across translation units.",
    visual: ["PCH ✓", "player.cpp", "world.o ✓", "…"],
  },
  {
    label: "04 / hot reload",
    title: "Keep the app running",
    note: "Move replaceable game code into a DLL so iteration can happen without replacing the stable host.",
    visual: ["mimita.exe", "game.dll ⇄", "live config", "…"],
  },
]

function ShotScene() {
  return (
    <div className="portfolio-scene" role="img" aria-label="Illustrative pixel-style movement shooter scene">
      <div className="scene-topline"><span>FIELD TEST / 001</span><span>ILLUSTRATIVE</span></div>
      <svg className="scene-art" viewBox="0 0 760 440" aria-hidden="true">
        <defs>
          <linearGradient id="sky" x1="0" y1="0" x2="0" y2="1">
            <stop stopColor="#18162a"/><stop offset="1" stopColor="#090a11"/>
          </linearGradient>
          <filter id="glow"><feGaussianBlur stdDeviation="8" result="blur"/><feMerge><feMergeNode in="blur"/><feMergeNode in="SourceGraphic"/></feMerge></filter>
        </defs>
        <rect width="760" height="440" fill="url(#sky)"/>
        <path d="M0 245 166 115h430l164 130v195H0Z" fill="#151a27" stroke="#35364a" strokeWidth="3"/>
        <path d="M112 246 218 157h325l105 89v194H112Z" fill="#0c111b" stroke="#4a304f" strokeWidth="4"/>
        <path d="M222 254 287 201h185l65 53v186H222Z" fill="#171a25" stroke="#723f77" strokeWidth="3"/>
        <path d="m0 440 284-112h186l290 112" fill="#202333" stroke="#676079" strokeWidth="3"/>
        <path d="m78 440 242-112h110l246 112" fill="#2c3140" opacity=".7"/>
        <path d="M380 278v29m-14-15h28" stroke="#d4ff57" strokeWidth="3"/>
        <path d="M335 440 368 332h24l34 108" fill="#222839" stroke="#d4ff57" strokeWidth="3"/>
        <path d="M351 440 369 365h21l18 75" fill="#343449"/>
        <path d="m329 440 18-20 28 3 13 17m23 0 15-19 23 6 9 13" fill="#f166bf" stroke="#ffb5ec" strokeWidth="2"/>
        <circle cx="380" cy="292" r="23" fill="none" stroke="#d4ff57" opacity=".5" filter="url(#glow)"/>
        <path d="M0 320h75m615-78h70M64 110h90m480 210h74" stroke="#78edff" strokeWidth="2" opacity=".8"/>
      </svg>
      <div className="scene-hud"><span>VELOCITY <b>HIGH</b></span><span>60 TICKS / SEC</span><span>SHIFT / MOVE</span></div>
      <div className="scene-scan" />
    </div>
  )
}

function NetworkDiagram() {
  return (
    <div className="network-board" aria-label="Conceptual client and authoritative server flow">
      <div className="net-lane"><span className="net-node player-node">CLIENT A<small>input + shot request</small></span><span className="net-packet packet-one">MOVE · FIRE · JUMP</span><span className="net-arrow">──────▶</span><span className="net-node server-node">SERVER<small>validate · simulate · apply</small></span></div>
      <div className="net-lane net-return"><span className="net-node server-node">SERVER<small>accepted world state</small></span><span className="net-packet packet-two">POSE · HIT · DAMAGE</span><span className="net-arrow">──────▶</span><span className="net-node player-node">CLIENT B<small>sees updated state</small></span></div>
      <div className="net-clock"><i />60 Hz authoritative tick · network delay varies</div>
    </div>
  )
}

function BuildExplorer() {
  const [active, setActive] = useState(3)
  const stage = buildStages[active]
  return (
    <div className="build-explorer">
      <div className="build-stage-tabs" role="tablist" aria-label="Build workflow stages">
        {buildStages.map((item, index) => <button key={item.label} role="tab" aria-selected={active === index} onClick={() => setActive(index)}>{item.label}</button>)}
      </div>
      <div className="build-stage-card" role="tabpanel">
        <div className="build-stage-copy"><span className="eyebrow">ITERATION STEP {String(active + 1).padStart(2, "0")}</span><h3>{stage.title}</h3><p>{stage.note}</p></div>
        <div className="build-visual" aria-label="Illustrative compilation diagram">{stage.visual.map((item, index) => <div key={`${item}-${index}`} className={item.includes("✓") ? "build-file is-reused" : item.includes("⇄") ? "build-file is-live" : "build-file"}><i>{item.includes(".cpp") ? "C" : item.includes(".o") ? "O" : item.includes(".exe") ? "E" : item.includes(".dll") ? "D" : "*"}</i>{item}</div>)}</div>
      </div>
      <div className="build-rail" aria-hidden="true"><span style={{ width: `${((active + 1) / buildStages.length) * 100}%` }} /></div>
      <p className="fine-print">A real engineering progression. The diagram is illustrative; timings are intentionally omitted.</p>
    </div>
  )
}

export default function Portfolio() {
  return (
    <main className="portfolioPage">
      <header className="portfolio-topbar">
        <a className="portfolio-mark" href="/" aria-label="Mimita home"><span className="mark-box">M</span><span>MIMITA<span className="mark-slash">/</span>JORJ1357</span></a>
        <nav className="portfolio-nav" aria-label="Portfolio sections">{sections.map(([id, label]) => <a key={id} href={`#${id}`}>{label}</a>)}</nav>
        <a className="contact-small" href="mailto:hello@mimita.fun">CONTACT <span>↗</span></a>
      </header>

      <section className="portfolio-hero" id="top">
        <div className="hero-copy">
          <p className="eyebrow"><span className="live-dot" /> INDEPENDENT GAME + TOOLS DEVELOPER</p>
          <h1>I make complex<br /><em>systems playable.</em></h1>
          <p className="hero-intro">I build movement, multiplayer, physics, and creative tools by turning a big idea into something you can run, inspect, and improve.</p>
          <div className="hero-actions"><a className="button-primary" href="#work">SEE THE WORK <span>↓</span></a><a className="button-quiet" href="mailto:hello@mimita.fun">LET’S BUILD SOMETHING <span>↗</span></a></div>
          <div className="hero-tags"><span>C++17</span><span>OPENGL</span><span>LUA</span><span>REAL-TIME SYSTEMS</span></div>
        </div>
        <ShotScene />
        <div className="hero-footnote"><span>01 / BUILD A FEELING</span><span>Move fast. Make it visible. Learn from play.</span></div>
      </section>

      <section className="portfolio-strip" aria-label="Selected engineering areas"><div><b>60 Hz</b><span>authoritative server</span></div><div><b>C++ / Lua</b><span>engine + behavior</span></div><div><b>LIVE</b><span>iterate without a full restart</span></div><div><b>PLAYTEST</b><span>prove it in the running game</span></div></section>

      <section className="portfolio-section work-section" id="work">
        <div className="section-heading"><p className="eyebrow">01 — SELECTED WORK</p><h2>Built to be <em>felt.</em></h2><p>One project lets me work across the stack: from a movement input to a multiplayer game loop to tools that make the next experiment easier.</p></div>
        <div className="work-grid">
          <article className="work-card movement-card"><div className="card-topline"><span>GAMEPLAY SYSTEMS</span><span>01 / 03</span></div><div className="movement-visual"><div className="speed-lines"/><div className="movement-map"><i/><i/><i/><i/><div className="map-player">▲</div><div className="map-trail"/></div><span className="map-coord">AIR CONTROL / OMNI DASH</span></div><div className="work-copy"><h3>Movement with a point of view</h3><p>Quake and Doom inspired movement shooter. Character movement, air acceleration, dash, weapons, NPCs, and maps come together in something you can actually play.</p><span className="status-pill status-live">PLAYABLE PROJECT</span></div></article>
          <article className="work-card physics-card"><div className="card-topline"><span>PHYSICS + EXPERIMENTS</span><span>02 / 03</span></div><div className="physics-visual"><div className="physics-grid"/><div className="axis axis-x"/><div className="axis axis-y"/><div className="orbit orbit-one"/><div className="orbit orbit-two"/><div className="physics-car"><span/><i/><i/><i/><i/></div><div className="physics-readout">SIM / COMPARE<br /><b>FRAME → FRAME</b></div></div><div className="work-copy"><h3>Physics you can interrogate</h3><p>Vehicle dynamics, continuous collision detection, character motion, and rigid-body simulation. I compare behavior against references and inspect state tick by tick.</p><span className="status-pill status-progress">EXPERIMENTS IN PROGRESS</span></div></article>
          <article className="work-card tools-card"><div className="card-topline"><span>DEVELOPER TOOLS</span><span>03 / 03</span></div><div className="tools-visual"><div className="tool-window"><div className="tool-title"><i/><i/><i/><span>CREATOR / LIVE SESSION</span></div><div className="tool-sidebar"><b>SCENE</b><span>◧ World</span><span>◈ Actor</span><span>▱ Light</span><span>♫ Sound</span></div><div className="tool-canvas"><div className="tool-object"><i/><i/><i/><span/></div><div className="tool-gizmo">＋</div><div className="tool-gridline"/></div><div className="tool-timeline"><span>00:00</span><i/><i/><i/><i/><i/><span>00:03</span></div></div></div><div className="work-copy"><h3>Tools that shorten the loop</h3><p>Runtime configuration, DLL hot reload, scripting, and creator-tool prototypes for worlds, animation, and interactive content.</p><span className="status-pill status-progress">TOOLS IN DEVELOPMENT</span></div></article>
        </div>
      </section>

      <section className="network-section" id="network">
        <div className="network-copy"><p className="eyebrow">02 — MULTIPLAYER, MADE LEGIBLE</p><h2>Every player sees<br />the same <em>game.</em></h2><p>The server is the referee. Clients send their inputs and actions; the server checks them, simulates the world, and sends accepted state back out.</p><p className="network-foot">Clear ownership makes multiplayer easier to reason about, debug, and trust.</p><span className="status-pill status-live">SERVER-AUTHORITATIVE · 60 HZ</span></div>
        <div className="network-demo"><div className="demo-caption"><span>PACKET FLOW / CONCEPTUAL</span><span>◇ LIVE MODEL</span></div><NetworkDiagram /><div className="network-legend"><span><i className="legend-input"/> input / action</span><span><i className="legend-state"/> accepted state</span><span>delay varies by connection</span></div></div>
      </section>

      <section className="workflow-section" id="workflow">
        <div className="section-heading"><p className="eyebrow">03 — HOW I BUILD</p><h2>Make each loop <em>smaller.</em></h2><p>Speed comes from removing repeated work and making the next result visible. Tap a stage to see the reason behind the change.</p></div>
        <BuildExplorer />
        <div className="method-row"><div><span className="method-num">A</span><h3>Describe the result</h3><p>What should a player or creator be able to do?</p></div><div><span className="method-num">B</span><h3>Make it observable</h3><p>Add measurements that show what is working and what is not.</p></div><div><span className="method-num">C</span><h3>Try it for real</h3><p>Run the feature, play it, find the rough edge, and iterate.</p></div></div>
      </section>

      <section className="ai-section">
        <div className="ai-art" aria-hidden="true"><div className="ai-orbit orbit-a"/><div className="ai-orbit orbit-b"/><div className="ai-core">GOAL</div><span className="ai-node node-one">ASK</span><span className="ai-node node-two">BUILD</span><span className="ai-node node-three">CHECK</span><span className="ai-node node-four">PLAY</span><span className="ai-spark">✳</span></div>
        <div className="ai-copy"><p className="eyebrow">04 — AI AS A POWER TOOL</p><h2>I bring the direction.<br />AI speeds up the <em>loop.</em></h2><p>I use AI to explore options, translate goals into implementation steps, and handle more of the routine coding. My job is to give it a clear target, supply useful tools and evidence, then review what we build in the running game.</p><div className="ai-steps"><span>01 / define the goal</span><span>02 / build a small slice</span><span>03 / measure + playtest</span><span>04 / keep what works</span></div><p className="fine-print">AI helps make more experiments possible. The result still has to work.</p></div>
      </section>

      <section className="portfolio-section now-section" id="now">
        <div className="now-heading"><p className="eyebrow">05 — WHAT I CAN HELP WITH</p><h2>Bring me the hard<br /><em>first version.</em></h2><p>I’m at my best when a problem is concrete enough to try and open enough to explore.</p></div>
        <div className="now-list"><div className="now-item"><span>01</span><div><h3>Gameplay + engine features</h3><p>Movement, weapons, vehicles, collision, and simulation.</p></div><i>↗</i></div><div className="now-item"><span>02</span><div><h3>Multiplayer systems</h3><p>Client/server flows, authoritative simulation, and runtime diagnosis.</p></div><i>↗</i></div><div className="now-item"><span>03</span><div><h3>Physics investigation</h3><p>Reproducible experiments, reference comparisons, and iteration.</p></div><i>↗</i></div><div className="now-item"><span>04</span><div><h3>Tools + creative workflows</h3><p>Make scripting, editing, and testing easier to reach.</p></div><i>↗</i></div>
          <div className="learning-note"><span className="learning-icon">[ ? ]</span><div><b>ALWAYS LEARNING</b><p>I don’t pretend every answer lives in my head. I’m comfortable finding the right reference, testing the idea, and updating my understanding from evidence.</p></div></div>
        </div>
      </section>

      <footer className="portfolio-footer">
        <div className="footer-orbit" aria-hidden="true">J</div><p className="eyebrow">HAVE A SYSTEM YOU WANT TO MAKE REAL?</p><h2>Let’s build<br /><em>the playable version.</em></h2><div className="footer-actions"><a className="button-primary" href="mailto:hello@mimita.fun">EMAIL ME <span>↗</span></a><a className="button-quiet" href="https://github.com/jorj1357/mimita-public" target="_blank" rel="noreferrer">EXPLORE THE REPO <span>↗</span></a></div><div className="footer-meta"><span>TYLER “JORJ1357” ALI</span><span>BUILT INSIDE MIMITA.FUN</span><a href="/jorj1357">MUSIC + SOCIALS ↗</a><a href="#top">BACK TO TOP ↑</a></div>
      </footer>
    </main>
  )
}
