set -eu
cd "$(dirname "$0")"
version=$(sed -n 's/.*CFBundleShortVersionString<\/key><string>\(.*\)<\/string>.*/\1/p' Info.plist)
output=build/release
rm -rf build/release
mkdir -p "$output"
cp "build/linux/house-planner-$version.x86_64.rpm" "build/linux/house-planner_${version}_amd64.deb" "$output/"
cp build/android/HousePlanner.apk "$output/HousePlanner-$version.apk"
zip -q -j -9 "$output/HousePlanner-$version-windows.zip" build/windows/HousePlanner.exe
seal=$(ssh mac 'mktemp -d /tmp/house-planner.XXXXXX')
rsync -rltpc "build/House Planner.app" "mac:$seal/"
ssh mac "cd '$seal' && codesign --force --sign - 'House Planner.app' && codesign --verify --deep --strict 'House Planner.app'"
rsync -rltpc "mac:$seal/House Planner.app" build/
ssh mac "rm -r '$seal'"
(cd build && zip -q -r -y -9 "release/HousePlanner-$version-mac.zip" "House Planner.app")
cd "$output"
sha256sum -- * > SHA256SUMS
gpg --homedir ../../signing/gnupg --batch --armor --export "House Planner" > HousePlanner.asc
gpg --homedir ../../signing/gnupg --batch --armor --detach-sign SHA256SUMS
