qt_add_executable(test_tor_bridge_scanner unit/test_tor_bridge_scanner.cpp)
target_link_libraries(test_tor_bridge_scanner PRIVATE coredeck_domain Qt6::Test Qt6::Network)
add_test(NAME tor_bridge_scanner COMMAND test_tor_bridge_scanner -v2)

qt_add_executable(test_tor_control_client unit/test_tor_control_client.cpp)
target_link_libraries(test_tor_control_client PRIVATE coredeck_domain Qt6::Test Qt6::Network)
add_test(NAME tor_control_client COMMAND test_tor_control_client)

qt_add_executable(test_tor_service_repository unit/test_tor_service_repository.cpp)
target_link_libraries(test_tor_service_repository PRIVATE coredeck_domain Qt6::Test Qt6::Sql)
add_test(NAME tor_service_repository COMMAND test_tor_service_repository)

qt_add_executable(test_tor_config_builder unit/test_tor_config_builder.cpp)
target_link_libraries(test_tor_config_builder PRIVATE coredeck_domain Qt6::Test)
add_test(NAME tor_config_builder COMMAND test_tor_config_builder)

qt_add_executable(coredeck_process_fixture fixtures/process_fixture.cpp)
target_link_libraries(coredeck_process_fixture PRIVATE Qt6::Core)
qt_add_executable(test_tor_process_cleanup unit/test_tor_process_cleanup.cpp)
target_link_libraries(test_tor_process_cleanup PRIVATE coredeck_domain Qt6::Test)
add_dependencies(test_tor_process_cleanup coredeck_process_fixture)
add_test(NAME tor_process_cleanup
    COMMAND ${CMAKE_COMMAND} -E env
        "COREDECK_PROCESS_FIXTURE=$<TARGET_FILE:coredeck_process_fixture>"
        "$<TARGET_FILE:test_tor_process_cleanup>")

qt_add_executable(test_core_process_manager unit/test_core_process_manager.cpp)
target_link_libraries(test_core_process_manager PRIVATE coredeck_domain Qt6::Test)
add_dependencies(test_core_process_manager coredeck_process_fixture)
add_test(NAME core_process_manager
    COMMAND ${CMAKE_COMMAND} -E env
        "COREDECK_PROCESS_FIXTURE=$<TARGET_FILE:coredeck_process_fixture>"
        "$<TARGET_FILE:test_core_process_manager>")

qt_add_executable(test_tor_exit_check unit/test_tor_exit_check.cpp)
target_link_libraries(test_tor_exit_check PRIVATE coredeck_domain Qt6::Test)
add_test(NAME tor_exit_check COMMAND test_tor_exit_check)

qt_add_executable(test_core_capability_registry unit/test_core_capability_registry.cpp)
target_link_libraries(test_core_capability_registry PRIVATE coredeck_domain Qt6::Test)
add_test(NAME core_capability_registry COMMAND test_core_capability_registry)

qt_add_executable(test_share_link_parser unit/test_share_link_parser.cpp)
target_link_libraries(test_share_link_parser PRIVATE coredeck_domain Qt6::Test)
add_test(NAME share_link_parser COMMAND test_share_link_parser)

qt_add_executable(test_wireguard_config_importer unit/test_wireguard_config_importer.cpp)
target_link_libraries(test_wireguard_config_importer PRIVATE coredeck_domain Qt6::Test Qt6::Network)
add_test(NAME wireguard_config_importer COMMAND test_wireguard_config_importer)

qt_add_executable(test_xray_config_builder
    unit/test_xray_config_builder.cpp
    unit/test_xray_config_builder.h
)
target_link_libraries(test_xray_config_builder PRIVATE coredeck_domain Qt6::Test)
add_test(NAME xray_config_builder COMMAND test_xray_config_builder)

qt_add_executable(test_singbox_config_builder
    unit/test_singbox_config_builder.cpp
)
target_link_libraries(test_singbox_config_builder PRIVATE coredeck_domain Qt6::Test)
add_test(NAME singbox_config_builder COMMAND test_singbox_config_builder)

qt_add_executable(test_chain_server_resolver unit/test_chain_server_resolver.cpp)
target_link_libraries(test_chain_server_resolver PRIVATE coredeck_domain Qt6::Test)
add_test(NAME chain_server_resolver COMMAND test_chain_server_resolver)

function(coredeck_add_unit_test target source)
    qt_add_executable(${target} ${source} ${ARGN})
    target_link_libraries(${target} PRIVATE coredeck_domain Qt6::Test)
    add_test(NAME ${target} COMMAND ${target})
endfunction()

