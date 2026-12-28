#!/bin/bash
set -euo pipefail

# Usage: makeLinuxDEPS.sh
#
# Sets up the prebuilt QGIS that makeLinux.sh builds R2D with, no QGIS build needed.
# Ubuntu 26.04 (resolute) or 25.10 (questing), x86_64 only: qgis.org has no QGIS 4 for older
# Ubuntu and no arm64 packages.
#
#   apt packages, needs sudo:
#     QGIS ${QGIS_VERSION} from qgis.org: libraries in /usr/lib, plugins in /usr/lib/qgis,
#     data in /usr/share/qgis
#     Ubuntu's Qt 6 (6.10 on 26.04), the Qt QGIS is built with. R2D has to use the same Qt,
#     so it is built with this one, not a Qt from the Qt installer
#     headers of the libraries QGIS uses (GDAL, QCA, QScintilla, QtKeychain) and build tools
#   ../QGIS-<version>/include/source      headers from the matching QGIS source (the packages
#                                         have no headers for the QGIS app library)
#   ../QGIS-<version>/include/generated   qgsconfig.h from the packages, qgis_*.h and ui/ui_*.h
#
# Steps already done are skipped, delete a folder to have it redone.
#
# To move to another QGIS: change the version below and in makeLinux.sh.

QGIS_VERSION="4.4.1"

QGIS_ROOT="$(cd .. && pwd)/QGIS-${QGIS_VERSION}"
INCLUDE="${QGIS_ROOT}/include"
QGIS_TAG="final-${QGIS_VERSION//./_}"
UIC="/usr/lib/qt6/libexec/uic"
QGIS_KEY_SHA256="73ad65737e591415d2f1984d48960fef625b6657f9d061d9f10b8c09cf271102"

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

[ "$(uname -m)" = "x86_64" ] || die "FAIL: qgis.org has QGIS packages for x86_64 only, this is $(uname -m)"
. /etc/os-release
case "${VERSION_CODENAME:-}" in
    resolute|questing) ;;
    *) die "FAIL: qgis.org has QGIS ${QGIS_VERSION} for Ubuntu 26.04 (resolute) and 25.10 (questing) only, this is ${PRETTY_NAME:-unknown}" ;;
esac

#
# apt packages
#

QGIS_PKG_VERSION="1:${QGIS_VERSION}+$( [ "${VERSION_CODENAME}" = resolute ] && echo 44 || echo 43 )${VERSION_CODENAME}"

if [ "$(dpkg-query -W -f='${Version}' libqgis-dev 2>/dev/null || true)" != "${QGIS_PKG_VERSION}" ] ||
   ! dpkg-query -W qgis-providers qtkeychain-qt6-dev qt6-webengine-dev > /dev/null 2>&1; then

    msg "qgis.org package repository"
    KEYRING=/etc/apt/keyrings/qgis-archive-keyring.gpg
    if [ ! -f "${KEYRING}" ]; then
        TMPKEY=$(mktemp)
        curl -fL --retry 3 --no-progress-meter -o "${TMPKEY}" https://download.qgis.org/downloads/qgis-archive-keyring.gpg \
            || die "FAIL: could not download the qgis.org signing key"
        echo "${QGIS_KEY_SHA256}  ${TMPKEY}" | sha256sum -c - || die "FAIL: the qgis.org signing key is not the expected one"
        sudo install -D -m 644 "${TMPKEY}" "${KEYRING}"
        rm -f "${TMPKEY}"
    fi
    echo "deb [signed-by=${KEYRING}] https://qgis.org/ubuntu ${VERSION_CODENAME} main" |
        sudo tee /etc/apt/sources.list.d/qgis.list > /dev/null
    sudo apt-get update

    msg "QGIS ${QGIS_VERSION}, Qt and build tools"
    # the QGIS packages are pinned: R2D is built and tested against this QGIS
    sudo DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        "libqgis-dev=${QGIS_PKG_VERSION}" \
        "libqgis-app${QGIS_VERSION}=${QGIS_PKG_VERSION}" \
        "qgis-providers=${QGIS_PKG_VERSION}" \
        "qgis-providers-common=${QGIS_PKG_VERSION}" \
        "qgis-common=${QGIS_PKG_VERSION}" \
        qt6-base-dev qt6-base-dev-tools qt6-tools-dev qt6-charts-dev qt6-webengine-dev \
        qt6-webchannel-dev qt6-positioning-dev qt6-3d-dev qt6-serialport-dev qt6-shadertools-dev \
        qt6-svg-dev qt6-declarative-dev qt6-image-formats-plugins qt6-qpa-plugins \
        qtkeychain-qt6-dev libqca-qt6-dev libqca-qt6-plugins libqscintilla2-qt6-dev \
        libgdal-dev libsqlite3-dev libcurl4-openssl-dev \
        build-essential cmake ninja-build curl ca-certificates \
        || die "FAIL: could not install the packages"
    # a later 'apt-get upgrade' must not move QGIS to another version
    sudo apt-mark hold "libqgis-dev" "libqgis-app${QGIS_VERSION}" qgis-providers qgis-providers-common qgis-common > /dev/null
