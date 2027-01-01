# Luau capability reference (generated)

Status: generated from `config/luau/capabilities.json` (schema v2). Do
not edit by hand; run `python devscripts/luau-api-docs.py`. The registry
is the reviewed declaration behind the Luau dispatcher, the console
`functions` commands, editor completion, and this reference. It does not
claim runtime proof.

## Registry summary

| API | Namespace | Kind | Context | Permission | Remote-safe | Emitted events |
|---|---|---|---|---|---|---|
| `log.info` | log | lua | server+client | `log.info` | no | `luau.script.print`, `creative.capability.called`, `luau.api.call` |
| `log.warn` | log | lua | server+client | `log.warn` | no | `luau.script.log`, `creative.capability.called`, `luau.api.call` |
| `log.error` | log | lua | server+client | `log.error` | no | `luau.script.log`, `creative.capability.called`, `luau.api.call` |
| `world.get_time` | world | lua | server+client | `world.get_time` | yes | `luau.api.call`, `creative.capability.called` |
| `world.get_block` | world | lua | server | `world.get_block` | no | `luau.block.read`, `creative.capability.called`, `luau.api.call` |
| `world.set_block` | world | lua | server | `world.set_block` | no | `luau.block.updated`, `luau.block.update_rejected`, `luau.block.overlay_released`, `creative.capability.called`, `luau.api.call` |
| `world.find_actors` | world | lua | server | `world.find_actors` | no | `luau.api.call`, `creative.capability.called` |
| `player.input` | player | lua | server | `player.input` | no | `luau.api.call`, `creative.capability.called` |
| `entity.spawn_part` | entity | lua | server | `entity.spawn_part` | no | `luau.world.part_spawned`, `creative.capability.called`, `luau.api.call` |
| `entity.remove_part` | entity | lua | server | `entity.remove_part` | no | `luau.world.part_removed`, `creative.capability.called`, `luau.api.call` |
| `part.set_physics` | part | lua | server | `part.set_physics` | no | `luau.world.part_physics`, `creative.capability.called`, `luau.api.call` |
| `part.apply_force` | part | lua | server | `part.apply_force` | no | `luau.world.part_force`, `creative.capability.called`, `luau.api.call` |
| `part.get_state` | part | lua | server | `part.get_state` | no | `luau.api.call`, `creative.capability.called` |
| `part.impulse` | part | lua | server | `part.impulse` | no | `luau.world.part_impulse`, `creative.capability.called`, `luau.api.call` |
| `part.find_nearest` | part | lua | server | `part.find_nearest` | no | `luau.api.call`, `creative.capability.called` |
| `part.grab` | part | lua | server | `part.grab` | no | `luau.world.part_grabbed`, `creative.capability.called`, `luau.api.call` |
| `part.set_grab_distance` | part | lua | server | `part.set_grab_distance` | no | `luau.world.part_grab_distance`, `creative.capability.called`, `luau.api.call` |
| `part.release` | part | lua | server | `part.release` | no | `luau.world.part_released`, `creative.capability.called`, `luau.api.call` |
| `part.throw` | part | lua | server | `part.throw` | no | `luau.world.part_thrown`, `creative.capability.called`, `luau.api.call` |
| `actor.get_state` | actor | lua | server | `actor.get_state` | no | `luau.api.call`, `creative.capability.called` |
| `actor.apply_damage` | actor | lua | server | `actor.apply_damage` | no | `luau.world.actor_damaged`, `creative.capability.called`, `luau.api.call` |
| `ui.notify` | ui | lua | client | `ui.notify` | no | `luau.client.presentation`, `creative.capability.called`, `luau.api.call` |
| `ui.get_scale` | ui | lua | client+editor | `ui.get_scale` | no | `luau.api.call`, `creative.capability.called`, `creative.capability.denied` |
| `ui.set_scale` | ui | lua | client+editor | `ui.set_scale` | no | `luau.api.call`, `creative.capability.called`, `creative.capability.denied`, `ui.scale.changed` |
| `sound.broadcast` | sound | lua | server | `sound.broadcast` | no | `luau.sound.broadcast`, `luau.sound.received`, `creative.capability.called`, `luau.api.call` |
| `sound.play` | sound | lua | client | `sound.play` | no | `luau.client.presentation`, `creative.capability.called`, `luau.api.call` |
| `game.mode` | game | lua | server | `game.mode` | no | `creative.capability.called`, `luau.api.call` |
| `game.project_maps` | game | lua | server | `game.project_maps` | no | `creative.capability.called`, `luau.api.call` |
| `game.request_map` | game | lua | server | `game.request_map` | no | `luau.game.request_map`, `creative.capability.called`, `luau.api.call` |
| `game.match_state` | game | lua | server+client | `game.match_state` | no | `creative.capability.called`, `luau.api.call` |
| `game.commit_match` | game | lua | server | `game.commit_match` | no | `luau.game.match_commit`, `creative.capability.called`, `luau.api.call` |
| `game.assign_team` | game | lua | server | `game.assign_team` | no | `luau.game.team_assignment`, `luau.game.team_assignment_rejected`, `creative.capability.called`, `luau.api.call` |
| `game.start_map_vote` | game | lua | server | `game.start_map_vote` | no | `luau.game.map_vote_opened`, `luau.game.map_vote_rejected`, `luau.snapshot.sent`, `creative.capability.called`, `luau.api.call` |
| `game.finish_map_vote` | game | lua | server | `game.finish_map_vote` | no | `luau.game.map_vote_result`, `luau.game.map_vote_rejected`, `luau.snapshot.sent`, `creative.capability.called`, `luau.api.call` |
| `game.map_vote_state` | game | lua | server+client | `game.map_vote_state` | no | `luau.map_vote.received`, `creative.capability.called`, `luau.api.call` |
| `game.vote_map` | game | lua | client | `game.vote_map` | no | `luau.game.vote_map_sent`, `luau.game.map_vote_cast`, `luau.game.map_vote_rejected`, `luau.snapshot.sent`, `creative.capability.called`, `luau.api.call` |
| `weapon.define` | weapon | lua | server | `weapon.define` | no | `luau.weapon.define`, `luau.weapon.definition_rejected`, `luau.snapshot.sent`, `creative.capability.called`, `luau.api.call` |
| `weapon.clear` | weapon | lua | server | `weapon.clear` | no | `luau.weapon.clear`, `luau.weapon.definition_received`, `luau.snapshot.sent`, `creative.capability.called`, `luau.api.call` |
| `npc.set_combat` | npc | lua | server | `npc.set_combat` | no | `luau.world.npc_combat_input`, `luau.world.npc_combat_input.rejected`, `npc.combat-input.applied`, `npc.combat-input.outcome`, `creative.capability.called`, `luau.api.call` |
| `game.round` | game | lua | server | `game.round` | yes | `luau.round.phase`, `creative.capability.called`, `luau.api.call` |
| `game.on_round_phase` | game | lua | server | `game.on_round_phase` | no | `luau.round.phase.dispatch`, `creative.capability.called`, `luau.api.call` |
| `on_tick` | root | lua | server+client | `on_tick` | no | `luau.script.started` |
| `on_interact` | root | lua | server | `on_interact` | no | `luau.trigger.fired` |
| `on_attack` | root | lua | server | `on_attack` | no | `luau.api.call` |
| `world.get_aim_point` | world | lua | server | `world.get_aim_point` | no | `luau.api.call`, `creative.capability.called` |
| `world.raycast` | world | lua | server | `world.raycast` | no | `luau.world.raycast`, `creative.capability.called`, `luau.api.call` |
| `objective.get_state` | objective | lua | server | `objective.get_state` | no | `luau.api.call` |
| `npc.request_goal` | npc | lua | server | `npc.request_goal` | no | `luau.world.npc_goal`, `luau.world.npc_goal.rejected`, `creative.capability.called`, `luau.api.call` |
| `npc.clear_goal` | npc | lua | server | `npc.clear_goal` | no | `luau.world.npc_goal_cleared`, `creative.capability.called`, `luau.api.call` |
| `npc.set_move_input` | npc | lua | server | `npc.set_move_input` | no | `luau.world.npc_move_input`, `luau.world.npc_move_input.rejected`, `creative.capability.called`, `luau.api.call` |
| `npc.clear_move_input` | npc | lua | server | `npc.clear_move_input` | no | `luau.world.npc_move_input_cleared`, `creative.capability.called`, `luau.api.call` |
| `profile.get` | profile | lua | server | `profile.get` | no | `luau.profile.read`, `creative.capability.called`, `luau.api.call` |
| `profile.grant` | profile | lua | server | `profile.grant` | no | `luau.profile.grant`, `creative.capability.called`, `luau.api.call` |
| `profile.save` | profile | lua | server | `profile.save` | no | `luau.profile.save.complete`, `creative.capability.called`, `luau.api.call` |
| `profile.load` | profile | lua | server | `profile.load` | no | `luau.profile.load.complete`, `creative.capability.called`, `luau.api.call` |
| `reward.on_kill` | reward | lua | server | `reward.on_kill` | no | `luau.reward.kill`, `creative.capability.called`, `luau.api.call` |
| `reward.get_share` | reward | lua | server | `reward.get_share` | no | `luau.reward.share`, `creative.capability.called`, `luau.api.call` |
| `shop.offers` | shop | lua | server | `shop.offers` | no | `luau.shop.offers`, `creative.capability.called`, `luau.api.call` |
| `shop.purchase` | shop | lua | server | `shop.purchase` | no | `luau.shop.purchase`, `creative.capability.called`, `luau.api.call` |
| `combat.on_hit` | combat | lua | server | `combat.on_hit` | no | `luau.combat.hit`, `creative.capability.called`, `luau.api.call` |
| `object.on_click` | object | lua | client+editor | `object.on_click` | no | `luau.object.click`, `creative.capability.called`, `luau.api.call` |
| `object.on_hover` | object | lua | client+editor | `object.on_hover` | no | `luau.object.hover`, `creative.capability.called`, `luau.api.call` |
| `effect.spawn` | effect | lua | client | `effect.spawn` | no | `luau.effect.spawn`, `creative.capability.called`, `luau.api.call` |
| `ui.damage_number` | ui | lua | client | `ui.damage_number` | no | `luau.client.presentation`, `creative.capability.called`, `luau.api.call` |
| `camera.shake` | camera | lua | client | `camera.shake` | no | `luau.client.presentation`, `creative.capability.called`, `luau.api.call` |
| `actor.spawn` | actor | lua | server | `actor.spawn` | no | `luau.actor.spawn`, `creative.capability.called`, `luau.api.call` |
| `actor.remove` | actor | lua | server | `actor.remove` | no | `luau.actor.remove`, `creative.capability.called`, `luau.api.call` |
| `actor.heal` | actor | lua | server | `actor.heal` | no | `luau.actor.heal`, `creative.capability.called`, `luau.api.call` |
| `npc.set_behavior` | npc | lua | server | `npc.set_behavior` | no | `luau.npc.behavior`, `creative.capability.called`, `luau.api.call` |
| `npc.set_loadout` | npc | lua | server | `npc.set_loadout` | no | `luau.npc.loadout`, `creative.capability.called`, `luau.api.call` |
| `interaction.add` | interaction | lua | server | `interaction.add` | no | `luau.interaction.add`, `creative.capability.called`, `luau.api.call` |
| `interaction.on_activate` | interaction | lua | server | `interaction.on_activate` | no | `luau.interaction.activate`, `creative.capability.called`, `luau.api.call` |
| `trigger.add` | trigger | lua | server | `trigger.add` | no | `luau.trigger.add`, `luau.trigger.removed`, `luau.trigger.binding.rejected`, `luau.trigger.binding.updated`, `luau.trigger.binding.missing`, `luau.trigger.binding.restored`, `creative.capability.called`, `luau.api.call` |
| `trigger.on_touch` | trigger | lua | server | `trigger.on_touch` | no | `luau.trigger.touch`, `creative.capability.called`, `luau.api.call` |
| `trigger.on_leave` | trigger | lua | server | `trigger.on_leave` | no | `luau.trigger.leave`, `creative.capability.called`, `luau.api.call` |
| `environment.set` | environment | lua | server | `environment.set` | no | `luau.environment.set`, `creative.capability.called`, `luau.api.call` |
| `world.set_spawn` | world | lua | server | `world.set_spawn` | no | `luau.world.spawn`, `creative.capability.called`, `luau.api.call` |
| `world.return_to_spawn` | world | lua | server | `world.return_to_spawn` | no | `luau.world.return_to_spawn`, `creative.capability.called`, `luau.api.call` |
| `entity.spawn_item` | entity | lua | server | `entity.spawn_item` | no | `luau.item.spawned`, `creative.capability.called`, `luau.api.call` |
| `entity.remove_item` | entity | lua | server | `entity.remove_item` | no | `luau.item.removed`, `creative.capability.called`, `luau.api.call` |
| `item.pickup` | item | lua | server | `item.pickup` | no | `luau.item.pickup`, `creative.capability.called`, `luau.api.call` |
| `item.drop` | item | lua | server | `item.drop` | no | `luau.item.dropped`, `creative.capability.called`, `luau.api.call` |
| `profile.has_item` | profile | lua | server | `profile.has_item` | no | `luau.api.call`, `creative.capability.called` |
| `profile.items` | profile | lua | server | `profile.items` | no | `luau.api.call`, `creative.capability.called` |
| `player.grant_weapon` | player | lua | server | `player.grant_weapon` | no | `luau.player.weapon_grant`, `creative.capability.called`, `luau.api.call` |
| `player.equip_weapon` | player | lua | server | `player.equip_weapon` | no | `luau.player.weapon_equip`, `creative.capability.called`, `luau.api.call` |
| `player.unequip_weapon` | player | lua | server | `player.unequip_weapon` | no | `luau.player.weapon_unequip`, `creative.capability.called`, `luau.api.call` |
| `player.weapon_state` | player | lua | server | `player.weapon_state` | no | `luau.api.call`, `creative.capability.called` |
| `actor.grab` | actor | lua | server | `actor.grab` | no | `luau.actor.grabbed`, `creative.capability.called`, `luau.api.call` |
| `actor.release` | actor | lua | server | `actor.release` | no | `luau.actor.released`, `creative.capability.called`, `luau.api.call` |
| `actor.throw` | actor | lua | server | `actor.throw` | no | `luau.actor.thrown`, `creative.capability.called`, `luau.api.call` |
| `wait` | root | lua | server+client | `wait` | no | `luau.script.started` |
| `functions.list` | functions | lua | server+client | `functions.read` | yes | `creative.capability.described`, `creative.capability.called`, `luau.api.call` |
| `functions.describe` | functions | lua | server+client | `functions.read` | yes | `creative.capability.described`, `creative.capability.denied`, `creative.capability.called`, `luau.api.call` |
| `functions.call` | functions | lua | server+client | `functions.call` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `vehicle.list` | vehicle | lua | server | `vehicle.list` | no | `creative.capability.called`, `luau.api.call`, `vehicle.server.spawned` |
| `vehicle.observe` | vehicle | lua | server | `vehicle.observe` | no | `creative.capability.called`, `luau.api.call` |
| `vehicle.claim_controller` | vehicle | lua | server | `vehicle.claim_controller` | no | `creative.capability.called`, `luau.api.call`, `vehicle.controller.claim`, `vehicle.controller.deny` |
| `vehicle.release_controller` | vehicle | lua | server | `vehicle.release_controller` | no | `creative.capability.called`, `luau.api.call`, `vehicle.controller.released`, `vehicle.controller.deny` |
| `vehicle.set_controls` | vehicle | lua | server | `vehicle.set_controls` | no | `creative.capability.called`, `luau.api.call`, `vehicle.input.applied`, `vehicle.input.blocked` |
| `vehicle.set_input_gate` | vehicle | lua | server | `vehicle.set_input_gate` | no | `creative.capability.called`, `luau.api.call`, `vehicle.input.gate_closed`, `vehicle.input.gate_open` |
| `vehicle.set_boost_policy` | vehicle | lua | server | `vehicle.set_boost_policy` | no | `creative.capability.called`, `luau.api.call` |
| `vehicle.reset` | vehicle | lua | server | `vehicle.reset` | no | `creative.capability.called`, `luau.api.call`, `vehicle.reset` |
| `vehicle.spawn` | vehicle | lua | server | `vehicle.spawn` | no | `creative.capability.called`, `luau.api.call`, `vehicle.spawned` |
| `vehicle.despawn` | vehicle | lua | server | `vehicle.despawn` | no | `creative.capability.called`, `luau.api.call`, `vehicle.despawned` |
| `vehicle.pads` | vehicle | lua | server | `vehicle.pads` | no | `creative.capability.called`, `luau.api.call` |
| `ball.observe` | ball | lua | server | `ball.observe` | no | `creative.capability.called`, `luau.api.call` |
| `ball.reset` | ball | lua | server | `ball.reset` | no | `creative.capability.called`, `luau.api.call`, `ball.reset` |
| `team.set` | team | lua | server | `team.set` | no | `creative.capability.called`, `luau.api.call`, `vehicle.match.roster_changed` |
| `team.roster` | team | lua | server | `team.roster` | no | `creative.capability.called`, `luau.api.call` |
| `score.get` | score | lua | server | `score.get` | no | `creative.capability.called`, `luau.api.call` |
| `score.set` | score | lua | server | `score.set` | no | `creative.capability.called`, `luau.api.call`, `vehicle.score.set` |
| `mode.commit` | mode | lua | server | `mode.commit` | no | `creative.capability.called`, `luau.api.call` |
| `mode.read` | mode | lua | server | `mode.read` | no | `creative.capability.called`, `luau.api.call` |
| `ai.load_model` | ai | lua | server | `ai.load_model` | no | `creative.capability.called`, `luau.api.call`, `vehicle.ai.model_loaded` |
| `ai.create_session` | ai | lua | server | `ai.create_session` | no | `creative.capability.called`, `luau.api.call` |
| `ai.infer` | ai | lua | server | `ai.infer` | no | `creative.capability.called`, `luau.api.call`, `vehicle.ai.inference` |
| `ai.poll` | ai | lua | server | `ai.poll` | no | `creative.capability.called`, `luau.api.call` |
| `ai.run_for_test` | ai | lua | server | `ai.run_for_test` | no | `creative.capability.called`, `luau.api.call`, `vehicle.ai.inference` |
| `ai.destroy` | ai | lua | server | `ai.destroy` | no | `creative.capability.called`, `luau.api.call` |
| `ui.announce` | ui | lua | server | `ui.announce` | no | `creative.capability.called`, `luau.api.call`, `vehicle.ui.announce` |
| `vehicle.bot_config` | vehicle | lua | server | `vehicle.bot_config` | no | `creative.capability.called`, `luau.api.call` |
| `gui.begin` | gui | lua | client+editor | `gui.begin` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `gui.window` | gui | lua | client+editor | `gui.window` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.window.moved`, `gui.window.resized` |
| `gui.panel` | gui | lua | client+editor | `gui.panel` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `gui.label` | gui | lua | client+editor | `gui.label` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `gui.button` | gui | lua | client+editor | `gui.button` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.button.clicked`, `gui.widget.hover`, `gui.widget.focus` |
| `gui.checkbox` | gui | lua | client+editor | `gui.checkbox` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.checkbox.toggled` |
| `gui.slider` | gui | lua | client+editor | `gui.slider` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.slider.changed` |
| `gui.text_input` | gui | lua | client+editor | `gui.text_input` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `gui.draw_rect` | gui | lua | client+editor | `gui.draw_rect` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `gui.draw_text` | gui | lua | client+editor | `gui.draw_text` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `gui.scroll_begin` | gui | lua | client+editor | `gui.scroll_begin` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.scroll.changed` |
| `gui.scroll_end` | gui | lua | client+editor | `gui.scroll_end` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.scroll.changed` |
| `gui.clip_begin` | gui | lua | client+editor | `gui.clip_begin` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `gui.clip_end` | gui | lua | client+editor | `gui.clip_end` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `gui.drop_target` | gui | lua | client+editor | `gui.drop_target` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.drop.received`, `gui.drop.accepted` |
| `gui.set_focus` | gui | lua | client+editor | `gui.set_focus` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `gui.screen_size` | gui | lua | client+editor | `gui.screen_size` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `gui.image` | gui | lua | client+editor | `gui.image` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `gui.on_drop` | gui | lua | client+editor | `gui.on_drop` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.drop.received`, `gui.drop.accepted` |
| `app.register` | app | lua | client+editor | `app.register` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.app.registered` |
| `app.navigate` | app | lua | client+editor | `app.navigate` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.app.navigated` |
| `app.current` | app | lua | client+editor | `app.current` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `app.list` | app | lua | client+editor | `app.list` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `app.time` | app | lua | client+editor | `app.time` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `state.get` | state | lua | server+client+editor | `state.get` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `state.set` | state | lua | server+client+editor | `state.set` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.script.state.preserved`, `luau.script.state.migrated` |
| `state.all` | state | lua | server+client+editor | `state.all` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `state.clear` | state | lua | server+client+editor | `state.clear` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.script.state.discarded` |
| `state.schema` | state | lua | server+client+editor | `state.schema` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `input.cursor` | input | lua | client+editor | `input.cursor` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `input.key_down` | input | lua | client+editor | `input.key_down` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `input.key_pressed` | input | lua | client+editor | `input.key_pressed` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `input.mouse_down` | input | lua | client+editor | `input.mouse_down` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `window.info` | window | lua | client+editor | `window.info` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `window.set_cursor_mode` | window | lua | client+editor | `window.set_cursor_mode` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.window.cursor_mode` |
| `clipboard.get` | clipboard | lua | client+editor | `clipboard.get` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.clipboard.get` |
| `clipboard.set` | clipboard | lua | client+editor | `clipboard.set` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.clipboard.set` |
| `notification.show` | notification | lua | client+editor | `notification.show` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `notification.shown` |
| `project.file_list` | project | lua | server+client+editor | `project.file_list` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `project.file_read` | project | lua | server+client+editor | `project.file_read` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `project.file_write` | project | lua | server+client+editor | `project.file_write` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.project.file_written` |
| `file_dialog.open` | file_dialog | lua | client+editor | `file_dialog.open` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `file_dialog.selected`, `file_dialog.rejected` |
| `file_dialog.save` | file_dialog | lua | client+editor | `file_dialog.save` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `file_dialog.selected`, `file_dialog.rejected` |
| `job.start` | job | lua | server+client+editor | `job.start` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.job.started`, `luau.job.completed`, `luau.job.cancelled` |
| `job.poll` | job | lua | server+client+editor | `job.poll` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `job.cancel` | job | lua | server+client+editor | `job.cancel` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.job.cancelled` |
| `job.on_complete` | job | lua | server+client+editor | `job.on_complete` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.job.completed`, `luau.job.cancelled` |
| `video.project_state` | video | lua | client+editor | `video.project_state` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.video.project_state` |
| `video.queue_open` | video | lua | client+editor | `video.queue_open` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.video.queue_open` |
| `video.preview` | video | lua | editor | `video.preview` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `video_editor.preview.scrubbed`, `video_editor.preview.played`, `video_editor.preview.paused`, `video_editor.preview.stopped`, `video_editor.preview.failed`, `creative.keyframe.evaluated`, `audio_editor.transport.started`, `audio_editor.transport.seeked`, `audio_editor.transport.stopped`, `video_editor.preview.frame_requested`, `video_editor.preview.frame_ready`, `video_editor.preview.frame_failed`, `video_editor.preview.recorded_camera` |
| `video.media` | video | lua | editor | `video.media` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `video_editor.media.recordings.listed`, `video_editor.media.picked` |
| `video.editor` | video | lua | editor | `video.editor` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `video_editor.project.saved`, `video_editor.edit.rejected`, `video_editor.camera.keyframed`, `video_editor.app.close_requested`, `creative.project.opened`, `video_editor.audio.waveform.rendered`, `video_editor.audio.drag.committed`, `video_editor.audio.trim.committed`, `video_editor.audio.split.committed`, `video_editor.audio.volume.changed`, `video_editor.audio.fade.changed`, `video_editor.audio.keyframe.changed`, `video_editor.audio.tempo.changed`, `video_editor.audio.lyric.added`, `video_editor.audio.snap.changed`, `video_editor.audio.audition`, `video_editor.audio.picker.opened`, `video_editor.audio.file.imported`, `video_editor.timeline.split`, `video_editor.timeline.zoom`, `video_editor.timeline.scroll`, `video_editor.marker.shortcut`, `video_editor.save.shortcut`, `video_editor.export.settings.changed`, `video_editor.export.cancel_requested` |
| `video.export` | video | lua | editor | `video.export` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `creative.render.started`, `creative.render.progressed`, `creative.render.validated`, `creative.render.completed`, `creative.render.failed`, `creative.render.preview`, `video_editor.export.validated`, `video_editor.export.failed`, `video_editor.export.invalid`, `video_editor.export.notification.shown`, `video_editor.export.open_requested` |
| `render.postfx` | render | lua | client+editor | `render.postfx` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.client.presentation` |
| `creative.create_project` | creative | lua | server+client+editor | `creative.create_project` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `creative.open_project` | creative | lua | server+client+editor | `creative.open_project` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `creative.submit` | creative | lua | server+client+editor | `creative.submit` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `creative.query` | creative | lua | server+client+editor | `creative.query` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `creative.undo` | creative | lua | server+client+editor | `creative.undo` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `creative.redo` | creative | lua | server+client+editor | `creative.redo` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `app.now_ms` | app | lua | server+client+editor | `app.now_ms` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `world.set_labels` | world | lua | server | `world.set_labels` | no | `luau.api.call`, `creative.capability.called`, `world.labels.registry_updated`, `world.labels.rejected` |
| `ui.get_typography` | ui | lua | client+editor | `ui.get_typography` | no | `luau.api.call`, `creative.capability.called`, `creative.capability.denied` |
| `ui.set_typography` | ui | lua | client+editor | `ui.set_typography` | no | `luau.api.call`, `creative.capability.called`, `creative.capability.denied`, `ui.typography.changed` |
| `motion.set_policy` | motion | lua | server | `motion.set_policy` | no | `motion.policy.activated`, `motion.policy.rejected`, `motion.policy.cleared`, `motion.movement.sample`, `camera.policy.applied`, `camera.policy.restored`, `anim.script.activated`, `anim.script.pose_applied`, `anim.script.rejected`, `luau.motion.policy_set`, `creative.capability.called`, `luau.api.call` |
| `motion.clear_policy` | motion | lua | server | `motion.clear_policy` | no | `motion.policy.cleared`, `camera.policy.restored`, `anim.script.cleared`, `luau.motion.policy_cleared`, `creative.capability.called`, `luau.api.call` |
| `animation.claim` | animation | lua | server | `animation.claim` | no | `anim.script.activated`, `luau.animation.claim_rejected`, `creative.capability.called`, `luau.api.call` |
| `animation.set_pose` | animation | lua | server | `animation.set_pose` | no | `anim.script.evaluated`, `anim.script.pose_applied`, `luau.animation.pose_rejected`, `creative.capability.called`, `luau.api.call` |
| `animation.rig_info` | animation | lua | server | `animation.rig_info` | no | `creative.capability.called`, `luau.api.call` |
| `editor.request` | editor | lua | client+editor | `creative.submit` | no | `creative.capability.called`, `luau.api.call` |
| `update.get_snapshot` | update | lua | client+editor | `update.get_snapshot` | no | `luau.api.call`, `creative.capability.called` |
| `update.set_preferences` | update | lua | client+editor | `update.set_preferences` | no | `luau.api.call`, `creative.capability.called` |
| `update.request` | update | lua | client+editor | `update.request` | no | `luau.api.call`, `creative.capability.called` |
| `update.ui_report` | update | lua | client+editor | `update.ui_report` | no | `distribution.ui.reported`, `luau.api.call`, `creative.capability.called` |
| `session.players` | session | lua | server | `session.players` | no | `luau.session.joined`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.player` | session | lua | server | `session.player` | no | `luau.session.joined`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.publish` | session | lua | server | `session.publish` | no | `luau.session.state.published`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.state` | session | lua | server+client | `session.state` | no | `luau.session.state.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.request` | session | lua | client | `session.request` | no | `luau.session.request.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.on_request` | session | lua | server | `session.on_request` | no | `luau.session.request.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.respond` | session | lua | server | `session.respond` | no | `luau.session.request.applied`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.on_response` | session | lua | client | `session.on_response` | no | `luau.session.response.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.on_state` | session | lua | client | `session.on_state` | no | `luau.session.state.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.open_vote` | session | lua | server | `session.open_vote` | no | `luau.session.vote.opened`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.vote` | session | lua | client | `session.vote` | no | `luau.session.vote.cast`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.on_vote_resolved` | session | lua | server | `session.on_vote_resolved` | no | `luau.session.vote.resolved`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.role` | session | lua | server | `session.role` | no | `luau.session.role_changed`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.visibility` | session | lua | server | `session.visibility` | no | `luau.session.request.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.visibility_clear` | session | lua | server | `session.visibility_clear` | no | `luau.session.request.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `session.set_player_spawn` | session | lua | server | `session.set_player_spawn` | no | `luau.session.spawn_assigned`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `log.event` | log | lua | server+client | `log.event` | no | `luau.script.event`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `tool.configure` | tool | lua | server | `tool.configure` | no | `luau.tool.configured`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `tool.equip` | tool | lua | server | `tool.equip` | no | `luau.tool.equipped`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `tool.unequip` | tool | lua | server | `tool.unequip` | no | `luau.tool.unequipped`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `tool.state` | tool | lua | server | `tool.state` | no | `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `tool.set_action` | tool | lua | server | `tool.set_action` | no | `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `tool.on_event` | tool | lua | server | `tool.on_event` | no | `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `tool.cleanup` | tool | lua | server | `tool.cleanup` | no | `luau.tool.cleaned`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `tool.visuals` | tool | lua | client | `tool.visuals` | no | `luau.tool.visuals.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `combat.raycast` | combat | lua | server | `combat.raycast` | no | `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `combat.apply_damage` | combat | lua | server | `combat.apply_damage` | no | `server.damage.applied`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `motion.set_actor_modifiers` | motion | lua | server | `motion.set_actor_modifiers` | no | `luau.tool.modifiers`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `motion.clear_actor_modifiers` | motion | lua | server | `motion.clear_actor_modifiers` | no | `luau.tool.modifiers`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `metrics.configure` | metrics | lua | server | `metrics.configure` | no | `luau.metrics.window`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `metrics.report` | metrics | lua | server | `metrics.report` | no | `luau.metrics.window`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `metrics.note_target_switch` | metrics | lua | server | `metrics.note_target_switch` | no | `luau.metrics.window`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `metrics.feedback_share` | metrics | lua | server | `metrics.feedback_share` | no | `luau.metrics.feedback.shared`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `metrics.feedback_revoke` | metrics | lua | server | `metrics.feedback_revoke` | no | `luau.metrics.feedback.revoked`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `metrics.feedback_get` | metrics | lua | server | `metrics.feedback_get` | no | `luau.metrics.feedback.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `metrics.load_window` | metrics | lua | server | `metrics.load_window` | no | `luau.metrics.load.window`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `npc.set_tuning` | npc | lua | server | `npc.set_tuning` | no | `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `npc.set_policy` | npc | lua | server | `npc.set_policy` | no | `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `npc.policy_step` | npc | lua | server | `npc.policy_step` | no | `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `npc.action` | npc | lua | server | `npc.action` | no | `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `npc.clear_actor` | npc | lua | server | `npc.clear_actor` | no | `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `metrics.load_context` | metrics | lua | server | `metrics.load_context` | no | `luau.metrics.load.window`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `action.invoke` | action | lua | client+editor | `action.invoke` | no | `action.invoked`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `window.set_fullscreen` | window | lua | client+editor | `window.set_fullscreen` | no | `creative.capability.called`, `creative.capability.denied`, `gui.window.fullscreen`, `luau.api.call` |
| `window.set_resolution` | window | lua | client+editor | `window.set_resolution` | no | `creative.capability.called`, `creative.capability.denied`, `gui.window.resolution`, `luau.api.call` |
| `ui.settings_open` | ui | lua | client | `ui.settings_open` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call` |
| `ui.close_settings` | ui | lua | client | `ui.close_settings` | no | `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `ui.settings.close_requested` |

