#!/bin/bash
set -euo pipefail

# Usage: makeMacDEPS.sh
#
# Sets up the prebuilt QGIS that makeMac.sh builds R2D with, no QGIS build needed:
#   ../QGIS-<version>/QGIS.app            official app from qgis.org
#   ../QGIS-<version>/include/source      headers from the matching QGIS source
#   ../QGIS-<version>/include/generated   headers a QGIS build would generate
#   ../QGIS-<version>/DEPS                headers of the libraries inside QGIS.app
#
# Steps already done are skipped, delete a folder to have it redone.
#
# To move to another QGIS: change the versions below and in makeMac.sh. QT must be
# the version of Qt inside QGIS.app, the others the versions of its libraries.

QGIS_VERSION="4.4.1"
QGIS_RELEASE_NAME="Auckland"
QT="${QT:-${HOME}/Qt/6.11.3/macos}"   # env QT overrides (CI)

GDAL_VERSION="3.13.3"
SQLITE_VERSION="3540100"              # 3.54.1
SQLITE_YEAR="2026"
QCA_VERSION="2.3.10"
QTKEYCHAIN_VERSION="0.17.0"
QSCINTILLA_VERSION="2.14.1"

QGIS_ROOT="$(cd .. && pwd)/QGIS-${QGIS_VERSION}"
INCLUDE="${QGIS_ROOT}/include"
PREFIX="${QGIS_ROOT}/DEPS"
QGIS_TAG="final-${QGIS_VERSION//./_}"
QGIS_DMG="${QGIS_ROOT}/qgis_${QGIS_TAG}.dmg"

die() {
    echo ""
    echo "$1"
    echo ""
    exit 1
}

msg() {
    echo ""
    echo "--- $1"
}

# download <url> <file> <sha256>
download() {
    if [ ! -f "$2" ]; then
        curl -fL --retry 3 --no-progress-meter -o "$2.part" "$1" || die "FAIL: could not download $1"
        mv "$2.part" "$2"
    fi
    echo "$3  $2" | shasum -a 256 -c - || die "FAIL: $2 is not the expected file, delete it and try again."
}

[ -x "${QT}/libexec/uic" ] || die "FAIL: no Qt at ${QT}"
command -v cmake > /dev/null || die "FAIL: cmake not found"

mkdir -p "${QGIS_ROOT}" "${INCLUDE}"
WORK=$(mktemp -d "${QGIS_ROOT}/work.XXXXXX")
MOUNT="${WORK}/dmg"

cleanup() {
    if [ -d "${MOUNT}" ]; then
        hdiutil detach "${MOUNT}" -quiet || true
    fi
    rm -rf "${WORK:?}"
}
trap cleanup EXIT

#
# QGIS app
#

