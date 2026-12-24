from __future__ import annotations

from pathlib import Path

from automation.ranges import TimeRange
from core.debug import debug
from core.ffmpeg import detect_encoder, run_ffmpeg
from core.ffprobe import has_audio_stream
from core.paths import build_automation_output_path, ensure_work_dirs


def stitch_ranges(
    input_path: Path,
    keep_ranges: list[TimeRange],
    output_path: Path | None = None,
    dry_run: bool = False,
) -> Path:
    if not keep_ranges:
        raise ValueError("Cannot stitch without at least one keep range.")

    ensure_work_dirs()
    target = output_path or build_automation_output_path(input_path, "stitched")
    source_has_audio = has_audio_stream(input_path)
    filtergraph = build_stitch_filtergraph(keep_ranges, source_has_audio=source_has_audio)
    args = ["-i", str(input_path), "-filter_complex", filtergraph, "-map", "[vout]"]
    if source_has_audio:
        args.extend(["-map", "[aout]"])

    encoder = detect_encoder()
    video_encoder = str(encoder.get("video_encoder", "libx264"))
    args.extend(["-c:v", video_encoder])
    if video_encoder == "h264_nvenc":
        args.extend(["-preset", str(encoder.get("preset_arg", "p4")), "-b:v", str(encoder.get("bitrate", "8M"))])
    else:
        args.extend(["-preset", str(encoder.get("preset_arg", "veryfast")), "-crf", str(encoder.get("crf_arg", "21"))])
    args.extend(["-pix_fmt", "yuv420p"])
    if source_has_audio:
        args.extend(["-c:a", "aac", "-b:a", "192k"])
    args.extend(["-movflags", "+faststart", str(target)])

    debug(f"Stitching {len(keep_ranges)} range(s) into: {target}", "automation")
    if dry_run:
        from core.ffmpeg import command_to_string

        debug("Dry run enabled; stitch ffmpeg will not be executed.", "automation")
        debug(command_to_string(["ffmpeg", "-hide_banner", "-y", *args]), "ffmpeg")
        return target

    run_ffmpeg(args)
    debug(f"Saved stitched draft: {target}", "done")
    return target


def build_stitch_filtergraph(keep_ranges: list[TimeRange], source_has_audio: bool = True) -> str:
    steps: list[str] = []
    concat_inputs: list[str] = []
    for index, item in enumerate(keep_ranges):
        v_label = f"v{index}"
        steps.append(
            f"[0:v]trim=start={item.start:.3f}:end={item.end:.3f},setpts=PTS-STARTPTS[{v_label}]"
        )
        concat_inputs.append(f"[{v_label}]")
        if source_has_audio:
            a_label = f"a{index}"
            steps.append(
                f"[0:a]atrim=start={item.start:.3f}:end={item.end:.3f},asetpts=PTS-STARTPTS[{a_label}]"
            )
            concat_inputs.append(f"[{a_label}]")
    if source_has_audio:
        steps.append(f"{''.join(concat_inputs)}concat=n={len(keep_ranges)}:v=1:a=1[vout][aout]")
    else:
        steps.append(f"{''.join(concat_inputs)}concat=n={len(keep_ranges)}:v=1:a=0[vout]")
    filtergraph = ";".join(steps)
    debug(filtergraph, "filter")
    return filtergraph
