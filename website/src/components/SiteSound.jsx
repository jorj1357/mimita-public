import { useEffect } from "react"
import { getSiteSound, observeSiteMedia, setSiteSound } from "../audio/site-sound"
import { useSiteSound } from "../audio/useSiteSound"

export default function SiteSound() {
  const enabled = useSiteSound()
  useEffect(() => observeSiteMedia(), [])
  return (
    <div style={{ display: "flex", justifyContent: "flex-end", padding: "2px 8px",
      background: "#171717", position: "relative", zIndex: 10 }}>
      <button type="button" aria-pressed={enabled} onClick={() => setSiteSound(!getSiteSound())}
        style={{ font: "inherit", padding: "4px 9px", cursor: "pointer", color: "#fff",
          background: "#171717", border: "1px solid #aaa", borderRadius: 3 }}>
        Sound: {enabled ? "on" : "off"}
      </button>
    </div>
  )
}
