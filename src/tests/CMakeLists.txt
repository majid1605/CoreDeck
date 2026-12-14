# CoreDeck test suite
# Tests are organized into unit/, integration/, qml/, and fixtures/ subdirectories

# Unit tests
qt_add_executable(test_instance_registry unit/test_instance_registry.cpp)
target_link_libraries(test_instance_registry PRIVATE coredeck_domain Qt6::Test)
add_test(NAME instance_registry COMMAND test_instance_registry)

qt_add_executable(test_instance_repository unit/test_instance_repository.cpp)
target_link_libraries(test_instance_repository PRIVATE coredeck_domain Qt6::Test)
add_test(NAME instance_repository COMMAND test_instance_repository)

qt_add_executable(test_port_allocator unit/test_port_allocator.cpp)
target_link_libraries(test_port_allocator PRIVATE coredeck_domain Qt6::Test)
add_test(NAME port_allocator COMMAND test_port_allocator)

qt_add_executable(test_xray_adapter unit/test_xray_adapter.cpp)
target_link_libraries(test_xray_adapter PRIVATE coredeck_domain Qt6::Test)
add_test(NAME xray_adapter COMMAND test_xray_adapter)

qt_add_executable(test_xray_config_builder
    unit/test_xray_config_builder.cpp
    unit/test_xray_config_builder.h
)
target_link_libraries(test_xray_config_builder PRIVATE coredeck_domain Qt6::Test)
add_test(NAME xray_config_builder COMMAND test_xray_config_builder)

qt_add_executable(test_singbox_config_builder unit/test_singbox_config_builder.cpp)
target_link_libraries(test_singbox_config_builder PRIVATE coredeck_domain Qt6::Test)
add_test(NAME singbox_config_builder COMMAND test_singbox_config_builder)

qt_add_executable(test_storage_paths unit/test_storage_paths.cpp)
target_link_libraries(test_storage_paths PRIVATE coredeck_domain Qt6::Test)
add_test(NAME storage_paths COMMAND test_storage_paths)

qt_add_executable(test_database_connection unit/test_database_connection.cpp)
target_link_libraries(test_database_connection PRIVATE coredeck_domain Qt6::Test Qt6::Sql)
add_test(NAME database_connection COMMAND test_database_connection)

qt_add_executable(test_rotating_log unit/test_rotating_log.cpp)
target_link_libraries(test_rotating_log PRIVATE coredeck_domain Qt6::Test)
add_test(NAME rotating_log COMMAND test_rotating_log)

qt_add_executable(test_share_link_parser unit/test_share_link_parser.cpp)
target_link_libraries(test_share_link_parser PRIVATE coredeck_domain Qt6::Test)
add_test(NAME share_link_parser COMMAND test_share_link_parser)

