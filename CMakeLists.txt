cmake_minimum_required(VERSION 3.21)

project(R2D VERSION 1.0.0 LANGUAGES CXX C)

# ---- C++20 ----
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    # Use file(TO_NATIVE_PATH) to ensure \ instead of /
    file(TO_NATIVE_PATH "${CMAKE_SOURCE_DIR}/msvc_fix.h" MSVC_FIX_PATH)
    
    # Add the force include without manual escaped quotes
    add_compile_options("/FI${MSVC_FIX_PATH}")
    
    # Also ensure these are set to help the header conflict
    add_compile_definitions(WIN32_LEAN_AND_MEAN)
    add_compile_definitions(NOMINMAX)
endif()



# ---- Qt ----
find_package(Qt6 REQUIRED COMPONENTS
  Core Gui Widgets
  Charts Concurrent Network Sql Xml SerialPort WebEngineWidgets WebEngineCore
  3DCore 3DRender 3DExtras
  OpenGL OpenGLWidgets Svg
  Positioning QuickWidgets
)

find_package(Qt6Keychain REQUIRED)

# ---- QGIS ----
# Leave QGIS_ROOT empty to use the QGIS built in ../QGIS. Set it to use a prebuilt QGIS:
#   ${QGIS_ROOT}/QGIS.app            official QGIS app (macOS)
#   ${QGIS_ROOT}/OSGeo4W             QGIS and libraries from OSGeo4W (Windows)
#   /usr                             QGIS packages from qgis.org (Linux, see makeLinuxDEPS.sh)
#   ${QGIS_ROOT}/include/source      headers from the matching QGIS source tag
#   ${QGIS_ROOT}/include/generated   qgsconfig.h, qgis_*.h and ui/ui_*.h
set(QGIS_ROOT "" CACHE PATH "Prebuilt QGIS to use instead of ../QGIS")
set(QGIS_DEPS_INCLUDE_DIR "" CACHE PATH "Headers of the libraries QGIS depends on (GDAL, ...), used with QGIS_ROOT")

if(QGIS_ROOT AND UNIX AND NOT APPLE)
  # The qgis.org packages are built with the distribution's Qt. R2D runs with that one, as a
  # second copy of Qt in the process would crash, so it must be built with it too.
  if(NOT Qt6_DIR MATCHES "^/usr/lib/")
    message(FATAL_ERROR "Qt from ${Qt6_DIR}: R2D must be built with the system Qt (/usr) that QGIS uses, see makeLinuxDEPS.sh")
  endif()
  set(QGIS_LIB_DIR "/usr/lib")
  if(NOT EXISTS "${QGIS_LIB_DIR}/libqgis_app.so")
    message(FATAL_ERROR "No QGIS libraries in ${QGIS_LIB_DIR}, run makeLinuxDEPS.sh")
  endif()

  # QCA, QScintilla: the system ones QGIS uses. Set here so cmake/FindQCA.cmake keeps them
  find_library(QCA_LIBRARY NAMES qca-qt6 REQUIRED)
  find_path(QCA_INCLUDE_DIR qca.h PATHS /usr/include/Qca-qt6/QtCrypto REQUIRED)
  find_library(QSCINTILLA_LIBRARY NAMES qscintilla2_qt6 REQUIRED)
  find_path(QSCINTILLA_INCLUDE_DIR Qsci/qsciglobal.h PATHS /usr/include/${CMAKE_LIBRARY_ARCHITECTURE}/qt6 REQUIRED)
  set(QWT_LIBRARY "")   # Ubuntu's QGIS is built without Qwt, R2D does not use it
endif()

