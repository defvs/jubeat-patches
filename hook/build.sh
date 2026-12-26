#!/bin/sh
# build jbtiming.dll (XP-compatible, kernel32 only)
cd "$(dirname "$0")"
exec i686-w64-mingw32-gcc -O2 -Wall -Wextra -shared -o jbtiming.dll jbtiming.c -nostdlib -lkernel32 -e _DllMain@12 \
  -mno-sse -mfpmath=387 -fno-stack-protector -fno-builtin -s \
  -Wl,--major-os-version,5,--minor-os-version,1,--major-subsystem-version,5,--minor-subsystem-version,1
