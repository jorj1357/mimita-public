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

## R-LOCAL-BG-02 — Black ink on white paper

For monochrome drawings on white paper, preserve the dark marks and remove
white across the entire image, including holes and spaces between strokes.
Use luminance as black opacity, retaining gray shading as partial opacity.
Do not run the subject segmentation model for detected white-paper artwork.
Provide explicit ink and subject modes to override automatic detection.
Existing transparency multiplies the generated opacity.

Good evidence is a white background with zero output alpha, black strokes
with high alpha, and gray strokes with intermediate alpha. A white halo or
opaque white paper is a failure.

2026-12-26 — The supplied drawing was classified as a single foreground
object, leaving white around the ink. Add luminance extraction for white-paper
artwork and retain subject segmentation for photographs. Check the supplied
JPEG and a synthetic grayscale fixture.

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
