if(NOT DEFINED PORTABLE_DIR OR NOT IS_DIRECTORY "${PORTABLE_DIR}")
    message(FATAL_ERROR "Portable output directory is missing: ${PORTABLE_DIR}")
endif()

if(WIN32)
    set(_executable "${PORTABLE_DIR}/bin/coredeck.exe")
else()
    set(_executable "${PORTABLE_DIR}/bin/coredeck")
endif()

if(NOT EXISTS "${_executable}")
    message(FATAL_ERROR "Portable CoreDeck executable is missing: ${_executable}")
endif()

set(_qt_conf "${PORTABLE_DIR}/bin/qt.conf")
if(NOT EXISTS "${_qt_conf}")
    message(FATAL_ERROR "Qt runtime path configuration is missing: ${_qt_conf}")
endif()
file(READ "${_qt_conf}" _qt_conf_content)
string(REGEX MATCH "Plugins=([^\r\n]+)" _plugins_match "${_qt_conf_content}")
if(NOT _plugins_match)
    message(FATAL_ERROR "Portable bin/qt.conf is missing its Plugins path")
endif()
set(_qt_plugins_dir "${PORTABLE_DIR}/${CMAKE_MATCH_1}")
string(REGEX MATCH "QmlImports=([^\r\n]+)" _qml_match "${_qt_conf_content}")
if(NOT _qml_match)
    message(FATAL_ERROR "Portable bin/qt.conf is missing its QmlImports path")
endif()
set(_qt_qml_dir "${PORTABLE_DIR}/${CMAKE_MATCH_1}")

# Keep the app alive long enough to prove that QQmlApplicationEngine loaded
# the root window and entered the event loop. A timeout is the expected result.
if(WIN32)
    set(_qpa_platform "windows")
else()
    set(_qpa_platform "xcb")
endif()

set(_runtime_environment
    "QT_QPA_PLATFORM=${_qpa_platform}"
    "QT_QUICK_BACKEND=software"
    "QT_FORCE_STDERR_LOGGING=1"
    "QT_PLUGIN_PATH=${_qt_plugins_dir}"
    "QT_QPA_PLATFORM_PLUGIN_PATH=${_qt_plugins_dir}/platforms"
    "QML2_IMPORT_PATH=${_qt_qml_dir}"
    "QML_IMPORT_PATH=${_qt_qml_dir}"
    "COREDECK_PORTABLE_DATA_DIR=${PORTABLE_DIR}/data"
)

set(_launch_command)
if(UNIX AND NOT APPLE AND NOT DEFINED ENV{DISPLAY})
    find_program(_xvfb_run xvfb-run)
    if(NOT _xvfb_run)
        message(FATAL_ERROR "xvfb-run is required for the Linux portable QML smoke test.")
    endif()
    list(APPEND _launch_command "${_xvfb_run}" "-a")
endif()
list(APPEND _launch_command "${CMAKE_COMMAND}" "-E" "env" ${_runtime_environment} "${_executable}")

execute_process(
    COMMAND ${_launch_command}
    TIMEOUT 12
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _stdout
    ERROR_VARIABLE _stderr
)

set(_log "${_stdout}\n${_stderr}")
if(NOT _log MATCHES "Engine load returned, root objects count: 1")
    message(FATAL_ERROR
        "Portable QML root did not load successfully. Result: ${_result}\n${_log}")
endif()
if(NOT _log MATCHES "Starting event loop")
    message(FATAL_ERROR
        "Portable application did not enter the event loop. Result: ${_result}\n${_log}")
endif()
if(NOT "${_result}" MATCHES "timeout")
    message(FATAL_ERROR
        "Portable application exited before the smoke-test timeout (result: ${_result}).\n${_log}")
endif()

message(STATUS "Portable QML startup verified: ${_executable}")
