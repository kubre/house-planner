set -eu
cd "$(dirname "$0")"
version=$(sed -n 's/.*CFBundleShortVersionString<\/key><string>\(.*\)<\/string>.*/\1/p' Info.plist)
output=build/release
rm -rf build/release
mkdir -p "$output"
cp "build/linux/house-planner-$version.x86_64.rpm" "build/linux/house-planner_${version}_amd64.deb" "$output/"
cp build/android/HousePlannerSim.apk "$output/HousePlannerSim-$version.apk"
zip -q -j -9 "$output/HousePlannerSim-$version-windows.zip" build/windows/HousePlannerSim.exe
zip -q -9 "$output/HousePlannerSim-$version-windows.zip" assets/textures.pack assets/models.pack
seal=$(ssh mac 'mktemp -d /tmp/house-planner.XXXXXX')
rsync -rltpc "build/House Planner Sim.app" "mac:$seal/"
ssh mac "cd '$seal' && codesign --force --sign - 'House Planner Sim.app' && codesign --verify --deep --strict 'House Planner Sim.app'"
rsync -rltpc "mac:$seal/House Planner Sim.app" build/
ssh mac "rm -r '$seal'"
(cd build && zip -q -r -y -9 "release/HousePlannerSim-$version-mac.zip" "House Planner Sim.app")
cd "$output"
sha256sum -- * > SHA256SUMS
gpg --homedir ../../signing/gnupg --batch --armor --export "House Planner" > HousePlannerSim.asc
gpg --homedir ../../signing/gnupg --batch --armor --detach-sign SHA256SUMS
