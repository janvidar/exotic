#!/bin/sh

if [ $# -lt 3 ]; then
	echo "Usage: ./install_lib.sh [lib] [version] [target_dir]"
	exit
fi

TARGET=$3/lib
VERSION=$2
LIBRARY=$1
SUBVERSION=`echo ${VERSION} | tr "." " " | cut -f 1 -d " "`

cp ${LIBRARY} ${TARGET}/${LIBRARY}.${VERSION}
cd ${TARGET}
ln -sf ${LIBRARY}.${VERSION} ${LIBRARY}
ln -sf ${LIBRARY}.${VERSION} ${LIBRARY}.${SUBVERSION}

