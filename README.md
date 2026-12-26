# ASCIIGun

Turn an image into ASCII or Unicode Braille art on **Linux and Windows**. Save a full-resolution PNG wallpaper or copy the actual characters as plain text. The Qt 6 editor and command-line converter work offline.

[Download 1.6.0](https://github.com/chelseakastor/ASCIIGun/releases/tag/v1.6.0) · [На русском](docs/ru.md) · [Windows screenshot](docs/windows.png)

![ASCIIGun on Linux with the four-color gradient and the built-in illustration by ULUP](https://raw.githubusercontent.com/chelseakastor/ASCIIGun/v1.6.0/docs/preview.png)

## Download and run

Choose one x86-64 build from [Releases](https://github.com/chelseakastor/ASCIIGun/releases/latest). Run Linux commands from the download directory.

| Platform | File and installation |
| --- | --- |
| Windows x64 | Extract **ASCIIGun-1.6.0-Windows-x64.zip** and open **ASCIIGun.exe**. Keep the DLLs and folders together. Qt is included. |
| Linux AppImage | `chmod +x ASCIIGun-1.6.0-x86_64.AppImage` then `./ASCIIGun-1.6.0-x86_64.AppImage` |
| Debian 12+ / Ubuntu 24.04+ | `sudo apt install ./asciigun_1.6.0-1_amd64.deb` |
| Fedora | `sudo dnf install ./asciigun-1.6.0-1.x86_64.rpm` |
| Arch Linux / CachyOS | `sudo pacman -U ./asciigun-1.6.0-1-x86_64.pkg.tar.zst` |

The AppImage bundles Qt and targets modern Linux desktops with glibc 2.36 or newer. If FUSE is unavailable, run `./ASCIIGun-1.6.0-x86_64.AppImage --appimage-extract-and-run`. The smaller Linux executable without the AppImage extension uses system Qt 6.4+, Qt SVG and DejaVu Sans Mono. Install Qt Image Formats for WebP support.

## What you can do

- Open a file, drop it onto the window or paste an image. Drag to reframe, adjust zoom and compare the result with the original.
- Use **Auto** for the current monitor, choose a preset or enter a custom PNG size from 32×32 to 7680×4320. Auto follows the window across monitors and accounts for display scaling.
- Choose one of five character sizes from 4×8 to 10×20. ASCIIGun compares six regions of each cell with 95 printable ASCII glyphs to match both brightness and shape.
- Adjust contrast, brightness and edges. **Invert** reverses character brightness in both PNG and text.
- Switch between English and Russian. Language and resolution are remembered. **Reset** keeps your image and resolution, restores the starting controls and disables inversion.

## Fonts and Braille

Find the font controls immediately to the left of **Invert**. The default stays **DejaVu Sans Mono Bold**.

- Pick a monospaced family installed on your computer. **Pixel** draws hard-edged glyphs. Changing the typeface can change which ASCII characters best match the image.
- **A+** opens a local TTF or OTF file with printable ASCII glyphs (up to 64 MiB). It stays available in this window. ASCIIGun does not install it or upload it.
- **B** toggles regular and bold text. For an imported face it adds thickness to the file’s own outlines.
- **Braille** converts each cell into a 2×4 dot pattern using error diffusion. **B** changes the dot size. Turn Braille off to restore your font. These are visual patterns, not a transcription of written language.

![The demo rendered using Unicode Braille patterns](https://raw.githubusercontent.com/chelseakastor/ASCIIGun/v1.6.0/docs/braille.png)

## Color and gradients

**Color** samples the source image. **Black & white** draws white characters on a dark background. **Solid color** uses one custom ink. **Gradient** blends two to six colors. Click a swatch to choose a color or paste a hex code. Changes appear immediately and Cancel restores the original swatch.

**Shuffle** keeps your selected colors and varies their order, angle, center and transition widths. Each click picks a different shape from angled, radial, wave and spiral gradients. The pattern stays fixed while you drag or export. Press **Ctrl+Z** to step back through up to 32 shuffles. Editing a gradient color, changing the count or resetting clears this history.

The first launch uses the four-color wave shown above, with pink `#FF65B1`, violet `#9673FF`, cyan `#4CE6FF` and amber `#FFBC69`. It starts in English with Auto resolution, Fill frame, 6×12 cells, 138% contrast, −8% brightness, 200% edge enhancement and 100% zoom. At 2560×1080 this produces 426 columns and 90 lines. For finer detail, try 4×8 cells.

## Shortcuts

| Action | Keys |
| --- | --- |
| Open / paste | Ctrl+O / Ctrl+V |
| Copy characters | Ctrl+C |
| Save PNG / TXT | Ctrl+S / Ctrl+Shift+S |
| Invert / compare original | Ctrl+I / Space |
| View at 100% | Ctrl+1 |
| Undo a gradient shuffle | Ctrl+Z |

PNG preserves color and glyph appearance. TXT and the clipboard contain plain ASCII or Unicode Braille patterns. TXT uses UTF-8. Text does not embed a font. Use a monospace font with line wrapping off.

## Command line

Export works without a desktop session. The default CLI canvas is 2560×1080. Existing output files are overwritten. Replace `asciigun` with `.\ASCIIGun.exe` in Windows PowerShell.

```sh
asciigun photo.jpg --png wallpaper.png --txt art.txt
asciigun photo.jpg --size 3440x1440 --fit --color source --png wide.png
asciigun photo.jpg --color '#44ddff,#ff65ad,#ffbc69' --png gradient.png
asciigun photo.jpg --invert --cell 4 --txt inverted.txt
asciigun photo.jpg --typeface "DejaVu Sans Mono" --regular --png regular.png
asciigun photo.jpg --typeface ./my-font.otf --png custom.png
asciigun photo.jpg --typeface Pixel --png pixel.png
asciigun photo.jpg --braille --txt dots.txt --png dots.png
```

Use `--color gradient` for the default wave, `source` for image colors, `mono` for black and white, one quoted `#RRGGBB` for solid ink or two to six comma-separated colors for a left-to-right gradient. Legacy presets `silver`, `green`, `amber`, `paper` and `ice` remain available. Use `--lang en` or `--lang ru` for one launch.

## Build and run

Linux builds require a C++17 compiler, GNU Make, pkg-config, Qt 6.4+ Widgets and Concurrent, Qt SVG and DejaVu Sans Mono.

```sh
git clone https://github.com/chelseakastor/ASCIIGun.git
cd ASCIIGun
make -j4
make check
./build/asciigun
```

See the [Windows build instructions](packaging/windows/README.md), [Linux packaging scripts](packaging/linux) and [Arch PKGBUILD](packaging/arch/PKGBUILD). On Arch or CachyOS run `makepkg -si` from `packaging/arch`.

## License and artwork

The original code is [MIT licensed](LICENSE). Keep the copyright and license notices with copies. The bundled illustration and its appearance in screenshots are credited to ULUP (@ULUP_MH) and covered separately by the [artwork notice](NOTICE). To build with your own artwork, replace `data/default.jpg`, update the notice and rebuild. See the [font license](data/DejaVu-LICENSE.txt) and [Windows dependency notices](packaging/windows/THIRD-PARTY.txt).
