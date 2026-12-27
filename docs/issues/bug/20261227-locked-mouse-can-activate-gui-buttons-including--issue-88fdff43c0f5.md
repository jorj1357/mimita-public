# issue-88fdff43c0f5: Locked mouse can activate GUI buttons including the music player

## Human report (verbatim, immutable)

> And also if your mouse is locked, you can still press buttons on the screen like if it was unlocked. And that's not good. So we need to make it so if your mouse is locked, you can't open the music player on accident and press buttons because that's what I was doing. And you can't do that. So we need like GUI, like button pass through. And this also relates to like making the GUI again in Lua instead of having it be C++ and JSON. So that too, can you make an issue about this stuff so like we just know at least?


## User context

### 2026-12-27T01:12:34.371Z — issue-audio-gui-intake

<!-- user-context:ctx-9d970bb9049d -->
Context: `ctx-9d970bb9049d`
Source reference: `codex-20261227-audio-gui-report-01`

```text
Whenever the hot reload happens and you're playing music, it, excuse me, it plays the music from the old version in the new version. And so you get two songs playing at the same time and it's not good. And so what we need to do is note this as an issue and separate the two. And also if your mouse is locked, you can still press buttons on the screen like if it was unlocked. And that's not good. So we need to make it so if your mouse is locked, you can't open the music player on accident and press buttons because that's what I was doing. And you can't do that. So we need like GUI, like button pass through. And this also relates to like making the GUI again in Lua instead of having it be C++ and JSON. So that too, can you make an issue about this stuff so like we just know at least?
```

## Agent suggestion

### 2026-12-27T01:12:34.893Z — issue-audio-gui-intake

Related Luau GUI migration issue issue-abf78ac324d9. Keep pointer ownership in the shared input layer so both native and Luau widgets respect locked gameplay cursor state. Existing spec states one interactive UI pass per frame (guiv2.md Interactive Input Ownership). Live client PID 19264 journal tail contains ui.mouse_edge_rearmed for game-debug-overlay, which does not establish locked state or music-player activation. Reproduction remains unverified.