## Descriptions and signatures

### `log.info` (v1)

Write a diagnostic line to the script print channel.

`log.info(text: string) -> none`

- Namespace: `log`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `log.info`
- Remote-safe: no
- Side effects: writes luau.script.print journal record
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.script.print`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.log.info(text)`
- Failure: verbose journal line only; use log.warn/log.error for persisted errors

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `text` | `string` | yes | `` |  |

### `log.warn` (v1)

Write a persisted warning line attributed to the script.

`log.warn(text: string) -> none`

- Namespace: `log`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> StructuredLogger`
- Permission: `log.warn`
- Remote-safe: no
- Side effects: writes luau.script.log warning record
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.script.log`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.log.warn(text)`
- Failure: persisted at Important; rate-limited by the script phase budget

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `text` | `string` | yes | `` |  |

### `log.error` (v1)

Write a persisted error line attributed to the script.

`log.error(text: string) -> none`

- Namespace: `log`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> StructuredLogger`
- Permission: `log.error`
- Remote-safe: no
- Side effects: writes luau.script.log error record
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.script.log`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.log.error(text)`
- Failure: persisted at Important; rate-limited by the script phase budget

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `text` | `string` | yes | `` |  |

### `world.get_time` (v1)

Read the current script runtime time in seconds.

`world.get_time() -> seconds: number`

- Namespace: `world`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `world.get_time`
- Remote-safe: yes
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.world.get_time()`
- Failure: returns 0 before a tick

### `world.get_block` (v1)

Read an authored block's runtime transform, color, opacity, material, visibility and collision state by stable id.

`world.get_block(id: string) -> table block state or nil`

- Namespace: `world`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> MapConfigRegistry::findBlock`
- Permission: `world.get_block`
- Remote-safe: no
- Side effects: emits luau.block.read
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.block.read`, `creative.capability.called`, `luau.api.call`
- Example: `local block = mimita.world.get_block('block_31a13dd57faa4b6188d3a7cc776d3329')`
- Failure: returns nil when the block id does not exist

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `id` | `string` | yes | `` | Stable authored block id |

### `world.set_block` (v1)

Update an authored block's runtime color, opacity, visibility, material, collision or transform by stable id. Changes replicate through the existing authoritative map config snapshot; the authored base is restored when the script stops, reloads, fails or is removed.

`world.set_block(id: string, changes: table {color?, opacity?, visible?, enabled?, collision?, material?, position?, size?, rotation?}) -> ok: boolean, err?: string`

- Namespace: `world`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> MapConfigRegistry + serverBroadcastMapConfigSnapshot`
- Permission: `world.set_block`
- Remote-safe: no
- Side effects: mutates authored block runtime state and triggers existing map config replication
- Reversibility: reversible by restoring authored values or by script reload/stop/removal
- Persistent state: no
- Emitted events: `luau.block.updated`, `luau.block.update_rejected`, `luau.block.overlay_released`, `creative.capability.called`, `luau.api.call`
- Example: `local ok, err = mimita.world.set_block('spawn_region', {color={1,0,0}, opacity=0.5})`
- Failure: returns false and a reason without partial changes; emits luau.block.update_rejected

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `id` | `string` | yes | `` | Stable authored block id |
| `changes` | `table {color?, opacity?, visible?, enabled?, collision?, material?, position?, size?, rotation?}` | yes | `` | Validated runtime authored-block property changes |

### `world.find_actors` (v1)

Find live actor ids filtered by kind and optional name.

`world.find_actors(filter: {kind?: 'npc'|'player'|'actor', name?: string}) -> array<actor_id: integer>`

- Namespace: `world`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ServerPlayer/ServerNpc maps`
- Permission: `world.find_actors`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.world.find_actors(filter)`
- Failure: empty array; no scan allocation beyond the result

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `filter` | `{kind?: 'npc'|'player'|'actor', name?: string}` | yes | `` |  |

### `player.input` (v1)

Read the server-authoritative input snapshot for one player.

`player.input(player_id: integer) -> {attack_held,grab_held,interact_held,attack_pressed,scroll}`

- Namespace: `player`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ServerPlayer input state`
- Permission: `player.input`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.player.input(player_id)`
- Failure: zeroed table when the player is absent; scroll is consumed at the end of the tick

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |

### `entity.spawn_part` (v1)

Spawn a server-authoritative physics part through the shared physical entity owner.

`entity.spawn_part(spec: {x,y,z | player,distance, hx,hy,hz, shape?, density?, friction?, restitution?, damping?, angular_damping?, gravity?, material?, vx?,vy?,vz?, anchored?, replicate?}) -> part_id: integer`

- Namespace: `entity`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/physics/physical-entity.cpp spawnPart + ImpactSystem::initializeEntity`
- Permission: `entity.spawn_part`
- Remote-safe: no
- Side effects: creates a replicated physical entity
- Reversibility: reversible by entity.remove_part
- Persistent state: no
- Emitted events: `luau.world.part_spawned`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.entity.spawn_part(spec)`
- Failure: invalid values reach the owner; non-finite body is contained by the owner

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `{x,y,z | player,distance, hx,hy,hz, shape?, density?, friction?, restitution?, damping?, angular_damping?, gravity?, material?, vx?,vy?,vz?, anchored?, replicate?}` | yes | `` |  |

### `entity.remove_part` (v1)

Remove a physics part through the shared physical entity owner.

`entity.remove_part(part_id: integer) -> removed: boolean`

- Namespace: `entity`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `PhysicalEntitySystem::remove`
- Permission: `entity.remove_part`
- Remote-safe: no
- Side effects: deletes a physical entity
- Reversibility: reversible by entity.spawn_part
- Persistent state: no
- Emitted events: `luau.world.part_removed`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.entity.remove_part(part_id)`
- Failure: false when absent

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `part_id` | `integer` | yes | `` |  |

### `part.set_physics` (v1)

Update physics material properties of an existing part.

`part.set_physics(part_id: integer, props: {density?, friction?, restitution?, gravity?, damping?, angular_damping?}) -> applied: boolean`

- Namespace: `part`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `PhysicalEntitySystem + refreshEntityMassProperties`
- Permission: `part.set_physics`
- Remote-safe: no
- Side effects: mutates physical entity mass/force properties
- Reversibility: reversible by storing and restoring prior properties
- Persistent state: no
- Emitted events: `luau.world.part_physics`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.part.set_physics(part_id, props)`
- Failure: false when the part is absent

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `part_id` | `integer` | yes | `` |  |
| `props` | `{density?, friction?, restitution?, gravity?, damping?, angular_damping?}` | yes | `` |  |

### `part.apply_force` (v1)

Apply one force vector to a dynamic physics part.

`part.apply_force(part_id: integer, fx: number, fy: number, fz: number) -> boolean`

- Namespace: `part`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> PhysicalEntitySystem`
- Permission: `part.apply_force`
- Remote-safe: no
- Side effects: changes part velocity via physics integration
- Reversibility: reversible by opposite force (nontransactional)
- Persistent state: no
- Emitted events: `luau.world.part_force`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.part.apply_force(part_id, fx, fy, fz)`
- Failure: absent part returns false; non-finite force is contained by the physics owner

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `part_id` | `integer` | yes | `` |  |
| `fx` | `number` | yes | `` |  |
| `fy` | `number` | yes | `` |  |
| `fz` | `number` | yes | `` |  |

### `part.get_state` (v1)

Read position, velocity, mass and alive state of a part.

`part.get_state(part_id: integer) -> {id, x, y, z, vx, vy, vz, mass, alive}`

- Namespace: `part`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> PhysicalEntitySystem`
- Permission: `part.get_state`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.part.get_state(part_id)`
- Failure: returns nothing when the part is absent

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `part_id` | `integer` | yes | `` |  |

### `part.impulse` (v1)

Apply an instantaneous impulse to a dynamic physics part.

`part.impulse(part_id: integer, ix: number, iy: number, iz: number) -> applied: boolean`