qt_add_executable(test_subscription_payload_decoder unit/test_subscription_payload_decoder.cpp)
target_include_directories(test_subscription_payload_decoder PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(test_subscription_payload_decoder PRIVATE coredeck_domain Qt6::Core Qt6::Test)
add_test(NAME subscription_payload_decoder COMMAND test_subscription_payload_decoder)

qt_add_executable(test_core_release_manager unit/test_core_release_manager.cpp ../core/core_release_manager.cpp ../core/core_release_manager.h)
target_include_directories(test_core_release_manager PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(test_core_release_manager PRIVATE Qt6::Network Qt6::Test)
add_test(NAME core_release_manager COMMAND test_core_release_manager)

# Integration tests
qt_add_executable(test_xray_multi_instance_smoke integration/test_xray_multi_instance_smoke.cpp)
target_link_libraries(test_xray_multi_instance_smoke PRIVATE coredeck_domain Qt6::Test Qt6::Network)
add_test(NAME xray_multi_instance_smoke COMMAND test_xray_multi_instance_smoke)
set_tests_properties(xray_multi_instance_smoke PROPERTIES TIMEOUT 60)

qt_add_executable(test_singbox_traffic_api_smoke integration/test_singbox_traffic_api_smoke.cpp)
target_link_libraries(test_singbox_traffic_api_smoke PRIVATE coredeck_domain Qt6::Test Qt6::Network)
add_test(NAME singbox_traffic_api_smoke COMMAND test_singbox_traffic_api_smoke)
set_tests_properties(singbox_traffic_api_smoke PROPERTIES TIMEOUT 70)

# Core process and latency tests
qt_add_executable(test_core_process_manager unit/test_core_process_manager.cpp)
target_link_libraries(test_core_process_manager PRIVATE coredeck_domain Qt6::Test)
add_test(NAME core_process_manager COMMAND test_core_process_manager)
set_tests_properties(core_process_manager PROPERTIES ENVIRONMENT "COREDECK_PROCESS_FIXTURE=$<TARGET_FILE:coredeck_process_fixture>")

qt_add_executable(test_latency_probe unit/test_latency_probe.cpp)
target_link_libraries(test_latency_probe PRIVATE coredeck_domain Qt6::Test)
add_test(NAME latency_probe COMMAND test_latency_probe)

qt_add_executable(test_profile_repository unit/test_profile_repository.cpp)
target_link_libraries(test_profile_repository PRIVATE coredeck_domain Qt6::Test)
add_test(NAME profile_repository COMMAND test_profile_repository)

qt_add_executable(test_chain_server_resolver unit/test_chain_server_resolver.cpp)
target_link_libraries(test_chain_server_resolver PRIVATE coredeck_domain Qt6::Test)
add_test(NAME chain_server_resolver COMMAND test_chain_server_resolver)

qt_add_executable(test_singbox_traffic_parser unit/test_singbox_traffic_parser.cpp)
target_link_libraries(test_singbox_traffic_parser PRIVATE coredeck_domain Qt6::Test)
add_test(NAME singbox_traffic_parser COMMAND test_singbox_traffic_parser)

qt_add_executable(test_xray_config_importer unit/test_xray_config_importer.cpp)
target_link_libraries(test_xray_config_importer PRIVATE coredeck_domain Qt6::Test)
add_test(NAME xray_config_importer COMMAND test_xray_config_importer)

qt_add_executable(test_application_controller_import
    unit/test_application_controller_import.cpp
    unit/test_application_controller_import.h
    ../ui/application_controller.cpp
    ../ui/application_controller.h
    ../core/core_release_manager.cpp
    ../core/core_release_manager.h
)
target_include_directories(test_application_controller_import PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../ui ${CMAKE_CURRENT_SOURCE_DIR}/../core)
target_link_libraries(test_application_controller_import PRIVATE coredeck_domain Qt6::Test Qt6::Sql Qt6::Network Qt6::Qml Qt6::Gui)
add_test(NAME application_controller_import COMMAND test_application_controller_import)

qt_add_executable(test_instance_actions unit/test_instance_actions.cpp)
target_include_directories(test_instance_actions PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(test_instance_actions PRIVATE Qt6::Test)
add_test(NAME instance_actions COMMAND test_instance_actions)

qt_add_executable(test_core_validation_command unit/test_core_validation_command.cpp)
target_include_directories(test_core_validation_command PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(test_core_validation_command PRIVATE Qt6::Test)
add_test(NAME core_validation_command COMMAND test_core_validation_command)

qt_add_executable(test_dashboard_layout unit/test_dashboard_layout.cpp)
target_include_directories(test_dashboard_layout PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(test_dashboard_layout PRIVATE Qt6::Test)
add_test(NAME dashboard_layout COMMAND test_dashboard_layout)

qt_add_executable(test_tor_config_builder unit/test_tor_config_builder.cpp)
target_link_libraries(test_tor_config_builder PRIVATE coredeck_domain Qt6::Test)
add_test(NAME tor_config_builder COMMAND test_tor_config_builder)

qt_add_executable(test_tor_bridge_scanner unit/test_tor_bridge_scanner.cpp)
target_link_libraries(test_tor_bridge_scanner PRIVATE coredeck_domain Qt6::Test Qt6::Network)
add_test(NAME tor_bridge_scanner COMMAND test_tor_bridge_scanner)

qt_add_executable(test_instance_dependency_graph unit/test_instance_dependency_graph.cpp)
target_link_libraries(test_instance_dependency_graph PRIVATE coredeck_domain Qt6::Test)
add_test(NAME instance_dependency_graph COMMAND test_instance_dependency_graph)

qt_add_executable(test_tor_control_client unit/test_tor_control_client.cpp)
target_link_libraries(test_tor_control_client PRIVATE coredeck_domain Qt6::Test Qt6::Network)
add_test(NAME tor_control_client COMMAND test_tor_control_client)

# Fixtures and helper executables
add_executable(coredeck_process_fixture fixtures/process_fixture.cpp)
target_link_libraries(coredeck_process_fixture PRIVATE Qt6::Core)

add_executable(coredeck_xray_smoke_config fixtures/generate_xray_smoke_config.cpp)
target_link_libraries(coredeck_xray_smoke_config PRIVATE coredeck_domain Qt6::Core)

add_executable(coredeck_singbox_smoke_config fixtures/generate_singbox_smoke_config.cpp)
target_link_libraries(coredeck_singbox_smoke_config PRIVATE coredeck_domain Qt6::Core)

# Portable layout verification test
if(COREDECK_XRAY_EXECUTABLE)
    set(COREDECK_XRAY_SMOKE_CONFIG "${CMAKE_BINARY_DIR}/xray-smoke.json")
    add_test(NAME xray_smoke_generate
        COMMAND $<TARGET_FILE:coredeck_xray_smoke_config> "${COREDECK_XRAY_SMOKE_CONFIG}")
    add_test(NAME xray_smoke_validate
        COMMAND "${COREDECK_XRAY_EXECUTABLE}" run -test -config "${COREDECK_XRAY_SMOKE_CONFIG}")
    set_tests_properties(xray_smoke_validate PROPERTIES DEPENDS xray_smoke_generate)
endif()

# Portable package checks. The coredeck_portable ALL target assembles the
# staging directory before CTest is normally invoked.
if(COREDECK_BUILD_PORTABLE)
    add_test(NAME portable_layout
        COMMAND "${CMAKE_COMMAND}"
            "-DPORTABLE_DIR=${COREDECK_PORTABLE_ROOT}"
            "-DPORTABLE_DEBUG=${CMAKE_BUILD_TYPE}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/verify_portable_layout.cmake"
    )
    add_test(NAME portable_qml_launch
        COMMAND "${CMAKE_COMMAND}"
            "-DPORTABLE_DIR=${COREDECK_PORTABLE_ROOT}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/verify_portable_launch.cmake"
    )
    set_tests_properties(portable_layout portable_qml_launch PROPERTIES TIMEOUT 25)
endif()