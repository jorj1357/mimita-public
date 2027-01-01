2026 11 05 1644 jorj TODO WE NEED A  GUI JSON CHECKER TO ENSURE THAT ALL GUI JSONS OR FILES HAVE ALL FIELDS ACTUAL WORKING AND READ AND BOUND TO SOMETIHNG, AND MKAE 1 CENTRALIZED JSON GUI DEFINTION AND MAKE ALL GUI JSON CONFIGS USE THAT 

2026 10 13 1536 jorj todo - cant press buttons, this happened like
we werere doing
bc when u die, u become spectator, and then couldnt see the cursor
so then, we do it like 
we do a fix 
matbe like 6 days ago? 
then it made it so , no sounds of hovering, and couldnt click
then we did another fix, then it was fine

but now, issue is , hover sounds do pla, but, me in 
 client=[28628]
[DEV STATUS] EVENTS: ]8;;file:///C:/mimita-v9/lo[DEV STATUS] MODE: 12 (zombie tower no npcs pure dont edit)
[DEV STATUS] BUILD: running=- latest=2191 match=False
[DEV STATUS] RUN: RUNNING uptime=00:03:02 visibility=visible
[DEV STATUS] PIDS: server=26188 client=[28628]
[DEV STATUS] EVENTS: ]8;;file:///C:/mimita-v9/lo[DEV STATUS] MODE: 12 (zombie tow
[DEV STATUS] EVENTS: ]8;;file:///C:/mimita-v9/logs/2026-10-13/20261013_193457/events.jsonl\C:\mimita

this , the menu is not working like i  hear hovering sounds but its not doing the action, buttons wont do the action e.g. leave room does nothing instaed of  putting hte leave menu menu on sceren 

so then what i do is i run the command "mainmenu" which 2026 10 13 1539 made teh mimita.exe window sa not responding, and i think alst time it just closesd the server

9 7 2026  0928 jorj - todo, add a section or explain how the entire game is DATA/COMMAND/TERMINAL driven, not gui driven. that means, gui buttons are dumb, they just call the same functions that  u can write in the command/terminal bar. so first, we should maek it work with terminal commands, and then maek the gui just call those terminal commands. that is much better overall, its like steam/valve/source engine and source engine i believe is a great example of waht to build/how to build.

9 8 226 jorj - todo explain we need to work terminal first, command line only first, then make the GUI just call those commands that work in the terminal already 

9 2 2026

- IF IT IS A GUI ELEMENT IT IS JSON HOT RELOADALBE  
  - No hardcoding gui elements EVER EVER EVER EVER EVER   
- We fixed a ui issue where each letter was drawn INDIVIDUALLY , causing horrible performance on low power devices  
  - 

# **MiMITA GUI Architecture Full Specification**

**Original goal:** 07-10-2026 / 07-19-2026  
**Updated:** 09-06-2026  
**Status:** Core GUI architecture specification

---

# **1\. Absolute GUI Rules**

MiMITA should have **one shared GUI architecture** used throughout the game.

The most important rule is:

> **IF IT IS A GUI ELEMENT, ITS PRESENTATION MUST BE JSON-DEFINED AND JSON HOT RELOADABLE.**

Do not hardcode feature-specific GUI presentation.

This applies to:

```
main menu
HUD
inventory
chat
notifications
server browser
settings
replays
avatar editor
Bomb Tag UI
damage numbers
names above players
typing indicators
debug UI
world-space UI
future GUI
```

Feature/gameplay code supplies **data and named actions**.

JSON decides how that data looks.

Example:

```
Bomb Tag code supplies:

bomb_holder_name = "Jorj1357"
bomb_ticks_remaining = 489
local_player_has_bomb = false
```

JSON decides:

```
text format
position
anchor
size
font
color
alpha
Z layer
effects
visibility
layout
animation
```

Feature code must NOT do:

```
drawText("Jorj1357 HAS THE BOMB", 500, 30);
```

The desired flow is:

```
GAME STATE
     ↓
DATA BINDINGS
     ↓
JSON GUI DEFINITION
     ↓
SHARED GUI ENGINE
     ↓
VISIBLE GUI
```

JSON may reference named actions:

```
open_play_menu
join_server
close_notification
equip_slot
send_chat
```

but JSON does not contain actual gameplay logic.

C++ owns what an action does.

JSON owns how the control invoking it is presented.

A GUI feature that visually works but cannot be edited through JSON is considered **broken**.

Adding new hardcoded feature-specific GUI presentation is a **regression**.

---

# **2\. Minimal Primitive System**

All MiMITA GUI should ultimately reduce to the smallest feasible set of shared primitives.

The core should be approximately:

```
Text
Image
Shape
Container
Input/Interaction
```

Do not create dozens of unrelated fundamental widget renderers when composition can produce the same behavior.

Higher-level concepts should be compositions.

Example:

```
Button
└── Container / Shape
    ├── Text
    └── Input behavior
```

An image button:

```
ImageButton
└── Container / Shape
    ├── Image
    ├── optional Text
    └── Input behavior
```

A notification:

```
Notification
└── Container
    ├── Shape
    ├── Image
    ├── Title Text
    ├── Body Text
    └── Button/Input
```

A server-browser entry:

```
ServerCard
└── Container
    ├── Image
    ├── Server Name
    ├── Player Count
    ├── Ping
    ├── Tags
    └── Join Button
```

Do not create:

```
BombTagTimerRenderer
NotificationRenderer
ServerCardRenderer
DamageNumberRenderer
```

when shared primitives can represent them.

## **Reusable Components**

JSON should support reusable definitions/templates.

Example concept:

```
default_button
default_scrollbar
default_notification
server_card
inventory_slot
```

Define once:

```
default_scrollbar
```

and reuse it everywhere.

A specific use may override properties:

```
default_scrollbar
    ↓
override width
override color
```

without duplicating the entire definition.

Prefer:

```
define once
reuse
override only differences
```

over copy-pasting GUI definitions.

---

# **3\. JSON, Data Binding & Named Actions**

JSON controls **100% of GUI presentation**.

Dynamic game state should enter GUI through generic data bindings.

Example conceptual JSON:

```
{
  "type": "Text",
  "text": "{bomb_holder_name} has the bomb!!!! {bomb_seconds} until it explodes!!!"
}
```

Game code supplies:

```
bomb_holder_name
bomb_seconds
```

Game code should not assemble and draw the final visual itself.

## **Bindings**

The GUI system should support reusable bindings for values such as:

```
username
health
ammo
weapon_name
server_name
player_count
ping
bomb_holder_name
bomb_ticks_remaining
notification_text
chat_message
```

Bindings represent data.

They do not define presentation.

## **Conditions**

The GUI system should support a small generic conditional system where useful.

Conceptually:

```
visible_when = local_player_has_bomb
```

or:

```
visible_when = NOT local_player_has_bomb
```

