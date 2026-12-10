# issue-bd35df734e99: Disaster systems: prove current disasters and expand reusable cross-mode gameplay primitives

## Human report (verbatim, immutable)

> Okay, I wanted to talk about some general issues I found with the game. Survive the disasters mode, the fog needs to needs to disappear after the game is done. And I'm not at 60 hertz performance on Survive the Disasters. So if you, if you are in Survive the Disaster then you leave and then you rejoin, like all the stuff needs to be clear, cleared. And then maybe we could spend time like making a nice plan about how to, like because I feel we might be getting to a point where we could just have a general function that we call that just clears anything special that a game mode does, like fog or rain or special skybox effects or just anything strange that a game mode might do that you might, that you probably don't want in another game mode. Also, if you die in Survive the Disasters, it needs to be like you just, you spawn again instantly, but it says you're, for this round you can still play but it won't, it won't count, your points won't count. And also when a disaster starts, don't teleport everybody back to the same spot. Just start the disaster and then just let everybody, just let everybody be at the same spot. Also NPCs with the big body, we need some kind of, we need to work with AI about this to get, I have custom animations for like all the monster avatars in Blender. And if we could find, like if we can just find the file and then like export them with a Python script of some sort because it's just all like using the same somewhat keyframes and stuff. Or if you could be able to investigate that file and then export them and get them into the repo like in a format that like makes sense, that would be awesome. If we can just get that to happen. And then yeah, clear the fog after the game's done. We need like a specific map. We need to, I feel like we should, we should make the map editor better for this because all I really do in Blender is like like putting one block down and then vertex snapping. So if we could do like, like point line plane or point line face, like the smallest face of something is a triangle. And so you just like stack triangles over and over together. Like that's what you collide with, but you might be able to present it like a square or something. Also NPC like client, track the NPC positions because I'm still, they still jitter back and forth. I don't know why
> 
> can u put these in issue tracker
> 
> and need to maek more disasaters and prove the ones working right now are workgin
> 
> and make the first disasters prove that general systems work and work across gamemodes it would be really nice to use thi smode to 
> 
> like gravit gun , phsical entities lek crates
> 
> destructible world
> arbitrary .glb import and use liek a duck, a soda can , more weapon models, etc 
> 
> and for fun genreally


## Agent suggestion

### 2026-12-09T20:35:52.794Z — payload-cart-contact-probe

Repeated request noted 2026-12-09 (ctx-d8ed21e965d6): user asks to strengthen the shared physical-entity system via Rocket League work first (compare vs RocketSim/Bullet, remove vehicle special cases) SO a GMod-style gravity gun becomes possible later; explicit sequencing: RL now, grav gun later. Grav-gun prerequisites from RL audit: stable dynamic-vs-static/dynamic contact in PhysicalEntity (persistent manifold, warm start, sleep incl. angular), generic grab constraint/force application to any physical entity, authoritative server contact events. Do not build grav gun on vehicle-only paths. Owner: unassigned; sequence after RL solver slices in issue-76c1a6c2ff82.
