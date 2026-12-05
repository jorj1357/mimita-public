# issue-338a41a6453b: Two different vehicle.flip events: dodge finished and up-vector threshold share one event name

## Human report (verbatim, immutable)

> Observed while measuring a dodge (not a user report): run 20261204_045715 logged vehicle.flip at tick 17515 with fields origin/up/velocity/grounded_count (the up-vector crossed -0.55 threshold) and vehicle.flip at tick 72662 with actual_rotation_deg_total/applied_limit/air_limit (the dodge finished). Any query on event=vehicle.flip mixes both.

