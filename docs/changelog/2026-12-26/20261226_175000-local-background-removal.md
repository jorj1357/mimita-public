# Local drag-and-drop background removal

## Decision record

- Problem. The user wanted a quick image drop tool with transparent output,
  elapsed time, Explorer selection and ignored generated assets. Repository
  search found no existing remover. The machine had a U²-Net model and
  ONNX Runtime installed.
- Options. A cloud service would require uploads and credentials. A full image
  editor would add interaction. Local U²-Net reuses the installed weights.
- Choice. Run ONNX Runtime locally, preserve source images and save PNG
  cutouts beside them. Provide a Windows CMD launcher and Python entry point.
- Falsifiable check. Run real inference and verify the output has a varying
  alpha channel, the input is unchanged, and Git ignores generated outputs.
- Specification. `docs/specs/creators/local-background-removal.md`,
  R-LOCAL-BG-01.

## Evidence

- Two unit tests passed for path parsing, source preservation and alpha output.
- Real CPU inference on a generated 512×384 image completed in 1.61 seconds
  including model load. The result was RGBA with alpha extrema 0 and 255.
- `git check-ignore -v` confirmed the local model directory and generated
  filename pattern are ignored.
- Explorer selection and Windows drag-and-drop remain unverified visually.
  Complex image edges may need manual cleanup.

## Exact change excerpts

`.gitignore` adds lines 147–149. There was no prior text.

```text
# Local background-removal models, environments and generated cutouts
content/remove-bg/assets/
*-bgremove(*).png
```

### `content/remove-bg/remove bg.py`

Before: no prior text. After: lines 1–186.

