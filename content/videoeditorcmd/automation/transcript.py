from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path

from core.debug import debug


@dataclass(frozen=True, slots=True)
class TranscriptSegment:
    start: float
    end: float
    text: str


@dataclass(frozen=True, slots=True)
class TranscriptResult:
    engine: str
    language: str | None
    segments: list[TranscriptSegment]


class TranscriptProvider:
    name = "placeholder"

    def transcribe(self, input_path: Path) -> TranscriptResult:
        raise NotImplementedError


class PlaceholderTranscriptProvider(TranscriptProvider):
    name = "placeholder"

    def transcribe(self, input_path: Path) -> TranscriptResult:
        debug(f"Transcript placeholder called for: {input_path}", "automation")
        debug("TODO: plug in Whisper, faster-whisper, or another transcription provider here.", "automation")
        return TranscriptResult(engine=self.name, language=None, segments=[])


def get_transcript(input_path: Path, provider: TranscriptProvider | None = None) -> TranscriptResult:
    active_provider = provider or PlaceholderTranscriptProvider()
    return active_provider.transcribe(input_path)


def print_transcript(result: TranscriptResult) -> None:
    debug(f"Transcript engine: {result.engine}", "automation")
    if not result.segments:
        debug("No transcript segments yet.", "automation")
        return
    for segment in result.segments:
        debug(f"{segment.start:.2f}-{segment.end:.2f}: {segment.text}", "automation")
