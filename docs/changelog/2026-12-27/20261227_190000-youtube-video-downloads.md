# YouTube video downloads

## Decision record

- The live site returned its SPA shell, whose JavaScript lacked the portfolio
  route. The portfolio exists in the local source.
- The requested folder already has an editor entry point. Replacing it would
  break editing. A separate script keeps the existing workflow intact.
- The downloader selects video-only streams. Music audio requires a local
  user-supplied source. The three requested visuals were downloaded and
  converted to square clips.
- Check the URL parser, video stream metadata, frontend build and rendered
  video elements. Roll back by removing the new tool and the three clips.
- Portfolio decision log is in docs/specs/website/portfolio-and-local-development.md.

## Exact changes

### content/videoeditorcmd/youtube_downloads.py

No prior file. Added lines 1-84.

```python
"""Download silent YouTube video tracks using their titles as filenames.

Run `python youtube_downloads.py` to paste links, or pass links as arguments.
The local .yt-venv environment supplies yt-dlp.
"""

from __future__ import annotations

import importlib.util
from pathlib import Path
import re
import subprocess
import sys
from urllib.parse import parse_qs, urlparse

ROOT = Path(__file__).resolve().parent
OUTPUT = ROOT / "output" / "ytdownloads"
VENV_PYTHON = ROOT / ".yt-venv" / "Scripts" / "python.exe"
VIDEO_ID = re.compile(r"^[A-Za-z0-9_-]{11}$")


def video_urls(text: str) -> list[str]:
    """Extract individual YouTube videos, discarding playlist and time parameters."""
    urls = []
    for raw in re.findall(r'https?://[^\s<>"\]]+', text.replace(r"\&", "&")):
        parsed = urlparse(raw.rstrip(").,;"))
        host = (parsed.hostname or "").lower()
        parts = parsed.path.strip("/").split("/")
        video_id = ""
        if host == "youtu.be":
            video_id = parts[0]
        elif host in {"youtube.com", "www.youtube.com", "m.youtube.com", "music.youtube.com"}:
            if parts[0] == "watch":
                video_id = parse_qs(parsed.query).get("v", [""])[0]
            elif len(parts) > 1 and parts[0] in {"shorts", "live", "embed"}:
                video_id = parts[1]
        if VIDEO_ID.fullmatch(video_id) and video_id not in urls:
            urls.append(video_id)
    return [f"https://www.youtube.com/watch?v={video_id}" for video_id in urls]


def main() -> int:
    if importlib.util.find_spec("yt_dlp") is None:
        if VENV_PYTHON.is_file() and Path(sys.executable).resolve() != VENV_PYTHON.resolve():
            return subprocess.call([str(VENV_PYTHON), str(Path(__file__).resolve()), *sys.argv[1:]])
        print('Install yt-dlp with: python -m pip install "yt-dlp[default]"', file=sys.stderr)
        return 1

    if sys.argv[1:]:
        text = "\n".join(sys.argv[1:])
    else:
        print("Paste one or more YouTube links, one per line. Press Enter on an empty line to start.")
        pasted = []
        try:
            while line := input().strip():
                pasted.append(line)
        except EOFError:
            pass
        text = "\n".join(pasted)
    urls = video_urls(text)
    if not urls:
        print("No valid YouTube video links found.", file=sys.stderr)
        return 1
    OUTPUT.mkdir(parents=True, exist_ok=True)
    failures = 0
    for index, url in enumerate(urls, 1):
        print(f"\n[{index}/{len(urls)}] {url}", flush=True)
        # Require a video-only stream. Never fall back to a combined audio stream.
        command = [
            sys.executable, "-m", "yt_dlp", "--ignore-config", "--no-playlist",
            "--js-runtimes", "node", "--windows-filenames", "--no-overwrites",
            "--format", "bestvideo[ext=mp4][acodec=none]/bestvideo[acodec=none]",
            "--paths", str(OUTPUT), "--output", "%(title)s.%(ext)s", "--", url,
        ]
        if subprocess.run(command, check=False).returncode:
            failures += 1
    print(f"\nOutput: {OUTPUT}")
    if failures:
        print(f"{failures} download(s) failed.", file=sys.stderr)
    return int(failures > 0)


if __name__ == "__main__":
    sys.exit(main())
```

### content/videoeditorcmd/requirements-youtube-downloads.txt

No prior file. Added lines 1-1.

```text
yt-dlp[default]
```

### content/videoeditorcmd/setup-youtube-downloads.bat

No prior file. Added lines 1-9.

```bat
@echo off
cd /d "%~dp0"
if not exist ".yt-venv\Scripts\python.exe" (
  python -m venv .yt-venv
  if errorlevel 1 exit /b 1
)
".yt-venv\Scripts\python.exe" -m pip install -r requirements-youtube-downloads.txt
if errorlevel 1 exit /b 1
echo Ready. Run python youtube_downloads.py to paste links.
```

### content/videoeditorcmd/.gitignore

No prior file. Added lines 1-2.

```gitignore
/.yt-venv/
/output/ytdownloads/
```

### content/videoeditorcmd/README.md

No prior text for the appended section at lines 418-427.

```markdown
## YouTube video downloads

Run `setup-youtube-downloads.bat` once, then run
`python youtube_downloads.py`. Paste one link per line and press Enter on an
empty line. You can also pass multiple quoted links as command arguments.

Files use the YouTube title and go to `output/ytdownloads/`. The downloader
selects video-only streams and omits audio. It requires Node.js and a
YouTube video format without an audio track. Existing files are preserved.
The editor's `main.py` remains available for normal editing.
```

### docs/specs/website/portfolio-and-local-development.md

No prior text for the appended section at lines 259-265.

```markdown
### 2026-12-27 decision

Prepare the three requested portfolio visuals as local 20-second square clips.
Use the Roblox segment beginning at 268 seconds. The standalone
`content/videoeditorcmd/youtube_downloads.py` tool saves video-only streams
under their titles in `output/ytdownloads/`. Audio requires a user-supplied
local source. Verify the clips are 720 by 720 and appear in the frontend build.
```

- `website\src\assets\portfolio-clips\jorj1357.mp4` had no prior file. Added a 20-second 720x720 video-only clip. SHA-256 `5000804aeb3cfc054168d6672125acd83e518beb725976d6c619d39e1836443c`.

- `website\src\assets\portfolio-clips\3cage.mp4` had no prior file. Added a 20-second 720x720 video-only clip. SHA-256 `4d54a7ae9804432f38eac6bca85bafb388b623ed1dd9a762329f61193357bd7f`.

- `website\src\assets\portfolio-clips\roblox.mp4` had no prior file. Added a 20-second 720x720 video-only clip. SHA-256 `4f624348f1e1c4442c5fd5c5f372d129acce5a298d855caabf1d001dfa3ed3d5`.

## Validation

- Downloaded all three requested video-only tracks into the ignored
  content/videoeditorcmd/output/ytdownloads directory using yt-dlp.
- FFprobe confirmed video-only streams in each square clip.
- Vite built successfully. Edge loaded all seven videos with readyState 4,
  object-fit fill and aspect ratio 1:1.
- Live HTML returned HTTP 200, but its JavaScript lacked the portfolio route.
  No production deployment was performed.
