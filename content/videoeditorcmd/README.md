# ClipForge CMD

ClipForge CMD is a Windows-first Python command-line video pipeline for turning raw gameplay clips into short-form videos with ffmpeg.

## Requirements

- Python 3.11+
- ffmpeg and ffprobe installed and available on `PATH`
- Optional: NVIDIA GPU with NVENC support

No Python packages are required for the first version.

## Install

```bat
cd clipforge_cmd
python --version
ffmpeg -version
ffprobe -version
```

If `ffmpeg` or `ffprobe` is not found, install ffmpeg for Windows and add its `bin` folder to `PATH`.

## Run

```bat
cd clipforge_cmd
python main.py
```

When prompted:

```text
Drop video or videos here, then press Enter:
```

Drag one or more video files into CMD and press Enter. Files with spaces should work because Windows usually drops them quoted.

## Quick clips

The default workflow asks for the start and end on separate lines. Enter
`1h 1m 12s`, press Enter, then enter `1h 3m 32s`. A single
`1h 1m 12s to 1h 3m 32s` range also works. Seconds and colon timecodes
are supported. Blank start and end use the beginning and end of the video.

Choose an output size and crop mode. Center, edge-aligned, fit with bars,
stretch and custom dimensions are available. Choose drag crop to open a small
Tk window with one frame. Drag a rectangle and press Enter to apply, or
Escape to cancel. The selected rectangle is fitted to the output without
discarding its edges. The source remains unchanged.

Successful exports print render and total elapsed seconds and append a record
to `render-times.jsonl` beside `main.py`. Windows Explorer opens with the
export selected. Press Enter or 1 to run `compress-8mb-v1.py`, or 2 to skip.
Compression keeps the original export. The 8 MB target is approximate.

Use `python main.py --full` for the overlay, music and branding prompts.
Use `python main.py "C:\\path\\video.mp4"` to supply the source directly.
Tk is only needed for the drag picker. The quick workflow renders directly
from the source in one pass.

## Saved background music

Open the marker editor from this folder with

```bat
python main.py --marker-editor "C:\path\to\stream.mp4"
```

Click **Background music…** to search saved songs, preview a range, and apply
it to the clip. Use **Add**, **Edit**, or **Delete** to manage the local
`music-paths.json` library. Start and end are positions in the original song,
in seconds or HH:MM:SS. Set **Volume** to 1 for the original file level, 0.5
for half volume, or 0 to mute. Leave end blank to use the rest of the song.
Music starts at clip time zero and stops at the selected end or clip end,
whichever comes first. Save the project to retain the selection and volume.
Undo and redo also cover applying or removing music.

The regular `python main.py` flow also lists saved songs. Enter a number to
use it, `p 3` to preview song 3, `n` to add a song, or Enter to skip.
Missing files are reported. Existing library entries may need their paths
updated on a different computer.

When an MP4 export finishes successfully in the marker editor, ClipForge opens
a new File Explorer window with the exported file selected.

During the regular render flow, the intro/outro prompt defaults to the MiMITA
logo at `assets\video\mimitaoutrov1.webm`. Press Enter to use it, drop a
custom file to replace it, or type `skip` to omit the intro/outro.

## CLI Modes

Dry-run prints the render plan and ffmpeg command without encoding:

```bat
python main.py --dry-run
```

Use a named preset and skip optional manual overlay questions:

```bat
python main.py --preset susDog
```

Ask shared defaults once for a batch, then only ask each video's clip range:

```bat
python main.py --batch-fast
python main.py --batch-fast --preset susDog
```

Rerender a previous plan JSON:

```bat
python main.py --plan output\some_plan.json
python main.py --plan output\some_plan.json --dry-run
```

## Content Heartbeat

`main_heartbeat.py` is the production daily fast path and momentum flow:

```bat
python main_heartbeat.py
```

The only top-level apps are:

- `main.py` for the advanced/full pipeline.
- `main_heartbeat.py` for daily rendering, local upload prep, upload flow, reminders, streaks, timers, and speedrun UI.

Project/upload config is loaded from:

```text
C:\important\content-scripts-v2\just-upload-something-bro-v1\uploader stuff.txt
```

Fallback upload prompts are loaded from:

```text
C:\important\content-scripts-v2\just-upload-something-bro-v1\fallbacks uploads etc.txt
```

Daily order:

1. `3cage`
2. `mimita`
3. `jorj1357`

For each channel it keeps the work local first:

```text
drop video
pick aspect ratio
pick resize mode
pick clip timing as HH:MM:SS
type overlay text
render short locally
type title
save local metadata
queue upload
```

Only after all three channels are queued does it open upload pages, one channel at a time, using these Chrome profiles:

- `Profile 8` for `3cage`
- `Profile 1` for `mimita`
- `Default` for `jorj1357`

Upload URLs come from `uploader stuff.txt`; they are not hardcoded in the heartbeat core.

Heartbeat files are saved under:

```text
output\heartbeat\YYYY-MM-DD\
```

State and streak data live in:

```text
output\heartbeat\heartbeat_state.json
```

Useful commands:

```bat
python main_heartbeat.py --status
python main_heartbeat.py --dry-run
python main_heartbeat.py --skip-browser
```

During video selection:

- Type `O` to open OBS for emergency recording.
- Type `R` to open `C:\Users\guita\Videos` as the reserve/archive folder.
- Reposts, unfinished clips, old gameplay, and low-effort clips are valid.

If the three uploads are not marked complete, the terminal repeats loud reminders forever with jitter between about 70 and 150 seconds.

The heartbeat UI shows step counters, startup validation, a live running timer in the console title, and best-time tracking in `output\heartbeat\heartbeat_state.json`.

Branding still uses one loop asset:

```text
assets\brand_loop.mp4
```

The resolver also accepts `brand_loop.gif`, `brand_loop.mov`, and `brand_loop.webm`. The intro plays forward and the outro is reversed. Logo/watermark overlays can be `png`, `gif`, `mp4`, `mov`, or `webm`, and are placed bottom center.

## Windows Automation

Use Task Scheduler so the heartbeat opens automatically at startup and every day at 10:00 AM.

### Startup Trigger

1. Open Start Menu and search `Task Scheduler`.
2. Choose `Create Task`, not `Create Basic Task`.
3. Name it `ClipForge Heartbeat Startup`.
4. On `General`, select `Run only when user is logged on`.
5. Check `Run with highest privileges`.
6. Open `Triggers`.
7. Click `New`.
8. Set `Begin the task` to `At log on`.
9. Choose your Windows user.
10. Click `OK`.
11. Open `Actions`.
12. Click `New`.
13. Set `Action` to `Start a program`.
14. Set `Program/script` to:

```text
cmd.exe
```

15. Set `Add arguments` to:

```text
/k "cd /d C:\important\content-scripts-v2\script-to-short-v2\clipforge_cmd && python main_heartbeat.py"
```

16. Click `OK`, then `OK`.

### Daily 10 AM Trigger

1. In Task Scheduler, choose `Create Task`.
2. Name it `ClipForge Heartbeat Daily 10AM`.
3. On `General`, select `Run only when user is logged on`.
4. Check `Run with highest privileges`.
5. Open `Triggers`.
6. Click `New`.
7. Set `Begin the task` to `On a schedule`.
8. Set `Settings` to `Daily`.
9. Set the start time to `10:00:00 AM`.
10. Click `OK`.
11. Open `Actions`.
12. Click `New`.
13. Set `Program/script` to:

```text
cmd.exe
```

14. Set `Add arguments` to:

```text
/k "cd /d C:\important\content-scripts-v2\script-to-short-v2\clipforge_cmd && python main_heartbeat.py"
```

15. Click `OK`, then `OK`.

### Reminder Behavior

The repeat reminders are handled by `main_heartbeat.py` itself. Do not set Task Scheduler to repeat every minute. Let the script stay open. It will keep printing loud reminders every randomized 70-150 seconds until all three channel uploads are marked complete.

## Automation Menu

After dropping videos, ClipForge asks which pipeline to run:

```text
1 = manual clip editor
2 = detect silence
3 = get transcript
4 = suggest boring parts
5 = auto cut/stitch draft
Press Enter = 1
```

Current automation support:

- Silence detection uses ffmpeg `silencedetect` and prints silent ranges.
- Transcript is a placeholder provider interface ready for Whisper or another engine.
- Boring-part suggestions currently use silence as placeholder scoring.
- Auto cut/stitch uses example keep ranges and renders a stitched draft to `output/`.

Supported input video extensions:

- `.mp4`
- `.mkv`
- `.mov`
- `.avi`
- `.webm`

ffmpeg may still read other formats later, but this first version validates the common gameplay formats above.

## Example Workflow

1. Run `python main.py`.
2. Drop a raw 16:9 gameplay video.
3. Choose `1` for `9:16`.
4. Choose `1` for center crop.
5. Enter a range like `00:03:30 to 00:03:45`.
6. Enter text like `this clip was crazy`.
7. Choose white text and whole-clip timing.
8. Optionally drop an image, audio overlay, watermark, or intro/outro logo.
9. The finished video is saved to `output/`.

Output files are named:

```text
originalname_short_YYYYMMDD_HHMMSS.mp4
```

Each render also saves a JSON plan next to the video:

```text
originalname_short_YYYYMMDD_HHMMSS_plan.json
```

## CUDA / NVENC

ClipForge checks `ffmpeg -encoders` at render time. If `h264_nvenc` is available, it uses:

- `h264_nvenc`
- preset `p4`
- `yuv420p`
- AAC audio

If NVENC is unavailable, it falls back to:

- `libx264`
- preset `veryfast`
- CRF `21`
- AAC audio

To enable NVENC, install an ffmpeg build compiled with NVIDIA encoder support and a compatible NVIDIA driver.

## Presets

Presets live in:

- `config/presets.py`
- `presets/example_presets.py`

The included `susDog` example shows the intended dictionary shape:

```python
EXAMPLE_PRESETS = {
    "susDog": {
        "image_path": "presets/assets/susDog.png",
        "audio_path": "presets/assets/susDog.mp3",
        "placement": "middle middle",
        "start_time": "00:00:02",
        "duration": 3.0,
    }
}
```

Add assets and more `OverlayPreset` entries to expand the list.

## Project Structure

```text
clipforge_cmd/
  main.py
  config/
  core/
  editing/
  presets/
  output/
  temp/
```

`main.py` only collects dropped videos, builds a render plan for each one, and calls the renderer. Editing logic is isolated in `editing/`, ffmpeg and ffprobe helpers are in `core/`, and presets are data-driven.

## Troubleshooting

- `ffmpeg not found`: add ffmpeg `bin` to Windows `PATH`.
- `ffprobe not found`: install the full ffmpeg package, not only `ffmpeg.exe`.
- `End time is past the source video duration`: enter a clip range inside the printed source duration.
- `No valid videos were provided`: check that the dragged file exists and has a supported extension.
- NVENC fails even though it is listed: update NVIDIA drivers or use a different ffmpeg build. CPU fallback is automatic only during encoder detection, not after a failed NVENC encode.

## Current Scope

Working first version:

- cut selected section
- output 9:16, 4:3, or 1:1
- center crop or stretch
- text overlay with color and timing modes
- one or more preset/manual media overlays through the render plan
- audio overlay mixing
- bottom watermark
- intro/outro logo fade
- NVENC detection with CPU fallback

Planned expansion points:

- silence removal
- filler word removal
- transcription
- boring-part detection
- auto cut/stitch
- auto captions
- batch shorts generation


## YouTube video downloads

Run `setup-youtube-downloads.bat` once, then run
`python youtube_downloads.py`. Paste one link per line and press Enter on an
empty line. You can also pass multiple quoted links as command arguments.

Files use the YouTube title and go to `output/ytdownloads/`. The downloader
selects video-only streams and omits audio. It requires Node.js and a
YouTube video format without an audio track. Existing files are preserved.
The editor's `main.py` remains available for normal editing.