This prevents feature code from needing custom rendering branches for every UI state.

Do not turn JSON into a second programming language.

Conditions should remain small, understandable, inspectable, and deterministic.

## **Named Actions**

Interactive elements may invoke named actions.

Example:

```
{
  "action": "open_play_menu"
}
```

or:

```
{
  "action": "join_server"
}
```

JSON identifies the action.

C++ implements it.

Do not put arbitrary executable gameplay logic inside GUI JSON.

---

# **4\. Element Tree, Layout, Parenting & Z-Layers**

GUI elements should form a nested element tree.

Example:

```
MainMenu
├── Background
├── Logo
└── MenuButtons
    ├── Play
    ├── Avatar
    ├── Sign In
    ├── Settings
    ├── Replays
    └── Exit
```

Children should be able to inherit or derive appropriate transforms/layout from their parent.

Moving a parent should not require manually editing every child's absolute coordinates.

## **Parenting**

Containers should support:

```
children
parent-relative position
parent-relative scale where appropriate
clipping
visibility
opacity
Z ordering
layout
```

## **Z Layers**

Elements require explicit ordering.

Conceptually:

```
background
↓
normal UI
↓
HUD
↓
popup
↓
modal
↓
debug/inspection
```

Exact layers should be JSON/config-driven rather than scattered hardcoded ordering.

## **Layout Containers**

Long-term, support generic layout modes such as:

```
free
horizontal
vertical
grid
wrap
overlay
```

These are layout behaviors, not separate rendering systems.

Example server browser:

```
ScrollContainer
└── ServerList
    layout = vertical
    ├── ServerCard
    ├── ServerCard
    ├── ServerCard
    └── ...
```

The layout system should handle child positioning rather than requiring hundreds of manually calculated coordinates.

The creator's **Create**, **My Creations**, and Community/Server navigation
uses these shared JSON-defined UI primitives. Its actions and distinction
between local project launch and network server join are specified in
`docs/specs/creators/monster-authoring.md`; this GUI document owns presentation
and reusable layout behavior, not project or server-launch semantics.

## **Text Overflow**

Default text overflow behavior:

```
wrap
```

Other JSON-selectable modes should include:

```
wrap
clip
ellipsis
shrink-to-fit
scroll
intentional overflow
```

MiMITA's weird/brutalist visual style must not be prevented by the layout system.

The system provides behaviors.

JSON chooses them.

---

# **5\. Anchors, Scaling & Resolution Independence**

GUI must work across substantially different resolutions and aspect ratios.

Examples include:

```
640×480
1280×720
1920×1080
2560×1440
3840×2160
ultrawide
mobile displays
other future platforms
```

Do not design the architecture around one resolution.

Use:

```
anchors
normalized coordinates
relative sizing
optional pixel/unit offsets
parent-relative layout
```

Example concept:

```
anchor = bottom_right
position = normalized(1.0, 1.0)
offset = (-20, -20)
```

instead of assuming:

```
x = 1880
y = 1040
```

## **Anchors**

Support concepts such as:

```
top_left
top_center
top_right

center_left
center
center_right

bottom_left
bottom_center
bottom_right
```

and custom normalized anchors where useful.

## **User Scaling**

UI scale and text scale must remain configurable for accessibility.

A user increasing UI scale should not require completely separate menu implementations.

Layouts do NOT need to be pixel-identical across every device.

The requirement is:

> Preserve the intended information, usability, hierarchy, and interaction across supported display configurations.

### R-UI-SCALE-01 — Live global UI scale (2026-12-17)

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft-verified | native menus/HUD, shared UI widgets and Lua applications | `UiScale` + `GuiCoordinateSystem` + shared uiDrawText/uiMeasureText | resolution-only design scaling and raw pixel text scale | 2026-12-17 |

**Contract.**

- One global user scale factor owned by `src/gui/ui-scale.cpp`, clamped
  **0.50–3.00** (50%–300%), persisted to `config/gui/ui-settings.json`.
  `GuiCoordinateSystem::update` multiplies both design-to-screen scale axes by
  this factor every frame; `uiDrawText` and `uiMeasureText` multiply text pixel
  size by the same factor so text, buttons, padding, rectangles and layouts
  scale consistently and mouse hit-testing remains the inverse
  screen-to-design transform. No video-editor-specific font overrides.
- Changes apply immediately without restart or recompilation: settings slider
  (Settings → Extra → Interface, 50–300% with live preview), console command
  `ui_scale [50-300|0.5-3.0|status|reset]`, and Lua capability
  `mimita.ui.set_scale(scale)` / `mimita.ui.get_scale()`. All paths share the
  same owner and emit `ui.scale.changed` (old/new scale/percent, requested,
  clamped, source, persisted, config_path); first use emits `ui.scale.loaded`.
- **Ctrl + Mouse Wheel** adjusts the global scale in 5% steps when Ctrl is
  held. Normal wheel scrolling is unchanged when Ctrl is not held, so editor
  timeline/scroll controls keep priority. Scroll paths with no Ctrl conflict:
  main window GLFW scroll callback and game-DLL host scroll event both route
  Ctrl+wheel to `UiScale::adjustWheel`, otherwise to Terminal/UI scroll.
- Console and Lua exposure: console `ui_scale`; registry capabilities
  `ui.get_scale` and `ui.set_scale` (client+editor contexts, declared-grant
  required, bounded/clamped, persistent for set); `luau_eval` grants only those
  two UI capabilities alongside `creative.*`.
- Verification: static/mutation test `devscripts/quality/test_ui_scale.py` and
  visible scenario `devscripts/scenarios/ui_scale_v1.json` prove live scale
  events for console/Lua, persisted config, viewport-fit geometry, independent
  typography, native Main Menu → Create → Video click path into the Lua editor,
  and settings/contract wiring. Gate 2 human visual review remains separate.

<a id="r-ui-typography-01"></a>
## R-UI-TYPOGRAPHY-01 — Independent readable typography

| Field | Value |
|---|---|
| Status | implemented; runtime/human proof pending |
| Applies | native JSON widgets, Lua GUI widgets, HUD labels using shared text system |
| Owner | `src/gui/ui-typography.cpp` + shared `uiDrawText`/`uiMeasureText` |