```text
"""Local U²-Net image cutouts. Drop images onto this file or its CMD launcher."""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import importlib.util
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile
import time
import urllib.request

ROOT = Path(__file__).resolve().parent
MODEL_URL = "https://github.com/danielgatis/rembg/releases/download/v0.0.0/u2net.onnx"
MODEL_MD5 = "60024c5c889badc19c04ad937298a77b"


def ensure_dependencies() -> None:
    if all(importlib.util.find_spec(name) for name in ("PIL", "numpy", "onnxruntime")):
        return
    env = ROOT / "assets" / "venv"
    python = env / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
    if Path(sys.executable).resolve() == python.resolve():
        raise RuntimeError("Dependencies are missing in the local environment.")
    print("Installing image tools into the local environment. Internet is required.")
    if not python.exists():
        subprocess.run([sys.executable, "-m", "venv", str(env)], check=True)
    ready = subprocess.run([str(python), "-c", "import PIL, numpy, onnxruntime"],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0
    if not ready:
        subprocess.run([str(python), "-m", "pip", "install", "-r",
                        str(ROOT / "requirements.txt")], check=True)
    raise SystemExit(subprocess.call([str(python), str(Path(__file__).resolve()), *sys.argv[1:]]))


def model_path() -> Path:
    override = os.environ.get("REMOVE_BG_MODEL")
    if override:
        path = Path(override).expanduser()
        if not path.is_file():
            raise FileNotFoundError(f"REMOVE_BG_MODEL does not exist: {path}")
        return path
    shared = Path.home() / ".u2net" / "u2net.onnx"
    local = ROOT / "assets" / "u2net.onnx"
    if shared.is_file():
        return shared
    if local.is_file():
        return local
    local.parent.mkdir(parents=True, exist_ok=True)
    print("Downloading the U²-Net model (about 176 MB) for local processing...")
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=local.parent, suffix=".part", delete=False) as out:
            temporary = Path(out.name)
            digest = hashlib.md5()
            with urllib.request.urlopen(MODEL_URL, timeout=60) as response:
                while chunk := response.read(1024 * 1024):
                    out.write(chunk)
                    digest.update(chunk)
        if digest.hexdigest() != MODEL_MD5:
            raise ValueError("Downloaded model checksum did not match.")
        temporary.replace(local)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
    return local


def create_session():
    import onnxruntime as ort

    options = ort.SessionOptions()
    options.intra_op_num_threads = min(8, os.cpu_count() or 1)
    return ort.InferenceSession(str(model_path()), sess_options=options,
                                providers=["CPUExecutionProvider"])


def output_path(source: Path) -> Path:
    while True:
        stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S.%fZ")
        path = source.with_name(f"{source.stem}-bgremove({stamp}).png")
        if not path.exists():
            return path


def remove_background(source: Path, session) -> Path:
    import numpy as np
    from PIL import Image, ImageChops, ImageOps

    with Image.open(source) as opened:
        image = ImageOps.exif_transpose(opened).convert("RGBA")
    small = image.convert("RGB").resize((320, 320), Image.Resampling.LANCZOS)
    pixels = np.asarray(small, dtype=np.float32)
    pixels /= max(float(pixels.max()), 1e-6)
    pixels = (pixels - np.array([0.485, 0.456, 0.406], dtype=np.float32)) / np.array(
        [0.229, 0.224, 0.225], dtype=np.float32)
    tensor = np.ascontiguousarray(pixels.transpose(2, 0, 1)[None])
    prediction = session.run(None, {session.get_inputs()[0].name: tensor})[0][0, 0]
    low, high = float(prediction.min()), float(prediction.max())
    if high <= low:
        raise ValueError("The model returned a constant mask.")
    mask = Image.fromarray(((prediction - low) / (high - low) * 255).clip(0, 255).astype("uint8"))
    mask = mask.resize(image.size, Image.Resampling.LANCZOS)
    image.putalpha(ImageChops.multiply(image.getchannel("A"), mask))
    target = output_path(source)
    created = False
    try:
        with target.open("xb") as out:
            created = True
            image.save(out, format="PNG")
    except Exception:
        if created:
            target.unlink(missing_ok=True)
        raise
    return target


def parse_dropped(raw: str) -> list[Path]:
    raw = raw.strip()
    if not raw:
        return []
    whole = Path(raw.strip('"').strip("'")).expanduser()
    if whole.is_file():
        return [whole]
    return [Path(part.strip('"').strip("'")).expanduser() for part in shlex.split(raw, posix=False)]


def reveal(path: Path) -> None:
    if os.name == "nt":
        try:
            subprocess.Popen(f'explorer.exe /n,/select,"{path.resolve()}"', close_fds=True)
        except OSError as exc:
            print(f"Could not select output in Explorer: {exc}")


def main() -> int:
    parser = argparse.ArgumentParser(description="Remove image backgrounds locally")
    parser.add_argument("images", nargs="*", type=Path)
    parser.add_argument("--no-explorer", action="store_true")
    parser.add_argument("--no-pause", action="store_true")
    args = parser.parse_args()
    paths = args.images
    if not paths:
        try:
            paths = parse_dropped(input("Drop image file(s) here, then press Enter: "))
        except (EOFError, ValueError) as exc:
            print(f"Invalid input: {exc}")
            return 1
    if not paths:
        print("No images supplied.")
        return 1
    started = time.perf_counter()
    ensure_dependencies()
    print("Loading local background-removal model...")
    session = create_session()
    failures = 0
    for path in paths:
        try:
            target = remove_background(path.resolve(), session)
            print(f"Done in {time.perf_counter() - started:.2f} seconds!")
            print(target)
            if not args.no_explorer:
                reveal(target)
        except Exception as exc:
            failures += 1
            print(f"Could not process {path}: {exc}")
        started = time.perf_counter()
    return int(failures > 0)


if __name__ == "__main__":
    try:
        code = main()
    except Exception as exc:
        print(f"Background removal failed: {exc}")
        code = 1
    if os.name == "nt" and sys.stdin.isatty() and "--no-pause" not in sys.argv:
        try:
            input("Press Enter to close...")
        except EOFError:
            pass
    raise SystemExit(code)
```

### `content/remove-bg/remove bg.cmd`

Before: no prior text. After: lines 1–2.

```text
@echo off
python "%~dp0remove bg.py" %*
```

### `content/remove-bg/requirements.txt`

Before: no prior text. After: lines 1–3.

```text
numpy
Pillow
onnxruntime
```

### `content/remove-bg/README.md`

Before: no prior text. After: lines 1–23.

