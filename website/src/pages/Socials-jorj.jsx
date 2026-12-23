
import "../App.css"

import Layout from "../components/Layout"
import { Link } from "react-router-dom"

export default function Jorj() {
  return (
    <Layout>

      <div className="socialsPage">

        <h1 className="socialsTitle">
          jorj1357 socials
        </h1>

        <div className="socialsLinks">
          <Link className="socialLink" to="/jorj1357/portfolio">
            Tyler Ali · Portfolio ↗
          </Link>
        </div>

        <div className="socialsLinks">

          <a
            href="https://www.youtube.com/@jorj1357"
            target="_blank"
            rel="noopener noreferrer"
            className="socialLink"
          >
            <img
              src="/youtube icon v1-optimized.webp"
              alt="youtube"
              className="socialIcon"
            />

            <span>
              jorj1357 : youtube
            </span>
          </a>

          <a
            href="https://open.spotify.com/artist/4Hdu6WV1G7zlNAs22Uv9Qn"
            target="_blank"
            rel="noopener noreferrer"
            className="socialLink"
          >
            <img
              src="/spotify logo v1-optimized.webp"
              alt="spotify"
              className="socialIcon"
            />

            <span>
              jorj1357 : spotify
            </span>
          </a>

          <a
            href="https://discord.com/invite/3tvw4htzkj"
            target="_blank"
            rel="noopener noreferrer"
            className="socialLink"
          >
            <img
              src="/discord icon v1-optimized.webp"
              alt="discord"
              className="socialIcon"
            />

            <span>
              jorj1357 : discord
            </span>
          </a>

          <a
            href="https://www.tiktok.com/@jorj1357v3"
            target="_blank"
            rel="noopener noreferrer"
            className="socialLink"
          >
            <img
              src="/tiktok icon v1-optimized.webp"
              alt="tiktok"
              className="socialIcon"
            />

            <span>
              jorj1357 : tiktok
            </span>
          </a>

          <a
            href="https://www.instagram.com/realjorj1357/"
            target="_blank"
            rel="noopener noreferrer"
            className="socialLink"
          >
            <img
              src="/instagram icon v1-optimized.webp"
              alt="instagram"
              className="socialIcon"
            />

            <span>
              jorj1357 : instagram
            </span>
          </a>

        </div>

        <h1
          className="socialsTitle"
          style={{
            marginTop: "100px"
          }}
        >
          jorj1357 : about
        </h1>

        <p
          className="aboutSmall"
          style={{
            maxWidth: "700px",
            margin: "0 auto 40px auto",
            textAlign: "center",
            lineHeight: "2"
          }}
        >
          this is how i initially started on the internet

          <br /><br />

          i still remember sitting in 10th grade history

          <br /><br />

          sneak watching this channel on my phone

          <br /><br />

          go from like 100 subs to 900

          <br /><br />

          in a week

          <br /><br />

          this project taught me & continues to teach me

          <br /><br />

          how counter intuitive the internet can be

          <br /><br />

          and how something so insignificant to u

          <br /><br />

          can become someone's entire world

          <br /><br />

          --- --- --- --- --- --- --- --- ---
        </p>

      </div>

    </Layout>
  )
}
