#!/bin/bash
set -eu
case "$1" in
    @*) ;;
    *) exec "$CLANG" "$@" ;;
esac
out=build/windows-link
llvm=$(dirname "$CLANG")
printf '%s\n' 'LIBRARY api-ms-win-core-synch-l1-2-0.dll' EXPORTS WaitOnAddress WakeByAddressAll WakeByAddressSingle > "$out/synchronization.def"
"$llvm/llvm-dlltool" -m i386:x86-64 -d "$out/synchronization.def" -l "$out/synchronization.lib"
printf '%s\n' '.globl _fltused' '.set _fltused, 0' > "$out/float.s"
"$llvm/llvm-rc" /no-preprocess /fo "$out/application.res" window/windows/application.rc
printf "%s\n" "LIBRARY unused.dll" EXPORTS munmap memfd_create mmap geteuid sendmsg recvmsg poll object_getInstanceVariable > "$out/unused.def"
"$llvm/llvm-dlltool" -m i386:x86-64 -d "$out/unused.def" -l "$out/unused.lib"
sed '/blood-embed\.res/d' "${1#@}" > "$out/application.rsp"
zig cc -target x86_64-windows-gnu -O2 -s -Wl,--gc-sections -Wl,--subsystem,windows -Wl,--stack,8388608 \
    "@$out/application.rsp" "$out/unused.lib" "$out/float.s" "$out/synchronization.lib" "$out/application.res" \
    -lbcrypt -lws2_32 -luser32 -lgdi32 -lshell32 -lcomdlg32 -ldwmapi -ladvapi32 -lwinmm -lole32 -o "$3"
if "$llvm/llvm-objdump" -p "$3" | grep -qi 'DLL Name: unused.dll'; then
    exit 1
fi
