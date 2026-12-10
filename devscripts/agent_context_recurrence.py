"""Deterministic lexical matching for repeated user-context messages.

This deliberately avoids semantic-model calls. Strong matches can count as
mentions; review candidates are surfaced but do not increase the confirmed
count.
"""

from __future__ import annotations

import difflib
import re
from typing import Iterable


ALGORITHM_VERSION = "lexical-v1"
MAX_PRIOR_CONTEXTS = 500
MAX_RETURNED_CANDIDATES = 10

_TOKEN_RE = re.compile(r"[a-z0-9]+")
_SEGMENT_RE = re.compile(r"[.!?;\n]+")
_STOP_WORDS = frozenset({
    "a", "about", "after", "again", "all", "also", "am", "an", "and",
    "any", "are", "as", "at", "be", "because", "been", "before",
    "being", "but", "by", "can", "could", "did", "do", "does", "doing",
    "down", "each", "for", "from", "get", "got", "had", "has", "have",
    "he", "her", "here", "hers", "him", "his", "how", "i", "if", "in",
    "into", "is", "it", "its", "just", "like", "may", "me", "might",
    "more", "most", "my", "of", "off", "on", "once", "only", "or",
    "our", "over", "please", "same", "say", "she", "should", "so",
    "some", "than", "that", "the", "their", "them", "then", "there",
    "these", "they", "this", "those", "through", "to", "too", "up", "us",
    "use", "using", "very", "was", "we", "were", "what", "when", "where",
    "which", "who", "why", "will", "with", "would", "you", "your", "u",
    "um", "uh", "yeah", "okay", "ok", "well", "thing", "things", "stuff",
    "something", "anything", "issue", "issues", "bug", "bugs", "fix", "make",
    "made", "work", "works", "working", "good", "better", "game", "mode",
    "modes",
})


def _stem(token: str) -> str:
    """Apply only simple, deterministic endings useful for spoken typos."""
    if len(token) > 5 and token.endswith("ies"):
        return token[:-3] + "y"
    if len(token) > 6 and token.endswith("ing"):
        token = token[:-3]
        if len(token) > 2 and token[-1] == token[-2]:
            token = token[:-1]
        return token
    if len(token) > 5 and token.endswith("ed"):
        return token[:-2]
    if len(token) > 4 and token.endswith("s"):
        return token[:-1]
    return token


def _tokens(text: str) -> list[str]:
    return [
        stemmed for raw in _TOKEN_RE.findall(str(text or "").lower())
        if raw not in _STOP_WORDS
        for stemmed in [_stem(raw)]
        if len(stemmed) > 1 and stemmed not in _STOP_WORDS
    ][:500]


def _token_match_count(left: list[str], right: list[str]) -> tuple[int, list[str]]:
    unused = list(right)
    matched: list[str] = []
    for token in left:
        best_index = -1
        best_ratio = 0.0
        for index, candidate in enumerate(unused):
            if token == candidate:
                best_index = index
                best_ratio = 1.0
                break
            if min(len(token), len(candidate)) < 4:
                continue
            ratio = difflib.SequenceMatcher(
                None, token, candidate, autojunk=False).ratio()
            if ratio >= 0.88 and ratio > best_ratio:
                best_index = index
                best_ratio = ratio
        if best_index >= 0:
            matched.append(token)
            unused.pop(best_index)
    return len(matched), matched


def _pair_score(left: list[str], right: list[str]) -> tuple[float, int, list[str]]:
    if not left or not right:
        return 0.0, 0, []
    count, matched = _token_match_count(left, right)
    precision = count / len(left)
    recall = count / len(right)
    f1 = (2.0 * precision * recall / (precision + recall)
          if precision + recall else 0.0)
    return f1, count, matched


def _quote_segments(text: str) -> list[list[str]]:
    segments = [_tokens(part) for part in _SEGMENT_RE.split(str(text or ""))]
    return [segment for segment in segments if segment][:30]


def _score_quotes(current: str, previous: str) -> tuple[float, int, list[str]]:
    current_tokens = _tokens(current)
    previous_tokens = _tokens(previous)
    best = _pair_score(current_tokens, previous_tokens)
    for left in _quote_segments(current):
        for right in _quote_segments(previous):
            score = _pair_score(left, right)
            if score[0] > best[0] or (score[0] == best[0] and score[1] > best[1]):
                best = score
    return best


def _candidate_result(current: dict, previous: dict) -> dict | None:
    if str(previous.get("source") or "user") != "user":
        return None
    if (previous.get("context_id") and
            previous.get("context_id") == current.get("context_id")):
        return None
    if (current.get("source_ref") and
            previous.get("source_ref") == current.get("source_ref")):
        return None

    current_quote = str(current.get("quote") or "")
    previous_quote = str(previous.get("quote") or "")
    current_tokens = _tokens(current_quote)
    previous_tokens = _tokens(previous_quote)
    if not current_tokens or not previous_tokens:
        return None

    exact = (str(current.get("quote_hash") or "") and
             current.get("quote_hash") == previous.get("quote_hash"))
    normalized_exact = current_tokens == previous_tokens
    score, shared, terms = _score_quotes(current_quote, previous_quote)
    if exact or normalized_exact:
        level = "match"
        score = 1.0
    elif shared >= 3 and score >= 0.55:
        level = "match"
    elif (shared >= 2 and min(len(current_tokens), len(previous_tokens)) <= 3
          and score >= 0.67):
        level = "match"
    elif shared >= 2 and score >= 0.35:
        level = "review"
    else:
        return None

    return {
        "context_id": str(previous.get("context_id") or ""),
        "created_utc": str(previous.get("created_utc") or ""),
        "issue_id": str(previous.get("canonical_issue_id") or ""),
        "level": level,
        "score": round(score, 4),
        "shared_terms": terms[:8],
    }


def check_recurrence(current: dict, previous_contexts: Iterable[dict], *,
                     is_new: bool = True) -> dict:
    """Compare one newly captured message with a bounded prior context set."""
    if not is_new:
        return {
            "algorithm_version": ALGORITHM_VERSION,
            "status": "replay",
            "new_occurrence": False,
            "prior_match_count": 0,
            "mention_count": 0,
            "matches": [],
            "review_candidates": [],
        }

    candidates = []
    for previous in previous_contexts:
        result = _candidate_result(current, previous)
        if result:
            candidates.append(result)
    candidates.sort(key=lambda row: (row["level"] == "match", row["score"],
                                     row["created_utc"]), reverse=True)
    matches = [row for row in candidates if row["level"] == "match"]
    reviews = [row for row in candidates if row["level"] == "review"]
    issue_ids = sorted({row["issue_id"] for row in matches if row["issue_id"]})
    status = "match" if matches else "review" if reviews else "none"
    return {
        "algorithm_version": ALGORITHM_VERSION,
        "status": status,
        "new_occurrence": True,
        "candidate_context_count": len(candidates),
        "prior_match_count": len(matches),
        "mention_count": len(matches) + 1,
        "suggested_issue_id": issue_ids[0] if len(issue_ids) == 1 else "",
        "issue_ids": issue_ids[:10],
        "matches": matches[:MAX_RETURNED_CANDIDATES],
        "review_candidates": reviews[:MAX_RETURNED_CANDIDATES],
    }
