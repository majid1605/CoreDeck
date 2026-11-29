cmake_minimum_required(VERSION 3.21)
project(CoreDeck VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Sql Network Test)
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
    src/core/share_link_parser.h
    src/core/share_link_parser.cpp
    src/runtime/core_process.h
    src/runtime/core_process.cpp
    src/runtime/core_process_manager.h
    src/runtime/core_process_manager.cpp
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
add_executable(coredeck src/main.cpp src/ui/main_window.h src/ui/main_window.cpp)
target_link_libraries(coredeck PRIVATE coredeck_domain Qt6::Widgets)
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