fi

[ -x "${UIC}" ] || die "FAIL: no uic at ${UIC} (package qt6-base-dev-tools)"
[ -f /usr/include/qgis/qgsconfig.h ] || die "FAIL: QGIS headers not installed (package libqgis-dev)"
grep -q "\"${QGIS_VERSION}-" /usr/include/qgis/qgsconfig.h \
    || die "FAIL: the installed QGIS is not ${QGIS_VERSION}: $(grep '_QGIS_VERSION ' /usr/include/qgis/qgsconfig.h)"

mkdir -p "${QGIS_ROOT}" "${INCLUDE}"
WORK=$(mktemp -d "${QGIS_ROOT}/work.XXXXXX")
trap 'rm -rf "${WORK:?}"' EXIT

#
# QGIS headers: the packages have none for the app library
#

if [ ! -d "${INCLUDE}/source" ]; then
    msg "QGIS ${QGIS_VERSION} source headers"
    curl -fL --retry 3 --no-progress-meter -o "${WORK}/qgis.tgz" \
         "https://github.com/qgis/QGIS/archive/refs/tags/${QGIS_TAG}.tar.gz" || die "FAIL: could not download the QGIS source"
    mkdir "${WORK}/source"
    tar -xzf "${WORK}/qgis.tgz" -C "${WORK}/source" --strip-components=1 --wildcards \
        '*/src/*.h' '*/src/*.ui' '*/external/*.h' '*/external/*.hpp' '*/cmake_templates/*'
    mv "${WORK}/source" "${INCLUDE}/source"
fi

if [ ! -d "${INCLUDE}/generated" ]; then
    msg "QGIS ${QGIS_VERSION} generated headers"
    mkdir -p "${WORK}/generated/ui" "${WORK}/qgis"

    # ui_*.h, with the Qt QGIS is built with
    find "${INCLUDE}/source/src/ui" -name '*.ui' | while read -r ui; do
        "${UIC}" "${ui}" -o "${WORK}/generated/ui/ui_$(basename "${ui}" .ui).h"
    done

    # qgsconfig.h: the one the packages were built with
    cp /usr/include/qgis/qgsconfig.h "${WORK}/generated/qgsconfig.h"

    # qgis_*.h, the packages have no qgis_app.h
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
CMAKE
    cmake -S "${WORK}/qgis" -B "${WORK}/qgis/build" -DOUT="${WORK}/generated" > "${WORK}/log" \
        || { cat "${WORK}/log"; die "FAIL: could not generate the QGIS headers"; }
    mv "${WORK}/generated" "${INCLUDE}/generated"
fi

msg "QGIS ${QGIS_VERSION} is ready, headers in ${INCLUDE}"
