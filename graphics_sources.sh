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
