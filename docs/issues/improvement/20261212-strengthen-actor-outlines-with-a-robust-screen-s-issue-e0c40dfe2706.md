# issue-e0c40dfe2706: Strengthen actor outlines with a robust screen-space rendering method

## Human report (verbatim, immutable)

> can u make a issue where we need super ultra strng screenspace outlines instead of how we do it right now


## Agent suggestion

### 2026-12-13T00:48:45.044Z — animation-jitter-issue

2026-12-13 scope/link note: keep screen-space actor-outline rendering as its own issue, separate from animation pose jitter issue-1510df0047db because outline edge quality/temporal shimmer and actor pose interpolation have different owners and pass criteria. Reuse issue-23e49d77be9f for the existing outline-to-actor position alignment defect; the screen-space comparison must verify the outline samples the same rendered actor pose for the same frame/tick identity and must include actor motion plus camera motion so screen-space temporal stability cannot mask a stale world transform. Capture exact client events.jsonl/build/run and matched screenshots/config. Assert outline enabled and intended for the test actor, outline submission/draw result is observed during the measured window, projected contour remains within the agreed pixel-width/edge/alignment tolerance, and no stale/jittered outline-pose verdict occurs; require sufficient samples and fail/inconclusive on missing events. Exclude launch/spawn/setup frames from the measurement interval. Include a mutation that deliberately offsets/disables the outline source and ensure the assertion fails, then measure enabled-outline frame-time cost against the same-scene baseline. This is a proposal and cross-link only; no renderer or visual proof is claimed.
