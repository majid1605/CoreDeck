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
    set(_plugin_patterns
        "${PORTABLE_DIR}/plugins/platforms/qwindows.dll"
        "${PORTABLE_DIR}/plugins/platforms/qwindowsd.dll"
        "${PORTABLE_DIR}/bin/platforms/qwindows.dll"
        "${PORTABLE_DIR}/bin/platforms/qwindowsd.dll"
        "${PORTABLE_DIR}/lib/qt6/plugins/platforms/qwindows.dll"
    )
    set(_offscreen_plugin_candidates
        "${PORTABLE_DIR}/plugins/platforms/qoffscreen.dll"
        "${PORTABLE_DIR}/bin/platforms/qoffscreen.dll"
        "${PORTABLE_DIR}/lib/qt6/plugins/platforms/qoffscreen.dll"
    )
    set(_sqlite_plugin_candidates
        "${PORTABLE_DIR}/plugins/sqldrivers/qsqlite.dll"
        "${PORTABLE_DIR}/plugins/sqldrivers/qsqlited.dll"
        "${PORTABLE_DIR}/bin/sqldrivers/qsqlite.dll"
        "${PORTABLE_DIR}/bin/sqldrivers/qsqlited.dll"
        "${PORTABLE_DIR}/lib/qt6/plugins/sqldrivers/qsqlite.dll"
    )
else()
    set(_launcher "${PORTABLE_DIR}/CoreDeck")
    set(_binary "${PORTABLE_DIR}/bin/coredeck")
    set(_plugin_patterns
        "${PORTABLE_DIR}/plugins/platforms/libqxcb.so"
        "${PORTABLE_DIR}/plugins/platforms/libqwayland-egl.so"
        "${PORTABLE_DIR}/plugins/platforms/libqwayland-generic.so"
        "${PORTABLE_DIR}/bin/platforms/libqxcb.so"
        "${PORTABLE_DIR}/bin/platforms/libqwayland-egl.so"
        "${PORTABLE_DIR}/bin/platforms/libqwayland-generic.so"
        "${PORTABLE_DIR}/lib/qt6/plugins/platforms/libqxcb.so"
        "${PORTABLE_DIR}/lib/qt6/plugins/platforms/libqwayland-egl.so"
        "${PORTABLE_DIR}/lib/qt6/plugins/platforms/libqwayland-generic.so"
    )
    set(_offscreen_plugin_candidates
        "${PORTABLE_DIR}/plugins/platforms/libqoffscreen.so"
        "${PORTABLE_DIR}/bin/platforms/libqoffscreen.so"
        "${PORTABLE_DIR}/lib/qt6/plugins/platforms/libqoffscreen.so"
    )
    set(_sqlite_plugin_candidates
        "${PORTABLE_DIR}/plugins/sqldrivers/libqsqlite.so"
        "${PORTABLE_DIR}/bin/sqldrivers/libqsqlite.so"
        "${PORTABLE_DIR}/lib/qt6/plugins/sqldrivers/libqsqlite.so"
    )
    set(_wayland_platform_candidates
        "${PORTABLE_DIR}/plugins/platforms/libqwayland-egl.so"
        "${PORTABLE_DIR}/plugins/platforms/libqwayland-generic.so"
        "${PORTABLE_DIR}/bin/platforms/libqwayland-egl.so"
        "${PORTABLE_DIR}/bin/platforms/libqwayland-generic.so"
    )
    set(_wayland_shell_candidates
        "${PORTABLE_DIR}/plugins/wayland-shell-integration/libxdg-shell.so"
        "${PORTABLE_DIR}/bin/wayland-shell-integration/libxdg-shell.so"
        "${PORTABLE_DIR}/lib/qt6/plugins/wayland-shell-integration/libxdg-shell.so"
    )
endif()

if(NOT EXISTS "${_launcher}")
    message(FATAL_ERROR "Portable launcher is missing: ${_launcher}")
endif()
if(NOT EXISTS "${_binary}")
    message(FATAL_ERROR "Installed CoreDeck executable is missing: ${_binary}")
endif()

