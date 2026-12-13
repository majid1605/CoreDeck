if(NOT DEFINED PORTABLE_DIR OR NOT IS_DIRECTORY "${PORTABLE_DIR}")
    message(FATAL_ERROR "Portable output directory is missing: ${PORTABLE_DIR}")
endif()

foreach(_required
    "portable.mode"
    "README-PORTABLE.txt"
    "data"
    "data/instances"
    "data/backups"
    "data/settings"
    "cores"
    "licenses"
    "bin"
)
    if(NOT EXISTS "${PORTABLE_DIR}/${_required}")
        message(FATAL_ERROR "Portable output is missing: ${_required}")
    endif()
endforeach()

if(WIN32)
    set(_launcher "${PORTABLE_DIR}/CoreDeck.cmd")
    set(_binary "${PORTABLE_DIR}/bin/coredeck.exe")
    set(_platform_relative "platforms/qwindows.dll")
    set(_offscreen_relative "platforms/qoffscreen.dll")
    set(_sqlite_candidates "sqldrivers/qsqlite.dll" "sqldrivers/qsqlited.dll")
    set(_controls_plugin_name "qtquickcontrols2plugin.dll")
else()
    set(_launcher "${PORTABLE_DIR}/CoreDeck")
    set(_binary "${PORTABLE_DIR}/bin/coredeck")
    set(_platform_relative "platforms/libqxcb.so")
    set(_offscreen_relative "platforms/libqoffscreen.so")
    set(_sqlite_candidates "sqldrivers/libqsqlite.so")
    set(_controls_plugin_name "libqtquickcontrols2plugin.so")
endif()

if(NOT EXISTS "${_launcher}")
    message(FATAL_ERROR "Portable launcher is missing: ${_launcher}")
endif()
if(NOT EXISTS "${_binary}")
    message(FATAL_ERROR "Installed CoreDeck executable is missing: ${_binary}")
endif()

# Resolve the exact deployment paths from qt.conf rather than assuming a
# distro-specific lib/qt6 layout.
set(_qt_conf "${PORTABLE_DIR}/bin/qt.conf")
if(NOT EXISTS "${_qt_conf}")
    message(FATAL_ERROR "Qt runtime path configuration is missing: ${_qt_conf}")
endif()
file(READ "${_qt_conf}" _qt_conf_content)
if(NOT _qt_conf_content MATCHES "Prefix=..")
    message(FATAL_ERROR "Portable bin/qt.conf is missing Prefix=..")
endif()
string(REGEX MATCH "Plugins=([^\r\n]+)" _plugins_match "${_qt_conf_content}")
if(NOT _plugins_match)
    message(FATAL_ERROR "Portable bin/qt.conf is missing its Plugins path")
endif()
set(_qt_plugins_dir "${PORTABLE_DIR}/${CMAKE_MATCH_1}")
if(NOT IS_DIRECTORY "${_qt_plugins_dir}")
    message(FATAL_ERROR "qt.conf Plugins directory does not exist: ${_qt_plugins_dir}")
endif()
string(REGEX MATCH "QmlImports=([^\r\n]+)" _qml_match "${_qt_conf_content}")
if(NOT _qml_match)
    message(FATAL_ERROR "Portable bin/qt.conf is missing its QmlImports path")
endif()
set(_qt_qml_dir "${PORTABLE_DIR}/${CMAKE_MATCH_1}")
if(NOT IS_DIRECTORY "${_qt_qml_dir}")
    message(FATAL_ERROR "qt.conf QmlImports directory does not exist: ${_qt_qml_dir}")
endif()

if(NOT EXISTS "${_qt_plugins_dir}/${_platform_relative}")
    message(FATAL_ERROR "Qt platform plugin is missing from qt.conf Plugins path: ${_qt_plugins_dir}/${_platform_relative}")
endif()
if(NOT EXISTS "${_qt_plugins_dir}/${_offscreen_relative}")
    message(FATAL_ERROR "Qt offscreen platform plugin is missing: ${_qt_plugins_dir}/${_offscreen_relative}")
endif()

set(_sqlite_found FALSE)
foreach(_sqlite IN LISTS _sqlite_candidates)
    if(EXISTS "${_qt_plugins_dir}/${_sqlite}")
        set(_sqlite_found TRUE)
        break()
    endif()
endforeach()
if(NOT _sqlite_found)
    message(FATAL_ERROR "Qt SQLite driver plugin is missing from ${_qt_plugins_dir}.")
endif()

# QtQuick.Controls is imported by Main.qml. Verify its metadata and plugin in
# the exact QML import directory configured for the executable.
set(_controls_qmldir "${_qt_qml_dir}/QtQuick/Controls/qmldir")
if(NOT EXISTS "${_controls_qmldir}")
    message(FATAL_ERROR "QtQuick.Controls QML module was not deployed: ${_controls_qmldir}")
endif()
file(READ "${_controls_qmldir}" _controls_qmldir_content)
if(NOT _controls_qmldir_content MATCHES "plugin[ \t]+qtquickcontrols2plugin")
    message(FATAL_ERROR "QtQuick.Controls qmldir does not declare qtquickcontrols2plugin.")
endif()
set(_controls_plugin "${_qt_qml_dir}/QtQuick/Controls/${_controls_plugin_name}")
if(NOT EXISTS "${_controls_plugin}")
    message(FATAL_ERROR "QtQuick.Controls QML plugin is missing: ${_controls_plugin}")
endif()

if(DEFINED PORTABLE_XRAY_REQUIRED AND PORTABLE_XRAY_REQUIRED)
    if(WIN32)
        set(_xray "${PORTABLE_DIR}/cores/xray.exe")
    else()
        set(_xray "${PORTABLE_DIR}/cores/xray")
    endif()
    if(NOT EXISTS "${_xray}")
        message(FATAL_ERROR "The configured Xray core was not copied into the portable package: ${_xray}")
    endif()
endif()

if(EXISTS "${PORTABLE_DIR}/CMakeCache.txt" OR EXISTS "${PORTABLE_DIR}/CMakeFiles")
    message(FATAL_ERROR "Development build files leaked into the portable tree.")
endif()

message(STATUS "Portable layout verified: ${PORTABLE_DIR}")
