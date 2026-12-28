import test from "node:test"
import assert from "node:assert/strict"

test("portfolio sound starts off and notifies players", async () => {
  globalThis.localStorage = { getItem: () => null, setItem: () => {} }
  const sound = await import("../audio/site-sound.js")
  assert.equal(sound.getSiteSound(), false)
  let changes = 0
  const unsubscribe = sound.subscribeSiteSound(() => changes++)
  sound.setSiteSound(true)
  assert.equal(sound.getSiteSound(), true)
  sound.setSiteSound(false)
  assert.equal(sound.getSiteSound(), false)
  assert.equal(changes, 2)
  unsubscribe()
})

test("Mode 4 falling artwork moves on a visible timescale", async () => {
  const { makePortfolioOrnaments } = await import("../data/portfolio-motion.js")
  const ornaments = makePortfolioOrnaments(30, Math.random, 4)
  assert.ok(ornaments.every(o => o.duration >= 35 && o.duration <= 70 && o.delay <= 0))
})
