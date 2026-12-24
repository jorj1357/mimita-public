"""Select and audition saved music ranges for the marker editor."""
from __future__ import annotations

import subprocess
import tkinter as tk
from dataclasses import replace
from pathlib import Path
from tkinter import filedialog, messagebox, simpledialog, ttk

from core.music_library import MusicEntry, load_music, save_music
from core.timecode import format_timecode, parse_timecode


def time_text(seconds: float | None) -> str:
    return "" if seconds is None else format_timecode(seconds, include_ms=True)


class EntryDialog(simpledialog.Dialog):
    def __init__(self, parent, entry):
        self.entry = entry
        self.fields = {}
        super().__init__(parent, "Saved music")

    def body(self, master):
        values = {"name": self.entry.name, "path": self.entry.path,
                  "start": time_text(self.entry.start), "end": time_text(self.entry.end),
                  "volume": str(self.entry.volume)}
        for row, (key, value) in enumerate(values.items()):
            ttk.Label(master, text=key.title()).grid(row=row, column=0, sticky="w")
            var = self.fields[key] = tk.StringVar(value=value)
            ttk.Entry(master, textvariable=var, width=52).grid(row=row, column=1, sticky="ew")
            if key == "path":
                ttk.Button(master, text="Browse", command=self.browse).grid(row=row, column=2)

    def browse(self):
        path = filedialog.askopenfilename(parent=self, filetypes=[("Audio", "*.mp3 *.wav *.m4a *.aac *.flac *.ogg *.opus"), ("All files", "*.*")])
        if path:
            self.fields["path"].set(path)

    def validate(self):
        try:
            values = {key: var.get().strip() for key, var in self.fields.items()}
            entry = MusicEntry(self.entry.id, values["name"], values["path"],
                               parse_timecode(values["start"] or "0"),
                               parse_timecode(values["end"]) if values["end"] else None,
                               float(values["volume"]))
            entry.validate()
            if not Path(entry.path).is_file():
                raise ValueError("Audio file does not exist.")
            self.result = entry
            return True
        except ValueError as exc:
            messagebox.showerror("Saved music", str(exc), parent=self)
            return False


class MusicPicker(simpledialog.Dialog):
    def __init__(self, parent):
        self.entries = load_music()
        self.visible = []
        self.player = None
        self.result = None
        super().__init__(parent, "Background music")

    def body(self, master):
        self.query = tk.StringVar()
        ttk.Label(master, text="Search saved music").pack(anchor="w")
        search = ttk.Entry(master, textvariable=self.query, width=55)
        search.pack(fill="x")
        self.listbox = tk.Listbox(master, height=12, width=65, exportselection=False)
        self.listbox.pack(fill="both", expand=True)
        self.listbox.bind("<<ListboxSelect>>", self.select)
        self.start = tk.StringVar(value="0")
        self.end = tk.StringVar()
        for label, var in (("Song start", self.start), ("Song end (optional)", self.end)):
            row = ttk.Frame(master)
            row.pack(fill="x")
            ttk.Label(row, text=label, width=21).pack(side="left")
            ttk.Entry(row, textvariable=var).pack(side="left", fill="x", expand=True)
        row = ttk.Frame(master)
        row.pack(fill="x")
        ttk.Label(row, text="Volume (1 = original)", width=21).pack(side="left")
        self.volume = tk.StringVar(value="1")
        ttk.Entry(row, textvariable=self.volume).pack(side="left", fill="x", expand=True)
        row = ttk.Frame(master)
        row.pack(fill="x", pady=5)
        for label, fn in (("Preview", self.preview), ("Stop", self.stop), ("Add", self.add),
                          ("Edit", self.edit), ("Delete", self.delete)):
            ttk.Button(row, text=label, command=fn).pack(side="left")
        self.query.trace_add("write", lambda *_: self.refresh())
        self.refresh()
        return search

    def buttonbox(self):
        box = ttk.Frame(self)
        ttk.Button(box, text="Apply", command=self.ok).pack(side="left")
        ttk.Button(box, text="Cancel", command=self.cancel).pack(side="left")
        box.pack(pady=5)
        self.bind("<Escape>", self.cancel)

    def refresh(self):
        self.visible = [e for e in self.entries if self.query.get().casefold() in e.name.casefold()]
        self.listbox.delete(0, "end")
        for entry in self.visible:
            missing = " [missing]" if not Path(entry.path).is_file() else ""
            end = time_text(entry.end) or "song end"
            self.listbox.insert("end", f"{entry.name}  {time_text(entry.start)} → {end}{missing}")
        if self.visible:
            self.listbox.selection_set(0)
            self.select()

    def selected(self):
        selection = self.listbox.curselection()
        return self.visible[selection[0]] if selection else None

    def select(self, event=None):
        entry = self.selected()
        if entry:
            self.start.set(time_text(entry.start))
            self.end.set(time_text(entry.end))
            self.volume.set(str(entry.volume))

    def selection_range(self):
        entry = self.selected()
        if not entry:
            raise ValueError("Select a song first.")
        entry = replace(entry, start=parse_timecode(self.start.get() or "0"),
                            end=parse_timecode(self.end.get()) if self.end.get().strip() else None,
                            volume=float(self.volume.get()))
        entry.validate()
        if not Path(entry.path).is_file():
            raise ValueError(f"Audio file not found: {entry.path}")
        return entry

    def preview(self):
        try:
            entry = self.selection_range()
            self.stop()
            args = ["ffplay", "-loglevel", "error", "-nodisp", "-autoexit", "-ss", str(entry.start),
                    "-af", f"volume={entry.volume:.9f}"]
            if entry.end is not None:
                args += ["-t", str(entry.end - entry.start)]
            self.player = subprocess.Popen([*args, entry.path], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except (ValueError, OSError) as exc:
            messagebox.showerror("Music preview", str(exc), parent=self)

    def stop(self):
        if self.player and self.player.poll() is None:
            self.player.terminate()
        self.player = None

    def persist(self):
        try:
            save_music(self.entries)
        except OSError as exc:
            messagebox.showerror("Save music library", str(exc), parent=self)
            self.entries = load_music()
        self.refresh()

    def add(self):
        entry = MusicEntry(max((e.id for e in self.entries), default=0) + 1, "", "")
        dialog = EntryDialog(self, entry)
        if dialog.result:
            self.entries.append(dialog.result)
            self.query.set("")
            self.persist()

    def edit(self):
        entry = self.selected()
        if entry:
            dialog = EntryDialog(self, entry)
            if dialog.result:
                self.entries[self.entries.index(entry)] = dialog.result
                self.persist()

    def delete(self):
        entry = self.selected()
        if entry and messagebox.askyesno("Delete saved song", f"Remove {entry.name} from the library?", parent=self):
            self.entries.remove(entry)
            self.persist()

    def validate(self):
        try:
            self.result = self.selection_range()
            self.volume_value = self.result.volume
            return True
        except ValueError as exc:
            messagebox.showerror("Background music", str(exc), parent=self)
            return False

    def destroy(self):
        self.stop()
        super().destroy()
