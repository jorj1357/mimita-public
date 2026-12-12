-- @bind world
-- Physics Playground proof script (issue-5534074d9309).
local holding = nil
local distance_m = 2.0
local spawned = false
local ticks = 0
local hold_until = 0

local function do_grab(pid)
    if holding then return end
    local hit = mimita.world.raycast(pid, 10.0)
    if not hit or hit.kind ~= "part" then
        mimita.entity.spawn_part({
            player = pid, distance = 1.0, height = 1.2,
            hx = 0.75, hy = 0.75, hz = 0.75, density = 3.0,
            material = "wood"
        })
        hit = mimita.world.raycast(pid, 10.0)
    end
    if hit and hit.kind == "part" then
        distance_m = math.max(0.01, math.min(999999.0, hit.distance))
        if mimita.part.grab(pid, hit.id, {
            distance = distance_m,
            strength = 240.0,
            damping = 24.0,
            max_force = 900.0
        }) then
            holding = hit.id
            hold_until = ticks + 240
            mimita.log.warn("playground grab part " .. tostring(hit.id) ..
                " at " .. string.format("%.2f", distance_m) .. " m")
        end
    else
        mimita.log.warn("playground grab miss")
    end
end

mimita.on_tick(function()
    ticks = ticks + 1
    local players = mimita.world.find_actors({ kind = "player" })
    if #players == 0 then return end
    local pid = players[1]
    local input = mimita.player.input(pid)
    if not spawned then
        spawned = true
        local id = mimita.entity.spawn_part({
            player = pid, distance = 4.0, height = 1.2,
            hx = 0.75, hy = 0.75, hz = 0.75, density = 3.0,
            material = "wood"
        })
        mimita.log.warn("playground crate " .. tostring(id))
    end
    if input.attack_held and not holding then
        do_grab(pid)
    end
    if holding and input.scroll ~= 0 then
        distance_m = math.max(0.01, math.min(999999.0,
            distance_m + input.scroll * 0.5))
        mimita.part.set_grab_distance(pid, distance_m)
        mimita.log.warn("playground wheel " .. string.format("%.2f", distance_m))
    end
    if holding and input.grab_held then
        mimita.part.release(pid, { throw_speed = 18.0 })
        mimita.log.warn("playground throw " .. tostring(holding))
        holding = nil
    elseif holding and not input.attack_held and ticks > hold_until then
        mimita.part.release(pid)
        mimita.log.warn("playground drop " .. tostring(holding))
        holding = nil
    end
end)

mimita.on_attack(function(pid)
    do_grab(pid)
end)

mimita.on_interact(function(pid)
    if holding then
        mimita.part.release(pid, { throw_speed = 18.0 })
        mimita.log.warn("playground throw " .. tostring(holding))
        holding = nil
        return
    end
    local hit = mimita.world.raycast(pid, 50.0)
    local id = 0
    if hit and hit.kind ~= "player" and hit.distance <= 3.0 then
        id = mimita.entity.spawn_part({
            x = hit.point.x, y = hit.point.y, z = hit.point.z + 0.75,
            hx = 0.75, hy = 0.75, hz = 0.75,
            density = 30.0, material = "steel",
            shape = "box", model = "generated:crate-box"
        })
    else
        -- Proof path: drop the heavy block directly above the caller.
        id = mimita.entity.spawn_part({
            player = pid, distance = 0.0, height = 6.0,
            hx = 0.75, hy = 0.75, hz = 0.75,
            density = 30.0, material = "steel",
            shape = "box", model = "generated:crate-box"
        })
    end
    mimita.log.warn("playground heavy block " .. tostring(id) ..
        " at " .. string.format("%.1f %.1f %.1f", x, y, z))
end)
