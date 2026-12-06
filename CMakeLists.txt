cmake_minimum_required(VERSION 3.21)
project(CoreDeck VERSION 0.1.0 LANGUAGES CXX)

# Qt initializes its generated deployment-support configuration while the
# Qt6 package is loaded. Set this before find_package(Qt6), otherwise the
# install-time script keeps using file(RPATH_SET) even when patchelf exists.
if(UNIX AND NOT APPLE)
    find_program(COREDECK_PATCHELF_EXECUTABLE patchelf)
    if(COREDECK_PATCHELF_EXECUTABLE)
        set(QT_DEPLOY_USE_PATCHELF ON CACHE BOOL "Use patchelf for Qt ELF deployment" FORCE)
        message(STATUS "CoreDeck portable deployment: using patchelf for ELF RPATH updates")
    else()
        message(WARNING "patchelf was not found; Qt deployment may fail on distro plugins without an existing RPATH")
    endif()
endif()

# Portable output is intended for use, not debugging. Default single-config
# generators to Release while still allowing an explicit Debug build.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Sql Network Test Quick Qml QuickControls2)
# Keep QML module resources under the stable :/qt/qml/<URI>/ prefix used by QQmlApplicationEngine.
qt_policy(SET QTP0001 NEW)
# Wayland shell integrations are separate Qt plugins. Load the optional module
# when present so the deployment tool can import and bundle xdg-shell alongside
# the Wayland QPA platform plugin. Windows and X11-only builds remain supported.
find_package(Qt6 COMPONENTS WaylandClient QUIET)
qt_standard_project_setup()

add_library(coredeck_domain
    src/domain/instance.h
    src/domain/profile.h
    src/application/instance_registry.h
    src/application/instance_registry.cpp
    src/application/port_allocator.h
    src/application/port_allocator.cpp
    src/core/core_adapter.h
    src/core/xray_adapter.h
    src/core/xray_adapter.cpp
    src/core/xray_config_builder.h
    src/core/xray_config_builder.cpp
    src/core/singbox_adapter.h
    src/core/singbox_adapter.cpp
    src/core/singbox_config_builder.h
    src/core/singbox_config_builder.cpp
    src/core/share_link_parser.h
    src/core/share_link_parser.cpp
    src/core/subscription_payload_decoder.h
    src/core/subscription_payload_decoder.cpp
    src/runtime/core_process.h
    src/runtime/core_process.cpp
    src/runtime/core_process_manager.h
    src/runtime/core_process_manager.cpp
    src/runtime/rotating_log.h
    src/runtime/rotating_log.cpp
    src/runtime/latency_probe.h
    src/runtime/latency_probe.cpp
    src/infrastructure/instance_repository.h
    src/infrastructure/instance_repository.cpp
    src/infrastructure/profile_repository.h
    src/infrastructure/profile_repository.cpp
    src/infrastructure/storage_paths.h
    src/infrastructure/storage_paths.cpp
    src/infrastructure/database_connection.h
    src/infrastructure/database_connection.cpp
)
target_include_directories(coredeck_domain PUBLIC src)
target_link_libraries(coredeck_domain PUBLIC Qt6::Core Qt6::Sql Qt6::Network)

qt_add_executable(coredeck
    src/main.cpp
    src/ui/main_window.h
    src/ui/main_window.cpp
    src/core/core_release_manager.h
    src/core/core_release_manager.cpp
)
target_link_libraries(coredeck PRIVATE coredeck_domain Qt6::Widgets Qt6::Quick Qt6::Qml Qt6::QuickControls2)

set_source_files_properties(
    src/ui/qml/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml
)
set_source_files_properties(
    src/ui/qml/InstanceCard.qml PROPERTIES QT_RESOURCE_ALIAS InstanceCard.qml
)
set_source_files_properties(
    src/ui/qml/ChainBuilderDialog.qml PROPERTIES QT_RESOURCE_ALIAS ChainBuilderDialog.qml
)
set_source_files_properties(
    src/ui/qml/ServerEditorDialog.qml PROPERTIES QT_RESOURCE_ALIAS ServerEditorDialog.qml
)
set_source_files_properties(
    src/ui/qml/LocalHopDialog.qml PROPERTIES QT_RESOURCE_ALIAS LocalHopDialog.qml
)
set_source_files_properties(
    src/ui/qml/ImportServersDialog.qml PROPERTIES QT_RESOURCE_ALIAS ImportServersDialog.qml
)