- `config/gui/typography.json` (plus optional profile override `gui/typography.json`, saved under `%LOCALAPPDATA%/Mimita/profiles/<profile>/gui/typography.json`) owns `text_scale` (0.50–3.00), `font_family`, role sizes `body_size`, `label_size`, `button_size`, `heading_size`, `small_text_size`, and `minimum_readable_size`. Defaults are pixel-based: 16/16/16/24/14 with minimum 14.
- Registered font families: `default`/`noto-serif-cjk` (bundled 48 px bitmap atlas) and `droid-sans` (runtime `stb_truetype` rasterization of `assets/font/DroidSans.ttf` at 64 px into a mipmapped linear atlas, normalized to the shared 48 px metrics). Unknown families fall back to `default` with `ui.typography.font_fallback`.
- Supported JSON fields: `text_scale`, `typography.font_family`, `typography.body_size`, `typography.label_size`, `typography.button_size`, `typography.heading_size`, `typography.small_text_size`, `typography.minimum_readable_size`. The profile override persists the effective configuration and takes precedence over the tracked defaults file.
- Shared layout primitives (native and Lua): anchor offsets (`left/right/center`, `top/bottom/middle`), min/max width/height, viewport containment, and word-wrapped labels (`wrap=true` with a positive design width). Lua widgets parse `anchor_x`, `anchor_y`, `min_width`/`max_width`/`min_height`/`max_height`, and `wrap`; native JSON continues to use GuiCoordinateSystem design coordinates with viewport-fit geometry. Full container/flex reflow for every legacy fixed canvas remains a migration follow-up.
- One resolver (`UiTypography::resolveLegacyScale` / `resolveRoleScale`) applies interface scale, independent text scale, GLFW content-scale DPI and minimum-readable line-box clamp; draw, measure and text-height math use the same resolver. Font atlas filtering is linear.
- Live edits poll tracked and profile JSON; invalid JSON or values retain last-known-good and emit `ui.typography.reload.rejected`; valid loads/changes emit `ui.typography.loaded` / `ui.typography.changed`.
- Exposed via console `ui_typography [status|reload|text_scale <n>|font <name>|set <role> <px>]`, Lua capabilities `ui.get_typography` / `ui.set_typography`, and Settings → Extra → Interface.
- Viewport containment: `GuiCoordinateSystem` clamps geometry zoom to viewport-fit (`ui.scale.viewport_fit`) while typography scales independently. Full anchor/container/scroll reflow (>100% geometry zoom) remains a follow-up.
- Overlays (music player) use `UiOverlay::place` safe-area placement and persistent popup preference (`music_popup [on|off|status|dismiss|restore]`).

---

# **6\. Screen-Space & World-Space GUI**

The same GUI architecture should support both:

```
SCREEN SPACE
WORLD SPACE
```

Reuse primitives wherever feasible.

For example, `Text` should not require entirely separate feature-specific implementations for:

```
menu label
damage number
Bomb Tag timer
player name
typing indicator
```

Instead the element has an appropriate space/transform mode.

Conceptually:

```
Text
space = screen
```

versus:

```
Text
space = world
```

## **World-Space Examples**

World-space GUI includes:

```
damage numbers
names above players
typing indicators
Bomb Tag timer
interaction prompts
floating status indicators
world-space images
world-space shapes
future world-space buttons
```

JSON should control appropriate world-space behavior such as:

```
world position / offset
scale
rotation
face camera
maximum visible distance
fade distance
depth behavior
occlusion behavior
visible-through-walls behavior
Z/depth policy
```

A damage number should therefore be conceptually:

```
GAME:
damage = 35
hit_position = X,Y,Z

        ↓

JSON:
Text
text = "{damage}"
space = world
position = "{hit_position}"
color = ...
scale = ...
lifetime = ...
modifier = ...
```

Damage-number scale may additionally be driven by `{damage}` with configurable
anchors: 1 damage = small, 100 damage = larger, 200+ damage = largest. Shotgun
uses one aggregate number for all pellets that hit that target.

The gameplay damage system should not decide font, color, text size, or animation.

## **2D and 3D**

The architecture should be capable of representing both conventional 2D GUI and appropriate 3D/world presentation.

Do not create an unrelated second GUI architecture solely because an element exists in the world.

---

# **7\. Tick-Based Animation, Effects & Interaction**

GUI animation must be based on the MiMITA client/UI tick timeline rather than rendered FPS.

Default target:

```
60 client/UI ticks per second
```

Therefore:

```
30 FPS device
60 FPS device
144 FPS device
300 FPS device
```

all progress through the same underlying GUI animation timing.

Rendering may visually sample that timeline at different frequencies.

Game/UI behavior should not run faster merely because FPS is higher.

## **Reusable Modifiers**

Effects should be generic modifiers rather than unique widget types.

Examples:

```
sway
rainbow
pulse
glitch
hue shift
rotation
scale oscillation
position oscillation
fade
mouse avoidance
```

Modifiers should be stackable.

Example:

```
PLAY BUTTON
├── sway
├── rainbow
└── pulse
```

Do not create:

```
RainbowButton
SwayButton
RainbowSwayButton
GlitchRainbowSwayButton
```

The primitive remains a button/composition.

Effects modify properties.

## **Post-Effects**

The architecture should eventually permit configurable GUI/world presentation effects such as:

```
hue shifting
screen distortion
GUI sway
reduced motion variants
other post effects
```

These should be configurable and capable of being reduced/disabled where appropriate.

## **Element States**

Interactive elements should support generic states such as:

```
normal
hover
pressed
selected
focused
disabled
```

Each state's presentation should be JSON-defined.

Do not hardcode:

```
hover = brighten button by 20%
```

inside feature code.

## **Input**

Long-term GUI interaction should support the abstract MiMITA input/accessibility layer:

```
mouse
keyboard
controller
touch
navigation without mouse
```

Possible generic interactions include:

```
click
right click
hover
leave
hold
double click
focus
activate
controller navigation
touch
```

These map to named actions rather than embedding gameplay logic in the GUI.

## **Interactive Input Ownership**

Within a rendered frame, exactly one UI pass owns interactive mouse input.
That pass may calculate and advance button-edge state. Rendering-only passes
may observe the current state for diagnostics or presentation, but must not
consume or advance the click edge before the owning pass evaluates buttons.
This keeps hover/label overlays from making named actions such as Leave Room
appear unresponsive.

**`R-UI-TEXT-FOCUS-01` — gameplay-window text focus and search** (GUI text
focus owner)
- One owner routes typed characters and editing keys for gameplay-window text
  fields (for example the inventory search box). Input priority is terminal >
  chat > focused UI field > gameplay. Typed characters reach only the focused
  field; a key release still reaches the gameplay input sink so no movement
  key stays stuck.
- Clicking a text field focuses it. Escape unfocuses the field and closes its
  window. X closes the window only while no text field owns typing, so typing
  "x" in a search box filters rather than closes. Closing a window clears its
  field text and focus.
- Inventory search is a case-insensitive substring match over the display name
  and the item id. Results keep a stable sort by display name, then id.
  Category filters still apply on top of the search.
- Good events: `inventory.ui.search` with `query`, `matches`, `total`, `filter`,
  and `profile_revision` when the query changes; `inventory.ui.closed` for the X
  and close-button paths; `gui.window.closed` with its source for an Escape/Tab
  close; a deterministic `inventory_search <text>` command produces the same
  filtered `inventory.ui.selection` as typing.
- Bad: a typed character reaching a gameplay action while a field is focused, a
  closed window keeping focus or text, a stuck held movement key after focus
  changes, or a search that matches case-sensitively or ignores the item id.
