#!/bin/sh
# usage: setver.sh file.cia <title version u16>   (version = major<<10 | minor<<4 | micro)
# Writes the title version into the CIA's TMD and ticket, for makerom builds that ignore -ver.
f=$1; v=$2
[ -f "$f" ] || { echo "setver: no such file $f"; exit 1; }
u32() { od -An -t u4 -j "$1" -N 4 "$f" | tr -d ' '; }
al() { echo $(( ($1 + 63) / 64 * 64 )); }
hs=$(u32 0); cc=$(u32 8); tk=$(u32 12)
tik=$(( $(al $hs) + $(al $cc) ))
tmd=$(( tik + $(al $tk) ))
sig=$(od -An -t x1 -j "$tmd" -N 4 "$f" | tr -d ' ')
[ "$sig" = "00010004" ] || { echo "setver: unexpected TMD signature type $sig"; exit 1; }
put() { printf "\\$(printf '%03o' $((v >> 8)))\\$(printf '%03o' $((v & 255)))" | dd of="$f" bs=1 seek="$1" conv=notrunc 2>/dev/null; }
put $((tmd + 320 + 156))
put $((tik + 320 + 166))
echo "setver: CIA title version set to $v"
