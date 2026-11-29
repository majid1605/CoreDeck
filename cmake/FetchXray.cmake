# Acquire a pinned native Xray release when the user has not supplied one.
# Checksums are maintained alongside the versioned download URLs.
function(coredeck_fetch_xray)
    if(COREDECK_XRAY_EXECUTABLE)
        return()
    endif()

    if(WIN32)
        set(_asset "Xray-win7-64.zip")
        set(_url "https://github.com/XTLS/Xray-core/releases/download/v26.11.9/${_asset}")
        set(_sha256 "df87ef380c58d3e2286b4e49834f4b6a4819a8155ebf9124b4610b0d8148af7e")
        set(_binary "xray.exe")
    elseif(UNIX AND NOT APPLE)
        set(_asset "Xray-linux-64.zip")
        set(_url "https://github.com/XTLS/Xray-core/releases/download/v26.11.9/${_asset}")
        set(_sha256 "b651f7e1d9966ee2c1b1ee1bf8b52c72771824d3065dce96bbc8bcc19ed95f82")
        set(_binary "xray")
    else()
        message(STATUS "Pinned automatic Xray download is not configured for this platform.")
        return()
    endif()

    if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
        message(WARNING "Pinned Xray download is available only for x86_64; set COREDECK_XRAY_EXECUTABLE manually.")
        return()
    endif()

    set(_root "${CMAKE_BINARY_DIR}/_deps/xray-v26.11.9")
    set(_archive "${CMAKE_BINARY_DIR}/_deps/${_asset}")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/_deps")
    message(STATUS "Downloading pinned Xray-core v26.11.9 for the portable build")
    file(DOWNLOAD "${_url}" "${_archive}"
        EXPECTED_HASH "SHA256=${_sha256}"
        TLS_VERIFY ON
        SHOW_PROGRESS
        STATUS _download_status
    )
    list(GET _download_status 0 _download_code)
    if(NOT _download_code EQUAL 0)
        list(GET _download_status 1 _download_message)
        message(FATAL_ERROR "Could not download pinned Xray-core: ${_download_message}. Supply COREDECK_XRAY_EXECUTABLE or explicitly disable COREDECK_FETCH_XRAY.")
    endif()

    file(REMOVE_RECURSE "${_root}")
    file(MAKE_DIRECTORY "${_root}")
    file(ARCHIVE_EXTRACT INPUT "${_archive}" DESTINATION "${_root}")
    if(NOT EXISTS "${_root}/${_binary}")
        message(FATAL_ERROR "The verified Xray archive did not contain the expected executable: ${_binary}")
    endif()
    if(UNIX)
        file(CHMOD "${_root}/${_binary}"
            PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    endif()

    set(COREDECK_XRAY_EXECUTABLE "${_root}/${_binary}" CACHE FILEPATH
        "Optional Xray executable to bundle" FORCE)
    set(_license "${_root}/Xray-LICENSE.txt")
    file(DOWNLOAD
        "https://raw.githubusercontent.com/XTLS/Xray-core/v26.11.9/LICENSE"
        "${_license}"
        TLS_VERIFY ON
        STATUS _license_status
    )
    list(GET _license_status 0 _license_code)
    if(_license_code EQUAL 0)
        set(COREDECK_XRAY_LICENSE "${_license}" CACHE FILEPATH
            "Optional Xray license file to bundle" FORCE)
    else()
        list(GET _license_status 1 _license_message)
        message(FATAL_ERROR "Xray was downloaded, but its required license notice could not be fetched: ${_license_message}")
    endif()
    message(STATUS "Portable build will bundle ${COREDECK_XRAY_EXECUTABLE}")
endfunction()
