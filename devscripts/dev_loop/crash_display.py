"""R-DASHBOARD-CRASH-01: present recorded evidence without guessing a cause."""

_CAUGHT_EVENTS = {"game.frame.render-failed", "game.frame.tick-failed"}
_UNSET = {"", "unavailable", "unknown", "none", "n/a"}


def _text(value, default: str = "Unavailable") -> str:
    if value is None:
        return default
    text = str(value)
    return text if text else default


def _memory_line(label: str, value) -> str:
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        return f"{label}: Unavailable"
    if value < 0:
        return f"{label}: Unavailable ({value})"
    return f"{label}: {int(value)} bytes ({value / 1048576:.1f} MiB)"


def crash_summary(report: dict) -> str:
    if not report:
        return "No exit report available"
    evidence = report.get("incident_evidence") or {}
    failure = evidence.get("failure") or {}
    if failure:
        reason = str(failure.get("reason") or failure.get("event") or "unknown failure")
        if evidence.get("recovered"):
            return "Recovered earlier failure (not the exit cause): " + reason[:160]
        if failure.get("event") == "process.crash":
            return "Recorded crash: " + reason[:160]
        return "Observed before exit: " + reason[:160] + " (exit cause unconfirmed)"
    preceding = evidence.get("preceding_failure") or {}
    if preceding:
        reason = str(preceding.get("reason") or preceding.get("event") or "unknown failure")
        return "Earlier failure not proven as the exit cause: " + reason[:160]
    return str(report.get("classification") or "Exit cause unknown")[:200]


def _preceding_lines(evidence: dict, failure: dict) -> list[str]:
    lines: list[str] = []
    if evidence.get("recovered") and failure:
        lines.extend([
            "Earlier failure (recovered; not the exit cause)",
            "Earlier failure event: " + _text(failure.get("event")),
            "Earlier failure reason: " + _text(failure.get("reason")),
            "",
        ])
    preceding = evidence.get("preceding_failure") or {}
    if preceding:
        recovered = bool(evidence.get("preceding_failure_recovered"))
        lines.extend([
            "Preceding failure (" + (
                "recovered earlier; not the exit cause" if recovered
                else "not proven as the exit cause") + ")",
            "Preceding failure event: " + _text(preceding.get("event")),
            "Preceding failure reason: " + _text(preceding.get("reason")),
            "Preceding failure observed: " + _text(preceding.get("wall_time")),
            "",
        ])
    return lines


def crash_evidence_paths(report: dict) -> list[str]:
    """Return exact copied evidence paths, in display order, without blanks."""
    report = report or {}
    evidence = report.get("incident_evidence") or {}
    failure = evidence.get("failure") or {}
    fields = failure.get("fields") or {}
    paths: list[str] = []

    def add(value) -> None:
        if not isinstance(value, str):
            return
        value = value.strip()
        if value and value.casefold() not in _UNSET and value not in paths:
            paths.append(value)

    if fields.get("report_written") is not False:
        add(fields.get("crash_report_path"))
    if fields.get("minidump_written") is not False:
        add(fields.get("minidump_path"))
    add(failure.get("journal_path"))
    add(report.get("journal_path"))
    add(report.get("report_path"))
    for item in report.get("crash_artifacts") or []:
        add(item)
    log_paths = report.get("log_paths")
    if isinstance(log_paths, dict):
        for item in log_paths.values():
            add(item)
    return paths


