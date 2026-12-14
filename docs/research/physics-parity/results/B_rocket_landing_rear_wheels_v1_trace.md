# Physics experiment report: B_rocket_landing_rear_wheels_v1_trace

- Oracle verdict: **PASS** (0 failures / 14895 rows, 0 evidence gaps)
- Selectors: `{"align_suspension_relative_velocity_threshold": false, "sample_friction_curve_at_wheel_hardpoint": true, "calculate_friction_effective_mass_at_contact": false}`
- Low-dot suspension rows: 0 (0 with relVel zero)
- Hardpoint curve rows: 4965 / 4965
- Contact-lever mass rows: 0 / 4965 (flat ground: 588)
- Max errors: `{"clip_inv": 5.9604612800967516e-08, "rel_vel_mps": 3.86150488473902e-07, "curve_velocity_mps": 9.88349619035489e-07, "curve_input": 8.597155676248747e-08, "impulse_n_s": 3.2351829446497504e-06, "effective_mass_kg": 7.597453048902025e-06}`
- Landings: 10, edge: 8, bounce: 0, penetration: 0, out_of_world: 0
- Stick rows: 4 (zero contact: 0)
- Wall samples: 73 (grounded: 7)
- Powerslide: `{"samples": 22, "entry_speed_mps": 2.593775510787964, "max_abs_yaw_rate_rad_s": 1.4028738737106323, "mean_yaw_rate_rad_s": 0.35575388778339734, "max_abs_lateral_speed_mps": 2.217033863067627, "mean_speed_mps": 4.270558758215471, "max_handbrake": 1.0}`
- Counterfactuals: `{"a_low_dot_rows": 0, "a_max_abs_rel_vel_delta_mps": 0.0, "a_mean_abs_damping_impulse_delta_ns": 0.0, "a_max_abs_damping_impulse_delta_ns": 0.0, "b_comparable_rows": 4965, "b_mean_abs_side_delta_mps": 0.09463801107003805, "b_max_abs_side_delta_mps": 2.5511188216716545, "b_mean_abs_curve_input_delta": 0.01463202900238129, "b_max_abs_curve_input_delta": 0.685118264434894, "c_flat_rows": 914, "c_mean_effective_mass_ratio_contact_over_projected": 1.2963544742783721, "c_max_effective_mass_ratio": 1.7065366535394537}`

