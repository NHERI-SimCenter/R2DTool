#!/bin/bash
set -euo pipefail

# Usage: makeLinux.sh [--wipe]
#
# Builds R2D on Linux (dev build only, no release packaging yet): build/R2D
#
# Prebuilt QGIS from qgis.org, run makeLinuxDEPS.sh once to set it up (Ubuntu 26.04 or 25.10,
# x86_64). R2D is built with the system Qt (6.10 on Ubuntu 26.04), as QGIS uses that one; a Qt
# from the Qt installer would give two copies of Qt in the process. CMake checks this.
# Also needs ../SimCenterCommon and Conan 2 on PATH.

QGIS_VERSION="4.4.1"
QGIS_ROOT="$(cd .. && pwd)/QGIS-${QGIS_VERSION}"

PROJECT_NAME="R2D"
CONAN_PROFILE="default"
BUILD_DIR="build"
RELEASE_FLAG="-DNO_RELEASE"
APPLICATIONS_DIR=$(pwd)/../SimCenterBackendApplications/applications
WIPE="FALSE"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --wipe|-w)
            WIPE="TRUE"
            shift 1
            ;;
        *)
            echo "Unknown argument: $1"
            echo "Usage: $0 [--wipe]"
            exit 1
            ;;
    esac
done

die() { echo ""; echo "$1"; echo ""; exit 1; }
msg() { echo ""; echo "$1"; echo ""; }

echo "QGIS: ${QGIS_ROOT}"

#
# Check for QGIS, its headers and Conan
#

for dir in "${QGIS_ROOT}/include/source" "${QGIS_ROOT}/include/generated" /usr/include/qgis /usr/include/gdal; do
    [[ -d "${dir}" ]] || die "FAIL: ${dir} not found. Run ./makeLinuxDEPS.sh"
done
[[ -f /usr/lib/libqgis_app.so ]] || die "FAIL: no QGIS libraries in /usr/lib. Run ./makeLinuxDEPS.sh"

command -v conan &> /dev/null || die "FAIL: 'conan' command not found. Please install it first."

if [[ "$WIPE" == "TRUE" ]]; then
    rm -rf "${BUILD_DIR}"
fi

#
# Conan build dependencies
#

msg "Running conan install..."

# copy conanfile2 to conanfile till old qmake build is removed
if [ -f "conanfile2.py" ]; then
    mv conanfile.py conanfile.old
    cp conanfile2.py conanfile.py
fi

conan install . --output-folder="${BUILD_DIR}" --build missing -s build_type=Release -pr "${CONAN_PROFILE}" || die "FAIL : Conan install failed."

if [ -f "conanfile2.py" ]; then
    mv conanfile.old conanfile.py
fi

#
# Configure and build
#

msg "Configuring CMake..."
# --fresh: do not reuse Qt and QGIS paths remembered from an earlier configure.
# Qt6_DIR: the system Qt, also when another Qt is on CMAKE_PREFIX_PATH
cmake --fresh -B "${BUILD_DIR}" -S . -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="${BUILD_DIR}/conan_toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_FLAGS=${RELEASE_FLAG} \
    -DQt6_DIR="/usr/lib/$(gcc -dumpmachine)/cmake/Qt6" \
    -DQGIS_ROOT="${QGIS_ROOT}" \
    -DQGIS_DEPS_INCLUDE_DIR="/usr/include/gdal" || die "FAIL: CMake configure failed."

touch main.cpp
rm -f "${BUILD_DIR}/${PROJECT_NAME}"

msg "Building..."
# -k 0: keep going after a failed file, so one build shows all the errors
cmake --build "${BUILD_DIR}" --parallel "$(nproc)" -- -k 0 || die "FAIL: CMake build failed."

[ -x "${BUILD_DIR}/${PROJECT_NAME}" ] || die "FAIL: ${BUILD_DIR}/${PROJECT_NAME} not produced."

#
# Copy backend next to executable if it has been built
#

if [ -d "${APPLICATIONS_DIR}" ]; then
    mkdir -p "${BUILD_DIR}/applications"
    cp -fr "${APPLICATIONS_DIR}"/* "${BUILD_DIR}/applications"
else
    msg "WARNING: no backend at ${APPLICATIONS_DIR}, built without applications folder"
fi

msg "Build complete: ${BUILD_DIR}/${PROJECT_NAME}"
