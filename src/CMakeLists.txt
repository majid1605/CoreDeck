# CoreDeck source subdirectory
# This file defines the coredeck_domain library and the coredeck executable

# Domain models
add_library(coredeck_domain
    domain/instance.h
    domain/dns_policy.h
    domain/dns_policy.cpp
    domain/tor_service.h
    domain/profile.h
)

target_include_directories(coredeck_domain PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(coredeck_domain PUBLIC Qt6::Core Qt6::Network)

# Application layer
target_sources(coredeck_domain PRIVATE
    application/instance_registry.cpp
    application/instance_registry.h
    application/ui_preferences.cpp
    application/profile_defaults.cpp
    application/profile_defaults.h
    application/ui_preferences.h
    application/instance_dependency_graph.h
    application/connection_intelligence.cpp
    application/connection_intelligence.h
    application/port_allocator.cpp
    application/port_allocator.h
)

# Infrastructure layer
target_sources(coredeck_domain PRIVATE
    infrastructure/database_connection.cpp
    infrastructure/database_connection.h
    infrastructure/database_backup_service.cpp
    infrastructure/database_backup_service.h
    infrastructure/credential_key.cpp
    infrastructure/credential_key.h
    infrastructure/instance_repository.cpp
    infrastructure/instance_repository.h
    infrastructure/tor_service_repository.cpp
    infrastructure/tor_service_repository.h
    infrastructure/profile_repository.cpp
    infrastructure/profile_repository.h
    infrastructure/secret_box.cpp
    infrastructure/secret_box.h
    infrastructure/storage_paths.cpp
    infrastructure/storage_paths.h
)

# Core adapters
target_sources(coredeck_domain PRIVATE
    core/core_adapter.h
    core/core_capability_registry.cpp
    core/core_capability_registry.h
    core/xray_adapter.cpp
    core/xray_adapter.h
    core/xray_config_builder.cpp
    core/xray_config_builder.h
    core/listen_policy.h
    core/subscription_fetch_policy.h
    core/xray_config_importer.cpp
    core/xray_config_importer.h
    core/singbox_adapter.cpp
    core/singbox_adapter.h
    core/singbox_runtime_info.cpp
    core/singbox_runtime_info.h
    core/singbox_config_builder.cpp
    core/singbox_config_builder.h
    core/share_link_parser.cpp
    core/share_link_parser.h
    core/wireguard_config_importer.cpp
    core/wireguard_config_importer.h
    core/subscription_payload_decoder.cpp
    core/subscription_payload_decoder.h
    core/chain_server_resolver.h
    core/core_validation_command.h
    core/core_validation_runner.cpp
    core/core_validation_runner.h
    core/tor_config_builder.cpp
    core/tor_config_builder.h
)

# Runtime layer
target_sources(coredeck_domain PRIVATE
    runtime/core_process.cpp
    runtime/core_process.h
    runtime/core_process_manager.cpp
    runtime/core_process_manager.h
    runtime/tor_process_cleanup.cpp
    runtime/tor_process_cleanup.h
    runtime/tor_exit_check.cpp
    runtime/tor_exit_check.h
    runtime/latency_probe.cpp
    runtime/latency_probe.h
    runtime/rotating_log.cpp
    runtime/rotating_log.h
    runtime/process_stats.cpp
    runtime/process_stats.h
    runtime/tor_bridge_scanner.cpp
    runtime/tor_bridge_scanner.h
    runtime/tor_bridge_source_client.cpp
    runtime/tor_bridge_source_client.h
    runtime/tor_control_client.cpp
    runtime/tor_control_client.h
    runtime/warp_manager.cpp
    runtime/warp_manager.h
    runtime/warp_endpoint_scanner.cpp
    runtime/warp_endpoint_scanner.h
)

target_link_libraries(coredeck_domain PUBLIC Qt6::Core Qt6::Sql Qt6::Network OpenSSL::Crypto)
if(WIN32)
    target_link_libraries(coredeck_domain PRIVATE Psapi Crypt32)
elseif(APPLE)
    target_link_libraries(coredeck_domain PRIVATE "-framework Security" "-framework CoreFoundation")
endif()

# Main executable
qt_add_executable(coredeck
    main.cpp
    ui/filereader.h
    ui/application_controller.cpp
    ui/language_manager.cpp
    ui/language_manager.h
    ui/application_controller_backup.cpp
    ui/application_controller_view_state.cpp
    ui/application_controller_preferences.cpp
    ui/application_controller_profiles.cpp
    ui/application_controller_models.cpp
    ui/application_controller_cores.cpp
    ui/application_controller_warp.cpp
    ui/application_controller_logs.cpp
    ui/application_controller_settings.cpp
    ui/application_controller_traffic.cpp
    ui/application_controller_ui.cpp
    ui/application_controller_instances.cpp
    ui/application_controller_servers.cpp
    ui/application_controller.h
    ui/json_syntax_highlighter.cpp
    ui/json_syntax_highlighter.h
    core/core_release_manager.cpp
    core/core_release_manager.h
)

target_link_libraries(coredeck PRIVATE
    coredeck_domain
    Qt6::Quick
    Qt6::Qml
    Qt6::QuickControls2
    Qt6::QuickDialogs2
    Qt6::Gui
    Qt6::Concurrent
)

set_source_files_properties(ui/qml/theme/Theme.qml ui/qml/state/App.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

set_source_files_properties(ui/qml/Main.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/Main.qml)
set_source_files_properties(ui/qml/components/ActionButton.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/components/ActionButton.qml)
set_source_files_properties(ui/qml/components/CoreBadge.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/components/CoreBadge.qml)
set_source_files_properties(ui/qml/components/ServerTableCard.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/components/ServerTableCard.qml)
set_source_files_properties(ui/qml/components/StatusDot.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/components/StatusDot.qml)
set_source_files_properties(ui/qml/dialogs/InfoDialog.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/dialogs/InfoDialog.qml)
set_source_files_properties(ui/qml/dialogs/NewInstanceDialog.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/dialogs/NewInstanceDialog.qml)
set_source_files_properties(ui/qml/dialogs/NewProfileDialog.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/dialogs/NewProfileDialog.qml)
set_source_files_properties(ui/qml/layout/AppStatusBar.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/layout/AppStatusBar.qml)
set_source_files_properties(ui/qml/layout/Sidebar.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/layout/Sidebar.qml)
set_source_files_properties(ui/qml/state/App.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/state/App.qml)
set_source_files_properties(ui/qml/theme/Theme.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/theme/Theme.qml)
set_source_files_properties(ui/qml/views/CoreManagerView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/CoreManagerView.qml)
set_source_files_properties(ui/qml/views/DashboardView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/DashboardView.qml)
set_source_files_properties(ui/qml/views/HelpView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/HelpView.qml)
set_source_files_properties(ui/qml/views/AboutView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/AboutView.qml)
set_source_files_properties(ui/qml/views/InstanceManagerView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/InstanceManagerView.qml)
set_source_files_properties(ui/qml/views/LogsView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/LogsView.qml)
set_source_files_properties(ui/qml/views/ProfileManagerView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/ProfileManagerView.qml)
set_source_files_properties(ui/qml/views/SettingsView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/SettingsView.qml)
set_source_files_properties(ui/qml/views/StatisticsView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/StatisticsView.qml)
set_source_files_properties(ui/qml/views/TrafficView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/TrafficView.qml)
set_source_files_properties(ui/qml/views/TorServiceView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/TorServiceView.qml)
set_source_files_properties(ui/qml/views/WarpManagerView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/WarpManagerView.qml)

set_source_files_properties(ui/qml/views/ConfigEditorView.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/views/ConfigEditorView.qml)
set_source_files_properties(ui/qml/dialogs/ChainDialog.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/dialogs/ChainDialog.qml)
set_source_files_properties(ui/qml/tray.png PROPERTIES QT_RESOURCE_ALIAS ui/qml/tray.png)
set_source_files_properties(ui/qml/components/Card.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/components/Card.qml)
set_source_files_properties(ui/qml/components/HelpHint.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/components/HelpHint.qml)
set_source_files_properties(ui/qml/dialogs/ServerEditorDialog.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/dialogs/ServerEditorDialog.qml)
set_source_files_properties(ui/qml/components/Stat.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/components/Stat.qml)
set_source_files_properties(ui/qml/components/Spark.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/components/Spark.qml)
set_source_files_properties(ui/qml/dialogs/ServerPicker.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/dialogs/ServerPicker.qml)
set_source_files_properties(ui/qml/dialogs/ApiResultDialog.qml PROPERTIES QT_RESOURCE_ALIAS ui/qml/dialogs/ApiResultDialog.qml)
# QTP0004 creates qmldir redirects for QML source subdirectories. Keep the
# resource aliases aligned with the source tree so those redirects match.
if(Qt6_VERSION VERSION_GREATER_EQUAL "6.8")
    qt_policy(SET QTP0004 NEW)
endif()

qt_add_qml_module(coredeck
    URI CoreDeck
    VERSION 1.0
    RESOURCE_PREFIX "/"
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/CoreDeck"
    RESOURCES ui/qml/tray.png
    QML_FILES
        ui/qml/Main.qml
        ui/qml/dialogs/ApiResultDialog.qml
        ui/qml/dialogs/ServerPicker.qml
        ui/qml/components/Spark.qml
        ui/qml/components/Stat.qml
        ui/qml/dialogs/ServerEditorDialog.qml
        ui/qml/components/Card.qml
        ui/qml/components/HelpHint.qml
        ui/qml/dialogs/ChainDialog.qml
        ui/qml/views/ConfigEditorView.qml
        ui/qml/components/ActionButton.qml
        ui/qml/components/CoreBadge.qml
        ui/qml/components/ServerTableCard.qml
        ui/qml/components/StatusDot.qml
        ui/qml/dialogs/ConfirmDialog.qml
        ui/qml/dialogs/InfoDialog.qml
        ui/qml/dialogs/NewInstanceDialog.qml
        ui/qml/dialogs/NewProfileDialog.qml
        ui/qml/layout/AppStatusBar.qml
        ui/qml/layout/Sidebar.qml
        ui/qml/state/App.qml
        ui/qml/theme/Theme.qml
        ui/qml/views/CoreManagerView.qml
        ui/qml/views/DashboardView.qml
        ui/qml/views/HelpView.qml
        ui/qml/views/AboutView.qml
        ui/qml/views/InstanceManagerView.qml
        ui/qml/views/LogsView.qml
        ui/qml/views/ProfileManagerView.qml
        ui/qml/views/SettingsView.qml
        ui/qml/views/StatisticsView.qml
        ui/qml/views/TrafficView.qml
        ui/qml/views/TorServiceView.qml
        ui/qml/views/WarpManagerView.qml
)

# Import QML plugins for static linking
qt_import_qml_plugins(coredeck)

# Runtime plugins
set(_coredeck_runtime_plugins)
foreach(_plugin_target
    Qt6::QSQLiteDriverPlugin
    Qt6::QWindowsIntegrationPlugin
    Qt6::QXcbIntegrationPlugin
    Qt6::QWaylandIntegrationPlugin
    Qt6::QWaylandXdgShellIntegrationPlugin
    Qt6::QOffscreenIntegrationPlugin
)
    if(TARGET ${_plugin_target})
        list(APPEND _coredeck_runtime_plugins ${_plugin_target})
    endif()
endforeach()
if(_coredeck_runtime_plugins)
    qt_import_plugins(coredeck INCLUDE ${_coredeck_runtime_plugins})
endif()

# Install the QML application into the standard Qt deployment layout.
include(GNUInstallDirs)
install(TARGETS coredeck
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES "${PROJECT_SOURCE_DIR}/LICENSE"
    DESTINATION licenses
    RENAME CoreDeck-LICENSE.txt
)
install(FILES
    "${PROJECT_SOURCE_DIR}/docs/packaging/licenses/LGPL-3.0-only.txt"
    "${PROJECT_SOURCE_DIR}/docs/packaging/licenses/THIRD_PARTY_NOTICES.txt"
    DESTINATION licenses
)
install(FILES
    "${PROJECT_SOURCE_DIR}/docs/packaging/README-PORTABLE.txt"
    "${PROJECT_SOURCE_DIR}/docs/packaging/portable.mode"
    DESTINATION .
)

# Deploy Qt runtime libraries, platform plugins, and imported QML modules
# (including QtQuick.Controls).
if(COREDECK_BUILD_PORTABLE)
    if(Qt6_VERSION VERSION_GREATER_EQUAL "6.5")
        qt_generate_deploy_qml_app_script(
            TARGET coredeck
            OUTPUT_SCRIPT coredeck_qml_deploy_script
            NO_UNSUPPORTED_PLATFORM_ERROR
            DEPLOY_USER_QML_MODULES_ON_UNSUPPORTED_PLATFORM
        )
    else()
        qt_generate_deploy_qml_app_script(
            TARGET coredeck
            FILENAME_VARIABLE coredeck_qml_deploy_script
            NO_UNSUPPORTED_PLATFORM_ERROR
            DEPLOY_USER_QML_MODULES_ON_UNSUPPORTED_PLATFORM
        )
    endif()
    install(SCRIPT "${coredeck_qml_deploy_script}")
endif()

# Add the portable launcher and isolated data directories after Qt deployment.
# Qt6_DIR is typically <prefix>/lib/cmake/Qt6.
# - System Qt (Debian/Ubuntu): plugins at <prefix>/lib/qt6/plugins
#   = <Qt6_DIR>/../../../lib/qt6/plugins
# - Qt SDK: plugins at <prefix>/plugins
#   = <Qt6_DIR>/../../../plugins
# Debian/Ubuntu install Qt plugins at <prefix>/lib/<triplet>/qt6/plugins,
# while Arch-style system installs and SDKs use different relative layouts.
get_filename_component(_qt_plugins_candidate0 "${Qt6_DIR}/../../qt6/plugins" ABSOLUTE)
get_filename_component(_qt_plugins_candidate1 "${Qt6_DIR}/../../../lib/qt6/plugins" ABSOLUTE)
get_filename_component(_qt_plugins_candidate2 "${Qt6_DIR}/../../../plugins" ABSOLUTE)
if(EXISTS "${_qt_plugins_candidate0}")
    set(COREDECK_QT_PLUGINS_DIR "${_qt_plugins_candidate0}")
elseif(EXISTS "${_qt_plugins_candidate1}")
    set(COREDECK_QT_PLUGINS_DIR "${_qt_plugins_candidate1}")
elseif(EXISTS "${_qt_plugins_candidate2}")
    set(COREDECK_QT_PLUGINS_DIR "${_qt_plugins_candidate2}")
else()
    message(WARNING "Could not find Qt plugins directory. Tried: ${_qt_plugins_candidate0}, ${_qt_plugins_candidate1}, and ${_qt_plugins_candidate2}")
    set(COREDECK_QT_PLUGINS_DIR "${_qt_plugins_candidate0}")
endif()
# Resolve the Qt QML import root at configure time. Some Linux Qt
# packages do not deploy QtQuick.Controls through the generated app script
# when the module plugin is linked statically, so FinalizePortable.cmake
# needs a reliable source location for its missing-module fallback.
find_path(COREDECK_QT_QML_DIR
    NAMES QtQuick/Controls/qmldir
    HINTS
        "${Qt6_DIR}/../../qt6/qml"
        "${Qt6_DIR}/../../../lib/qt6/qml"
        "${Qt6_DIR}/../../../qml"
        "${Qt6_DIR}/../../../../qml"
        "${Qt6_DIR}/../../../../lib/qt6/qml"
)
if(NOT COREDECK_QT_QML_DIR)
    message(WARNING "Could not locate the Qt QML import directory; portable finalization will rely on Qt's deployment script.")
endif()

configure_file(
    "${PROJECT_SOURCE_DIR}/cmake/FinalizePortable.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/FinalizePortable.cmake"
    @ONLY
)

file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file(
    "${PROJECT_SOURCE_DIR}/cmake/version.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/version.h"
    @ONLY
)
target_include_directories(coredeck PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/FinalizePortable.cmake")

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()


qt_add_translations(coredeck
    TS_FILES
        ${PROJECT_SOURCE_DIR}/translations/coredeck_fa.ts
        ${PROJECT_SOURCE_DIR}/translations/coredeck_ru.ts
        ${PROJECT_SOURCE_DIR}/translations/coredeck_zh_CN.ts
    RESOURCE_PREFIX "/i18n"
)
