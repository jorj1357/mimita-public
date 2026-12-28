# Square portfolio clips

## Decision record

- Problem: Mobile landing centering left a large gap above the header.
  Existing videos used contain sizing and three projects lacked video slots.
- Option 1: Crop all videos to square with cover. Rejected because it removes
  the sides of the original footage.
- Option 2: Stretch the player to square and prepare local clips with FFmpeg.
  Chosen to retain the image and support repeatable local clipping.
- Check: Browser shows a compact opening and square filled video. A generated
  test clip is 720 by 720 and detects substantial encoded borders.
- Rollback: Restore the previous spacing and video rules, remove the clip
  component, helper files and ignore exceptions.
- Decision log: docs/specs/website/portfolio-and-local-development.md,
  R-PORTFOLIO-CLIPS-06.

## Exact changes

### website/src/pages/Portfolio.jsx

No prior text for the new clip loader and component.

Lines 11-14, added or replaced content.

```jsx
// Prepared local clips are added automatically by prepare-portfolio-clip.py.
const preparedClips = import.meta.glob("../assets/portfolio-clips/*.mp4", {
  eager: true, query: "?url", import: "default"
})
```

Lines 143-163, added or replaced content.

```jsx
function PortfolioClip({ project, videoId, label, motionEnabled, start = 0 }) {
  const src = preparedClips[`../assets/portfolio-clips/${project}.mp4`]
  const url = `https://www.youtube.com/watch?v=${videoId}${start ? `&t=${start}s` : ""}`
  return (
    <div className="portfolio-clip">
      {src ? (
        <SilentVideo src={src} label={label} motionEnabled={motionEnabled} controls />
      ) : (
        <figure className="portfolio-clip-preview">
          <a href={url}>
            <img src={`https://i.ytimg.com/vi/${videoId}/mqdefault.jpg`}
              alt={`${label} on YouTube`} loading="lazy" />
          </a>
          <figcaption><a href={url}>Watch {label} on YouTube ↗</a></figcaption>
        </figure>
      )}
      {src && <p><a href={url}>Original video ↗</a></p>}
    </div>
  )
}

```

Lines 273-273, added or replaced content.

```jsx
            <PortfolioClip project="jorj1357" videoId="ZsiJ1P6rYDw" label="jorj1357 video" motionEnabled={motionEnabled} />
```

Lines 285-285, added or replaced content.

```jsx
            <PortfolioClip project="3cage" videoId="nage43yLyU8" label="3cage video" motionEnabled={motionEnabled} />
```

Lines 295-295, added or replaced content.

```jsx
            <PortfolioClip project="roblox" videoId="q0Uo8iWzxzU" label="Roblox games video" motionEnabled={motionEnabled} start={268} />
```

### website/src/styles/portfolio.css

- Line 92 changed `object-fit: contain` to `object-fit: fill`.
- Lines 411-412 changed
  `:is(.portfolio-mode-3, .portfolio-mode-4) .silent-video { padding: 6px; }`
  to `:is(.portfolio-mode-3, .portfolio-mode-4) .silent-video { padding: 0; }`.

Before, the video rule contained `aspect-ratio: 16 / 9; object-fit: contain;`.
After, it contains `aspect-ratio: 1; object-fit: fill;`.
Before, page padding ended in `50px`, now it ends in `12px`.
Before, the footer used `margin: 24px 0 0;`, now it uses
`margin: 10px 0 0;`. The video frame padding changed from `padding: 6px;` to `padding: 0;`. The previous mobile landing used
`min-height: calc(100svh - 6px);` and `justify-content: center;`.

Lines 463-477, added or replaced content.

```css
/* R-PORTFOLIO-CLIPS-06. Keep the opening compact and media square. */
.portfolio-landing { display: flow-root; }
.portfolioPage .portfolio-clip-preview {
  width: 100%;
  max-width: 720px;
  margin: 12px 0;
}
.portfolio-clip-preview a { display: block; }
.portfolio-clip-preview img {
  display: block;
  width: 100%;
  aspect-ratio: 1;
  object-fit: fill;
}
.portfolio-clip-preview figcaption a { display: inline; }
```

### website/scripts/prepare-portfolio-clip.py

No prior file.

Lines 1-90, added or replaced content.

```python
"""Prepare a square portfolio clip from a local video you are authorized to use.

Example
    python website/scripts/prepare-portfolio-clip.py "recording.mp4" jorj1357 --start 12 --duration 20
"""

import argparse
from collections import Counter
from pathlib import Path
import re
import shutil
import subprocess
import sys


