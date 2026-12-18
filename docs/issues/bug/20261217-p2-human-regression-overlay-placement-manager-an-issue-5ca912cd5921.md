# issue-5ca912cd5921: P2 human regression: overlay placement manager and music popup preference

## Human report (verbatim, immutable)

> The music player popup covers navigation arrows. The music player popup needs an enable/disable preference.


## Agent suggestion

### 2026-12-17T23:01:20.810Z — human-usability-wave

Implemented UiOverlay safe-area placement helper, music popup top-right placement avoiding essential zones, persistent popupEnabled/popupDismissed, console music_popup. Gen1371 human_usability_v1 passed preference with playing=true. Visual occlusion screenshot proof still open.

## Wave 2 verification update — 2026-12-17T19:45:00-05:00

Agent: `human-usability-wave`. Popup preference persisted independently per profile and across restart (wavea3 popupEnabled=false vs waveb3 true). Safe-area placement retained. Automated pixel-occlusion assertion beyond inspected screenshots remains open.
