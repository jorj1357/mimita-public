import os
import subprocess
from pathlib import Path

TARGET_MB = 8
AUDIO_KBPS = 96

def run(cmd):
    subprocess.run(cmd, check=True)

def get_duration(path):
    cmd = [
        "ffprobe", "-v", "error",
        "-show_entries", "format=duration",
        "-of", "default=noprint_wrappers=1:nokey=1",
        str(path)
    ]
    return float(subprocess.check_output(cmd).decode().strip())

def compress_video(input_path):
    input_path = Path(str(input_path).strip().strip('"'))
    if not input_path.exists():
        print("File not found.")
        raise FileNotFoundError(input_path)

    duration = get_duration(input_path)

    if duration <= 0:
        raise ValueError("Video duration must be positive")
    # Leave room for the container and bitrate variation.
    target_kbits = TARGET_MB * 8192 * 0.97
    audio_kbps = min(AUDIO_KBPS, max(16, int(target_kbits / duration * 0.2)))
    video_kbps = int(target_kbits / duration - audio_kbps)
    if video_kbps < 1:
        raise ValueError("Video is too long for the requested size")

    output_path = input_path.with_name(input_path.stem + "_8mb.mp4")
    index = 2
    while output_path.exists():
        output_path = input_path.with_name(f"{input_path.stem}_8mb_{index}.mp4")
        index += 1

    print(f"\nDuration: {duration:.2f}s")
    print(f"Video bitrate: {video_kbps} kbps")
    print(f"Output: {output_path}\n")

    cmd = [
        "ffmpeg", "-y",
        "-hwaccel", "cuda",
        "-i", str(input_path),

        "-c:v", "h264_nvenc",
        "-preset", "p4",
        "-b:v", f"{video_kbps}k",
        "-maxrate", f"{video_kbps}k",
        "-bufsize", f"{video_kbps * 2}k",

        "-c:a", "aac",
        "-b:a", f"{audio_kbps}k",

        "-movflags", "+faststart",
        str(output_path)
    ]

    try:
        run(cmd)
    except subprocess.CalledProcessError:
        # CUDA/NVENC may be unavailable even when listed by ffmpeg.
        cmd = ["ffmpeg", "-y", "-i", str(input_path), "-c:v", "libx264",
               "-preset", "veryfast", "-b:v", f"{video_kbps}k",
               "-maxrate", f"{video_kbps}k", "-bufsize", f"{video_kbps * 2}k",
               "-c:a", "aac", "-b:a", f"{audio_kbps}k", "-movflags", "+faststart",
               str(output_path)]
        run(cmd)

    size_mb = output_path.stat().st_size / (1024 * 1024)
    print(f"\nDone. Final size: {size_mb:.2f} MB")

    if size_mb > TARGET_MB:
        print("Slightly over 8MB. Run again on the output file if needed.")

    return output_path

if __name__ == "__main__":
    print("Drop video file here, then press Enter:")
    video = input("> ")
    compress_video(video)
    input("\nPress Enter to exit...")
