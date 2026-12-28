set -eu
cd "$(dirname "$0")"
tools=${NDK:?}/shader-tools/linux-x86_64
output=$(mktemp -d)
trap 'rm -rf "$output"' EXIT
for source in rays.comp film.comp corners.vert coverage.frag; do
    name=${source%.*}
    "$tools/glslc" --target-env=vulkan1.2 -O "$source" -o "$output/$name.raw"
    "$tools/spirv-opt" -O --scalar-block-layout --strip-debug "$output/$name.raw" -o "$output/$name.spv"
    "$tools/spirv-val" --target-env vulkan1.2 --scalar-block-layout "$output/$name.spv"
done
cd ..
mkdir "$output/vulkan"
cp pack.blood "$output/vulkan"
echo 'Package { name: "vulkan" }' > "$output/vulkan/package.blood"
echo 'Workspace { members: ["vulkan"] }' > "$output/workspace.blood"
(cd "$output" && blood build vulkan.pack.main -o pack)
"$output/pack" "$output/rays.spv" "$output/film.spv" "$output/corners.spv" "$output/coverage.spv" modules.blood
