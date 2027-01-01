#!/bin/sh
# Compile a source with the same options as lc, then link and run it.
# All compiler diagnostics go to stderr; stdout is the program output.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/leda-native.XXXXXXXX")
trap 'rm -rf "$dir"' EXIT HUP INT TERM
${LEDA_RUNNER:-} "${LEDA_LC:?}" -I../Lib -C "$dir/program.c" "$@" >&2
# CC, flags and linker flags deliberately undergo shell word splitting,
# just like in the Makefile (e.g. CC='clang -std=c99').
${LEDA_CC:-cc} -std=c99 ${LEDA_CFLAGS:-} -I../Src "$dir/program.c" \
    "${LEDA_RUNTIME:?}" ${LEDA_LDFLAGS:-} -o "$dir/program${LEDA_EXE:-}"
${LEDA_RUNNER:-} "$dir/program${LEDA_EXE:-}"
