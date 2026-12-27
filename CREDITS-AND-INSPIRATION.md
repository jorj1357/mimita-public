2026 12 20 0953 jorj

https://github.com/blender/blender - refrence for doing animations works right now 

2026 12 13 1411 jorj

https://github.com/bulletphysics/bullet3 bullet phiscs refrcen, generarl phiscs here 

https://github.com/ZealanL/RocketSim rocketsim  do 20 min of gamepla per secong , has like wheels phsics i think?

https://github.com/adventure-gpt/catsim-public catsim for rocket leauge , bti for bit recreation 100% tick for ticka ccurate? 

2026 12 08 1021 jorj

https://github.com/lewistardif/RocketLeagueMinecraft/blob/main/crates/rl_car_core/src/camera.rs 

https://github.com/dougwhite/RocketLaboratory maybe 

https://github.com/bakkesmodorg/BakkesModSDK bakkesmodddddd 

https://github.com/bakkesmodorg/DollyCamPlugin2

https://github.com/lufemas/rocketleague-godot

2026 10 13 1133 jorj todo explain and expand this doc but 

like
tehre is so much 
things
that i  am drawing inspiration from
its like  i i feel likeim jsut  mishmashing all thee things that exist right now together 

also todo make htis nic and pretty and good lookingn 

but off top m head 

2026 10 17 1148
retrograd: ragdoll a/d left/right arm grabbing, realisitc ish movement, juggernaut mode, blood effects

csgo, tf2, cs2, phoon, skrudge: bunnyhopping, movement

basketball irl: stop and go movement quick 

soccer: fakes and jukes

bomb tag on roblox: fakes and jukes 

2026 10 17 1149 jorj todo sort this and make prettier

## Rocket League / RocketSim reference

Rocket League is a game by Psyonix/Epic Games. MiMITA is not affiliated with
Psyonix, Epic Games, or RocketSim, and does not ship Rocket League code or
assets.

[RocketSim](https://github.com/ZealanL/RocketSim) by ZealanL is an
MIT-licensed reverse-engineered simulation used as a public reference for the
vehicle arena. Pinned reference commit:
`c2baacb8f4b441dd8505e63c2aeb5a1679b60b02` (2026-07-14).

MiMITA references RocketSim's published constants and behavior model: car mass
180, gravity 6.5 m/s^2, car-world friction 0.3 and restitution 0.3, auto-roll
force 1 m/s^2 and torque 80, auto-flip impulse 2 m/s and torque 50 rad/s^2 for
0.4 s, sticky force 0.5-1.5 g, non-sticky friction 0.1/0.5/1.0 by surface
normal, and boost along the car's local forward axis. No RocketSim source is
vendored; MiMITA's solver and implementation are its own.

Exact GitHub references for future engineering review:

- RocketSim (ZealanL): <https://github.com/ZealanL/RocketSim>. MiMITA's pinned
  comparison source is commit `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`;
  use its code and documentation as a public behavioral reference.
- Bullet Physics SDK (official): <https://github.com/bulletphysics/bullet3>.
  Use its collision, contact-manifold, constraint-solver, and raycast-vehicle
  implementation as an engineering reference. The RocketSim vendored Bullet
  snapshot may differ from current upstream; pin the exact revision when a
  comparison or integration decision is made.

These repositories are references only. No source is copied or vendored by this
credit entry; preserve the applicable upstream license notices if that changes.

RocketSim is MIT licensed:

```text
MIT License

Copyright (c) 2022 ZealanL

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
``` 

## Code editor — ImGuiColorTextEdit

[ImGuiColorTextEdit](https://github.com/BalazsJako/ImGuiColorTextEdit) by
BalazsJako is the MIT-licensed reference for MiMITA's line-selection mode and
drag behavior. Reference commit `ca2f9f1462e3b60e56351bc466acda448c5ea50d`.
MiMITA uses its own rendering and buffer integration and selects a line on
double-click as requested.

Upstream [MIT license](https://github.com/BalazsJako/ImGuiColorTextEdit/blob/master/LICENSE)

```text
MIT License

Copyright (c) 2017 BalazsJako

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
