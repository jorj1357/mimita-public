import { Link } from "react-router-dom"
import "../styles/portfolio.css"

export default function PortfolioAbout() {
  return (
    <main className="portfolioPage" id="top">
      <header className="portfolio-header">
        <Link to="/jorj1357/portfolio">Back to portfolio (new page)</Link>
      </header>
      <h1>About Tyler</h1>
      <p className="portfolio-lead">I like making tools that help people create.</p>
      <hr />
      <section>
        <h2>jorj1357</h2>
        <p><a href="https://open.spotify.com/artist/4Hdu6WV1G7zlNAs22Uv9Qn">Spotify artist</a> · About 50,000 monthly listeners as of 2026-12-23, per my estimate.</p>
        <ul>
          <li><a href="https://www.youtube.com/watch?v=ZM1jy0ZrBSw">Miss the Rage breakcore</a></li>
          <li><a href="https://www.youtube.com/watch?v=oyfopV7XuYc">Boiled One house remix</a></li>
          <li><a href="https://www.youtube.com/watch?v=fxpC6BNeetQ">Joji Will He house remix</a></li>
        </ul>
        <p>Music taught me production and how to share creative work.</p>
      </section>
      <hr />
      <section>
        <h2>What matters to me</h2>
        <p>I want people to feel capable of building things, understand the tools they use and keep control of their work and data.</p>
        <p>I enjoy challenging problems and the joy of seeing someone make something new with a tool I helped build.</p>
      </section>
      <hr />
      <section>
        <h2>Working with people</h2>
        <p>I am learning to coordinate people, AI agents and my own work around one goal. I like explaining decisions so others can examine them and disagree.</p>
      </section>
      <hr />
      <section>
        <h2>What I am learning</h2>
        <ul>
          <li>2D art and animation. I have less practice here and want to improve when the work calls for it.</li>
          <li>Advanced math and physics theory. I can investigate a simulation, and I want a stronger formal foundation.</li>
          <li>Concise communication. I often give more detail than people need and am practicing getting to the point.</li>
        </ul>
      </section>
      <hr />
      <section>
        <h2>History</h2>
        <Link to="/jorj1357/history">Read the creative timeline (new page)</Link>
      </section>
      <footer className="portfolio-footer">
        <Link to="/jorj1357/portfolio">Portfolio (new page)</Link>
        <a href="#top">Top ↑</a>
      </footer>
    </main>
  )
}
