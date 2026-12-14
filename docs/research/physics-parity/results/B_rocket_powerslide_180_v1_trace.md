# Physics experiment report: B_rocket_powerslide_180_v1_trace

- Oracle verdict: **PASS** (0 failures / 37757 rows, 3 evidence gaps)
- Selectors: `{"align_suspension_relative_velocity_threshold": false, "sample_friction_curve_at_wheel_hardpoint": true, "calculate_friction_effective_mass_at_contact": false}`
- Low-dot suspension rows: 0 (0 with relVel zero)
- Hardpoint curve rows: 12586 / 12586
- Contact-lever mass rows: 0 / 12585 (flat ground: 432)
- Max errors: `{"clip_inv": 5.9604641222676946e-08, "rel_vel_mps": 5.840976786686269e-07, "curve_velocity_mps": 1.8532004268934088e-06, "curve_input": 8.501858406173568e-08, "impulse_n_s": 1.5117170207190611e-05, "effective_mass_kg": 7.628638314827185e-06}`
- Landings: 14, edge: 12, bounce: 2, penetration: 0, out_of_world: 0
- Stick rows: 10 (zero contact: 0)
- Wall samples: 20 (grounded: 13)
- Powerslide: `{"samples": 208, "entry_speed_mps": 5.787826061248779, "max_abs_yaw_rate_rad_s": 2.9849348068237305, "mean_yaw_rate_rad_s": -1.3312727324664593, "max_abs_lateral_speed_mps": 5.01799201965332, "mean_speed_mps": 5.873788919586402, "max_handbrake": 1.0}`
- Counterfactuals: `{"a_low_dot_rows": 0, "a_max_abs_rel_vel_delta_mps": 0.0, "a_mean_abs_damping_impulse_delta_ns": 0.0, "a_max_abs_damping_impulse_delta_ns": 0.0, "b_comparable_rows": 12583, "b_mean_abs_side_delta_mps": 0.05055889143252843, "b_max_abs_side_delta_mps": 5.251564808130771, "b_mean_abs_curve_input_delta": 0.007997853140177596, "b_max_abs_curve_input_delta": 0.6923941734072565, "c_flat_rows": 480, "c_mean_effective_mass_ratio_contact_over_projected": 1.3058009112089828, "c_max_effective_mass_ratio": 1.7065366535394537}`

