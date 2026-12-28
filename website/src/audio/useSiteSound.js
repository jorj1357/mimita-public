import { useSyncExternalStore } from "react"
import { getSiteSound, subscribeSiteSound } from "./site-sound"

export function useSiteSound() {
  return useSyncExternalStore(subscribeSiteSound, getSiteSound, () => false)
}
