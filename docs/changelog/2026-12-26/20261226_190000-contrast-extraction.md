# Color-independent contrast extraction

## Decision record

- Problem. Ink extraction depended on white paper and black marks.
  Equal-brightness colors can still be distinct.
- Options. Luminance thresholding misses hue differences. Subject segmentation
  can retain the entire paper region. RGB color-to-alpha reconstruction
  preserves contrasting marks on a flat background.
- Choice. Estimate the background from the border, reconstruct foreground
  color and minimum opacity, and expose a background override and tolerance.
  Keep the existing ink and subject modes.
- Falsifiable check. Red marks on a green background survive even at similar
  brightness, background alpha is zero, and compositing over the original
  background reproduces the source. Textured borders should use subject mode.
- Specification. `docs/specs/creators/local-background-removal.md`,
  R-LOCAL-BG-03.

## Evidence

- A CLI run on red artwork over green produced transparent background and opaque red marks.
- Six tests passed, including colored marks, soft edges, existing alpha and
  a textured-border fixture.
- Automatic detection is heuristic. Use `--mode contrast` and
  `--background` when the border is ambiguous. Gradients and textured
  backgrounds may require subject segmentation or manual editing.

## Exact change excerpts

### `content/remove-bg/remove bg.py`

Before: no prior text for this addition.

After lines 90–98:

```text
def border_background(rgb):
    import numpy as np

    border = np.concatenate((rgb[0], rgb[-1], rgb[:, 0], rgb[:, -1]), axis=0)
    background = np.median(border, axis=0)
    distance = np.max(np.abs(border - background), axis=1)
    return background, float(np.mean(distance <= 12))


```

### `content/remove-bg/remove bg.py`

Before excerpt:

```text
    return "subject"
```

After lines 112–117:

```text
    background, border_match = border_background(rgb)
    background_match = np.mean(np.max(np.abs(rgb - background), axis=2) <= 12)
    colors = np.unique((rgb // 16).reshape(-1, 3), axis=0)
    if border_match >= 0.98 and background_match >= 0.65 and len(colors) <= 256:
        return "contrast"
    return "subject"
```

### `content/remove-bg/remove bg.py`

Before: no prior text for this addition.

After lines 135–161:

```text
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
```

### `content/remove-bg/remove bg.py`

Before: no prior text for this addition.

After lines 174–175:

```text
    elif mode == "contrast":
        image = contrast_cutout(image, background, tolerance, black_ink)
```

### `content/remove-bg/remove bg.py`

Before excerpt:

```text
    parser.add_argument("--mode", choices=("auto", "ink", "subject"), default="auto")
```

After lines 228–231:

```text
    parser.add_argument("--mode", choices=("auto", "ink", "contrast", "subject"), default="auto")
    parser.add_argument("--background", help="Contrast mode background color, e.g. '#2468AC'")
    parser.add_argument("--tolerance", type=int, default=12, help="Ignore RGB differences up to this value")
    parser.add_argument("--black-ink", action="store_true", help="Make contrast marks black")
```

### `content/remove-bg/tests/test_remove_bg.py`

Before: no prior text for this addition.

After lines 61–90:

```text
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

```

### `content/remove-bg/README.md`

Before: no prior text for this addition.

After lines 38–50:

```text
## Any color on a flat background

Auto mode also detects flat colored backgrounds and extracts contrasting
marks using RGB differences. It preserves foreground colors and soft edges.
Force the operation with
`python "remove bg.py" --mode contrast "drawing.png"`.

If the edge color is ambiguous, specify it with
`--background "#2468AC"`. Set `--tolerance 20` to suppress more background
noise, or `--tolerance 0` to preserve very faint differences.
Add `--black-ink` to turn all extracted marks black.
Photographs and textured backgrounds still use subject segmentation in auto
mode. Contrast extraction works best with a single flat background color.
```

### `docs/specs/creators/local-background-removal.md`

Before: no prior text for this addition.

After lines 47–69:

```text
## R-LOCAL-BG-03 — Color-independent contrast extraction

For artwork on a flat background of any color, estimate the background from
the dominant border color. Extract differences in RGB, including changes in
hue at equal brightness. Preserve foreground color and partial transparency.
Offer a background color override and a noise tolerance. An optional black-ink
output converts the extracted marks to black.

Automatically select contrast extraction for flat-color artwork with a uniform
border and a large matching background area. Keep subject segmentation for
complex images. Explicit contrast mode bypasses the automatic classifier.
The white-paper ink mode remains available.

Verify with colored backgrounds, equal-luminance colors, anti-aliased edges
and a nonuniform photograph-like fixture. Exact foreground opacity cannot
be uniquely recovered from a flattened image. Estimate the smallest opacity
that can reproduce the pixel over the estimated background.

2026-12-26 — The user requested contrast regardless of color. Use color
distance and color-to-alpha reconstruction so colored marks can survive
without a luminance-only threshold. A fixed black/white threshold would
miss equal-brightness colors. Verify the output composited onto its original
background and on a contrasting background.
```

### Changelog

Before: no prior text. Line 1 adds

```text
# Color-independent contrast extraction
```