- Evidence: issue `issue-f671d8d149fd`, user context `ctx-e762f4bc77fc`.

---

# **8\. JSON Hot Reload**

Hot reload is a core requirement, not an optional development convenience.

Desired workflow:

```
MiMITA running on monitor 1
JSON open on monitor 2

change:
position
color
size
text
effect
layout
etc.

Ctrl+S
↓
MiMITA updates
```

No:

```
rebuild
restart
leave server
rejoin
```

should be required for normal GUI presentation edits.

Hot reload must support:

```
property changes
adding elements
removing elements
changing hierarchy
changing templates/components
changing modifiers
changing layout
```

## **Safe Reload Pipeline**

Desired architecture:

```
JSON file changes
        ↓
file watcher detects change
        ↓
parse candidate
        ↓
validate candidate
        ↓
prepare update
        ↓
queue update
        ↓
next safe client/UI tick
        ↓
atomically replace affected valid GUI state
```

Do not modify active GUI halfway through rendering.

## **Broken JSON**

A malformed edit must NOT destroy the currently working GUI.

Example:

```
GOOD GUI VERSION A
        ↓
user saves malformed JSON VERSION B
        ↓
parser/validation fails
        ↓
VERSION B REJECTED
        ↓
VERSION A REMAINS ACTIVE
        ↓
useful error logged/displayed
        ↓
user fixes JSON
        ↓
VERSION C validates
        ↓
atomically switch A → C
```

Never:

```
bad JSON
↓
entire GUI disappears
```

or:

```
bad JSON
↓
MiMITA crashes
```

The last known-good configuration remains active until a replacement validates successfully.

---

# **9\. Performance, Accessibility & Regression Protection**

GUI must be designed for very low performance cost, including low-power devices.

A previous MiMITA regression rendered individual letters separately and caused severe GUI performance problems.

That behavior must not return.

## **Text Performance Invariant**

One logical text element remains one logical text element.

Per-character/per-range formatting must NOT require creating a separate independent GUI object for every character.

For example:

```
"MiMITA IS COOL"
```

may contain internal style ranges:

```
MiMITA = red
IS = bold
COOL = rainbow modifier
```

without becoming:

```
M object
i object
M object
I object
T object
A object
...
```

Prefer:

```
batched text
persistent buffers
cached layout
minimal allocations
only rebuild changed data
```

Do not:

```
parse every JSON file every frame
recreate unchanged GUI trees every frame
allocate every label every frame
remeasure unchanged text unnecessarily
split every character into independent render work
```

## **No-Hardcoding Regression**

Automated review/checking should inspect new code for GUI presentation bypasses.

Suspicious examples include:

```
drawText("PLAY", 300, 500);
```

or feature-specific code directly defining:

```
coordinates
colors
font sizes
visible strings
GUI alpha
button dimensions
GUI animation values
```

The canonical GUI renderer/parser/layout implementation itself obviously requires implementation constants and rendering code.

The rule applies to **feature-specific presentation bypassing the JSON system**.

Trace ownership before declaring a violation.

## **Accessibility**

All GUI development must follow:

```
C:\mimita-priv-v8\docs\architecture\accessibility\accessibility.md
```

Every new GUI/input/presentation feature should answer:

1. Can it be used without a mouse?  
2. Can important information be understood without relying only on color, sound, or motion?  
3. Can scale, visibility, intensity, or quality be configured?  
4. Can behavior be tested through commands or deterministic tests?  
5. Does it degrade safely on lower-capability hardware?

Important state must not be communicated through color alone.

Support over time:

```
UI scaling
font scaling
contrast controls
color accessibility
reduced motion
reduced flashes
reduced effects
keyboard navigation
controller navigation
touch
remapping
subtitles/text equivalents
low-performance presentation modes
```

Accessibility should be built through the same configurable architecture rather than separate hardcoded accessibility screens wherever possible.

---

# **10\. Tests, Acceptance Criteria & Definition of Done**

The GUI architecture is successful when radically different interfaces can be constructed without feature-specific drawing implementations.

For example, using the same core system:

```
Main Menu
Server Browser
Notifications
Inventory
Chat
Bomb Tag HUD
Damage Numbers
Player Names
Typing Indicators
Settings
Replay UI
```

should all reduce to:

```
JSON
↓
bindings + named actions
↓
element tree
↓
shared primitives
↓
screen/world renderer
```

The community server menu's categorized preset catalog, preset summaries, and
one-action launch behavior are specified in
[Community Server Presets](community-server-presets.md). That feature reuses
the shared GUI primitives here and keeps all visible presentation JSON-defined.

## **Required Automated Tests**

At minimum test:

### **Hot Reload**

```
change position → updates without restart
change text → updates
change color → updates
change hierarchy → updates
add element → appears
remove element → disappears
change modifier → updates
```

### **Invalid JSON**

```
valid A loaded
↓
invalid B saved
↓
B rejected
↓
A remains fully functional
↓
valid C saved
↓
C replaces A
```

### **Resolution**

Test representative layouts at:

```
640×480
1280×720
1920×1080
3840×2160
representative ultrawide
representative mobile/narrow layout
```

Verify usability rather than requiring identical pixel positions.

### **Performance**

Test large amounts of:

```
text
notifications
server-browser entries
world-space labels
damage numbers
animated modifiers
```

Verify logical text is not decomposed into independent per-character GUI objects.

### **World Space**

Verify the shared system can produce:

```
damage number
player name
typing indicator
Bomb Tag timer
```

without bespoke feature renderers.

### **Data Binding**

Change:

```
health
username
bomb timer
player count
```

and verify the GUI updates without feature code controlling presentation.

### **Actions**

Verify JSON-defined controls can invoke approved named actions while JSON itself contains no gameplay implementation.

### **Accessibility**

Verify:

```
UI scale
font scale
keyboard/controller navigation where implemented
reduced effects
visibility settings
non-color gameplay indicators
```

through the shared architecture.

## **Future Live Editor**

A visual drag-and-drop GUI editor is desirable later but is NOT required now.

The architecture should avoid decisions that prevent a future inspector/editor from doing:

```
click element
↓
identify JSON source
↓
show hierarchy
↓
show bindings
↓
show modifiers
↓
drag/resize/edit
↓
write updated JSON
```

For now:

> **JSON editing \+ reliable hot reload is the GUI editor.**

## **Permanent Invariants**

These are regressions if violated:

> **No feature-specific hardcoded GUI presentation.**

> **Every GUI presentation element must have a real JSON definition.**

> **Feature code supplies data and named actions; JSON supplies presentation.**

> **Screen-space and world-space UI use the shared architecture wherever feasible.**

> **GUI animations use the client/UI tick timeline, not FPS.**

> **Reusable visual effects are modifiers, not endless new widget classes.**

