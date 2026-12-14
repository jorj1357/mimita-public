# Physics experiment report: C_rocket_landing_rear_wheels_v1_trace

- Oracle verdict: **PASS** (0 failures / 10821 rows, 0 evidence gaps)
- Selectors: `{"align_suspension_relative_velocity_threshold": false, "sample_friction_curve_at_wheel_hardpoint": false, "calculate_friction_effective_mass_at_contact": true}`
- Low-dot suspension rows: 0 (0 with relVel zero)
- Hardpoint curve rows: 0 / 3607
- Contact-lever mass rows: 3607 / 3607 (flat ground: 266)
- Max errors: `{"clip_inv": 5.9604641222676946e-08, "rel_vel_mps": 3.363606415618392e-07, "curve_velocity_mps": 0.0, "curve_input": 2.491529671466708e-08, "impulse_n_s": 2.1242605825477767e-06, "effective_mass_kg": 3.814414199609928e-06}`
- Landings: 4, edge: 2, bounce: 0, penetration: 0, out_of_world: 0
- Stick rows: 0 (zero contact: 0)
- Wall samples: 2 (grounded: 0)
- Powerslide: `{"samples": 16, "entry_speed_mps": 6.012467861175537, "max_abs_yaw_rate_rad_s": 1.3836278915405273, "mean_yaw_rate_rad_s": -0.9001317201182246, "max_abs_lateral_speed_mps": 0.8730751276016235, "mean_speed_mps": 9.747706264257431, "max_handbrake": 1.0}`
- Counterfactuals: `{"a_low_dot_rows": 0, "a_max_abs_rel_vel_delta_mps": 0.0, "a_mean_abs_damping_impulse_delta_ns": 0.0, "a_max_abs_damping_impulse_delta_ns": 0.0, "b_comparable_rows": 3607, "b_mean_abs_side_delta_mps": 0.009617665947519633, "b_max_abs_side_delta_mps": 0.5204001082192518, "b_mean_abs_curve_input_delta": 0.0010681023110986406, "b_max_abs_curve_input_delta": 0.05797734917335195, "c_flat_rows": 290, "c_mean_effective_mass_ratio_contact_over_projected": 1.328382224143754, "c_max_effective_mass_ratio": 1.7065366535394537}`

