import { getSiteSound, setSiteSound } from "../audio/site-sound"
import { useSiteSound } from "../audio/useSiteSound"

export default function PortfolioSound() {
  const enabled = useSiteSound()
  return (
    <button type="button" className="portfolio-motion-toggle" aria-pressed={enabled}
      onClick={() => setSiteSound(!getSiteSound())}>
      Sound: {enabled ? "on" : "off"}
    </button>
  )
}
