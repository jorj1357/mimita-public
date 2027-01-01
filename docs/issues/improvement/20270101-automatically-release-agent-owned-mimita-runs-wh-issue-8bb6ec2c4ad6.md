# issue-8bb6ec2c4ad6: Automatically release agent-owned MiMITA runs when work ends

## Human report (verbatim, immutable)

> hwot o amek it so like as soon as a mimimta process that ai starts  it not needed that it auto kills  bc like i go into task  mamagner and i go kill them  but then eedto auto  so resource pressure


## Agent suggestion

### 2027-01-01T04:51:03.536Z — process-auto-cleanup

Implemented session-bound isolated-run release via the existing verified dev-loop stop path. Four focused ownership/routing tests and Python compilation passed. No live game was started or stopped under current CPU pressure. Existing unbound runs and sessions without a recorded end remain unverified and untouched. Real process-exit proof remains open.
