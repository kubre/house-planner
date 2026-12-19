set -eu
abi=$1
ndk=${ANDROID_NDK_HOME:-$HOME/.local/opt/android-sdk/ndk/29.0.14206865}
tools=$ndk/toolchains/llvm/prebuilt/linux-x86_64
case $abi in
    arm64-v8a) architecture=aarch64 ;;
    x86_64) architecture=x86_64 ;;
    *) exit 2 ;;
esac
mkdir -p build/android/downloads
cd build/android
root=$PWD
build=$root/$abi
prefix=$build/install
if [ ! -x "$root/tools/bin/meson" ] && ! command -v meson >/dev/null; then
    UV_CACHE_DIR=$root/uv-cache uv pip install --target "$root/tools" meson==1.9.1
fi
export PYTHONPATH="$root/tools"
export PATH="$root/tools/bin:$PATH"

fetch_source() {
    directory=$1
    archive=$2
    url=$3
    checksum=$4
    if [ ! -f "downloads/$archive" ]; then
        curl -fLsS --retry 2 "$url" -o "downloads/$archive.part"
        mv "downloads/$archive.part" "downloads/$archive"
    fi
    echo "$checksum  downloads/$archive" | sha256sum --check -
    if [ ! -d "$directory" ]; then tar xf "downloads/$archive"; fi
}

fetch_source cairo-1.18.4 cairo-1.18.4.tar.xz https://cairographics.org/releases/cairo-1.18.4.tar.xz 445ed8208a6e4823de1226a74ca319d3600e83f6369f99b14265006599c32ccb
fetch_source pixman-0.46.4 pixman-0.46.4.tar.gz https://cairographics.org/releases/pixman-0.46.4.tar.gz d09c44ebc3bd5bee7021c79f922fe8fb2fb57f7320f55e97ff9914d2346a591c
fetch_source libpng-1.6.54 libpng-1.6.54.tar.gz https://github.com/pnggroup/libpng/archive/refs/tags/v1.6.54.tar.gz ba7efce137409079989df4667706c339bebfbb10e9f413474718012a13c8cd4c
fetch_source freetype-2.14.1 freetype-2.14.1.tar.xz https://download.savannah.gnu.org/releases/freetype/freetype-2.14.1.tar.xz 32427e8c471ac095853212a37aef816c60b42052d4d9e48230bab3bdf2936ccc

mkdir -p "$prefix/lib/pkgconfig"
cat > "$build/target.ini" <<EOF
[binaries]
c = '$tools/bin/$architecture-linux-android26-clang'
cpp = '$tools/bin/$architecture-linux-android26-clang++'
ar = '$tools/bin/llvm-ar'
strip = '$tools/bin/llvm-strip'
pkg-config = 'pkg-config'
[properties]
pkg_config_libdir = '$prefix/lib/pkgconfig'
needs_exe_wrapper = true
[host_machine]
system = 'android'
cpu_family = '$architecture'
cpu = '$architecture'
endian = 'little'
EOF
cat > "$prefix/lib/pkgconfig/zlib.pc" <<EOF
Name: zlib
Description: Android system compression library
Version: 1.2.11
Libs: -lz
EOF
build_library() {
    source=$1
    shift
    cmake -S "$source" -B "$build/$source" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" \
        -DANDROID_ABI="$abi" -DANDROID_PLATFORM=26 -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" \
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DBUILD_SHARED_LIBS=OFF "$@"
    cmake --build "$build/$source" --parallel 6
    cmake --install "$build/$source"
}
configure_library() {
    source=$1
    shift
    meson setup "$build/$source" "$source" --cross-file "$build/target.ini" --buildtype=release --prefix="$prefix" \
        --libdir=lib --default-library=static --wrap-mode=nofallback -Dtests=disabled "$@"
    ninja -C "$build/$source" -j6 install
}
build_library libpng-1.6.54 -DPNG_SHARED=OFF -DPNG_TESTS=OFF -DPNG_TOOLS=OFF
build_library freetype-2.14.1 -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON
configure_library pixman-0.46.4 -Ddemos=disabled -Dgtk=disabled -Dlibpng=disabled
configure_library cairo-1.18.4 -Dauto_features=disabled -Dfreetype=enabled -Dpng=enabled -Dzlib=enabled
