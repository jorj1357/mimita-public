"""Convert the supplied dashboard PNG to a Windows ICO without changing the PNG."""

from pathlib import Path
import tempfile

from PIL import Image


def main() -> None:
    assets = Path(__file__).resolve().parent / "dev_loop" / "assets"
    source = assets / "dev-loop.png"
    destination = assets / "dev-loop.ico"
    sizes = [(n, n) for n in (16, 24, 32, 48, 64, 128, 256)]
    with Image.open(source) as original:
        if original.format != "PNG" or min(original.size) < 256:
            raise ValueError("The icon source must be a PNG at least 256 × 256 pixels")
        image = original.convert("RGBA")
    with tempfile.NamedTemporaryFile(dir=assets, suffix=".ico", delete=False) as temporary:
        temporary_path = Path(temporary.name)
    try:
        image.save(temporary_path, format="ICO", sizes=sizes)
        with Image.open(temporary_path) as converted:
            if converted.format != "ICO" or not set(sizes).issubset(converted.info["sizes"]):
                raise ValueError("The generated Windows icon is incomplete")
        temporary_path.replace(destination)
    finally:
        temporary_path.unlink(missing_ok=True)
    print(destination)


if __name__ == "__main__":
    main()
