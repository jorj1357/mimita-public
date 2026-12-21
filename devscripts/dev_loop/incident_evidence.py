"""R-DEVLOOP-EXIT-REPORT-01: bounded evidence from a process journal."""
import json
from pathlib import Path

CRASH_ROOT = Path(__file__).resolve().parents[2] / ".dev" / "crashes"

_FAILURES = {"game.frame.render-failed", "game.frame.tick-failed", "process.crash"}
_RECOVERIES = {"game.frame.render-recovered": "game.frame.render-failed"}
_FIELDS = ("exception_message", "exception_code", "exception_address", "failure_type",
           "failure_count", "failure_duration_ms", "generation", "result",
           "crash_report_path", "minidump_path", "report_written", "minidump_written",
           "stack", "stack_kind", "catch_site_stack", "allocation_location",
           "memory_working_set_bytes", "memory_private_bytes",
           "memory_available_bytes", "recent_operations")
_STACK_FIELDS = {"stack", "catch_site_stack", "recent_operations"}


def incident_evidence(journal: str, byte_budget: int = 8 * 1024 * 1024) -> dict:
    """Inspect newest segments first. Evidence is a symptom, not a proven exit cause."""
    result = {"failure": None, "recovered": False, "bytes_read": 0}
    if not journal or byte_budget <= 0:
        return result
    path = Path(journal)
    try:
        segments = sorted(path.parent.glob("events-[0-9]*.jsonl"), reverse=True)
        segments = [path] + [p for p in segments if p != path]
    except OSError:
        return result
    recovered = set()
    for segment in segments:
        remaining = byte_budget - result["bytes_read"]
        if remaining <= 0:
            break
        try:
            with segment.open("rb") as stream:
                stream.seek(0, 2)
                size = stream.tell()
                offset = max(0, size - remaining)
                stream.seek(offset)
                data = stream.read(min(size, remaining))
            result["bytes_read"] += len(data)
        except OSError:
            continue
        lines = data.splitlines()
        if offset:
            lines = lines[1:]  # The first record may be truncated.
        for line in reversed(lines):
            try:
                row = json.loads(line)
            except (ValueError, UnicodeError):
                continue
            if not isinstance(row, dict):
                continue
            event = row.get("event")
            if not isinstance(event, str):
                continue
            if event in _RECOVERIES:
                recovered.add(_RECOVERIES[event])
            if event not in _FAILURES:
                continue
            fields = row.get("fields")
            fields = fields if isinstance(fields, dict) else {}
            bounded = {}
            for key in _FIELDS:
                value = fields.get(key)
                if isinstance(value, str):
                    bounded[key] = value[:4096 if key in _STACK_FIELDS else 1024]
                elif isinstance(value, (int, float, bool)):
                    bounded[key] = value
            result["failure"] = {
                "event": event, "wall_time": str(row.get("wall_time") or "")[:40],
                "reason": str(row.get("reason") or "")[:512],
                "source": str(row.get("source") or "")[:160],
                "journal_path": str(segment), "fields": bounded,
            }
            result["recovered"] = event in recovered
            return result
    return result

def with_crash_artifact(evidence: dict, artifacts: list[str], pid: int) -> dict:
    """Recover a matching resident crash report when the journal event is missing."""
    failure = evidence.get("failure") or {}
    if failure.get("event") == "process.crash" or not pid:
        return evidence
    root = CRASH_ROOT.resolve()
    for artifact in artifacts:
        try:
            path = Path(artifact).resolve()
            if (not path.is_relative_to(root) or path.suffix.lower() != ".txt"
                    or not path.name.startswith("crash-") or not path.name.endswith(f"-{pid}.txt")):
                continue
            with path.open("rb") as stream:
                raw = stream.read(65536)
            text = raw.decode("utf-8", errors="replace")
            if not text.startswith("Crash Report"):
                continue
            lines = text.splitlines()
            exception = next((line.partition(":")[2].strip() for line in lines
                              if line.startswith("Exception:")), "")
            if not exception and not text.startswith("Crash Report (uncaught C++ exception)"):
                continue
            def section(start: str, end: str | None) -> str:
                if start not in text:
                    return ""
                value = text.split(start, 1)[1]
                return (value.split(end, 1)[0] if end else value).strip()
            def report_number(label: str) -> int | None:
                for line in lines:
                    stripped = line.strip()
                    if stripped.startswith(label + ":"):
                        token = stripped.split(":", 1)[1].strip().split(" ")[0]
                        try:
                            return int(token)
                        except ValueError:
                            return None
                return None
            stack_end = ("Process memory (bytes" if "Process memory (bytes" in text
                         else None)
            frames = section("Stack (most recent call first):", stack_end)[:4096]
            dump = path.with_suffix(".dmp")
            fields = {"crash_report_path": str(path), "report_written": True,
                      "minidump_path": str(dump) if dump.is_file() else "",
                      "minidump_written": dump.is_file(),
                      "stack": frames,
                      "recent_operations": section("Recent activity (oldest first):",
                                                   "Stack (most recent call first):")[:4096]}
            for field_name, label in (
                    ("memory_working_set_bytes", "working set"),
                    ("memory_private_bytes", "private"),
                    ("memory_available_bytes", "available physical")):
                number = report_number(label)
                if number is not None:
                    fields[field_name] = number
            if "Allocation location:" in text:
                fields["allocation_location"] = section(
                    "Allocation location:", None).splitlines()[0].strip()[:256]
            return dict(evidence, preceding_failure=failure or None,
                        preceding_failure_recovered=bool(evidence.get("recovered")),
                        recovered=False,
                        failure={"event": "process.crash", "reason": exception or
                                 "Uncaught C++ exception", "wall_time": "",
                                 "source": str(path), "journal_path": "", "fields": fields})
        except (OSError, ValueError, TypeError):
            continue
    return evidence