qt_add_qml_module(coredeck
    URI CoreDeck
    VERSION 1.0
    QML_FILES
        src/ui/qml/Main.qml
        src/ui/qml/SidebarNavItem.qml
        src/ui/qml/CoreDeckMenu.qml
        src/ui/qml/CoreDeckMenuItem.qml
        src/ui/qml/CoreDeckMenuSeparator.qml
        src/ui/qml/CoreDeckSubmenu.qml
        src/ui/qml/InstanceCard.qml
        src/ui/qml/InstanceContextMenu.qml
        src/ui/qml/ChainBuilderDialog.qml
        src/ui/qml/ServerEditorDialog.qml
        src/ui/qml/LocalHopDialog.qml
        src/ui/qml/ImportServersDialog.qml
)

# The QML module is linked into the executable as a static plugin on portable
# builds. Import it explicitly so its compiled resources (including Main.qml)
# are registered before QQmlApplicationEngine loads qrc:/qt/qml/CoreDeck/Main.qml.
qt_import_qml_plugins(coredeck)

# The application loads the SQLite driver and platform integration dynamically.
# Make these plugins explicit so Qt's install-time deployment script copies them.
set(_coredeck_runtime_plugins)
# Qt plugin imported-target names vary between distro Qt packages and
# the official Qt SDK. Keep deployment portable across both: import plugins
# when the package exports their targets; the platform deployment tool also
# scans the executable's Qt module dependencies.
foreach(_plugin_target
    Qt6::QSQLiteDriverPlugin
    Qt6::QWindowsIntegrationPlugin
    Qt6::QXcbIntegrationPlugin
    Qt6::QWaylandIntegrationPlugin
    Qt6::QWaylandXdgShellIntegrationPlugin
)
    if(TARGET ${_plugin_target})
        list(APPEND _coredeck_runtime_plugins ${_plugin_target})
    endif()
endforeach()
if(_coredeck_runtime_plugins)
    qt_import_plugins(coredeck INCLUDE ${_coredeck_runtime_plugins})
endif()

# The portable bundle is a first-class build output, not a CI-only assembly.
# Core binaries are excluded by default to keep downloads small; users supply their own cores.
option(COREDECK_FETCH_XRAY "Download checksum-verified Xray v26.11.9 when no local core is found" OFF)
set(COREDECK_XRAY_EXECUTABLE "" CACHE FILEPATH "Optional Xray executable to bundle")
set(COREDECK_XRAY_LICENSE "" CACHE FILEPATH "Optional Xray license file to bundle")
# No automatic core discovery or download: the portable package stays core-free by default.

