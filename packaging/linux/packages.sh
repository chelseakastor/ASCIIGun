#!/bin/bash
# Run in a clean Debian 12 build environment after make check.
set -euo pipefail
cd "$(dirname "$0")/../.."
version=1.5.0
out="$PWD/build/packages"
mkdir -p "$out"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
make install DESTDIR="$stage"
strip "$stage/usr/bin/asciigun"
cp "$stage/usr/bin/asciigun" "$out/ASCIIGun-$version-x86_64"
mkdir -p "$stage/DEBIAN"
cat > "$stage/DEBIAN/control" <<CONTROL
Package: asciigun
Version: $version-1
Architecture: amd64
Section: graphics
Priority: optional
Maintainer: chelseakastor <chelseakastor@users.noreply.github.com>
Homepage: https://github.com/chelseakastor/ASCIIGun
Depends: libc6 (>= 2.34), libstdc++6 (>= 11), libgcc-s1, libqt6core6t64 (>= 6.4) | libqt6core6 (>= 6.4), libqt6gui6t64 | libqt6gui6, libqt6widgets6t64 | libqt6widgets6, libqt6svg6, qt6-qpa-plugins, fonts-dejavu-core
Recommends: qt6-wayland, qt6-translations-l10n, qt6-image-formats-plugins
Description: Offline image to ASCII converter
 Create plain text and PNG wallpapers using source colors, monochrome,
 solid ink or customizable gradients.
CONTROL
install -Dm644 LICENSE "$stage/usr/share/doc/asciigun/copyright"
cat NOTICE >> "$stage/usr/share/doc/asciigun/copyright"
dpkg-deb --root-owner-group --build "$stage" "$out/asciigun_${version}-1_amd64.deb"

# Generate RPM soname requirements from the same tested executable.
mkdir -p "$stage/rpm"/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS}
rpmbuild -bb --define "_topdir $stage/rpm" --define "stage $stage" \
  --define "appversion $version" --define "_buildhost reproducible" packaging/linux/asciigun.spec
cp "$stage"/rpm/RPMS/x86_64/*.rpm "$out"
