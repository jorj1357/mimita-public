-- @bind world
-- @capabilities actor.get_state, animation.claim, animation.rig_info, animation.set_pose, game.assign_team, game.commit_match, game.finish_map_vote, game.map_vote_state, game.match_state, game.mode, game.on_round_phase, game.project_maps, game.request_map, game.round, game.start_map_vote, log.error, log.info, log.warn, motion.clear_policy, npc.request_goal, npc.set_combat, npc.set_loadout, npc.set_move_input, player.unequip_weapon, player.weapon_state, reward.on_kill, tool.configure, tool.equip, tool.state, weapon.define, world.find_actors, world.get_time
-- Luau-authored Team Deathmatch control slice (issue-734b62c71cd1).
-- TDM selects the source movement preset in mode.json. This script owns
-- NPC target/move decisions and rig poses. Native code supplies the shared
-- movement kernel, collision, validation and final skeleton writer. Lifecycle,
-- scoring and weapons remain native until their migration slices.

local CONFIG = {
    -- R-TDM-LUAU-BEAM-01. Set enabled to false to stop auto-equipping.
    beam = {
        enabled = true,
        range = 80.0,
        width = 0.03,
        damage_per_tick = 25,
        clip = 999999,
        reserve = 999999,
        color = { 0.45, 0.8, 1.0 },
    },
    npc_refresh_ticks = 6,
    pose_refresh_ticks = 2,
    engage_distance_m = 4.5,
    separate_distance_m = 1.8,
    fire_distance_m = 14.0,
    input_seconds = 0.35,
    jump_period_ticks = 180,
    strafe_turn_ticks = 90,
    limb_amplitude_deg = 12.0,
    -- Optional partial-ownership probe: e.g. {"leftArm","rightArm"} keeps
    -- legacy locomotion on unowned nodes. nil means full Luau ownership.
    claim_parts = nil,
    -- R-TDM-LUAU-NPC-01: spread targets and approach sectors, use native
    -- navigation for paths, keep close-range orbit spacing and bounded detours.
    target_load_penalty_m = 7.0,
    approach_ring_m = 4.6,
    goal_refresh_ticks = 24,
    goal_duration_seconds = 0.8,
    spacing_distance_m = 3.2,
    spacing_strength = 1.0,
    spacing_goal_push_m = 2.2,
    move_progress_min_m = 0.12,
    stuck_windows = 8,
    detour_angle_radians = 1.5707963,
    orbit_input_seconds = 0.2,
    -- Editable TDM map voting candidates: registered map ids, or an
    -- authored project map written as "project:<project-id>".
    maps = {"dust2cyberiav4", "mimita-verticaltdm", "funworld3"},
    match = {
        goal_value = 30,
        time_limit_seconds = 180.0,
        intermission_seconds = 5.0,
        countdown_seconds = 3.0,
        go_seconds = 0.75,
        results_seconds = 5.0,
        respawn_seconds = 0.01,
        map_vote_seconds = 8.0,
        team_capacity = { red = 5, blue = 5 },
    },
    -- R-TDM-LUAU-WEAPON-01: editable Luau weapon definitions. Each table is
    -- validated by native and replicated with its hash to clients; native
    -- shared weapon/projectile/damage owners execute the resulting values.
    weapons = {
        revolver = {
            display_name = "Luau Revolver",
            slot = 1,
            behavior_type = "hitscan",
            hitscan = true,
            damage = 18.0,
            headshot_multiplier = 2.5,
            fire_delay = 0.12,
            reload_time = 1.0,
            magazine_size = 6,
            reserve_ammo = 24,
            pellet_count = 1,
            spread = 0.0,
            square_spread = false,
            recoil = 10.0,
            beam_thickness = 2.0,
            model = { path = "assets/objects/weapons/mimita-revolver-v1.glb" },
            animations = {
                fire = {
                    duration = 0.14,
                    position_offset = { -0.06, 0.02, -0.08 },
                    rotation_offset = { -6.0, 1.5, 1.0 },
                    recover = true,
                },
                reload_pose = {
                    position = { 0.04, -0.12, -0.04 },
                    rotation = { -18.0, 5.0, 8.0 },
                },
            },
            viewmodel = {
                enabled = true,
                position = { 0.0, 0.0, 0.0 },
                rotation_degrees = { 0.0, 0.0, 0.0 },
                attachment = {
                    position = { -0.2, 0.0, 0.0 },
                    rotation_degrees = { 0.0, 0.0, 0.0 },
                },
                scale = { 1.0, 1.0, 1.0 },
            },
            render = { color = { 1.0, 0.95, 0.85 } },
            custom_params = {
                distanceFalloffStart = 240.0,
                minDamageFraction = 1.0,
                falloffExponent = 1.1,
                limbDamageMultiplier = 0.75,
                minAngleFactor = 0.45,
                shootPoseTime = 0.14,
                equipPoseTime = 0.18,
            },
            sound = {
                shoot = "revolvershoot",
                reload = "revolverreload",
                hit = "player_hurt",
                dry_fire = "ui/click",
                equip = "weapon/revolver/revolverequip",
                pitch = 0.9,
                retrigger = true,
            },
            shooter_knockback = 1.0,
            shooter_knockback_vertical = 0.25,
            victim_knockback = 0.2,
            victim_knockback_per_damage = 1.0,
            victim_knockback_vertical_fraction = 0.1,
        },
        shotgun = {
            display_name = "Luau Shotgun",
            slot = 3,
            behavior_type = "hitscan",
            hitscan = true,
            damage = 6.0,
            headshot_multiplier = 2.0,
            fire_delay = 0.14,
            reload_time = 1.0,
            magazine_size = 2,
            reserve_ammo = 16,
            pellet_count = 12,
            spread = 9.0,
            square_spread = true,
            recoil = 10.0,
            beam_thickness = 2.0,
            model = { path = "assets/objects/weapons/mimita-shotgun-v1.glb" },
            animations = {
                fire = {
                    duration = 0.16,
                    position_offset = { -0.08, 0.03, -0.18 },
                    rotation_offset = { -8.0, 3.0, 2.0 },
                    recover = true,
                },
                reload_pose = {
                    position = { 0.15, -0.35, -0.08 },
                    rotation = { -32.0, 10.0, 22.0 },
                },
            },
            viewmodel = {
                enabled = true,
                position = { 0.0, 0.0, 0.5 },
                rotation_degrees = { 0.0, 0.0, 0.0 },
                attachment = {
                    position = { 0.0, 0.05, -1.5 },
                    rotation_degrees = { 0.0, 0.0, -90.0 },
                },
                scale = { 1.0, 1.0, 1.0 },
            },
            render = { color = { 1.0, 0.9, 0.8 } },
            custom_params = {
                distanceFalloffStart = 30.0,
                minDamageFraction = 0.02,
                falloffExponent = 2.0,
                limbDamageMultiplier = 0.75,
                minAngleFactor = 0.15,
                shootPoseTime = 0.16,
                equipPoseTime = 0.22,
            },
            sound = {
                shoot = "shotgunshoot",
                reload = "shotgunreload",
                hit = "player_hurt",
                dry_fire = "ui/click",
                equip = "weapon/shotgun/shotgunequip",
                pitch = 0.8,
                start_seconds = 0.01,
                end_seconds = 0.1,
                retrigger = true,
            },
            shooter_knockback = 20.0,
            victim_knockback = 0.1,
            victim_knockback_per_damage = 0.2,
            victim_knockback_vertical_fraction = 0.01,
        },
        rocket_launcher = {
            display_name = "Luau Rocket Launcher",
            slot = 7,
            behavior_type = "rocket_launcher",
            hitscan = false,
            damage = 0.0,
            fire_delay = 0.75,
            reload_time = 1.5,
            magazine_size = 8,
            reserve_ammo = 16,
            pellet_count = 1,
            spread = 0.0,
            projectile_speed = 45.0,
            projectile_radius = 0.7,
            projectile_lifetime = 5.0,
            projectile_mass = 5.0,
            recoil = 50.0,
            model = { path = "assets/objects/weapons/mimita-rpg-v3.glb" },
            animations = {
                fire = {
                    duration = 0.2,
                    position_offset = { -0.08, 0.03, -0.18 },
                    rotation_offset = { -8.0, 3.0, 2.0 },
                    recover = true,
                },
                reload_pose = {
                    position = { 0.15, -0.45, -0.1 },
                    rotation = { -40.0, 15.0, 35.0 },
                },
            },
            viewmodel = {
                enabled = true,
                position = { 0.2, 0.0, -1.5 },
                rotation_degrees = { 0.0, 0.0, -90.0 },
                scale = { 1.5, 1.5, 1.5 },
            },
            render = {
                projectile = {
                    model = "assets/objects/weapons/weapon-objects/mimita-rocket-model-v1.glb",
                    facingAxis = "+X",
                    scale = { 1.0, 1.0, 1.0 },
                    rotationDegrees = { 0.0, 0.0, 0.0 },
                    offset = { 0.0, 0.0, 0.0 },
                    smokeTexture = "assets/textureshq/rocketsmokev1.png",
                },
                explosion = {
                    markTexture = "assets/textureshq/explosionmarkv1.png",
                    shockwaveModel = "assets/objects/things/effects-objects/shockwave-v1.glb",
                    shockwaveTexture = "assets/textureshq/clouds1.png",
                    shockwaveScale = 2.0,
                    shockwaveLifetimeSeconds = 0.3,
                    shockwaveEndRotationDeg = 360.0,
                    shockwaveStartScale = 0.1,
                    shockwaveEndScale = 30.0,
                    shockwaveStartAlpha = 1.0,
                    shockwaveEndAlpha = 0.2,
                    shockwaveRandomRotationMaxDeg = 30.0,
                },
            },
            custom_params = {
                rocketSpeed = 45.0,
                rocketRadius = 1.0,
                splashRadius = 12.0,
                splashExponent = 2.0,
                rocketDirectDamage = 150.0,
                knockbackStrength = 20.0,
                selfKnockbackMultiplier = 1.3,
                selfDamageMultiplier = 0.01,
                knockbackHorizontalMultiplier = 1.0,
                knockbackVerticalMultiplier = 1.0,
                firingRecoilStrength = 5.0,
                reserveAmmo = 16.0,
                gravity = 0.0,
                drag = 0.0,
                maxBounceCount = 0.0,
                explodeOnPlayerImpact = 1.0,
                explodeOnWorldImpact = 1.0,
                explodeOnLifetime = 1.0,
                shootPoseTime = 0.2,
                equipPoseTime = 0.04,
                projectileVisualLength = 1.5,
                projectileVisualRadius = 0.18,
                smokeEnabled = 1.0,
                smokeEmissionRate = 50.0,
                smokeParticlesPerEmission = 3,
                smokeLifetime = 0.1,
                smokeSize = 0.2,
                smokeEndSize = 1.0,
                smokeColorR = 0.8,
                smokeColorG = 0.7,
                smokeColorB = 0.5,
                smokeColorA = 0.8,
                smokeEndColorR = 0.2,
                smokeEndColorG = 0.2,
                smokeEndColorB = 0.2,
                smokeEndColorA = 0.0,
                flightSoundVolumeDb = 15.0,
            },
            sound = {
                shoot = "rocketlauncher/rocketshoot",
                reload = "rocketlauncher/rocketlauncherreload",
                hit = "",
                dry_fire = "ui/click",
                equip = "",
            },
            shooter_knockback = 0.0,
        },
    },
}

