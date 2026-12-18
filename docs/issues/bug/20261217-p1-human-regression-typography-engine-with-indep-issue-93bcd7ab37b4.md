# issue-93bcd7ab37b4: P1 human regression: typography engine with independent text scaling

## Human report (verbatim, immutable)

> Text throughout MiMITA is too small and difficult to read. Text appears to remain disproportionately small despite increased UI scale.


## Wave 2 verification update — 2026-12-17T19:45:00-05:00

Agent: `human-usability-wave`. Dynamic `droid-sans` family added from bundled Apache-2.0 `DroidSans.ttf` via stb_truetype 64px rasterized mipmapped linear atlas normalized to 48px metrics. Gen1381 v2 run `20261218_003842` PASS 13/13: console live switch persisted, Lua text_scale 1.25 + body 20, metrics resolved line heights body 25/heading 30/legacy 14/button 20/label 20/small 17.5. Bitmap default/noto-serif-cjk retained.