# The binary is nested under bin/, so it needs an explicit relative Qt path
# configuration to find plugins/ and qml/ when launched directly.
set(_qt_conf "${PORTABLE_DIR}/bin/qt.conf")
if(NOT EXISTS "${_qt_conf}")
    message(FATAL_ERROR "Qt runtime path configuration is missing: ${_qt_conf}")
endif()
file(READ "${_qt_conf}" _qt_conf_content)
foreach(_required_qt_path "Prefix=.." "QmlImports=qml")
    if(NOT _qt_conf_content MATCHES "${_required_qt_path}")
        message(FATAL_ERROR "Portable bin/qt.conf is missing ${_required_qt_path}")
    endif()
endforeach()
string(REGEX MATCH "Plugins=([^\r\n]+)" _plugins_match "${_qt_conf_content}")
if(NOT _plugins_match)
    message(FATAL_ERROR "Portable bin/qt.conf is missing its Plugins path")
endif()
set(_qt_plugins_dir "${PORTABLE_DIR}/${CMAKE_MATCH_1}")
if(WIN32)
    set(_qt_platform_plugin "${_qt_plugins_dir}/platforms/qwindows.dll")
else()
    set(_qt_platform_plugin "${_qt_plugins_dir}/platforms/libqxcb.so")
endif()
if(NOT EXISTS "${_qt_platform_plugin}")
    message(FATAL_ERROR "qt.conf Plugins path does not contain its platform plugin: ${_qt_platform_plugin}")
endif()

# QtQuick.Controls is imported by Main.qml. A portable package must contain
# its QML module metadata and plugin, not merely the QtQuick shared libraries.
set(_controls_qmldir "${PORTABLE_DIR}/qml/QtQuick/Controls/qmldir")
if(NOT EXISTS "${_controls_qmldir}")
    message(FATAL_ERROR "QtQuick.Controls QML module was not deployed: ${_controls_qmldir}")
endif()
file(READ "${_controls_qmldir}" _controls_qmldir_content)
if(NOT _controls_qmldir_content MATCHES "plugin[ \t]+qtquickcontrols2plugin")
    message(FATAL_ERROR "QtQuick.Controls qmldir does not declare qtquickcontrols2plugin.")
endif()
if(WIN32)
    set(_controls_plugin "${PORTABLE_DIR}/qml/QtQuick/Controls/qtquickcontrols2plugin.dll")
else()
    set(_controls_plugin "${PORTABLE_DIR}/qml/QtQuick/Controls/libqtquickcontrols2plugin.so")
endif()
if(NOT EXISTS "${_controls_plugin}")
    message(FATAL_ERROR "QtQuick.Controls QML plugin is missing: ${_controls_plugin}")
endif()

set(_plugin_found FALSE)
foreach(_plugin IN LISTS _plugin_patterns)
    if(EXISTS "${_plugin}")
        set(_plugin_found TRUE)
        break()
    endif()
endforeach()
if(NOT _plugin_found)
    message(FATAL_ERROR "No Qt platform plugin was deployed into the portable tree.")
endif()

set(_offscreen_found FALSE)
foreach(_offscreen IN LISTS _offscreen_plugin_candidates)
    if(EXISTS "${_offscreen}")
        set(_offscreen_found TRUE)
        break()
    endif()
endforeach()
if(NOT _offscreen_found)
    message(FATAL_ERROR "Qt offscreen platform plugin was not deployed; the portable QML startup test cannot run headlessly.")
endif()

if(WIN32)
    set(_sqlite_found FALSE)
    foreach(_sqlite IN LISTS _sqlite_plugin_candidates)
        if(EXISTS "${_sqlite}")
            set(_sqlite_found TRUE)
            break()
        endif()
    endforeach()
    if(NOT _sqlite_found)
        message(FATAL_ERROR "Qt SQLite driver plugin was not deployed into the portable tree.")
    endif()
else()
    set(_sqlite_found FALSE)
    foreach(_sqlite IN LISTS _sqlite_plugin_candidates)
        if(EXISTS "${_sqlite}")
            set(_sqlite_found TRUE)
            break()
        endif()
    endforeach()
    if(NOT _sqlite_found)
        message(FATAL_ERROR "Qt SQLite driver plugin was not deployed into the portable tree.")
    endif()
endif()

# The portable launcher explicitly selects xcb; optional Wayland plugins are unused.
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