> **Broken hot reload input never destroys the last known-good GUI.**

> **A logical text element must not become one independently rendered GUI object per character.**

> **New GUI must respect MiMITA's accessibility and low-performance-device requirements.**

> **If implementing Feature A requires inventing another feature-specific GUI renderer, first determine why the shared GUI primitives cannot express it.**

The final desired architecture is:

```
                     GAME / APP STATE
                           │
                           ▼
                    DATA BINDINGS
                           │
             ┌─────────────┴─────────────┐
             │                           │
             ▼                           ▼
          GUI JSON                 NAMED ACTIONS
             │                           │
             ▼                           │
      PARSE + VALIDATE                   │
             │                           │
          HOT RELOAD                     │
             │                           │
      SAFE CLIENT TICK                   │
             │                           │
             ▼                           │
       GUI ELEMENT TREE                  │
             │                           │
      parenting / layout                 │
       anchors / Z-order                 │
             │                           │
       ┌─────┴─────┐                     │
       ▼           ▼                     │
    SCREEN       WORLD                   │
     SPACE        SPACE                   │
       │           │                     │
       └─────┬─────┘                     │
             ▼                           │
       CORE PRIMITIVES                   │
             │                           │
       Text / Image                      │
      Shape / Container                  │
       Input / Interaction ──────────────┘
             │
             ▼
      SHARED RENDERING
```

**One GUI architecture. Luau-defined. Hot reloadable. Resolution-independent. Tick-based. Accessible. Efficient. Composable. No feature-specific hardcoded presentation.**

### Luau-authored GUI behavior and playful widgets — 2026-12-14

The desired GUI authoring surface is Luau for all game-specific screens,
layouts, widget composition, interaction behavior, and presentation effects.
The native layer retains the window, input, rendering, accessibility, safety,
and capability-boundary primitives; it does not own individual game screens or
button behavior. Luau UI definitions hot-reload from validated revisions and
retain the last known-good screen when a candidate fails. Existing shared
widget composition and effect modifiers remain the reusable primitives.

Creators can make expressive behavior such as animated/wavy buttons, deliberate
asymmetry, and playful evasive controls, while the UI hit-test and accessibility
owners retain bounded input, keyboard/controller alternatives, focus rules,
and readable states. Each widget behavior is authored through the common UI
capability API; scripts cannot capture input outside their surface, bypass
permissions, or create unbounded render work. GUI scripts use the same live
revision, collaboration, error reporting, and rollback flow as other project
resources. JSON is not a second source of truth for game-specific GUI behavior;
any retained JSON is migration/import data only and must resolve into the
active Luau revision.

Good events: `gui.script.validated`, `gui.revision.activated`,
`gui.revision.rejected`, and existing widget interaction events identify
screen/widget IDs, source hash, revision, input device, and result. Bad events
identify denied capabilities, failed focus/hit-test, invalid script, and
fallback to the last-good revision. Acceptance reloads a screen while running,
verifies button action and keyboard/controller access, and introduces a syntax
failure to prove the prior screen remains usable.

Decision log (2026-12-14, issue `issue-495b31431059`): make Luau the authored
source for game-specific GUI screens and interactions while retaining native
UI infrastructure as the bounded capability host. Rationale: creators should
be able to change interaction and presentation live without a native rebuild,
and reusable widgets keep behavior composable. Falsifier: a game-specific
button requires a C++ edit, or rejected UI code disables the last valid screen.

## Dry-fire crosshair feedback (2026-10-26)

When a local primary weapon action is rejected because its clip is empty, it is
reloading, or it is on a weapon-owned cooldown, show one typed `!` immediately
to the right of the rendered crosshair. This includes ammo-free and melee
weapons when their primary action has such a readiness rejection. Menu, pause,
match-state, and no-weapon gates do not trigger this feedback.

The text element in `config/gui/hud.json` owns the glyph, font size, color,
alpha, position gap, and lifetime. Its default alpha goes linearly from 1.0 to
0.0 over 30 client/UI ticks. Each rejected attempt restarts the same element
at 1.0, including every held-tick attempt from an automatic weapon. The
element follows the crosshair's actual screen position, including physical
aim. The crosshair uses its configured dry-fire RGB color for those same 30
ticks, then returns to its normal configured RGB and alpha.

`presentation.dry_fire_indicator` in each mode JSON is a nullable visibility
override: `null` inherits the shared HUD element's `visible` value, while a
boolean explicitly enables or disables both the glyph and temporary crosshair
color. Presentation edits hot-reload; a rejected edit keeps the last valid
configuration.


## Darkbang screen, GUI, and audio presentation (2026-11-01)

Darkbang uses the shared camera-inside volume overlay. Its visible radius sphere
uses the configured effect radius and runs for 30 client/UI ticks with alpha
`0.5 -> 0.0`. While the camera is inside the sphere, the world overlay applies;
Darkbang also requests the `world_hud` mode so the GUI/HUD darkens with it.

The gameplay exposure timer remains authoritative and may outlast the radius
sphere. Full exposure applies within 1 m of the centre; distance, facing, and
line of sight scale the rest.

While Darkbang intensity is active, all other sounds are ducked. The Darkbang
apply sound is excluded from ducking. Both the GUI overlay and the audio duck
must return to normal when the exposure timer expires.

World-space grenade timers are presentation-only and derive two-decimal seconds
from authoritative ticks, for example `9.83`.

## Bounded shared UI batch-flush evidence (2026-12-04)

The shared UI renderer emits `ui.render.batch_flush` at most once per second
while the client frame loop is active. It aggregates calls into one record with
`interval_ms`, `flush_calls`, `empty_calls`, `draw_calls`, `vertices_submitted`,
`last_vertex_count`, `program`, `vao`, `vbo`, `framebuffer_width`, and
`framebuffer_height`, plus `failed_calls`, `failed_vertex_count`, and
`failure_reason`. It also reports `program_link_status`,
`screen_uniform_location`, and `ca_uniform_location`. `draw_calls` and
`vertices_submitted` count only batches that reached `drawArrays`; zero handles,
an unlinked program, a missing required screen uniform, or a nonempty batch
without a draw is a renderer failure and emits
`ui.render.batch_flush_failed` with a reason. Check the clock no more than once
per 60 rendered frames, and emit only after at least 1000 ms, so the diagnostic
stays below one event per second even when the renderer exceeds its 240 FPS
target.

This proves that the shared renderer reached its draw submission boundary. It
does not prove that the active render target was presented or that pixels were
visible, so a same-process captured frame remains required for visual
acceptance. Empty batches are counted, not individually logged, to keep
diagnostics bounded under the 240 FPS frame target.

Decision log: on 2026-12-04, add this bounded shared renderer diagnostic to
trace the scratchpad's black captured frame. The event establishes draw
submission only; framebuffer/presentation and visual acceptance remain open.
Context: `issue-5534074d9309`.