if [ ! -d "${QGIS_ROOT}/QGIS.app" ]; then
    msg "QGIS ${QGIS_VERSION} app (1.8 GB download)"
    download "https://download.qgis.org/downloads/macos/pr/qgis_pr_${QGIS_TAG}.dmg" "${QGIS_DMG}" \
             f975372b6330fa7449f7aa7661865ff55c8e59209a319e7ad64baa62d5a4d94b
    mkdir "${MOUNT}"
    # the disk image asks to accept the license
    hdiutil attach "${QGIS_DMG}" -readonly -nobrowse -noautoopen -mountpoint "${MOUNT}" < <(yes) > /dev/null \
        || die "FAIL: could not open ${QGIS_DMG}"
    ditto "${MOUNT}"/*.app "${WORK}/QGIS.app"
    hdiutil detach "${MOUNT}" -quiet
    rmdir "${MOUNT}"
    mv "${WORK}/QGIS.app" "${QGIS_ROOT}/QGIS.app"
fi

#
# QGIS headers: the app has none
#

if [ ! -d "${INCLUDE}/source" ]; then
    msg "QGIS ${QGIS_VERSION} source headers"
    curl -fL --retry 3 --no-progress-meter -o "${WORK}/qgis.tgz" \
         "https://github.com/qgis/QGIS/archive/refs/tags/${QGIS_TAG}.tar.gz" || die "FAIL: could not download the QGIS source"
    mkdir "${WORK}/source"
    tar -xzf "${WORK}/qgis.tgz" -C "${WORK}/source" --strip-components=1 \
        --include='*/src/*.h' --include='*/src/*.ui' --include='*/external/*.h' \
        --include='*/external/*.hpp' --include='*/cmake_templates/*'
    mv "${WORK}/source" "${INCLUDE}/source"
fi

if [ ! -d "${INCLUDE}/generated" ]; then
    msg "QGIS ${QGIS_VERSION} generated headers"
    mkdir -p "${WORK}/generated/ui" "${WORK}/qgis"

    # ui_*.h
    find "${INCLUDE}/source/src/ui" -name '*.ui' | while read -r ui; do
        "${QT}/libexec/uic" "${ui}" -o "${WORK}/generated/ui/ui_$(basename "${ui}" .ui).h"
    done

    # qgis_*.h and qgsconfig.h
    cat > "${WORK}/qgis/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.21)
project(qgis_headers CXX)
include(GenerateExportHeader)
file(WRITE ${CMAKE_BINARY_DIR}/empty.cpp "")
foreach(lib core gui app native analysis 3d)
  string(TOUPPER ${lib} base)
  if(lib STREQUAL "3d")
    set(base _3D)
  endif()
  add_library(qgis_${lib} SHARED ${CMAKE_BINARY_DIR}/empty.cpp)
  generate_export_header(qgis_${lib} BASE_NAME ${base} EXPORT_FILE_NAME ${OUT}/qgis_${lib}.h)
endforeach()

string(REPLACE "." ";" version ${QGIS_VERSION})
list(GET version 0 CPACK_PACKAGE_VERSION_MAJOR)
list(GET version 1 CPACK_PACKAGE_VERSION_MINOR)
list(GET version 2 CPACK_PACKAGE_VERSION_PATCH)
math(EXPR QGIS_VERSION_INT "${CPACK_PACKAGE_VERSION_MAJOR}*10000 + ${CPACK_PACKAGE_VERSION_MINOR}*100 + ${CPACK_PACKAGE_VERSION_PATCH}")
foreach(v QGIS_MAC_BUNDLE HAVE_GUI HAVE_3D HAVE_GEOREFERENCER HAVE_QTSERIALPORT HAVE_QTPRINTER HAVE_WEBENGINE HAVE_AUTH HAVE_GSL HAVE_EXIV2 HAVE_EPT HAVE_COPC USE_THREAD_LOCAL)
  set(${v} 1)
endforeach()
# only used when building QGIS itself
foreach(lib PROJ PDAL)
  foreach(v MAJOR MINOR PATCH)
    set(${lib}_VERSION_${v} 0)
    set(SFCGAL_VERSION_${v}_INT 0)
  endforeach()
endforeach()
configure_file(${SRC}/cmake_templates/qgsconfig.h.in ${OUT}/qgsconfig.h)
CMAKE
    cmake -S "${WORK}/qgis" -B "${WORK}/qgis/build" -DSRC="${INCLUDE}/source" -DOUT="${WORK}/generated" \
          -DQGIS_VERSION="${QGIS_VERSION}" -DRELEASE_NAME="${QGIS_RELEASE_NAME}" > "${WORK}/log" \
        || { cat "${WORK}/log"; die "FAIL: could not generate the QGIS headers"; }
    mv "${WORK}/generated" "${INCLUDE}/generated"
fi

#
# Headers of the libraries QGIS uses. The libraries themselves are in QGIS.app
#

if [ ! -d "${PREFIX}" ]; then
    DEPS="${WORK}/DEPS"
    mkdir -p "${DEPS}/include/QtCrypto" "${WORK}/headers"

    msg "GDAL ${GDAL_VERSION}"
    download "https://github.com/OSGeo/gdal/releases/download/v${GDAL_VERSION}/gdal-${GDAL_VERSION}.tar.gz" "${WORK}/gdal.tgz" \
             5e0c388d83da2d686cc00a40272882432cdb54edff43d4af173e532844a0a0ea
    tar -xzf "${WORK}/gdal.tgz" -C "${WORK}"
    for dir in port gcore alg ogr; do
        cp "${WORK}/gdal-${GDAL_VERSION}/${dir}/"*.h "${DEPS}/include"
    done

    msg "SQLite ${SQLITE_VERSION}"
    download "https://sqlite.org/${SQLITE_YEAR}/sqlite-amalgamation-${SQLITE_VERSION}.zip" "${WORK}/sqlite.zip" \
             0a9c8e34352dad46006aa82836d5383bff9dc6bc9ce5a60553c05aa30e6ad1f9
    unzip -qj "${WORK}/sqlite.zip" '*/sqlite3.h' -d "${DEPS}/include"

    msg "QScintilla ${QSCINTILLA_VERSION}"
    download "https://www.riverbankcomputing.com/static/Downloads/QScintilla/${QSCINTILLA_VERSION}/QScintilla_src-${QSCINTILLA_VERSION}.tar.gz" "${WORK}/qsci.tgz" \
             dfe13c6acc9d85dfcba76ccc8061e71a223957a6c02f3c343b30a9d43a4cdd4d
    tar -xzf "${WORK}/qsci.tgz" -C "${WORK}"
    cp -R "${WORK}/QScintilla_src-${QSCINTILLA_VERSION}/src/Qsci" "${DEPS}/include/Qsci"

    msg "QCA ${QCA_VERSION}"
    download "https://github.com/KDE/qca/archive/refs/tags/v${QCA_VERSION}.tar.gz" "${WORK}/qca.tgz" \
             c8af253cf515263246ea2be91a95978650a6c05d2698f2ba7286d297b352a0d4
    tar -xzf "${WORK}/qca.tgz" -C "${WORK}"
    cp "${WORK}/qca-${QCA_VERSION}/include/QtCrypto/"* "${DEPS}/include/QtCrypto"
    rm "${DEPS}/include/QtCrypto/"*.in

    # cpl_config.h, gdal_version.h, qca_version.h and qca_export.h are made when these are built
    cat > "${WORK}/headers/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.21)