- Namespace: `part`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `applyPhysicalEntityImpulse`
- Permission: `part.impulse`
- Remote-safe: no
- Side effects: changes part velocity
- Reversibility: reversible by inverse impulse (nontransactional)
- Persistent state: no
- Emitted events: `luau.world.part_impulse`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.part.impulse(part_id, ix, iy, iz)`
- Failure: no-op for non-dynamic or absent

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `part_id` | `integer` | yes | `` |  |
| `ix` | `number` | yes | `` |  |
| `iy` | `number` | yes | `` |  |
| `iz` | `number` | yes | `` |  |

### `part.find_nearest` (v1)

Find the nearest physics part to a player within radius.

`part.find_nearest(player_id: integer, radius: number) -> part_id: integer (0 = none)`

- Namespace: `part`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> PhysicalEntitySystem`
- Permission: `part.find_nearest`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.part.find_nearest(player_id, radius)`
- Failure: 0 when none

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `radius` | `number` | yes | `` |  |

### `part.grab` (v1)

Attach a server-owned spring hold from a player to a physics part.

`part.grab(player_id: integer, part_id: integer, options: {distance?: number, strength?: number, damping?: number, max_force?: number}? = {}) -> applied: boolean`

- Namespace: `part`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ConstraintSystem Spring (world anchor)`
- Permission: `part.grab`
- Remote-safe: no
- Side effects: creates a player-part spring constraint
- Reversibility: reversible by part.release
- Persistent state: no
- Emitted events: `luau.world.part_grabbed`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.part.grab(player_id, part_id, options)`
- Failure: false for absent/replicated/non-dynamic parts; hold breaks above max_force*4

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `part_id` | `integer` | yes | `` |  |
| `options` | `{distance?: number, strength?: number, damping?: number, max_force?: number}` | no | `{}` |  |

### `part.set_grab_distance` (v1)

Adjust the hold distance of the part currently grabbed by a player.

`part.set_grab_distance(player_id: integer, distance_m: number) -> distance_m: number`

- Namespace: `part`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> HeldPart`
- Permission: `part.set_grab_distance`
- Remote-safe: no
- Side effects: changes held spring rest distance
- Reversibility: reversible by setting prior distance
- Persistent state: no
- Emitted events: `luau.world.part_grab_distance`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.part.set_grab_distance(player_id, distance_m)`
- Failure: returns 0 when the player is not holding a part; clamps to 0.01..999999 m

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `distance_m` | `number` | yes | `` |  |

### `part.release` (v1)

Release a player's held part, optionally with throw speed.

`part.release(player_id: integer, options: {throw_speed?: number}? = {}) -> applied: boolean`

- Namespace: `part`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ConstraintSystem remove`
- Permission: `part.release`
- Remote-safe: no
- Side effects: removes the spring constraint and may apply velocity
- Reversibility: reversible by part.grab (held state not restored)
- Persistent state: no
- Emitted events: `luau.world.part_released`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.part.release(player_id, options)`
- Failure: false/no-op when the player is not holding a part

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `options` | `{throw_speed?: number}` | no | `{}` |  |

### `part.throw` (v1)

Release a held part and apply a throw velocity.

`part.throw(player_id: integer, part_id: integer, speed: number) -> applied: boolean`

- Namespace: `part`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `ConstraintSystem release + PhysicalEntitySystem dynamic velocity + shared contact pass`
- Permission: `part.throw`
- Remote-safe: no
- Side effects: removes constraint and changes part velocity
- Reversibility: reversible by part.grab (velocity not restored)
- Persistent state: no
- Emitted events: `luau.world.part_thrown`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.part.throw(player_id, part_id, speed)`
- Failure: false for absent parts/player

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `part_id` | `integer` | yes | `` |  |
| `speed` | `number` | yes | `` |  |

### `actor.get_state` (v1)

Read alive/health/team/position state for an actor.

`actor.get_state(actor_id: integer) -> {id, kind, x, y, z, alive, health, max_health, team, name?}`

- Namespace: `actor`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ServerPlayer/ServerNpc maps`
- Permission: `actor.get_state`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.actor.get_state(actor_id)`
- Failure: returns nothing when the actor is absent

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |

### `actor.apply_damage` (v1)

Apply damage through the shared server damage owner.

`actor.apply_damage(actor_id: integer, amount: number, kx: number? = nil, ky: number? = nil, kz: number? = nil) -> applied: boolean, health_after: integer`

- Namespace: `actor`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `MimitaNet::applyActorDamage (shared damage owner)`
- Permission: `actor.apply_damage`
- Remote-safe: no
- Side effects: changes actor health and may kill/knockback
- Reversibility: reversible by actor.heal while alive
- Persistent state: yes
- Emitted events: `luau.world.actor_damaged`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.actor.apply_damage(actor_id, amount, kx, ky, kz)`
- Failure: rejected result is returned; no client trust

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |
| `amount` | `number` | yes | `` |  |
| `kx` | `number` | no | `nil` |  |
| `ky` | `number` | no | `nil` |  |
| `kz` | `number` | no | `nil` |  |

### `ui.notify` (v1)

Push a local client notification.

`ui.notify(text: string) -> none`

- Namespace: `ui`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `NotificationSystem::push`
- Permission: `ui.notify`
- Remote-safe: no
- Side effects: shows local notification
- Reversibility: reversible by dismissal/next notification
- Persistent state: no
- Emitted events: `luau.client.presentation`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.ui.notify(text)`
- Failure: server call is denied and journaled

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `text` | `string` | yes | `` |  |

### `ui.get_scale` (v1)

Read the current global UI scale factor (0.5-3.0, 1.0 = 100%).

`ui.get_scale() -> scale: number`

- Namespace: `ui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/gui/ui-scale.cpp -> UiScale; src/luau/luau-script-host.cpp -> mimita.ui`
- Permission: `ui.get_scale`
- Remote-safe: no
- Side effects: none
- Reversibility: reversible via ui.set_scale
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`, `creative.capability.denied`
- Example: `mimita.ui.get_scale()`
- Failure: returns nil and emits denial events when not granted or invalid

### `ui.set_scale` (v1)

Set the global UI scale factor (0.5-3.0), apply it live to all native/Lua UI and persist the preference.

`ui.set_scale(scale: number) -> scale: number`

- Namespace: `ui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/gui/ui-scale.cpp -> UiScale; src/luau/luau-script-host.cpp -> mimita.ui`
- Permission: `ui.set_scale`
- Remote-safe: no
- Side effects: updates global UI scale immediately and writes config/gui/ui-settings.json
- Reversibility: reversible via ui.set_scale
- Persistent state: yes
- Emitted events: `luau.api.call`, `creative.capability.called`, `creative.capability.denied`, `ui.scale.changed`
- Example: `mimita.ui.set_scale(1.5)`
- Failure: returns nil and emits denial events when not granted or invalid

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `scale` | `number` | yes | `` | 0.5-3.0 (clamped; 1.5 = 150%) |

### `sound.broadcast` (v1)

Send a scripted impact sound event from the server to clients.

`sound.broadcast(name: string, position: {x,y,z}, volume: number? = 1.0) -> clients: integer`

- Namespace: `sound`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ImpactSoundPacket -> AudioManager`
- Permission: `sound.broadcast`
- Remote-safe: no
- Side effects: sends presentation sound packet to clients
- Reversibility: read-only (presentation only)
- Persistent state: no
- Emitted events: `luau.sound.broadcast`, `luau.sound.received`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.sound.broadcast(name, position, volume)`
- Failure: unknown sound resolves to no audio; no server-side audio work

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `name` | `string` | yes | `` |  |
| `position` | `{x,y,z}` | yes | `` |  |
| `volume` | `number` | no | `1.0` |  |

### `sound.play` (v1)

Play a local client sound by id.

`sound.play(name: string, volume: number? = 1.0) -> none`

- Namespace: `sound`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `audio playSound`
- Permission: `sound.play`
- Remote-safe: no
- Side effects: plays local audio
- Reversibility: read-only (presentation only)
- Persistent state: no
- Emitted events: `luau.client.presentation`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.sound.play(name, volume)`
- Failure: unknown id resolves to no audio; server call denied

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `name` | `string` | yes | `` |  |
| `volume` | `number` | no | `1.0` |  |

### `game.mode` (v1)

Read the authoritative active gamemode id.

`game.mode() -> string`

- Namespace: `game`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> server gamemode state`
- Permission: `game.mode`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.game.mode()`
- Failure: empty string before the server gamemode is configured

### `game.project_maps` (v1)

List saved authored world projects with a readable working map as project:<id> vote/map candidates.

`game.project_maps() -> table array of {id, map_id, title}`

- Namespace: `game`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> WorldProjectStore::listProjects/readWorking`
- Permission: `game.project_maps`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `local projects = mimita.game.project_maps()`
- Failure: returns an empty table when no authored project working map is readable

### `game.request_map` (v1)

Request an authoritative map change to a known authored map id.

`game.request_map(map_id: string) -> bool`

- Namespace: `game`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> MimitaNet::serverGamemodeRequestMapChange`
- Permission: `game.request_map`
- Remote-safe: no
- Side effects: queues a native map change at the next safe server tick
- Reversibility: reversible by requesting another map
- Persistent state: no
- Emitted events: `luau.game.request_map`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.game.request_map('atdm')`
- Failure: false with no side effect when the map file is missing or id is invalid

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `map_id` | `string` | yes | `` | Map id under config/maps/<map_id>.json |

### `game.match_state` (v1)

Read the authoritative match phase, timer, team score, round, map and Luau ownership flag; client reads the replicated match state, local team and roster for read-only HUD/scoreboard/results presentation.

`game.match_state() -> table {mode, phase, red_score, blue_score, round, phase_timer_seconds, winner_team, match_over, map, luau_controlled}; client table also includes goal, time_limit_seconds, time_left_seconds, countdown_seconds_left, go_visible, server_tick, match_start_tick, team_names={[0],[1]}, local_team, local_player_id, players={[i]={id, name, team, state, alive, is_local, is_npc, ping_ms}}`

- Namespace: `game`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ServerGamemodeState; client -> CommunityMatchClient + MP_CONTEXT`
- Permission: `game.match_state`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.game.match_state()`
- Failure: returns the current default state before the first match transition; client returns its last replicated snapshot only

### `game.commit_match` (v1)

Commit Luau-owned match lifecycle, team capacity/assignments, team score, timer, result and respawn policy; native code validates and applies spawn/freeze/replication primitives.

`game.commit_match(state: table {phase, red_score?, blue_score?, round?, phase_timer_seconds?, winner_team?, match_over?, respawn_seconds?, goal_value?, time_limit_seconds?, team_capacity?={red,blue}, team_assignments?={[actor_id]=team}}) -> bool`

- Namespace: `game`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ServerGamemodeState; src/network/server-gamemode.cpp applies physical transitions`
- Permission: `game.commit_match`
- Remote-safe: no
- Side effects: applies native roster/spawn/freeze transitions and queues authoritative state replication
- Reversibility: reversible by the next valid commit or mode shutdown
- Persistent state: no
- Emitted events: `luau.game.match_commit`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.game.commit_match({phase='active', red_score=0, blue_score=0, phase_timer_seconds=180, round=1, team_capacity={red=5,blue=5}})`
- Failure: returns false without changing state for an invalid phase or malformed table

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `state` | `table {phase, red_score?, blue_score?, round?, phase_timer_seconds?, winner_team?, match_over?, respawn_seconds?, goal_value?, time_limit_seconds?, team_capacity?={red,blue}, team_assignments?={[actor_id]=team}}` | yes | `` | Authoritative match state committed by the mode script, including optional Luau-owned team capacity and actor team assignments. |

### `game.assign_team` (v1)

Assign a live actor to an authoritative match team while Luau owns the match.

`game.assign_team(actor_id: integer, team: integer|string) -> bool`

- Namespace: `game`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ServerGamemodeState.matchTeams/matchActors`
- Permission: `game.assign_team`
- Remote-safe: no
- Side effects: updates team membership and queues authoritative state replication
- Reversibility: reversible by another valid assignment
- Persistent state: no
- Emitted events: `luau.game.team_assignment`, `luau.game.team_assignment_rejected`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.game.assign_team(1, 0)`
- Failure: returns false and emits luau.game.team_assignment_rejected for unknown actors or invalid teams

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` | Live server player or NPC actor id |
| `team` | `integer|string` | yes | `` | 0/1 or red/blue team id |

### `game.start_map_vote` (v1)

Open a server-authoritative map vote with validated candidate maps; native tallies votes and replicates state to clients.

`game.start_map_vote(candidates: array<string>, duration_seconds: number? = 8.0) -> bool`

- Namespace: `game`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> serverGamemodeStartMapVote; ServerGamemodeState.luauMapVote*`
- Permission: `game.start_map_vote`
- Remote-safe: no
- Side effects: resets the active vote tally and sends a map_vote snapshot to clients
- Reversibility: reversible by finish_map_vote or opening a new vote
- Persistent state: no
- Emitted events: `luau.game.map_vote_opened`, `luau.game.map_vote_rejected`, `luau.snapshot.sent`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.game.start_map_vote({'atdm','funworld'}, 8.0)`
- Failure: returns false and emits luau.game.map_vote_rejected on invalid candidates or duration

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `candidates` | `array<string>` | yes | `` | 1..8 candidate map ids |
| `duration_seconds` | `number` | no | `8.0` | Vote duration in seconds (0.5..300) |

### `game.finish_map_vote` (v1)

Close the active Luau-owned map vote with the selected authoritative map and replicate the result.

`game.finish_map_vote(selected_map: string, reason: string? = script) -> bool`

- Namespace: `game`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> serverGamemodeFinishMapVote; ServerGamemodeState.luauMapVote*`
- Permission: `game.finish_map_vote`
- Remote-safe: no
- Side effects: freezes the result and sends a map_vote snapshot to clients
- Reversibility: reversible by opening a new vote
- Persistent state: no
- Emitted events: `luau.game.map_vote_result`, `luau.game.map_vote_rejected`, `luau.snapshot.sent`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.game.finish_map_vote('atdm', 'plurality')`
- Failure: returns false and emits luau.game.map_vote_rejected when no vote is active or the map is not a candidate

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `selected_map` | `string` | yes | `` | Authoritative selected map id; must be an active vote candidate |
| `reason` | `string` | no | `script` | Bounded selection reason (for example plurality or admin) |

### `game.map_vote_state` (v1)

Read the authoritative map vote state (server script) or the replicated authoritative snapshot (client script).

`game.map_vote_state() -> table {active, expired, candidates, tally, total_votes, remaining_seconds, selected_map, selected_reason, revision}`

- Namespace: `game`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ServerGamemodeState (server) / replicated LUAU_SNAPSHOT_KIND_MAP_VOTE (client)`
- Permission: `game.map_vote_state`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.map_vote.received`, `creative.capability.called`, `luau.api.call`
- Example: `local state = mimita.game.map_vote_state()`
- Failure: returns inactive defaults before the first vote snapshot

### `game.vote_map` (v1)

Send one bounded client map-vote request; the server validates the sender connection, active vote and candidate before recording.

`game.vote_map(map_id: string) -> bool`

- Namespace: `game`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> PACKET_LUAU_CLIENT_REQUEST; src/network/server-packets.cpp -> serverGamemodeRecordMapVote`
- Permission: `game.vote_map`
- Remote-safe: no
- Side effects: sends one request packet; server may update its authoritative tally
- Reversibility: reversible by voting for another candidate while the vote is active
- Persistent state: no
- Emitted events: `luau.game.vote_map_sent`, `luau.game.map_vote_cast`, `luau.game.map_vote_rejected`, `luau.snapshot.sent`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.game.vote_map('atdm')`
- Failure: returns false when disconnected or the map id is invalid; server emits luau.game.map_vote_rejected for rejected requests

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `map_id` | `string` | yes | `` | Candidate map id to vote for |

### `weapon.define` (v1)

Validate and apply an editable Luau weapon definition over the documented base weapon, and replicate its hash to clients.

`weapon.define(weapon_id: string, definition: table) -> bool`

- Namespace: `weapon`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> WeaponData::applyLuauWeaponDefinition (WeaponRegistry + WeaponConfig overlay); snapshot kind 8`
- Permission: `weapon.define`
- Remote-safe: no
- Side effects: overlays the weapon definition/viewmodel on server and queues a weapon_definitions snapshot to clients
- Reversibility: reversible with weapon.clear or a valid redefinition
- Persistent state: no
- Emitted events: `luau.weapon.define`, `luau.weapon.definition_rejected`, `luau.snapshot.sent`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.weapon.define('revolver', {damage=18, fire_delay=0.12, magazine_size=6, model={path='assets/objects/weapons/mimita-revolver-v1.glb'}})`
- Failure: returns false and emits luau.weapon.definition_rejected, keeping the previous valid definition

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `weapon_id` | `string` | yes | `` | Known weapon id (revolver, shotgun, rocket_launcher, ...) |
| `definition` | `table` | yes | `` | Editable weapon definition overlay: model, viewmodel, animations, render effects, sound, spread, fire delay, ammo, reload, projectiles and effects fields |

### `weapon.clear` (v1)

Remove a Luau-authored weapon definition overlay and restore the documented baseline on server and clients.

`weapon.clear(weapon_id: string) -> bool`

- Namespace: `weapon`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> WeaponData::clearLuauWeaponDefinition`
- Permission: `weapon.clear`
- Remote-safe: no
- Side effects: clears the overlay and queues a weapon_definitions snapshot to clients
- Reversibility: reversible by weapon.define
- Persistent state: no
- Emitted events: `luau.weapon.clear`, `luau.weapon.definition_received`, `luau.snapshot.sent`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.weapon.clear('revolver')`
- Failure: returns false when no overlay exists; baseline remains

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `weapon_id` | `string` | yes | `` | Weapon id whose Luau overlay is removed |

### `npc.set_combat` (v1)

Submit a bounded Luau NPC combat decision (target and fire intent); native validates the target/teams and still executes shared weapon legality, ammo, cooldown and damage.

`npc.set_combat(npc_id: integer, decision: table {target_id?: integer, fire?: bool, duration_seconds?: number}) -> bool`

- Namespace: `npc`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> npcSetScriptCombatInput; src/network/server-npcs.cpp target selection; src/npc/npc.cpp fire gate`
- Permission: `npc.set_combat`
- Remote-safe: no
- Side effects: overrides NPC target selection and fire intent until expiry/clear
- Reversibility: reversible by another valid decision, clear, or expiry
- Persistent state: no
- Emitted events: `luau.world.npc_combat_input`, `luau.world.npc_combat_input.rejected`, `npc.combat-input.applied`, `npc.combat-input.outcome`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.npc.set_combat(npc, {target_id=1, fire=true, duration_seconds=0.35})`
- Failure: returns false and emits luau.world.npc_combat_input.rejected; previous decision expires or is replaced

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `npc_id` | `integer` | yes | `` | Living server NPC actor id |
| `decision` | `table {target_id?: integer, fire?: bool, duration_seconds?: number}` | yes | `` | Bounded script combat decision: hostile target actor id (0 = hold no target), fire intent, expiry duration 0..5s |

### `game.round` (v1)

Read the authoritative round phase context.

`game.round() -> {phase, round, disaster_id, tick, duration_ticks, seed}`

- Namespace: `game`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> server gamemode phase`
- Permission: `game.round`
- Remote-safe: yes
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.round.phase`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.game.round()`
- Failure: empty phase before the first native transition

### `game.on_round_phase` (v1)

Register a callback invoked on native round phase transitions.

`game.on_round_phase(fn: function(phase_ctx)) -> none`

- Namespace: `game`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `Luau script phase`
- Permission: `game.on_round_phase`
- Remote-safe: no
- Side effects: registers a script callback
- Reversibility: reversible by script reload/stop
- Persistent state: no
- Emitted events: `luau.round.phase.dispatch`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.game.on_round_phase(function(phase) end)`
- Failure: runtime error disables only that script

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function(phase_ctx)` | yes | `` |  |

### `on_tick` (v1)

Register a callback invoked each script phase tick.

`on_tick(fn: function) -> none`

- Namespace: `root`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `Luau script phase`
- Permission: `on_tick`
- Remote-safe: no
- Side effects: registers a script callback
- Reversibility: reversible by script reload/stop
- Persistent state: no
- Emitted events: `luau.script.started`
- Example: `mimita.on_tick(function() end)`
- Failure: runtime error disables only that script

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `on_interact` (v1)

Register a callback invoked on the server interact edge.

`on_interact(fn: function(player_id)) -> none`

- Namespace: `root`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `server input interact edge`
- Permission: `on_interact`
- Remote-safe: no
- Side effects: registers a script callback
- Reversibility: reversible by script reload/stop
- Persistent state: no
- Emitted events: `luau.trigger.fired`
- Example: `mimita.on_interact(function(player_id) end)`
- Failure: runtime error disables only that script

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function(player_id)` | yes | `` |  |

### `on_attack` (v1)

Register a callback invoked on the server attack edge.

`on_attack(fn: function(player_id)) -> none`

- Namespace: `root`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `server attack packet edge`
- Permission: `on_attack`
- Remote-safe: no
- Side effects: registers a script callback
- Reversibility: reversible by script reload/stop
- Persistent state: no
- Emitted events: `luau.api.call`
- Example: `mimita.on_attack(function(player_id) end)`
- Failure: runtime error disables only that script

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function(player_id)` | yes | `` |  |

### `world.get_aim_point` (v1)

Read the server aim point for a player.

`world.get_aim_point(player_id: integer) -> {x,y,z} or nil`

- Namespace: `world`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> rayTraverseGridCells`
- Permission: `world.get_aim_point`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.world.get_aim_point(player_id)`
- Failure: nil when no world hit

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |

### `world.raycast` (v1)

Raycast from a player's view within a metric range.

`world.raycast(player_id: integer, max_distance_m: number? = 10.0) -> {kind,id,point,normal,distance} or nil`

- Namespace: `world`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> rayTraverseGridCells + PhysicalEntity OBB + actor capsule`
- Permission: `world.raycast`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.world.raycast`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.world.raycast(player_id, max_distance_m)`
- Failure: nil when nothing is hit inside the literal metric range

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `max_distance_m` | `number` | no | `10.0` |  |

