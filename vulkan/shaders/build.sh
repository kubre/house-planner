set -eu
cd "$(dirname "$0")"
tools=${NDK:?}/shader-tools/linux-x86_64
output=$(mktemp -d)
trap 'rm -rf "$output"' EXIT
for name in rays film; do
    "$tools/glslc" --target-env=vulkan1.2 -O0 "$name.comp" -o "$output/$name.raw"
    "$tools/spirv-opt" --scalar-block-layout --strip-debug --eliminate-dead-functions --private-to-local --scalar-replacement=100 \
        --eliminate-local-single-block --eliminate-local-single-store --ssa-rewrite --eliminate-dead-code-aggressive --combine-access-chains \
        --local-redundancy-elimination --redundancy-elimination --simplify-instructions --eliminate-dead-code-aggressive --merge-blocks \
        --cfg-cleanup --compact-ids "$output/$name.raw" -o "$output/$name.spv"
    "$tools/spirv-val" --target-env vulkan1.2 --scalar-block-layout "$output/$name.spv"
done
cd ..
mkdir "$output/vulkan"
cp pack.blood "$output/vulkan"
echo 'Package { name: "vulkan" }' > "$output/vulkan/package.blood"
echo 'Workspace { members: ["vulkan"] }' > "$output/workspace.blood"
(cd "$output" && blood build vulkan.pack.main -o pack)
"$output/pack" "$output/rays.spv" "$output/film.spv" modules.blood