On 2026-12-04, extend the same event with program link status and required
uniform locations because generation 1035 emitted valid handles and draw
counts while the same-PID frame remained black, including with PostFX bypassed.
If these values are valid, trace the path after UI submission through swap.
Context: `issue-5534074d9309`.

Decision log: on 2026-12-08, gameplay panels become floating windows. Each panel is a window element with position, size, layer, min size, draggable/resizable state, and an open state, stored per screen and live-editable through the same GuiLayout/GuiEditor path. Windows snap to screen edges and to each other and are prevented from overlapping in gameplay; editor mode may free-drag with the existing red overlap warning. The single UI-hit owner is preserved so no click passes through an open window. Rationale: the user asked for GUIs to behave like their own windows without covering each other. Context: ctx-85f3a299ec15, issue-f671d8d149fd.

**`R-GUI-WINDOW-01` — gameplay panels are floating windows** (window
manager over `GuiLayout`/`GuiEditor`)
- A gameplay window is a `window` element with `id`, `title`, `x`, `y`, `w`,
  `h`, `minW`, `minH`, `layer`, `open`, `draggable`, `resizable`, and
  `snapPx`, stored per screen in `config/gui/rpg-windows.json` and editable
  through the existing layout/editor path. Code does not own a panel rectangle.
- Runtime: title-bar drag, corner resize, click-to-front z-order, snap to
  screen edges and to other open windows within `snapPx`, and overlap
  prevention for gameplay windows. Editor mode keeps free drag and the red
  overlap warning. Position/size writes are throttled and hot-reloadable.
- The single UI-hit owner returns the topmost window under the cursor before
  scene picking; no click or keyboard action passes through an open window.
- Good: `gui.window.opened`, `gui.window.moved` (throttled), `gui.window.resized`,
  `gui.window.snapped`, `gui.window.closed`, each with `window`, `x`, `y`, `w`,
  `h`, `layer`, and `source` (`drag`/`resize`/`editor`/`snap`).
- Bad: `gui.window.overlap` in gameplay, a click reaching the scene through an
  open window, a persisted position that differs from the on-screen rect, or a
  hardcoded panel rectangle in a draw path.
- Numbers: drag/resize update within one frame; persistence coalesces to at
  most one write per 500 ms and on close; two open windows never share interior
  area in gameplay.
- Evidence: the RPG shop/inventory panels (`rpgPanel`) and `gui.window.*`
  journal events in a pinned run; issue `issue-f671d8d149fd`.


## R-GUI-AVATAR-PREVIEW-01 — Main menu avatar inspection

The main menu preview preserves the avatar's proportions at every viewport size. Dragging inside the preview turns the avatar horizontally and pauses automatic rotation until reset. Zoom in and out change camera distance within configured limits. Reset restores the configured view and automatic rotation setting. Controls use the menu JSON layout and never capture presses on other controls.

Existing owners / reuse map: MenuAvatarPreview owns the preview camera and player, drawMainMenu owns menu actions, GuiLayout owns button presentation, and UiInputOwnership owns pointer routing.

Good events: gui.avatar_preview.viewport reports matching projection and viewport dimensions on change, gui.avatar_preview.drag reports completed drag and angle change, and gui.avatar_preview.view reports zoom and reset. Bad conditions: mismatched aspect, zoom outside configured bounds, or a drag started over another control. Projection aspect must match viewport aspect within 0.001; reset restores default zoom and rotation within one frame. Verify on resized and widescreen windows with the live journal and visual review.

Decision log 2026-12-17 — issue-b901e7815787. Add direct preview inspection and zoom/reset controls, and use the viewport dimensions for projection to preserve proportions as requested.

## R-GUI-SCROLL-OWNERSHIP-01 — Scrollable windows

Text, controls and hit regions in a scroll area share the same translation.
The topmost scroll area under the pointer receives the wheel. Its track and
thumb highlight while hovered or dragged. Scrolling over UI must not move the
map camera. Outside UI, the editor wheel retains its camera behavior.

Existing owners / reuse map: GuiCoordinateSystem owns translation, shared
scroll widgets own the track and scroll offset, and UiInputOwnership owns
pointer routing. The game input handler routes the wheel to the editor camera
only when UI has no pointer ownership.

Good evidence is a scroll target and offset change in `ui.scroll.wheel`, with
matching text and control positions in the live editor. Bad behavior includes
camera motion over a panel, wheel delivery to an obscured panel, or labels
remaining stationary. Check at two viewport sizes and at both scroll limits.

Decision log 2026-12-20 — ctx-a10f062ac188. Route wheel input through shared
UI ownership and use the same coordinates for labels and controls because the
map environment panel must scroll as a single surface.

Decision log 2026-12-22 — issue-b7a20b157571. The editor object context menu and
Add Object submenu share one clamped screen rect for hover, outside-click and
render; the Add Object list is a shared scroll region so lower entries remain
reachable; its button rects are converted from screen to design coordinates so
controls stay aligned with the drawn menu at non-1080p framebuffers. An open
popup owns the press, closes on an outside click, and world picking does not
act through it. Any registered topmost UI owner (not only a scroll region)
suppresses the editor wheel camera path while the pointer is over it. Good
evidence: `map-editor.context_menu.dismissed` with `cause=outside_click`,
`ui.scroll.wheel` for the Add Object list area, and no `map-editor.camera.zoom`
while hovering UI.

## R-GUI-LAYOUT-FIT-01 — Text and control spacing

Lay out each row using measured text bounds and the available panel width.
Reserve a label column and a control column, or place the label inside a compact
control. When a label cannot fit, wrap it into a measured row or shorten the
displayed value with an ellipsis and expose the full value on hover. Reserve
scrollbar space. Text, controls and hit bounds use the same coordinate space.

Record each interactive control's stable ID, bounds, enabled state and named
action. A focused runtime scenario should assert that the expected action fires
once, that unrelated actions stay inactive, and that visible text bounds do not
intersect neighboring controls. Exercise narrow and wide windows, UI scale
changes, scroll limits and overlapping windows. Keep visual review separate
from action assertions.

Decision log 2026-12-20 — user screenshot accompanying the editor report.
Use shared text measurement and row bounds for editor controls to prevent
labels from covering inputs when the viewport changes.


## Map editor configurable GUI cross-reference — 2026-12-18

`R-MAP-EDITOR-GUI-JSON-01` in `docs/specs/entity-editor/entity-editor.md` requires
JSON-configurable Map Editor/editor window position, size, anchoring, visibility,
resizing, collapsing and persistence, including the music player, with personal
UI configuration separate from shared project content. Existing GUI layout
hot-reload and profile-scoped settings remain the implementation owners.

## World-space persistent project GUI and object callbacks — 2026-12-23

