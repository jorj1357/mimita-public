# issue-c5b7ee75005e: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-17T19:37:45.300Z — codex-avatar-menu

Direct observation from resource sampler for game-dll-20261217T192643253677Z-be3439, source .dev\build-timings\game-dll-20261217T192643253677Z-be3439.resource.jsonl. Sample index identifies the UTC position via build journal. {"sample_index":560,"sample_seconds":1.047,"elapsed_build_seconds":660.9,"host_logical_cpus":12,"host_cpu_percent":85.7,"available_memory_bytes":3242528768,"build_phase":"compile","completed":689,"total":780,"tracked":[{"pid":10860,"role":"mimita","cpu_percent_one_logical_cpu":20.9,"cpu_percent_whole_host":1.7416666666666665,"rss_bytes":66007040,"run":"20261217_192211_01","mode":"vehicle_freeplay","journal":"C:\\mimita-v9\\logs\\2026-12-17\\20261217_192211_01\\server-01\\events.jsonl","state":{"event":"game.hotness.summary","observed_utc":"2026-12-17T19:37:40.960Z","fields":{"generation":1357,"dll":29286,"npcs":0,"players":0,"server_path":"dll"}}},{"pid":17672,"role":"mimita","cpu_percent_one_logical_cpu":115.1,"cpu_percent_whole_host":9.591666666666667,"rss_bytes":143736832,"run":"20261217_192211_01","mode":null,"journal":"C:\\mimita-v9\\logs\\2026-12-17\\20261217_192211_01\\client-01\\events.jsonl","state":null}],"top_competitors":[{"pid":26572,"executable":"FL64.exe","cpu_percent_one_logical_cpu":111.5,"cpu_percent_whole_host":9.291666666666666},{"pid":28764,"executable":"pythonw.exe","cpu_percent_one_logical_cpu":98.9,"cpu_percent_whole_host":8.241666666666667},{"pid":1916,"executable":"dwm.exe","cpu_percent_one_logical_cpu":62.5,"cpu_percent_whole_host":5.208333333333333},{"pid":7444,"executable":"OpenCode.exe","cpu_percent_one_logical_cpu":45.0,"cpu_percent_whole_host":3.75},{"pid":4,"executable":"System","cpu_percent_one_logical_cpu":39.3,"cpu_percent_whole_host":3.275}]}. Inference: host contention may contribute to the long compile. Unknown: per-process causal contribution and exact client mode if absent from journal. Related feature issue issue-b901e7815787 is waiting for this build slot.

## Agent suggestion

### 2026-12-17T19:37:57.103Z — codex-avatar-menu

Resource sample 570 timing for .dev\build-timings\game-dll-20261217T192643253677Z-be3439.resource.jsonl: approximate UTC 2026-12-17T19:37:56.052000+00:00, derived from build start plus elapsed_ms. Actual sample interval 1.188 s. Build phase compile. Runtime frame cap and FPS remain unverified.
