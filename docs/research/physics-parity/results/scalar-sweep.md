# Corrected scalar sweep

Generated from executed loop counters by `experiments/physics_differential.py`. All values are SI. The script hash and immutable source pins are in JSON. These are scalar source reproductions, not a full game or solver replay.

```json
{
  "suspension_cases": 3456,
  "suspension_unique_base_states": 864,
  "suspension_contact_counts": [
    1,
    2,
    3,
    4
  ],
  "ray_unique_patterns": 4096,
  "ray_flag_combinations_per_pattern": 8,
  "ray_expanded_cases": 32768,
  "ray_unique_pattern_differences": 3471,
  "ray_expanded_differences": 27768,
  "friction_cases": 2000,
  "friction_max_abs_impulse_difference_ns": 7.105427357601002e-15,
  "powerslide_curve_cases": 1200
}
```

Suspension damping is swept over all four actual contact-count cases using `wheelMass=180/contactCount`. Ray statistics separate unique per-wheel three-ray patterns from the 8 repeated support/wall/extension flag combinations. The Octane lever-arm cases use the current MiMITA inertia formula and actual profile wheel locations.
