# Portfolio media and networking

- Task ID: portfolio-media
- Owner: portfolio-media
- Status: local implementation verified, production deployment pending

## Changes

- Add compressed silent gameplay and RocketGPU clips, plus a gameplay poster.
- Attempt muted inline autoplay and offer manual playback controls.
- Load the project clip when its disclosure opens.
- Add networking timing context and references, supplied video links, and dated music links.

## Verification

- FFprobe confirmed both clips are 15 seconds, H.264, with no audio stream.
- Production build and focused ESLint passed.
- Headless Chrome played both clips with muted state true. The project clip was not requested before opening its disclosure.
- The About route and listener text were checked in Chrome.
- Live deployment remains pending because the documented website-only activation path is unvalidated.

## Decision record

Problem: The portfolio used an older preview and did not explain the network timeline or link the supplied media.

Options: Streaming the original files was rejected because they contain audio and are much larger. Silent local MP4s were chosen.

Why this option: Fast-start compressed files support immediate playback and keep unexpected audio off the page.

Falsifiable check: Chrome plays the hero without a click, the project clip loads on disclosure, and neither file contains audio.

Design decision: docs/specs/website/portfolio-and-local-development.md
