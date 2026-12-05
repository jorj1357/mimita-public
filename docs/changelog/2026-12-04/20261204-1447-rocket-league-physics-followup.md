# Rocket League physics report follow-up

Appended the creator's verbatim follow-up to the existing RL freeplay car+ball physics issue (`issue-9a83c12db29a`) and added a discussion note that keeps the symptoms as separate, unproven observations.

Read-only runtime intake: `20261204_143456`, map `rl_arena`, mode 60 (Vehicle Arena - Rocket League Free Play), client PID 17596, server PID 23584. Executable build ID `2026-12-03T23:03:43.407242Z:7a2d3a53cbe14c16f733d627dd4732c74e097dcd23a8ea8f9c1db17b83f1635f`; loaded game DLL generation 1026. The run was `source_current=false`; it cannot prove current source behavior or reproduce the new symptoms. It appeared to be an NPC Dev run, so it was left untouched.

No code/configuration/spec changes, build, or behavior claim. The existing recovery plan directs the next owner to isolate one visible scenario, trace the first incorrect contact/velocity state through wheel support, wall adhesion, ball contact and shared solver, then compare against pinned RocketSim/Bullet references. Do not assume a config-only sticky-force edit will address velocity loss, wall support, ball response or missing arena collision.
