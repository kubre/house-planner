set -eu
build=$PWD/build/web-tools/graphics
prefix=$build/install
mkdir -p build/android/downloads "$prefix/lib/pkgconfig"
cd build/android
root=$PWD
. ../../graphics_sources.sh

embuilder build zlib
sysroot=$(em-config CACHE)/sysroot
cat > "$build/target.ini" <<EOF
[binaries]
c = 'emcc'
cpp = 'em++'
ar = 'emar'
strip = 'emstrip'
pkg-config = 'pkg-config'
[properties]
pkg_config_libdir = '$prefix/lib/pkgconfig'
needs_exe_wrapper = true
[host_machine]
system = 'emscripten'
cpu_family = 'wasm32'
cpu = 'wasm32'
endian = 'little'
EOF
cat > "$prefix/lib/pkgconfig/zlib.pc" <<EOF
Name: zlib
Description: Emscripten compression library
Version: 1.3.1
Libs: -lz
EOF
build_library() {
    source=$1
    shift
    emcmake cmake -S "$source" -B "$build/$source" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$prefix" -DBUILD_SHARED_LIBS=OFF -DZLIB_INCLUDE_DIR="$sysroot/include" \
        -DZLIB_LIBRARY="$sysroot/lib/wasm32-emscripten/libz.a" "$@"
    cmake --build "$build/$source" --parallel 6
    cmake --install "$build/$source"
}
configure_library() {
    source=$1
    shift
    meson setup "$build/$source" "$source" --cross-file "$build/target.ini" --buildtype=release --prefix="$prefix" \
        --libdir=lib --default-library=static --wrap-mode=nofallback -Dtests=disabled "$@"
    if [[ "$source" == cairo-* ]]; then
        ninja -C "$build/$source" -j6 src/libcairo.a
        mkdir -p "$prefix/include/cairo"
        cp "$source"/src/{cairo,cairo-pdf,cairo-ft,cairo-version,cairo-deprecated}.h "$build/$source/src/cairo-features.h" "$prefix/include/cairo/"
        cp "$build/$source/src/libcairo.a" "$prefix/lib/"
    else
        ninja -C "$build/$source" -j6 install
    fi
}
build_library libpng-1.6.54 -DPNG_SHARED=OFF -DPNG_TESTS=OFF -DPNG_TOOLS=OFF
build_library freetype-2.14.1 -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON
configure_library pixman-0.46.4 -Ddemos=disabled -Dgtk=disabled -Dlibpng=disabled
configure_library cairo-1.18.4 -Dauto_features=disabled -Dfreetype=enabled -Dpng=enabled -Dzlib=enabled
