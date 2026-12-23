#!/bin/sh
here=$(dirname "$(readlink -f "$0")")
case "$*" in
    *apple-macosx*) exec "$CLANG" -isysroot "$here/sdk" -L"$ZIG_LIB/libc/darwin" "$@" ;;
esac
exec "$CLANG" "$@"
