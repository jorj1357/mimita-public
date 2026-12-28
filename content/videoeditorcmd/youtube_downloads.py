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
