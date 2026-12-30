cmake_minimum_required(VERSION 3.21)
project(CoreDeck VERSION 0.1.30 LANGUAGES CXX)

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

include(CTest)

option(COREDECK_BUILD_PORTABLE "Assemble a relocatable portable directory as part of the default build" ON)
set(COREDECK_PORTABLE_ROOT "${CMAKE_BINARY_DIR}/dist/CoreDeck-Portable")

set(_coredeck_qt_components Sql Network Concurrent Quick Qml QuickControls2 QuickDialogs2 Gui LinguistTools)
if(BUILD_TESTING)
    list(APPEND _coredeck_qt_components Test)
endif()
find_package(Qt6 6.4 REQUIRED COMPONENTS ${_coredeck_qt_components})
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
# Keep QML module resources under the stable :/qt/qml/<URI>/ prefix used by QQmlApplicationEngine.
# qt_policy(SET QTP0001 NEW)
# qt_policy(SET QTP0004 NEW)
# Custom deployment scripts reference QT_DEPLOY_* variables at install time.
# QTP0008 was added after the oldest supported Qt 6.8 patch release.
# Use it when available; older Qt SDKs retain the legacy deployment-script behavior.
if(POLICY QTP0008)
    # qt_policy(SET QTP0008 NEW)
endif()
qt_standard_project_setup()

# Add source subdirectory (defines coredeck_domain library and coredeck executable)
add_subdirectory(src)

if(COREDECK_BUILD_PORTABLE)
    add_custom_target(coredeck_portable ALL
        COMMAND "${CMAKE_COMMAND}" --install "${CMAKE_BINARY_DIR}"
            --config "$<CONFIG>"
            --prefix "${COREDECK_PORTABLE_ROOT}"
        DEPENDS coredeck
        COMMENT "Assembling CoreDeck portable directory at ${COREDECK_PORTABLE_ROOT}"
        USES_TERMINAL
    )
endif()
