import test from "node:test"
import assert from "node:assert/strict"

test("site sound starts off and silences active audio", async () => {
  globalThis.localStorage = { getItem: () => null, setItem: () => {} }
  globalThis.Audio = class extends EventTarget {
    muted = false
  }
  const sound = await import("../audio/site-sound.js")
  assert.equal(sound.getSiteSound(), false)
  const audio = sound.createSiteAudio("test.mp3")
  assert.equal(audio.muted, true)
  let changes = 0
  const unsubscribe = sound.subscribeSiteSound(() => changes++)
  sound.setSiteSound(true)
  audio.dispatchEvent(new Event("play"))
  assert.equal(audio.muted, false)
  sound.setSiteSound(false)
  assert.equal(audio.muted, true)
  assert.equal(changes, 2)
  unsubscribe()
})

test("Mode 4 falling artwork moves on a visible timescale", async () => {
  const { makePortfolioOrnaments } = await import("../data/portfolio-motion.js")
  const ornaments = makePortfolioOrnaments(30, Math.random, 4)
  assert.ok(ornaments.every(o => o.duration >= 35 && o.duration <= 70 && o.delay <= 0))
})