### `objective.get_state` (v1)

Read the authoritative Payload objective and up to 256 route points, each with x, y, z and cumulative distance in engine world units and route distance.

`objective.get_state() -> {kind, position, attacker_team, defender_team, distance, total_distance, route}|nil`

- Namespace: `objective`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `MimitaNet::serverGamemodeState payload runtime`
- Permission: `objective.get_state`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.api.call`
- Example: `local objective = mimita.objective.get_state()`
- Failure: nil when no supported objective is active or its route is empty, oversized or inconsistent

### `npc.request_goal` (v1)

Request a bounded navigation goal for one or more NPCs. Each accepted actor goal gets a unique decision_id joined to npc.goal-changed and npc.goal.outcome; an optional script-authored label (max 64 chars) is copied into the evidence rows.

`npc.request_goal(actor_id: integer|array<integer>, goal: {kind, x?,y?,z?, actor_id?, tolerance?, desired_distance?, duration_seconds?, label?}) -> applied: integer`

- Namespace: `npc`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `NpcSystem::requestGoal -> NpcGoal/NpcNavigator`
- Permission: `npc.request_goal`
- Remote-safe: no
- Side effects: queues NPC navigation goals
- Reversibility: reversible by npc.clear_goal
- Persistent state: no
- Emitted events: `luau.world.npc_goal`, `luau.world.npc_goal.rejected`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.npc.request_goal(actor_id, goal)`
- Failure: malformed request emits luau.world.npc_goal.rejected with reason_code; unknown ids emit a rejection; native mode goal override reports preemption; normal goal resumes after duration

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer|array<integer>` | yes | `` |  |
| `goal` | `{kind, x?,y?,z?, actor_id?, tolerance?, desired_distance?, duration_seconds?, label?}` | yes | `` |  |

### `npc.clear_goal` (v1)

Clear script-requested navigation goals from one or more NPCs. Cleared decisions emit npc.goal.outcome with outcome=cleared.

`npc.clear_goal(actor_id: integer|array<integer>) -> cleared: integer`

- Namespace: `npc`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `NpcSystem::clearGoal`
- Permission: `npc.clear_goal`
- Remote-safe: no
- Side effects: clears NPC navigation goals
- Reversibility: reversible by npc.request_goal
- Persistent state: no
- Emitted events: `luau.world.npc_goal_cleared`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.npc.clear_goal(actor_id)`
- Failure: unknown ids ignored

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer|array<integer>` | yes | `` |  |

### `npc.set_move_input` (v1)

Provide bounded raw server-authored movement input for one or more living NPCs. While active the script input owns the shared movement kernel for the actor and native behavior/navigation policy does not choose its movement; shared physics, collision and ability legality still execute. Optional look_pitch_deg (-89..89) and look_yaw_deg (-180..180, relative to facing) drive the actor look direction for procedural animation.

`npc.set_move_input(actor_id: integer|array<integer>, input: {x?, y?, jump?, dash?, down_dash?, sprint?, crouch?, look_pitch_deg?, look_yaw_deg?, duration_seconds?}) -> applied: integer`

- Namespace: `npc`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `npcSetScriptMoveInput -> NpcSystem::updateOneNpc shared movement kernel`
- Permission: `npc.set_move_input`
- Remote-safe: no
- Side effects: queues NPC movement input applied by shared physics/collision
- Reversibility: reversible by npc.clear_move_input
- Persistent state: no
- Emitted events: `luau.world.npc_move_input`, `luau.world.npc_move_input.rejected`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.npc.set_move_input(actor_id, { x = 1, y = 0, look_pitch_deg = 20, look_yaw_deg = 0, duration_seconds = 2 })`
- Failure: malformed request emits luau.world.npc_move_input.rejected with reason_code; unknown ids emit a rejection; replaced/expired/cleared decisions emit npc.move-input.outcome

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer|array<integer>` | yes | `` |  |
| `input` | `{x?, y?, jump?, dash?, down_dash?, sprint?, crouch?, look_pitch_deg?, look_yaw_deg?, duration_seconds?}` | yes | `` |  |

### `npc.clear_move_input` (v1)

Clear script-requested NPC movement input for one or more NPCs. Cleared decisions emit npc.move-input.outcome with outcome=cleared.

`npc.clear_move_input(actor_id: integer|array<integer>) -> cleared: integer`

- Namespace: `npc`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `npcClearScriptMoveInput`
- Permission: `npc.clear_move_input`
- Remote-safe: no
- Side effects: clears NPC script movement input; native movement policy resumes next tick
- Reversibility: reversible by npc.set_move_input
- Persistent state: no
- Emitted events: `luau.world.npc_move_input_cleared`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.npc.clear_move_input(actor_id)`
- Failure: unknown ids ignored

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer|array<integer>` | yes | `` |  |

### `profile.get` (v1)

Read the server-accepted session profile for one player.

`profile.get(player_id: integer) -> table|nil`

- Namespace: `profile`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> RpgProfileStore::sessionProfiles`
- Permission: `profile.get`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.profile.read`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.profile.get(player_id)`
- Failure: nil when the player session profile is not loaded

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |

### `profile.grant` (v1)

Grant audited positive gold/xp deltas to a player's session profile.

`profile.grant(player_id: integer, gold: integer, xp: integer, reason: string, source_event_id: integer) -> applied: boolean`

- Namespace: `profile`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> RpgProfileStore::storeSessionProfile`
- Permission: `profile.grant`
- Remote-safe: no
- Side effects: mutates the server-accepted session profile
- Reversibility: irreversible (audited positive grant)
- Persistent state: yes
- Emitted events: `luau.profile.grant`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.profile.grant(player_id, gold, xp, reason, source_event_id)`
- Failure: returns false and emits luau.profile.grant.rejected on missing profile or invalid arguments

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `gold` | `integer` | yes | `` |  |
| `xp` | `integer` | yes | `` |  |
| `reason` | `string` | yes | `` |  |
| `source_event_id` | `integer` | yes | `` |  |

### `profile.save` (v1)

Queue an atomic durable save of a player's accepted session profile.

`profile.save(player_id: integer) -> operation_id: integer (0 when rejected)`

- Namespace: `profile`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> RpgProfileStore::enqueueSessionSave`
- Permission: `profile.save`
- Remote-safe: no
- Side effects: queues durable profile persistence
- Reversibility: reversible by profile.load of a prior revision
- Persistent state: yes
- Emitted events: `luau.profile.save.complete`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.profile.save(player_id)`
- Failure: returns 0 and emits luau.profile.save.rejected (invalid-player, identity-not-bound, profile-not-loaded, queue-full)

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |

### `profile.load` (v1)

Queue an atomic load of the accepted profile revision for a player.

`profile.load(player_id: integer) -> operation_id: integer (0 when rejected)`

- Namespace: `profile`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> RpgProfileStore::enqueueSessionLoad`
- Permission: `profile.load`
- Remote-safe: no
- Side effects: replaces session profile state
- Reversibility: reversible by profile.save/load
- Persistent state: yes
- Emitted events: `luau.profile.load.complete`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.profile.load(player_id)`
- Failure: returns 0 and emits luau.profile.load.rejected (invalid-player, identity-not-bound, queue-full); completion emits luau.profile.load.failed when superseded or unreadable

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |

### `reward.on_kill` (v1)

Register a callback for authoritative NPC kill reward records.

`reward.on_kill(fn: function) -> none`

- Namespace: `reward`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/network/server-gamemode.cpp pendingKillRewards`
- Permission: `reward.on_kill`
- Remote-safe: no
- Side effects: registers a script callback
- Reversibility: reversible by script reload/stop
- Persistent state: no
- Emitted events: `luau.reward.kill`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.reward.on_kill(function(record) end)`
- Failure: callback errors disable only that script

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `reward.get_share` (v1)

Read the reward share projection for a kill and player.

`reward.get_share(kill_id: integer, player_id: integer) -> {found, paid, damage, total_damage, fraction}`

- Namespace: `reward`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> serverNpcRewardShare (server-gamemode.cpp npcDamageShare)`
- Permission: `reward.get_share`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.reward.share`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.reward.get_share(kill_id, player_id)`
- Failure: nil when either id is not positive

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `kill_id` | `integer` | yes | `` |  |
| `player_id` | `integer` | yes | `` |  |

### `shop.offers` (v1)

Read the authored RPG shop catalog.

`shop.offers() -> array<{id, name, description, item, kind, cost, starter}>`

- Namespace: `shop`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> rpg/rpg-shop.h`
- Permission: `shop.offers`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.shop.offers`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.shop.offers()`
- Failure: empty array when the catalog cannot load

### `shop.purchase` (v1)

Request a shop purchase through the existing shop transaction owner.

`shop.purchase(player_id: integer, offer_id: string) -> boolean request accepted for processing`

- Namespace: `shop`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> MimitaNet::handleShopRequest`
- Permission: `shop.purchase`
- Remote-safe: no
- Side effects: queues an authoritative shop purchase transaction
- Reversibility: reversible only by owner/transaction policy
- Persistent state: yes
- Emitted events: `luau.shop.purchase`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.shop.purchase(player_id, offer_id)`
- Failure: false when the player is not present

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `offer_id` | `string` | yes | `` |  |

### `combat.on_hit` (v1)

Register a callback for server-confirmed damage records.

`combat.on_hit(fn: function) -> none`

- Namespace: `combat`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/network/server-gamemode.cpp pendingConfirmedHits`
- Permission: `combat.on_hit`
- Remote-safe: no
- Side effects: registers a script callback
- Reversibility: reversible by script reload/stop
- Persistent state: no
- Emitted events: `luau.combat.hit`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.combat.on_hit(function(record) end)`
- Failure: callback errors disable only that script

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `object.on_click` (v1)

Register a client callback invoked when an authored map GUI object (button, panel, or label) is clicked.

`object.on_click(fn: function) -> boolean`

- Namespace: `object`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> LuauAppUi authored map GUI`
- Permission: `object.on_click`
- Remote-safe: no
- Side effects: invokes the callback with the clicked object id
- Reversibility: callback clears on script reload or close
- Persistent state: no
- Emitted events: `luau.object.click`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.object.on_click(function(ev) end)`
- Failure: capability denial leaves no callback registered

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `object.on_hover` (v1)

Register a client callback invoked when an authored map GUI object hover state changes (hover/leave).

`object.on_hover(fn: function) -> boolean`

- Namespace: `object`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> LuauAppUi authored map GUI`
- Permission: `object.on_hover`
- Remote-safe: no
- Side effects: invokes the callback with {id, event=hover|leave}
- Reversibility: callback clears on script reload or close
- Persistent state: no
- Emitted events: `luau.object.hover`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.object.on_hover(function(ev) end)`
- Failure: capability denial leaves no callback registered

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `effect.spawn` (v1)

Spawn a client presentation effect part through the effect owner.

`effect.spawn(spec: table {position|{x,y,z}, color, end_color, velocity, normal, half_size, lifetime, max_lifetime, scale, alpha, thickness, gravity, drag, label, replay_type, texture, model, material, beam, box}) -> none`

- Namespace: `effect`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> EffectPartSystem`
- Permission: `effect.spawn`
- Remote-safe: no
- Side effects: creates a presentation effect
- Reversibility: reversible by lifetime/effect cleanup
- Persistent state: no
- Emitted events: `luau.effect.spawn`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.effect.spawn(spec)`
- Failure: invalid or non-finite values are contained at the effect

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `table {position|{x,y,z}, color, end_color, velocity, normal, half_size, lifetime, max_lifetime, scale, alpha, thickness, gravity, drag, label, replay_type, texture, model, material, beam, box}` | yes | `` |  |

### `ui.damage_number` (v1)

Spawn a client damage-number presentation effect.

`ui.damage_number(spec: table {position|{x,y,z}, victim, damage, percent}) -> none`

- Namespace: `ui`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> EffectPartSystem::spawnDamage`
- Permission: `ui.damage_number`
- Remote-safe: no
- Side effects: creates a presentation damage number
- Reversibility: reversible by lifetime/effect cleanup
- Persistent state: no
- Emitted events: `luau.client.presentation`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.ui.damage_number(spec)`
- Failure: invalid victim text is truncated; non-finite position is ignored

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `table {position|{x,y,z}, victim, damage, percent}` | yes | `` |  |

### `camera.shake` (v1)

Add a local camera shake punch.

`camera.shake(pitch: number, yaw: number) -> none`

- Namespace: `camera`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> Camera::addPunch`
- Permission: `camera.shake`
- Remote-safe: no
- Side effects: changes local camera shake state
- Reversibility: reversible by decay
- Persistent state: no
- Emitted events: `luau.client.presentation`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.camera.shake(pitch, yaw)`
- Failure: missing camera is a no-op

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `pitch` | `number` | yes | `` |  |
| `yaw` | `number` | yes | `` |  |

### `actor.spawn` (v1)

Spawn a server-authoritative NPC through the shared NPC owner.

`actor.spawn(spec: table {name, position|{x,y,z}, behavior, hp, difficulty, loadout, weapon}) -> integer actor id, 0 when rejected`

- Namespace: `actor`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> NpcSystem::spawnNpc + finalizeServerNpcSpawn`
- Permission: `actor.spawn`
- Remote-safe: no
- Side effects: creates an NPC entity
- Reversibility: reversible by actor.remove
- Persistent state: no
- Emitted events: `luau.actor.spawn`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.actor.spawn(spec)`
- Failure: 0 when the NPC system is unavailable

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `table {name, position|{x,y,z}, behavior, hp, difficulty, loadout, weapon}` | yes | `` |  |

### `actor.remove` (v1)

Remove an NPC through the shared NPC owner.

`actor.remove(actor: integer) -> boolean`

- Namespace: `actor`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> NpcSystem::destroySelected`
- Permission: `actor.remove`
- Remote-safe: no
- Side effects: deletes an NPC entity
- Reversibility: reversible by actor.spawn
- Persistent state: no
- Emitted events: `luau.actor.remove`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.actor.remove(actor)`
- Failure: false when the actor is unknown

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor` | `integer` | yes | `` |  |

### `actor.heal` (v1)

Heal an actor through its health owner, clamped to max health.

`actor.heal(actor: integer, amount: integer) -> boolean, health_after`

- Namespace: `actor`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ServerPlayer/ServerNpc health owners`
- Permission: `actor.heal`
- Remote-safe: no
- Side effects: changes actor health
- Reversibility: reversible by actor.apply_damage
- Persistent state: yes
- Emitted events: `luau.actor.heal`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.actor.heal(actor, amount)`
- Failure: false for an unknown or dead actor

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor` | `integer` | yes | `` |  |
| `amount` | `integer` | yes | `` |  |

### `npc.set_behavior` (v1)

Apply a known NPC behavior preset to an NPC.

`npc.set_behavior(npc: integer, preset: string) -> boolean`

- Namespace: `npc`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> resolveNpcBehavior + npcApplyBehaviorDifficulty`
- Permission: `npc.set_behavior`
- Remote-safe: no
- Side effects: changes NPC behavior/state
- Reversibility: reversible by setting a prior preset
- Persistent state: no
- Emitted events: `luau.npc.behavior`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.npc.set_behavior(npc, preset)`
- Failure: false when the NPC or preset is unknown

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `npc` | `integer` | yes | `` |  |
| `preset` | `string` | yes | `` |  |

### `npc.set_loadout` (v1)

Apply a weapon loadout to an NPC through the NPC owner.

`npc.set_loadout(npc: integer, weapon_ids: table, starting_weapon: string?) -> boolean`

- Namespace: `npc`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> npcApplyLoadout`
- Permission: `npc.set_loadout`
- Remote-safe: no
- Side effects: changes NPC weapon loadout
- Reversibility: reversible by setting a prior loadout
- Persistent state: no
- Emitted events: `luau.npc.loadout`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.npc.set_loadout(npc, weapon_ids, starting_weapon)`
- Failure: false when the NPC is unknown

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `npc` | `integer` | yes | `` |  |
| `weapon_ids` | `table` | yes | `` |  |
| `starting_weapon` | `string?` | yes | `` |  |

### `interaction.add` (v1)

Add a script-owned server interaction target volume.

`interaction.add(spec: table {position|{x,y,z}, radius, half_size, tag, label}) -> integer target id`

- Namespace: `interaction`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp script-owned interaction target`
- Permission: `interaction.add`
- Remote-safe: no
- Side effects: creates an interaction target
- Reversibility: reversible by script cleanup
- Persistent state: no
- Emitted events: `luau.interaction.add`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.interaction.add(spec)`
- Failure: invalid volume is contained to a 1 m default box

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `table {position|{x,y,z}, radius, half_size, tag, label}` | yes | `` |  |

### `interaction.on_activate` (v1)

Register a callback for activation of script-owned interaction targets.

`interaction.on_activate(fn: function) -> none`

- Namespace: `interaction`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> interact input edge`
- Permission: `interaction.on_activate`
- Remote-safe: no
- Side effects: registers a script callback
- Reversibility: reversible by script reload/stop
- Persistent state: no
- Emitted events: `luau.interaction.activate`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.interaction.on_activate(function(record) end)`
- Failure: callback errors disable only that script

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `trigger.add` (v1)

Add a script-owned fixed-tick trigger volume. A block/block_id binding tracks the authored block's position, size and orientation from the map owner, survives block move/resize, deactivates on deletion with an explicit diagnostic, and is removed on script reload/removal/failure.

`trigger.add(spec: table {position|{x,y,z}, radius, half_size, tag, block?, block_id?, offset?|{x,y,z}}) -> integer trigger id (0 when the bound block is missing)`

- Namespace: `trigger`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp script-owned trigger volume bound to MapConfigRegistry block owner`
- Permission: `trigger.add`
- Remote-safe: no
- Side effects: creates a script-owned trigger volume; emits luau.trigger.add
- Reversibility: removed automatically on script reload/stop/removal; emits luau.trigger.removed
- Persistent state: no
- Emitted events: `luau.trigger.add`, `luau.trigger.removed`, `luau.trigger.binding.rejected`, `luau.trigger.binding.updated`, `luau.trigger.binding.missing`, `luau.trigger.binding.restored`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.trigger.add({block='spawn_region', tag='spawn'})`
- Failure: missing bound block emits luau.trigger.binding.rejected and returns 0; deleted block emits luau.trigger.binding.missing and stops touches

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `table {position|{x,y,z}, radius, half_size, tag, block?, block_id?, offset?|{x,y,z}}` | yes | `` | When block or block_id is set, bounds, position and orientation follow that authored block; offset is block-local metres. |

### `trigger.on_touch` (v1)

Register a callback for actors entering script trigger volumes.

`trigger.on_touch(fn: function) -> none`

- Namespace: `trigger`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> fixed-tick volume poll`
- Permission: `trigger.on_touch`
- Remote-safe: no
- Side effects: registers a script callback
- Reversibility: reversible by script reload/stop
- Persistent state: no
- Emitted events: `luau.trigger.touch`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.trigger.on_touch(function(record) end)`
- Failure: callback errors disable only that script

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `trigger.on_leave` (v1)

Register a callback for actors leaving script trigger volumes.

`trigger.on_leave(fn: function) -> none`

- Namespace: `trigger`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> fixed-tick volume poll`
- Permission: `trigger.on_leave`
- Remote-safe: no
- Side effects: registers a script callback
- Reversibility: reversible by script reload/stop
- Persistent state: no
- Emitted events: `luau.trigger.leave`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.trigger.on_leave(function(record) end)`
- Failure: callback errors disable only that script

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `environment.set` (v1)

Set authored map environment overrides through the environment owner.

`environment.set(spec: table {present, fog, fog_color, fog_start, fog_end, fog_density, rain, ambient_color, ambient_intensity, day_night, start_hour, cycle_seconds}) -> boolean`

- Namespace: `environment`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> MapConfigRegistry::environmentMutable + serverBroadcastMapConfigSnapshot`
- Permission: `environment.set`
- Remote-safe: no
- Side effects: changes environment/map config state
- Reversibility: reversible by setting prior authored values
- Persistent state: no
- Emitted events: `luau.environment.set`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.environment.set(spec)`
- Failure: absent fields keep their authored value

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `table {present, fog, fog_color, fog_start, fog_end, fog_density, rain, ambient_color, ambient_intensity, day_night, start_hour, cycle_seconds}` | yes | `` |  |

### `world.set_spawn` (v1)

Store a server-authoritative spawn override.

`world.set_spawn(position: table {x,y,z} | x, y, z) -> boolean`

