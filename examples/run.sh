#!/bin/sh
# Dump every example with leaflitter. Run make in the directory above first.
# For another compiler: CC=gcc-14 sh run.sh
set -eu
cd "$(dirname "$0")"

for src in *.c; do
	dump="${src%.c}.dump"

	"${CC:-gcc}" -std=gnu17 -fsyntax-only \
		-fplugin=../leaflitter.so \
		-fplugin-arg-leaflitter-trace \
		-fplugin-arg-leaflitter-resolve=all \
		-fplugin-arg-leaflitter-mark=func \
		-fplugin-arg-leaflitter-output="$dump" \
		"$src"

	echo "$dump"
done