if(COREDECK_XRAY_EXECUTABLE)
    if(NOT EXISTS "${COREDECK_XRAY_EXECUTABLE}")
        message(FATAL_ERROR "COREDECK_XRAY_EXECUTABLE does not exist: ${COREDECK_XRAY_EXECUTABLE}")
    endif()
    execute_process(
        COMMAND "${COREDECK_XRAY_EXECUTABLE}" version
        RESULT_VARIABLE _coredeck_xray_result
        OUTPUT_VARIABLE _coredeck_xray_version
        ERROR_VARIABLE _coredeck_xray_error
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    if(NOT _coredeck_xray_result EQUAL 0)
        message(FATAL_ERROR "The configured Xray executable failed its version check: ${_coredeck_xray_error}")
    endif()
    message(STATUS "Xray core selected for portable package: ${_coredeck_xray_version}")
endif()

include(GNUInstallDirs)
get_filename_component(_coredeck_qt_prefix "${Qt6_DIR}/../../.." ABSOLUTE)
# Official Qt SDKs usually install plugins in <prefix>/plugins, while
# distribution packages such as Arch Linux use <prefix>/lib/qt6/plugins.
if(EXISTS "${_coredeck_qt_prefix}/lib/qt6/plugins")
    set(COREDECK_QT_PLUGIN_DIR "${_coredeck_qt_prefix}/lib/qt6/plugins")
else()
    set(COREDECK_QT_PLUGIN_DIR "${_coredeck_qt_prefix}/plugins")
endif()
install(TARGETS coredeck
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION .
)

# Qt's official deployment script collects the Qt libraries, platform plugins,
# and non-system runtime dependencies for the host platform.
#
# This is a QML application: the QML-aware deploy script is required to
# scan imports such as QtQuick.Controls and copy their runtime modules/plugins.
# The generic app script only deploys native runtime dependencies.
qt_generate_deploy_qml_app_script(
    TARGET coredeck
    OUTPUT_SCRIPT coredeck_deploy_script
    NO_TRANSLATIONS
)
install(SCRIPT ${coredeck_deploy_script})

# Qt 6.8's Windows QML deploy step can omit the root QtQuick.Controls
# extension DLL when the QML plugin is imported by the executable. Deploy it
# explicitly beside its qmldir; the runtime dependencies are handled above.
if(WIN32)
    set(_coredeck_controls_qml_plugin
        "${_coredeck_qt_prefix}/qml/QtQuick/Controls/qtquickcontrols2plugin.dll")
    if(NOT EXISTS "${_coredeck_controls_qml_plugin}")
        message(FATAL_ERROR
            "QtQuick.Controls plugin is missing from the selected Qt SDK: ${_coredeck_controls_qml_plugin}")
    endif()
    install(FILES "${_coredeck_controls_qml_plugin}"
        DESTINATION qml/QtQuick/Controls)
endif()

install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/packaging/portable.mode"
    "${CMAKE_CURRENT_SOURCE_DIR}/packaging/README-PORTABLE.txt"
    DESTINATION .
)
install(DIRECTORY DESTINATION cores)
install(DIRECTORY DESTINATION data)
install(DIRECTORY DESTINATION data/instances)
install(DIRECTORY DESTINATION data/backups)
install(DIRECTORY DESTINATION data/settings)
install(DIRECTORY DESTINATION licenses)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FinalizePortable.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/FinalizePortable.cmake"
    @ONLY
)
install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/FinalizePortable.cmake")

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
    add_test(
        NAME portable_layout
        COMMAND ${CMAKE_COMMAND}
            "-DPORTABLE_DIR=${CMAKE_BINARY_DIR}/dist/CoreDeck-Portable"
            "-DPORTABLE_XRAY_REQUIRED=$<BOOL:${COREDECK_XRAY_EXECUTABLE}>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/verify_portable_layout.cmake"
    )
endif()

# Every normal build also refreshes dist/CoreDeck-Portable. This keeps local
# Arch/Windows builds identical to the package staging used by release CI.
set(COREDECK_PORTABLE_DIR "${CMAKE_BINARY_DIR}/dist/CoreDeck-Portable")
add_custom_target(coredeck_portable ALL
    # Refresh immutable runtime files but never delete the user's portable data.
    COMMAND "${CMAKE_COMMAND}" -E rm -rf
        "${COREDECK_PORTABLE_DIR}/bin"
        "${COREDECK_PORTABLE_DIR}/lib"
        "${COREDECK_PORTABLE_DIR}/plugins"
        "${COREDECK_PORTABLE_DIR}/qml"
        "${COREDECK_PORTABLE_DIR}/cores"
        "${COREDECK_PORTABLE_DIR}/licenses"
    COMMAND "${CMAKE_COMMAND}" -E rm -f
        "${COREDECK_PORTABLE_DIR}/CoreDeck"
        "${COREDECK_PORTABLE_DIR}/CoreDeck.cmd"
        "${COREDECK_PORTABLE_DIR}/portable.mode"
        "${COREDECK_PORTABLE_DIR}/README-PORTABLE.txt"
    COMMAND "${CMAKE_COMMAND}" --install "${CMAKE_BINARY_DIR}"
        --config "$<CONFIG>"
        --prefix "${COREDECK_PORTABLE_DIR}"
    DEPENDS coredeck
    COMMENT "Assembling self-contained CoreDeck portable directory"
    VERBATIM
)
add_custom_target(portable DEPENDS coredeck_portable)
