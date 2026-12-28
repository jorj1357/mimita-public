// R-WEBSITE-SOUND-01. The single permission for site-owned sound.
const key = "mimita-site-sound"
const listeners = new Set()
const media = new Set()
const activeAudio = new Set()
let enabled = false
try { enabled = localStorage.getItem(key) === "on" } catch { /* Storage is optional. */ }

export const getSiteSound = () => enabled
export function subscribeSiteSound(listener) {
  listeners.add(listener)
  return () => listeners.delete(listener)
}

function applyPermission(element) {
  element.muted = !enabled
}

export function setSiteSound(value) {
  if (enabled === value) return
  enabled = value
  try { localStorage.setItem(key, value ? "on" : "off") } catch { /* Storage is optional. */ }
  for (const element of media) applyPermission(element)
  for (const element of activeAudio) applyPermission(element)
  for (const listener of listeners) listener()
}

export function createSiteAudio(src) {
  const element = new Audio(src)
  applyPermission(element)
  element.addEventListener("play", () => {
    activeAudio.add(element)
    applyPermission(element)
  })
  for (const event of ["pause", "ended", "error"]) {
    element.addEventListener(event, () => activeAudio.delete(element))
  }
  return element
}

export function observeSiteMedia() {
  function visit(root, add) {
    if (root.nodeType !== 1) return
    const elements = [...(root.matches("video, audio") ? [root] : []),
      ...root.querySelectorAll("video, audio")]
    for (const element of elements) {
      // Portfolio players handle their individual mute state through the same permission.
      if (element.hasAttribute("data-site-sound-managed")) continue
      if (add && !media.has(element)) {
        media.add(element)
        try { element.volume = 0.1 } catch { /* Some mobile browsers own volume. */ }
        applyPermission(element)
      } else if (!add) media.delete(element)
    }
  }
  visit(document.documentElement, true)
  const observer = new MutationObserver(records => {
    for (const record of records) {
      for (const node of record.removedNodes) visit(node, false)
      for (const node of record.addedNodes) visit(node, true)
    }
  })
  observer.observe(document.documentElement, { childList: true, subtree: true })
  function guard(event) {
    const element = event.target
    if (media.has(element) && !enabled && !element.muted) element.muted = true
  }
  document.addEventListener("volumechange", guard, true)
  document.addEventListener("play", guard, true)
  return () => {
    observer.disconnect()
    document.removeEventListener("volumechange", guard, true)
    document.removeEventListener("play", guard, true)
    media.clear()
  }
}
