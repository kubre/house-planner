set -eu
program=${1:?usage: linux/package.sh PROGRAM ICON OUTPUT_FOLDER}
icon=$2
version=$(sed -n 's/.*CFBundleShortVersionString<\/key><string>\(.*\)<\/string>.*/\1/p' Info.plist)
mkdir -p "$3"
output=$(cd "$3" && pwd)
work=$(mktemp -d "$output/work.XXXXXX")
tree="$work/tree"
install -D -m 755 "$program" "$tree/usr/bin/house-planner"
install -D -m 644 "$icon" "$tree/usr/share/icons/hicolor/256x256/apps/in.kubre.houseplanner.png"
install -D -m 644 assets/textures.pack "$tree/usr/share/house-planner/textures.pack"
install -D -m 644 assets/models.pack "$tree/usr/share/house-planner/models.pack"
mkdir -p "$tree/usr/share/applications" "$work/control"
printf '%s\n' '[Desktop Entry]' 'Type=Application' 'Name=House Planner Sim' 'Comment=Plan a house and walk through it' \
    'Exec=house-planner' 'Icon=in.kubre.houseplanner' 'StartupWMClass=in.kubre.houseplanner' \
    'Categories=Graphics;3DGraphics;Engineering;' > "$tree/usr/share/applications/in.kubre.houseplanner.desktop"
chmod 644 "$tree/usr/share/applications/in.kubre.houseplanner.desktop"
rpmbuild --quiet -bb --define "_topdir $work/rpm" --define "_rpmdir $work" --define "_build_id_links none" --define "_buildhost localhost" \
    --define "__os_install_post %{nil}" --define "tree $tree" --define "version $version" linux/house-planner.spec
mv "$work"/x86_64/*.rpm "$output/house-planner-$version.x86_64.rpm"
printf '%s\n' 'Package: house-planner' "Version: $version" 'Architecture: amd64' 'Maintainer: House Planner Sim' \
    "Installed-Size: $(du -sk "$tree" | cut -f1)" 'Depends: libc6 (>= 2.34)' 'Recommends: libvulkan1' 'Section: graphics' 'Priority: optional' \
    'Description: Plan a house, check it against local rules and walk through it' > "$work/control/control"
echo 2.0 > "$work/debian-binary"
tar --owner=0 --group=0 --numeric-owner -C "$work/control" -cJf "$work/control.tar.xz" ./control
tar --owner=0 --group=0 --numeric-owner -C "$tree" -cJf "$work/data.tar.xz" ./usr
rm -f "$output/house-planner_${version}_amd64.deb"
(cd "$work" && ar rc "$output/house-planner_${version}_amd64.deb" debian-binary control.tar.xz data.tar.xz)
rm -r "$work"
