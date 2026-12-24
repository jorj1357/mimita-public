"""Small Tk clip editor. The preview proxy is rendered by the export graph."""
from __future__ import annotations

import copy
import json
import queue
import subprocess
import tempfile
import threading
import time
import tkinter as tk
from dataclasses import asdict, replace
from fractions import Fraction
from pathlib import Path
from tkinter import filedialog, messagebox, simpledialog, ttk

from config.app_config import PROJECT_ROOT
from config.presets import load_presets
from core.ffprobe import probe_json
from core.ffprobe import get_duration
from core.marker_project import Marker, MarkerPreset, marker_instances, preset_from_overlay
from core.paths import build_output_path
from core.render_plan import MediaOverlaySettings, RenderPlan, load_render_plan, save_render_plan
from editing.music_picker import MusicPicker
from editing.renderer import build_ffmpeg_command, build_preview_command


def new_plan(path: Path) -> tuple[RenderPlan, float]:
    path = path.resolve()
    info = probe_json(path)
    video = next(s for s in info["streams"] if s["codec_type"] == "video")
    duration = float(info["format"]["duration"])
    try:
        fps = float(Fraction(video.get("avg_frame_rate", "30/1")))
    except (ValueError, ZeroDivisionError):
        fps = 30.0
    presets = {}
    for old in load_presets():
        preset = preset_from_overlay(old)
        for key in ("audio_path", "image_path"):
            value = getattr(preset, key)
            if value:
                setattr(preset, key, str((PROJECT_ROOT / value).resolve()))
        presets[preset.name] = preset
    presets = {"Text": MarkerPreset("Text", text="Text"), **presets}
    length = min(duration, 60.0)
    plan = RenderPlan(path, build_output_path(path), 0, length, length,
                      int(video["width"]) // 2 * 2, int(video["height"]) // 2 * 2,
                      "stretch", source_has_audio=any(s["codec_type"] == "audio" for s in info["streams"]),
                      encoder_settings={"video_encoder": "libx264", "preset_arg": "veryfast", "crf_arg": 20},
                      marker_presets=presets)
    return plan, fps if fps > 0 else 30.0


class PresetDialog(simpledialog.Dialog):
    def __init__(self, parent, preset):
        self.preset = preset
        self.entries = {}
        super().__init__(parent, "Marker preset")

    def body(self, master):
        for row, (key, value) in enumerate(asdict(self.preset).items()):
            ttk.Label(master, text=key.replace("_", " ").title()).grid(row=row, column=0, sticky="w")
            if key == "retrigger":
                var = tk.BooleanVar(value=value)
                ttk.Checkbutton(master, variable=var).grid(row=row, column=1, sticky="w")
            else:
                var = tk.StringVar(value=value)
                ttk.Entry(master, textvariable=var, width=48).grid(row=row, column=1, sticky="ew")
                if key in ("audio_path", "image_path"):
                    ttk.Button(master, text="Browse", command=lambda v=var: self.browse(v)).grid(row=row, column=2)
            self.entries[key] = var

    def browse(self, var):
        path = filedialog.askopenfilename(parent=self)
        if path:
            var.set(path)

    def validate(self):
        try:
            values = {k: v.get() for k, v in self.entries.items()}
            for key in ("duration", "initial_opacity", "final_opacity", "fade_duration", "audio_gain"):
                values[key] = float(values[key])
            self.result = MarkerPreset(**values)
            self.result.validate()
            if not self.result.name.strip():
                raise ValueError("Name is required")
            return True
        except (ValueError, TypeError) as exc:
            messagebox.showerror("Invalid preset", str(exc), parent=self)
            return False


