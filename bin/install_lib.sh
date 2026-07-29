#!/bin/sh
#
# Installs a versioned shared library together with its development and soname
# symlinks.
#
# SPDX-License-Identifier: MIT

set -eu

if [ $# -lt 4 ]; then
	echo "Usage: ./install_lib.sh [lib] [version] [soversion] [target_dir]"
	exit 2
fi

LIBRARY=$1
VERSION=$2
SOVERSION=$3
TARGET=$4/lib

mkdir -p "${TARGET}"
cp "${LIBRARY}" "${TARGET}/${LIBRARY}.${VERSION}"

# ${LIBRARY}.${SOVERSION} is what DT_NEEDED records; ${LIBRARY} is the
# development symlink the linker resolves -l against.
ln -sf "${LIBRARY}.${VERSION}" "${TARGET}/${LIBRARY}.${SOVERSION}"
ln -sf "${LIBRARY}.${SOVERSION}" "${TARGET}/${LIBRARY}"
