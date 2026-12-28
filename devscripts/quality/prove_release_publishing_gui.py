"""Exercise the real Dev Loop Release Publishing GUI with local mock publishing.

Uses real Tk widgets from devscripts/dev_loop/gui.py: clicks Mock Publish,
waits through the eight pipeline stages, injects an upload failure, checks the
safe error and retries to success. Uses test signing key + mock GitHub/Discord;
never touches production credentials or publishes publicly.
"""

from __future__ import annotations

import json
import os
import sys
import time
import tkinter as tk
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from devscripts.dev_loop import gui, release_publishing  # noqa: E402


def walk(widget):
    yield widget
    for child in widget.winfo_children():
        yield from walk(child)


def find_button(root, text):
    for widget in walk(root):
        if isinstance(widget, tk.Button) and widget.cget("text") == text:
            return widget
    return None


def labels_text(root):
    out = []
    for widget in walk(root):
        if isinstance(widget, tk.Label):
            text = str(widget.cget("text") or "")
            if text:
                out.append(text)
    return out


def main() -> int:
    evidence_path = ROOT / "docs" / "evidence" / "distribution" / "20261227-release-publishing-gui-proof.json"
    original_tk = tk.Tk
    mock_repo, mock_commit = release_publishing.ensure_mock_repo(ROOT)
    results: dict = {"passed": False, "steps": [], "runs": [], "errors": [],
                     "mock_repo": str(mock_repo), "mock_commit": mock_commit}
    roots: list = []

    def make_root(*args, **kwargs):
        root = original_tk(*args, **kwargs)
        roots.append(root)
        started = time.monotonic()
        phase = {"name": "wait_ready", "run_id": "", "phase_started": started, "deadline": started + 40}

        def fail(message):
            results["errors"].append(message)
            results["passed"] = False
            root.quit()

        def snapshot(label: str):
            return {"label": label, "run_id": phase["run_id"],
                    "status": release_publishing.read_status(ROOT),
                    "visible_labels": labels_text(root)[:80]}

        def tick():
            try:
                if phase["name"] == "wait_ready":
                    button = find_button(root, "Mock Publish (local test key)")
                    if not button:
                        if time.monotonic() > phase["deadline"]:
                            return fail("Mock Publish button not found")
                        return root.after(150, tick)
                    # Select the exact committed mock source tree in the real
                    # GUI entry before pressing the mock publish button.
                    entries = [w for w in walk(root) if isinstance(w, tk.Entry)]
                    if entries:
                        entries[0].delete(0, "end")
                        entries[0].insert(0, mock_commit)
                    # Step 1: successful local mock publish.
                    os.environ.pop("MIMITA_RELEASE_MOCK_FAIL_STAGE", None)
                    before_run = str(release_publishing.read_status(ROOT).get("run_id") or "")
                    button.invoke()
                    phase.update(name="wait_pass", run_id=before_run, base_run_id=before_run,
                                 target_run_id=None, phase_started=time.monotonic(),
                                 deadline=time.monotonic() + 260)
                    return root.after(400, tick)
                if phase["name"] in ("wait_pass", "wait_fail", "wait_retry", "wait_labels"):
                    status = release_publishing.read_status(ROOT)
                    run_id = str(status.get("run_id") or "")
                    target = phase.get("target_run_id")
                    if target is None:
                        if not run_id or run_id == phase.get("base_run_id"):
                            if time.monotonic() > phase["deadline"]:
                                return fail(f"{phase['name']} timed out waiting for worker")
                            return root.after(400, tick)
                        phase["target_run_id"] = run_id
                        target = run_id
                    if run_id != target:
                        if time.monotonic() > phase["deadline"]:
                            return fail(f"{phase['name']} run changed unexpectedly")
                        return root.after(400, tick)
                    phase["run_id"] = target
                    if status.get("status") not in ("passed", "failed", "queued"):
                        if time.monotonic() > phase["deadline"]:
                            return fail(f"{phase['name']} timed out in {status.get('status')}")
                        return root.after(500, tick)
                    shot = snapshot(phase["name"])
                    results["steps"].append(shot)
                    if not results["runs"] or results["runs"][-1].get("run_id") != run_id:
                        results["runs"].append({"run_id": run_id, "status": status.get("status"),
                                                "step": status.get("step"), "commit": status.get("commit"),
                                                "latest_published": status.get("latest_published"),
                                                "error": status.get("error", "")})
                    if phase["name"] == "wait_pass":
                        if status.get("status") != "passed":
                            return fail(f"mock publish failed: {status.get('error')}")
                        # Step 2: inject upload failure and verify safe error display.
                        os.environ["MIMITA_RELEASE_MOCK_FAIL_STAGE"] = "upload_verify"
                        button = find_button(root, "Mock Publish (local test key)")
                        phase.update(name="wait_fail", run_id=run_id, base_run_id=run_id,
                                     target_run_id=None, phase_started=time.monotonic(),
                                     deadline=time.monotonic() + 260)
                        button.invoke()
                        return root.after(400, tick)
                    if phase["name"] == "wait_fail":
                        if status.get("status") != "failed":
                            return fail("injected upload failure did not fail")
                        if "injected mock failure at upload_verify" not in str(status.get("error") or ""):
                            return fail("failure reason missing from status")
                        shown = "\n".join(labels_text(root))
                        if "ERROR:" not in shown or "upload_verify" not in shown:
                            return fail("GUI did not display the bounded failure error")
                        # Step 3: remove the failure and Retry last to success.
                        os.environ.pop("MIMITA_RELEASE_MOCK_FAIL_STAGE", None)
                        retry = find_button(root, "Retry last")
                        phase.update(name="wait_retry", run_id=run_id, base_run_id=run_id,
                                     target_run_id=None, phase_started=time.monotonic(),
                                     deadline=time.monotonic() + 260)
                        retry.invoke()
                        return root.after(400, tick)
                    if phase["name"] == "wait_retry":
                        if status.get("status") != "passed":
                            return fail(f"retry failed: {status.get('error')}")
                        phase.update(name="wait_labels", deadline=time.monotonic() + 1.4)
                        return root.after(250, tick)
                    if phase["name"] == "wait_labels":
                        if time.monotonic() < phase["deadline"]:
                            return root.after(200, tick)
                        run_id = phase["run_id"]
                        status = release_publishing.read_status(ROOT)
                        manifest_path = (ROOT / ".dev" / "release-publishing" / "work" / run_id /
                                         "release" / "package" / "release-manifest.json")
                        manifest = json.loads(manifest_path.read_text(encoding="utf-8")) if manifest_path.is_file() else {}
                        files = [str(item.get("path") or "") for item in manifest.get("files", [])]
                        script_files = [p for p in files if p.startswith("scripts/")]
                        shown = "\n".join(labels_text(root))
                        results["package"] = {
                            "manifest_path": str(manifest_path),
                            "manifest_exists": manifest_path.is_file(),
                            "file_count": len(files),
                            "script_file_count": len(script_files),
                            "has_update_settings_script": "scripts/apps/update-settings.luau" in files,
                            "has_video_editor_script": "scripts/apps/video-editor.luau" in files,
                            "has_assets": any(p.startswith("assets/") for p in files),
                        }
                        results["gui_final_labels"] = labels_text(root)
                        results["passed"] = bool(
                            status.get("status") == "passed"
                            and "PASSED" in shown
                            and "scripts/" in " ".join(script_files)
                            and results["package"]["has_assets"]
                        )
                        if not results["passed"]:
                            results["errors"].append("final GUI/package assertions failed")
                        return root.quit()
            except Exception as error:  # noqa: BLE001
                fail(repr(error))
            return None

        root.after(400, tick)
        return root

    try:
        with patch.object(tk, "Tk", make_root):
            gui.run(lambda: {}, lambda *a, **k: True, "Release Publishing GUI proof", start_minimized=True)
    finally:
        for root in roots:
            try:
                root.destroy()
            except tk.TclError:
                pass
    all_events = release_publishing.read_events(ROOT, limit=1000)
    # Capture only events from the three proof runs.
    run_ids = {run["run_id"] for run in results.get("runs", [])}
    results["events"] = [e for e in all_events if str((e.get("fields") or {}).get("run_id") or "") in run_ids]
    # Every stage completed in the final successful retry run.
    final_run = results["runs"][-1]["run_id"] if results.get("runs") else ""
    results["final_run_all_stages_completed"] = all(
        any(e.get("event") == f"release.publish.{stage}.completed"
            and (e.get("fields") or {}).get("run_id") == final_run for e in results["events"])
        for stage, _ in release_publishing.STAGES
    )
    results["events_path"] = str(release_publishing.EVENTS_PATH)
    results["status_path"] = str(release_publishing.STATUS_PATH)
    evidence_path.parent.mkdir(parents=True, exist_ok=True)
    evidence_path.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: results.get(k) for k in ("passed", "runs", "package",
                                                  "final_run_all_stages_completed", "errors")}, indent=2))
    return 0 if results.get("passed") else 1


if __name__ == "__main__":
    raise SystemExit(main())
