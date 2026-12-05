# issue-a6be56f9d9fe: MiMITA client burns 20-33 percent CPU while minimised, independent of maxframes and VSync

## Human report (verbatim, immutable)

> we havnt touched maxframes or vsync for months, this is a new issue, cpu usage / maxframes at 240 = cpu usage at 25 percent / setting maxframes to like 123123123 cpu usage still is high / maxframes set to 10 cpuusage is 21 to 23 cpu usage but still huge / mimtia minimized , cpu is at 25-32 percent usage for mimtia client still / it was running at like 0% a month ago


## Agent suggestion

### 2026-12-04T15:03:05.877Z — codex-playtest-followup

Read-only host sample on 2026-12-04: 12 logical CPUs, 16,802,918,400 bytes physical RAM. At 14:55Z, physical memory used was 94.9%; the creator reported Task Manager 96% memory and 93% CPU. A five-second process sample at 14:55Z measured total host CPU 82.5%. Whole-machine-normalized process CPU: TDM PID 16928 7.06% (84.7% of one logical CPU), RL NPC Dev client PID 17596 11.38% (136.6% of one core), its server PID 23584 1.56% (18.8% of one core), and OpenCode PIDs 17680 3.07%, 3664 2.99%, 33788 1.67%, 33652 1.59%, 22388 1.38%; remaining sampled OpenCode processes were lower. TDM command line names map dust2cyberiav4 and team_deathmatch, but passes --npcs 1 and evidence-watch has no journal, so this is not proof of the reported TDM 5v5 workload or its 33-46 Hz. The separate RL pair is run 20261204_143456, build ID 2026-12-03T23:03:43.407242Z:7a2d3a53cbe14c16f733d627dd4732c74e097dcd23a8ea8f9c1db17b83f1635f, and is agent-owned; untouched. Dev-loop reports published_stale with a pending batch. No bun.exe process appeared in the sample; the OpenCode processes exact task/chat ownership remains unknown. This supports resource pressure at that moment but does not establish it caused the TDM tick deficit.

## Agent suggestion

### 2026-12-04T15:09:10.803Z — codex-playtest-followup

Correction to the earlier host sample note: the process CPU values are from a five-second process delta around 14:55Z; the exact endpoint was not retained. The host total CPU value 82.5% was separately read from the last one-second Windows Processor counter sample at 2026-12-04T14:59:57Z, not from the process sample and not a five-second average. Physical memory 94.9% was observed around 14:55Z; timestamps are approximate unless explicitly stated. Preserve the user-reported 93% CPU and 96% memory as a separate Task Manager observation.
