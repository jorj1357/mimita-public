# Physics experiment report: baseline_rocket_powerslide_180_v1_trace

- Oracle verdict: **PASS** (0 failures / 22521 rows, 0 evidence gaps)
- Selectors: `{"align_suspension_relative_velocity_threshold": false, "sample_friction_curve_at_wheel_hardpoint": false, "calculate_friction_effective_mass_at_contact": false}`
- Low-dot suspension rows: 0 (0 with relVel zero)
- Hardpoint curve rows: 0 / 7507
- Contact-lever mass rows: 0 / 7507 (flat ground: 324)
- Max errors: `{"clip_inv": 1.0623363388972962e-07, "rel_vel_mps": 3.121062532862595e-07, "curve_velocity_mps": 0.0, "curve_input": 9.648683574337014e-08, "impulse_n_s": 5.555720825611843e-06, "effective_mass_kg": 7.62734771342366e-06}`
- Landings: 12, edge: 10, bounce: 0, penetration: 0, out_of_world: 0
- Stick rows: 20 (zero contact: 0)
- Wall samples: 58 (grounded: 24)
- Powerslide: `{"samples": 119, "entry_speed_mps": 0.13159741461277008, "max_abs_yaw_rate_rad_s": 1.909611463546753, "mean_yaw_rate_rad_s": -0.9984688140869695, "max_abs_lateral_speed_mps": 4.090163230895996, "mean_speed_mps": 4.830774293602014, "max_handbrake": 1.0}`
- Counterfactuals: `{"a_low_dot_rows": 0, "a_max_abs_rel_vel_delta_mps": 0.0, "a_mean_abs_damping_impulse_delta_ns": 0.0, "a_max_abs_damping_impulse_delta_ns": 0.0, "b_comparable_rows": 7507, "b_mean_abs_side_delta_mps": 0.1253137749664376, "b_max_abs_side_delta_mps": 2.504973191596, "b_mean_abs_curve_input_delta": 0.01672436804975062, "b_max_abs_curve_input_delta": 0.8348703138108678, "c_flat_rows": 380, "c_mean_effective_mass_ratio_contact_over_projected": 1.3153092177950096, "c_max_effective_mass_ratio": 1.7065366535394537}`

