# issue-c3e55bcb26e8: RagdollReplicationState fixed-delay sample returns target when t precedes prevMs

## Human report (verbatim, immutable)

> Observed during primitive-actor two-client proof run 20261231_184259: anim.primitive.pose.applied samples jumped up to 60.6 deg (781.6 deg/s) on client-01 and 67.9 deg (977.4 deg/s) on client-02 between consecutive 15 Hz samples even though the server script's fastest channel is ~350 deg/s.

