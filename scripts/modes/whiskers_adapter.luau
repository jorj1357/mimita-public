-- @bind world
-- @capabilities vehicle.list, vehicle.observe, vehicle.claim_controller, vehicle.release_controller, vehicle.set_controls, vehicle.set_input_gate, vehicle.pads, vehicle.bot_config, vehicle.spawn, vehicle.despawn, ball.observe, team.set, ai.load_model, ai.create_session, ai.infer, ai.poll, ai.destroy, log.info, log.warn, world.get_time, app.now_ms
-- Whiskers V5 Luau model adapter and one-bot scheduler (issue-e861af9f7a13).
-- Generated from action-table.json by generate_luau_adapter.py; encoder is a
-- port of upstream whiskers/obs.py (ball_pred=true, opp_inputs=false).
local ACTIONS = {
  {-1.0, -1.0, 0.0, -1.0, 0.0, 0.0, 0.0, 0.0},
  {-1.0, -1.0, 0.0, -1.0, 0.0, 0.0, 0.0, 1.0},
  {-1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
  {-1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0},
  {-1.0, 1.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0},
  {-1.0, 1.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0},
  {0.0, -1.0, 0.0, -1.0, 0.0, 0.0, 0.0, 0.0},
  {0.0, -1.0, 0.0, -1.0, 0.0, 0.0, 0.0, 1.0},
  {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
  {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0},
  {0.0, 1.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0},
  {0.0, 1.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0},
  {1.0, -1.0, 0.0, -1.0, 0.0, 0.0, 0.0, 0.0},
  {1.0, -1.0, 0.0, -1.0, 0.0, 0.0, 0.0, 1.0},
  {1.0, -1.0, 0.0, -1.0, 0.0, 0.0, 1.0, 0.0},
  {1.0, -1.0, 0.0, -1.0, 0.0, 0.0, 1.0, 1.0},
  {1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
  {1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0},
  {1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0},
  {1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0},
  {1.0, 1.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0},
  {1.0, 1.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0},
  {1.0, 1.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0},
  {1.0, 1.0, 0.0, 1.0, 0.0, 0.0, 1.0, 1.0},
  {0.0, -1.0, -1.0, -1.0, -1.0, 0.0, 0.0, 0.0},
  {1.0, -1.0, -1.0, -1.0, -1.0, 0.0, 1.0, 0.0},
  {0.0, -1.0, -1.0, -1.0, 0.0, 0.0, 0.0, 0.0},
  {1.0, -1.0, -1.0, -1.0, 0.0, 0.0, 1.0, 0.0},
  {0.0, -1.0, -1.0, -1.0, 1.0, 0.0, 0.0, 0.0},
  {1.0, -1.0, -1.0, -1.0, 1.0, 0.0, 1.0, 0.0},
  {0.0, 0.0, -1.0, 0.0, -1.0, 0.0, 0.0, 0.0},
  {1.0, 0.0, -1.0, 0.0, -1.0, 0.0, 1.0, 0.0},
  {0.0, 0.0, -1.0, 0.0, -1.0, 1.0, 0.0, 1.0},
  {1.0, 0.0, -1.0, 0.0, -1.0, 1.0, 1.0, 1.0},
  {0.0, 0.0, -1.0, 0.0, 0.0, 0.0, 0.0, 0.0},
  {1.0, 0.0, -1.0, 0.0, 0.0, 0.0, 1.0, 0.0},
  {0.0, 0.0, -1.0, 0.0, 0.0, 1.0, 0.0, 1.0},
  {1.0, 0.0, -1.0, 0.0, 0.0, 1.0, 1.0, 1.0},
  {0.0, 0.0, -1.0, 0.0, 1.0, 0.0, 0.0, 0.0},
  {1.0, 0.0, -1.0, 0.0, 1.0, 0.0, 1.0, 0.0},
  {0.0, 0.0, -1.0, 0.0, 1.0, 1.0, 0.0, 1.0},
  {1.0, 0.0, -1.0, 0.0, 1.0, 1.0, 1.0, 1.0},
  {0.0, 1.0, -1.0, 1.0, -1.0, 0.0, 0.0, 0.0},
  {1.0, 1.0, -1.0, 1.0, -1.0, 0.0, 1.0, 0.0},
  {0.0, 1.0, -1.0, 1.0, 0.0, 0.0, 0.0, 0.0},
  {1.0, 1.0, -1.0, 1.0, 0.0, 0.0, 1.0, 0.0},
  {0.0, 1.0, -1.0, 1.0, 1.0, 0.0, 0.0, 0.0},
  {1.0, 1.0, -1.0, 1.0, 1.0, 0.0, 1.0, 0.0},
  {0.0, -1.0, 0.0, -1.0, -1.0, 0.0, 0.0, 0.0},
  {1.0, -1.0, 0.0, -1.0, -1.0, 0.0, 1.0, 0.0},
  {0.0, -1.0, 0.0, -1.0, 1.0, 0.0, 0.0, 0.0},
  {1.0, -1.0, 0.0, -1.0, 1.0, 0.0, 1.0, 0.0},
  {0.0, 0.0, 0.0, 0.0, -1.0, 0.0, 0.0, 0.0},
  {1.0, 0.0, 0.0, 0.0, -1.0, 0.0, 1.0, 0.0},
  {0.0, 0.0, 0.0, 0.0, -1.0, 1.0, 0.0, 1.0},
  {1.0, 0.0, 0.0, 0.0, -1.0, 1.0, 1.0, 1.0},
  {0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0},
  {1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 0.0},
  {0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0},
  {1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0, 0.0},
  {0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 0.0, 1.0},
  {1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0},
  {0.0, 1.0, 0.0, 1.0, -1.0, 0.0, 0.0, 0.0},
  {1.0, 1.0, 0.0, 1.0, -1.0, 0.0, 1.0, 0.0},
  {0.0, 1.0, 0.0, 1.0, 1.0, 0.0, 0.0, 0.0},
  {1.0, 1.0, 0.0, 1.0, 1.0, 0.0, 1.0, 0.0},
  {0.0, -1.0, 1.0, -1.0, -1.0, 0.0, 0.0, 0.0},
  {1.0, -1.0, 1.0, -1.0, -1.0, 0.0, 1.0, 0.0},
  {0.0, -1.0, 1.0, -1.0, 0.0, 0.0, 0.0, 0.0},
  {1.0, -1.0, 1.0, -1.0, 0.0, 0.0, 1.0, 0.0},
  {0.0, -1.0, 1.0, -1.0, 1.0, 0.0, 0.0, 0.0},
  {1.0, -1.0, 1.0, -1.0, 1.0, 0.0, 1.0, 0.0},
  {0.0, 0.0, 1.0, 0.0, -1.0, 0.0, 0.0, 0.0},
  {1.0, 0.0, 1.0, 0.0, -1.0, 0.0, 1.0, 0.0},
  {0.0, 0.0, 1.0, 0.0, -1.0, 1.0, 0.0, 1.0},
  {1.0, 0.0, 1.0, 0.0, -1.0, 1.0, 1.0, 1.0},
  {0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0},
  {1.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0},
  {0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0, 1.0},
  {1.0, 0.0, 1.0, 0.0, 0.0, 1.0, 1.0, 1.0},
  {0.0, 0.0, 1.0, 0.0, 1.0, 0.0, 0.0, 0.0},
  {1.0, 0.0, 1.0, 0.0, 1.0, 0.0, 1.0, 0.0},
  {0.0, 0.0, 1.0, 0.0, 1.0, 1.0, 0.0, 1.0},
  {1.0, 0.0, 1.0, 0.0, 1.0, 1.0, 1.0, 1.0},
  {0.0, 1.0, 1.0, 1.0, -1.0, 0.0, 0.0, 0.0},
  {1.0, 1.0, 1.0, 1.0, -1.0, 0.0, 1.0, 0.0},
  {0.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 0.0},
  {1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 1.0, 0.0},
  {0.0, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.0},
  {1.0, 1.0, 1.0, 1.0, 1.0, 0.0, 1.0, 0.0}
}

local FIELD_X, FIELD_Y, FIELD_Z = 4096.0, 5120.0, 2044.0
local GOAL_Y, GOAL_CENTER_Z = 5120.0, 321.0
local DODGE_WINDOW, DEMO_TIME = 1.25, 3.0
local BALL_R, GRAVITY, BALL_RESTITUTION, BALL_DRAG = 92.75, 650.0, 0.6, 0.03
local DIST, VEL, BALL_VEL, ANG, BALL_ANG = 5000.0, 2300.0, 6000.0, 5.5, 6.0
local BALL_PRED_TIMES = {0.5, 1.0, 1.5, 2.0}
local PAD_POSITIONS = {
  {0.0, -4240.0, 70.0},
  {-1792.0, -4184.0, 70.0},
  {1792.0, -4184.0, 70.0},
  {-3072.0, -4096.0, 73.0},
  {3072.0, -4096.0, 73.0},
  {-940.0, -3308.0, 70.0},
  {940.0, -3308.0, 70.0},
  {0.0, -2816.0, 70.0},
  {-3584.0, -2484.0, 70.0},
  {3584.0, -2484.0, 70.0},
  {-1788.0, -2300.0, 70.0},
  {1788.0, -2300.0, 70.0},
  {-2048.0, -1036.0, 70.0},
  {2048.0, -1036.0, 70.0},
  {0.0, -1024.0, 70.0},
  {-3584.0, 0.0, 73.0},
  {-1024.0, 0.0, 70.0},
  {1024.0, 0.0, 70.0},
  {3584.0, 0.0, 73.0},
  {0.0, 1024.0, 70.0},
  {-2048.0, 1036.0, 70.0},
  {2048.0, 1036.0, 70.0},
  {-1788.0, 2300.0, 70.0},
  {1788.0, 2300.0, 70.0},
  {-3584.0, 2484.0, 70.0},
  {3584.0, 2484.0, 70.0},
  {0.0, 2816.0, 70.0},
  {-940.0, 3308.0, 70.0},
  {940.0, 3308.0, 70.0},
  {-3072.0, 4096.0, 73.0},
  {3072.0, 4096.0, 73.0},
  {-1792.0, 4184.0, 70.0},
  {1792.0, 4184.0, 70.0},
  {0.0, 4240.0, 70.0}
}

local function clamp(x, lo, hi) if x < lo then return lo elseif x > hi then return hi else return x end end
local function vsub(a, b) return {a[1]-b[1], a[2]-b[2], a[3]-b[3]} end
local function vscale(a, s) return {a[1]*s, a[2]*s, a[3]*s} end
local function vdot(a, b) return a[1]*b[1] + a[2]*b[2] + a[3]*b[3] end
local function vcross(a, b) return {a[2]*b[3]-a[3]*b[2], a[3]*b[1]-a[1]*b[3], a[1]*b[2]-a[2]*b[1]} end
local function vnorm(a) return math.sqrt(vdot(a, a)) end
local function flip(v, orange)
    if orange then return {-v[1], -v[2], v[3]} end
    return {v[1], v[2], v[3]}
end
local function localOf(basis, v)
    return {vdot(basis[1], v), vdot(basis[2], v), vdot(basis[3], v)}
end
local function fold(x, lim)
    local period = 4.0 * lim
    local r = math.fmod(x + lim, period)
    if r < 0 then r = r + period end
    if r < 2.0 * lim then return r - lim end
    return 3.0 * lim - r
end
local function ballPath(pos, vel, t)
    local f = (1.0 - math.exp(-BALL_DRAG * t)) / BALL_DRAG
    local x = fold(pos[1] + vel[1] * f, FIELD_X - BALL_R)
    local y = fold(pos[2] + vel[2] * f, FIELD_Y - BALL_R)
    local z0 = math.max(pos[3], BALL_R)
    local vz = vel[3]
    local tb = (vz + math.sqrt(vz * vz + 2.0 * GRAVITY * (z0 - BALL_R))) / GRAVITY
    local zFree = z0 + vz * t - 0.5 * GRAVITY * t * t
    local rebound = -BALL_RESTITUTION * (vz - GRAVITY * tb)
    local s = math.max(t - tb, 0.0)
    local z = zFree
    if t >= tb then z = BALL_R + rebound * s - 0.5 * GRAVITY * s * s end
    z = clamp(z, BALL_R, FIELD_Z - BALL_R)
    return {x, y, z}
end

local function canonicalPos(p) return {-p[2] * 100.0, p[1] * 100.0, p[3] * 100.0} end
local function canonicalDir(v) return {-v[2], v[1], v[3]} end

local function padIndexFromPosition(pos)
    local X, Y = -pos[2] * 100.0, pos[1] * 100.0
    local best, bestD2 = 0, 1e30
    for i = 1, #PAD_POSITIONS do
        local dx = X - PAD_POSITIONS[i][1]
        local dy = Y - PAD_POSITIONS[i][2]
        local d2 = dx * dx + dy * dy
        if d2 < bestD2 then bestD2 = d2; best = i end
    end
    if bestD2 > 25.0 * 25.0 then return nil end
    return best
end

local function canonicalCar(obs, team)
    local c = obs.controls or {}
    local jump = 0.0
    if c.jump == true then jump = 1.0 elseif type(c.jump) == "number" then jump = clamp(c.jump, 0, 1) end
    local throttle = tonumber(c.throttle) or 0.0
    local brake = tonumber(c.brake) or 0.0
    return {
        present = true, team = team,
        pos = canonicalPos(obs.position), vel = vscale(canonicalDir(obs.velocity), 100.0),
        angvel = canonicalDir(obs.angular_velocity),
        forward = canonicalDir(obs.forward), up = canonicalDir(obs.up),
        boost = tonumber(obs.boost) or 0.0,
        on_ground = obs.on_ground == true,
        has_jumped = obs.has_jumped == true,
        has_double_jumped = obs.has_double_jumped == true,
        has_flipped = obs.has_flipped == true,
        is_jumping = obs.is_jumping == true,
        is_flipping = obs.is_flipping == true,
        can_dodge = obs.dodge_available == true,
        is_supersonic = obs.is_supersonic == true,
        is_demoed = obs.is_demoed == true,
        dodge_time_left = tonumber(obs.dodge_time_left) or 0.0,
        demo_time_left = tonumber(obs.demo_time_left) or 0.0,
        prev = {
            clamp(throttle - brake, -1.0, 1.0),
            clamp(tonumber(c.steer) or 0.0, -1.0, 1.0),
            clamp(tonumber(c.pitch) or 0.0, -1.0, 1.0),
            clamp(tonumber(c.yaw) or 0.0, -1.0, 1.0),
            clamp(tonumber(c.roll) or 0.0, -1.0, 1.0),
            jump,
            clamp(tonumber(c.boost) or 0.0, 0.0, 1.0),
            clamp(tonumber(c.handbrake) or 0.0, 0.0, 1.0),
        },
    }
end

local function encodeObservation(me, cars, selfSlot, ball, pads)
    local out, n = {}, 0
    local function push(v) n = n + 1; out[n] = v end
    local function push3(v) push(v[1]); push(v[2]); push(v[3]) end
    local orange = me.team > 0.5
    local pos = flip(me.pos, orange)
    local vel = flip(me.vel, orange)
    local angvel = flip(me.angvel, orange)
    local fwd = flip(me.forward, orange)
    local up = flip(me.up, orange)
    local right = vcross(up, fwd)
    local basis = {fwd, right, up}
    local posScale = {FIELD_X, FIELD_Y, FIELD_Z}
    local bpos = flip(ball.pos, orange)
    local bvel = flip(ball.vel, orange)
    local bang = flip(ball.angvel, orange)
    local rel = vsub(bpos, pos)
    local rvel = vsub(bvel, vel)
    local padActive, padLeft = {}, {}
    for i = 1, 34 do
        local src = i
        if orange then src = 35 - i end
        padActive[i] = pads.active[src] or 0.0
        padLeft[i] = pads.left[src] or 0.0
    end
    push(pos[1] / posScale[1]); push(pos[2] / posScale[2]); push(pos[3] / posScale[3])
    push3(vscale(vel, 1.0 / VEL)); push3(vscale(angvel, 1.0 / ANG)); push3(fwd); push3(up)
    local lv = localOf(basis, vel); local la = localOf(basis, angvel)
    push3(vscale(lv, 1.0 / VEL)); push3(vscale(la, 1.0 / ANG))
    push(me.boost / 100.0)
    local function b(v) if v then return 1.0 else return 0.0 end end
    push(b(me.on_ground)); push(b(me.has_jumped)); push(b(me.has_double_jumped))
    push(b(me.has_flipped)); push(b(me.is_jumping)); push(b(me.is_flipping))
    push(b(me.can_dodge)); push(b(me.is_supersonic)); push(b(me.is_demoed))
    push(me.dodge_time_left / DODGE_WINDOW); push(me.demo_time_left / DEMO_TIME)
    push(bpos[1] / posScale[1]); push(bpos[2] / posScale[2]); push(bpos[3] / posScale[3])
    push3(vscale(bvel, 1.0 / BALL_VEL)); push3(vscale(bang, 1.0 / BALL_ANG))
    push3(vscale(rel, 1.0 / DIST)); push3(vscale(localOf(basis, rel), 1.0 / DIST))
    push3(vscale(rvel, 1.0 / VEL)); push3(vscale(localOf(basis, rvel), 1.0 / VEL))
    push(vnorm(rel) / DIST)
    local oppGoal = {0.0, GOAL_Y, GOAL_CENTER_Z}
    local ownGoal = {0.0, -GOAL_Y, GOAL_CENTER_Z}
    push3(vscale(localOf(basis, vsub(oppGoal, pos)), 1.0 / DIST))
    push3(vscale(localOf(basis, vsub(ownGoal, pos)), 1.0 / DIST))
    for i = 1, 34 do push(padActive[i]) end
    for i = 1, 34 do push(padLeft[i] / 10.0) end
    for i = 1, 8 do push(me.prev[i]) end
    local prels, prelNorms = {}, {}
    for i = 1, 34 do
        local pp = {PAD_POSITIONS[i][1], PAD_POSITIONS[i][2], PAD_POSITIONS[i][3]}
        local d = vsub(pp, pos)
        prels[i] = localOf(basis, d); prelNorms[i] = vnorm(d)
    end
    for i = 1, 34 do push3(vscale(prels[i], 1.0 / DIST)) end
    for i = 1, 34 do push(prelNorms[i] / DIST) end
    for _, t in ipairs(BALL_PRED_TIMES) do
        local path = ballPath(bpos, bvel, t)
        push(path[1] / posScale[1]); push(path[2] / posScale[2]); push(path[3] / posScale[3])
    end
    for _, t in ipairs(BALL_PRED_TIMES) do
        local path = ballPath(bpos, bvel, t)
        push3(vscale(localOf(basis, vsub(path, pos)), 1.0 / DIST))
    end
    for slot = 1, 6 do
        if slot ~= selfSlot then
            local oth = cars[slot]
            local present = (oth and oth.present) and 1.0 or 0.0
            local o = oth or {team = -1}
            local opos = flip(o.pos or {0,0,0}, orange)
            local ovel = flip(o.vel or {0,0,0}, orange)
            local ofwd = flip(o.forward or {0,0,0}, orange)
            local oup = flip(o.up or {0,0,0}, orange)
            local mate = ((o.team == me.team) and 1.0 or 0.0) * present
            local orel = vsub(opos, pos)
            local orvel = vsub(ovel, vel)
            local oball = vsub(bpos, opos)
            local row = {present, mate}
            local function add3(v) row[#row+1]=v[1]; row[#row+1]=v[2]; row[#row+1]=v[3] end
            local function addScaled3(v, s) add3(vscale(v, s)) end
            addScaled3(orel, 1.0 / DIST); addScaled3(localOf(basis, orel), 1.0 / DIST)
            addScaled3(orvel, 1.0 / VEL); addScaled3(localOf(basis, orvel), 1.0 / VEL)
            addScaled3(ovel, 1.0 / VEL); add3(ofwd); add3(oup)
            row[#row+1] = (o.boost or 0.0) / 100.0
            row[#row+1] = (o.on_ground and 1.0 or 0.0)
            row[#row+1] = (o.can_dodge and 1.0 or 0.0)
            row[#row+1] = (o.is_supersonic and 1.0 or 0.0)
            row[#row+1] = (o.is_demoed and 1.0 or 0.0)
            row[#row+1] = vnorm(orel) / DIST
            addScaled3(oball, 1.0 / DIST)
            row[#row+1] = vnorm(oball) / DIST
            for i = 1, #row do push(row[i] * present) end
        end
    end
    return out
end

local observationCache = {tick = nil}

local function observationSnapshot(handles, tick)
    if observationCache.tick == tick then return observationCache end
    local observations = {}
    for _, h in ipairs(handles) do
        local obs = mimita.vehicle.observe(h)
        if obs then observations[#observations + 1] = {handle = h, obs = obs} end
    end
    table.sort(observations, function(a, b) return a.handle.id < b.handle.id end)
    local cars, slots = {}, {}
    for i, entry in ipairs(observations) do
        local team = 0.0
        if entry.obs.team == "orange" then team = 1.0 end
        cars[i] = canonicalCar(entry.obs, team)
        slots[entry.handle.id] = {slot = i, generation = entry.handle.generation}
    end
    for i = #cars + 1, 6 do cars[i] = {present = false, team = -1} end
    local ball = nil
    local ballObs = mimita.ball.observe()
    if ballObs then
        ball = {
            pos = canonicalPos(ballObs.position),
            vel = vscale(canonicalDir(ballObs.velocity), 100.0),
            angvel = canonicalDir(ballObs.angular_velocity),
        }
    end
    local pads = {active = {}, left = {}}
    for i = 1, 34 do pads.active[i] = 0.0; pads.left[i] = 0.0 end
    local padList = mimita.vehicle.pads()
    if padList then
        for _, pad in ipairs(padList) do
            local idx = padIndexFromPosition(pad.position)
            if idx then
                pads.active[idx] = pad.active and 1.0 or 0.0
                pads.left[idx] = math.max(0.0, tonumber(pad.time_left) or 0.0)
            end
        end
    end
    observationCache = {tick = tick, cars = cars, slots = slots, ball = ball, pads = pads}
    return observationCache
end

local function buildObservationTensor(handles, selfHandle, tick)
    local snap = observationSnapshot(handles, tick)
    local entry = snap.slots[selfHandle.id]
    if not entry or entry.generation ~= selfHandle.generation then
        return nil, "self vehicle missing"
    end
    if not snap.ball then return nil, "ball missing" end
    local tensor = encodeObservation(snap.cars[entry.slot], snap.cars,
                                     entry.slot, snap.ball, snap.pads)
    return tensor
end

local TICK_PERIOD = 4 -- 15 Hz at 60 Hz simulation ticks
local MAX_STALE_TICKS = 8
local models = {}
local bots = {}
local failedUntil = {}
local telemetry = {
    obsSamples = 0, obsTotalMs = 0.0, obsMaxMs = 0.0,
    decodeSamples = 0, decodeTotalMs = 0.0, decodeMaxMs = 0.0,
    stale = 0, submitted = 0, lastLogTick = 0,
}
local function nowMs()
    if mimita and mimita.app and mimita.app.now_ms then
        local v = tonumber(mimita.app.now_ms())
        if v and v > 0 then return v end
    end
    return 0.0
end

local function currentTick()
    return math.floor(mimita.world.get_time() * 60.0 + 0.5)
end

local function getModel(modelId)
    if models[modelId] ~= nil then return models[modelId] end
    local model = mimita.ai.load_model(modelId)
    if model then models[modelId] = model end
    return model
end

local function releaseBot(key, rec)
    if not rec then rec = bots[key] end
    if not rec then return end
    if rec.vehicle then
        if rec.owner then mimita.vehicle.release_controller(rec.vehicle, rec.owner) end
        if rec.spawned then mimita.vehicle.despawn(rec.vehicle) end
    end
    if rec.session then mimita.ai.destroy(rec.session) end
    bots[key] = nil
end

local function spawnPose(team, slot)
    local side = (team == "orange") and 1.0 or -1.0
    local lateral = 0.0
    if slot == 2 then lateral = 2.5 elseif slot == 3 then lateral = -2.5 end
    local row = math.floor((slot - 1) / 2)
    return {side * (40.0 + row * 3.0), lateral, 0.35}
end

local function spawnBot(key, team, slot, ownerId, modelId)
    -- Load/verify the model before choosing or claiming any vehicle: a
    -- model-load error must never transfer controller ownership or spawn a car.
    local model = getModel(modelId)
    if not model then return nil end
    local owner = {kind = "bot", id = ownerId}
    local handles = mimita.vehicle.list() or {}
    local used = {}
    for _, rec in pairs(bots) do
        if rec and rec.vehicle then used[rec.vehicle.id] = true end
    end
    local chosen = nil
    local chosenObs = nil
    local bestScore = -1
    for _, h in ipairs(handles) do
        -- Explicit blue bots spawn their own car instead of claiming authored
        -- arena cars: the authored blue car is reserved for the human seat so
        -- multi-bot Vehicle Match presets auto-seat the human before kickoff.
        if team ~= "blue" and not used[h.id] then
            local obs = mimita.vehicle.observe(h)
            -- Never claim an authored blue-side car: it is reserved for the
            -- human seat; explicit blue bots spawn their own car instead.
            if obs and obs.team ~= "blue" and obs.controller and obs.controller.kind == "none" then
                local score = 1
                if team == "auto" then
                    if obs.team == "orange" then score = 2 end
                elseif obs.team == team then
                    score = 2
                end
                if score > bestScore then
                    bestScore = score
                    chosen = h
                    chosenObs = obs
                end
            end
        end
    end
    local spawned = false
    if not chosen then
        local pos = spawnPose(team, team == "blue" and (slot + 1) or slot)
        local yaw = (team == "orange") and 180.0 or 0.0
        chosen = mimita.vehicle.spawn({
            template = "octane_rl", position = pos, yaw = yaw,
            team = team,
        })
        spawned = chosen ~= nil
        chosenObs = nil
    end
    if not chosen then return nil end
    if not mimita.vehicle.claim_controller(chosen, owner) then
        if spawned then mimita.vehicle.despawn(chosen) end
        return nil
    end
    local assignedTeam = team
    if team == "auto" then
        local obs = mimita.vehicle.observe(chosen)
        assignedTeam = (obs and obs.team == "orange") and "orange" or "blue"
    else
        mimita.team.set(chosen, team)
    end
    local session = mimita.ai.create_session(model, {1, 462})
    if not session then
        releaseBot(key, {vehicle = chosen, owner = owner, spawned = spawned})
        return nil
    end
    local rec = {
        key = key, team = assignedTeam, owner = owner, ownerId = ownerId,
        vehicle = chosen, session = session, modelId = modelId, spawned = spawned,
        pendingJob = nil, pendingTick = nil, controls = nil,
    }
    bots[key] = rec
    return rec
end

local function sortedBotKeys()
    local keys = {}
    for k in pairs(bots) do keys[#keys + 1] = k end
    table.sort(keys)
    return keys
end

local function reconcile(config, tick)
    local desired = {}
    local order = {}
    if config.auto then
        local d = {key = "legacy", team = "auto", slot = 1, ownerId = 1001, modelId = "whiskers_v5"}
        desired[d.key] = d
        order[#order + 1] = d
    else
        for _, team in ipairs({"blue", "orange"}) do
            local tc = config[team]
            local count = tc and tonumber(tc.count) or 0
            local model = (tc and tc.model) or "whiskers_v5"
            if count < 0 then count = 0 end
            for slot = 1, count do
                local ownerId = ((team == "blue") and 1000 or 2000) + slot
                local d = {
                    key = team .. ":" .. tostring(slot), team = team, slot = slot,
                    ownerId = ownerId, modelId = model,
                }
                desired[d.key] = d
                order[#order + 1] = d
            end
        end
    end
    local remove = {}
    for key in pairs(bots) do
        if not desired[key] then remove[#remove + 1] = key end
    end
    table.sort(remove)
    for _, key in ipairs(remove) do releaseBot(key, bots[key]) end
    local live = {}
    for _, h in ipairs(mimita.vehicle.list() or {}) do
        live[h.id .. ":" .. h.generation] = true
    end
    for _, d in ipairs(order) do
        local rec = bots[d.key]
        if rec and rec.modelId ~= d.modelId then
            releaseBot(d.key, rec)
            rec = nil
        end
        if rec then
            if not live[rec.vehicle.id .. ":" .. rec.vehicle.generation] then
                releaseBot(d.key, rec)
                rec = nil
            end
        end
        if not rec then
            if failedUntil[d.key] == nil or tick >= failedUntil[d.key] then
                rec = spawnBot(d.key, d.team, d.slot, d.ownerId, d.modelId)
                if rec then
                    failedUntil[d.key] = nil
                    mimita.log.info("whiskers bot ready key=" .. d.key ..
                        " vehicle=" .. tostring(rec.vehicle.id) ..
                        " team=" .. tostring(rec.team) ..
                        " owner=" .. tostring(d.ownerId))
                else
                    failedUntil[d.key] = tick + 120
                end
            end
        end
    end
end

local function decodeAction(logits)
    local bestIndex, bestValue = 1, -1e30
    for i = 1, 90 do
        local v = logits[i]
        if v ~= nil and v > bestValue then
            bestValue = v
            bestIndex = i
        end
    end
    local row = ACTIONS[bestIndex]
    return {
        throttle = math.max(0.0, clamp(row[1], -1.0, 1.0)),
        brake = math.max(0.0, -clamp(row[1], -1.0, 1.0)),
        -- The Whiskers/RLBot/RocketSim action table uses the opposite sign
        -- convention for steering and attitude channels from MiMITA's
        -- VehicleInput (RocketSim maps MiMITA steer +1/right to -1). Negate
        -- the channels so the bot steers toward the observed target.
        steer = -clamp(row[2], -1.0, 1.0),
        pitch = -clamp(row[3], -1.0, 1.0),
        yaw = -clamp(row[4], -1.0, 1.0),
        roll = -clamp(row[5], -1.0, 1.0),
        jump = row[6] > 0.5,
        boost = row[7],
        handbrake = row[8],
        powerslide = row[8] > 0.5,
    }, bestIndex
end

mimita.on_tick(function()
    local config = mimita.vehicle.bot_config()
    if not config then return end
    local tick = currentTick()
    reconcile(config, tick)
    local keys = sortedBotKeys()
    if #keys == 0 then return end
    for _, key in ipairs(keys) do
        local rec = bots[key]
        if rec and rec.pendingJob ~= nil then
            local status = mimita.ai.poll(rec.pendingJob)
            if status and status.status ~= "pending" then
                rec.pendingJob = nil
                if status.status == "ready" and status.tensor then
                    local observationTick = tonumber(status.observation_tick) or rec.pendingTick or tick
                    if tick - observationTick <= MAX_STALE_TICKS then
                        local decodeStart = nowMs()
                        rec.controls = decodeAction(status.tensor)
                        local decodeMs = nowMs() - decodeStart
                        telemetry.decodeSamples = telemetry.decodeSamples + 1
                        telemetry.decodeTotalMs = telemetry.decodeTotalMs + decodeMs
                        if decodeMs > telemetry.decodeMaxMs then telemetry.decodeMaxMs = decodeMs end
                    else
                        telemetry.stale = telemetry.stale + 1
                        mimita.log.warn("whiskers discarded stale inference key=" .. key ..
                            " tick=" .. tostring(observationTick))
                    end
                elseif status.status == "failed" then
                    mimita.log.warn("whiskers inference failed key=" .. key .. ": " ..
                        tostring(status.error))
                end
            end
        end
    end
    if tick % TICK_PERIOD == 0 then
        local handles = mimita.vehicle.list()
        if handles and #handles > 0 then
            for _, key in ipairs(keys) do
                local rec = bots[key]
                if rec and rec.pendingJob == nil then
                    local obsStart = nowMs()
                    local tensor = buildObservationTensor(handles, rec.vehicle, tick)
                    local obsMs = nowMs() - obsStart
                    telemetry.obsSamples = telemetry.obsSamples + 1
                    telemetry.obsTotalMs = telemetry.obsTotalMs + obsMs
                    if obsMs > telemetry.obsMaxMs then telemetry.obsMaxMs = obsMs end
                    if tensor then
                        local job = mimita.ai.infer(rec.session, tensor)
                        if job then
                            telemetry.submitted = telemetry.submitted + 1
                            rec.pendingJob = job
                            rec.pendingTick = tick
                        end
                    end
                end
            end
        end
    end
    keys = sortedBotKeys()
    for _, key in ipairs(keys) do
        local rec = bots[key]
        if rec and rec.controls then
            mimita.vehicle.set_controls(rec.vehicle, rec.controls)
        end
    end
    if tick - telemetry.lastLogTick >= 60 and telemetry.obsSamples > 0 then
        local obsAvg = telemetry.obsTotalMs / telemetry.obsSamples
        local decAvg = telemetry.decodeSamples > 0
            and telemetry.decodeTotalMs / telemetry.decodeSamples or 0.0
        mimita.log.warn(string.format(
            "whiskers telemetry window=60t obs_samples=%d obs_avg_ms=%.4f obs_max_ms=%.4f decode_samples=%d decode_avg_ms=%.4f stale=%d submitted=%d",
            telemetry.obsSamples, obsAvg, telemetry.obsMaxMs,
            telemetry.decodeSamples, decAvg, telemetry.stale, telemetry.submitted))
        telemetry.lastLogTick = tick
        telemetry.obsSamples = 0
        telemetry.obsTotalMs = 0.0
        telemetry.obsMaxMs = 0.0
        telemetry.decodeSamples = 0
        telemetry.decodeTotalMs = 0.0
        telemetry.decodeMaxMs = 0.0
        telemetry.stale = 0
        telemetry.submitted = 0
    end
end)
