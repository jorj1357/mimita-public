-- @bind world
-- @capabilities actor.get_state, actor.remove, actor.spawn, log.warn, npc.set_behavior, npc.set_loadout, npc.set_move_input, player.equip_weapon, player.grant_weapon, world.find_actors
-- ffatest combat proof harness: stationary dummy + player sniper/rifle grants.
local dummy_id = 0
local warmup_id = 0
local junk_id = 0
local tick = 0
local granted = false
local function keep_still(id)
  if id == 0 then
    return
  end
  local st = mimita.actor.get_state(id)
  if st and st.alive then
    mimita.npc.set_move_input(id, { x = 0.0, y = 0.0, duration_seconds = 1.0 })
  end
end
mimita.on_tick(function()
  tick = tick + 1
  if tick == 1 then
    warmup_id = mimita.actor.spawn({
      name = "ffatest_warmup",
      position = { x = 30.0, y = 30.0, z = 2.3 },
      behavior = "beginner",
      hp = 100,
      difficulty = 1.0,
    })
  end
  local players = mimita.world.find_actors({ kind = "player" })
  if not granted and #players > 0 then
    local id = players[1]
    local a = mimita.player.grant_weapon(id, "ffatest_sniper", { ammo = 999, reserve_ammo = 9999 })
    local b = mimita.player.grant_weapon(id, "ffatest_rifle", { ammo = 30, reserve_ammo = 9999 })
    if a and b then
      mimita.player.equip_weapon(id, "ffatest_sniper")
      granted = true
    end
  end
  if dummy_id == 0 and tick >= 780 then
    junk_id = mimita.actor.spawn({
      name = "ffatest_junk",
      position = { x = 30.0, y = 30.0, z = 2.3 },
      behavior = "beginner",
      hp = 100,
      difficulty = 1.0,
    })
    dummy_id = mimita.actor.spawn({
      name = "ffatest_dummy",
      position = { x = -17.0, y = 0.0, z = 2.3 },
      behavior = "beginner",
      hp = 100,
      difficulty = 1.0,
      loadout = { "ffatest_sniper", "ffatest_rifle" },
      weapon = "ffatest_sniper",
    })
    if dummy_id ~= 0 then
      mimita.npc.set_loadout(dummy_id, { "ffatest_sniper", "ffatest_rifle" }, "ffatest_sniper")
      mimita.npc.set_behavior(dummy_id, "beginner")
      mimita.log.warn("ffatest dummy spawned " .. tostring(dummy_id))
    end
  end
  keep_still(warmup_id)
  keep_still(junk_id)
  keep_still(dummy_id)
end)
