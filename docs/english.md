# ASCIIGun

ASCIIGun is an offline image-to-ASCII converter for Linux built with Qt 6 and C++17.

![ASCIIGun in English](english.png)

## Getting started

Select **EN** in the top toolbar. Drop an image into the window, open a file with Ctrl+O or paste an image with Ctrl+V. Drag to reposition the image. Press Space to compare the original with the rendered artwork. At 100% zoom, dragging pans the preview.

**PNG resolution** starts in **Auto** mode. It follows the monitor that displays the window and accounts for display scaling. Select **Custom resolution…** to enter a width and height in pixels, from 32×32 to 7680×4320. Select that entry again to edit the dimensions. The app remembers your language and resolution.

Use **Copy** or Ctrl+C to copy plain ASCII. Save a PNG with Ctrl+S or a TXT file with Ctrl+Shift+S. View text with a monospace font and line wrapping turned off. The output grid depends on the cell size. For example, 2560×1080 at 5×10 pixels gives 512 columns and 108 lines.

## Build and run

Install a C++17 compiler, GNU Make, pkg-config, Qt 6 Widgets, Concurrent, Qt SVG and DejaVu Sans Mono. On Arch Linux or CachyOS, use the PKGBUILD from this checkout by running `makepkg -si` in `packaging/arch`. For a local build from the repository root, run

```sh
make -j4
make check
./build/asciigun --lang en
```

## Command line

Export works without a graphical session. The default CLI canvas is 2560×1080. The output paths are overwritten. Use `--lang en` or `--lang ru` to override the saved language for one launch.

```sh
asciigun --lang en --help
asciigun photo.jpg --size 3440x1440 --fit --color ice --png wallpaper.png --txt art.txt
```
