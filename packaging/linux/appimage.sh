#!/bin/bash
# Build on Debian 12 after packages.sh with the type2-runtime x86_64 binary.
set -euo pipefail
runtime=$(realpath "$1")
echo "617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46  $runtime" | sha256sum -c
cd "$(dirname "$0")/../.."
out="$PWD/build/packages/ASCIIGun-1.5.0-x86_64.AppImage"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
app="$tmp/AppDir"
make install DESTDIR="$app"
strip "$app/usr/bin/asciigun"
cp data/asciigun.{desktop,svg} "$app/"
ln -s asciigun.svg "$app/.DirIcon"
cat > "$app/AppRun" <<'RUN'
#!/bin/sh
set -e
base=$(dirname "$(readlink -f "$0")")/usr
export LD_LIBRARY_PATH="$base/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$base/plugins"
unset QT_QPA_PLATFORM_PLUGIN_PATH QT_STYLE_OVERRIDE QT_QPA_PLATFORMTHEME
exec "$base/bin/asciigun" "$@"
RUN
chmod +x "$app/AppRun"
cd "$app/usr"
mkdir lib plugins translations
printf '[Paths]\nPrefix=..\nPlugins=plugins\nTranslations=translations\n' >bin/qt.conf
cp /usr/share/qt6/translations/qtbase_ru.qm translations/
plugins=/usr/lib/x86_64-linux-gnu/qt6/plugins
cp -r "$plugins"/{wayland-decoration-client,wayland-shell-integration,iconengines} plugins/
mkdir plugins/{platforms,imageformats}
cp "$plugins"/platforms/libq{offscreen,xcb,wayland-generic}.so plugins/platforms/
cp "$plugins"/imageformats/libq{jpeg,gif,svg,webp,ico}.so plugins/imageformats/
# Keep system GL, glibc, display drivers and font stack on the host.
ldd bin/asciigun plugins/*/*.so | awk '/=> \//{print $3}' | sort -u > "$tmp/deps"
echo qt6-translations-l10n > "$tmp/packages"
while read -r path; do
  case "${path##*/}" in
    libQt6*|libicu*|libdouble-conversion*|libb2.*|libmd4c.*|libpcre2-16*|libjpeg.*|libwebp*|libxcb-*|libxkbcommon-x11*|libX11-xcb*|libSM.*|libICE.*|libgomp.*)
      cp -L "$path" lib/
      dpkg-query -S "$path" 2>/dev/null | cut -d: -f1 >> "$tmp/packages" || dpkg-query -S "/usr$path" | cut -d: -f1 >> "$tmp/packages"
      ;;
  esac
done < "$tmp/deps"
notices=share/licenses/third-party
mkdir -p "$notices"
cp /usr/share/common-licenses/{GPL-2,GPL-3,LGPL-2.1,LGPL-3,Apache-2.0} "$notices"
sort -u "$tmp/packages" | while read -r pkg; do
  cp -L "/usr/share/doc/$pkg/copyright" "$notices/$pkg.txt"
  dpkg-query -W -f='https://sources.debian.org/src/${source:Package}/${source:Version}/\n' "$pkg"
done | sort -u > "$notices/SOURCES"
echo 'AppImage Type 2 runtime https://github.com/AppImage/type2-runtime' >> "$notices/SOURCES"
echo 'Qt is dynamically linked under LGPLv3. To replace libraries, use --appimage-extract, replace them in squashfs-root/usr/lib and run squashfs-root/AppRun.' > "$notices/README"
mksquashfs "$app" "$out" -offset "$(stat -c%s "$runtime")" -noappend -comp zstd -Xcompression-level 16 -processors 4 -all-root -no-progress
dd if="$runtime" of="$out" conv=notrunc status=none
chmod +x "$out"
