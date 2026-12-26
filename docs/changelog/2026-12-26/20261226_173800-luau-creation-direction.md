# Record Luau-first creator direction

- Session: luau-creation-direction
- Status: Documentation only

# Decision record

- Problem and evidence. The user reports confusing overlapping animation settings and requests reusable Luau animation behavior and a Luau-authored game flow.
- Alternatives. Continuing to tune scattered native and JSON settings leaves the authoring problem. Replacing engine physics and rendering with scripts duplicates shared mechanisms.
- Chosen option. Record the Luau-first authoring direction in the [scripting decision log](../../specs/mods/luau-scripting.md). Preserve shared engine owners and migrate TDM incrementally.
- Falsifiable check. A future project can import a reusable animation library and change its behavior in Luau without editing engine code. A migrated TDM can be launched through the authored menu with a selected map.
- Validation. Documentation review only. No build or runtime behavior is claimed.
