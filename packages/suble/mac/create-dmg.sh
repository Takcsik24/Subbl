#!/bin/sh
# Puts Suble.app on a disk image beside a link to Applications, as Aegisub's tools/osx-dmg.sh does,
# giving <build>/Suble-<version>.dmg. Aegisub's image also carries a background and a window layout made
# by hand for Aegisub.app (packages/osx_dmg/DS_Store); Suble's is the plain one until it has its own.
#
#   meson compile -C build suble-osx-dmg
#
# or directly: create-dmg.sh <source folder> <build folder>
set -e

SRC_DIR="${1}"
BUILD_DIR="${2}"
APP="${BUILD_DIR}/Suble.app"

if ! test -d "${APP}"; then
  echo "\"${APP}\" does not exist, please run 'meson compile suble-osx-bundle'" >&2
  exit 1
fi

VERSION="$(sed -n 's/^#define BUILD_GIT_VERSION_STRING "\(.*\)"$/\1/p' "${BUILD_DIR}/git_version.h")"
NAME="Suble-${VERSION}"
DMG_TMP_DIR="${BUILD_DIR}/suble_temp_dmg"
DMG_PATH="${BUILD_DIR}/${NAME}.dmg"

echo "---- Removing old \"${DMG_TMP_DIR}\", \"${DMG_PATH}\" ----"
rm -rf "${DMG_TMP_DIR}" "${DMG_PATH}"
mkdir "${DMG_TMP_DIR}"

echo "---- Copying Suble.app into ${DMG_TMP_DIR}/ ----"
cp -R "${APP}" "${DMG_TMP_DIR}"
ln -s /Applications "${DMG_TMP_DIR}/Applications"

echo "---- Creating image ----"
# hdiutil can fail now and then on CI runners, which Aegisub's CI meets by trying again
tries=0
until /usr/bin/hdiutil create -srcfolder "${DMG_TMP_DIR}" -volname "Suble" -fs HFS+ \
        -format UDBZ "${DMG_PATH}"; do
  tries=$((tries + 1))
  if [ "${tries}" -ge 5 ]; then
    echo "hdiutil failed ${tries} times" >&2
    exit 1
  fi
  sleep 3
done

rm -rf "${DMG_TMP_DIR}"

echo "---- Verifying image ----"
/usr/bin/hdiutil verify "${DMG_PATH}"
echo "Done creating \"${DMG_PATH}\""