class MarkerEditor:
    def __init__(self, root, plan, fps, project_path=None):
        self.root, self.plan, self.fps, self.project_path = root, plan, fps, project_path
        self.undo_stack, self.redo_stack = [], []
        self.events = queue.Queue()
        self.temp = tempfile.TemporaryDirectory(prefix="clipforge-preview-")
        self.revision = 0
        self.proxy = None
        self.window_start = self.window_end = 0.0
        self.playing = False
        self.position = 0.0
        self.reader = None
        self.audio = None
        self.read_stop = threading.Event()
        self.preview_job = None
        self.preview_cancel = threading.Event()
        self.export_job = None
        self.pending_play = False
        self.source_duration = float(probe_json(plan.input_path)["format"]["duration"])
        root.title("ClipForge marker editor")
        root.geometry("900x720")
        self.picture = ttk.Label(root, anchor="center")
        self.picture.pack(fill="both", expand=True)
        self.status = tk.StringVar(value="Preparing preview")
        ttk.Label(root, textvariable=self.status).pack(fill="x")
        self.scale = ttk.Scale(root, from_=0, to=plan.clip_duration, command=self.scrub)
        self.scale.pack(fill="x", padx=12)
        self.scale.bind("<ButtonPress-1>", lambda e: self.pause())
        self.scale.bind("<ButtonRelease-1>", lambda e: self.seek(self.scale.get()))
        self.timeline = tk.Canvas(root, height=24, background="#20242a", highlightthickness=0)
        self.timeline.pack(fill="x", padx=12)
        self.timeline.bind("<Configure>", lambda e: self.draw_timeline())
        self.timeline.bind("<Button-1>", self.timeline_click)
        controls = ttk.Frame(root)
        controls.pack(fill="x")
        for label, fn in [("Play / pause", self.toggle), ("− frame", lambda: self.step(-1)),
                          ("+ frame", lambda: self.step(1)), ("Marker (M)", self.add_marker),
                          ("Undo", self.undo), ("Redo", self.redo), ("Save", self.save),
                          ("Export MP4", self.export)]:
            ttk.Button(controls, text=label, command=fn).pack(side="left")
        trim = ttk.Frame(root)
        trim.pack(fill="x", pady=5)
        ttk.Label(trim, text="Source in / out (seconds)").pack(side="left")
        self.start_var = tk.StringVar(value=str(plan.source_start))
        self.end_var = tk.StringVar(value=str(plan.source_end))
        for var in (self.start_var, self.end_var):
            ttk.Entry(trim, textvariable=var, width=10).pack(side="left")
        ttk.Button(trim, text="Apply range", command=self.trim).pack(side="left")
        self.size_var = tk.StringVar(value="Current size")
        size = ttk.Combobox(trim, textvariable=self.size_var, state="readonly", width=14,
                            values=("Current size", "Vertical", "Landscape", "Square"))
        size.pack(side="left", padx=8)
        size.bind("<<ComboboxSelected>>", self.resize)
        row = ttk.Frame(root)
        row.pack(fill="x")
        self.preset_var = tk.StringVar()
        self.combo = ttk.Combobox(row, textvariable=self.preset_var, state="readonly")
        self.combo.pack(side="left")
        ttk.Button(row, text="New preset", command=lambda: self.edit_preset(True)).pack(side="left")
        ttk.Button(row, text="Edit preset", command=lambda: self.edit_preset(False)).pack(side="left")
        ttk.Button(row, text="Edit marker", command=self.edit_marker).pack(side="left")
        ttk.Button(row, text="Delete marker", command=self.delete_marker).pack(side="left")
        music_row = ttk.Frame(root)
        music_row.pack(fill="x")
        ttk.Button(music_row, text="Background music…", command=self.pick_music).pack(side="left")
        ttk.Button(music_row, text="Remove music", command=self.remove_music).pack(side="left")
        self.music_label = tk.StringVar()
        ttk.Label(music_row, textvariable=self.music_label).pack(side="left", padx=8)
        self.listbox = tk.Listbox(root, height=5)
        self.listbox.pack(fill="x", padx=8, pady=4)
        self.listbox.bind("<<ListboxSelect>>", self.select_marker)
        root.bind("<space>", lambda e: self.key(e, self.toggle))
        root.bind("<Left>", lambda e: self.key(e, lambda: self.step(-1)))
        root.bind("<Right>", lambda e: self.key(e, lambda: self.step(1)))
        root.bind("j", lambda e: self.key(e, lambda: self.seek(self.position - 1)))
        root.bind("l", lambda e: self.key(e, lambda: self.seek(self.position + 1)))
        root.bind("m", lambda e: self.key(e, self.add_marker))
        root.bind("<Control-z>", lambda e: self.undo())
        root.bind("<Control-y>", lambda e: self.redo())
        root.bind("<Control-s>", lambda e: self.save())
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.refresh()
        self.schedule_preview()
        root.after(25, self.drain)

    def key(self, event, fn):
        if event.widget.winfo_class() not in ("Entry", "TEntry", "TCombobox", "Listbox"):
            fn()
            return "break"

    def refresh(self):
        music = self.plan.background_music
        self.music_label.set(f"{music.path.name} @ {music.start_time:g}s" if music else "No background music")
        self.combo["values"] = list(self.plan.marker_presets)
        if self.preset_var.get() not in self.plan.marker_presets:
            self.preset_var.set(next(iter(self.plan.marker_presets), ""))
        self.listbox.delete(0, "end")
        for marker in self.plan.markers:
            self.listbox.insert("end", f"{marker.time:.3f}s   {marker.preset}   {json.dumps(marker.overrides)}")
        self.scale.configure(to=self.plan.clip_duration)
        self.start_var.set(str(self.plan.source_start))
        self.end_var.set(str(self.plan.source_end))
        self.draw_timeline()

    def draw_timeline(self):
        self.timeline.delete("all")
        width = max(1, self.timeline.winfo_width())
        duration = max(.001, self.plan.clip_duration)
        for index, marker in enumerate(self.plan.markers):
            x = marker.time / duration * width
            self.timeline.create_polygon(x-5, 2, x+5, 2, x, 13, fill="#ffc857",
                                         tags=(f"marker-{index}",))
        x = self.position / duration * width
        self.timeline.create_line(x, 0, x, 24, fill="#66d9ff", width=2)

    def timeline_click(self, event):
        width = max(1, self.timeline.winfo_width())
        target = event.x / width * self.plan.clip_duration
        if self.plan.markers:
            index = min(range(len(self.plan.markers)), key=lambda i: abs(self.plan.markers[i].time - target))
            if abs(self.plan.markers[index].time - target) / self.plan.clip_duration * width < 8:
                self.listbox.selection_clear(0, "end")
                self.listbox.selection_set(index)
                target = self.plan.markers[index].time
        self.seek(target)

    def change(self, before):
        self.undo_stack.append(before)
        self.redo_stack.clear()
        self.refresh()
        self.schedule_preview()

    def history(self, source, dest):
        if source:
            dest.append(copy.deepcopy(self.plan))
            self.plan = source.pop()
            self.refresh()
            self.schedule_preview()

    def undo(self):
        self.history(self.undo_stack, self.redo_stack)

    def redo(self):
        self.history(self.redo_stack, self.undo_stack)

    def edit_preset(self, new):
        name = self.preset_var.get()
        if not new and name not in self.plan.marker_presets:
            return
        preset = MarkerPreset("New preset") if new else copy.deepcopy(self.plan.marker_presets[name])
        dialog = PresetDialog(self.root, preset)
        if dialog.result:
            updated = dialog.result
            if updated.name in self.plan.marker_presets and (new or updated.name != name):
                messagebox.showerror("Preset", "Name already exists")
                return
            before = copy.deepcopy(self.plan)
            if not new:
                del self.plan.marker_presets[name]
                for marker in self.plan.markers:
                    if marker.preset == name:
                        marker.preset = updated.name
            self.plan.marker_presets[updated.name] = updated
            self.preset_var.set(updated.name)
            self.change(before)

    def add_marker(self):
        name = self.preset_var.get()
        if not name or self.position >= self.plan.clip_duration:
            return
        before = copy.deepcopy(self.plan)
        self.plan.markers.append(Marker(self.position, name))
        self.plan.markers.sort(key=lambda m: m.time)
        self.change(before)

    def selected(self):
        selection = self.listbox.curselection()
        return selection[0] if selection else None

    def select_marker(self, event=None):
        index = self.selected()
        if index is not None:
            self.seek(self.plan.markers[index].time)

    def edit_marker(self):
        index = self.selected()
        if index is None:
            return
        marker = self.plan.markers[index]
        preset = replace(self.plan.marker_presets[marker.preset], **marker.overrides)
        dialog = PresetDialog(self.root, preset)
        if dialog.result:
            before = copy.deepcopy(self.plan)
            base = asdict(self.plan.marker_presets[marker.preset])
            values = asdict(dialog.result)
            values.pop("name")
            marker.overrides = {k: v for k, v in values.items() if v != base[k]}
            self.change(before)

    def delete_marker(self):
        index = self.selected()
        if index is not None:
            before = copy.deepcopy(self.plan)
            del self.plan.markers[index]
            self.change(before)

    def pick_music(self):
        try:
            dialog = MusicPicker(self.root)
            entry = dialog.result
            if not entry:
                return
            duration = get_duration(Path(entry.path))
            end = min(entry.end, duration) if entry.end is not None else duration
            if end <= entry.start:
                raise ValueError("Song start must be before the end of the audio file.")
            before = copy.deepcopy(self.plan)
            self.plan.background_music = MediaOverlaySettings(
                path=Path(entry.path), start_time=entry.start, duration=end - entry.start,
                has_visual=False, has_audio=True, seek_audio=True, volume=dialog.volume_value)
            self.change(before)
        except (ValueError, OSError, subprocess.SubprocessError) as exc:
            messagebox.showerror("Background music", str(exc), parent=self.root)

    def remove_music(self):
        if self.plan.background_music:
            before = copy.deepcopy(self.plan)
            self.plan.background_music = None
            self.change(before)

    def trim(self):
        try:
            start, end = float(self.start_var.get()), float(self.end_var.get())
            if not 0 <= start < end <= self.source_duration:
                raise ValueError("Range must be inside the source video")
            marker_instances(self.plan.marker_presets, self.plan.markers, end - start)
            before = copy.deepcopy(self.plan)
            self.plan.source_start, self.plan.source_end = start, end
            self.plan.clip_duration = end - start
            self.position = min(self.position, self.plan.clip_duration)
            self.change(before)
        except ValueError as exc:
            messagebox.showerror("Range", str(exc))

    def resize(self, event=None):
        dimensions = {"Vertical": (1080, 1920), "Landscape": (1920, 1080), "Square": (1080, 1080)}
        if self.size_var.get() in dimensions:
            before = copy.deepcopy(self.plan)
            self.plan.output_width, self.plan.output_height = dimensions[self.size_var.get()]
            self.plan.crop_mode = "crop"
            self.size_var.set("Current size")
            self.change(before)

    def save(self):
        path = self.project_path or filedialog.asksaveasfilename(defaultextension=".json", filetypes=[("Render plan", "*.json")])
        if path:
            self.project_path = Path(path)
            save_render_plan(self.plan, self.project_path)
            self.status.set(f"Saved {self.project_path}")

    def export(self):
        if self.export_job and self.export_job.is_alive():
            return
        path = filedialog.asksaveasfilename(defaultextension=".mp4", initialfile=self.plan.output_path.name,
                                          filetypes=[("MP4", "*.mp4")])
        if not path:
            return
        try:
            plan = replace(self.plan, output_path=Path(path))
            command = build_ffmpeg_command(plan)
        except (ValueError, OSError) as exc:
            messagebox.showerror("Export", str(exc))
            return
        self.status.set("Exporting MP4")
        self.export_job = self.run_job(command, ("export", path))

    def reveal_export(self, path):
        try:
            target = Path(path).resolve(strict=True)
            subprocess.Popen(
                f'explorer.exe /n,/select,"{target}"',
                close_fds=True,
            )
        except OSError as exc:
            messagebox.showwarning(
                "Export complete",
                f"The MP4 was exported, but File Explorer could not select it.\n{exc}",
                parent=self.root,
            )

    def run_job(self, command, tag, cancel=None):
        def run():
            try:
                with subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True) as proc:
                    while True:
                        try:
                            _, stderr = proc.communicate(timeout=.2)
                            break
                        except subprocess.TimeoutExpired:
                            if cancel and cancel.is_set():
                                proc.terminate()
                                proc.communicate()
                                return
                    self.events.put((*tag, proc.returncode, stderr[-4000:]))
            except OSError as exc:
                self.events.put((*tag, 1, str(exc)))
        thread = threading.Thread(target=run, daemon=True)
        thread.start()
        return thread

    def schedule_preview(self):
        resume = self.playing or self.pending_play
        self.pause()
        self.preview_cancel.set()
        self.preview_cancel = threading.Event()
        self.revision += 1
        self.proxy = None
        self.pending_play = resume
        if self.preview_job:
            self.root.after_cancel(self.preview_job)
        self.preview_job = self.root.after(400, self.prepare_preview)

    def prepare_preview(self):
        self.preview_job = None
        revision = self.revision
        path = Path(self.temp.name) / f"preview-{revision}.mp4"
        start = max(0.0, int(self.position // 4) * 4.0 - 2.0)
        length = min(10.0, self.plan.clip_duration - start)
        self.window_start, self.window_end = start, start + length
        try:
            plan = replace(copy.deepcopy(self.plan), output_path=path,
                           encoder_settings={"video_encoder": "libx264", "preset_arg": "ultrafast", "crf_arg": 25})
            command = build_preview_command(plan, start, length)
            command[1:1] = ["-loglevel", "error"]
            self.status.set("Rendering preview")
            self.run_job(command, ("preview", revision, path), self.preview_cancel)
        except (ValueError, OSError) as exc:
            self.status.set(str(exc))

    def scrub(self, value):
        if not self.playing:
            self.position = min(self.plan.clip_duration, max(0, float(value)))
            self.status.set(f"{self.position:.3f}s")
            if hasattr(self, "timeline"):
                self.draw_timeline()

    def seek(self, value):
        self.pause()
        self.position = min(max(0, value), max(0, self.plan.clip_duration - 1 / self.fps))
        self.scale.set(self.position)
        if self.proxy:
            if self.window_start <= self.position < self.window_end:
                self.decode(False)
            else:
                self.schedule_preview()
        elif not self.window_start <= self.position < self.window_end:
            self.schedule_preview()

    def step(self, direction):
        self.seek(self.position + direction / self.fps)

    def toggle(self):
        if self.playing:
            self.pause()
        elif self.proxy:
            if self.position >= self.plan.clip_duration - 1 / self.fps:
                self.position = 0
            self.decode(True)
        else:
            self.pending_play = True

    def pause(self):
        self.playing = False
        self.read_stop.set()
        for proc in (self.reader, self.audio):
            if proc and proc.poll() is None:
                proc.terminate()
        self.reader = self.audio = None

    def decode(self, play):
        self.pause()
        stop = self.read_stop = threading.Event()
        self.playing = play
        width, height = 640, max(2, round(640 * self.plan.output_height / self.plan.output_width / 2) * 2)
        local = max(0, self.position - self.window_start)
        command = ["ffmpeg", "-loglevel", "error", "-ss", f"{local:.6f}", "-i", str(self.proxy),
                   "-an", "-vf", f"fps={self.fps:.8f},scale={width}:{height}", "-pix_fmt", "rgb24",
                   "-f", "rawvideo", "pipe:1"]
        try:
            proc = self.reader = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
            if play:
                self.audio = subprocess.Popen(["ffplay", "-loglevel", "error", "-nodisp", "-autoexit",
                                               "-ss", f"{local:.6f}", str(self.proxy)],
                                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except OSError as exc:
            self.pause()
            self.status.set(str(exc))
            return
        start = self.position
        def read():
            count = 0
            try:
                while not stop.is_set():
                    frame = proc.stdout.read(width * height * 3)
                    if len(frame) != width * height * 3:
                        break
                    if play:
                        delay = clock + count / self.fps - time.monotonic()
                        if delay > 0 and stop.wait(delay):
                            break
                    self.events.put(("frame", stop, frame, width, height, start + count / self.fps))
                    count += 1
                    if not play:
                        break
            finally:
                if proc.poll() is None:
                    proc.terminate()
                proc.stdout.close()
                self.events.put(("end", stop))
        clock = time.monotonic() + 0.1
        threading.Thread(target=read, daemon=True).start()

    def drain(self):
        try:
            while True:
                event = self.events.get_nowait()
                if event[0] == "preview":
                    _, revision, path, code, error = event
                    if revision == self.revision:
                        if code:
                            self.status.set(error)
                        else:
                            self.proxy = path
                            self.status.set("Preview ready")
                            if self.pending_play:
                                self.pending_play = False
                                self.decode(True)
                            else:
                                self.decode(False)
                elif event[0] == "export":
                    _, path, code, error = event
                    if code:
                        messagebox.showerror("Export failed", error)
                    else:
                        self.status.set(f"Exported {path}")
                        self.reveal_export(path)
                elif event[0] == "frame":
                    _, stop, frame, w, h, pos = event
                    if stop is self.read_stop and not stop.is_set():
                        image = tk.PhotoImage(data=f"P6\n{w} {h}\n255\n".encode() + frame, format="PPM")
                        self.picture.configure(image=image)
                        self.picture.image = image
                        self.position = pos
                        self.draw_timeline()
                        if self.playing:
                            self.scale.set(pos)
                        self.status.set(f"{pos:.3f}s")
                elif event[0] == "end" and event[1] is self.read_stop:
                    if self.playing and self.window_end < self.plan.clip_duration - 1 / self.fps:
                        self.position = self.window_end
                        self.schedule_preview()
                        self.pending_play = True
                    else:
                        self.pause()
        except queue.Empty:
            pass
        self.root.after(25, self.drain)

    def close(self):
        if self.export_job and self.export_job.is_alive():
            messagebox.showinfo("Export", "Wait for the current export to finish before closing.")
            return
        self.pause()
        self.preview_cancel.set()
        self.root.destroy()
        # Windows may retain open preview handles until FFmpeg exits.
        try:
            self.temp.cleanup()
        except OSError:
            pass


def open_marker_editor(path: Path | None):
    root = tk.Tk()
    root.withdraw()
    if path is None:
        selected = filedialog.askopenfilename(title="Open stream video or render plan")
        if not selected:
            root.destroy()
            return
        path = Path(selected)
    try:
        if path.suffix.lower() == ".json":
            plan = load_render_plan(path)
            info = probe_json(plan.input_path)
            video = next(s for s in info["streams"] if s["codec_type"] == "video")
            fps = float(Fraction(video.get("avg_frame_rate", "30/1"))) or 30.0
            project = path
        else:
            plan, fps = new_plan(path)
            project = None
        MarkerEditor(root, plan, fps, project)
        root.deiconify()
        root.mainloop()
    except Exception:
        root.destroy()
        raise