Persistent map-authored `Frame`/`Label`/`Button` attachments support
`space:"world"` via `mapeditor gui_world <id> <x> <y> <z> [max_distance_m]`
(reset with `gui_screen <id>`). The shared `LuauAppUi` renderer projects the
authored world anchor each frame through `DebugVis::projectToScreen`, converts
framebuffer pixels to design space with `GuiCoordinateSystem`, culls anchors
behind the camera or beyond `max_distance_m`, and emits changed-projection
`map-editor.gui.world.rendered` samples. Projected rectangles feed the same
draw and pointer-hit-test path as screen-space persistent GUI. Buttons, frames
(panels) and labels dispatch click (`luau.object.click`, `object.on_click`) and
hover enter/leave (`luau.object.hover`, `object.on_hover`) callbacks to
client/editor Luau scripts; callbacks are presentation-only and never mutate
gameplay or profile authority. Clicks also emit
`map-editor.gui.button.clicked` (buttons) or
`map-editor.gui.object.clicked` (non-button widgets). Context
`issue-848a5ba01470`.

Continuation 2026-12-23: `mapeditor gui_surface <id> <parentId> <ox> <oy> <oz>
[max_distance_m]` anchors a persistent GUI object to a live authored block,
entity, vehicle, or attachment surface plus local offset. The record stores
`space:"surface"`, `surface_parent`, `surface_offset`, `world_pos`, and
`max_distance_m`; `LuauAppUi` resolves the parent's current position every
frame so property-animated parents carry the GUI with them, and falls back to
saved `world_pos` if the parent is absent after reload. `gui_world` records
`space:"world"` and `gui_screen` clears world/surface fields. Both world and
surface specs serialize in the map attachment `value` and survive
save/reload/playtest; `map-editor.gui.world.rendered` includes
`space`, `surface_parent`, and `surface_offset`. Bad events: a surface GUI
fails to follow its moved parent, disappears after save/reload while its parent
exists, or still dispatches clicks/hover after being projected off-screen or
beyond `max_distance_m`.


### Map Editor wheel diagnostics

Under R-GUI-SCROLL-OWNERSHIP-01, each non-Ctrl wheel input in the active
Map Editor records `ui.scroll.route` with the pointer owner, window cursor,
wheel delta, scroll hover, pointer capture and chosen route. A subsequent
`ui.scroll.wheel` records the applied offset and maximum scroll. A zero maximum
indicates that the list fits in the viewport. Camera zoom must not occur over
a pointer-owning UI region. An absent wheel event is inconclusive until input
delivery and the running generation are verified.

Decision log 2026-12-23, issue-b7a20b157571. Add routing evidence at the input
owner so a missing offset event can be distinguished from a blocked route.
The user reported that the Object Explorer would not scroll.

### Keyboard navigation extension — R-GUI-SCROLL-OWNERSHIP-01

A non-text scroll region under the pointer accepts Page Up and Page Down
(one viewport), Home (start), and End (maximum offset). Route to the same
topmost region that owns the wheel. Focused text inputs and modal controls
retain their keyboard shortcuts. Wheel and keyboard navigation clamp to the
content bounds and never move an obscured region or the editor camera.

Decision log 2026-12-27 — ctx-3cc6ffe6017c. Extend shared scroll widgets so
keyboard navigation follows the pointer across panels. Prove with
`ui.scroll.navigation` and `ui.scroll.wheel`, checking two overlapping
regions and both boundaries.

Decision log 2026-12-27 — issue-b7b4ca26b60b. Live testing showed host-dispatched keys bypassed the resident callback. Route both through the shared scroll navigation owner.

### Text hover cursor — R-EDITOR-TEXT-01

The topmost editable text region uses the shared I-beam cursor on hover,
including before focus. Other regions retain their existing cursor behavior.
The pointer returns to the owning editor's cursor when it leaves the text.
The shared text input and code editor register text regions with the same
pointer ownership system. Check ui.cursor.text_hover transitions and covered
regions in a live window.

Decision log 2026-12-27 — issue-09e028b063bc. Resolve hover through the existing
topmost region so overlapping controls keep their pointer behavior.

### Friends and live social counts — R-GUI-SOCIAL-01

Decision log 2026-12-28 — issue-d93a6284563b. Main menu shows a Friends entry and live online players / friends online counts. The Friends menu (config/gui/friends-menu.json, drawn by the existing GUI menu owners) lists Playing MiMITA, Online - Discord, Online - MiMITA and Offline sections with Discord/MiMITA/linked badges, join buttons only when permitted, Discord link/unlink and privacy/invisible toggles. Degraded states show MiMITA friends when Discord is unavailable and never fabricate counts. Click/Enter actions preserve chat, terminal and editor text input; JOIN enters the existing shared pending-connect queue and never creates a second transport. Verify layout at 1280x720 and 1920x1080.
## Proposed head-attached BillboardGui for NPC health — 2026-12-30

R-NPC-BILLBOARD-01 (proposal). A creator should be able to select an NPC rig's
Head in the in-game editor, add a BillboardGui child, and add a frame and a
fill frame to it. The fill binds to the owning actor's replicated health divided
by max health. Saving the rig and spawning multiple copies must give each copy
its own health display. The creator can edit size, offset and colors in the
properties panel and preview the result while playing.

Existing owners / reuse map. `LuauAppUi` owns persistent GUI widgets and world
projection. `playerHealthbarAnchor` owns the existing head anchor and
`drawPlayerHealthbar` uses actor health for the built-in bar. Actor replication
owns health. The editor's `gui_surface` currently follows authored world objects.
Extend the existing GUI tree and projection to resolve an actor rig head per
instance. Avoid a second health value or a second GUI renderer. Hide the built-in
bar for an actor with an active authored health billboard to prevent duplicates.

The saved child references the rig's head and a health binding. Resolve the
instance's posed head after pose evaluation, and use the displayed replicated
health for its fill. Clamp the ratio to 0–1, hide when the actor is removed or
the head is unavailable, and respect distance and off-screen culling. The GUI
cannot change health. The editor must preview two instances with different
health values and preserve the hierarchy through save and reload.

Proof requires the existing world GUI render event to identify the actor and
head, and report the displayed health and fill ratio on changes. A missing
head, stale binding, duplicate built-in bar or a ratio outside 0–1 is a failure.
This is an authoring proposal. The current editor does not offer BillboardGui.

Decision log 2026-12-30, context `ctx-2e47f79598d1`. The user requested an
in-game GUI child of the head for health. Reuse the existing GUI and head pose
owners when implementing the proposal. A fixed world anchor would not follow
the animated head or distinguish multiple instances of the same rig.

## Luau-authored Settings screen — R-GUI-LUAU-SETTINGS-01 (2027-01-01)

