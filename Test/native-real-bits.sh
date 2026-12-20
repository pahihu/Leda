#!/bin/sh
set -eu
width=$1
shift
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-real-bits.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
cat > "$dir/literal.led" <<'LEDA'
include "std.led";
begin
    print(1.7); print("\n");
    print(3.1); print("\n");
    print(4.3); print("\n");
    print(0.1); print("\n");
end;
LEDA
"$@" -C "$dir/literal.c" "$dir/literal.led"
case "$width" in
    4) words="3fd9999a 40466666 4089999a 3dcccccd" ;;
    8) words="3ffb333333333333 4008cccccccccccd 4011333333333333 3fb999999999999a" ;;
    *) echo "unexpected Leda word width: $width" >&2; exit 1 ;;
esac
for word in $words; do
    grep -Fq "native_real_bits((LedaUInt)0x${word}ULL)" "$dir/literal.c" ||
        { echo "incorrect emitted real payload: $word" >&2; exit 1; }
done
if grep -Fq 'native_real(' "$dir/literal.c"; then
    echo "generated C contains a floating-literal call" >&2
    exit 1
fi
echo "Native $width-byte real literal payloads: PASS"
