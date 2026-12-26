# Linux x86-64 packages

Use Debian 12 amd64 with build-essential, pkg-config, qt6-base-dev, qt6-svg-dev, qt6-qpa-plugins, qt6-wayland, qt6-translations-l10n, qt6-image-formats-plugins, fonts-dejavu-core, rpm and squashfs-tools installed. From the project root run

```sh
make -j4
make check
packaging/linux/packages.sh
```

The DEB, Fedora RPM and stripped executable go into `build/packages`. For an AppImage, pass a verified x86-64 [Type 2 runtime](https://github.com/AppImage/type2-runtime) to `packaging/linux/appimage.sh /path/to/runtime-x86_64`. The script pins the release runtime by SHA-256. Review and update that digest when upgrading the runtime.

Arch Linux users can build the native package with `makepkg -si` in `packaging/arch`.
