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
# macdeployqt copies the libraries R2D links to. These are the ones in QGIS.app, including
# its Qt. No plugins, as macdeployqt would take those from ${QT} and add a second Qt
#

FRAMEWORKS="${APP_DIR}/Contents/Frameworks"

msg "macdeployqt ${APP_DIR}"
"${QT}/bin/macdeployqt" "${APP_DIR}" -no-plugins || die "FAIL: macdeployqt failed."

#
# Now copy what else is needed from QGIS.app (cp -c clones the files, so it is quick)
#

# plugins, without the Python and QML developer ones
mkdir -p "${APP_DIR}/Contents/PlugIns"
for plugin in "${QGIS_CONTENTS}/PlugIns/"*; do
    case "$(basename "${plugin}")" in
        PyQt6|qmllint|qmlls|qmltooling) continue ;;
    esac
    cp -Rc "${plugin}" "${APP_DIR}/Contents/PlugIns/"
done
cp -Rc "${QGIS_CONTENTS}/Qt6" "${APP_DIR}/Contents/Qt6"

# the ffmpeg libraries in QGIS.app are Intel only, on arm64 Qt uses the darwin media plugin
LIB_ARCH="${ARCH:-$(uname -m)}"
if [[ "${LIB_ARCH}" == "arm64" ]]; then
    rm -f "${APP_DIR}/Contents/PlugIns/multimedia/libffmpegmediaplugin.dylib"
fi

# QGIS and Qt data (qt.conf tells Qt where everything is), without Python
mkdir -p "${APP_DIR}/Contents/Resources"
for item in qgis resources translations qt.conf; do
    cp -Rc "${QGIS_CONTENTS}/Resources/${item}" "${APP_DIR}/Contents/Resources/"
done
# QGIS.app has 800 MB of grids for converting between coordinate systems. Keep only the US ones,
# without those for heights. PROJ downloads any other when needed, see PROJ_NETWORK in main.cpp
PROJ_DIR="${APP_DIR}/Contents/Resources/qgis/proj"
find "${PROJ_DIR}" -name '*.tif' ! -name 'us_*' -delete
rm -f "${PROJ_DIR}"/us_nga_*.tif "${PROJ_DIR}"/us_noaa_g[0-9]*.tif "${PROJ_DIR}"/us_noaa_geoid*.tif

# no QGIS translations, R2D is English only
rm -rf "${APP_DIR}/Contents/Resources/qgis/i18n"

cp -c "${QGIS_CONTENTS}/MacOS/QtWebEngineProcess" "${APP_DIR}/Contents/MacOS/"

# QGIS.app only has the Intel version of this file, without the right one web pages (plots) crash
V8_SNAPSHOT="v8_context_snapshot.${LIB_ARCH}.bin"
WEB_RESOURCES="${APP_DIR}/Contents/Resources/resources"
if [[ ! -f "${WEB_RESOURCES}/${V8_SNAPSHOT}" ]]; then
    cp "${QT}/lib/QtWebEngineCore.framework/Resources/${V8_SNAPSHOT}" "${WEB_RESOURCES}/" || die "FAIL: ${V8_SNAPSHOT} not found in ${QT}."
fi
find "${WEB_RESOURCES}" -name 'v8_context_snapshot.*.bin' ! -name "${V8_SNAPSHOT}" -delete

# copy a library from QGIS.app. Some are links, e.g. libQt6Gui.6.dylib -> libQt6Gui.dylib, and
# must stay links, otherwise the same library is loaded twice and R2D crashes
copyQGISLib() {
    local lib="${QGIS_CONTENTS}/Frameworks/$1"
    rm -f "${FRAMEWORKS}/$1"
    cp -RPc "${lib}" "${FRAMEWORKS}/$1"
    if [[ -L "${lib}" ]]; then
        local target
        target="$(readlink "${lib}")"
        [[ -e "${FRAMEWORKS}/${target}" ]] || copyQGISLib "${target}"
    fi
}

# names of the libraries needed by all libraries and plugins now in the app
neededLibs() {
    find "${FRAMEWORKS}" "${APP_DIR}/Contents/PlugIns" "${APP_DIR}/Contents/Qt6" \
         -type f \( -name '*.dylib' -o -name '*.so' \) -print0 | xargs -0 otool -L |
        sed -n 's|^[[:space:]]*@rpath/\([^ ]*\) .*|\1|p' | sort -u
}

