# Portfolio and local website development

## Intent

Present Tyler Ali’s work through a minimal, responsive portfolio with interactive
illustrations. Make local website development startable with one portable command.

## Existing owners and behavior

`website/src/pages/Portfolio.jsx` owns the portfolio at `/jorj1357/portfolio`.
`Socials-jorj.jsx` owns the artist page. `Home.jsx` owns homepage content.
`website/index.html` contains the server-delivered Random Web Game verification
link. Keep that link available in HTML while showing the interactive component
only on the homepage. Vite owns frontend serving and proxies API requests to port
3002. The SSH tunnel supplies that port when remote API access is wanted.

## Local launch contract

`python website/run-dev.py` starts Vite and an optional SSH tunnel, then opens the
local page once Vite responds. Use Python’s standard library and installed Node,
npm and OpenSSH tools. Install dependencies with `npm ci` when absent. Expose
options for the SSH destination, port, disabling the tunnel and disabling the
browser. Stop only child processes started by the launcher on exit. Report missing
tools, occupied ports, or failed child startup clearly. The no-tunnel option does
not provide a local API by itself.

## Portfolio contract

Identify Tyler Ali and the Jorj1357 connection. Show C++, networking, real-time
physics and collisions, interface design, 3D art, music and sound effects. Explain
AI-assisted implementation, ongoing learning, and the current sub-second C++
iteration goal without claiming it is achieved. Sound previews require a user
action and offer a mute/stop control. Illustrations are conceptual and responsive.

## Acceptance

- The artist page links to the portfolio and the portfolio links back.
- The random-game component is visible only at `/` during navigation. The raw HTML
  retains its verification link.
- The launcher supports Windows, macOS and Linux with the listed prerequisites.
- Frontend build and tests pass. Verify the launcher help and local no-tunnel path.

## Decision log

- 2026-12-23, plain typography request. Use Times New Roman throughout the
  portfolio and remove decorative outlines, borders and shadows. Keep editable
  visual settings at the top of the portfolio stylesheet and retain native
  keyboard focus indicators. Vite updates the local preview when CSS is saved.

- 2026-12-23, portfolio project and history request. Lead with the C++ game and
  systems role, a short muted looping gameplay slot, and contact links. Show
  expandable skills, MiMITA and Rocket League simulation projects, working style
  and support areas. Put the longer Jorj1357 timeline on a separate linked page.
  Use dated, qualified evidence and source links for public metric snapshots.
  Keep uncertain years approximate and personal relationship details private.

- 2026-12-23, portfolio follow-up. Use a replaceable video placeholder so the
  creator can record the final footage. The first screen should identify the
  C++ game/engine role and show a visual. Keep optional proof details, simple
  sound controls and a clearly playful cookie dialog available on click.
  Show recorded run evidence without inventing a first-proof timestamp.

- 2026-12-23, interactive portfolio answers. Target C++ game and engine roles.
  Lead with a short visual of the user's work, using a stepped 24 fps presentation
  and the existing half-brightness wall. Keep the main reading path under 15
  seconds as a design target. Put proof dates, attempts and outcomes behind
  optional interactions. Use a clearly labeled silly cookie message. Render a
  preview from the actual Badhouse map if no verified gameplay capture is found.
  Avoid claiming an unverified first-proof date.

- 2026-12-23, portfolio background request. Center all portfolio text and use
  `assets/textureshq/backroomswall.png` at 50% brightness. Keep text at full
  brightness. Explore a small stepped animation inspired by old Flash games
  and collect the user's answers before settling the content hierarchy.
  Verify the production build includes the background and the centered layout.

- 2026-12-23, portfolio-web visual reference. Use a plain early-web presentation
  with black background, serif text, red headings, yellow copy and blue links.
  The previous panel-based design was more elaborate than requested. Keep
  sound previews and expandable details available through simple controls.
  Verify the production build and inspect the responsive page.

