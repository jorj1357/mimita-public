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

## Black drawings on white paper

The default mode detects mostly monochrome images with white borders and
extracts dark strokes as black pixels with varying transparency. This also
removes white between letters and inside enclosed shapes. Force it with
`python "remove bg.py" --mode ink "drawing.jpg"`. Use `--mode subject`
to force AI subject selection for photos. The ink mode runs without loading
the model.

If paper noise remains, lower `--white-point` from 248, for example to 235.
This can also erase faint strokes. Increase `--black-point` to make dark
strokes more opaque. Both values range from 0 to 255.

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
