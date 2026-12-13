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
function mimita.part.apply_force(part_id, fx, fy, fz) end
mimita.part = mimita.part or {}
function mimita.part.get_state(part_id) end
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
function mimita.actor.get_state(actor_id) end
mimita.actor = mimita.actor or {}
function mimita.actor.apply_damage(actor_id, amount, kx?, ky?, kz?) end
mimita.ui = mimita.ui or {}
function mimita.ui.notify(text) end
mimita.sound = mimita.sound or {}
function mimita.sound.broadcast(name, position, volume?) end
mimita.sound = mimita.sound or {}
function mimita.sound.play(name, volume?) end
mimita.game = mimita.game or {}
function mimita.game.round() end
mimita.game = mimita.game or {}
function mimita.game.on_round_phase(fn) end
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
mimita.profile = mimita.profile or {}
function mimita.profile.get(player_id) end
mimita.profile = mimita.profile or {}
function mimita.profile.grant(player_id, gold, xp, reason, source_event_id) end
mimita.profile = mimita.profile or {}
function mimita.profile.save(player_id) end
mimita.profile = mimita.profile or {}
function mimita.profile.load(player_id) end
mimita.reward = mimita.reward or {}
function mimita.reward.on_kill(fn) end
mimita.reward = mimita.reward or {}
function mimita.reward.get_share(kill_id, player_id) end
mimita.shop = mimita.shop or {}
function mimita.shop.offers() end
mimita.shop = mimita.shop or {}
function mimita.shop.purchase(player_id, offer_id) end
mimita.combat = mimita.combat or {}
function mimita.combat.on_hit(fn) end
mimita.effect = mimita.effect or {}
function mimita.effect.spawn(spec) end
mimita.ui = mimita.ui or {}
function mimita.ui.damage_number(spec) end
mimita.camera = mimita.camera or {}
function mimita.camera.shake(pitch, yaw) end
mimita.actor = mimita.actor or {}
function mimita.actor.spawn(spec) end
mimita.actor = mimita.actor or {}
function mimita.actor.remove(actor) end
mimita.actor = mimita.actor or {}
function mimita.actor.heal(actor, amount) end
mimita.npc = mimita.npc or {}
function mimita.npc.set_behavior(npc, preset) end
mimita.npc = mimita.npc or {}
function mimita.npc.set_loadout(npc, weapon_ids, starting_weapon) end
mimita.interaction = mimita.interaction or {}
function mimita.interaction.add(spec) end
mimita.interaction = mimita.interaction or {}
function mimita.interaction.on_activate(fn) end
mimita.trigger = mimita.trigger or {}
function mimita.trigger.add(spec) end
mimita.trigger = mimita.trigger or {}
function mimita.trigger.on_touch(fn) end
mimita.trigger = mimita.trigger or {}
function mimita.trigger.on_leave(fn) end
mimita.environment = mimita.environment or {}
function mimita.environment.set(spec) end
mimita.world = mimita.world or {}
function mimita.world.set_spawn(position) end
mimita.world = mimita.world or {}
function mimita.world.return_to_spawn(player_id) end
mimita.entity = mimita.entity or {}
function mimita.entity.spawn_item(spec) end
mimita.entity = mimita.entity or {}
function mimita.entity.remove_item(instance_id) end
mimita.item = mimita.item or {}
function mimita.item.pickup(player_id, instance_id) end
mimita.item = mimita.item or {}
function mimita.item.drop(player_id, item_id, options?) end
mimita.profile = mimita.profile or {}
function mimita.profile.has_item(player_id, item_id) end
mimita.profile = mimita.profile or {}
function mimita.profile.items(player_id) end
mimita.player = mimita.player or {}
function mimita.player.grant_weapon(player_id, weapon_id, options?) end
mimita.player = mimita.player or {}
function mimita.player.equip_weapon(player_id, weapon_id) end
mimita.player = mimita.player or {}
function mimita.player.unequip_weapon(player_id) end
mimita.player = mimita.player or {}
function mimita.player.weapon_state(player_id) end
mimita.actor = mimita.actor or {}
function mimita.actor.grab(player_id, actor_id, options?) end
mimita.actor = mimita.actor or {}
function mimita.actor.release(player_id, options?) end
mimita.actor = mimita.actor or {}
function mimita.actor.throw(player_id, speed) end