- 2026-12-23, portfolio-web request. Reuse the existing portfolio and Vite proxy.
  A platform-specific batch file limits portability, and a separate frontend
  would duplicate the existing site. Choose a standard-library Python launcher
  and a homepage-owned React link. Verify with a production build, route checks,
  and launcher startup checks.

## Portfolio reading and evidence

- Use left-aligned Times New Roman, clear heading levels and horizontal rules.
  Keep the wall at half brightness. Request crisp text where the browser supports
  it and preserve keyboard focus indicators.
- Show contact details in a disclosure. Copy the personal email on request and
  show confirmation only after copying succeeds. Keep mail opening optional.
- Use native disclosures for skills and evidence. Link to a separate About
  page and label page changes. Keep the homepage focused on the role, work and
  featured projects.
- Show measured successful DLL build wall times with generation, change notes
  and phase timings. These measure builds, not time from editing to live
  activation. Describe replay accuracy using the recorded verification scope.
- 2026-12-23 decision. Prefer native HTML disclosures and plain CSS so the
  portfolio stays readable and easy to edit. A custom panel selector was
  rejected because it obscured the section structure and required extra state.
  Keep detailed workflows and
  technical evidence expandable, with personal history on a separate page.
  Verify the production build and contact interaction behavior.

## Media and network explanation

- 2026-12-23 decision. Use the supplied gameplay and RocketGPU clips as local,
  compressed, silent MP4 assets. Start the above-the-fold video muted and inline,
  attempt playback immediately, and provide a manual play control if the browser
  blocks autoplay. Load the project clip only when its disclosure opens.
- Link the supplied full videos and official library and protocol references.
  Describe network timing with a clearly illustrative timeline and distinguish
  predicted presentation from authoritative state. Link the relevant source.
- Put the dated artist listener estimate and selected songs on the About page.
- Verify both media files have no audio streams, check the production build,
  and confirm page content. Browser settings can still block autoplay.

## Open gaps

### 2026-12-30 — MiMITA code examples

Decision: Add optional, readable C++ excerpts to the MiMITA project. Explain
the problem, the implementation decision and its limits beside each excerpt.
Pin excerpts and source links to a repository revision so readers can inspect
the surrounding code. Identify AI assistance in the existing project description.
Keep untested work labeled as in progress.

Rationale: The portfolio already shows footage and describes systems. Readers
also need a short path to inspect actual implementation details. Full files
would be too long for the project overview.

Check: Each displayed excerpt matches its pinned source, each disclosure works
with a keyboard, and the production frontend build succeeds. Source links
identify the revision; runtime behavior requires separate evidence.

Context: user request 2026-12-30, `ctx-b6eaefd6b261`.

SSH access requires a configured destination and authentication. Real audio output
and visual preference require human review.

## Hiring reading path

The portfolio should work as a live résumé for C++ game and systems roles.
Show the role, gameplay, contact and project navigation immediately. Put the
author's role, technical decisions and evidence next to each featured project.
Keep deeper explanations optional and provide a printable résumé using only
supported information. Preserve the personal serif typography and wall background.

### 2026-12-24 decision

Use a responsive introduction with a short path to projects, contact and a
printable résumé. The user wants a portfolio suitable for job applications that
can change live. Keep the existing footage and evidence available for review.
Context `ctx-09a308fc2507`, issue `issue-26f37e25bb69`.

Acceptance includes working section links, a usable narrow layout, keyboard
access to controls and a print view with contact details and no decorative media.
The page must distinguish measured results from goals and avoid unsupported claims.

## Static randomized panel artwork

### Rule R-PORTFOLIO-ART-04

Mode 4 gives each portfolio panel two distinct stationary ornaments, including
the navigation header and footer. Choose artwork, position, angle and size
independently per panel when entering the mode. Keep the choices fixed until
the mode is entered again. Use a nominal width of 70% of the panel, scaled
between 0.5 and 1.5, with subdued grayscale contrast and readable text.
Modes 1–3 retain their existing behavior.

Evidence contract

