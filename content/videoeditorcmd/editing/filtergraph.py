from __future__ import annotations

from dataclasses import dataclass, field

from core.debug import debug
from core.render_plan import RenderPlan
from core.marker_project import marker_instances
from editing.branding import bottom_center_expr, watermark_scale_filter
from editing.crop_modes import base_video_filter
from editing.media_overlay import placement_expr
from editing.text_overlay import drawtext_filter


@dataclass(slots=True)
class FilterGraphResult:
    filtergraph: str
    video_label: str
    audio_label: str | None


@dataclass(slots=True)
class FilterGraphBuilder:
    video_steps: list[str] = field(default_factory=list)
    audio_steps: list[str] = field(default_factory=list)

    def add_video(self, step: str) -> None:
        self.video_steps.append(step)
        debug(step, "filter")

    def add_audio(self, step: str) -> None:
        self.audio_steps.append(step)
        debug(step, "filter")

    def build(self) -> str:
        return ";".join(self.video_steps + self.audio_steps)


def build_filtergraph(plan: RenderPlan) -> tuple[str, str, str | None]:
    result = build_filtergraph_result(plan)
    return result.filtergraph, result.video_label, result.audio_label


def build_filtergraph_result(plan: RenderPlan) -> FilterGraphResult:
    graph = FilterGraphBuilder()
    video_label = "v0"
    audio_labels = ["[0:a]" if plan.source_has_audio else "[baseaudio]"]

    graph.add_video(
        f"[0:v]{base_video_filter(plan.output_width, plan.output_height, plan.crop_mode, plan.crop_rect)}[{video_label}]"
    )

    if plan.text_overlay.text:
        next_label = "v_text"
        text_filter = drawtext_filter(
            plan.text_overlay.text,
            plan.output_width,
            plan.output_height,
            plan.text_overlay.color,
            plan.text_overlay.timing_mode,
            plan.clip_duration,
        )
        graph.add_video(f"[{video_label}]{text_filter}[{next_label}]")
        video_label = next_label

    input_index = 1
    overlay_count = 0
    audio_count = 0

    for overlay in plan.media_overlays:
        overlay_count += 1
        faded = f"ov{overlay_count}f"
        next_label = f"v_ov{overlay_count}"
        overlay_width = max(160, int(plan.output_width * 0.35))
        alpha = "format=rgba"
        if overlay.fade_out:
            fade_start = overlay.start_time + max(0.0, overlay.duration - 0.25)
            alpha += f",fade=t=out:st={fade_start:.3f}:d=0.25:alpha=1"
        graph.add_video(
            f"[{input_index}:v]scale={overlay_width}:-1,{alpha}[{faded}]"
        )
        x, y = placement_expr(overlay.placement)
        enable = (
            f"between(t\\,{overlay.start_time:.3f}\\,"
            f"{overlay.start_time + overlay.duration:.3f})"
        )
        graph.add_video(
            f"[{video_label}][{faded}]overlay=x={x}:y={y}:enable='{enable}'[{next_label}]"
        )
        video_label = next_label
        input_index += 1

    if plan.branding.watermark_path:
        wm_label = "wm"
        next_label = "v_wm"
        graph.add_video(f"[{input_index}:v]{watermark_scale_filter(plan.output_width)},format=rgba[{wm_label}]")
        x, y = bottom_center_expr()
        graph.add_video(f"[{video_label}][{wm_label}]overlay=x={x}:y={y}[{next_label}]")
        video_label = next_label
        input_index += 1

    if plan.branding.intro_outro_path:
        logo_intro = "logo_intro"
        logo_outro = "logo_outro"
        intro_label = "v_intro_logo"
        outro_label = "v_outro_logo"
        logo_width = max(180, int(plan.output_width * 0.4))
        graph.add_video(
            f"[{input_index}:v]scale={logo_width}:-1,format=rgba,split=2[{logo_intro}raw][{logo_outro}raw]"
        )
        graph.add_video(f"[{logo_intro}raw]fade=t=out:st=0:d=1:alpha=1[{logo_intro}]")
        fade_in_start = max(0.0, plan.clip_duration - 1.0)
        graph.add_video(f"[{logo_outro}raw]fade=t=in:st={fade_in_start:.3f}:d=1:alpha=1[{logo_outro}]")
        x, y = placement_expr("middle middle")
        graph.add_video(
            f"[{video_label}][{logo_intro}]overlay=x={x}:y={y}:enable='between(t\\,0\\,1)'[{intro_label}]"
        )
        graph.add_video(
            f"[{intro_label}][{logo_outro}]overlay=x={x}:y={y}:enable='between(t\\,{fade_in_start:.3f}\\,{plan.clip_duration:.3f})'[{outro_label}]"
        )
        video_label = outro_label
        input_index += 1

    for overlay in plan.audio_tracks:
        delayed = f"aud{audio_count}"
        if overlay.seek_audio:
            end_time = overlay.start_time + overlay.duration
            graph.add_audio(
                f"[{input_index}:a]atrim={overlay.start_time:.9f}:{end_time:.9f},"
                f"asetpts=PTS-STARTPTS,volume={overlay.volume:.9f}[{delayed}]"
            )
        else:
            delay_ms = int(overlay.start_time * 1000)
            graph.add_audio(
                f"[{input_index}:a]atrim=0:{overlay.duration:.3f},asetpts=PTS-STARTPTS,"
                f"adelay={delay_ms}|{delay_ms},volume={overlay.volume:.9f}[{delayed}]"
            )
        audio_labels.append(f"[{delayed}]")
        audio_count += 1
        input_index += 1

    for number, (marker, preset) in enumerate(marker_instances(
            plan.marker_presets, plan.markers, plan.clip_duration)):
        start = marker.time
        end = min(plan.clip_duration, start + preset.duration)
        if preset.image_path:
            image = f"marker_img{number}"
            label = f"v_marker_img{number}"
            alpha = _marker_alpha(preset, "T", "T", 0, end - start)
            width = max(2, int(plan.output_width * 0.35) // 2 * 2)
            graph.add_video(
                f"[{input_index}:v]scale={width}:-1,format=gbrap,"
                f"geq=r='r(X,Y)':g='g(X,Y)':b='b(X,Y)':a='alpha(X,Y)*({alpha})',"
                f"setpts=PTS+{start:.9f}/TB[{image}]")
            x, y = placement_expr(preset.placement)
            enable = f"gte(t,{start:.9f})*lt(t,{end:.9f})"
            graph.add_video(f"[{video_label}][{image}]overlay=x={x}:y={y}:"
                            f"enable='{enable}':eof_action=pass[{label}]")
            video_label = label
            input_index += 1
        if preset.text:
            label = f"v_marker_text{number}"
            text = drawtext_filter(preset.text, plan.output_width, plan.output_height,
                                   "white", "whole", plan.clip_duration)
            alpha = _marker_alpha(preset, f"(t-{start:.9f})", "t", start, end)
            graph.add_video(f"[{video_label}]{text}:alpha='{alpha}'[{label}]")
            video_label = label
        if preset.audio_path:
            label = f"marker_aud{number}"
            length = end - start
            fade_start = max(0.0, preset.duration - preset.fade_duration)
            fade = (f",afade=t=out:st={fade_start:.9f}:d={preset.fade_duration:.9f}"
                    if preset.fade_duration else "")
            delay = round(start * 48000)
            graph.add_audio(f"[{input_index}:a]aresample=48000,aformat=channel_layouts=stereo,"
                            f"atrim=duration={length:.9f},asetpts=PTS-STARTPTS,volume={preset.audio_gain:.9f}{fade},"
                            f"adelay={delay}S:all=1[{label}]")
            audio_labels.append(f"[{label}]")
            input_index += 1

    audio_label = None
    if len(audio_labels) > 1:
        audio_label = "aout"
        if not plan.source_has_audio:
            graph.add_audio(
                f"anullsrc=channel_layout=stereo:sample_rate=48000,atrim=0:{plan.clip_duration:.3f}[baseaudio]"
            )
        audio_inputs = "".join(audio_labels)
        normalize = ":normalize=0" if plan.markers else ""
        graph.add_audio(f"{audio_inputs}amix=inputs={len(audio_labels)}:duration=first:dropout_transition=0{normalize}[{audio_label}]")

    return FilterGraphResult(graph.build(), video_label, audio_label)


def _marker_alpha(preset, elapsed: str, clock: str, start: float, end: float) -> str:
    """FFmpeg expression for the same hold and linear fade as opacity_at."""
    initial, final, fade = preset.initial_opacity, preset.final_opacity, preset.fade_duration
    value = f"{initial:.9f}"
    if fade:
        value = (f"({initial:.9f}+({final-initial:.9f})*"
                 f"max(0,min(1,({elapsed}-{preset.duration-fade:.9f})/{fade:.9f})))")
    return f"gte({clock},{start:.9f})*lt({clock},{end:.9f})*{value}"
