qt_add_executable(coredeck_tests
    test_instance_registry.cpp
    test_instance_repository.cpp
    test_port_allocator.cpp
)
target_link_libraries(coredeck_tests PRIVATE coredeck_domain Qt6::Test)
add_test(NAME coredeck_tests COMMAND coredeck_tests)
