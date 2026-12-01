# Rocket League Vehicle Arena playtest — 2026-12-01

## Outcome

Added today's playtest reports and exact user excerpts to the existing staged-acceptance issue `issue-41547751ca1c`, and routed focused follow-ups to the existing vehicle input issue `issue-60e46e12db9b` and settling issue `issue-a4958b2df5e5`. The report preserves accepted camera/controller/air-control areas, prioritizes vehicle contact and physics, and separates observations from hypotheses (COM, rounded hit shape, wheel contact, Bullet integration).

## Live evidence read

Read-only inspection of run `20261201_162405`: `rl_arena`, Vehicle Arena Free Play, one client and one server, zero NPCs; client PID 20280 and server PID 10572. Recent client `vehicle.input.local` records at 2026-12-01T16:36:08.383Z through 16:36:11.423Z show `gamepad_connected=true` but `focused=false`, `raw_throttle_axis=0`, `throttle=0`, `idle=true`. This does not prove whether R2 was physically pressed. The run pins build `2026-11-30T06:53:14.724296Z:dfe2f9549de1944683a1678755899943c012012ce69eab3044cd96492a01a1e6`; dev-loop status marked that artifact stale versus the pending checkout batch, so it is not evidence for pending source changes. No control input was sent; the live run/processes were left untouched.

## Research

Psyonix gameplay engineer Jared Cone's 2018 GDC deck identifies Bullet as Rocket League's physics engine. Unreal's standard backend differs: UE4.27 docs identify PhysX as default; UE5 docs describe Chaos/Chaos Vehicles. Bullet's repository license is zlib, with exceptions for `Extras` and `examples/ThirdPartyLibs`. Sources: [Psyonix GDC physics deck](https://media.gdcvault.com/gdc2018/presentations/Cone_Jared_It_Is_Rocket.pdf#page=6), [Epic UE4.27 physics](https://dev.epicgames.com/documentation/en-us/unreal-engine/physics?application_version=4.27), [Epic UE5 physics](https://dev.epicgames.com/documentation/unreal-engine/physics-in-unreal-engine), [Bullet license](https://github.com/bulletphysics/bullet3/blob/master/LICENSE.txt). Current project spec still requires one shared in-house physics world and no second engine without measured gap/integration review.

## Limits and next step

No source/spec/config change, build, automated test, gameplay input, or process action was made; the live run was inspected read-only. Current vehicle specs already require user-driven acceptance before automated behavior gates. Next work is a code/spec trace of input -> fixed-tick vehicle state -> wheel/chassis contact -> support/rest -> client/server presentation, followed by one narrow human-driven correction at a time. The present idle/unfocused window cannot prove the R2 symptom; no new regression record was created because today's root cause is not yet established.
