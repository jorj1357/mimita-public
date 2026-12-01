# Vehicle Arena physics intent clarified

## 2026-12-01

Updated `docs/specs/vehicles/rocketsim-parity.md` with the creator's answers to
the Vehicle Arena physics specification interview. The target is Rocket League
parity as far as practical, using RocketSim and Bullet for comparison and
learning, while implementing most behavior in MiMITA and considering library
integration only with measured evidence.

The clarified behavior covers no-bounce wheel-first landings, throttle-driven
roof recovery, gravity and momentum on walls/ceilings, preservation of accepted
controller and aerial behavior, exact collision/suspension debug display,
shared physical-object improvements, and human-led incremental playtesting.
Conflicting reference-derived assumptions and the old boost-only loop were
marked as non-authoritative proposals.

No source code, build, runtime, or automated test was changed or exercised.
The implementation still needs a source-level investigation and creator-driven
playtest before any behavior can be called fixed or accepted.
