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
. ../../graphics_sources.sh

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