coredeck_add_unit_test(test_dns_policy unit/test_dns_policy.cpp unit/test_dns_policy.h)
coredeck_add_unit_test(test_xray_adapter unit/test_xray_adapter.cpp)
coredeck_add_unit_test(test_singbox_adapter unit/test_singbox_adapter.cpp)
coredeck_add_unit_test(test_singbox_runtime_info unit/test_singbox_runtime_info.cpp)
coredeck_add_unit_test(test_core_validation_runner unit/test_core_validation_runner.cpp)
coredeck_add_unit_test(test_connection_intelligence unit/test_connection_intelligence.cpp)
coredeck_add_unit_test(test_warp_manager unit/test_warp_manager.cpp)
coredeck_add_unit_test(test_warp_endpoint_scanner unit/test_warp_endpoint_scanner.cpp)
coredeck_add_unit_test(test_core_validation_command unit/test_core_validation_command.cpp)
coredeck_add_unit_test(test_dashboard_layout unit/test_dashboard_layout.cpp)
coredeck_add_unit_test(test_database_connection unit/test_database_connection.cpp)
coredeck_add_unit_test(test_database_backup_service unit/test_database_backup_service.cpp)
coredeck_add_unit_test(test_instance_actions unit/test_instance_actions.cpp)
coredeck_add_unit_test(test_instance_dependency_graph unit/test_instance_dependency_graph.cpp)
coredeck_add_unit_test(test_instance_registry unit/test_instance_registry.cpp)
coredeck_add_unit_test(test_ui_preferences unit/test_ui_preferences.cpp)
coredeck_add_unit_test(test_file_reader unit/test_file_reader.cpp ../ui/filereader.h)
coredeck_add_unit_test(test_instance_repository unit/test_instance_repository.cpp)
coredeck_add_unit_test(test_latency_probe unit/test_latency_probe.cpp)
coredeck_add_unit_test(test_port_allocator unit/test_port_allocator.cpp)
coredeck_add_unit_test(test_profile_repository unit/test_profile_repository.cpp)
coredeck_add_unit_test(test_rotating_log unit/test_rotating_log.cpp)
coredeck_add_unit_test(test_singbox_traffic_parser unit/test_singbox_traffic_parser.cpp)
coredeck_add_unit_test(test_storage_paths unit/test_storage_paths.cpp)
coredeck_add_unit_test(test_subscription_payload_decoder unit/test_subscription_payload_decoder.cpp)
coredeck_add_unit_test(test_subscription_fetch_policy unit/test_subscription_fetch_policy.cpp)
coredeck_add_unit_test(test_instance_warp_policy unit/test_instance_warp_policy.cpp)
coredeck_add_unit_test(test_xray_config_importer unit/test_xray_config_importer.cpp)
coredeck_add_unit_test(test_core_release_manager
    unit/test_core_release_manager.cpp
    ../core/core_release_manager.cpp
)

qt_add_executable(test_application_controller_import
    unit/test_application_controller_import.cpp
    unit/test_application_controller_import.h
    ../ui/application_controller.cpp
    ../ui/application_controller_backup.cpp
    ../ui/application_controller_view_state.cpp
    ../ui/application_controller_preferences.cpp
    ../ui/application_controller_profiles.cpp
    ../ui/application_controller_models.cpp
    ../ui/application_controller_cores.cpp
    ../ui/application_controller_warp.cpp
    ../ui/application_controller_logs.cpp
    ../ui/application_controller_settings.cpp
    ../ui/application_controller_traffic.cpp
    ../ui/application_controller_ui.cpp
    ../ui/application_controller_instances.cpp
    ../ui/application_controller_servers.cpp
    ../ui/application_controller.h
    ../core/core_release_manager.cpp
)
target_link_libraries(test_application_controller_import PRIVATE
    coredeck_domain Qt6::Test Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::QuickDialogs2 Qt6::Gui Qt6::Concurrent
)
add_test(NAME application_controller_import COMMAND test_application_controller_import)

qt_add_executable(test_xray_multi_instance_smoke integration/test_xray_multi_instance_smoke.cpp)
target_link_libraries(test_xray_multi_instance_smoke PRIVATE coredeck_domain Qt6::Test Qt6::Network)
add_test(NAME xray_multi_instance_smoke COMMAND test_xray_multi_instance_smoke)

qt_add_executable(test_singbox_real_core_validation integration/test_singbox_real_core_validation.cpp)
target_link_libraries(test_singbox_real_core_validation PRIVATE coredeck_domain Qt6::Test)
add_test(NAME singbox_real_core_validation COMMAND test_singbox_real_core_validation)

qt_add_executable(test_xray_real_core_validation integration/test_xray_real_core_validation.cpp)
target_link_libraries(test_xray_real_core_validation PRIVATE coredeck_domain Qt6::Test)
add_test(NAME xray_real_core_validation COMMAND test_xray_real_core_validation)

qt_add_executable(test_secret_box unit/test_secret_box.cpp)
target_link_libraries(test_secret_box PRIVATE coredeck_domain Qt6::Test)
add_test(NAME secret_box COMMAND test_secret_box)