def crash_details(report: dict) -> str:
    report = report or {}
    evidence = report.get("incident_evidence") or {}
    failure = evidence.get("failure") or {}
    fields = failure.get("fields") or {}
    event = failure.get("event")
    exit_code = report.get("exit_code")
    exit_code_hex = report.get("exit_code_hex")
    exit_text = "Unavailable"
    if exit_code is not None or exit_code_hex:
        exit_text = f"{_text(exit_code)} ({_text(exit_code_hex)})"
    lines = ["Crash explanation", crash_summary(report), ""]
    lines.extend(_preceding_lines(evidence, failure))
    lines.extend([
        "Process: " + _text(report.get("instance_id"), "unknown") +
        " / PID " + _text(report.get("pid"), "unknown"),
        "Exit: " + exit_text,
        "Exit kind: " + _text(report.get("exit_kind")),
        "Classification: " + _text(report.get("classification")),
        "Exit reason: " + _text(report.get("exit_reason") or report.get("classification")),
        "Cause status: " + _text(report.get("cause_status"), "unknown"),
        "Generation: " + _text(report.get("active_generation") or fields.get("generation"), "unknown"),
        "Active DLL: " + _text(report.get("active_dll")),
        "Executable: " + _text(report.get("executable")),
        "Observed: " + _text(report.get("observed_utc") or failure.get("wall_time")),
        "Observed by: " + _text(report.get("observed_by")),
        "Failure event: " + _text(event),
        "Failure source: " + _text(failure.get("source")),
        "Exception message: " + _text(fields.get("exception_message")),
        "Exception code: " + _text(fields.get("exception_code")),
        "Exception address: " + _text(fields.get("exception_address")),
        "Failure type: " + _text(fields.get("failure_type")),
        "Failure count: " + _text(fields.get("failure_count")),
        "Failure duration ms: " + _text(fields.get("failure_duration_ms")),
        "Result: " + _text(fields.get("result")),
        "Report written: " + _text(fields.get("report_written"), "unknown"),
        "Dump written: " + _text(fields.get("minidump_written"), "unknown"),
        "Stack kind: " + _text(fields.get("stack_kind")),
        "",
    ])
    if event == "process.crash":
        lines.extend(["Faulting stack", _text(fields.get("stack")), ""])
        lines.append("Catch-site stack: Unavailable (process faulted; no catch handler)")
    elif event in _CAUGHT_EVENTS or failure:
        lines.append("Faulting stack: Unavailable (caught exception; process did not fault)")
        lines.extend(["Catch-site stack", _text(fields.get("catch_site_stack")), ""])
    else:
        lines.append("Faulting stack: Unavailable")
        lines.append("Catch-site stack: Unavailable")
    lines.append("Allocation location: " + _text(fields.get("allocation_location")))
    lines.append("")
    lines.append("Memory")
    lines.append(_memory_line("Working set", fields.get("memory_working_set_bytes")))
    lines.append(_memory_line("Private", fields.get("memory_private_bytes")))
    lines.append(_memory_line("Available", fields.get("memory_available_bytes")))
    lines.extend(["", "Recent inputs and operations",
                  _text(fields.get("recent_operations")), "",
                  "Minidump: " + _text(fields.get("minidump_path")),
                  "Crash report: " + _text(fields.get("crash_report_path")),
                  "Crash artifacts: " + (", ".join(
                      str(p) for p in (report.get("crash_artifacts") or [])) or "Unavailable"),
                  "Journal: " + _text(failure.get("journal_path") or report.get("journal_path")),
                  "Exit report: " + _text(report.get("report_path"))])
    return "\n".join(lines)


def show_crash_details(parent, report: dict):
    import tkinter as tk
    from tkinter.scrolledtext import ScrolledText
    window = tk.Toplevel(parent)
    window.title("MiMITA crash details")
    window.geometry("900x620")
    full_text = crash_details(report)
    paths = crash_evidence_paths(report)
    toolbar = tk.Frame(window)
    toolbar.pack(fill="x")
    status = tk.Label(window, anchor="w", text="")
    text = ScrolledText(window, wrap="word")
    text.pack(fill="both", expand=True)
    text.insert("1.0", full_text)
    text.configure(state="disabled")

    def copy_to_clipboard(value: str, message: str) -> None:
        window.clipboard_clear()
        window.clipboard_append(value)
        window.update_idletasks()
        status.configure(text=message)

    def copy_full() -> None:
        copy_to_clipboard(full_text, "Copied full crash details")

    def copy_paths() -> None:
        if not paths:
            status.configure(text="No evidence paths available")
            return
        copy_to_clipboard("\n".join(paths),
                          f"Copied {len(paths)} evidence path(s)")

    tk.Button(toolbar, text="Copy full report", command=copy_full).pack(
        side="left", padx=4, pady=4)
    tk.Button(toolbar, text=f"Copy evidence paths ({len(paths)})",
              command=copy_paths).pack(side="left", padx=4, pady=4)
    status.pack(fill="x", padx=4)
    return window
