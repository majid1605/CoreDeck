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

qt_add_executable(test_xray_config_builder
    unit/test_xray_config_builder.cpp
    unit/test_xray_config_builder.h
)
target_link_libraries(test_xray_config_builder PRIVATE coredeck_domain Qt6::Test)
add_test(NAME xray_config_builder COMMAND test_xray_config_builder)

qt_add_executable(test_singbox_config_builder unit/test_singbox_config_builder.cpp)
target_link_libraries(test_singbox_config_builder PRIVATE coredeck_domain Qt6::Test)
add_test(NAME singbox_config_builder COMMAND test_singbox_config_builder)

qt_add_executable(test_chain_server_resolver unit/test_chain_server_resolver.cpp)
target_link_libraries(test_chain_server_resolver PRIVATE coredeck_domain Qt6::Test)
add_test(NAME chain_server_resolver COMMAND test_chain_server_resolver)
