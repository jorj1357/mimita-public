from __future__ import annotations

from dataclasses import dataclass

from automation.transcript import TranscriptResult
from core.debug import debug


DEFAULT_FILLER_WORDS = {"um", "uh", "like", "you know", "basically", "actually"}


@dataclass(frozen=True, slots=True)
class FillerWordHit:
    word: str
    start: float
    end: float


def detect_filler_words(
    transcript: TranscriptResult,
    filler_words: set[str] | None = None,
) -> list[FillerWordHit]:
    words = filler_words or DEFAULT_FILLER_WORDS
    hits: list[FillerWordHit] = []
    for segment in transcript.segments:
        lowered = segment.text.lower()
        for word in words:
            if word in lowered:
                hits.append(FillerWordHit(word=word, start=segment.start, end=segment.end))
    debug(f"Detected {len(hits)} filler word segment(s).", "automation")
    return hits
