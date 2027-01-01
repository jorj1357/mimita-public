-- Generated from config/luau/capabilities.json by
-- devscripts/luau-api-docs.py. Completion/documentation stub only.
-- Registry schema v2; remote_safe and permission metadata live in JSON.
local mimita = {}
mimita.log = mimita.log or {}
function mimita.log.info(text) end
function mimita.log.warn(text) end
function mimita.log.error(text) end
mimita.world = mimita.world or {}
function mimita.world.get_time() end
function mimita.world.get_block(id) end
function mimita.world.set_block(id, changes) end
function mimita.world.find_actors(filter) end
mimita.player = mimita.player or {}
function mimita.player.input(player_id) end
mimita.entity = mimita.entity or {}
function mimita.entity.spawn_part(spec) end
function mimita.entity.remove_part(part_id) end
mimita.part = mimita.part or {}
function mimita.part.set_physics(part_id, props) end
function mimita.part.apply_force(part_id, fx, fy, fz) end
function mimita.part.get_state(part_id) end
function mimita.part.impulse(part_id, ix, iy, iz) end
function mimita.part.find_nearest(player_id, radius) end
function mimita.part.grab(player_id, part_id) end
function mimita.part.set_grab_distance(player_id, distance_m) end
function mimita.part.release(player_id) end
function mimita.part.throw(player_id, part_id, speed) end
mimita.actor = mimita.actor or {}
function mimita.actor.get_state(actor_id) end
function mimita.actor.apply_damage(actor_id, amount, kx, ky, kz) end
mimita.ui = mimita.ui or {}
function mimita.ui.notify(text) end
function mimita.ui.get_scale() end
function mimita.ui.set_scale(scale) end
mimita.sound = mimita.sound or {}
function mimita.sound.broadcast(name, position, volume) end
function mimita.sound.play(name, volume) end
mimita.game = mimita.game or {}
function mimita.game.mode() end
function mimita.game.project_maps() end
function mimita.game.request_map(map_id) end
function mimita.game.match_state() end
function mimita.game.commit_match(state) end
function mimita.game.assign_team(actor_id, team) end
function mimita.game.start_map_vote(candidates, duration_seconds) end
function mimita.game.finish_map_vote(selected_map, reason) end
function mimita.game.map_vote_state() end
function mimita.game.vote_map(map_id) end
mimita.weapon = mimita.weapon or {}
function mimita.weapon.define(weapon_id, definition) end
function mimita.weapon.clear(weapon_id) end
mimita.npc = mimita.npc or {}
function mimita.npc.set_combat(npc_id, decision) end
function mimita.game.round() end
function mimita.game.on_round_phase(fn) end
function mimita.on_tick(fn) end
function mimita.on_interact(fn) end
function mimita.on_attack(fn) end
function mimita.world.get_aim_point(player_id) end
function mimita.world.raycast(player_id, max_distance_m) end
mimita.objective = mimita.objective or {}
function mimita.objective.get_state() end
function mimita.npc.request_goal(actor_id, goal) end
function mimita.npc.clear_goal(actor_id) end
function mimita.npc.set_move_input(actor_id, input) end
function mimita.npc.clear_move_input(actor_id) end
mimita.profile = mimita.profile or {}
function mimita.profile.get(player_id) end
function mimita.profile.grant(player_id, gold, xp, reason, source_event_id) end
function mimita.profile.save(player_id) end
function mimita.profile.load(player_id) end
mimita.reward = mimita.reward or {}
function mimita.reward.on_kill(fn) end
function mimita.reward.get_share(kill_id, player_id) end
mimita.shop = mimita.shop or {}
function mimita.shop.offers() end
function mimita.shop.purchase(player_id, offer_id) end
mimita.combat = mimita.combat or {}
function mimita.combat.on_hit(fn) end
mimita.object = mimita.object or {}
function mimita.object.on_click(fn) end
function mimita.object.on_hover(fn) end
mimita.effect = mimita.effect or {}
function mimita.effect.spawn(spec) end
function mimita.ui.damage_number(spec) end
mimita.camera = mimita.camera or {}
function mimita.camera.shake(pitch, yaw) end
function mimita.actor.spawn(spec) end
function mimita.actor.remove(actor) end
function mimita.actor.heal(actor, amount) end
function mimita.npc.set_behavior(npc, preset) end
function mimita.npc.set_loadout(npc, weapon_ids, starting_weapon) end
mimita.interaction = mimita.interaction or {}
function mimita.interaction.add(spec) end
function mimita.interaction.on_activate(fn) end
mimita.trigger = mimita.trigger or {}
function mimita.trigger.add(spec) end
function mimita.trigger.on_touch(fn) end
function mimita.trigger.on_leave(fn) end
mimita.environment = mimita.environment or {}
function mimita.environment.set(spec) end
function mimita.world.set_spawn(position) end
function mimita.world.return_to_spawn(player_id) end
function mimita.entity.spawn_item(spec) end
function mimita.entity.remove_item(instance_id) end
mimita.item = mimita.item or {}
function mimita.item.pickup(player_id, instance_id) end
function mimita.item.drop(player_id, item_id) end
function mimita.profile.has_item(player_id, item_id) end
function mimita.profile.items(player_id) end
function mimita.player.grant_weapon(player_id, weapon_id) end
function mimita.player.equip_weapon(player_id, weapon_id) end
function mimita.player.unequip_weapon(player_id) end
function mimita.player.weapon_state(player_id) end
function mimita.actor.grab(player_id, actor_id) end
function mimita.actor.release(player_id) end
function mimita.actor.throw(player_id, speed) end
function wait(seconds) end
mimita.functions = mimita.functions or {}
function mimita.functions.list(filter) end
function mimita.functions.describe(name) end
function mimita.functions.call(name) end
mimita.vehicle = mimita.vehicle or {}
function mimita.vehicle.list() end
function mimita.vehicle.observe(handle) end
function mimita.vehicle.claim_controller(handle, owner) end
function mimita.vehicle.release_controller(handle, owner) end
function mimita.vehicle.set_controls(handle, controls) end
function mimita.vehicle.set_input_gate(handle, frozen) end
function mimita.vehicle.set_boost_policy(handle, policy) end
function mimita.vehicle.reset(handle, pose) end
function mimita.vehicle.spawn(spec) end
function mimita.vehicle.despawn(handle) end
function mimita.vehicle.pads() end
mimita.ball = mimita.ball or {}
function mimita.ball.observe() end
function mimita.ball.reset(pose) end
mimita.team = mimita.team or {}
function mimita.team.set(target, team) end
function mimita.team.roster() end
mimita.score = mimita.score or {}
function mimita.score.get() end
function mimita.score.set(blue, orange) end
mimita.mode = mimita.mode or {}
function mimita.mode.commit(revision, state, events) end
function mimita.mode.read() end
mimita.ai = mimita.ai or {}
function mimita.ai.load_model(manifest_id) end
function mimita.ai.create_session(model, shape) end
function mimita.ai.infer(session, tensor) end
function mimita.ai.poll(job) end
function mimita.ai.run_for_test(session, tensor) end
function mimita.ai.destroy(session) end
function mimita.ui.announce(text, seconds) end
function mimita.vehicle.bot_config() end
mimita.gui = mimita.gui or {}
function mimita.gui.begin() end
function mimita.gui.window() end
function mimita.gui.panel() end
function mimita.gui.label() end
function mimita.gui.button() end
function mimita.gui.checkbox() end
function mimita.gui.slider() end
function mimita.gui.text_input() end
function mimita.gui.draw_rect() end
function mimita.gui.draw_text() end
function mimita.gui.scroll_begin() end
function mimita.gui.scroll_end() end
function mimita.gui.clip_begin() end
function mimita.gui.clip_end() end
function mimita.gui.drop_target() end
function mimita.gui.set_focus() end
function mimita.gui.screen_size() end
function mimita.gui.image() end
function mimita.gui.on_drop() end
mimita.app = mimita.app or {}
function mimita.app.register() end
function mimita.app.navigate() end
function mimita.app.current() end
function mimita.app.list() end
function mimita.app.time() end
mimita.state = mimita.state or {}
function mimita.state.get() end
function mimita.state.set() end
function mimita.state.all() end
function mimita.state.clear() end
function mimita.state.schema() end
mimita.input = mimita.input or {}
function mimita.input.cursor() end
function mimita.input.key_down() end
function mimita.input.key_pressed() end
function mimita.input.mouse_down() end
mimita.window = mimita.window or {}
function mimita.window.info() end
function mimita.window.set_cursor_mode() end
mimita.clipboard = mimita.clipboard or {}
function mimita.clipboard.get() end
function mimita.clipboard.set() end
mimita.notification = mimita.notification or {}
function mimita.notification.show() end
mimita.project = mimita.project or {}
function mimita.project.file_list() end
function mimita.project.file_read() end
function mimita.project.file_write() end
mimita.file_dialog = mimita.file_dialog or {}
function mimita.file_dialog.open() end
function mimita.file_dialog.save() end
mimita.job = mimita.job or {}
function mimita.job.start() end
function mimita.job.poll() end
function mimita.job.cancel() end
function mimita.job.on_complete() end
mimita.video = mimita.video or {}
function mimita.video.project_state() end
function mimita.video.queue_open() end
function mimita.video.preview() end
function mimita.video.media() end
function mimita.video.editor() end
function mimita.video.export() end
mimita.render = mimita.render or {}
function mimita.render.postfx() end
mimita.creative = mimita.creative or {}
function mimita.creative.create_project() end
function mimita.creative.open_project() end
function mimita.creative.submit() end
function mimita.creative.query() end
function mimita.creative.undo() end
function mimita.creative.redo() end
function mimita.app.now_ms() end
function mimita.world.set_labels(labels) end
function mimita.ui.get_typography() end
function mimita.ui.set_typography() end
mimita.motion = mimita.motion or {}
function mimita.motion.set_policy(spec) end
function mimita.motion.clear_policy() end
mimita.animation = mimita.animation or {}
function mimita.animation.claim(actor_id) end
function mimita.animation.set_pose(actor_id, pose) end
function mimita.animation.rig_info(actor_id) end
mimita.editor = mimita.editor or {}
function mimita.editor.request(request) end
mimita.update = mimita.update or {}
function mimita.update.get_snapshot() end
function mimita.update.set_preferences(preferences) end
function mimita.update.request(action) end
function mimita.update.ui_report(phase, detail) end
mimita.session = mimita.session or {}
function mimita.session.players() end
function mimita.session.player(player_id) end
function mimita.session.publish(state) end
function mimita.session.state() end
function mimita.session.request(action, payload) end
function mimita.session.on_request(fn) end
function mimita.session.respond(request_id, accepted, reason, result, player_id) end
function mimita.session.on_response(fn) end
function mimita.session.on_state(fn) end
function mimita.session.open_vote(proposal, payload, seconds) end
function mimita.session.vote(proposal_id, choice) end
function mimita.session.on_vote_resolved(fn) end
function mimita.session.role(player_id) end
function mimita.session.visibility(scope_id, player_ids, members) end
function mimita.session.visibility_clear(scope_id) end
function mimita.session.set_player_spawn(player_id, pose) end
function mimita.log.event(name, fields) end
mimita.tool = mimita.tool or {}
function mimita.tool.configure(tool_id, spec) end
function mimita.tool.equip(actor_id, tool_id) end
function mimita.tool.unequip(actor_id, reason) end
function mimita.tool.state(actor_id) end
function mimita.tool.set_action(actor_id, action) end
function mimita.tool.on_event(fn) end
function mimita.tool.cleanup(actor_id, reason) end
function mimita.tool.visuals() end
function mimita.combat.raycast(actor_id, max_distance, opts) end
function mimita.combat.apply_damage(spec) end
function mimita.motion.set_actor_modifiers(actor_id, modifiers) end
function mimita.motion.clear_actor_modifiers(actor_id, reason) end
mimita.metrics = mimita.metrics or {}
function mimita.metrics.configure(spec) end
function mimita.metrics.report(player_id, stats) end
function mimita.metrics.note_target_switch(player_id) end
function mimita.metrics.feedback_share(owner_id, window_id, target_ids, include_raw) end
function mimita.metrics.feedback_revoke(owner_id, window_id) end
function mimita.metrics.feedback_get(requester_id, window_id) end
function mimita.metrics.load_window(spec) end
function mimita.npc.set_tuning(actor_id, tuning) end
function mimita.npc.set_policy(actor_id, policy) end
function mimita.npc.policy_step(actor_id, observation) end
function mimita.npc.action(actor_id, action) end
function mimita.npc.clear_actor(actor_id) end
function mimita.metrics.load_context(context) end
mimita.action = mimita.action or {}
function mimita.action.invoke(command, args) end
function mimita.window.set_fullscreen(enabled) end
function mimita.window.set_resolution(index) end
function mimita.ui.settings_open() end
function mimita.ui.close_settings() end
