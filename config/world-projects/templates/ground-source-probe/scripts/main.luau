-- @bind world
-- @capabilities motion.set_policy
-- R-MOVE-GROUND-DIRECT-01: flat-ground and airborne policy probe.
mimita.motion.set_policy({
    movement = {
        mode = "source",
        ground_direction_mode = "source",
        ground_speed = 20.0,
        ground_acceleration = 7.0,
        friction = 6.0,
        air_acceleration = 1.2,
        air_max_wishspeed = 1.2,
        air_speed_gain_multiplier = 1.0,
        jump_velocity = 7.5,
        gravity = -20.0,
        auto_bhop = true,
        dash = true,
    },
})
