# Physics experiment report: A_rocket_powerslide_180_v1_trace

- Oracle verdict: **PASS** (0 failures / 14235 rows, 0 evidence gaps)
- Selectors: `{"align_suspension_relative_velocity_threshold": true, "sample_friction_curve_at_wheel_hardpoint": false, "calculate_friction_effective_mass_at_contact": false}`
- Low-dot suspension rows: 2 (2 with relVel zero)
- Hardpoint curve rows: 0 / 4745
- Contact-lever mass rows: 0 / 4745 (flat ground: 298)
- Max errors: `{"clip_inv": 4.6520921515025293e-07, "rel_vel_mps": 8.118639502896485e-07, "curve_velocity_mps": 0.0, "curve_input": 8.038894894202286e-08, "impulse_n_s": 6.320213927324403e-06, "effective_mass_kg": 7.607516408825177e-06}`
- Landings: 29, edge: 19, bounce: 0, penetration: 0, out_of_world: 2
- Stick rows: 4 (zero contact: 0)
- Wall samples: 169 (grounded: 7)
- Powerslide: `{"samples": 21, "entry_speed_mps": 8.96082878112793, "max_abs_yaw_rate_rad_s": 1.6220757961273193, "mean_yaw_rate_rad_s": -0.6276688327391943, "max_abs_lateral_speed_mps": 6.295799732208252, "mean_speed_mps": 15.92701278414045, "max_handbrake": 1.0}`
- Counterfactuals: `{"a_low_dot_rows": 2, "a_max_abs_rel_vel_delta_mps": 0.346686989068985, "a_mean_abs_damping_impulse_delta_ns": 2.5811302553241453, "a_max_abs_damping_impulse_delta_ns": 2.582095804003378, "b_comparable_rows": 4745, "b_mean_abs_side_delta_mps": 0.17106775906708213, "b_max_abs_side_delta_mps": 4.122631844204938, "b_mean_abs_curve_input_delta": 0.01112219756975313, "b_max_abs_curve_input_delta": 0.29124181207840133, "c_flat_rows": 634, "c_mean_effective_mass_ratio_contact_over_projected": 1.2999363637141998, "c_max_effective_mass_ratio": 1.7065366535394537}`