- Good: each decorated panel has two distinct asset IDs, size factors in
  [0.5, 1.5], and unchanged parameters during scrolling and motion toggles.
- Bad: duplicate assets within a panel, animated Mode 4 panel art, or artwork
  covering interactive content.
- Verify the rendered mode and inspect panel parameters in the browser.

Existing owners and reuse

- Portfolio.jsx owns mode selection and panel rendering.
- portfolio.css owns the visual layers.
- The existing portfolio-ornaments assets supply the artwork.

### Decision log

- 2026-12-26, user request for Mode 4. Reuse the existing ornament assets with
  two randomized static layers per panel so each box has its own appearance.
  Interpret 0.7x as 70% nominal width. Keep text above the artwork and preserve
  the other modes. Source reference is the current portfolio request.

## Portfolio video placement

### Rule R-PORTFOLIO-VIDEO-02

Lead with the local Dust2 gameplay clip matching the supplied Lucky at Night
remix filename. Link the supplied original video. Place the existing
multiplayer clip immediately after the networking explanation. Keep the
creator-tools and RocketGPU clips in their existing project positions.
The hero starts muted and supports user-controlled audio. Respect the motion
setting for automatic playback.

Evidence contract

- Good: four video elements, with Dust2 in the hero and the multiplayer
  clip following the Networking text.
- Bad: duplicate hero footage or a missing project clip.
- Verify source paths, media metadata, build and rendered placement.

### Decision log

- 2026-12-26, user request. Restore the locally available remix-named clip
  to the hero and move the current multiplayer clip to Networking. Retain
  the source audio for optional playback and link the supplied video.

## Single-page portfolio landing

### Rule R-PORTFOLIO-LANDING-05

Open the portfolio in Mode 4. Keep history available by its existing route for
later work, and remove links to history from the portfolio. Fill the square
hero video frame by stretching the footage. On mobile, fit the navigation,
title, video and caption in the first viewport without scrolling to see them.
The remaining portfolio sections stay on the same page below the opening.

Evidence contract

- Good: a fresh visit shows Mode 4, no history links on the portfolio, and a
  filled square video with the opening visible at mobile viewport sizes.
- Bad: a history link remains, the hero letterboxes, or the opening requires
  scrolling on a typical mobile viewport.
- Check rendered layout at narrow and desktop widths and run the frontend build.

### Decision log

- 2026-12-27, user request, R-PORTFOLIO-LANDING-05. Make Mode 4 the default
  and defer history navigation. Stretch the hero to fill its square frame,
  keeping the opening within the mobile viewport. Preserve the remaining
  content on the portfolio page and retain the history route for later.

## Compact square portfolio media

### Rule R-PORTFOLIO-CLIPS-06

Keep the opening compact, with natural header and footer spacing. Display every
portfolio video in a square frame filled by the source image. Provide media
slots for jorj1357, 3cage and Roblox, with links to the supplied originals when
local clips are unavailable. Prepare local, user-supplied footage with a
repeatable command that trims and stretches it to a square. Preserve optional
audio for manual playback and start videos muted.

Existing owners and reuse

- Portfolio.jsx renders the media and resolves prepared local assets.
- portfolio.css owns the square frames and spacing.
- website/scripts/prepare-portfolio-clip.py prepares local footage with FFmpeg.

Evidence contract

- Good: no viewport-sized gap before the header, square filled video frames,
  and each new project has a local clip or an identifiable source link.
- Bad: letterboxing from the player, missing source links, or overwriting an
  existing clip without an explicit request.
- Verify the frontend build and a generated local test clip's dimensions.

### Decision log

- 2026-12-27, user request. Remove viewport centering and use square filled
  frames throughout. Add a local-file preparation command and retain source
  links until the user supplies footage. This avoids fetching music from
  external sites and makes repeatable clipping available.

### 2026-12-27 decision

Prepare the three requested portfolio visuals as local 20-second square clips.
Use the Roblox segment beginning at 268 seconds. The standalone
`content/videoeditorcmd/youtube_downloads.py` tool saves video-only streams
under their titles in `output/ytdownloads/`. Audio requires a user-supplied
local source. Verify the clips are 720 by 720 and appear in the frontend build.

