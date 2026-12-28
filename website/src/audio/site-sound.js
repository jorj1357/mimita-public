// R-PORTFOLIO-SOUND-08. Sound preference for portfolio players only.
const key = "mimita-portfolio-sound"
const listeners = new Set()
let enabled = false
try { enabled = localStorage.getItem(key) === "on" } catch { /* Storage is optional. */ }

export const getSiteSound = () => enabled

export function subscribeSiteSound(listener) {
  listeners.add(listener)
  return () => listeners.delete(listener)
}

export function setSiteSound(value) {
  if (enabled === value) return
  enabled = value
  try { localStorage.setItem(key, value ? "on" : "off") } catch { /* Storage is optional. */ }
  for (const listener of listeners) listener()
}