local POSE_NODES = {
    "head", "torso", "leftArm", "rightArm", "leftLeg", "rightLeg",
}

local tick = 0
local nextDecisionTick = 0
local nextPoseTick = 0
local targets = {}
local claimed = {}
local rigNodes = {}
local loggedReady = false

local function clamp(v, lo, hi)
    if v < lo then return lo elseif v > hi then return hi end
    return v
end

local movementPolicyCleared = false
local function ensurePolicy()
    if movementPolicyCleared then return end
    mimita.motion.clear_policy()
    movementPolicyCleared = true
end

local weaponsDefined = false
local function ensureWeapons()
    if weaponsDefined then return end
    weaponsDefined = true
    for id, spec in pairs(CONFIG.weapons) do
        local ok = mimita.weapon.define(id, spec)
        if ok then
            mimita.log.info("TDM Luau weapon definition active id=" .. tostring(id))
        else
            mimita.log.error("TDM Luau weapon definition rejected id=" .. tostring(id))
        end
    end
end

local beamConfigured = false
local function ensureBeam(living, states)
    if not CONFIG.beam.enabled then return end
    if not beamConfigured then
        local ok, err = mimita.tool.configure("beam", CONFIG.beam)
        beamConfigured = ok and true or false
        if not ok then
            mimita.log.error("TDM beam configuration rejected: " .. tostring(err))
        end
        if not beamConfigured then return end
    end
    for i = 1, #living do
        local id = living[i]
        if states[id].kind == "player" then
            local tool = mimita.tool.state(id)
            if not tool or not tool.equipped or tool.tool ~= "beam" then
                local ok, err = mimita.tool.equip(id, "beam")
                if not ok then
                    mimita.log.warn("TDM beam equip rejected: " .. tostring(err))
                end
            end
            local weapon = mimita.player.weapon_state(id)
            if weapon and weapon.equipped ~= "" then
                mimita.player.unequip_weapon(id)
            end
        end
    end