- Namespace: `world`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> MimitaNet::serverGameOverrides`
- Permission: `world.set_spawn`
- Remote-safe: no
- Side effects: changes server spawn override
- Reversibility: reversible by setting a prior spawn
- Persistent state: no
- Emitted events: `luau.world.spawn`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.world.set_spawn(position)`
- Failure: false when the override cannot be stored

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `position` | `table {x,y,z} | x, y, z` | yes | `` |  |

### `world.return_to_spawn` (v1)

Teleport a player to a safe spawn through the spawn owner.

`world.return_to_spawn(player_id: integer) -> boolean`

- Namespace: `world`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> serverPickSafeSpawn + beginAuthoritativeTeleport`
- Permission: `world.return_to_spawn`
- Remote-safe: no
- Side effects: changes player position
- Reversibility: reversible by movement/teleport
- Persistent state: no
- Emitted events: `luau.world.return_to_spawn`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.world.return_to_spawn(player_id)`
- Failure: false when no safe spawn is available

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |

### `entity.spawn_item` (v1)

Spawn a script-owned world item drop through the RPG drops owner.

`entity.spawn_item(spec: {item_id: string, position|{x,y,z} | player,distance,height, velocity?|{x,y,z}, vx?,vy?,vz?, lifetime_seconds?}) -> instance_id: integer (0 when rejected)`

- Namespace: `entity`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/network/server-rpg-drops.cpp serverRpgSpawnWorldItem (R-LUAU-ITEM-01 drops owner)`
- Permission: `entity.spawn_item`
- Remote-safe: no
- Side effects: creates a world item instance
- Reversibility: reversible by entity.remove_item/item.pickup
- Persistent state: no
- Emitted events: `luau.item.spawned`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.entity.spawn_item(spec)`
- Failure: 0 for invalid item id or the owner drop limit (64)

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `{item_id: string, position|{x,y,z} | player,distance,height, velocity?|{x,y,z}, vx?,vy?,vz?, lifetime_seconds?}` | yes | `` |  |

### `entity.remove_item` (v1)

Remove a world item instance through the RPG drops owner.

`entity.remove_item(instance_id: integer) -> removed: boolean`

- Namespace: `entity`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/network/server-rpg-drops.cpp serverRpgRemoveWorldItem`
- Permission: `entity.remove_item`
- Remote-safe: no
- Side effects: deletes a world item instance
- Reversibility: reversible by entity.spawn_item
- Persistent state: no
- Emitted events: `luau.item.removed`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.entity.remove_item(instance_id)`
- Failure: false when the instance is unknown or already picked up

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `instance_id` | `integer` | yes | `` |  |

### `item.pickup` (v1)

Atomically pick up a world item into a player's profile.

`item.pickup(player_id: integer, instance_id: integer) -> applied: boolean`

- Namespace: `item`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/network/server-rpg-drops.cpp serverRpgPickupWorldItem + RpgProfileStore::addSessionItem`
- Permission: `item.pickup`
- Remote-safe: no
- Side effects: moves an item from world to session profile
- Reversibility: reversible by item.drop
- Persistent state: yes
- Emitted events: `luau.item.pickup`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.item.pickup(player_id, instance_id)`
- Failure: false with luau.item.pickup.rejected (not-found, invalid-player, player-not-active, profile-rejected)

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `instance_id` | `integer` | yes | `` |  |

### `item.drop` (v1)

Atomically drop an owned item from a profile into the world.

`item.drop(player_id: integer, item_id: string, options: {position|{x,y,z}}? = {}) -> instance_id: integer (0 when rejected)`

- Namespace: `item`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/network/server-rpg-drops.cpp serverRpgDropItemEx + RpgProfileStore::removeSessionItem`
- Permission: `item.drop`
- Remote-safe: no
- Side effects: moves an item from session profile to world
- Reversibility: reversible by item.pickup
- Persistent state: yes
- Emitted events: `luau.item.dropped`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.item.drop(player_id, item_id, options)`
- Failure: 0 with luau.item.dropped rejected event fields when the item is not owned or the player is invalid

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `item_id` | `string` | yes | `` |  |
| `options` | `{position|{x,y,z}}` | no | `{}` |  |

### `profile.has_item` (v1)

Read an item count from the server-accepted session profile.

`profile.has_item(player_id: integer, item_id: string) -> count: integer`

- Namespace: `profile`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> RpgProfileStore::sessionProfiles`
- Permission: `profile.has_item`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.profile.has_item(player_id, item_id)`
- Failure: 0 when the profile is not loaded

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `item_id` | `string` | yes | `` |  |

### `profile.items` (v1)

Read the full item count table from a session profile.

`profile.items(player_id: integer) -> table item_id->count or nil`

- Namespace: `profile`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> RpgProfileStore::sessionProfiles`
- Permission: `profile.items`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.profile.items(player_id)`
- Failure: nil when the profile is not loaded

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |

### `player.grant_weapon` (v1)

Grant a weapon runtime to a server player through the weapon owner.

`player.grant_weapon(player_id: integer, weapon_id: string, options: {ammo?: integer, reserve_ammo?: integer}? = {}) -> applied: boolean`

- Namespace: `player`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ServerPlayer.ownedWeaponIds/weaponRuntimes (R-LUAU-WEAPON-01)`
- Permission: `player.grant_weapon`
- Remote-safe: no
- Side effects: adds weapon ownership/runtime state
- Reversibility: reversible by player.unequip_weapon (ownership retained until respawn/store)
- Persistent state: no
- Emitted events: `luau.player.weapon_grant`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.player.grant_weapon(player_id, weapon_id, options)`
- Failure: false with luau.player.weapon_rejected for unknown weapon, weapon-set disallowed, or invalid player

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `weapon_id` | `string` | yes | `` |  |
| `options` | `{ammo?: integer, reserve_ammo?: integer}` | no | `{}` |  |

### `player.equip_weapon` (v1)

Equip a granted weapon for a server player.

`player.equip_weapon(player_id: integer, weapon_id: string) -> applied: boolean`

- Namespace: `player`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ServerPlayer.equippedWeaponId/equippedSlot; native attack owner consumes it`
- Permission: `player.equip_weapon`
- Remote-safe: no
- Side effects: changes equipped weapon slot
- Reversibility: reversible by player.equip_weapon/unequip_weapon
- Persistent state: no
- Emitted events: `luau.player.weapon_equip`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.player.equip_weapon(player_id, weapon_id)`
- Failure: false with luau.player.weapon_rejected when not granted/initialized or weapon-set disallowed

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `weapon_id` | `string` | yes | `` |  |

### `player.unequip_weapon` (v1)

Clear the equipped weapon for a server player.

`player.unequip_weapon(player_id: integer) -> applied: boolean`

- Namespace: `player`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ServerPlayer.equippedWeaponId/equippedSlot`
- Permission: `player.unequip_weapon`
- Remote-safe: no
- Side effects: changes equipped weapon slot
- Reversibility: reversible by player.equip_weapon
- Persistent state: no
- Emitted events: `luau.player.weapon_unequip`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.player.unequip_weapon(player_id)`
- Failure: false for an invalid player

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |

### `player.weapon_state` (v1)

Read a server player's equipped weapon and runtime state.

`player.weapon_state(player_id: integer) -> {equipped, slot, owned[], runtimes{weapon={magazine,reserve,initialized}}} or nil`

- Namespace: `player`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> ServerPlayer weapon fields`
- Permission: `player.weapon_state`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.player.weapon_state(player_id)`
- Failure: nil for an invalid player

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |

### `actor.grab` (v1)

Hold a server actor with a player-owned pin constraint.

`actor.grab(player_id: integer, actor_id: integer, options: {distance?: number, strength?: number}? = {}) -> applied: boolean`

- Namespace: `actor`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp HeldActor server pin (R-LUAU-GRAB-01)`
- Permission: `actor.grab`
- Remote-safe: no
- Side effects: creates a player-actor hold
- Reversibility: reversible by actor.release
- Persistent state: no
- Emitted events: `luau.actor.grabbed`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.actor.grab(player_id, actor_id, options)`
- Failure: false for self-grab, unknown/dead actor, or invalid player

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `actor_id` | `integer` | yes | `` |  |
| `options` | `{distance?: number, strength?: number}` | no | `{}` |  |

### `actor.release` (v1)

Release a held actor, optionally with throw speed.

`actor.release(player_id: integer, options: {throw_speed?: number}? = {}) -> applied: boolean`

- Namespace: `actor`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp HeldActor release`
- Permission: `actor.release`
- Remote-safe: no
- Side effects: removes actor hold and may apply velocity
- Reversibility: reversible by actor.grab (held state not restored)
- Persistent state: no
- Emitted events: `luau.actor.released`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.actor.release(player_id, options)`
- Failure: false when the player holds no actor

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `options` | `{throw_speed?: number}` | no | `{}` |  |

### `actor.throw` (v1)

Throw the actor currently held by a player.

`actor.throw(player_id: integer, speed: number) -> applied: boolean`

- Namespace: `actor`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp HeldActor throw + native movement`
- Permission: `actor.throw`
- Remote-safe: no
- Side effects: releases hold and changes actor movement velocity
- Reversibility: reversible by actor.grab (velocity not restored)
- Persistent state: no
- Emitted events: `luau.actor.thrown`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.actor.throw(player_id, speed)`
- Failure: false when the player holds no actor

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `speed` | `number` | yes | `` |  |

### `wait` (v1)

Yield the current script coroutine for the requested number of seconds.

`wait(seconds: number? = 0.0) -> none`

- Namespace: `root`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `Luau script coroutine scheduler`
- Permission: `wait`
- Remote-safe: no
- Side effects: suspends the calling script coroutine
- Reversibility: nontransactional
- Persistent state: no
- Emitted events: `luau.script.started`
- Example: `wait(0.1)`
- Failure: negative values clamp to one tick

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `seconds` | `number` | no | `0.0` | Seconds to yield; mapped to whole 60 Hz ticks (minimum one tick). |

### `functions.list` (v1)

List callable capabilities visible to the caller, optionally filtered by name, namespace, kind, source path or description.

`functions.list(filter: string?? = nil, options: {remote?: boolean, principal?: string, permissions?: {string}}?? = {}) -> array<capability_descriptor>`

- Namespace: `functions`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `CapabilityRegistry + Luau dispatcher`
- Permission: `functions.read`
- Remote-safe: yes
- Side effects: emits creative.capability.described; no state change
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.described`, `creative.capability.called`, `luau.api.call`
- Example: `local entries = mimita.functions.list("world")`
- Failure: returns empty list when no entry matches; denied event when permission/context fails

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `filter` | `string?` | no | `nil` | Optional case-insensitive substring matched against name, namespace, kind, source, description or permission. |
| `options` | `{remote?: boolean, principal?: string, permissions?: {string}}?` | no | `{}` | Optional principal/remote discovery filter. |

### `functions.describe` (v1)

Describe one callable capability with source, owner, arguments/defaults, permissions, side effects, reversibility, persistence, emitted events, example, contexts and remote-safe flag.

`functions.describe(name: string, options: {remote?: boolean, principal?: string, permissions?: {string}}?? = {}) -> capability_descriptor|nil`

- Namespace: `functions`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `CapabilityRegistry + Luau dispatcher`
- Permission: `functions.read`
- Remote-safe: yes
- Side effects: emits creative.capability.described; no state change
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.described`, `creative.capability.denied`, `creative.capability.called`, `luau.api.call`
- Example: `local info = mimita.functions.describe("world.get_time")`
- Failure: returns nil and emits denial when unknown or not visible to the principal

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `name` | `string` | yes | `` | Capability name exactly as listed by functions.list. |
| `options` | `{remote?: boolean, principal?: string, permissions?: {string}}?` | no | `{}` | Optional principal/remote discovery filter. |

### `functions.call` (v1)

Dispatch a registered Lua capability through the registry after permission/context checks; the target binding still enforces its own manifest.

`functions.call(name: string, ...: any? = nil) -> any`

- Namespace: `functions`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `CapabilityRegistry + Luau dispatcher`
- Permission: `functions.call`
- Remote-safe: no
- Side effects: executes the target capability
- Reversibility: depends on target capability
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `local now = mimita.functions.call("world.get_time")`
- Failure: denied event and no side effect when permission/context/kind fails

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `name` | `string` | yes | `` | Registered Lua capability name to dispatch. |
| `...` | `any` | no | `nil` | Arguments forwarded to the target capability. |

### `vehicle.list` (v1)

List authoritative vehicle handles.

`vehicle.list() -> table`

- Namespace: `vehicle`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `vehicle.list`
- Remote-safe: no
- Side effects: calls the native vehicle AI owner
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.server.spawned`
- Example: `mimita.vehicle.list()`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

### `vehicle.observe` (v1)

Observe vehicle state, controls and controller ownership.

`vehicle.observe(handle: table) -> table`

- Namespace: `vehicle`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `vehicle.observe`
- Remote-safe: no
- Side effects: calls the native vehicle AI owner
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.vehicle.observe(handle)`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `handle` | `table` | yes | `` | VehicleHandle {id, generation} |

### `vehicle.claim_controller` (v1)

Claim exclusive human/bot controller ownership.

`vehicle.claim_controller(handle: table, owner: table) -> bool`

- Namespace: `vehicle`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `vehicle.claim_controller`
- Remote-safe: no
- Side effects: claiming controller ownership
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.controller.claim`, `vehicle.controller.deny`
- Example: `mimita.vehicle.claim_controller(handle, {kind='bot', id=1})`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `handle` | `table` | yes | `` | VehicleHandle {id, generation} |
| `owner` | `table` | yes | `` | ControllerOwner {kind, id} |

### `vehicle.release_controller` (v1)

Release controller ownership for the current owner.

`vehicle.release_controller(handle: table, owner: table) -> bool`

- Namespace: `vehicle`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `vehicle.release_controller`
- Remote-safe: no
- Side effects: releasing controller ownership
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.controller.released`, `vehicle.controller.deny`
- Example: `mimita.vehicle.release_controller(handle, {kind='bot', id=1})`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `handle` | `table` | yes | `` | VehicleHandle {id, generation} |
| `owner` | `table` | yes | `` | ControllerOwner {kind, id} |

### `vehicle.set_controls` (v1)

Submit bot controls through the shared VehicleInput path.

`vehicle.set_controls(handle: table, controls: table) -> bool`

- Namespace: `vehicle`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `vehicle.set_controls`
- Remote-safe: no
- Side effects: writes pending vehicle input for the current bot owner
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.input.applied`, `vehicle.input.blocked`
- Example: `mimita.vehicle.set_controls(handle, {throttle=1})`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `handle` | `table` | yes | `` | VehicleHandle {id, generation} |
| `controls` | `table` | yes | `` | throttle,steer,pitch,yaw,roll,jump,boost,powerslide |

### `vehicle.set_input_gate` (v1)

Close or open the vehicle input gate; closing discards held actions.

`vehicle.set_input_gate(handle: table, frozen: bool) -> bool`

- Namespace: `vehicle`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `vehicle.set_input_gate`
- Remote-safe: no
- Side effects: changes input gate state
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.input.gate_closed`, `vehicle.input.gate_open`
- Example: `mimita.vehicle.set_input_gate(handle, true)`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `handle` | `table` | yes | `` | VehicleHandle {id, generation} |
| `frozen` | `bool` | yes | `` | freeze input gate |

### `vehicle.set_boost_policy` (v1)

Set a temporary boost overlay policy.

`vehicle.set_boost_policy(handle: table, policy: string) -> bool`

- Namespace: `vehicle`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `vehicle.set_boost_policy`
- Remote-safe: no
- Side effects: changes boost overlay state
- Reversibility: normal restores ordinary boost
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.vehicle.set_boost_policy(handle, 'infinite')`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `handle` | `table` | yes | `` | VehicleHandle {id, generation} |
| `policy` | `string` | yes | `` | normal|infinite |

### `vehicle.reset` (v1)

Privileged phase reset: place the vehicle and clear control edges/velocities.

`vehicle.reset(handle: table, pose: table) -> bool`

- Namespace: `vehicle`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `vehicle.reset`
- Remote-safe: no
- Side effects: teleports vehicle and clears velocities/edges
- Reversibility: phase-reset capability
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.reset`
- Example: `mimita.vehicle.reset(handle, {x=0,y=0,z=0.35})`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `handle` | `table` | yes | `` | VehicleHandle {id, generation} |
| `pose` | `table` | yes | `` | x,y,z,pitch,yaw,roll |

### `vehicle.spawn` (v1)

Spawn an authoritative vehicle.

`vehicle.spawn(spec: table) -> table`

- Namespace: `vehicle`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `vehicle.spawn`
- Remote-safe: no
- Side effects: creates an authoritative vehicle entity
- Reversibility: reversible via vehicle.despawn
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.spawned`
- Example: `mimita.vehicle.spawn({template='octane_rl'})`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `table` | yes | `` | template, position, yaw, team, driver_actor_id |

### `vehicle.despawn` (v1)

Despawn an authoritative vehicle.

`vehicle.despawn(handle: table) -> bool`

- Namespace: `vehicle`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `vehicle.despawn`
- Remote-safe: no
- Side effects: removes vehicle entity
- Reversibility: reversible via vehicle.spawn
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.despawned`
- Example: `mimita.vehicle.despawn(handle)`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `handle` | `table` | yes | `` | VehicleHandle {id, generation} |

### `vehicle.pads` (v1)

Observe authored boost pads with authoritative active/cooldown state.

`vehicle.pads() -> table`

- Namespace: `vehicle`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `vehicle.pads`
- Remote-safe: no
- Side effects: calls the native vehicle AI owner
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.vehicle.pads()`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

### `ball.observe` (v1)

Observe arena ball pose and velocity.

`ball.observe() -> table`

- Namespace: `ball`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `ball.observe`
- Remote-safe: no
- Side effects: calls the native vehicle AI owner
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.ball.observe()`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

### `ball.reset` (v1)

Reset the arena ball to a pose with zero velocity.

`ball.reset(pose: table) -> bool`

- Namespace: `ball`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `ball.reset`
- Remote-safe: no
- Side effects: teleports ball and zeros velocity
- Reversibility: phase-reset capability
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `ball.reset`
- Example: `mimita.ball.reset({x=0,y=0,z=0.95})`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `pose` | `table` | yes | `` | ball position |

### `team.set` (v1)

Assign an actor or vehicle to a team.

`team.set(target: any, team: string) -> bool`

- Namespace: `team`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `team.set`
- Remote-safe: no
- Side effects: changes team membership
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.match.roster_changed`
- Example: `mimita.team.set(handle, 'blue')`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `target` | `any` | yes | `` | actor id or vehicle handle |
| `team` | `string` | yes | `` | blue|orange|spectator |

### `team.roster` (v1)

Read the current blue/orange/spectator roster.

`team.roster() -> table`

- Namespace: `team`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `team.roster`
- Remote-safe: no
- Side effects: calls the native vehicle AI owner
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.team.roster()`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

### `score.get` (v1)

Read authoritative blue/orange scores.

`score.get() -> table`

- Namespace: `score`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `score.get`
- Remote-safe: no
- Side effects: calls the native vehicle AI owner
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.score.get()`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

### `score.set` (v1)

Set authoritative team scores.

`score.set(blue: integer, orange: integer) -> bool`

- Namespace: `score`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `score.set`
- Remote-safe: no
- Side effects: changes replicated match score
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.score.set`
- Example: `mimita.score.set(0, 0)`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `blue` | `integer` | yes | `` | blue score |
| `orange` | `integer` | yes | `` | orange score |

### `mode.commit` (v1)

Transactional generic mode state commit and event publication.

`mode.commit(revision: integer, state: table, events: table) -> bool`

- Namespace: `mode`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `mode.commit`
- Remote-safe: no
- Side effects: writes replicated mode state and emits events atomically
- Reversibility: reversibility depends on owner
- Persistent state: yes
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.mode.commit(rev, state, events)`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `revision` | `integer` | yes | `` | current mode revision |
| `state` | `table` | yes | `` | JSON-compatible mode state <=16 KiB |
| `events` | `table` | yes | `` | up to 32 {type, fields} entries |

### `mode.read` (v1)

Read the last committed mode state, revision and fault.

`mode.read() -> table`

- Namespace: `mode`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `mode.read`
- Remote-safe: no
- Side effects: calls the native vehicle AI owner
- Reversibility: reversibility depends on owner
- Persistent state: yes
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.mode.read()`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

### `ai.load_model` (v1)

Load and verify a pinned model once; returns a shared model handle.

`ai.load_model(manifest_id: string) -> integer`