project(deps_headers CXX)

set(SIZEOF_INT 4)
set(SIZEOF_UNSIGNED_LONG 8)
set(SIZEOF_VOIDP 8)
set(SIZEOF_SIZE_T 8)
set(USE_GCC_VISIBILITY_FLAG 1)
set(HAVE_GCC_ATOMIC_BUILTINS 1)
set(VSI_STAT64_T stat)
configure_file(${GDAL}/cmake/template/cpl_config.h.in ${OUT}/cpl_config.h)
configure_file(${GDAL}/gcore/gdal_version.h.in ${OUT}/gdal_version.h)

set(QCA_LIB_VERSION_STRING ${QCA_VERSION})
string(REPLACE "." ";" version ${QCA_VERSION})
list(GET version 0 QCA_LIB_MAJOR_VERSION)
list(GET version 1 QCA_LIB_MINOR_VERSION)
list(GET version 2 QCA_LIB_PATCH_VERSION)
configure_file(${QCA}/include/QtCrypto/qca_version.h.in ${OUT}/QtCrypto/qca_version.h @ONLY)

include(GenerateExportHeader)
file(WRITE ${CMAKE_BINARY_DIR}/empty.cpp "")
add_library(qca SHARED ${CMAKE_BINARY_DIR}/empty.cpp)
generate_export_header(qca BASE_NAME qca EXPORT_FILE_NAME ${OUT}/QtCrypto/qca_export.h)
CMAKE
    cmake -S "${WORK}/headers" -B "${WORK}/headers/build" -DOUT="${DEPS}/include" -DGDAL="${WORK}/gdal-${GDAL_VERSION}" \
          -DQCA="${WORK}/qca-${QCA_VERSION}" -DQCA_VERSION="${QCA_VERSION}" > "${WORK}/log" \
        || { cat "${WORK}/log"; die "FAIL: could not generate the GDAL and QCA headers"; }

    # built, as R2D's CMakeLists.txt needs its CMake package. R2D links to the one in QGIS.app
    msg "QtKeychain ${QTKEYCHAIN_VERSION}"
    download "https://github.com/frankosterfeld/qtkeychain/archive/refs/tags/${QTKEYCHAIN_VERSION}.tar.gz" "${WORK}/keychain.tgz" \
             3b85c3929034b0a99da777130c34d99f006fcd3a9d56564159399a33fee0e504
    tar -xzf "${WORK}/keychain.tgz" -C "${WORK}"
    { cmake -S "${WORK}/qtkeychain-${QTKEYCHAIN_VERSION}" -B "${WORK}/keychain" -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_PREFIX_PATH="${QT}" -DCMAKE_INSTALL_PREFIX="${DEPS}" -DBUILD_TRANSLATIONS=OFF &&
      cmake --build "${WORK}/keychain" --parallel 8 &&
      cmake --install "${WORK}/keychain"; } > "${WORK}/log" 2>&1 \
        || { cat "${WORK}/log"; die "FAIL: could not build QtKeychain"; }

    mv "${DEPS}" "${PREFIX}"
fi

msg "QGIS ${QGIS_VERSION} is ready in ${QGIS_ROOT}"
