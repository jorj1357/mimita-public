"""Exercise Select all with real Tk widgets and isolated process fixtures."""

if __name__ == "__main__":
    import json, sys, time, tkinter as tk
    from pathlib import Path
    from unittest.mock import patch
    sys.path.insert(0, str(Path.cwd()))
    from devscripts.dev_loop import gui
    out = Path(".dev/select-all-proof").resolve()
    out.mkdir(parents=True, exist_ok=True)
    gui.REPO_ROOT = out
    original = tk.Tk
    roots, results, controls = [], {}, []
    def walk(w):
        yield w
        for child in w.winfo_children():
            yield from walk(child)
    def make_root(*a, **kw):
        r = original(*a, **kw)
        roots.append(r)
        deadline = time.monotonic() + 15
        def check():
            try:
                widgets = list(walk(r))
                buttons = [w for w in widgets if isinstance(w, tk.Button) and w.cget("text") == "Select all"]
                boxes = [w for w in widgets if isinstance(w, tk.Checkbutton) and "pid=" in str(w.cget("text"))]
                if not buttons or len(boxes) != 2:
                    if time.monotonic() > deadline:
                        raise AssertionError(f"Timed out: {len(buttons)} buttons, {len(boxes)} rows")
                    r.after(100, check)
                    return
                before = [bool(int(r.getvar(w.cget("variable")))) for w in boxes]
                buttons[0].invoke()
                after = [bool(int(r.getvar(w.cget("variable")))) for w in boxes]
                assert before == [False, False] and after == [True, True] and not controls
                results.update(before=before, after=after, control_requests=len(controls), passed=True)
            except Exception as e:
                results.update(passed=False, error=repr(e))
            r.quit()
        r.after(100, check)
        return r
    def control(*a, **kw):
        controls.append((a, kw))
        return True
    rows = [{"pid": 101, "role": "server", "process_started_utc": "2026-12-20T00:00:00Z"},
            {"pid": 102, "role": "client", "process_started_utc": "2026-12-20T00:00:01Z"}]
    with patch.object(tk, "Tk", make_root):
        gui.run(lambda: {}, control, "Select all regression test", lambda: rows, start_minimized=True)
    for r in roots:
        r.destroy()
    (out / "result.json").write_text(json.dumps(results, indent=2))
    print(json.dumps(results))
    sys.exit(0 if results.get("passed") else 1)
