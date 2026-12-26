Name: asciigun
Version: %{appversion}
Release: 1
Summary: Offline image to ASCII converter
License: MIT AND LicenseRef-ULUP-Artwork
URL: https://github.com/chelseakastor/ASCIIGun
Requires: qt6-qtbase-gui >= 6.4, qt6-qtsvg, dejavu-sans-mono-fonts
Recommends: qt6-qtimageformats, qt6-qtwayland, qt6-qttranslations

%description
Create ASCII text and PNG wallpapers using source colors, monochrome,
solid ink or customizable gradients.

%install
mkdir -p %{buildroot}
cp -a %{stage}/usr %{buildroot}/

%files
/usr/bin/asciigun
/usr/share/applications/asciigun.desktop
/usr/share/icons/hicolor/scalable/apps/asciigun.svg
/usr/share/licenses/asciigun
/usr/share/doc/asciigun