Decision log 2027-01-01, issue-abf78ac324d9 (context
user-gui-luau-intake). The Settings screen (main-menu Settings and the ESC
pause-menu Settings view) is authored in a shipped, live-editable Luau app
(`scripts/apps/settings.luau`, embedded as `settings-ui-script.generated.h` and
written to the `settings-ui-runtime` project working scripts). The shared
`LuauAppUi` owns widget rendering, pointer hit tests, keyboard focus/navigation
and result dispatch; `UiScale` and `UiTypography` own global/text scale, font
family and role sizes; `VideoSettings` owns fullscreen/resolution; the existing
terminal command registry (`Terminal::invokeRegisteredCommand`) owns shared
button actions; `project.file_read`/`project.file_write` persist authored
custom bindings in `settings_binds.json`. Native `settings-menu.cpp` JSON
drawing remains only as a fallback while the Luau app has not loaded. The
Luau app also keeps a button to open the existing updater settings app.

Existing owners / reuse map: `src/luau/luau-app-ui.*` (shared widgets and input),
`src/luau/luau-script-host.*` (Settings runtime, capability bindings,
settings open/close flag), `src/gui/gui-main.cpp` + `src/gui/menus/pause-menu.cpp`
(entry routing to the Luau app), `src/gui/ui-scale.*` + `ui-typography.*`
(scaling/typography), `src/video/video-settings.*` (window mode/resolution),
`src/devtools/terminal.*` (shared action registry), `scripts/apps/settings.luau`
(shipped editable presentation). No second widget renderer, action registry,
settings store or video owner is created.

Rules: Settings must render and act without a C++ rebuild after editing the
working script; pointer clicks and keyboard focus (Tab/arrows/Enter/Space)
activate the same widget/action; invalid or rejected actions (for example
agent-windowed fullscreen policy or an empty bind) leave state unchanged and
emit a rejection; the terminal remains available and invokes the same command
handlers. Good events: `luau.app.registered`, `gui.rendered` for the settings
widgets, `gui.button.clicked`/`gui.slider.changed`, `ui.scale.changed`,
`ui.typography.changed`, `gui.window.fullscreen`/`gui.window.resolution`,
`action.invoked` (with `ok=true`), `settings.bind.added`/`settings.bind.invoked`,
`luau.script.reloaded` for live edits, and `ui.settings.close_requested`.
Bad events: Settings renders native JSON while the Luau app is ready; a pointer
or keyboard activation has no matching click/result; fullscreen/resolution or
scale/typography loses persisted state; a custom bind invokes a different
command than displayed; editing Settings requires a rebuild; terminal action
parity differs; invalid script replaces the last-good screen.

Falsifiable check: on a pinned run opening Settings through the normal menu
and pause entry shows the Luau widgets; `agent.gui_button`/pointer and
keyboard navigation change UI scale, text scale, body/small font size and font
family live; fullscreen/resolution calls emit the VideoSettings policy events;
creating and clicking a custom bind for `mapeditor status` emits
`action.invoked ok=true` with args `["status"]` and runs the shared terminal
handler (the default `mapeditor` bind toggles the Map Editor); a live edit to
the working project script through `worldproject script-save` reloads and
changes visible labels/behavior without a build, and an invalid edit is
rejected while the previous valid VM keeps responding.

Decision log 2027-01-01 — issue-abf78ac324d9, final proof on generation 1784
(`game-g1784.dll` sha256 `94777eeb...ebf164`, attempt
`game-dll-20270101T012909419917Z-dbd295`, run `20270101_013658`, 19/19
assertions; proof JSON
`docs/evidence/luau-settings/20270101-luau-settings-proof.json`). The default
layout uses explicit compact font sizes and separate columns so the app is
readable at 1024x768 as well as 1080p; the working script is live-reloaded via
`worldproject script-save` (run `20270101_011924` first proved the polished
layout loading live on gen 1781 without a rebuild, and run `20270101_013658`
repeated valid reload plus invalid-edit retention on gen 1784). Decision log
2027-01-01 (issue-abf78ac324d9): durable customization keeps the live-edited
working script across relaunch. `settingsUiTick` reads the `settings-ui-runtime`
working scripts at process start; a non-empty `scripts/settings.luau` with a
valid script header is preserved and the embedded default is seeded only when
the working script is missing or header-invalid. Startup emits
`settings.ui.working_script` with `preserved=true|false` (and
`settings.ui.default_seed_failed` on write failure), so persistence and
fallback are observable without a rebuild. Invalid live edits still retain the
last valid VM for the session; a persisted invalid script is detected by the
header check and replaced by the embedded default on next start. Falsifiable
check: edit the working Settings title/behavior, `worldproject script-save`
reloads it (`luau.script.reloaded`), restart an isolated run, open Settings —
the edited title remains without re-seeding (`preserved=true`), while a missing
or header-invalid working script seeds the embedded default (`preserved=false`).

## TDM HUD, scoreboard and results — R-GUI-LUAU-TDM-HUD-01 (2027-01-01)

The TDM client script (`scripts/modes/tdm/client.luau`, project doc
`tdm-client`) is the single presentation owner for the TDM HUD, Tab-hold
scoreboard, results overlay and map vote. It submits `LuauAppUi` widgets
(`tdm_hud_*`, `tdm_scoreboard_*`, `tdm_results_*`, `tdm_vote_*`) from the
read-only replicated `game.match_state()` / `game.map_vote_state()` tables and
reuses the existing `vote_map` action owner for candidate clicks and digit
keys. Native TDM leaderboard/timer/phase/countdown/result and the native Tab
player list are suppressed only while the Luau HUD is actually drawing
(`LuauAppUi::scriptDrawing("tdm-client", "tdm-hud")`); native fallback stays
when the script is absent/failed. Live edits saved into `tdm-luau` working
scripts reload both clients via the existing remote client-project snapshot;
the bootstrap records bundled baseline hashes in `working/tdm-seed.json` so
creator-edited working scripts persist across restart while unmodified old
bundled copies update to the newer seed.

Good events: `tdm.hud.state` (`luau.script.event`) with phase/scores/goal/
time/round/winner/local-team/roster count, `tdm.scoreboard.toggled`,
`tdm.results.shown`, `gui.rendered` widget edges, `gui.button.clicked` +
`luau.game.vote_map_sent` (authored project candidates `project:<id>` are
labelled `AUTHORED PROJECT: <id>` on the same vote button path),
`luau.script.reloaded` / `luau.script.failed`, and
`luau.tdm.project_loaded` with the active hashes. Bad events: duplicate native
TDM HUD/Tab leaderboard while Luau is ready; HUD state disagreeing with server
commits or the peer client; scoreboard/results staying after release/phase
change; restart overwriting creator-edited working scripts; client authority
mutation.

Decision log 2027-01-01, issue-734b62c71cd1 / issue-abf78ac324d9: keep one
widget/input owner (`LuauAppUi`), one replicated match owner
(`CommunityMatchClient`) and one vote action owner; do not add a second TDM
HUD renderer or score/roster store. Falsifiable check: two-client matching
state events, real Tab/pointer navigation, valid/invalid live edits and
restart persistence on a pinned generation (see the TDM spec and evidence).
