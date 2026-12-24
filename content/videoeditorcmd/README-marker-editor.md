# ClipForge marker editor

From `C:\\mimita-v9` in PowerShell

```powershell
python content/videoeditorcmd/main.py --marker-editor "C:\\path\\to\\stream.mp4"
python content/videoeditorcmd/main.py --marker-editor "C:\\path\\to\\clip-plan.json"
```

FFmpeg, FFprobe, FFplay and Python with Tk are required on the PATH.
Omit the path to choose a file. The original command-line workflow remains
available without `--marker-editor`.

## Quick clip

1. Set source in/out in seconds and apply the range. New projects initially
   select the first 60 seconds or the full video when shorter.
2. Choose a preset, or create one with a sound, image, text, or any combination.
   Set duration, opacity endpoints, fade duration and audio gain.
3. Space plays or pauses. Drag the timeline to seek. Left/right step one
   source frame. J/L seek one second. Press M to insert the selected preset.
4. Select a marker in the list or on the timeline to edit its overrides or
   delete it. Ctrl+Z and Ctrl+Y undo and redo edits.
5. Choose Vertical, Landscape or Square for a centered crop. Save writes
   the existing render-plan JSON. Export MP4 renders the current edit locally.

Marker times are relative to the clip start. Changing the source range keeps
these times. Presets retrigger by default. Later visuals appear on top, and
audio instances mix independently. Lower audio gain if overlapping sounds
clip. Disabling retrigger suppresses a marker while the same preset is active.
The fade runs over the last part of the preset duration. With a zero fade,
opacity stays at its initial value until the instance ends.

Preview renders a short window in the background using the export graph.
Edits and seeks outside that window regenerate it. Playback can pause briefly
while the next window is prepared. FFplay handles preview sound separately,
so live playback synchronization depends on the machine and audio device.
The rendered preview and MP4 share the same timing and composition.

## Verify

```powershell
Set-Location content/videoeditorcmd
python -m unittest discover -s tests -v
```

Set `MIMITA_MARKER_PROOF_DIR` to an empty directory to retain the generated
source, assets, project, preview, MP4 and measurements. The fixture places
markers at 20.0, 21.0 and 21.5 seconds and decodes both outputs.
