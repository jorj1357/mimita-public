# Physics experiment report: baseline_rocket_landing_rear_wheels_v1_trace

- Oracle verdict: **PASS** (0 failures / 2172 rows, 0 evidence gaps)
- Selectors: `{"align_suspension_relative_velocity_threshold": false, "sample_friction_curve_at_wheel_hardpoint": false, "calculate_friction_effective_mass_at_contact": false}`
- Low-dot suspension rows: 39 (0 with relVel zero)
- Hardpoint curve rows: 0 / 724
- Contact-lever mass rows: 0 / 724 (flat ground: 354)
- Max errors: `{"clip_inv": 4.111837554887643e-07, "rel_vel_mps": 9.582871722813024e-07, "curve_velocity_mps": 0.0, "curve_input": 8.024294884112493e-08, "impulse_n_s": 1.0968285515389198e-06, "effective_mass_kg": 7.597453048902025e-06}`
- Landings: 18, edge: 14, bounce: 0, penetration: 0, out_of_world: 0
- Stick rows: 0 (zero contact: 0)
- Wall samples: 52 (grounded: 4)
- Powerslide: `{"samples": 0}`
- Counterfactuals: `{"a_low_dot_rows": 39, "a_max_abs_rel_vel_delta_mps": 10.85891842842102, "a_mean_abs_damping_impulse_delta_ns": 3.552730790919606, "a_max_abs_damping_impulse_delta_ns": 50.37142260527503, "b_comparable_rows": 724, "b_mean_abs_side_delta_mps": 0.1110052312709069, "b_max_abs_side_delta_mps": 2.0075975396384127, "b_mean_abs_curve_input_delta": 0.017893357540211118, "b_max_abs_curve_input_delta": 0.5429202673091902, "c_flat_rows": 354, "c_mean_effective_mass_ratio_contact_over_projected": 1.3171440055881791, "c_max_effective_mass_ratio": 1.7065366535394537}`