ASSETS = Path(__file__).resolve().parents[1] / "src" / "assets" / "portfolio-clips"


def detect_borders(ffmpeg, source, start, duration):
    """Crop only substantial black borders consistently seen in the sample."""
    command = [
        ffmpeg, "-hide_banner", "-ss", str(start), "-i", str(source),
        "-t", str(min(duration, 5)), "-vf", "cropdetect=24:2:0",
        "-an", "-f", "null", "-",
    ]
    result = subprocess.run(command, capture_output=True, text=True, errors="replace", check=True)
    matches = re.findall(r"crop=(\d+):(\d+):(\d+):(\d+)", result.stderr)
    if not matches:
        return None
    (width, height, x, y), count = Counter(matches).most_common(1)[0]
    if count < len(matches) * 0.8:
        return None
    width, height, x, y = map(int, (width, height, x, y))
    if x > width * 0.03 or y > height * 0.03:
        return f"crop={width}:{height}:{x}:{y}"
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="Local video file")
    projects = ["jorj1357", "3cage", "roblox"]
    parser.add_argument("project", nargs="?", choices=projects)
    parser.add_argument("--start", type=float, help="Start time in seconds")
    parser.add_argument("--duration", type=float, default=20, help="Clip length in seconds")
    parser.add_argument("--output", type=Path, help="Override the portfolio asset path")
    parser.add_argument("--replace", action="store_true", help="Replace an existing output")
    args = parser.parse_args()
    if args.project is None:
        print("Choose a project")
        for index, project in enumerate(projects, 1):
            print(f"  {index}. {project}")
        choice = input("Project number: ").strip()
        if choice not in ("1", "2", "3"):
            parser.error("Choose 1, 2 or 3")
        args.project = projects[int(choice) - 1]
    if args.start is None:
        args.start = 268 if args.project == "roblox" else 0
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        parser.error("FFmpeg must be installed and available on PATH")
    if not args.source.is_file():
        parser.error("The source must be an existing local file")
    if args.start < 0 or args.duration <= 0:
        parser.error("Start must be nonnegative and duration must be positive")
    output = args.output or ASSETS / f"{args.project}.mp4"
    if output.resolve() == args.source.resolve():
        parser.error("Output must differ from the source")
    if output.exists() and not args.replace:
        parser.error("Output already exists. Use --replace to overwrite it")
    output.parent.mkdir(parents=True, exist_ok=True)
    try:
        crop = detect_borders(ffmpeg, args.source, args.start, args.duration)
        filters = ([crop] if crop else []) + ["scale=720:720", "setsar=1"]
        subprocess.run([
            ffmpeg, "-hide_banner", "-loglevel", "error", "-y" if args.replace else "-n",
            "-ss", str(args.start), "-i", str(args.source), "-t", str(args.duration),
            "-map", "0:v:0", "-map", "0:a:0?", "-vf", ",".join(filters),
            "-c:v", "libx264", "-preset", "fast", "-crf", "22", "-pix_fmt", "yuv420p",
            "-c:a", "aac", "-movflags", "+faststart", str(output),
        ], check=True)
    except subprocess.CalledProcessError as error:
        print(f"FFmpeg failed with exit code {error.returncode}", file=sys.stderr)
        return 1
    print(f"Prepared {output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
```

### website/scripts/prepare-portfolio-clip.bat

No prior file.

Lines 1-9, added or replaced content.

```bat
@echo off
if "%~1"=="" (
  echo Drag a local video file onto this .bat file to prepare a portfolio clip.
  pause
  exit /b 1
)
python "%~dp0prepare-portfolio-clip.py" "%~1"
echo.
pause
```

### website/.gitignore

No prior exceptions for these clips.

Lines 15-17, added or replaced content.

```gitignore
!src/assets/portfolio-clips/jorj1357.mp4
!src/assets/portfolio-clips/3cage.mp4
!src/assets/portfolio-clips/roblox.mp4
```

### docs/specs/website/portfolio-and-local-development.md

No prior text for this rule.

Lines 227-257, added or replaced content.

```markdown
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
```

## Validation

- Vite production build and focused ESLint passed.
- Edge checked 320x568, 390x844, 768x1024 and 1440x900.
- FFmpeg converted a synthetic letterboxed clip to 720x720, sample aspect 1:1.
  Border detection reported crop=640:360:0:40.
- The three requested video files were unavailable locally. Linked thumbnails
  are shown until the user supplies authorized local footage.
- No production deployment was performed.
