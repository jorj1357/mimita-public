import importlib.util
from pathlib import Path
import tempfile
import unittest

import numpy as np
from PIL import Image, ImageDraw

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

    def test_white_paper_ink(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "drawing.png"
            image = Image.new("RGBA", (100, 100), (255, 255, 255, 255))
            draw = ImageDraw.Draw(image)
            draw.rectangle((20, 20, 39, 39), fill=(0, 0, 0, 255))
            draw.rectangle((50, 20, 69, 39), fill=(128, 128, 128, 128))
            image.save(source)
            self.assertEqual(module.detect_mode(source), "ink")
            result = module.remove_background(source, mode="ink")
            with Image.open(result) as cutout:
                self.assertEqual(cutout.getpixel((0, 0)), (0, 0, 0, 0))
                self.assertEqual(cutout.getpixel((25, 25)), (0, 0, 0, 255))
                self.assertTrue(55 <= cutout.getpixel((55, 25))[3] <= 70)

    def test_contrast_uses_color_and_preserves_it(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "colors.png"
            image = Image.new("RGBA", (100, 100), (0, 130, 0, 255))
            ImageDraw.Draw(image).rectangle((30, 30, 60, 60), fill=(255, 0, 0, 255))
            image.save(source)
            self.assertEqual(module.detect_mode(source), "contrast")
            cutout = module.contrast_cutout(image, (0, 130, 0), tolerance=0)
            self.assertEqual(cutout.getpixel((0, 0))[3], 0)
            self.assertEqual(cutout.getpixel((40, 40)), (255, 0, 0, 255))
            flattened = Image.alpha_composite(Image.new("RGBA", image.size, (0, 130, 0, 255)), cutout)
            self.assertEqual(flattened.tobytes(), image.tobytes())

    def test_contrast_soft_edges_and_existing_alpha(self):
        image = Image.new("RGBA", (3, 1))
        image.putdata([(0, 0, 0, 255), (128, 128, 128, 128), (255, 255, 255, 255)])
        cutout = module.contrast_cutout(image, (0, 0, 0), tolerance=0)
        self.assertEqual(cutout.getpixel((0, 0))[3], 0)
        self.assertEqual(cutout.getpixel((1, 0)), (255, 255, 255, 64))
        self.assertEqual(cutout.getpixel((2, 0)), (255, 255, 255, 255))
        black = module.contrast_cutout(image, (0, 0, 0), tolerance=0, black_ink=True)
        self.assertEqual(black.getpixel((2, 0)), (0, 0, 0, 255))

    def test_complex_border_keeps_subject_mode(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "texture.png"
            rng = np.random.default_rng(42)
            Image.fromarray(rng.integers(0, 256, (100, 100, 3), dtype=np.uint8)).save(source)
            self.assertEqual(module.detect_mode(source), "subject")


if __name__ == "__main__":
    unittest.main()