msg "Copying libraries needed by the plugins..."
set +x
copyQGISLib mod_spatialite.so     # loaded by name, nothing links to it

# macdeployqt copied links as files, make them links again
for lib in "${FRAMEWORKS}"/*; do
    name="$(basename "${lib}")"
    if [[ ! -L "${lib}" && -L "${QGIS_CONTENTS}/Frameworks/${name}" ]]; then
        copyQGISLib "${name}"
    fi
done

# repeat, as the libraries copied can need others
added="YES"
while [[ "${added}" == "YES" ]]; do
    added="NO"
    for name in $(neededLibs); do
        if [[ ! -e "${FRAMEWORKS}/${name}" && -e "${QGIS_CONTENTS}/Frameworks/${name}" ]]; then
            copyQGISLib "${name}"
            added="YES"
        fi
    done
done

for name in $(neededLibs); do
    [[ -e "${FRAMEWORKS}/${name}" ]] || echo "WARNING: ${name} is not in QGIS.app"
done

# QGIS.app is for Intel and Apple Silicon, keep only the one we build for
msg "Removing code not for ${LIB_ARCH} from the QGIS libraries..."
find "${FRAMEWORKS}" "${APP_DIR}/Contents/PlugIns" "${APP_DIR}/Contents/Qt6" "${APP_DIR}/Contents/MacOS/QtWebEngineProcess" \
     -type f \( -name '*.dylib' -o -name '*.so' -o -name QtWebEngineProcess \) -print0 |
    xargs -0 -n 1 -P 4 bash -c '
        archs="$(lipo -archs "$2")" || exit 1
        case " ${archs} " in
            " $1 ")   ;;
            *" $1 "*) lipo "$2" -thin "$1" -output "$2" ;;
            *)        echo "WARNING: $2 is only for ${archs}" ;;
        esac' _ "${LIB_ARCH}" || die "FAIL: could not remove other architectures."
set -x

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
    set +x   # do not print the password
    source userID.sh
    set -x
fi

#
# now codesign
#

# --deep does not look in Contents/Qt6, so sign the libraries there first
msg "codesigning libraries in ${APP_DIR}/Contents/Qt6"
find "${APP_DIR}/Contents/Qt6" -type f -name '*.dylib' -print0 |
    xargs -0 codesign --force --timestamp --options=runtime --sign "$appleCredential" || die "FAIL: codesign of Qt6 libraries failed."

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
        # remove what an earlier run left, create-dmg does not overwrite
        rm -rf app
        rm -f "R2D_Mac_Download_${ARCH}.dmg" rw.*."R2D_Mac_Download_${ARCH}.dmg"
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

set +x   # do not print the password

DMG="${BUILD_DIR}/R2D_Mac_Download_${ARCH}.dmg"

msg "DMG built .. uploading to Apple for notarization and waiting (usually a few minutes)"

# --wait blocks until Apple finishes; json output gives the submission id and status
NOTARY_OUT=$(xcrun notarytool submit "${DMG}" \
                 --apple-id "$appleID" --password "$appleAppPassword" --team-id "$appleCredential" \
                 --wait --timeout 1h --output-format json) || die "FAIL: notarytool submit failed."

NOTARY_ID=$(echo "${NOTARY_OUT}"     | python3 -c 'import json,sys; print(json.load(sys.stdin).get("id",""))')
NOTARY_STATUS=$(echo "${NOTARY_OUT}" | python3 -c 'import json,sys; print(json.load(sys.stdin).get("status",""))')
echo "notarization id: ${NOTARY_ID}  status: ${NOTARY_STATUS}"

# exit code alone is not trusted: only an Accepted status counts
if [[ "${NOTARY_STATUS}" != "Accepted" ]]; then
    # Apple's log says which binary / entitlement was rejected
    xcrun notarytool log "${NOTARY_ID}" \
        --apple-id "$appleID" --password "$appleAppPassword" --team-id "$appleCredential" || true
    die "FAIL: notarization ${NOTARY_STATUS:-unknown} (id ${NOTARY_ID})"
fi

msg "Stapling ticket to ${DMG}"
xcrun stapler staple "${DMG}"   || die "FAIL: stapler staple failed."
xcrun stapler validate "${DMG}" || die "FAIL: stapler validate failed."

msg "Release Build complete: ${DMG}"
exit 0
