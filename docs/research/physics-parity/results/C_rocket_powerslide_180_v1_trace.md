# Physics experiment report: C_rocket_powerslide_180_v1_trace

- Oracle verdict: **PASS** (0 failures / 8952 rows, 0 evidence gaps)
- Selectors: `{"align_suspension_relative_velocity_threshold": false, "sample_friction_curve_at_wheel_hardpoint": false, "calculate_friction_effective_mass_at_contact": true}`
- Low-dot suspension rows: 3 (0 with relVel zero)
- Hardpoint curve rows: 0 / 2984
- Contact-lever mass rows: 2984 / 2984 (flat ground: 1092)
- Max errors: `{"clip_inv": 2.356260688785028e-07, "rel_vel_mps": 5.137082919048908e-07, "curve_velocity_mps": 0.0, "curve_input": 3.797302478014686e-08, "impulse_n_s": 2.0314523201392376e-06, "effective_mass_kg": 3.8124847208109713e-06}`
- Landings: 15, edge: 8, bounce: 2, penetration: 0, out_of_world: 0
- Stick rows: 0 (zero contact: 0)
- Wall samples: 49 (grounded: 4)
- Powerslide: `{"samples": 0}`
- Counterfactuals: `{"a_low_dot_rows": 3, "a_max_abs_rel_vel_delta_mps": 7.391430735588074, "a_mean_abs_damping_impulse_delta_ns": 83.55562802094407, "a_max_abs_damping_impulse_delta_ns": 83.5616634073574, "b_comparable_rows": 2984, "b_mean_abs_side_delta_mps": 0.0814809248818502, "b_max_abs_side_delta_mps": 2.5890198723889166, "b_mean_abs_curve_input_delta": 0.012712426179628646, "b_max_abs_curve_input_delta": 0.7075537290328283, "c_flat_rows": 1092, "c_mean_effective_mass_ratio_contact_over_projected": 1.3020814582057634, "c_max_effective_mass_ratio": 1.7065366535394537}`

