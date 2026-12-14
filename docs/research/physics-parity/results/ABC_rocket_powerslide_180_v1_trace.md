# Physics experiment report: ABC_rocket_powerslide_180_v1_trace

- Oracle verdict: **PASS** (0 failures / 24108 rows, 0 evidence gaps)
- Selectors: `{"align_suspension_relative_velocity_threshold": true, "sample_friction_curve_at_wheel_hardpoint": true, "calculate_friction_effective_mass_at_contact": true}`
- Low-dot suspension rows: 0 (0 with relVel zero)
- Hardpoint curve rows: 8036 / 8036
- Contact-lever mass rows: 8036 / 8036 (flat ground: 3270)
- Max errors: `{"clip_inv": 5.9594665202666874e-08, "rel_vel_mps": 5.380957135425746e-08, "curve_velocity_mps": 9.179734110631443e-07, "curve_input": 6.779109473775691e-08, "impulse_n_s": 1.6782411549343124e-06, "effective_mass_kg": 3.813144843434202e-06}`
- Landings: 2, edge: 0, bounce: 0, penetration: 0, out_of_world: 0
- Stick rows: 0 (zero contact: 0)
- Wall samples: 0 (grounded: 0)
- Powerslide: `{"samples": 152, "entry_speed_mps": 0.137149378657341, "max_abs_yaw_rate_rad_s": 1.8395931720733643, "mean_yaw_rate_rad_s": -1.3676446637314257, "max_abs_lateral_speed_mps": 4.145238399505615, "mean_speed_mps": 5.87430862984375, "max_handbrake": 1.0}`
- Counterfactuals: `{"a_low_dot_rows": 0, "a_max_abs_rel_vel_delta_mps": 0.0, "a_mean_abs_damping_impulse_delta_ns": 0.0, "a_max_abs_damping_impulse_delta_ns": 0.0, "b_comparable_rows": 8036, "b_mean_abs_side_delta_mps": 0.001993299818691117, "b_max_abs_side_delta_mps": 0.0077861507848524525, "b_mean_abs_curve_input_delta": 0.00018625073093089914, "b_max_abs_curve_input_delta": 0.03139158460440454, "c_flat_rows": 3310, "c_mean_effective_mass_ratio_contact_over_projected": 1.2831024848774026, "c_max_effective_mass_ratio": 1.7065366535394537}`

