import { useState, useEffect, useRef, useCallback } from "react"

import "../App.css"

import Layout from "../components/Layout"
import FeedbackBox from "../components/FeedbackBox"

const GITHUB_REPO = "jorj1357/mimita-public"

export default function Download() {
  const [version, setVersion] = useState(null)
  const [launcher, setLauncher] = useState(null)
  const [error, setError] = useState(null)
  const [downloading, setDownloading] = useState(false)
  const downloadingRef = useRef(false)

  useEffect(() => {
    fetch("/api/game/version")
      .then((res) => res.json())
      .then((data) => setVersion(data))
      .catch(() => {})
    const controller = new AbortController()
    fetch(`https://api.github.com/repos/${GITHUB_REPO}/releases/latest`, { signal: controller.signal })
      .then(res => res.ok ? res.json() : null)
      .then(release => {
        const asset = release?.assets?.find(item => item.name === "MimitaLauncher.exe")
        if (asset?.browser_download_url) setLauncher({ url: asset.browser_download_url, tag: release.tag_name })
      })
      .catch(() => {})
    return () => controller.abort()
  }, [])

  const gameVersion = version?.version || ""
  const downloadUrl = launcher?.url || (gameVersion
    ? `https://github.com/${GITHUB_REPO}/releases/download/v${gameVersion}/mimita-game-v${gameVersion}.zip`
    : "")
  const fileSize = version ? (version.file_size_mb || "~1") : "~1"

  const doDownload = useCallback(() => {
    if (downloadingRef.current || !downloadUrl) return
    downloadingRef.current = true
    setDownloading(true)
    setError(null)
    fetch("/api/track/download", {
      method: "POST",
      credentials: "include",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ source: "website", platform: "windows" })
    }).catch(() => {})

    window.location.href = downloadUrl
    setTimeout(() => {
      if (!document.hidden) {
        setError("Download didn't start automatically. Click the button above!.")
      }
      setDownloading(false)
      downloadingRef.current = false
    }, 3000)
  }, [downloadUrl])

  return (
    <Layout>
      <div className="downloadPage">
        <video
          autoPlay
          loop
          muted
          playsInline
          preload="auto"
          className="downloadGif"
        >
          <source src="/mimita-preview-small-compressed.mp4" type="video/mp4" />
        </video>

        <button className="downloadButton" onClick={doDownload}
                disabled={downloading || !downloadUrl}>
          {downloading ? "DOWNLOADING..." : launcher ? "DOWNLOAD MIMITA LAUNCHER" : gameVersion ? `DOWNLOAD v${gameVersion} ZIP` : "LOADING..."}
        </button>

        {error && (
          <p className="downloadError">
            {error}
          </p>
        )}

        <p className="downloadInfo">
          {launcher
            ? `Run MimitaLauncher.exe to install ${launcher.tag} and check for updates.`
            : `Legacy game ZIP (about ${fileSize} MB). Extract All, then run mimita.exe. Launcher unavailable for this release.`}
        </p>

        {version && (
          <div className="downloadVersion">
            <span>Version: {version.version}</span>
            <span>Released: {version.release_date}</span>
            <span>Size: {fileSize} MB</span>
          </div>
        )}

        <div className="downloadWhat">
          <h2 className="downloadWhatTitle">WHAT IS MIMITA?</h2>
          <p>
            MiMITA ("Movement is More Important Than Aim") is a FREE, awesome,
            open-source, movement-based PvP shooter for Windows 64-bit.
            <br/>
            u can dash, double jump, climb walls (by holding space and walking into it) 
            combining simple movement actions creates emergent movement tech. <br/>
            This is in the spirit of CS:GO surfing/kz/bhop,
            TF2 rocket jumping,
            rocket league freestyling,
            osu! constant movement,
            and Super Smash Bros. Melee-style jank.
            <br/>
            Over time, MiMITA should also become a hangout/creative platform:
            chat, create your own worlds/software/art, play casual/less competitive/more party games, synchronized worldwide music events,
            and weird worlds to explore.
          </p>
          <p>
            The game is built entirely from source in the public
            GitHub repository and released under the MIT License.
          </p>
        </div>

        <div className="downloadLegal">
          <p>
            Free code signing (hopefully ) provided by{" "}
            <a href="https://about.signpath.io" target="_blank" rel="noopener noreferrer">SignPath.io</a>,
            certificate by{" "}
            <a href="https://signpath.org" target="_blank" rel="noopener noreferrer">SignPath Foundation</a>.
          </p>
          <p>
            <a href="/privacy">Privacy Policy</a> ·{" "}
            <a href="/uninstall">Uninstall</a>
          </p>
        </div>
      </div>

      <FeedbackBox pageName="download" />
    </Layout>
  )
}