- Namespace: `ai`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `ai.load_model`
- Remote-safe: no
- Side effects: loads immutable model session
- Reversibility: process-lifetime cached model
- Persistent state: yes
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.ai.model_loaded`
- Example: `mimita.ai.load_model('whiskers_v5')`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `manifest_id` | `string` | yes | `` | manifest id such as whiskers_v5 |

### `ai.create_session` (v1)

Create an independent inference session handle.

`ai.create_session(model: integer, shape: table?) -> integer`

- Namespace: `ai`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `ai.create_session`
- Remote-safe: no
- Side effects: allocates session state
- Reversibility: reversible via ai.destroy
- Persistent state: yes
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.ai.create_session(model, {'batch', 462})`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `model` | `integer` | yes | `` | model handle |
| `shape` | `table` | no | `` | [batch, input_dim] |

### `ai.infer` (v1)

Queue asynchronous inference and return a job handle.

`ai.infer(session: integer, tensor: table) -> integer`

- Namespace: `ai`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `ai.infer`
- Remote-safe: no
- Side effects: enqueues background inference job
- Reversibility: results discarded when stale
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.ai.inference`
- Example: `mimita.ai.infer(session, tensor)`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `session` | `integer` | yes | `` | session handle |
| `tensor` | `table` | yes | `` | float32 tensor array |

### `ai.poll` (v1)

Poll a non-blocking inference job for pending/ready/failed status.

`ai.poll(job: integer) -> table`

- Namespace: `ai`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `ai.poll`
- Remote-safe: no
- Side effects: calls the native vehicle AI owner
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.ai.poll(job)`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `job` | `integer` | yes | `` | job handle |

### `ai.run_for_test` (v1)

Synchronous inference test surface (not for authoritative scheduling).

`ai.run_for_test(session: integer, tensor: table) -> table`

- Namespace: `ai`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `ai.run_for_test`
- Remote-safe: no
- Side effects: runs inference synchronously for tests
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.ai.inference`
- Example: `mimita.ai.run_for_test(session, tensor)`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `session` | `integer` | yes | `` | session handle |
| `tensor` | `table` | yes | `` | float32 tensor array |

### `ai.destroy` (v1)

Destroy an inference session handle.

`ai.destroy(session: integer) -> bool`

- Namespace: `ai`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `ai.destroy`
- Remote-safe: no
- Side effects: frees session state
- Reversibility: recreatable via ai.create_session
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.ai.destroy(session)`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `session` | `integer` | yes | `` | session handle |

### `ui.announce` (v1)

Publish a bounded HUD announcement event and return its event id.

`ui.announce(text: string, seconds: number? = 2.0) -> integer`

- Namespace: `ui`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `ui.announce`
- Remote-safe: no
- Side effects: queues HUD announcement transport event
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`, `vehicle.ui.announce`
- Example: `mimita.ui.announce('GOAL!', 2)`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `text` | `string` | yes | `` | announcement text |
| `seconds` | `number` | no | `2.0` | display seconds |

### `vehicle.bot_config` (v1)

Read server-authoritative configured bot counts and models per team plus legacy auto-bot state.

`vehicle.bot_config() -> table`

- Namespace: `vehicle`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/vehicles/vehicle-script-capabilities.cpp`
- Permission: `vehicle.bot_config`
- Remote-safe: no
- Side effects: calls the native vehicle AI owner
- Reversibility: reversibility depends on owner
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.vehicle.bot_config()`
- Failure: returns nil/false with no side effect; emits a rejection event where defined

### `gui.begin` (v1)

Begin a Lua app frame for the active app and clear the previous widget list.

`gui.begin() -> app: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.begin`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.gui.begin({ app = "editor-panel" })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.window` (v1)

Declare a draggable/resizable Lua app window rendered by the native UI system.

