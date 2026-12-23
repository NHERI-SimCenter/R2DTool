#!/bin/bash
set -euo pipefail

# Prebuilt QGIS from qgis.org, run makeMacDEPS.sh once to set it up.
# QT must be the same version as the Qt inside QGIS.app, CMake checks this
QGIS_VERSION="4.4.1"
QT="${QT:-${HOME}/Qt/6.11.3/macos}"   # env QT overrides (CI)
QGIS_ROOT="$(cd .. && pwd)/QGIS-${QGIS_VERSION}"
QGIS_CONTENTS="${QGIS_ROOT}/QGIS.app/Contents"

PROJECT_NAME="R2D"

CONAN_PROFILE="default"
BUILD_DIR="build"
ARCH=""

# Headers of the libraries in QGIS.app
PREFIX="${QGIS_ROOT}/DEPS"

RELEASE="NO"
RELEASE_FLAG="-DNO_RELEASE"
APPLICATIONS_DIR=$(pwd)/../SimCenterBackendApplications/applications
PYTHON_DIR="${HOME}/cpython"
WIPE="FALSE"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --arch|-a)
            ARCH="$2"
            if [[ "$ARCH" != "x86_64" && "$ARCH" != "arm64" ]]; then
                echo "Error: Invalid architecture '$ARCH'."
                echo "Supported architectures: x86_64, arm64"
                exit 1
            fi

            CONAN_PROFILE="macos-$ARCH"
            BUILD_DIR="build_$ARCH"
            # PREFIX="${PREFIX}_$ARCH"
            APPLICATIONS_DIR="${APPLICATIONS_DIR}_$ARCH"	    

            if [[ "$ARCH" == "x86_64" ]]; then
		pathToOpenSees="${HOME}/bin/OpenSeesLatest_x86_64"
		pathToDakota="${HOME}/dakota/dakota-6.19.0"
		PYTHON_DIR="${PYTHON_DIR}/python_x86_64"		
	    else
		pathToOpenSees="${HOME}/bin/OpenSeesLatest_arm64"
		pathToDakota="${HOME}/dakota/dakota-6.22.0"
		PYTHON_DIR="${PYTHON_DIR}/python_arm64"				
            fi	    
	    
            shift 2
            ;;
	--release|-r)
	    RELEASE="YES"
	    RELEASE_FLAG="-D_SC_RELEASE"	    
	    shift 1
	    ;;
	--wipe|-w)
	    WIPE="TRUE"
	    shift 1
	    ;;
        *)	    
            echo "Unknown argument: $1"
            echo "Usage: $0 --arch <arm64|x86_64> <--release> <--wipe>"
            exit 1
            ;;
    esac
done

echo "Architecture: ${ARCH}"
echo "Conan profile : ${CONAN_PROFILE}"
echo "Build directory: ${BUILD_DIR}"
echo "PREFIX: ${PREFIX}"
echo "QGIS: ${QGIS_ROOT}"
echo "Qt: ${QT}"
echo ""

# Define some helpers to print messages
die() {
    echo ""    
    echo "$1"
    echo ""    
    exit 1
}

msg() {
    echo ""
    echo "$1"
    echo ""
}

#
# Check for Qt, QGIS and the headers
#

for dir in "${QT}" "${QGIS_CONTENTS}/Frameworks" "${QGIS_ROOT}/include/source" "${QGIS_ROOT}/include/generated" "${PREFIX}/include"; do
    [[ -d "${dir}" ]] || die "FAIL: ${dir} not found. Install Qt, then run ./makeMacDEPS.sh"
done

#
# Check for Conan .. 
#

if ! command -v conan &> /dev/null; then
    echo "FAILED 'conan' command not found. Please install it first."
    return 1 2>/dev/null || exit 1
fi

#
# Remove old build dir
#

if [[ "$WIPE" == "TRUE" ]]; then
    if [[ "$BUILD_DIR" != "$HOME" ]]; then
	echo "Cleaning up old build directory..."
	rm -rf "${BUILD_DIR}"
    fi
fi

export CMAKE_PREFIX_PATH=$PREFIX

#
# Conan build dependencies
#

msg "Running conan install..."
 
# copy conanfile2 to conanfile till i remove old qmake build
if [ -f "conanfile2.py" ]; then
    mv conanfile.py conanfile.old
    cp conanfile2.py conanfile.py
fi

conan install . --output-folder="${BUILD_DIR}" --build missing -s build_type=Release -pr "${CONAN_PROFILE}" || die "FAIL : Conan install failed."

if [ -f "conanfile2.py" ]; then
    mv conanfile.old conanfile.py
fi

#
# Configure CMake
#

CMAKE_ARCH_FLAG=""
if [ -n "${ARCH}" ]; then
    CMAKE_ARCH_FLAG="-DCMAKE_OSX_ARCHITECTURES=${ARCH}"
