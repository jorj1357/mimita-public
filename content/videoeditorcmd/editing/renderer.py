from __future__ import annotations

from pathlib import Path
from dataclasses import replace

from core.debug import debug
from core.ffmpeg import command_to_string, encoder_args, run_ffmpeg
from core.file_types import is_image, is_video
from core.paths import ensure_work_dirs
from core.render_plan import RenderPlan, save_render_plan
from core.marker_project import marker_instances
from editing.filtergraph import build_filtergraph


def _add_looped_visual_input(
    args: list[str],
    path: Path,
    duration: float,
    loop_image: bool = False,
) -> None:
    if loop_image:
        args.extend(["-loop", "1"])

    if path.suffix.lower() == ".gif":
        args.extend(["-ignore_loop", "0"])

    if is_video(path):
        args.extend(["-stream_loop", "-1"])

    args.extend(["-t", f"{duration:.3f}", "-i", str(path)])

def build_ffmpeg_args(plan: RenderPlan) -> list[str]:
    ensure_work_dirs()
    filtergraph, video_label, audio_label = build_filtergraph(plan)

    args: list[str] = [
        "-ss",
        f"{plan.source_start:.3f}",
        "-t",
        f"{plan.clip_duration:.3f}",
        "-i",
        str(plan.input_path),
    ]

    for overlay in plan.media_overlays:
        _add_looped_visual_input(args, overlay.path, overlay.duration, loop_image=is_image(overlay.path))

    if plan.branding.watermark_path:
        _add_looped_visual_input(args, plan.branding.watermark_path, plan.clip_duration, loop_image=is_image(plan.branding.watermark_path))

    if plan.branding.intro_outro_path:
        _add_looped_visual_input(args, plan.branding.intro_outro_path, plan.clip_duration, loop_image=is_image(plan.branding.intro_outro_path))

    for overlay in plan.audio_tracks:
        if not overlay.path.is_file():
            raise FileNotFoundError(f"Audio file not found: {overlay.path}")
        args.extend(["-i", str(overlay.path)])

    for marker, preset in marker_instances(plan.marker_presets, plan.markers, plan.clip_duration):
        for path in (preset.image_path, preset.audio_path):
            if path and not Path(path).is_file():
                raise FileNotFoundError(f"Marker {marker.id} asset not found: {path}")
        if preset.image_path:
            _add_looped_visual_input(args, Path(preset.image_path),
                                   min(preset.duration, plan.clip_duration - marker.time),
                                   loop_image=is_image(Path(preset.image_path)))
        if preset.audio_path:
            args.extend(["-i", preset.audio_path])

    args.extend(["-filter_complex", filtergraph, "-map", f"[{video_label}]"])
    if audio_label:
        args.extend(["-map", f"[{audio_label}]"])
    else:
        args.extend(["-map", "0:a?"])

    args.extend(encoder_args(plan.encoder_settings))

    args.extend(["-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", str(plan.output_path)])
    return args


def build_ffmpeg_command(plan: RenderPlan) -> list[str]:
    return ["ffmpeg", "-hide_banner", "-y", *build_ffmpeg_args(plan)]


def build_preview_command(plan: RenderPlan, start: float, length: float) -> list[str]:
    """Render a short window using the export graph's original project clock."""
    visible = [marker for marker, preset in marker_instances(plan.marker_presets, plan.markers, plan.clip_duration)
               if marker.time < start + length and marker.time + preset.duration > start]
    plan = replace(plan, markers=visible)
    command = build_ffmpeg_command(plan)
    command[command.index("-ss") + 1] = f"{plan.source_start + start:.9f}"
    command[command.index("-t") + 1] = f"{length:.9f}"
    index = command.index("-filter_complex") + 1
    graph = command[index]
    if start:
        graph = graph.replace("[0:v]", f"[0:v]setpts=PTS+{start:.9f}/TB,", 1)
        if plan.source_has_audio and "[0:a]" in graph:
            graph = graph.replace("[0:a]", "[preview_base_audio]")
            graph = f"[0:a]asetpts=PTS+{start:.9f}/TB[preview_base_audio];" + graph
        elif plan.source_has_audio:
            map_index = command.index("-map", command.index("-map") + 1) + 1
            command[map_index] = "[preview_base_audio]"
            graph += f";[0:a]asetpts=PTS+{start:.9f}/TB[preview_base_audio]"
    label = command[command.index("-map") + 1]
    graph += f";{label}scale=640:-2[preview]"
    command[index] = graph
    command[command.index("-map") + 1] = "[preview]"
    command[1:1] = ["-filter_complex_threads", "1"]
    command[-1:-1] = ["-ss", f"{start:.9f}", "-t", f"{length:.9f}"]
    return command


def render_video(plan: RenderPlan, dry_run: bool = False) -> None:
    ensure_work_dirs()
    debug(f"Rendering clip: {plan.input_path}", "render")
    plan_path = save_render_plan(plan)
    debug(f"Saved render plan: {plan_path}", "plan")
    args = build_ffmpeg_args(plan)
    if dry_run:
        debug("Dry run enabled; ffmpeg will not be executed.", "render")
        debug(command_to_string(["ffmpeg", "-hide_banner", "-y", *args]), "ffmpeg")
        return
    run_ffmpeg(args)
    debug(f"Saved output: {plan.output_path}", "done")