if(QGIS_ROOT AND WIN32)
  # OSGeo4W brings its own Qt. R2D runs with that one, as a second copy of Qt in
  # the process would crash, so the installed Qt has to be the same version.
  set(QGIS_QT "${QGIS_ROOT}/OSGeo4W/apps/Qt6")
  file(STRINGS "${QGIS_QT}/lib/cmake/Qt6/Qt6ConfigVersionImpl.cmake" qgis_qt_version REGEX "^set\\(PACKAGE_VERSION \"")
  string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" qgis_qt_version "${qgis_qt_version}")
  if(NOT qgis_qt_version STREQUAL Qt6_VERSION)
    message(FATAL_ERROR "Qt ${Qt6_VERSION} is not the version used by QGIS, which is ${qgis_qt_version}")
  endif()

  set(QCA_LIBRARY "${QGIS_QT}/lib/qca-qt6.lib")
  set(QWT_LIBRARY "${QGIS_QT}/lib/qwt.lib")
  set(QSCINTILLA_LIBRARY "${QGIS_QT}/lib/qscintilla2_qt6.lib")
endif()

if(QGIS_ROOT AND APPLE)
  set(QGIS_FRAMEWORKS "${QGIS_ROOT}/QGIS.app/Contents/Frameworks")

  # The QGIS app brings its own Qt. Link to that one, as a second copy of Qt in
  # the process would crash; the installed Qt only provides headers and tools.
  file(GLOB qgis_qtcore "${QGIS_FRAMEWORKS}/libQt6Core.${Qt6_VERSION}.dylib")
  if(NOT qgis_qtcore)
    message(FATAL_ERROR "Qt ${Qt6_VERSION} is not the version used by ${QGIS_ROOT}/QGIS.app")
  endif()

  get_property(imported_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
  foreach(lib IN LISTS imported_targets)
    get_target_property(lib_type ${lib} TYPE)
    if(lib MATCHES "^Qt6::(.+)$" AND lib_type STREQUAL "SHARED_LIBRARY")
      set(dylib "${QGIS_FRAMEWORKS}/libQt6${CMAKE_MATCH_1}.dylib")
    elseif(lib MATCHES "^(Qt6Keychain::)?qt6keychain$" AND lib_type STREQUAL "SHARED_LIBRARY")
      set(dylib "${QGIS_FRAMEWORKS}/libqt6keychain.dylib")
    else()
      continue()
    endif()
    if(NOT EXISTS "${dylib}")
      message(STATUS "${lib} is not part of QGIS.app")
      continue()
    endif()
    get_target_property(configs ${lib} IMPORTED_CONFIGURATIONS)
    set_target_properties(${lib} PROPERTIES FRAMEWORK FALSE IMPORTED_LOCATION "${dylib}")
    foreach(config IN LISTS configs)
      set_target_properties(${lib} PROPERTIES IMPORTED_LOCATION_${config} "${dylib}")
    endforeach()
  endforeach()

  add_compile_options("-F${QT6_INSTALL_PREFIX}/${QT6_INSTALL_LIBS}")

  set(QCA_LIBRARY "${QGIS_FRAMEWORKS}/libqca.dylib")
  set(QWT_LIBRARY "${QGIS_FRAMEWORKS}/libqwt.dylib")
  set(QSCINTILLA_LIBRARY "${QGIS_FRAMEWORKS}/libqscintilla2_qt6.dylib")
endif()

#qt_standard_project_setup()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# ---- Paths ----
set(PATH_TO_COMMON      "${CMAKE_CURRENT_LIST_DIR}/../SimCenterCommon")
set(PATH_TO_EXAMPLES    "${CMAKE_CURRENT_LIST_DIR}/../../R2DExamples")
set(PATH_TO_QGIS_DEPS   "${CMAKE_CURRENT_LIST_DIR}/../QGIS_DEPS")


list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")

# ---- Conan packages ---
find_package(QCA REQUIRED)
find_package(jansson REQUIRED)
find_package(ZLIB REQUIRED)
find_package(CURL REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

# ---- Other packages ----


# ---- Target name (critical!) ----
set(TARGET_NAME ${PROJECT_NAME})   # "R2D"

# ---- Sources ----
set(SOURCES
  main.cpp
)

set(HEADERS
  # you can leave empty; your helper cmake will add more
)

set(QRC_FILES
  images.qrc
  styles.qrc
)

# ---- App icon ----
set(APP_ICON "")
if(APPLE)
  set(APP_ICON "${CMAKE_CURRENT_LIST_DIR}/icons/NHERI-R2D-Icon.icns")
  if(EXISTS "${APP_ICON}")
    set_source_files_properties("${APP_ICON}" PROPERTIES
      MACOSX_PACKAGE_LOCATION "Resources"
    )
  else()
    message(WARNING "App icon not found: ${APP_ICON}")
    set(APP_ICON "")
  endif()
endif()


# ---- Create executable ----
qt_add_executable(${TARGET_NAME}
  WIN32
  MACOSX_BUNDLE
  ${SOURCES}
  ${HEADERS}
  ${QRC_FILES}
  ${APP_ICON}
)

# ---- Defines ----
target_compile_definitions(${TARGET_NAME} PRIVATE
  APP_VERSION="${PROJECT_VERSION}"
  Q_GIS
  _R2D
)

if(WIN32)
  target_compile_definitions(${TARGET_NAME} PRIVATE CURL_STATICLIB)
endif()

# ---- Optional PEER password header ----
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/R2DUserPass.h")
  target_compile_definitions(${TARGET_NAME} PRIVATE INCLUDE_USER_PASS)
  target_sources(${TARGET_NAME} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/R2DUserPass.h")
else()
  message(WARNING "PEER password file not found. See SampleUserPass.h to add your credentials.")
  target_sources(${TARGET_NAME} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/SampleUserPass.h")
endif()

# ---- Add what was in .pro via your helper functions ----

# Common
include("${PATH_TO_COMMON}/Common/Common.cmake")
simcenter_add_common(${TARGET_NAME})

# RandomVariables
include("${PATH_TO_COMMON}/RandomVariables/RandomVariables.cmake")
simcenter_add_randomvariables(${TARGET_NAME})

# InputSheetBM
include("${PATH_TO_COMMON}/InputSheetBM/InputSheet.cmake")
simcenter_add_inputsheet(${TARGET_NAME})

# SimCenterQGIS
include("${PATH_TO_COMMON}/QGIS/SimCenterQGIS.cmake")
simcenter_add_qgis(${TARGET_NAME})

# R2D
include("${CMAKE_CURRENT_LIST_DIR}/R2D.cmake")
simcenter_add_r2d(${TARGET_NAME})

# Common Workflow
include(${CMAKE_CURRENT_LIST_DIR}/../SimCenterCommon/Workflow/Workflow.cmake)
simcenter_add_workflow(${TARGET_NAME})


target_include_directories(${TARGET_NAME} PRIVATE
  ${QCA_INCLUDE_DIR}
  ${QSCINTILLA_INCLUDE_DIR}
  ${PATH_TO_QGIS_DEPS}/include
)
  

# ---- Qt link libs ----
target_link_libraries(${TARGET_NAME} PRIVATE
  Qt6::Core Qt6::Gui Qt6::Widgets
  Qt6::Charts Qt6::Concurrent Qt6::Network Qt6::Sql Qt6::Xml
  Qt6::SerialPort Qt6::WebEngineWidgets Qt6::WebEngineCore
  Qt6::3DCore Qt6::3DRender Qt6::3DExtras
  Qt6::OpenGL Qt6::OpenGLWidgets Qt6::Svg
  Qt6::Positioning Qt6::QuickWidgets
  qt6keychain
)

# Define variables with default values (can be overridden via CLI)


if(APPLE)
   
        set(QGIS_LIB_DIR "/Users/fmckenna/NHERI/QGIS/build/output/Contents/Frameworks" CACHE PATH "Path to QGIS libs")
        set(QGIS_VERSION "4.1.0" CACHE STRING "QGIS Library version")
        if(QGIS_ROOT)
           set(QGIS_LIB_DIR "${QGIS_FRAMEWORKS}")
           file(STRINGS "${QGIS_ROOT}/include/generated/qgsconfig.h" QGIS_VERSION REGEX "^#define _QGIS_VERSION ")
           string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" QGIS_VERSION "${QGIS_VERSION}")
        endif()
        target_link_libraries(${TARGET_NAME} PRIVATE
           "${QGIS_LIB_DIR}/libqgis_app.${QGIS_VERSION}.dylib"
           "${QGIS_LIB_DIR}/libqgis_gui.${QGIS_VERSION}.dylib"
           "${QGIS_LIB_DIR}/libqgis_native.${QGIS_VERSION}.dylib"
           "${QGIS_LIB_DIR}/libqgis_analysis.${QGIS_VERSION}.dylib"
           "${QGIS_LIB_DIR}/libqgis_3d.${QGIS_VERSION}.dylib"
           "${QGIS_LIB_DIR}/libqgis_core.${QGIS_VERSION}.dylib"
        )
    
endif()

if(WIN32)

       # set(QGIS_LIB_DIR "C:/Users/fmcke/NHERI/QGIS/build/output/bin" CACHE PATH "Path to QGIS libs")
       # target_link_libraries(${TARGET_NAME} PRIVATE
       #    "${QGIS_LIB_DIR}/qgis_app.dll"
       #    "${QGIS_LIB_DIR}/qgis_gui.dll"
       ##    "${QGIS_LIB_DIR}/qgis_native.dll"
       #    "${QGIS_LIB_DIR}/qgis_analysis.dll"
       #    "${QGIS_LIB_DIR}/qgis_3d.dll"
       #    "${QGIS_LIB_DIR}/qgis_core.dll"
       # )

    if(QGIS_ROOT)
       set(QGIS_LIB_DIR "${QGIS_ROOT}/OSGeo4W/apps/qgis/lib")
       target_link_libraries(${TARGET_NAME} PRIVATE
           "${QGIS_LIB_DIR}/qgis_app.lib"
           "${QGIS_LIB_DIR}/qgis_gui.lib"
           "${QGIS_LIB_DIR}/qgis_native.lib"
           "${QGIS_LIB_DIR}/qgis_analysis.lib"
           "${QGIS_LIB_DIR}/qgis_3d.lib"
           "${QGIS_LIB_DIR}/qgis_core.lib"
       )
    else()
       set(QGIS_LIB_DIR "C:/Users/fmcke/NHERI/QGIS/build/src" CACHE PATH "Path to QGIS libs")
       target_link_libraries(${TARGET_NAME} PRIVATE
           "${QGIS_LIB_DIR}/app/qgis_app.lib"
           "${QGIS_LIB_DIR}/gui/qgis_gui.lib"
           "${QGIS_LIB_DIR}/native/qgis_native.lib"
           "${QGIS_LIB_DIR}/core/qgis_core.lib"
       )
    endif()



endif()

if(UNIX AND NOT APPLE AND QGIS_ROOT)
    target_link_libraries(${TARGET_NAME} PRIVATE
        "${QGIS_LIB_DIR}/libqgis_app.so"
        "${QGIS_LIB_DIR}/libqgis_gui.so"
        "${QGIS_LIB_DIR}/libqgis_native.so"
        "${QGIS_LIB_DIR}/libqgis_analysis.so"
        "${QGIS_LIB_DIR}/libqgis_3d.so"
        "${QGIS_LIB_DIR}/libqgis_core.so"
    )
endif()

# ---- External libs (mirror your .pro, but prefer find_package results) ----
target_link_libraries(${TARGET_NAME} PRIVATE
  ${QWT_LIBRARY}
  ${QSCINTILLA_LIBRARY}
  CURL::libcurl
  ZLIB::ZLIB
  jansson::jansson
  nlohmann_json::nlohmann_json
  ${QCA_LIBRARY}
)

if(WIN32)
  target_link_libraries(${TARGET_NAME} PRIVATE Advapi32)
elseif(APPLE)
  # If you truly need these, keep them; otherwise prefer find_package(LAPACK/BLAS)
  target_link_libraries(${TARGET_NAME} PRIVATE lapack blas)
endif()

qt_finalize_executable(${TARGET_NAME})

