from __future__ import annotations

import shutil
import subprocess
import time

from config.app_config import CPU_ENCODER, NVENC_ENCODER
from core.debug import debug, warn


class FfmpegError(RuntimeError):
    def __init__(self, command: list[str], returncode: int, stderr: str) -> None:
        self.command = command
        self.returncode = returncode
        self.stderr = stderr
        super().__init__(self._build_message())

    def _build_message(self) -> str:
        tail = "\n".join(self.stderr.strip().splitlines()[-20:])
        command = command_to_string(self.command)
        return f"ffmpeg failed with exit code {self.returncode}\nCommand: {command}\nLast ffmpeg output:\n{tail}"


def ensure_ffmpeg_available() -> bool:
    found = shutil.which("ffmpeg") is not None
    debug("ffmpeg found on PATH." if found else "ffmpeg not found on PATH.", "ffmpeg")
    return found


def ensure_ffplay_available() -> bool:
    found = shutil.which("ffplay") is not None
    debug("ffplay found on PATH." if found else "ffplay not found on PATH.", "ffmpeg")
    return found


def run_ffmpeg(args: list[str]) -> None:
    command = ["ffmpeg", "-hide_banner", "-y", *args]
    debug("Running ffmpeg...", "render")
    debug(command_to_string(command), "ffmpeg")
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode != 0:
        raise FfmpegError(command, result.returncode, result.stderr)
    if result.stderr.strip():
        debug("\n".join(result.stderr.strip().splitlines()[-8:]), "ffmpeg")

def run_ffmpeg_monitored(args: list[str], stall_timeout: float = 90.0) -> None:
    command = [
        "ffmpeg",
        "-hide_banner",
        "-stats_period", "0.2",
        "-y",
        *args,
    ]

    debug("Running ffmpeg with live progress...", "render")
    debug(command_to_string(command), "ffmpeg")

    process = subprocess.Popen(
        command,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.PIPE,
        text=True,
        bufsize=1,
    )

    stderr_lines: list[str] = []
    last_output = time.monotonic()
    render_start = time.monotonic()

    try:
        assert process.stderr is not None

        while True:
            elapsed_render = time.monotonic() - render_start

            print(
                f"\r[ClipForge][LIVE] Rendering... {elapsed_render:.1f}s",
                end="",
                flush=True,
            )

            line = process.stderr.readline()

            if line:
                last_output = time.monotonic()

                clean = line.strip()

                if clean:
                    stderr_lines.append(clean)

                    if _is_progress_line(clean):
                        print(f"\r[ClipForge][PROGRESS] {clean}", flush=True)

                continue

            if process.poll() is not None:
                break

            if time.monotonic() - last_output > stall_timeout:
                process.kill()

                stderr = "\n".join(stderr_lines)

                raise FfmpegError(
                    command,
                    -1,
                    f"ffmpeg stalled for {stall_timeout:.0f}s\n{stderr}"
                )

            time.sleep(0.05)

    finally:
        if process.stderr:
            process.stderr.close()

    print()

    returncode = process.wait()
    stderr = "\n".join(stderr_lines)

    if returncode != 0:
        raise FfmpegError(command, returncode, stderr)

    if stderr.strip():
        debug("\n".join(stderr.strip().splitlines()[-8:]), "ffmpeg")

def _is_progress_line(line: str) -> bool:
    return line.startswith("frame=") or " time=" in line or line.startswith("size=")


def command_to_string(command: list[str]) -> str:
    return " ".join(_quote_arg(part) for part in command)


def _quote_arg(value: str) -> str:
    if not value:
        return '""'
    if any(ch.isspace() for ch in value) or any(ch in value for ch in "'\"[];"):
        return '"' + value.replace('"', '\\"') + '"'
    return value


def detect_encoder() -> dict[str, str | int]:
    try:
        result = subprocess.run(
            ["ffmpeg", "-hide_banner", "-encoders"],
            check=True,
            capture_output=True,
            text=True,
        )
        if NVENC_ENCODER in result.stdout:
            failures: list[str] = []
            for preset in ("p4", "fast", "default"):
                test = _test_nvenc(preset)
                if test.returncode == 0:
                    debug(f"Using NVIDIA NVENC encoder with preset {preset}.", "render")
                    return {
                        "video_encoder": NVENC_ENCODER,
                        "preset_arg": preset,
                        "cq_arg": "21",
                        "bitrate": "8M",
                    }
                failures.append(f"{preset}: " + ("\n".join(test.stderr.strip().splitlines()[-4:]) or "no stderr returned"))
            warn("NVENC is listed by ffmpeg but all test encodes failed; falling back to CPU. Reason: " + " | ".join(failures))
    except (subprocess.CalledProcessError, FileNotFoundError) as exc:
        warn(f"Could not inspect ffmpeg encoders: {exc}")

    debug("Using CPU x264 encoder.", "render")
    return {
        "video_encoder": CPU_ENCODER,
        "preset_arg": "veryfast",
        "crf_arg": "21",
        "bitrate": "8M",
    }


def encoder_args(settings: dict[str, str | int]) -> list[str]:
    encoder = str(settings.get("video_encoder", "libx264"))
    args: list[str] = ["-c:v", encoder]
    if encoder == "h264_nvenc":
        args.extend(["-preset", str(settings.get("preset_arg", "p4")), "-b:v", str(settings.get("bitrate", "8M"))])
    else:
        args.extend(["-preset", str(settings.get("preset_arg", "veryfast")), "-crf", str(settings.get("crf_arg", "21"))])
    return args


def _test_nvenc(preset: str) -> subprocess.CompletedProcess[str]:
    command = [
        "ffmpeg",
        "-hide_banner",
        "-loglevel",
        "error",

        "-f",
        "lavfi",
        "-i",
        "testsrc=size=1280x720:rate=30",

        "-t",
        "1",

        "-pix_fmt",
        "yuv420p",

        "-c:v",
        NVENC_ENCODER,
    ]

    if preset != "default":
        command.extend(["-preset", preset])

    command.append("nvenc_test.mp4")

    result = subprocess.run(command, capture_output=True, text=True)

    try:
        import os
        if os.path.exists("nvenc_test.mp4"):
            os.remove("nvenc_test.mp4")
    except Exception:
        pass

    return result

