#!/bin/sh
# Puts Subbl.app together in the build folder, as Aegisub's tools/osx-bundle.sh puts Aegisub.app together:
# the program in Contents/MacOS, its data in Contents/SharedSupport (the app's ?data, as Aegisub's), the
# icon and Info.plist in place. Qt and the other libraries go into the bundle with Qt's macdeployqt, the
# macOS counterpart of the windeployqt that puts the Windows copy together. The bundle is signed with
# SUBBL_BUNDLE_SIGNATURE, '-' (ad hoc) unless given, as Aegisub's CI signs its own.
#
#   meson compile -C build subbl-osx-bundle
#
# or directly: create-bundle.sh <source folder> <build folder> [macOS deployment target]
set -e

SRC_DIR="${1}"
BUILD_DIR="${2}"
DEPLOYMENT_TARGET="${3:-12.0}"   # Qt 6.8 runs on macOS 12 and later
APP="${BUILD_DIR}/Subbl.app"
SIGNATURE="${SUBBL_BUNDLE_SIGNATURE:--}"

if ! test -x "${BUILD_DIR}/subbl"; then
  echo "\"${BUILD_DIR}/subbl\" does not exist, please run 'meson compile subbl'" >&2
  exit 1
fi

VERSION="$(sed -n 's/^#define BUILD_GIT_VERSION_STRING "\(.*\)"$/\1/p' "${BUILD_DIR}/git_version.h")"

echo "---- Removing old \"${APP}\" ----"
rm -rf "${APP}"

echo "---- Copying the program ----"
mkdir -p "${APP}/Contents/MacOS" "${APP}/Contents/Resources" "${APP}/Contents/SharedSupport"
cp "${BUILD_DIR}/subbl" "${APP}/Contents/MacOS/subbl"

echo "---- Writing Info.plist ----"
# one <string> line for each language Aegisub's catalogues are in; awk, since the BSD sed of macOS does not
# make "\n" in a replacement a new line
LOCALIZATIONS=""
for lang in $(cat "${SRC_DIR}/po/LINGUAS"); do
  LOCALIZATIONS="${LOCALIZATIONS}\t\t<string>${lang}</string>\n"
done
awk -v version="${VERSION}" -v target="${DEPLOYMENT_TARGET}" -v locs="${LOCALIZATIONS}" '
  /^@LOCALIZATIONS@$/ { printf "%s", locs; next }
  { gsub(/@PLIST_VERSION@/, version); gsub(/@MACOS_DEPLOYMENT_TARGET@/, target); print }
' "${SRC_DIR}/packages/subbl/mac/Info.plist.in" > "${APP}/Contents/Info.plist"
plutil -lint "${APP}/Contents/Info.plist"

echo "---- Copying the icon ----"
cp "${SRC_DIR}/packages/subbl/icons/subbl.icns" "${APP}/Contents/Resources/subbl.icns"

echo "---- Copying the data ----"
cp -R "${SRC_DIR}/themes" "${APP}/Contents/SharedSupport/themes"
cp -R "${SRC_DIR}/dictionaries" "${APP}/Contents/SharedSupport/dictionaries"
# Aegisub's gettext catalogues, which Subbl reads as they are
mkdir -p "${APP}/Contents/SharedSupport/locale"
cp "${SRC_DIR}"/po/*.po "${APP}/Contents/SharedSupport/locale/"

echo "---- Bundling Qt and the libraries ----"
# The program loads Qt through @rpath, and meson gives it no rpath for Qt's
# frameworks; point it at the bundle's Frameworks, where macdeployqt puts them.
if ! otool -l "${APP}/Contents/MacOS/subbl" | grep -q "@executable_path/../Frameworks"; then
  install_name_tool -add_rpath "@executable_path/../Frameworks" "${APP}/Contents/MacOS/subbl"
fi
# Homebrew libraries load their own dependencies through @rpath (brotli under
# freetype, boost_charconv under boost_locale); -libpath lets macdeployqt find
# and copy those too.
LIBPATH_ARGS=()
if command -v brew >/dev/null 2>&1; then
  LIBPATH_ARGS+=("-libpath=$(brew --prefix)/lib")
fi
macdeployqt "${APP}" -always-overwrite "${LIBPATH_ARGS[@]}"

echo "---- Signing (${SIGNATURE}) ----"
codesign --force --deep --sign "${SIGNATURE}" "${APP}"
codesign --verify --deep --strict --verbose=2 "${APP}"

echo "Done creating \"${APP}\""