## Portfolio video sound

### Rule R-PORTFOLIO-AUDIO-07

Start each video muted. Provide a per-video sound button that changes the
actual media element's muted state and reflects native control changes.
Only offer sound for sources with an audio track. Identify silent sources
clearly and retain their original links where available. Unmuting a video
mutes the other portfolio videos.

Evidence contract

- Good: each audio-bearing video starts muted and a user gesture unmutes it.
- Bad: a sound button claims to unmute a source without an audio stream, or
  multiple videos remain audible at once.
- Verify native volume changes, mobile and desktop browser playback, and
  the deployed asset identities. Supply original local audio for silent clips.

### Decision log

- 2026-12-28, user request. Use a shared video control with muted playback by
  default. Four existing clips lack audio streams. Keep their unavailable
  state visible until original audio is supplied locally.

### 2026-12-28 playback verification

Release `abcc5b3c8dc6b82f95dc0b7c3e7a538b564a5494` is live at
`/jorj1357/portfolio`. Edge at 390x844 and 1440x900 verified that the
three audio-bearing clips start muted, play after unmuting and mute each
other. RocketGPU, jorj1357, 3cage and Roblox still require original audio
files. Their controls show Audio unavailable.


## Site sound and initial portfolio motion

### Rule R-WEBSITE-SOUND-01

The site header exposes a Sound on/off control. Sound starts off for a new
visitor and the choice is retained when storage is available. Off silences
site-owned media and synthesized audio. On permits playback subject to browser
policies and the individual video mute control. Videos start at volume 0.10
where the browser permits programmatic volume. Preserve the audio streams of
provided clips. A clip without an audio stream remains labeled unavailable.

### Rule R-PORTFOLIO-MOTION-07

Mode 4 opens with falling artwork moving immediately. The motion toggle can
pause it. Keep the stationary panel artwork from R-PORTFOLIO-ART-04 and bound
fall durations so the movement is visible during the first visit.

### Evidence and decisions

Good evidence includes a visible Sound control on every route, video volume
0.10, silent playback when off, and changing ornament positions over a short
sample in Mode 4. Bad evidence includes audible playback while off, a silent
clip presented as containing audio, or stationary ornaments while motion is on.
Browser and device volume restrictions remain a review item.

2026-12-28, user requests for global sound and moving Mode 4 backgrounds.
Use one site sound owner and the existing portfolio player controls. Keep local
clips with their supplied audio. Replacing video-only files requires an
audio-bearing source. Retain the existing motion toggle and bound the fall
period to make the default movement observable.


### 2026-12-28 supplied audio clips

Under R-PORTFOLIO-CLIPS-06 and R-WEBSITE-SOUND-01, use the three supplied
originals for jorj1357, 3cage and Roblox. Take 15 seconds centered on each
source duration, stretch to 720 by 720, and preserve AAC audio. Expose the
existing sound controls for all three clips. Keep the original files intact.
The user requested middle sections after supplying audio-bearing files.
Verify video dimensions, duration and non-silent audio, then check live mute
and unmute behavior for each clip. Source links remain available.


### 2026-12-28 portfolio-only sound and hero fit

The Sound control appears only on /jorj1357/portfolio. It governs portfolio
players, with sound off by default and 10% initial volume where supported.
Other site pages retain their own audio behavior. The opening video keeps a
square frame sized to the available viewport width and height. Show the entire
frame without cropping, including on wide or short screens. Keep the header,
title and caption visible when space permits.

Decision log
- The user reported the wide-screen hero showing a 16:9 cutout. Fit the square
  player within the space remaining after the opening controls and caption.
  Verify the frame bounds on wide desktop and narrow mobile viewports.
- RocketGPU already uses the supplied David Smith file's first 15 seconds with
  AAC audio. Verify the deployed asset and source audio before replacing it.