```text
# Remove background

Double-click `remove bg.cmd` to open the terminal, then drop an image into
the prompt and press Enter. You can also drop one or more images directly
onto the CMD launcher or Python script.

The tool saves a transparent PNG next to each input, using a name such as
`photo-bgremove(20261226T175000.123456Z).png`. It prints the elapsed time
and opens a new Explorer window with the result selected. The original image
is preserved. Press Enter to close the terminal.

The first run uses the installed Python packages if available. Otherwise it
creates a local environment and installs the packages in `requirements.txt`.
It uses `~/.u2net/u2net.onnx` when present. If needed, it downloads the
[U²-Net model](https://github.com/danielgatis/rembg/releases/download/v0.0.0/u2net.onnx)
into the ignored `assets` directory. Internet access is required for setup
and the first download. Image processing runs locally on the CPU.

Set `REMOVE_BG_MODEL` to use another compatible U²-Net ONNX model.
For terminal automation, use
`python "remove bg.py" --no-pause --no-explorer "image.jpg"`.
Animated images use their first frame. Complex edges and transparent objects
may need manual cleanup.
```

### `content/remove-bg/tests/test_remove_bg.py`

Before: no prior text. After: lines 1–48.

```text
import importlib.util
from pathlib import Path
import tempfile
import unittest

import numpy as np
from PIL import Image

spec = importlib.util.spec_from_file_location("remove_bg", Path(__file__).resolve().parents[1] / "remove bg.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class FakeSession:
    def get_inputs(self):
        return [type("Input", (), {"name": "input"})()]

    def run(self, outputs, inputs):
        self.tensor = inputs["input"]
        return [np.linspace(0, 1, 320 * 320, dtype=np.float32).reshape(1, 1, 320, 320)]


class BackgroundRemovalTests(unittest.TestCase):
    def test_cutout_preserves_source_and_writes_alpha(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "my photo.png"
            Image.new("RGBA", (64, 32), (120, 80, 40, 128)).save(source)
            original = source.read_bytes()
            session = FakeSession()
            result = module.remove_background(source, session)
            self.assertEqual(source.read_bytes(), original)
            self.assertTrue(result.name.startswith("my photo-bgremove("))
            self.assertEqual(result.suffix, ".png")
            self.assertEqual(session.tensor.shape, (1, 3, 320, 320))
            with Image.open(result) as image:
                self.assertEqual(image.size, (64, 32))
                self.assertEqual(image.mode, "RGBA")
                self.assertLess(image.getchannel("A").getextrema()[0], 10)
                self.assertLessEqual(image.getchannel("A").getextrema()[1], 128)

    def test_dropped_paths(self):
        self.assertEqual(module.parse_dropped(""), [])
        self.assertEqual(module.parse_dropped('"one file.png" "two file.jpg"'),
                         [Path("one file.png"), Path("two file.jpg")])


if __name__ == "__main__":
    unittest.main()
```

### `docs/specs/creators/local-background-removal.md`

Before: no prior text. After: lines 1–27.

```text
# Local background removal

## R-LOCAL-BG-01 — Drag-and-drop image cutouts

The standalone tool in `content/remove-bg` accepts image paths dropped onto
its launcher or entered at the terminal prompt. It processes locally using
U²-Net and ONNX Runtime. Use the existing user model when available and keep
downloaded weights outside tracked files. The first run may install local
dependencies and download weights with a progress message.

Write a transparent PNG beside each input, named
`<stem>-bgremove(<UTC ISO 8601 basic timestamp>).png`. Preserve the input
and avoid overwriting existing files. Print actual elapsed seconds and reveal
the result selected in a new Windows Explorer window. Failures identify the
input and never reveal an incomplete result.

The tool owns its local environment and assets. Generated cutouts are ignored
by Git regardless of the input directory. Verification covers input handling,
output naming, transparency and real local inference when weights are present.

## Decision log

2026-12-26 — User requested a local drag-and-drop remover. Reuse the installed
U²-Net model with ONNX Runtime. A cloud service would upload images and require
credentials. A full editor adds interaction to a one-action task. PNG preserves
transparency for JPEG and other inputs. Check the output alpha channel and
source preservation with a real inference run.
```

### Changelog

Before: no prior text. Line 1 adds

```text
# Local drag-and-drop background removal
```
