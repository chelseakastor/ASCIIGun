# ASCIIGun

ASCIIGun is an offline image-to-ASCII converter for Linux built with Qt 6 and C++17.

[Download for Linux](https://github.com/chelseakastor/ASCIIGun/releases/latest) · [На русском](docs/ru.md)

![ASCIIGun converting the bundled illustration to ASCII](docs/english.png)

## Install on Arch Linux or CachyOS

Download the x86-64 package from [Releases](https://github.com/chelseakastor/ASCIIGun/releases/latest) and run this command in the download directory.

```sh
sudo pacman -U ./asciigun-1.4.1-1-x86_64.pkg.tar.zst
```

Open **ASCIIGun** from the applications menu or run `asciigun` in a terminal. The standalone executable also requires Qt 6, Qt SVG and DejaVu Sans Mono. If your system uses a different Qt version, build from source using the instructions below.

## Getting started

The app starts in English. Switch between English and Russian in the toolbar. Drop an image into the window, open a file with Ctrl+O or paste an image with Ctrl+V. Drag to reposition the image. Press Space to compare the original with the rendered artwork. At 100% zoom, dragging pans the preview.

**PNG resolution** starts in **Auto** mode. It follows the monitor that displays the window and accounts for display scaling. Select **Custom resolution…** to enter a width and height in pixels, from 32×32 to 7680×4320. Select that entry again to edit the dimensions. The app remembers your language and resolution.

Use **Copy** or Ctrl+C to copy plain ASCII. Save a PNG with Ctrl+S or a TXT file with Ctrl+Shift+S. View text with a monospace font and line wrapping turned off. The output grid depends on the cell size. At 2560×1080, the default 4×8 cells give 640 columns and 135 lines.

**PNG palette** controls the preview and PNG export. **Color** uses the source image's hues. **Black & white** renders white characters on a dark background. In **Solid color**, click the swatch beside the selector to choose a color or enter a hex value.

**Gradient** blends two to six colors from left to right. Click a swatch to preview changes. Cancel restores the previous color. Shuffle rearranges your colors and randomly picks an angled sweep, radial blend, wave or spiral. Each click also varies the angle and transition widths. The pattern stays fixed while you reframe the image or export it. Press Ctrl+Z to step back through up to 32 shuffles. Editing a gradient color or changing the color count clears this history. The solid color and gradient keep their own settings while you switch modes.

**Invert** (Ctrl+I) reverses character brightness in both PNG and plain text. Click again to turn it off. **Reset** keeps your chosen image and resolution, disables inversion and restores the starting settings.

| Setting | Default |
| --- | --- |
| Cell size | 4 × 8 pixels |
| PNG palette | Color |
| Framing | Fill frame |
| Contrast | 80% |
| Brightness | −25% |
| Edge enhancement | 200% |
| Zoom | 100% |

## Build and run

Install a C++17 compiler, GNU Make, pkg-config, Qt 6 Widgets, Concurrent, Qt SVG and DejaVu Sans Mono. On Arch Linux or CachyOS, use the PKGBUILD from this checkout by running `makepkg -si` in `packaging/arch`. To clone, build and test with Git, run

```sh
git clone https://github.com/chelseakastor/ASCIIGun.git
cd ASCIIGun
make -j4
make check
./build/asciigun
```

## Command line

Export works without a graphical session. The default CLI canvas is 2560×1080. The output paths are overwritten. Use `--lang en` or `--lang ru` to override the saved language for one launch.

```sh
asciigun --help
asciigun photo.jpg --invert --txt inverted.txt
asciigun photo.jpg --color '#44ddff,#ff65ad,#ffbc69' --png gradient.png
asciigun photo.jpg --size 3440x1440 --fit --color ice --png wallpaper.png --txt art.txt
```

For `--color`, use `source` (default), `mono`, `gradient`, one quoted `#RRGGBB` value, or two to six comma-separated hex colors. Legacy presets `silver`, `green`, `amber`, `paper` and `ice` are still available on the command line.

## License and artwork

ASCIIGun's code is available under the [MIT License](LICENSE). You can build, modify, distribute and sell copies. Keep the copyright and license notices with copies or substantial portions of the software. Run `asciigun --license` to read the notices.

The [artwork notice](NOTICE) covers the separate illustration by ULUP (@ULUP_MH). To distribute your own build without that illustration, replace `data/default.jpg` with a JPEG you can redistribute, update the notice and run `make clean && make -j4`.
