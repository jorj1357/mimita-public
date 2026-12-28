// Portfolio background settings. Speeds are negative to represent downward motion.
export const portfolioMotion = {
  maxImages: 30,
  mobileImages: 12,
  lowPowerImages: 8,
  reducedMotionImages: 8,
  fallSeconds: 30,
  speedMin: -1,
  speedMax: -0.01,
  speedBias: 0.25,
  sizeMin: 1.5,
  sizeMax: 6,
  baseSizeVmin: 27,
  driftVw: 12,
  minTurnsPerSecond: 0.002,
  maxTurnsPerSecond: 0.06,
  rotationBias: 1,
  opacity: 0.48,
  mode3: {
    countDivisor: 3,
    minSizeMultiplier: 0.15,
    maxSizeMultiplier: 0.2,
    minTurnsPerSecond: 0.006,
    maxTurnsPerSecond: 0.012,
    angle: 0,
  },
}

export function makePortfolioOrnaments(count, random = Math.random, mode = 1) {
  const between = (a, b) => a + random() * (b - a)
  const c = portfolioMotion
  const professional = mode >= 3
  return Array.from({ length: count }, (_, i) => {
    // Spread starting positions across the viewport, with jitter in each column.
    const x = ((i * 17) % count + random()) / count * 110 - 5
    const speed = Math.abs(c.speedMin + (c.speedMax - c.speedMin) * Math.pow(random(), 1 / c.speedBias))
    const duration = mode === 4 ? 35 + random() * 35 : c.fallSeconds / Math.max(speed, 0.01)
    const minTurns = professional ? c.mode3.minTurnsPerSecond : c.minTurnsPerSecond
    const maxTurns = professional ? c.mode3.maxTurnsPerSecond : c.maxTurnsPerSecond
    const turns = minTurns + Math.pow(random(), c.rotationBias) * (maxTurns - minTurns)
    const minSize = professional ? c.sizeMin * c.mode3.minSizeMultiplier : c.sizeMin
    const maxSize = professional ? c.sizeMax * c.mode3.maxSizeMultiplier : c.sizeMax
    return {
      asset: Math.floor(random() * 7),
      x,
      y: between(0, 100),
      size: between(minSize, maxSize) * c.baseSizeVmin,
      angle: professional ? c.mode3.angle : between(0, 360),
      drift: professional ? 0 : between(-c.driftVw, c.driftVw),
      duration,
      delay: -random() * duration,
      spinDuration: 1 / turns,
      spinDirection: professional ? "normal" : random() < 0.5 ? "reverse" : "normal",
    }
  })
}
