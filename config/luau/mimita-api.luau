-- Generated from config/luau/capabilities.json by
-- devscripts/luau-api-docs.py. Completion/documentation stub only.
local mimita = {}
mimita.log = mimita.log or {}
function mimita.log.info(text) end
mimita.log = mimita.log or {}
function mimita.log.warn(text) end
mimita.log = mimita.log or {}
function mimita.log.error(text) end
mimita.world = mimita.world or {}
function mimita.world.get_time() end
mimita.world = mimita.world or {}
function mimita.world.find_actors(filter) end
mimita.player = mimita.player or {}
function mimita.player.input(player_id) end
mimita.entity = mimita.entity or {}
function mimita.entity.spawn_part(spec) end
mimita.entity = mimita.entity or {}
function mimita.entity.remove_part(part_id) end
mimita.part = mimita.part or {}
function mimita.part.set_physics(part_id, props) end
mimita.part = mimita.part or {}
function mimita.part.impulse(part_id, ix, iy, iz) end
mimita.part = mimita.part or {}
function mimita.part.find_nearest(player_id, radius) end
mimita.part = mimita.part or {}
function mimita.part.grab(player_id, part_id, options?) end
mimita.part = mimita.part or {}
function mimita.part.set_grab_distance(player_id, distance_m) end
mimita.part = mimita.part or {}
function mimita.part.release(player_id, options?) end
mimita.part = mimita.part or {}
function mimita.part.throw(player_id, part_id, speed) end
mimita.actor = mimita.actor or {}
function mimita.actor.apply_damage(actor_id, amount, kx?, ky?, kz?) end
mimita.ui = mimita.ui or {}
function mimita.ui.notify(text) end
mimita.sound = mimita.sound or {}
function mimita.sound.play(name, volume?) end
function mimita.on_tick(fn) end
function mimita.on_interact(fn) end
function mimita.on_attack(fn) end
mimita.world = mimita.world or {}
function mimita.world.get_aim_point(player_id) end
mimita.world = mimita.world or {}
function mimita.world.raycast(player_id, max_distance_m?) end
mimita.npc = mimita.npc or {}
function mimita.npc.request_goal(actor_id or array<actor_id>, goal) end
mimita.npc = mimita.npc or {}
function mimita.npc.clear_goal(actor_id or array<actor_id>) end