end

local function livingActors()
    local ids = mimita.world.find_actors({ kind = "actor" })
    local living = {}
    local states = {}
    for i = 1, #ids do
        local id = ids[i]
        local state = mimita.actor.get_state(id)
        if state and state.alive then
            living[#living + 1] = id
            states[id] = state
        end
    end
    return living, states
end

local npcTargetLoad = {}
local npcPolicy = {}

local function chooseHostile(actor, living, states, load, previousTarget)
    local bestId = nil
    local bestScore = math.huge
    local team = actor.team
    if team == nil or team < 0 then return nil end
    for i = 1, #living do
        local id = living[i]
        local other = states[id]
        if other and other.id ~= actor.id and other.team ~= nil and other.team >= 0 and
            other.team ~= team then
            local dx = other.x - actor.x
            local dy = other.y - actor.y
            local distance = math.sqrt(dx * dx + dy * dy)
            local score = distance + (load[id] or 0) * CONFIG.target_load_penalty_m
            if id == previousTarget then score = score - 1.0 end
            if score < bestScore - 0.0001 or
                (math.abs(score - bestScore) <= 0.0001 and
                 (bestId == nil or id < bestId)) then
                bestScore = score
                bestId = id
            end
        end
    end
    return bestId
end

local function spacingVector(actor, living, states)
    local sx, sy = 0.0, 0.0
    for i = 1, #living do
        local id = living[i]
        if id ~= actor.id then
            local other = states[id]
            if other and other.team == actor.team then
                local dx = actor.x - other.x
                local dy = actor.y - other.y
                local d = math.sqrt(dx * dx + dy * dy)
                if d > 0.001 and d < CONFIG.spacing_distance_m then
                    local w = (1.0 - d / CONFIG.spacing_distance_m) *
                        CONFIG.spacing_strength
                    sx = sx + (dx / d) * w
                    sy = sy + (dy / d) * w
                end
            end
        end
    end
    return sx, sy
end

local function npcPolicyFor(id)
    local policy = npcPolicy[id]
    if not policy then
        policy = {
            slot = id % 5,
            stuckWindows = 0,
            detourOffset = 0.0,
            nextGoalTick = 0,
            mode = "",
            lastX = nil,
            lastY = nil,
        }
        npcPolicy[id] = policy
    end
    return policy
end

local npcLoadoutGenerations = {}
local function updateNpcDecisions(living, states)
    local npcs = {}
    for i = 1, #living do
        local id = living[i]
        local actor = states[id]
        if actor and actor.kind == "npc" then
            npcs[#npcs + 1] = id
        end
    end
    table.sort(npcs)
    for k = 1, #npcs do npcTargetLoad[npcs[k]] = nil end
    -- Choose targets across the roster first so load balancing is stable.
    for n = 1, #npcs do
        local id = npcs[n]
        local actor = states[id]
        npcPolicyFor(id)
        local current = targets[id]
        local currentState = current and states[current] or nil
        if currentState and (currentState.team == actor.team or
            not currentState.alive) then
            current = nil
        end
        local targetId = chooseHostile(actor, living, states, npcTargetLoad,
            current)
        targets[id] = targetId
        if targetId then
            npcTargetLoad[targetId] = (npcTargetLoad[targetId] or 0) + 1
        end
    end
    local present = {}
    for n = 1, #npcs do
        local id = npcs[n]
        present[id] = true
        local actor = states[id]
        local policy = npcPolicyFor(id)
        local generation = tonumber(actor.spawn_generation) or 0
        if npcLoadoutGenerations[id] ~= generation then
            local ok = mimita.npc.set_loadout(
                id,
                { "revolver", "shotgun", "rocket_launcher" },
                "revolver")
            npcLoadoutGenerations[id] = ok and generation or nil
        end
        local targetId = targets[id]
        local target = targetId and states[targetId] or nil
        if target then
            local dx = target.x - actor.x
            local dy = target.y - actor.y
            local distance = math.sqrt(dx * dx + dy * dy)
            if distance < 0.001 then distance = 0.001 end
            local ux = dx / distance
            local uy = dy / distance
            if policy.lastX == nil then
                policy.lastX, policy.lastY = actor.x, actor.y
            end
            local moved = math.sqrt(
                (actor.x - policy.lastX) ^ 2 + (actor.y - policy.lastY) ^ 2)
            policy.lastX, policy.lastY = actor.x, actor.y
            if distance > CONFIG.engage_distance_m then
                if moved < CONFIG.move_progress_min_m then
                    policy.stuckWindows = (policy.stuckWindows or 0) + 1
                else
                    policy.stuckWindows = 0
                end
                if (policy.stuckWindows or 0) >= CONFIG.stuck_windows then
                    policy.stuckWindows = 0
                    policy.detourOffset = (policy.detourOffset or 0.0) +
                        CONFIG.detour_angle_radians
                    policy.nextGoalTick = 0
                    mimita.log.info("TDM NPC detour actor=" .. tostring(id) ..
                        " target=" .. tostring(targetId) ..
                        " offset=" .. tostring(policy.detourOffset))
                end
                if policy.mode ~= "goal" then
                    policy.mode = "goal"
                    policy.nextGoalTick = 0
                end
                if tick >= (policy.nextGoalTick or 0) then
                    -- Luau owns the destination sector; native navigation
                    -- computes the path and executes shared movement.
                    local angle = (policy.slot / 5.0) * 6.283185307179586 +
                        (actor.team or 0) * 0.7 + (policy.detourOffset or 0.0)
                    local gx = target.x + math.cos(angle) * CONFIG.approach_ring_m
                    local gy = target.y + math.sin(angle) * CONFIG.approach_ring_m
                    local sepX, sepY = spacingVector(actor, living, states)
                    gx = gx + sepX * CONFIG.spacing_goal_push_m
                    gy = gy + sepY * CONFIG.spacing_goal_push_m
                    mimita.npc.request_goal(id, {
                        kind = "reach",
                        x = gx,
                        y = gy,
                        z = target.z,
                        tolerance = 0.75,
                        duration_seconds = CONFIG.goal_duration_seconds,
                        label = "tdm_approach",
                    })
                    policy.nextGoalTick = tick + CONFIG.goal_refresh_ticks
                end
            else
                -- Close range: Luau owns the orbit input. The previous bounded
                -- script input expires before the next far-range goal drives.
                if policy.mode ~= "orbit" then
                    policy.mode = "orbit"
                    policy.nextGoalTick = 0
                end
                policy.stuckWindows = 0
                local sign = ((policy.slot + math.floor(tick / CONFIG.strafe_turn_ticks)) % 2 == 0) and 1.0 or -1.0
                local moveX = -uy * sign
                local moveY = ux * sign
                if distance < CONFIG.separate_distance_m then
                    moveX = moveX - ux * 0.8
                    moveY = moveY - uy * 0.8
                end
                local sepX, sepY = spacingVector(actor, living, states)
                moveX = moveX + sepX
                moveY = moveY + sepY
                local len = math.sqrt(moveX * moveX + moveY * moveY)
                if len > 0.001 then
                    moveX = moveX / len
                    moveY = moveY / len
                end
                local jump = ((tick + id * 17) % (CONFIG.jump_period_ticks + (id % 41) * 5)) == 0
                mimita.npc.set_move_input(id, {
                    x = clamp(moveX, -1.0, 1.0),
                    y = clamp(moveY, -1.0, 1.0),
                    jump = jump,
                    look_pitch_deg = -4.0,
                    look_yaw_deg = 0.0,
                    duration_seconds = CONFIG.orbit_input_seconds,
                })
            end
            mimita.npc.set_combat(id, {
                target_id = targetId,
                fire = distance <= CONFIG.fire_distance_m,
                duration_seconds = CONFIG.input_seconds,
            })
        else
            policy.mode = ""
            policy.stuckWindows = 0
            policy.nextGoalTick = 0
            policy.lastX, policy.lastY = actor.x, actor.y
            mimita.npc.set_combat(id, {
                target_id = 0,
                fire = false,
                duration_seconds = CONFIG.input_seconds,
            })
        end
    end
    for id, _ in pairs(npcPolicy) do
        if not present[id] then
            npcPolicy[id] = nil
            npcTargetLoad[id] = nil
        end
    end
end

local function ensureClaims(living)
    -- Claim every available actor before the next pose refresh.
    for i = 1, #living do
        local id = living[i]
        if not claimed[id] then
            local info = mimita.animation.rig_info(id)
            if info and info.nodes then
                local present = {}
                for n = 1, #info.nodes do
                    local nodeName = info.nodes[n]
                    if type(nodeName) == "table" then nodeName = nodeName.name end
                    present[nodeName] = true
                end
                local filter = CONFIG.claim_parts
                local allowed = nil
                if filter and #filter > 0 then
                    allowed = {}
                    for n = 1, #filter do allowed[filter[n]] = true end
                end
                local names = {}
                for n = 1, #POSE_NODES do
                    local nodeName = POSE_NODES[n]
                    if present[nodeName] and (not allowed or allowed[nodeName]) then
                        names[#names + 1] = nodeName
                    end
                end
                if #names > 0 then
                    local revision = mimita.animation.claim(
                        id, allowed and { parts = filter } or nil)
                    if revision > 0 then
                        claimed[id] = revision
                        rigNodes[id] = names
                    end
                end
            end
        end
    end
end

local lastPoseAlive = {}
local function submitAuthoredPose(id, names, poseTick, wave, dead, blendTicks)
    local parts = {}
    for n = 1, #names do
        local nodeName = names[n]
        local phase = poseTick * 0.12 + (id % 5) * 0.4 + n * 0.6
        local amount = CONFIG.limb_amplitude_deg * math.sin(phase)
        if dead then
            -- Luau-authored death hold: the fully claimed actor stays owned
            -- through death; no legacy ragdoll/death root may take over.
            if nodeName == "torso" then
                parts[nodeName] = { rotation = { 68.0, 0.0, wave * 2.0 } }
            elseif nodeName == "head" then
                parts[nodeName] = { rotation = { -18.0, 0.0, 0.0 } }
            elseif nodeName == "leftArm" then
                parts[nodeName] = { rotation = { 0.0, 0.0, 55.0 } }
            elseif nodeName == "rightArm" then
                parts[nodeName] = { rotation = { 0.0, 0.0, -55.0 } }
            elseif nodeName == "leftLeg" then
                parts[nodeName] = { rotation = { 22.0, 0.0, 0.0 } }
            elseif nodeName == "rightLeg" then
                parts[nodeName] = { rotation = { -22.0, 0.0, 0.0 } }
            end
        elseif nodeName == "leftArm" then
            parts[nodeName] = { rotation = { 0.0, 0.0, amount } }
        elseif nodeName == "rightArm" then
            parts[nodeName] = { rotation = { 0.0, 0.0, -amount } }
        elseif nodeName == "leftLeg" then
            parts[nodeName] = { rotation = { amount * 0.7, 0.0, 0.0 } }
        elseif nodeName == "rightLeg" then
            parts[nodeName] = { rotation = { -amount * 0.7, 0.0, 0.0 } }
        elseif nodeName == "head" then
            parts[nodeName] = { rotation = { amount * 0.25, wave * 3.0, 0.0 } }
        elseif nodeName == "torso" then
            parts[nodeName] = { rotation = { 0.0, 0.0, wave * 2.0 } }
        end
    end
    if next(parts) == nil then return end
    local options = { parts = parts }
    if blendTicks and blendTicks > 0 then
        options.blend_ticks = blendTicks
    end
    mimita.animation.set_pose(id, options)
end

local function applyLimbPoses(living)
    -- The server clock survives script reloads, keeping the phase continuous.
    local poseTick = math.floor(mimita.world.get_time() * 60.0 + 0.5)
    local wave = math.sin(poseTick * 0.12)
    local alive = {}
    for i = 1, #living do
        local id = living[i]
        alive[id] = true
        local names = rigNodes[id]
        if claimed[id] and names then
            local changed = lastPoseAlive[id] == false
            lastPoseAlive[id] = true
            submitAuthoredPose(id, names, poseTick, wave, false, changed and 8 or 0)
        end
    end
    for id, _ in pairs(claimed) do
        if not alive[id] then
            local names = rigNodes[id]
            if names then
                local state = mimita.actor.get_state(id)
                if state then
                    local changed = lastPoseAlive[id] == true
                    lastPoseAlive[id] = false
                    submitAuthoredPose(id, names, poseTick, wave, true, changed and 8 or 0)
                end
            end
        end
    end
end

-- Luau-owned team assignment and capacity (R-TDM-LUAU-LIFECYCLE-01).
local teamAssignments = {}
local function syncTeamAssignments()
    local ids = mimita.world.find_actors({ kind = "actor" })
    table.sort(ids)
    local present = {}
    for i = 1, #ids do present[ids[i]] = true end
    for id, _ in pairs(teamAssignments) do
        if not present[id] then teamAssignments[id] = nil end
    end
    local cap = CONFIG.match.team_capacity
    local redCap = tonumber(cap.red) or 5
    local blueCap = tonumber(cap.blue) or 5
    local counts = { [0] = 0, [1] = 0 }
    for _, team in pairs(teamAssignments) do
        counts[team] = (counts[team] or 0) + 1
    end
    for i = 1, #ids do
        local id = ids[i]
        if teamAssignments[id] == nil then
            local redRoom = counts[0] < redCap
            local blueRoom = counts[1] < blueCap
            local team
            if redRoom and blueRoom then
                team = counts[0] <= counts[1] and 0 or 1
            elseif blueRoom then
                team = 1
            elseif redRoom then
                team = 0
            else
                team = counts[0] <= counts[1] and 0 or 1
            end
            teamAssignments[id] = team
            counts[team] = (counts[team] or 0) + 1
        end
    end
end

local function teamAssignmentPayload()
    local payload = {}
    for id, team in pairs(teamAssignments) do
        payload[tostring(id)] = team
    end
    return payload
end

-- Luau-owned TDM match lifecycle, team score, timer, result and respawn
-- policy. Native code applies roster/spawn/freeze/replication primitives.
local match = {
    phase = "intermission",
    timer = CONFIG.match.intermission_seconds,
    red = 0,
    blue = 0,
    round = 0,
    winner = -1,
    over = false,
    dirty = true,
}

local function commitMatch(dirtyOnly)
    if dirtyOnly and not match.dirty then return end
    mimita.game.commit_match({
        phase = match.phase,
        red_score = match.red,
        blue_score = match.blue,
        round = match.round,
        phase_timer_seconds = match.timer,
        winner_team = match.winner,
        match_over = match.over,
        respawn_seconds = CONFIG.match.respawn_seconds,
        goal_value = CONFIG.match.goal_value,
        time_limit_seconds = CONFIG.match.time_limit_seconds,
        team_capacity = CONFIG.match.team_capacity,
        team_assignments = teamAssignmentPayload(),
    })
    match.dirty = false
end

local function hasHumanPlayer()
    local players = mimita.world.find_actors({ kind = "player" })
    return #players > 0
end

local function setMatchPhase(phase, timer)
    match.phase = phase
    match.timer = timer
    match.dirty = true
end

local function scoreKill(killerId, victimId)
    if match.phase ~= "active" then return end
    local killer = mimita.actor.get_state(killerId)
    local victim = mimita.actor.get_state(victimId)
    if not killer or not victim then return end
    local kt, vt = killer.team, victim.team
    if kt == nil or vt == nil or kt < 0 or vt < 0 or kt == vt then return end
    if kt == 0 then match.red = match.red + 1
    elseif kt == 1 then match.blue = match.blue + 1
    else return end
    match.dirty = true
    if match.red >= CONFIG.match.goal_value or match.blue >= CONFIG.match.goal_value then
        match.winner = match.red >= CONFIG.match.goal_value and 0 or 1
        match.over = true
        setMatchPhase("results", CONFIG.match.results_seconds)
    end
    commitMatch(false)
end

mimita.reward.on_kill(function(record)
    if mimita.game.mode() ~= "tdm" or not record then return end
    scoreKill(tonumber(record.killer) or 0, tonumber(record.victim) or 0)
end)

local function stepMatch(dt)
    match.timer = math.max(0.0, match.timer - dt)
    if match.phase == "intermission" then
        if match.timer <= 0.0 and hasHumanPlayer() then
            match.red = 0
            match.blue = 0
            match.winner = -1
            match.over = false
            match.round = match.round + 1
            setMatchPhase("countdown", CONFIG.match.countdown_seconds)
        end
    elseif match.phase == "countdown" then
        if match.timer <= 0.0 then
            setMatchPhase("go", CONFIG.match.go_seconds)
        end
    elseif match.phase == "go" then
        if match.timer <= 0.0 then
            setMatchPhase("active", CONFIG.match.time_limit_seconds)
        end
    elseif match.phase == "active" then
        if match.timer <= 0.0 or match.red >= CONFIG.match.goal_value or match.blue >= CONFIG.match.goal_value then
            match.winner = match.red > match.blue and 0 or (match.blue > match.red and 1 or -1)
            match.over = true
            setMatchPhase("results", CONFIG.match.results_seconds)
        end
    elseif match.phase == "results" then
        if match.timer <= 0.0 then
            match.winner = -1
            match.over = false
            setMatchPhase("intermission", CONFIG.match.intermission_seconds)
        end
    end
end

-- Luau-owned map selection/voting (R-TDM-LUAU-LIFECYCLE-01). The script
-- opens a vote each intermission, reads the native tally, chooses the
-- plurality winner (candidate order breaks ties), records the result and
-- requests the authoritative map change. Clients vote through the client
-- script UI and replicated snapshot.
local lastMapVoteRound = nil
-- Keep the bundled creation on its authored map across public rounds.
local function isHostedTdmCreation()
    local state = mimita.game.match_state()
    return state and state.map == "tdm-luau"
end
local function buildVoteCandidates()
    local candidates = {}
    local seen = {}
    local function add(mapId)
        if type(mapId) ~= "string" or mapId == "" or seen[mapId] then return end
        if #candidates >= 8 then return end
        seen[mapId] = true
        candidates[#candidates + 1] = mapId
    end
    for i = 1, #CONFIG.maps do add(CONFIG.maps[i]) end
    if mimita.game.project_maps then
        local ok, projects = pcall(mimita.game.project_maps)
        if ok and type(projects) == "table" then
            for i = 1, #projects do
                local entry = projects[i]
                if type(entry) == "table" then
                    add(entry.map_id or (entry.id and ("project:" .. tostring(entry.id))))
                end
            end
        end
    end
    return candidates
end

local function ensureMapVote()
    if isHostedTdmCreation() then return end
    if match.phase ~= "intermission" then return end
    local candidates = buildVoteCandidates()
    if #candidates == 0 then return end
    -- Keep the startup map for the pre-match intermission so joining clients
    -- share the launch map; vote for the next map after each completed round.
    if match.round < 1 then return end
    if lastMapVoteRound == match.round then return end
    lastMapVoteRound = match.round
    local ok = mimita.game.start_map_vote(candidates, CONFIG.match.map_vote_seconds)
    mimita.log.info("TDM Luau map vote open round=" .. tostring(match.round) ..
        " maps=" .. tostring(#candidates) .. " accepted=" .. tostring(ok) ..
        " candidates=" .. table.concat(candidates, ","))
    if not ok then
        local fallback = candidates[((match.round or 0) % #candidates) + 1]
        local applied = mimita.game.request_map(fallback)
        mimita.log.warn("TDM Luau map vote fallback pick " .. tostring(fallback) ..
            " round=" .. tostring(match.round) .. " applied=" .. tostring(applied))
    end
end

local function updateMapVote()
    if isHostedTdmCreation() then return end
    -- The vote can outlive a short intermission (map_vote_seconds > remaining
    -- intermission time), so finish/apply it in whatever phase it expires in.
    local state = mimita.game.map_vote_state()
    if not state or not state.active then return end
    local remaining = tonumber(state.remaining_seconds) or 0.0
    if not state.expired and remaining > 0.0 then return end
    local candidates = state.candidates or {}
    local tally = state.tally or {}
    local currentMap = nil
    local matchState = mimita.game.match_state()
    if matchState then currentMap = matchState.map end
    local bestCount = -1
    for i = 1, #candidates do
        local count = tonumber(tally[candidates[i]]) or 0
        if count > bestCount then bestCount = count end
    end
    local bestMap = nil
    if bestCount <= 0 then
        -- No votes: rotate to the next configured map instead of re-loading
        -- the current map. Candidate order remains the deterministic policy.
        local currentIndex = nil
        for i = 1, #candidates do
            if candidates[i] == currentMap then currentIndex = i break end
        end
        local nextMap = currentIndex
            and candidates[(currentIndex % #candidates) + 1]
            or candidates[1]
        for i = 1, #candidates do
            if candidates[i] == nextMap then bestMap = nextMap break end
        end
        if not bestMap and #candidates > 0 then
            bestMap = candidates[1]
            if bestMap == currentMap and #candidates > 1 then
                bestMap = candidates[2]
            end
        end
        bestCount = 0
    else
        -- Lowest candidate index wins ties, preferring a map different from
        -- the current map so a tie does not trigger a redundant reload.
        for i = 1, #candidates do
            local mapId = candidates[i]
            if (tonumber(tally[mapId]) or 0) == bestCount and mapId ~= currentMap then
                bestMap = mapId
                break
            end
        end
        if not bestMap then
            for i = 1, #candidates do
                if (tonumber(tally[candidates[i]]) or 0) == bestCount then
                    bestMap = candidates[i]
                    break
                end
            end
        end
    end
    if not bestMap then bestMap = candidates[1] or CONFIG.maps[1] end
    local finished = mimita.game.finish_map_vote(bestMap, "plurality")
    local applied = false
    if bestMap ~= currentMap then
        applied = mimita.game.request_map(bestMap)
    end
    mimita.log.info("TDM Luau map vote selected " .. tostring(bestMap) ..
        " current=" .. tostring(currentMap) ..
        " votes=" .. tostring(bestCount) ..
        " round=" .. tostring(match.round) ..
        " finish=" .. tostring(finished) .. " applied=" .. tostring(applied))
end

mimita.game.on_round_phase(function(phase)
    if mimita.game.mode() ~= "tdm" or not phase then return end
    mimita.log.info("TDM Luau phase " .. tostring(phase.phase) ..
        " round=" .. tostring(phase.round))
end)

mimita.on_tick(function()
    if mimita.game.mode() ~= "tdm" then return end
    tick = tick + 1
    syncTeamAssignments()
    stepMatch(1.0 / 60.0)
    ensureMapVote()
    updateMapVote()
    commitMatch(not (tick % 6 == 0))
    ensurePolicy()
    ensureWeapons()
    local living, states = livingActors()
    if tick % 6 == 0 then ensureBeam(living, states) end
    if not loggedReady and #living > 0 and movementPolicyCleared then
        loggedReady = true
        mimita.log.info("TDM Luau control active actors=" .. tostring(#living) ..
            " movement_preset=source")
    end
    if tick >= nextDecisionTick then
        nextDecisionTick = tick + CONFIG.npc_refresh_ticks
        updateNpcDecisions(living, states)
    end
    ensureClaims(living)
    if tick >= nextPoseTick then
        nextPoseTick = tick + CONFIG.pose_refresh_ticks
        applyLimbPoses(living)
    end
end)