fi

echo "Configuring CMake..."
set +x
# --fresh: do not reuse Qt and QGIS paths remembered from an earlier configure
cmake --fresh -B "${BUILD_DIR}" -S . \
      -DCMAKE_TOOLCHAIN_FILE="${BUILD_DIR}/conan_toolchain.cmake" \
      -DCMAKE_BUILD_TYPE=Release ${CMAKE_ARCH_FLAG} \
      -DCMAKE_CXX_FLAGS=${RELEASE_FLAG} \
      -DCMAKE_PREFIX_PATH="$QT;$PREFIX" \
      -DQGIS_ROOT="${QGIS_ROOT}" \
      -DQGIS_DEPS_INCLUDE_DIR="${PREFIX}/include" \
      -DQt6Keychain_DIR="$PREFIX/lib/cmake/Qt6Keychain" \
      -DQCA_INCLUDE_DIR="$PREFIX/include/QtCrypto" \
      -DQSCINTILLA_INCLUDE_DIR="$PREFIX/include" || die "FAIL: CMake configure failed."

set -x

#
# in case no wipe, removing app and touchingh WorkflowApp and main
#

touch WorkflowAppPBE.cpp main.cpp
rm -fr "${BUILD_DIR}/${PROJECT_NAME}.app"

#
# Now build With CMake
#

msg "Building with 8 cores..."
cmake --build "${BUILD_DIR}" --parallel 8 || die "FAIL: CMake build failed."


APP_NAME="${PROJECT_NAME}.app"
APP_DIR="${BUILD_DIR}/${APP_NAME}"

# and now copy files and exe path changes to get it to run!
#cd "${BUILD_DIR}"

#
# Copy QGIS, and the Qt it was built with, into the app. This replaces macdeployqt,
# which would add a second copy of Qt.  cp -c clones the files, so on the same
# disk this is quick and takes no extra space
#

cp -Rc "${QGIS_CONTENTS}/Frameworks" "${APP_DIR}/Contents/Frameworks"
cp -Rc "${QGIS_CONTENTS}/Qt6"        "${APP_DIR}/Contents/Qt6"

# plugins, without the Python ones
mkdir "${APP_DIR}/Contents/PlugIns"
for plugin in "${QGIS_CONTENTS}/PlugIns/"*; do
    [[ "$(basename "${plugin}")" == "PyQt6" ]] && continue
    cp -Rc "${plugin}" "${APP_DIR}/Contents/PlugIns/"
done

# QGIS and Qt data (qt.conf tells Qt where everything is), without Python
mkdir -p "${APP_DIR}/Contents/Resources"
for item in qgis resources translations qt.conf; do
    cp -Rc "${QGIS_CONTENTS}/Resources/${item}" "${APP_DIR}/Contents/Resources/"
done
cp -c "${QGIS_CONTENTS}/MacOS/QtWebEngineProcess" "${APP_DIR}/Contents/MacOS/"

# use the libraries in the app and not those in QGIS_ROOT
install_name_tool -delete_rpath "${QGIS_CONTENTS}/Frameworks" \
                  -add_rpath @executable_path/../Frameworks "${APP_DIR}/Contents/MacOS/${PROJECT_NAME}"

#
# Copy Examples, Databases and Applications now to the app folder
#

mkdir "${APP_DIR}/Contents/MacOS/Examples"
mkdir "${APP_DIR}/Contents/MacOS/Databases"
mkdir "${APP_DIR}/Contents/MacOS/applications"
mkdir "${APP_DIR}/Contents/MacOS/applications/opensees"
mkdir "${APP_DIR}/Contents/MacOS/applications/dakota"

