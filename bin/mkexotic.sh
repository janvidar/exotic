#!/bin/sh
#
# Builds the exotic generator from src/skel_exotic.in by substituting the
# version and inlining autotest.h / autotest.c for --standalone support.
#
# The payload is inserted into single-quoted Perl heredocs, so no escaping is
# involved and the C sources pass through verbatim.
#
# SPDX-License-Identifier: MIT

set -eu

if [ $# -ne 5 ]; then
	echo "Usage: $0 <template> <version> <autotest.h> <autotest.c> <output>" >&2
	exit 2
fi

TEMPLATE=$1
VERSION=$2
HEADER=$3
SOURCE=$4
OUTPUT=$5

for f in "$TEMPLATE" "$HEADER" "$SOURCE"; do
	[ -r "$f" ] || { echo "$0: cannot read $f" >&2; exit 1; }
done

awk -v ver="$VERSION" -v hfile="$HEADER" -v cfile="$SOURCE" '
	/@EXOTIC_AUTOTEST_H@/ { while ((getline line < hfile) > 0) print line; next }
	/@EXOTIC_AUTOTEST_C@/ { while ((getline line < cfile) > 0) print line; next }
	{ gsub(/@EXOTIC_VERSION@/, ver); print }
' "$TEMPLATE" > "$OUTPUT.tmp$$"

mv "$OUTPUT.tmp$$" "$OUTPUT"
chmod 755 "$OUTPUT"