`gui.window() -> state: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.window`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.window.moved`, `gui.window.resized`
- Example: `mimita.gui.window({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.panel` (v1)

Declare a Lua app panel drawn through uiDrawRect/uiDrawRectOutline.

`gui.panel() -> state: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.panel`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.gui.panel({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.label` (v1)

Declare a Lua app text label drawn through uiDrawText.

`gui.label() -> state: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.label`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.gui.label({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.button` (v1)

Declare a Lua app button using the native uiButton hit test/render path.

`gui.button() -> state: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.button`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.button.clicked`, `gui.widget.hover`, `gui.widget.focus`
- Example: `mimita.gui.button({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.checkbox` (v1)

Declare a Lua app checkbox using the native uiCheckbox widget.

`gui.checkbox() -> state: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.checkbox`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.checkbox.toggled`
- Example: `mimita.gui.checkbox({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.slider` (v1)

Declare a Lua app slider using the native uiSlider widget.

`gui.slider() -> state: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.slider`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.slider.changed`
- Example: `mimita.gui.slider({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.text_input` (v1)

Declare a Lua app text input using the native uiTextInputRender focus/input owner.

`gui.text_input() -> state: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.text_input`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.gui.text_input({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.draw_rect` (v1)

Declare a Lua app filled rectangle drawn through uiDrawRect.

`gui.draw_rect() -> state: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.draw_rect`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.gui.draw_rect({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.draw_text` (v1)

Declare a Lua app text draw through uiDrawText.

`gui.draw_text() -> state: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.draw_text`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.gui.draw_text({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.scroll_begin` (v1)

Begin a clipped scroll region using the native uiBeginScrollArea owner.

`gui.scroll_begin() -> state: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.scroll_begin`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.scroll.changed`
- Example: `mimita.gui.scroll_begin({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.scroll_end` (v1)

End the active native scroll region.

`gui.scroll_end() -> none`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.scroll_end`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.scroll.changed`
- Example: `mimita.gui.scroll_end({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.clip_begin` (v1)

Begin a scissor clip region for subsequent Lua app widgets.

`gui.clip_begin() -> none`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.clip_begin`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.gui.clip_begin({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.clip_end` (v1)

End the active scissor clip region.

`gui.clip_end() -> none`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.clip_end`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.gui.clip_end({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.drop_target` (v1)

Register a drop-target rectangle for file drop hit testing.

`gui.drop_target() -> state: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.drop_target`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.drop.received`, `gui.drop.accepted`
- Example: `mimita.gui.drop_target({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.set_focus` (v1)

Move app keyboard focus to one widget id.

`gui.set_focus() -> boolean`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.set_focus`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.gui.set_focus({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.screen_size` (v1)

Return the 1920x1080 design coordinate surface size.

`gui.screen_size() -> width: number, height: number`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.screen_size`
- Remote-safe: no
- Side effects: updates Lua app widget display list / native UI state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.gui.screen_size({ id = "w1", x = 10, y = 10, w = 120, h = 32 })`
- Failure: returns nil/false and emits denial events when not granted

### `gui.image` (v1)

Declare a Lua app image widget drawn through uiDrawImage (path/image/source plus optional reload=true for async preview frames).

`gui.image() -> state: table`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.image`
- Remote-safe: no
- Side effects: updates Lua app widget display list / loads image texture
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.gui.image({ id = "preview", x = 464, y = 200, w = 640, h = 360, path = "previews/frame.png", reload = true })`
- Failure: returns ok=false with error/reason and emits denial events when not granted

### `gui.on_drop` (v1)

Register a callback invoked with dropped project/file paths and target id.

`gui.on_drop() -> none`

- Namespace: `gui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `gui.on_drop`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.drop.received`, `gui.drop.accepted`
- Example: `mimita.gui.on_drop(function(ev) end)`
- Failure: returns nil/false and emits denial events when not granted

### `app.register` (v1)

Register a named Lua app/window and its default navigation metadata.

`app.register() -> boolean`

- Namespace: `app`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `app.register`
- Remote-safe: no
- Side effects: emits luau.app.registered
- Reversibility: reversible
- Persistent state: yes
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.app.registered`
- Example: `mimita.app.register({ id = "editor-panel", title = "Panel", width = 640, height = 490 })`
- Failure: returns nil/false and emits denial events when not granted

### `app.navigate` (v1)

Switch the active screen of a registered Lua app.

`app.navigate() -> boolean`

- Namespace: `app`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `app.navigate`
- Remote-safe: no
- Side effects: emits luau.app.navigated
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.app.navigated`
- Example: `mimita.app.navigate("editor-panel")`
- Failure: returns nil/false and emits denial events when not granted

### `app.current` (v1)

Return metadata for the currently active Lua app.

`app.current() -> app: table`

- Namespace: `app`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `app.current`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.app.current()`
- Failure: returns nil/false and emits denial events when not granted

### `app.list` (v1)

Return registered Lua app ids for this script.

`app.list() -> array<string>`

- Namespace: `app`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `app.list`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.app.list()`
- Failure: returns nil/false and emits denial events when not granted

### `app.time` (v1)

Return the editor/client presentation clock in seconds.

`app.time() -> seconds: number`

- Namespace: `app`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `app.time`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.app.time()`
- Failure: returns nil/false and emits denial events when not granted

### `state.get` (v1)

Read one value from the script persistent state table restored across hot reload.

`state.get() -> any`

- Namespace: `state`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `state.get`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.state.get("clicks", 0)`
- Failure: returns nil/false and emits denial events when not granted

### `state.set` (v1)

Write one value into the script persistent state table preserved across hot reload.

`state.set() -> boolean`

- Namespace: `state`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `state.set`
- Remote-safe: no
- Side effects: updates persistent script state table
- Reversibility: reversible
- Persistent state: yes
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.script.state.preserved`, `luau.script.state.migrated`
- Example: `mimita.state.set("clicks", 1)`
- Failure: returns nil/false and emits denial events when not granted

### `state.all` (v1)

Return a copy of the script persistent state table.

`state.all() -> table`

- Namespace: `state`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `state.all`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.state.all()`
- Failure: returns nil/false and emits denial events when not granted

### `state.clear` (v1)

Clear every key from the script persistent state table.

`state.clear() -> boolean`

- Namespace: `state`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `state.clear`
- Remote-safe: no
- Side effects: clears persistent script state table
- Reversibility: reversible
- Persistent state: yes
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.script.state.discarded`
- Example: `mimita.state.clear()`
- Failure: returns nil/false and emits denial events when not granted

### `state.schema` (v1)

Return the script declared @state_schema version.

`state.schema() -> integer`

- Namespace: `state`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `state.schema`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.state.schema()`
- Failure: returns nil/false and emits denial events when not granted

### `input.cursor` (v1)

Return normalized cursor position, design coordinates and pressed state.

`input.cursor() -> cursor: table`

- Namespace: `input`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `input.cursor`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.input.cursor()`
- Failure: returns nil/false and emits denial events when not granted

### `input.key_down` (v1)

Return whether a named keyboard key is currently held.

`input.key_down() -> boolean`

- Namespace: `input`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `input.key_down`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.input.key_down("space")`
- Failure: returns nil/false and emits denial events when not granted

### `input.key_pressed` (v1)

Return whether a named keyboard key transitioned down this frame.

`input.key_pressed() -> boolean`

- Namespace: `input`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `input.key_pressed`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.input.key_pressed("space")`
- Failure: returns nil/false and emits denial events when not granted

### `input.mouse_down` (v1)

Return whether a mouse button is currently held.

`input.mouse_down() -> boolean`

- Namespace: `input`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `input.mouse_down`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.input.mouse_down(0)`
- Failure: returns nil/false and emits denial events when not granted

### `window.info` (v1)

Return native host window size, framebuffer, focus, iconified and cursor mode state.

`window.info() -> info: table`

- Namespace: `window`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `window.info`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.window.info()`
- Failure: returns nil/false and emits denial events when not granted

### `window.set_cursor_mode` (v1)

Set the native host cursor mode (0 normal, 1 hidden, 2 disabled).

`window.set_cursor_mode() -> boolean`

- Namespace: `window`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `window.set_cursor_mode`
- Remote-safe: no
- Side effects: changes host cursor mode and emits gui.window.cursor_mode
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.window.cursor_mode`
- Example: `mimita.window.set_cursor_mode(0)`
- Failure: returns nil/false and emits denial events when not granted

### `clipboard.get` (v1)

Read bounded text from the host clipboard.

`clipboard.get() -> string`

- Namespace: `clipboard`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `clipboard.get`
- Remote-safe: no
- Side effects: reads host clipboard and emits gui.clipboard.get
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.clipboard.get`
- Example: `mimita.clipboard.get()`
- Failure: returns nil/false and emits denial events when not granted

### `clipboard.set` (v1)

Write bounded text to the host clipboard.

`clipboard.set() -> boolean`

- Namespace: `clipboard`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `clipboard.set`
- Remote-safe: no
- Side effects: writes host clipboard and emits gui.clipboard.set
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `gui.clipboard.set`
- Example: `mimita.clipboard.set("text")`
- Failure: returns nil/false and emits denial events when not granted

### `notification.show` (v1)

Push a user-visible in-game notification through NotificationSystem.

`notification.show() -> notification_id: integer`

- Namespace: `notification`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `notification.show`
- Remote-safe: no
- Side effects: pushes notification and emits notification.shown
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `notification.shown`
- Example: `mimita.notification.show({ title = "Lua", message = "hello" })`
- Failure: returns nil/false and emits denial events when not granted

### `project.file_list` (v1)

List project-scoped files under the active project working directory.

`project.file_list() -> array<string>`

- Namespace: `project`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `project.file_list`
- Remote-safe: no
- Side effects: reads project working directory only
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.project.file_list("scripts/")`
- Failure: returns nil/false and emits denial events when not granted

### `project.file_read` (v1)

Read a bounded text file inside the active project working directory.

`project.file_read() -> string`

- Namespace: `project`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `project.file_read`
- Remote-safe: no
- Side effects: reads one project-scoped file only
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.project.file_read("scripts/main.luau")`
- Failure: returns nil/false and emits denial events when not granted

### `project.file_write` (v1)

Write a bounded text file inside the active project working directory.

`project.file_write() -> boolean`

- Namespace: `project`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `project.file_write`
- Remote-safe: no
- Side effects: writes project-scoped file and emits luau.project.file_written
- Reversibility: reversible
- Persistent state: yes
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.project.file_written`
- Example: `mimita.project.file_write("notes.txt", "hello")`
- Failure: returns nil/false and emits denial events when not granted

### `file_dialog.open` (v1)

Resolve a project-scoped open-file selection, using the native dialog when no path is supplied.

`file_dialog.open() -> result: table`

- Namespace: `file_dialog`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `file_dialog.open`
- Remote-safe: no
- Side effects: may open native file dialog and emits file_dialog.selected/rejected
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `file_dialog.selected`, `file_dialog.rejected`
- Example: `mimita.file_dialog.open({ path = "scripts/main.luau" })`
- Failure: returns nil/false and emits denial events when not granted

### `file_dialog.save` (v1)

Resolve a project-scoped save-file selection, using the native dialog when no path is supplied.

`file_dialog.save() -> result: table`

- Namespace: `file_dialog`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `file_dialog.save`
- Remote-safe: no
- Side effects: may open native file dialog and emits file_dialog.selected/rejected
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `file_dialog.selected`, `file_dialog.rejected`
- Example: `mimita.file_dialog.save({ path = "notes.txt" })`
- Failure: returns nil/false and emits denial events when not granted

### `job.start` (v1)

Start a generation-leased background job and return its job id.

`job.start() -> job_id: integer`

- Namespace: `job`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `job.start`
- Remote-safe: no
- Side effects: queues background work and emits luau.job.started
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.job.started`, `luau.job.completed`, `luau.job.cancelled`
- Example: `mimita.job.start({ kind = "hash", payload = { x = 1 } })`
- Failure: returns nil/false and emits denial events when not granted

### `job.poll` (v1)

Poll a background job state and completed result for this VM generation.

`job.poll() -> job: table`

- Namespace: `job`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `job.poll`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.job.poll(job_id)`
- Failure: returns nil/false and emits denial events when not granted

### `job.cancel` (v1)

Cancel a pending background job and forbid its completion callback.

`job.cancel() -> boolean`

- Namespace: `job`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `job.cancel`
- Remote-safe: no
- Side effects: cancels job and emits luau.job.cancelled
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.job.cancelled`
- Example: `mimita.job.cancel(job_id)`
- Failure: returns nil/false and emits denial events when not granted

### `job.on_complete` (v1)

Register a callback invoked on the script tick when a job completes for the live VM generation.

`job.on_complete() -> none`

- Namespace: `job`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `job.on_complete`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.job.completed`, `luau.job.cancelled`
- Example: `mimita.job.on_complete(function(ev) end)`
- Failure: returns nil/false and emits denial events when not granted

### `video.project_state` (v1)

Read a bounded VideoProjectStore project document/revision/hash snapshot.

`video.project_state() -> state: table`

- Namespace: `video`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `video.project_state`
- Remote-safe: no
- Side effects: reads video project store and emits luau.video.project_state
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.video.project_state`
- Example: `mimita.video.project_state("video_demo")`
- Failure: returns nil/false and emits denial events when not granted

### `video.queue_open` (v1)

Queue a VideoProjectStore open operation through the existing video owner.

`video.queue_open() -> job_id: string`

- Namespace: `video`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `video.queue_open`
- Remote-safe: no
- Side effects: queues video project open and emits luau.video.queue_open
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.video.queue_open`
- Example: `mimita.video.queue_open("video_demo")`
- Failure: returns nil/false and emits denial events when not granted

### `video.preview` (v1)

Scrub/play/pause the C07 video project timeline and map it through C04 seekTimeline with C04 camera FOV evaluation and C08 WAV preview transport. Supports async action=frame real 3D inline preview requests via the C06/C09 frame provider and action=recorded_camera to initialize authored cameras from the recorded view.

`video.preview() -> preview_state: table`

- Namespace: `video`
- Kind: lua
- Context: editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> C04/C08/C09 owners`
- Permission: `video.preview`
- Remote-safe: no
- Side effects: emits video_editor.preview.* events and updates preview audio/camera evaluation
- Reversibility: read-only preview state; no durable project mutation
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `video_editor.preview.scrubbed`, `video_editor.preview.played`, `video_editor.preview.paused`, `video_editor.preview.stopped`, `video_editor.preview.failed`, `creative.keyframe.evaluated`, `audio_editor.transport.started`, `audio_editor.transport.seeked`, `audio_editor.transport.stopped`, `video_editor.preview.frame_requested`, `video_editor.preview.frame_ready`, `video_editor.preview.frame_failed`, `video_editor.preview.recorded_camera`
- Example: `mimita.video.preview({ action = "seek", project_id = "video-demo", timeline_us = 2000000, fps = 60 })`
- Failure: returns ok=false with error/reason and emits denial events when not granted

### `video.media` (v1)

C07 media browser and picker: list schema-v2 replay recordings with duration/creation/size/categories, inspect a path, or open native dialogs for replay recordings, WAV music, and export destination.

`video.media() -> state: table`

- Namespace: `video`
- Kind: lua
- Context: editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `video.media`
- Remote-safe: no
- Side effects: reads replay recordings metadata, opens native file dialogs, or emits media list/picked events
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `video_editor.media.recordings.listed`, `video_editor.media.picked`
- Example: `mimita.video.media({ action = "list_recordings" })`
- Failure: returns ok=false with error/reason and emits denial events when not granted

### `video.editor` (v1)

Explicit C07 video editor actions: save marker, reload the durable C01 project from disk, close the editor session, and emit bounded video_editor camera-keyframe/edit-rejected owner events. Includes C08 audio waveform generation, sync verification, and bounded audio UI events. Supports bounded editor UI events for timeline split/zoom/scroll, M marker and Ctrl+S save shortcuts, export settings, and export cancellation.

`video.editor() -> editor_result: table`

- Namespace: `video`
- Kind: lua
- Context: editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> C04/C08/C09 owners`
- Permission: `video.editor`
- Remote-safe: no
- Side effects: saves/reloads the C01 project, emits video_editor.* events, or requests menu exit
- Reversibility: save/reopen are durable; rejected edits are refused before state change
- Persistent state: yes
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `video_editor.project.saved`, `video_editor.edit.rejected`, `video_editor.camera.keyframed`, `video_editor.app.close_requested`, `creative.project.opened`, `video_editor.audio.waveform.rendered`, `video_editor.audio.drag.committed`, `video_editor.audio.trim.committed`, `video_editor.audio.split.committed`, `video_editor.audio.volume.changed`, `video_editor.audio.fade.changed`, `video_editor.audio.keyframe.changed`, `video_editor.audio.tempo.changed`, `video_editor.audio.lyric.added`, `video_editor.audio.snap.changed`, `video_editor.audio.audition`, `video_editor.audio.picker.opened`, `video_editor.audio.file.imported`, `video_editor.timeline.split`, `video_editor.timeline.zoom`, `video_editor.timeline.scroll`, `video_editor.marker.shortcut`, `video_editor.save.shortcut`, `video_editor.export.settings.changed`, `video_editor.export.cancel_requested`
- Example: `mimita.video.editor({ action = "save", project_id = "video-demo" })`
- Failure: returns ok=false with error/reason and emits denial events when not granted

### `video.export` (v1)

Start/query/cancel a C09 background composition export, render a C09 preview frame, or open the validated export output file/folder.

`video.export() -> export_result: table`

- Namespace: `video`
- Kind: lua
- Context: editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> C04/C08/C09 owners`
- Permission: `video.export`
- Remote-safe: no
- Side effects: starts a validated background C09 video export job, writes preview/export artifacts, or opens the output in the shell
- Reversibility: nontransactional artifact; export can be cancelled while active
- Persistent state: yes
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `creative.render.started`, `creative.render.progressed`, `creative.render.validated`, `creative.render.completed`, `creative.render.failed`, `creative.render.preview`, `video_editor.export.validated`, `video_editor.export.failed`, `video_editor.export.invalid`, `video_editor.export.notification.shown`, `video_editor.export.open_requested`
- Example: `mimita.video.export({ action = "start", project_id = "video-demo", width = 1920, height = 1080, fps = "60" })`
- Failure: returns ok=false with error/reason and emits denial events when not granted

### `render.postfx` (v1)

Set validated PostFX parameters for a Lua-authored simple visual effect.

`render.postfx() -> boolean`

- Namespace: `render`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `render.postfx`
- Remote-safe: no
- Side effects: updates live PostFX config and emits luau.client.presentation
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `luau.client.presentation`
- Example: `mimita.render.postfx({ brightness = 1.05, vignette = 0.2 })`
- Failure: returns nil/false and emits denial events when not granted

### `creative.create_project` (v1)

Create a C01 creative-kernel project with the shared operation envelope.

`creative.create_project() -> result: table`

- Namespace: `creative`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `creative.create_project`
- Remote-safe: no
- Side effects: creates durable creative project via CreativeKernel
- Reversibility: reversible
- Persistent state: yes
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.creative.create_project({ project_id = "demo", kind = "video", owner = "local" })`
- Failure: returns nil/false and emits denial events when not granted

### `creative.open_project` (v1)

Open a C01 creative-kernel project branch with the shared operation envelope.

`creative.open_project() -> result: table`

- Namespace: `creative`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `creative.open_project`
- Remote-safe: no
- Side effects: opens creative project via CreativeKernel
- Reversibility: reversible
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.creative.open_project("demo")`
- Failure: returns nil/false and emits denial events when not granted

### `creative.submit` (v1)

Submit a C01 creative-kernel operation (validate/authorize/apply/journal) for GUI or Lua actions.

`creative.submit() -> result: table`

- Namespace: `creative`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `creative.submit`
- Remote-safe: no
- Side effects: mutates creative project through the same operation pipeline as console/Lua/AI
- Reversibility: reversible
- Persistent state: yes
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.creative.submit({ project_id = "demo", operation_type = "set", operation_id = "op1", author = "local", target_object_id = "obj", target_property = "value", args = { value = 1 } })`
- Failure: returns nil/false and emits denial events when not granted

### `creative.query` (v1)

Query C01 creative-kernel project state, revision, hash and history.

`creative.query() -> query: table`

- Namespace: `creative`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `creative.query`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.creative.query({ project_id = "demo" })`
- Failure: returns nil/false and emits denial events when not granted

### `creative.undo` (v1)

Undo one author-scoped C01 creative-kernel operation.

`creative.undo() -> result: table`

- Namespace: `creative`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `creative.undo`
- Remote-safe: no
- Side effects: mutates creative project via undo
- Reversibility: reversible
- Persistent state: yes
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.creative.undo({ project_id = "demo", author = "local" })`
- Failure: returns nil/false and emits denial events when not granted

### `creative.redo` (v1)

Redo one author-scoped C01 creative-kernel operation.

`creative.redo() -> result: table`

- Namespace: `creative`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `creative.redo`
- Remote-safe: no
- Side effects: mutates creative project via redo
- Reversibility: reversible
- Persistent state: yes
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.creative.redo({ project_id = "demo", author = "local" })`
- Failure: returns nil/false and emits denial events when not granted

### `app.now_ms` (v1)

Return a monotonic process-relative millisecond timestamp for unique Lua app operation ids.

`app.now_ms() -> milliseconds: number`

- Namespace: `app`
- Kind: lua
- Context: server+client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp`
- Permission: `app.now_ms`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.app.now_ms()`
- Failure: returns nil/false and emits denial events when not granted

### `world.set_labels` (v1)

Publish generic presentation-only world-space label definitions attached to entities; native clients resolve attachment and project/render them through the shared nameplate text path. No gameplay authority.

`world.set_labels(labels: array<table{id, entity_kind?, entity_id, chassis_network_id?, text, color?, outline?, height_m?, font_scale_near?, font_scale_far?, max_distance_m?, hide_for_actor_id?, visible?, tag?}>) -> ok: boolean, err?: string`

- Namespace: `world`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/gui/hud/world-labels.cpp`
- Permission: `world.set_labels`
- Remote-safe: no
- Side effects: updates replicated presentation label definitions; emits world.labels.registry_updated
- Reversibility: reversible: publish a new label list or empty list
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`, `world.labels.registry_updated`, `world.labels.rejected`
- Example: `mimita.world.set_labels({{id='vehicle:2', entity_kind='vehicle', entity_id=2, text='Whiskers 1', color={1,0.2,0.2,1}, outline=true}}) `
- Failure: returns false and an error string; previous label registry is unchanged; emits world.labels.rejected

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `labels` | `array<table{id, entity_kind?, entity_id, chassis_network_id?, text, color?, outline?, height_m?, font_scale_near?, font_scale_far?, max_distance_m?, hide_for_actor_id?, visible?, tag?}>` | yes | `` | Generic presentation-only world-space label definitions |

### `ui.get_typography` (v1)

Read effective typography: text_scale, dpi_scale, font_family, role pixel sizes and minimum_readable_size.

`ui.get_typography() -> table`

- Namespace: `ui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/gui/ui-typography.cpp -> UiTypography; src/luau/luau-script-host.cpp -> mimita.ui`
- Permission: `ui.get_typography`
- Remote-safe: no
- Side effects: none
- Reversibility: none
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`, `creative.capability.denied`
- Example: `mimita.ui.get_typography()`
- Failure: returns nil and emits denial events when not granted or invalid

### `ui.set_typography` (v1)

Set independent typography overrides live and persist them in the runtime profile.

`ui.set_typography(options: table) -> text_scale: number|nil`

- Namespace: `ui`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/gui/ui-typography.cpp -> UiTypography; src/luau/luau-script-host.cpp -> mimita.ui`
- Permission: `ui.set_typography`
- Remote-safe: no
- Side effects: updates typography immediately; writes profile gui/typography.json
- Reversibility: reversible via ui.set_typography
- Persistent state: yes
- Emitted events: `luau.api.call`, `creative.capability.called`, `creative.capability.denied`, `ui.typography.changed`
- Example: `mimita.ui.set_typography({text_scale=1.25, body_size=22})`
- Failure: returns nil and emits denial events when not granted or invalid

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `options` | `table` | yes | `` | text_scale, body_size, label_size, button_size, heading_size, small_text_size, font_family |

### `motion.set_policy` (v1)

Validate and activate one shared Luau-authored movement, camera FOV and animation composition policy for the current creation. The server publishes the validated revision for client prediction, camera presentation and pose evaluation; invalid policies retain the last valid revision.

`motion.set_policy(spec: table {movement?, camera?, animation?}) -> integer policy revision, 0 when rejected`

- Namespace: `motion`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/motion/motion-policy.cpp; movement kernel, camera and Player::updateProceduralAnimation consume the replicated revision`
- Permission: `motion.set_policy`
- Remote-safe: no
- Side effects: updates the active policy revision, replays the validated snapshot to clients, and emits bounded motion/camera/animation evidence
- Reversibility: reversible via motion.clear_policy, script reload, despawn or mode exit
- Persistent state: no
- Emitted events: `motion.policy.activated`, `motion.policy.rejected`, `motion.policy.cleared`, `motion.movement.sample`, `camera.policy.applied`, `camera.policy.restored`, `anim.script.activated`, `anim.script.pose_applied`, `anim.script.rejected`, `luau.motion.policy_set`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.motion.set_policy({movement={mode='source',ground_speed=6.5,ground_acceleration=7,friction=6,air_acceleration=1.2,jump_velocity=7.5,gravity=-20},camera={base_fov=95},animation={procedural={enabled=true,neutral={torso={rotation={0,0,0}}},look={torso={pitch_weight=0.5,pitch_limit_deg=40,smoothing_seconds=0.15}},foot_ik={enabled=true},ragdoll={enabled=true}}}})`
- Failure: returns 0, emits motion.policy.rejected (and anim.script.rejected for animation errors) with retained revision/hash

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `table {movement?, camera?, animation?}` | yes | `` | Validated mode-scoped motion policy. movement: mode (mimita|accel|source|smash), ground_speed/air_speed/crouch_speed in m/s, ground_acceleration, ground_deceleration, friction, stopspeed, air_acceleration, air_max_wishspeed, air_control (0..1), air_speed_gain_multiplier, jump_velocity, gravity, max_fall_speed, jump_buffer_time/coyote_time in seconds, max_air_jumps, air_strafing, auto_bhop, dash/down_dash/freeze gates. camera: base_fov degrees 30..130, aim_fov_scale 0.05..1, aim_transition_seconds/transition_seconds seconds 0..2, aim_input right_mouse|none, easing. animation: default_blend_seconds, states keyed idle/walk/run/strafe_left/strafe_right/crouch/crouch_walk/jump/fall/land/dead with clip/speed/blend_seconds, layers with clip, canonical parts mask, actor coordinate space, weight 0..1, blend_seconds, phase_offset_ticks, speed; procedural: enabled, neutral per-part rotation/translation/scale, look per-part pitch_weight/yaw_weight/limits/smoothing_seconds for torso/head/arms, foot_ik step_distance_m/lift_height_m/step_seconds/max_reach_m/ground_offset_m/max_step_height_m/response_seconds/max_hip_angle_deg, ragdoll enabled/mode hybrid. |

### `motion.clear_policy` (v1)

Clear the active Luau motion/camera/animation policy and restore the legacy movement, camera FOV and animation defaults.

`motion.clear_policy() -> boolean`

- Namespace: `motion`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/motion/motion-policy.cpp`
- Permission: `motion.clear_policy`
- Remote-safe: no
- Side effects: clears the active policy and broadcasts a cleared revision
- Reversibility: reversible via motion.set_policy
- Persistent state: no
- Emitted events: `motion.policy.cleared`, `camera.policy.restored`, `anim.script.cleared`, `luau.motion.policy_cleared`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.motion.clear_policy()`
- Failure: false when no active policy exists

### `animation.claim` (v1)

Claim one live player or NPC for Luau animation ownership. Full ownership suppresses legacy clips, weapon poses, AimBody, root offsets, death rotation and ragdoll; partial ownership lists parts and legacy supplies only unowned nodes. A replacement script retains the last valid final pose until its first valid pose; unclaimed actors use legacy fallback.

`animation.claim(actor_id: integer, options: table {neutral?, parts?}?) -> integer revision, 0 when rejected`

- Namespace: `animation`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/entities/player-animation.cpp (LuauAnim)`
- Permission: `animation.claim`
- Remote-safe: no
- Side effects: activates a full-ownership revision and emits anim.script.activated when the revision changes
- Reversibility: reloaded or removed script retains the last valid final pose until replacement or explicit release
- Persistent state: no
- Emitted events: `anim.script.activated`, `luau.animation.claim_rejected`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.animation.claim(actor_id, {neutral={leftArm={rotation={0,0,0}}}})`
- Failure: returns 0 and emits luau.animation.claim_rejected; previous ownership and pose remain

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` | Live player or NPC actor id. |
| `options` | `table {neutral?, parts?}` | no | `` | Optional neutral pose keyed by stable rig node name; each node accepts rotation (Euler XYZ degrees), translation (local metres) and scale. Optional parts string array restricts ownership to those rig nodes (partial ownership); omitted means the full skeleton. |

### `animation.set_pose` (v1)

Submit the local-space pose for owned skeleton nodes from a running Luau callback. Validation is atomic and rig-node exact; unowned nodes are rejected on partial claims. The final animation owner applies and reports requested versus applied transforms; legacy contribution is zero for full ownership and limited to unowned nodes for partial ownership.

`animation.set_pose(actor_id: integer, pose: table {parts, blend_ticks?}) -> integer pose revision, 0 when rejected`

- Namespace: `animation`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/entities/player-animation.cpp (LuauAnim)`
- Permission: `animation.set_pose`
- Remote-safe: no
- Side effects: updates the pending fixed-tick pose intent and causes bounded applied pose evidence
- Reversibility: replace on next callback; retains the last final pose when the producing script unloads
- Persistent state: no
- Emitted events: `anim.script.evaluated`, `anim.script.pose_applied`, `luau.animation.pose_rejected`, `creative.capability.called`, `luau.api.call`
- Example: `mimita.animation.set_pose(actor_id, {parts={leftArm={rotation={0,45,0}}}})`
- Failure: returns 0 and emits luau.animation.pose_rejected; the previous valid pose remains active

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` | Previously claimed live player or NPC actor id. |
| `pose` | `table {parts, blend_ticks?}` | yes | `` | Owned-node pose for this fixed tick. parts is keyed by stable rig node name; each node accepts local rotation (Euler XYZ degrees), translation (metres), scale and space='local'. Unlisted owned nodes use the claim neutral pose. Optional blend_ticks (0..120) transitions from the last final pose using the C++ interpolation primitive. |

### `animation.rig_info` (v1)

Read the stable rig hash and skeleton node names for a live actor so a portable Luau animation recipe selects only nodes the current avatar provides.

`animation.rig_info(actor_id: integer) -> table {rig_hash, actor_kind, nodes[]} or nil, reason`

- Namespace: `animation`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/entities/player-animation.cpp (LuauAnim)`
- Permission: `animation.rig_info`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `local rig = mimita.animation.rig_info(actor_id)`
- Failure: returns nil and a reason when the actor has no live or loaded skeleton

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` | Live player or NPC actor id. |

### `editor.request` (v1)

Submit one structured editor request through the shared terminal/editor command surface and return its structured result.

`editor.request(request: string|table) -> table`

- Namespace: `editor`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> Terminal::executeWithRequestId`
- Permission: `creative.submit`
- Remote-safe: no
- Side effects: may modify the open editor/project through the shared editor request handler
- Reversibility: command-dependent; routed through existing editor undo/history
- Persistent state: no
- Emitted events: `creative.capability.called`, `luau.api.call`
- Example: `mimita.editor.request({command='mapeditor status'})`
- Failure: returns ok=false with error when the request is not a string/table or has no structured result

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `request` | `string|table` | yes | `` | Editor command payload routed through the shared terminal command surface. |

### `update.get_snapshot` (v1)

Read the launcher-owned updater snapshot (state, channel, installed/candidate build IDs, bounded progress, reason code, settings). Presentation only; no trust or filesystem authority.

`update.get_snapshot() -> table`

- Namespace: `update`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/update/update-client.cpp -> launcher-owned snapshot; src/luau/luau-script-host.cpp -> mimita.update`
- Permission: `update.get_snapshot`
- Remote-safe: no
- Side effects: none
- Reversibility: none
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.update.get_snapshot()`
- Failure: returns nil when capability is not granted

### `update.set_preferences` (v1)

Request persisted updater preferences. The trusted launcher validates and writes settings; this capability never writes files or grants trust.

`update.set_preferences(preferences: table) -> boolean`

- Namespace: `update`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/update/update-client.cpp -> launcher command file; launcher owns validation/write`
- Permission: `update.set_preferences`
- Remote-safe: no
- Side effects: writes a bounded command request for the launcher
- Reversibility: reversible by another preference request
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.update.set_preferences({channel='unstable', auto_download=true, restart_behavior='ask'})`
- Failure: returns false for invalid values or command write failure; launcher emits settings.invalid/changed

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `preferences` | `table` | yes | `` | Optional channel (stable|unstable), auto_download (boolean), restart_behavior (ask|next_launch|auto_safe_menu). |

### `update.request` (v1)

Request an updater action. Never downloads, verifies, installs or restarts directly; the launcher validates and the native game safety guard gates restart.

`update.request(action: string) -> boolean`

- Namespace: `update`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/update/update-client.cpp -> command file; launcher owns activation/verification`
- Permission: `update.request`
- Remote-safe: no
- Side effects: writes a bounded command request for the launcher
- Reversibility: dismissal is per build; check/accept can be retried
- Persistent state: no
- Emitted events: `luau.api.call`, `creative.capability.called`
- Example: `mimita.update.request('check_now')`
- Failure: returns false for unknown actions, absent candidate, or command write failure

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `action` | `string` | yes | `` | check_now, accept, dismiss or restart_now; launcher/native safety guards remain authoritative. |

### `update.ui_report` (v1)

Report that the live Luau updater UI rendered a phase so the native fallback can yield without duplicate prompts and events.jsonl can prove rendering.

`update.ui_report(phase: string, detail: string? = ) -> boolean`

- Namespace: `update`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> src/update/update-client.cpp presentation state`
- Permission: `update.ui_report`
- Remote-safe: no
- Side effects: sets Luau UI active presentation flag and emits bounded distribution.ui.reported
- Reversibility: automatic on next render/state change
- Persistent state: no
- Emitted events: `distribution.ui.reported`, `luau.api.call`, `creative.capability.called`
- Example: `mimita.update.ui_report('settings_opened', 'channel=unstable')`
- Failure: returns false when not granted or phase is empty

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `phase` | `string` | yes | `` | Bounded presentation phase such as banner_shown, settings_opened or closed. |
| `detail` | `string` | no | `` | Short non-secret UI summary. |

### `session.players` (v1)

List connected session players with server-derived host/player roles.

`session.players() -> array<{id,name,role,connected,joined_tick,protected}>`

- Namespace: `session`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.players`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.session.joined`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.players()`
- Failure: returns an empty array when no server player map is active

### `session.player` (v1)

Return one session player record or nil.

`session.player(player_id: integer) -> table|nil`

- Namespace: `session`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.player`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.session.joined`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.player(1)`
- Failure: returns nil for unknown players

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |

### `session.publish` (v1)

Replace the authoritative shared session state and increment revision.

`session.publish(state: table) -> integer`

- Namespace: `session`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.publish`
- Remote-safe: no
- Side effects: increments revision and queues snapshot kind 7 to clients
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.session.state.published`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.publish({settings={friendly_fire=false}})`
- Failure: returns 0 and emits rejection for non-table or oversized state

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `state` | `table` | yes | `` |  |

### `session.state` (v1)

Read the accepted authoritative state revision and payload.

`session.state() -> table {revision,state}`

- Namespace: `session`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.state`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.session.state.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.state()`
- Failure: client reads are local replica only

### `session.request` (v1)

Queue one bounded client request to the server session owner.

`session.request(action: string, payload: table?) -> integer`

- Namespace: `session`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.request`
- Remote-safe: no
- Side effects: queues retried request chunks; server may apply or reject
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.session.request.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.request("settings.update", {field="friendly_fire", value=true})`
- Failure: returns 0 on invalid action, oversized payload, rate limit or queue full

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `action` | `string` | yes | `` |  |
| `payload` | `table` | no | `` | bounded JSON payload <=2 KiB |

### `session.on_request` (v1)

Register server callback receiving session request records.

`session.on_request(fn: function) -> boolean`

- Namespace: `session`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.on_request`
- Remote-safe: no
- Side effects: callback invoked on next server tick per request
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.session.request.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.on_request(function(req) end)`
- Failure: returns false for non-functions

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `session.respond` (v1)

Queue the accepted/rejected result for a session request.

`session.respond(request_id: integer, accepted: boolean, reason: string? = , result: table?, player_id: integer? = 0) -> boolean`

- Namespace: `session`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.respond`
- Remote-safe: no
- Side effects: queues reliable result and applies emit rules
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.session.request.applied`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.respond(req.request_id, true, "", {ok=true})`
- Failure: returns false for unknown request ids; oversized result rejects

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `request_id` | `integer` | yes | `` |  |
| `accepted` | `boolean` | yes | `` |  |
| `reason` | `string` | no | `` |  |
| `result` | `table` | no | `` | bounded JSON <=960 bytes |
| `player_id` | `integer` | no | `0` | optional disambiguation hint |

### `session.on_response` (v1)

Register client callback for accepted/rejected session responses.

`session.on_response(fn: function) -> boolean`

- Namespace: `session`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.on_response`
- Remote-safe: no
- Side effects: callback invoked when a response arrives
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.session.response.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.on_response(function(resp) end)`
- Failure: returns false for non-functions

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `session.on_state` (v1)

Register client callback when a new accepted session state revision arrives.

`session.on_state(fn: function) -> boolean`

- Namespace: `session`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.on_state`
- Remote-safe: no
- Side effects: callback invoked on revision change
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.session.state.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.on_state(function(snapshot) end)`
- Failure: returns false for non-functions

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `session.open_vote` (v1)

Open a host-override vote for eligible connected non-host players.

`session.open_vote(proposal: string, payload: table?, seconds: number? = 15.0) -> integer`

- Namespace: `session`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.open_vote`
- Remote-safe: no
- Side effects: records vote deadline on server ticks and emits opened
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.session.vote.opened`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.open_vote("force_mode", {mode="shared"}, 15)`
- Failure: returns 0 when host departed or proposal invalid

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `proposal` | `string` | yes | `` |  |
| `payload` | `table` | no | `` |  |
| `seconds` | `number` | no | `15.0` |  |

### `session.vote` (v1)

Send one vote choice for an open proposal to the server.

`session.vote(proposal_id: integer, choice: string) -> boolean`

- Namespace: `session`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.vote`
- Remote-safe: no
- Side effects: queues bounded vote request through the session request channel
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.session.vote.cast`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.vote(1, "no")`
- Failure: returns false for invalid/local denial

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `proposal_id` | `integer` | yes | `` |  |
| `choice` | `string` | yes | `` | yes|no |

### `session.on_vote_resolved` (v1)

Register server callback invoked when a vote resolves.

`session.on_vote_resolved(fn: function) -> boolean`

- Namespace: `session`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.on_vote_resolved`
- Remote-safe: no
- Side effects: callback invoked with resolved vote record
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.session.vote.resolved`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.on_vote_resolved(function(result) end)`
- Failure: returns false for non-functions

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `session.role` (v1)

Return host, player or none for a player id.

`session.role(player_id: integer) -> string`

- Namespace: `session`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.role`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.session.role_changed`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.role(1)`
- Failure: unknown/departed host yields none

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |

### `session.visibility` (v1)

Define a per-player visibility scope for parts and actor/NPC snapshots.

`session.visibility(scope_id: string, player_ids: array<integer>, members: table?) -> boolean`

- Namespace: `session`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.visibility`
- Remote-safe: no
- Side effects: filters physical entity replication and actor snapshot chunks; default unscoped visibility unchanged
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.session.request.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.visibility("private-1", {1}, {parts={10},actors={20}})`
- Failure: invalid scope id or empty members clear/no-op

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `scope_id` | `string` | yes | `` |  |
| `player_ids` | `array<integer>` | yes | `` |  |
| `members` | `table` | no | `` | {parts={ids},actors={ids}} |

### `session.visibility_clear` (v1)

Remove one visibility scope.

`session.visibility_clear(scope_id: string) -> boolean`

- Namespace: `session`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.visibility_clear`
- Remote-safe: no
- Side effects: restores default visibility for entities only in that scope
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.session.request.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.visibility_clear("private-1")`
- Failure: unknown scope is a safe no-op

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `scope_id` | `string` | yes | `` |  |

### `session.set_player_spawn` (v1)

Assign one player authoritative respawn pose without changing global spawn.

`session.set_player_spawn(player_id: integer, pose: table) -> boolean,string`

- Namespace: `session`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `session.set_player_spawn`
- Remote-safe: no
- Side effects: sets that player duel/respawn pose fields
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.session.spawn_assigned`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.session.set_player_spawn(1, {x=0,y=-12,z=2,yaw=0})`
- Failure: returns false,err for missing player or malformed pose

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `pose` | `table` | yes | `` | {x,y,z,yaw} |

### `log.event` (v1)

Emit bounded script-owned telemetry as luau.script.event.

`log.event(name: string, fields: table?) -> boolean`

- Namespace: `log`
- Kind: lua
- Context: server+client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `log.event`
- Remote-safe: no
- Side effects: writes luau.script.event with producer=luau_script
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.script.event`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.log.event("aim.mode.started", {mode=1})`
- Failure: returns false and emits luau.script.event.rejected for reserved prefix/invalid name/oversize

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `name` | `string` | yes | `` |  |
| `fields` | `table` | no | `` | bounded <=1 KiB |

### `tool.configure` (v1)

Configure a reusable aim tool definition (beam/scoped/bow/grapple).

`tool.configure(tool_id: string, spec: table) -> boolean,string`

- Namespace: `tool`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `tool.configure`
- Remote-safe: no
- Side effects: updates tool config revision and emits luau.tool.configured
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.configured`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.tool.configure("beam", {range=200, damage_per_tick=1})`
- Failure: returns false,err and emits luau.tool.rejected

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `tool_id` | `string` | yes | `` |  |
| `spec` | `table` | yes | `` |  |

### `tool.equip` (v1)

Equip a configured tool on a player or NPC actor.

`tool.equip(actor_id: integer, tool_id: string) -> boolean,string`

- Namespace: `tool`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `tool.equip`
- Remote-safe: no
- Side effects: initializes ammo and cancels previous tool effects
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.equipped`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.tool.equip(1, "scoped")`
- Failure: returns false,err for unknown actor/tool

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |
| `tool_id` | `string` | yes | `` |  |

### `tool.unequip` (v1)

Unequip the current tool and cancel its effects.

`tool.unequip(actor_id: integer, reason: string? = unequip) -> boolean,string`

- Namespace: `tool`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `tool.unequip`
- Remote-safe: no
- Side effects: cleans charge/beam/grapple and restores modifiers
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.unequipped`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.tool.unequip(1, "switch")`
- Failure: returns false,err for unknown actor/tool

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |
| `reason` | `string` | no | `unequip` |  |

### `tool.state` (v1)

Read an actor tool state (equipped, ammo, charge, scales, grapple).

`tool.state(actor_id: integer) -> table`

- Namespace: `tool`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `tool.state`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.tool.state(1)`
- Failure: returns equipped=false for unknown actor

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |

### `tool.set_action` (v1)

Submit normalized tool action edges for a player or NPC actor.

`tool.set_action(actor_id: integer, action: table) -> boolean,string`

- Namespace: `tool`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `tool.set_action`
- Remote-safe: no
- Side effects: queues edges for next authoritative tool tick
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.tool.set_action(1, {fire_held=true, scope_held=true})`
- Failure: returns false,err for invalid actor or action

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |
| `action` | `table` | yes | `` | held/pressed/released edges, duration_ticks, action_id |

### `tool.on_event` (v1)

Register server callback receiving native tool event records.

`tool.on_event(fn: function) -> boolean`

- Namespace: `tool`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `tool.on_event`
- Remote-safe: no
- Side effects: callback invoked for drained luau.tool.* records
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.tool.on_event(function(record) end)`
- Failure: returns false for non-functions

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `fn` | `function` | yes | `` |  |

### `tool.cleanup` (v1)

Cancel tool state, visuals and modifiers for one actor or all.

`tool.cleanup(actor_id: integer? = 0, reason: string? = cleanup) -> boolean`

- Namespace: `tool`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `tool.cleanup`
- Remote-safe: no
- Side effects: removes beam/projectile/grapple visuals and restores modifiers
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.cleaned`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.tool.cleanup(1, "mode_change")`
- Failure: missing actor is a safe no-op

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | no | `0` | 0 clears all actors |
| `reason` | `string` | no | `cleanup` |  |

### `tool.visuals` (v1)

Read the last replicated presentation-only tool visuals.

`tool.visuals() -> array<table>`

- Namespace: `tool`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `tool.visuals`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.tool.visuals.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.tool.visuals()`
- Failure: returns an empty array before any snapshot

### `combat.raycast` (v1)

Camera-accurate server ray query with ordered body-region actor hits and world obstruction.

`combat.raycast(actor_id: integer, max_distance: number? = 200.0, opts: table?) -> table,nil|err`

- Namespace: `combat`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `combat.raycast`
- Remote-safe: no
- Side effects: none (read-only query)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.combat.raycast(1, 200)`
- Failure: returns nil,err for unknown actor

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |
| `max_distance` | `number` | no | `200.0` |  |
| `opts` | `table` | no | `` | optional origin/forward |

### `combat.apply_damage` (v1)

Apply attributed actor damage through the shared damage owner with damage-id dedupe.

`combat.apply_damage(spec: table) -> table,nil|err`

- Namespace: `combat`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `combat.apply_damage`
- Remote-safe: no
- Side effects: applies damage once and emits native damage/tool events
- Reversibility: reversible
- Persistent state: no
- Emitted events: `server.damage.applied`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.combat.apply_damage({attacker_id=1, victim_id=2, amount=15, body_part="torso", damage_id="d1", tool="scoped"})`
- Failure: returns nil,err for invalid spec; duplicate ids reject without second damage

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `table` | yes | `` | attacker/victim/amount/body_part/damage_id/tool |

### `motion.set_actor_modifiers` (v1)

Set per-actor presentation/movement scale modifiers.

`motion.set_actor_modifiers(actor_id: integer, modifiers: table) -> boolean,string`

- Namespace: `motion`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `motion.set_actor_modifiers`
- Remote-safe: no
- Side effects: applies server movement and client FOV/sensitivity scales for that actor only
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.modifiers`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.motion.set_actor_modifiers(1, {speed_scale=0.5, fov_scale=0.5, sensitivity_scale=0.5, reason="scope"})`
- Failure: returns false,err for unknown actor

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |
| `modifiers` | `table` | yes | `` | {speed_scale,fov_scale,sensitivity_scale,reason} |

### `motion.clear_actor_modifiers` (v1)

Clear explicit per-actor modifiers.

`motion.clear_actor_modifiers(actor_id: integer, reason: string? = clear) -> boolean,string`

- Namespace: `motion`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `motion.clear_actor_modifiers`
- Remote-safe: no
- Side effects: restores that actor scales
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.modifiers`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.motion.clear_actor_modifiers(1, "unscope")`
- Failure: returns false,err for unknown actor

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |
| `reason` | `string` | no | `clear` |  |

### `metrics.configure` (v1)

Configure fixed-tick view sampling windows and gap thresholds.

`metrics.configure(spec: table) -> boolean,string`

- Namespace: `metrics`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `metrics.configure`
- Remote-safe: no
- Side effects: updates metrics aggregation config
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.metrics.window`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.metrics.configure({sample_ticks=2, window_ticks=120})`
- Failure: returns false,err on invalid ranges

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `table` | yes | `` |  |

### `metrics.report` (v1)

Publish per-player accuracy/tracking/damage stats for the next metrics window.

`metrics.report(player_id: integer, stats: table) -> boolean,string`

- Namespace: `metrics`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `metrics.report`
- Remote-safe: no
- Side effects: updates metrics aggregation stats
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.metrics.window`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.metrics.report(1, {shots=10, hits=7, accuracy=0.7})`
- Failure: returns false,err for missing player id/table

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |
| `stats` | `table` | yes | `` |  |

### `metrics.note_target_switch` (v1)

Mark a deliberate target switch for smoothness exclusion.

`metrics.note_target_switch(player_id: integer) -> boolean`

- Namespace: `metrics`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `metrics.note_target_switch`
- Remote-safe: no
- Side effects: records switch exclusion span
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.metrics.window`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.metrics.note_target_switch(1)`
- Failure: returns false for missing player id

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `player_id` | `integer` | yes | `` |  |

### `metrics.feedback_share` (v1)

Share one personal feedback window with chosen recipients.

`metrics.feedback_share(owner_id: integer, window_id: integer, target_ids: array<integer>, include_raw: boolean? = False) -> boolean,string`

- Namespace: `metrics`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `metrics.feedback_share`
- Remote-safe: no
- Side effects: marks window shared and emits feedback events
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.metrics.feedback.shared`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.metrics.feedback_share(1, 1, {2}, false)`
- Failure: returns false,reason for unknown/not-owner window

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `owner_id` | `integer` | yes | `` |  |
| `window_id` | `integer` | yes | `` |  |
| `target_ids` | `array<integer>` | yes | `` |  |
| `include_raw` | `boolean` | no | `False` |  |

### `metrics.feedback_revoke` (v1)

Revoke sharing for one personal feedback window.

`metrics.feedback_revoke(owner_id: integer, window_id: integer) -> boolean,string`

- Namespace: `metrics`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `metrics.feedback_revoke`
- Remote-safe: no
- Side effects: marks window revoked immediately
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.metrics.feedback.revoked`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.metrics.feedback_revoke(1, 1)`
- Failure: returns false,reason for unknown/not-owner window

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `owner_id` | `integer` | yes | `` |  |
| `window_id` | `integer` | yes | `` |  |

### `metrics.feedback_get` (v1)

Read a feedback window when requester is owner or permitted recipient.

`metrics.feedback_get(requester_id: integer, window_id: integer) -> table|nil,string`

- Namespace: `metrics`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `metrics.feedback_get`
- Remote-safe: no
- Side effects: none (read-only)
- Reversibility: read-only
- Persistent state: no
- Emitted events: `luau.metrics.feedback.received`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.metrics.feedback_get(2, 1)`
- Failure: returns nil,reason when access denied

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `requester_id` | `integer` | yes | `` |  |
| `window_id` | `integer` | yes | `` |  |

### `metrics.load_window` (v1)

Emit a measured participant load window record.

`metrics.load_window(spec: table) -> boolean`

- Namespace: `metrics`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `metrics.load_window`
- Remote-safe: no
- Side effects: writes luau.metrics.load.window
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.metrics.load.window`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.metrics.load_window({participants=10, tick_p50_ms=1.0, tick_p95_ms=2.0, tick_p99_ms=3.0})`
- Failure: returns false for non-table input

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `spec` | `table` | yes | `` |  |

### `npc.set_tuning` (v1)

Set validated NPC aim error, attack frequency, health, loadout/tool policy and movement profile.

`npc.set_tuning(actor_id: integer, tuning: table) -> boolean,string`

- Namespace: `npc`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `npc.set_tuning`
- Remote-safe: no
- Side effects: stores tuning for that NPC actor
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.npc.set_tuning(2, {aim_error_deg=2, attack_rate_hz=1, attacks_enabled=true})`
- Failure: returns false,err for invalid values

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |
| `tuning` | `table` | yes | `` |  |

### `npc.set_policy` (v1)

Set NPC strafe policy (left_right, mirror, anti_mirror).

`npc.set_policy(actor_id: integer, policy: table) -> boolean,string`

- Namespace: `npc`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `npc.set_policy`
- Remote-safe: no
- Side effects: stores policy for that NPC actor
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.npc.set_policy(2, {kind="mirror", interval_ticks=60, reaction_ticks=6})`
- Failure: returns false,err for invalid kind/timings

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |
| `policy` | `table` | yes | `` |  |

### `npc.policy_step` (v1)

Compute one deterministic NPC movement/aim/cadence decision from an observation.

`npc.policy_step(actor_id: integer, observation: table) -> table,nil|err`

- Namespace: `npc`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `npc.policy_step`
- Remote-safe: no
- Side effects: advances policy state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.npc.policy_step(2, {npc_x=0, player_x=4, tick=60})`
- Failure: returns nil,err for malformed observation

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |
| `observation` | `table` | yes | `` |  |

### `npc.action` (v1)

Validate and normalize scripted NPC tool action edges (no forwarding).

`npc.action(actor_id: integer, action: table) -> table,nil|err`

- Namespace: `npc`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `npc.action`
- Remote-safe: no
- Side effects: updates per-actor edge memory
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.npc.action(2, {tool_id="beam", fire_held=true})`
- Failure: returns nil,err for invalid action

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | yes | `` |  |
| `action` | `table` | yes | `` |  |

### `npc.clear_actor` (v1)

Remove NPC tuning, policy and action edge state for one actor or all.

`npc.clear_actor(actor_id: integer? = 0) -> boolean`

- Namespace: `npc`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `npc.clear_actor`
- Remote-safe: no
- Side effects: clears per-actor policy/action state
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.tool.action`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.npc.clear_actor(2)`
- Failure: unknown actor is a safe no-op

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `actor_id` | `integer` | no | `0` |  |

### `metrics.load_context` (v1)

Configure a measured participant load stage; host records per-tick timings and emits luau.metrics.load.window on the interval.

`metrics.load_context(context: table) -> boolean,string`

- Namespace: `metrics`
- Kind: lua
- Context: server
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> session/GUI/tool/metrics/npc owner`
- Permission: `metrics.load_context`
- Remote-safe: no
- Side effects: resets load tick sample window and emits measured load window at interval
- Reversibility: reversible
- Persistent state: no
- Emitted events: `luau.metrics.load.window`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.metrics.load_context({participants=10, interval_ticks=120, hardware="host"})`
- Failure: returns false,error for invalid table/ranges

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `context` | `table` | yes | `` | participants, mode_mix, bandwidth_kb_s, memory_mb, errors, dropped_samples, hardware, interval_ticks |

### `action.invoke` (v1)

Invoke one already-registered shared console command with explicit arguments through the existing terminal command owner; the same action is available from the terminal.

`action.invoke(command: string, args: table<string>?) -> boolean`

- Namespace: `action`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> Terminal::invokeRegisteredCommand (shared console action surface)`
- Permission: `action.invoke`
- Remote-safe: no
- Side effects: executes the registered console command handler and emits action.invoked
- Reversibility: depends on the target command
- Persistent state: no
- Emitted events: `action.invoked`, `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.action.invoke("mapeditor", {})`
- Failure: returns false for missing capability, empty/unknown command name, or invalid argument count; emits action.invoked with ok=false

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `command` | `string` | yes | `` | Registered shared console command name, e.g. mapeditor. |
| `args` | `table<string>` | no | `` | Optional explicit argument strings; no shell parsing or re-tokenization occurs. |

### `window.set_fullscreen` (v1)

Set fullscreen/window mode through the shared VideoSettings owner, apply it live and persist it.

`window.set_fullscreen(enabled: boolean|integer) -> boolean`

- Namespace: `window`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/video/video-settings.cpp -> VideoSettings; src/luau/luau-script-host.cpp`
- Permission: `window.set_fullscreen`
- Remote-safe: no
- Side effects: applies video mode immediately, writes video settings, emits gui.window.fullscreen
- Reversibility: reversible via window.set_fullscreen(false)
- Persistent state: yes
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `gui.window.fullscreen`, `luau.api.call`
- Example: `mimita.window.set_fullscreen(true)`
- Failure: returns false and emits gui.window.fullscreen applied=false when rejected (for example agent-windowed policy)

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `enabled` | `boolean|integer` | yes | `` | Boolean toggles windowed/exclusive; integer 0-6 selects a VideoSettings fullscreen mode. |

### `window.set_resolution` (v1)

Set the window resolution through the shared VideoSettings owner, apply it live and persist it.

`window.set_resolution(index: integer) -> boolean`

- Namespace: `window`
- Kind: lua
- Context: client+editor
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/video/video-settings.cpp -> VideoSettings; src/luau/luau-script-host.cpp`
- Permission: `window.set_resolution`
- Remote-safe: no
- Side effects: applies resolution immediately, writes video settings, emits gui.window.resolution
- Reversibility: reversible via window.set_resolution(previous_index)
- Persistent state: yes
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `gui.window.resolution`, `luau.api.call`
- Example: `mimita.window.set_resolution(3)`
- Failure: returns false and emits gui.window.resolution applied=false for an out-of-range index

| Arg | Type | Required | Default | Description |
|---|---|---|---|---|
| `index` | `integer` | yes | `` | Resolution index 1-4 (800x600, 1024x768, 1280x720, 1920x1080). |

### `ui.settings_open` (v1)

Return whether the Settings menu currently requests the live-editable Luau Settings app.

`ui.settings_open() -> boolean`

- Namespace: `ui`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> LuauScriptHost::settingsUiOpen`
- Permission: `ui.settings_open`
- Remote-safe: no
- Side effects: none
- Reversibility: read-only
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`
- Example: `mimita.ui.settings_open()`
- Failure: returns false when not granted or closed

### `ui.close_settings` (v1)

Close the live-editable Luau Settings screen and return to the owning menu.

`ui.close_settings() -> boolean`

- Namespace: `ui`
- Kind: lua
- Context: client
- Source: `src/luau/luau-script-host.cpp`
- Owner: `src/luau/luau-script-host.cpp -> LuauScriptHost::closeSettingsUi`
- Permission: `ui.close_settings`
- Remote-safe: no
- Side effects: clears the Settings request flag and LuauAppUi settings widgets; emits ui.settings.close_requested
- Reversibility: reopen with Escape > Settings
- Persistent state: no
- Emitted events: `creative.capability.called`, `creative.capability.denied`, `luau.api.call`, `ui.settings.close_requested`
- Example: `mimita.ui.close_settings()`
- Failure: returns false when not granted