# copy <file or folder contents> <destination>. A release needs them all, otherwise
# skip what is not there, e.g. in CI build-only job or if no --arch given
copyToApp() {
    if [[ -d "$1" ]]; then
        cp -fR "$1"/* "$2"
    elif [[ -f "$1" ]]; then
        cp "$1" "$2"
    elif [[ "$RELEASE" == "YES" ]]; then
        die "FAIL: $1 not found."
    else
        msg "WARNING: $1 not found, app built without it"
    fi
}

copyToApp ../R2DExamples/Examples.json "${APP_DIR}/Contents/MacOS/Examples"
copyToApp "${APPLICATIONS_DIR}/performRegionalEventSimulation/regionalWindField/database/historical_storm" "${APP_DIR}/Contents/MacOS/Databases"
copyToApp "${APPLICATIONS_DIR}" "${APP_DIR}/Contents/MacOS/applications"
copyToApp "${pathToOpenSees:-OpenSees}" "${APP_DIR}/Contents/MacOS/applications/opensees"
copyToApp "${pathToDakota:-Dakota}" "${APP_DIR}/Contents/MacOS/applications/dakota"

# Check if file exists
UNWANTED_FILE=unwanted_apps.txt
if [[ ! -f "$UNWANTED_FILE" ]]; then
    echo "Error: $UNWANTED_FILE not found!"
    exit 1
fi

# Read file line by line and remove each app
echo "Removing unwanted: "
while IFS= read -r app || [[ -n "$app" ]]; do
    # Skip empty lines and comments
    [[ -z "$app" || "$app" =~ ^# ]] && continue
    
    echo "Removing $app: ./$APP_DIR/Contents/MacOS/applications/$app"
    rm -fr "./$APP_DIR/Contents/MacOS/applications/$app"

done < "$UNWANTED_FILE"


if [[ "$RELEASE" != "YES" ]]; then
    msg "Build complete!"
    exit 0
fi

# ===============================
# Release Build
# ===============================

msg "Now Doing Stuff for a Release"

#
# Clean up any __pyacache_ files
#

find "${APP_DIR}" -name __pycache__ -exec rm -rf {} +

msg "Cleanup complete!"

userID="userID.sh"

if [ ! -f "$userID" ]; then
    echo "No password & credential file to continue with codesig and App store verification .. done"
    exit 1
else
    source userID.sh    
fi

#
# now codesign
#

msg "codesigning ${APP_DIR} --deep"    
codesign --force --deep --verbose --timestamp --options=runtime --sign "$appleCredential" "$APP_DIR" || die "FAIL: codesign failed."

#
# Sign QtWebEngineProcess with its bundled entitlements as --deep on APP overwrites this, making plots appear empty in notarized builds
#

WEBENGINE_PROCESS="${APP_DIR}/Contents/MacOS/QtWebEngineProcess"
WEBENGINE_ENTITLEMENTS="${QT}/lib/QtWebEngineCore.framework/Helpers/QtWebEngineProcess.app/Contents/Resources/QtWebEngineProcess.entitlements"
msg "codesigning ${WEBENGINE_PROCESS}"
[[ -f "${WEBENGINE_ENTITLEMENTS}" ]] || die "FAIL: ${WEBENGINE_ENTITLEMENTS} not found."
codesign --force --timestamp --options=runtime \
         --entitlements "${WEBENGINE_ENTITLEMENTS}" \
         --sign "$appleCredential" "${WEBENGINE_PROCESS}" || die "FAIL: QtWebEngineProcess codesign failed."

# sign the app itself again (no --deep) as something inside it changed, then check everything
codesign --force --timestamp --options=runtime --sign "$appleCredential" "$APP_DIR" || die "FAIL: codesign failed."
codesign --verify --deep --strict --verbose "$APP_DIR" || die "FAIL: codesign verification failed."

#
# build dmg bundle
#

DMG_METHOD="NEW"
if [ "${DMG_METHOD}" = "NEW" ]; then

    (
        cd "${BUILD_DIR}"
        mkdir app
        mv "${APP_NAME}" app
        set -x

        ../macInstall/create-dmg \
            --volname "${PROJECT_NAME}" \
            --background "../macInstall/background3.png" \
            --window-pos 200 120 \
            --window-size 600 350 \
            --no-internet-enable \
            --icon-size 125 \
            --icon "${APP_NAME}" 125 130 \
            --hide-extension "${APP_NAME}" \
            --app-drop-link 450 130 \
            --codesign "$appleCredential" \
            "R2D_Mac_Download_${ARCH}.dmg" \
            "app"

        set +x
        mv "./app/${APP_NAME}" ./
        rm -fr app
    )

else

    (
        cd "${BUILD_DIR}"
        hdiutil create "R2D_Mac_Download_${ARCH}.dmg" -fs HFS+ -srcfolder "./${APP_NAME}" -format UDZO -volname "${APP_NAME}"
    )

fi


#
# now xcrun stuff to get it signed and stapled
#

msg "DMG built .. now uploading to Apple for validation"

xcrun notarytool submit "${BUILD_DIR}/R2D_Mac_Download_${ARCH}.dmg" --apple-id "$appleID" --password "$appleAppPassword" --team-id "$appleCredential"

msg "Manual Mode! ... "
echo ""
echo "last command returns id: ID,  wait awhile for apple to verify then check status & log with: "
echo "   .. info for status and if succesull staple, otherwise look at log file and correct!"
echo "xcrun notarytool info ID  --apple-id $appleID --password $appleAppPassword --team-id $appleCredential"
echo "xcrun notarytool log ID --apple-id $appleID --password $appleAppPassword --team-id $appleCredential"
echo ""
echo "Finally staple the dmg"
echo "xcrun stapler staple  ${BUILD_DIR}/R2D_Mac_Download_${ARCH}.dmg"


echo "Release Build complete!"

