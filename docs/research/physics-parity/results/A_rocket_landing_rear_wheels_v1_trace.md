# Physics experiment report: A_rocket_landing_rear_wheels_v1_trace

- Oracle verdict: **PASS** (0 failures / 27553 rows, 1 evidence gaps)
- Selectors: `{"align_suspension_relative_velocity_threshold": true, "sample_friction_curve_at_wheel_hardpoint": false, "calculate_friction_effective_mass_at_contact": false}`
- Low-dot suspension rows: 0 (0 with relVel zero)
- Hardpoint curve rows: 0 / 9184
- Contact-lever mass rows: 0 / 9184 (flat ground: 398)
- Max errors: `{"clip_inv": 5.9600292701134094e-08, "rel_vel_mps": 3.538388391177705e-07, "curve_velocity_mps": 0.0, "curve_input": 1.1098284513622048e-07, "impulse_n_s": 4.3013706942929275e-06, "effective_mass_kg": 7.6289494188586104e-06}`
- Landings: 11, edge: 7, bounce: 4, penetration: 0, out_of_world: 0
- Stick rows: 9 (zero contact: 0)
- Wall samples: 15 (grounded: 11)
- Powerslide: `{"samples": 16, "entry_speed_mps": 9.836859703063965, "max_abs_yaw_rate_rad_s": 1.7089277505874634, "mean_yaw_rate_rad_s": 0.6609729323536158, "max_abs_lateral_speed_mps": 3.235013246536255, "mean_speed_mps": 15.83851945400238, "max_handbrake": 1.0}`
- Counterfactuals: `{"a_low_dot_rows": 0, "a_max_abs_rel_vel_delta_mps": 0.0, "a_mean_abs_damping_impulse_delta_ns": 0.0, "a_max_abs_damping_impulse_delta_ns": 0.0, "b_comparable_rows": 9183, "b_mean_abs_side_delta_mps": 0.07148193739031274, "b_max_abs_side_delta_mps": 2.724029117397712, "b_mean_abs_curve_input_delta": 0.014941470833436539, "b_max_abs_curve_input_delta": 0.924269153650876, "c_flat_rows": 418, "c_mean_effective_mass_ratio_contact_over_projected": 1.3111810204657435, "c_max_effective_mass_ratio": 1.7065366535394537}`

