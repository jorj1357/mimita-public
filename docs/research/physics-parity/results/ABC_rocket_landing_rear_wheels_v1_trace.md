# Physics experiment report: ABC_rocket_landing_rear_wheels_v1_trace

- Oracle verdict: **PASS** (0 failures / 4032 rows, 0 evidence gaps)
- Selectors: `{"align_suspension_relative_velocity_threshold": true, "sample_friction_curve_at_wheel_hardpoint": true, "calculate_friction_effective_mass_at_contact": true}`
- Low-dot suspension rows: 0 (0 with relVel zero)
- Hardpoint curve rows: 1344 / 1344
- Contact-lever mass rows: 1344 / 1344 (flat ground: 738)
- Max errors: `{"clip_inv": 5.9604641222676946e-08, "rel_vel_mps": 2.4609757032223456e-07, "curve_velocity_mps": 1.9600364709049245e-07, "curve_input": 2.995862884158651e-09, "impulse_n_s": 9.890751595520442e-08, "effective_mass_kg": 3.8133961481889855e-06}`
- Landings: 4, edge: 2, bounce: 0, penetration: 0, out_of_world: 0
- Stick rows: 0 (zero contact: 0)
- Wall samples: 0 (grounded: 0)
- Powerslide: `{"samples": 0}`
- Counterfactuals: `{"a_low_dot_rows": 0, "a_max_abs_rel_vel_delta_mps": 0.0, "a_mean_abs_damping_impulse_delta_ns": 0.0, "a_max_abs_damping_impulse_delta_ns": 0.0, "b_comparable_rows": 1344, "b_mean_abs_side_delta_mps": 0.0004850362002602799, "b_max_abs_side_delta_mps": 0.009491537324771662, "b_mean_abs_curve_input_delta": 2.5640951574819552e-06, "b_max_abs_curve_input_delta": 0.0004976881391774088, "c_flat_rows": 1080, "c_mean_effective_mass_ratio_contact_over_projected": 1.292643581066993, "c_max_effective_mass_ratio": 1.7065366535394537}`

