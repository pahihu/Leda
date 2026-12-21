#!/bin/sh
# Check the specialized constructor maps, direct stores and guarded reads.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-fields.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
"$@" -m 1000 -C "$dir/program.c" native-fields.led
grep -Eq 'NativeFieldLayout field_layout[0-9]+ = \{5,2,' "$dir/program.c"
grep -Eq 'NativeFieldLayout field_layout[0-9]+ = \{6,3,' "$dir/program.c"
grep -Eq 'NativeFieldLayout field_layout[0-9]+ = \{4,1,' "$dir/program.c"
grep -Eq 'native_field_instance\(e[0-9]+,&field_layout[0-9]+,\(NativeNumberExpr const\[\]\)\{a[0-9]+,' "$dir/program.c"
grep -Eq 'native_field_assign\(e[0-9]+,2,a[0-9]+,"x"\)' "$dir/program.c"
grep -Eq 'native_field_assign\(e[0-9]+,3,a[0-9]+,"y"\)' "$dir/program.c"
grep -Eq 'native_field_peek\(e[0-9]+,2,"x",NATIVE_INTEGER,[0-9]+,&c[0-9]+\)' "$dir/program.c"
grep -Eq 'native_field_peek\(e[0-9]+,3,"y",NATIVE_REAL,[0-9]+,&c[0-9]+\)' "$dir/program.c"
grep -Eq 'native_fast_offset\(e[0-9]+\(\),2,"x"\)' "$dir/program.c"
echo "Native numeric field constructors, stores and reads: PASS"
