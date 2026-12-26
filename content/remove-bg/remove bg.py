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


def border_background(rgb):
    import numpy as np

    border = np.concatenate((rgb[0], rgb[-1], rgb[:, 0], rgb[:, -1]), axis=0)
    background = np.median(border, axis=0)
    distance = np.max(np.abs(border - background), axis=1)
    return background, float(np.mean(distance <= 12))


def detect_mode(source: Path) -> str:
    import numpy as np
    from PIL import Image, ImageOps

    with Image.open(source) as opened:
        image = ImageOps.exif_transpose(opened).convert("RGB")
        image.thumbnail((256, 256))
        rgb = np.asarray(image).astype(np.int16)
    luma = np.asarray(image.convert("L"))
    border = np.concatenate((luma[0], luma[-1], luma[:, 0], luma[:, -1]))
    neutral = np.mean(np.ptp(rgb, axis=2) <= 15)
    if neutral >= 0.98 and np.mean(border >= 240) >= 0.95 and np.mean(luma >= 235) >= 0.55:
        return "ink"
    background, border_match = border_background(rgb)
    background_match = np.mean(np.max(np.abs(rgb - background), axis=2) <= 12)
    colors = np.unique((rgb // 16).reshape(-1, 3), axis=0)
    if border_match >= 0.98 and background_match >= 0.65 and len(colors) <= 256:
        return "contrast"
    return "subject"


def ink_cutout(image, white_point: int = 248, black_point: int = 0):
    import numpy as np
    from PIL import Image, ImageChops

    if not 0 <= black_point < white_point <= 255:
        raise ValueError("Require 0 <= black point < white point <= 255.")
    luma = np.asarray(image.convert("L"), dtype=np.float32)
    opacity = np.rint(np.clip((white_point - luma) / (white_point - black_point), 0, 1) * 255)
    alpha = Image.fromarray(opacity.astype("uint8"))
    alpha = ImageChops.multiply(alpha, image.getchannel("A"))
    result = Image.new("RGBA", image.size, (0, 0, 0, 0))
    result.putalpha(alpha)
    return result


def contrast_cutout(image, background=None, tolerance: int = 12, black_ink: bool = False):
    import numpy as np
    from PIL import Image

    rgb = np.asarray(image.convert("RGB"), dtype=np.float32)
    if background is None:
        sample = image.convert("RGB")
        sample.thumbnail((256, 256))
        background, _ = border_background(np.asarray(sample, dtype=np.float32))
    bg = np.asarray(background, dtype=np.float32)
    delta = rgb - bg
    # Minimum alpha that can reproduce the pixel over this background.
    brighter = np.maximum(delta, 0) / np.maximum(255 - bg, 1)
    darker = np.maximum(-delta, 0) / np.maximum(bg, 1)
    alpha = np.clip(np.maximum(brighter, darker).max(axis=2), 0, 1)
    alpha[np.max(np.abs(delta), axis=2) <= tolerance] = 0
    if black_ink:
        foreground = np.zeros_like(rgb)
    else:
        foreground = np.clip((rgb - (1 - alpha[..., None]) * bg) /
                             np.maximum(alpha[..., None], 1e-6), 0, 255)
        foreground[alpha == 0] = 0
    rgba = np.empty((*rgb.shape[:2], 4), dtype=np.uint8)
    rgba[:, :, :3] = np.rint(foreground).astype(np.uint8)
    original_alpha = np.asarray(image.getchannel("A"), dtype=np.float32) / 255
    rgba[:, :, 3] = np.rint(alpha * original_alpha * 255).astype(np.uint8)
    return Image.fromarray(rgba)


def remove_background(source: Path, session=None, mode: str = "subject",
                      white_point: int = 248, black_point: int = 0,
                      background=None, tolerance: int = 12, black_ink: bool = False) -> Path:
    import numpy as np
    from PIL import Image, ImageChops, ImageOps

    with Image.open(source) as opened:
        image = ImageOps.exif_transpose(opened).convert("RGBA")
    if mode == "ink":
        image = ink_cutout(image, white_point, black_point)
    elif mode == "contrast":
        image = contrast_cutout(image, background, tolerance, black_ink)
    else:
        if session is None:
            raise ValueError("Subject mode requires a model session.")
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
    parser.add_argument("--mode", choices=("auto", "ink", "contrast", "subject"), default="auto")
    parser.add_argument("--background", help="Contrast mode background color, e.g. '#2468AC'")
    parser.add_argument("--tolerance", type=int, default=12, help="Ignore RGB differences up to this value")
    parser.add_argument("--black-ink", action="store_true", help="Make contrast marks black")
    parser.add_argument("--white-point", type=int, default=248, help="Ink mode: values at or above this become transparent")
    parser.add_argument("--black-point", type=int, default=0, help="Ink mode: values at or below this become opaque")
    args = parser.parse_args()
    if not 0 <= args.black_point < args.white_point <= 255:
        parser.error("Require 0 <= black point < white point <= 255.")
    if not 0 <= args.tolerance <= 254:
        parser.error("Tolerance must be between 0 and 254.")
    if (args.background or args.black_ink) and args.mode not in ("auto", "contrast"):
        parser.error("Background and black ink options require auto or contrast mode.")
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
    background = None
    if args.background:
        from PIL import ImageColor
        try:
            background = ImageColor.getcolor(args.background, "RGB")
        except ValueError as exc:
            parser.error(str(exc))
    session = None
    failures = 0
    for path in paths:
        try:
            mode = ("contrast" if args.background or args.black_ink else detect_mode(path)) if args.mode == "auto" else args.mode
            print(f"Mode: {mode}")
            if mode == "subject" and session is None:
                print("Loading local background-removal model...")
                session = create_session()
            target = remove_background(path.resolve(), session, mode, args.white_point, args.black_point,
                                       background, args.tolerance, args.black_ink)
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
