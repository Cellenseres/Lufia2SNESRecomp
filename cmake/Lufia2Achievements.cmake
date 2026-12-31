include_guard(GLOBAL)
include(FetchContent)

function(lufia2_windows_curl)
    set(BUILD_CURL_EXE OFF)
    set(BUILD_SHARED_LIBS OFF)
    set(BUILD_STATIC_LIBS ON)
    set(BUILD_TESTING OFF)
    set(BUILD_EXAMPLES OFF)
    set(BUILD_LIBCURL_DOCS OFF)
    set(BUILD_MISC_DOCS OFF)
    set(CURL_DISABLE_INSTALL ON)
    foreach(protocol FILE FTP GOPHER IMAP IPFS LDAP LDAPS MQTT POP3 RTSP SMB SMTP TELNET TFTP)
        set(CURL_DISABLE_${protocol} ON)
    endforeach()
    set(CMAKE_POLICY_DEFAULT_CMP0126 NEW)
    set(CURL_BROTLI OFF)
    set(CURL_ZSTD OFF)
    set(USE_NGHTTP2 OFF)
    set(CURL_USE_LIBSSH2 OFF)
    set(CURL_USE_SCHANNEL ON)
    set(CURL_USE_OPENSSL OFF)
    set(CURL_USE_LIBPSL OFF)
    set(CURL_ZLIB OFF)
    set(ENABLE_THREADED_RESOLVER ON)
    FetchContent_Declare(curl
        URL https://curl.se/download/curl-8.24.0.tar.xz
        URL_HASH SHA256=fc2186817a3966cc99567da5d7284bcd5ed0538d654a634f666ebeeeebe4b174)
    FetchContent_MakeAvailable(curl)
endfunction()

function(lufia2_target_achievements target)
    if(NOT LUFIA2_ENABLE_ACHIEVEMENTS)
        target_sources(${target} PRIVATE src/achievements/disabled.c)
        target_compile_definitions(${target} PRIVATE LUFIA2_NO_ACHIEVEMENTS=1)
        return()
    endif()
    if(WIN32)
        lufia2_windows_curl()
        target_link_libraries(${target} PRIVATE advapi32)
    else()
        find_package(CURL 7.66 REQUIRED)
    endif()
    FetchContent_Declare(rcheevos
        URL https://codeload.github.com/RetroAchievements/rcheevos/tar.gz/1433173220a7eaede6a9ed7a18e94117be1821e0
        URL_HASH SHA256=da635153d2dab228f3a3ef672bae56a7a6e5f57f1aacd420133521c5d3768cec)
    FetchContent_MakeAvailable(rcheevos)
    set(src "${rcheevos_SOURCE_DIR}/src")
    file(GLOB runtime "${src}/rcheevos/*.c" "${src}/rapi/*.c")
    # The pinned SDK can return NULL for both URLs when BadgeName is empty.
    # Keep the optional URLs absent instead of passing NULL to rc_buffer_strcpy.
    set(client "${CMAKE_CURRENT_BINARY_DIR}/generated/rcheevos/rc_client.c")
    file(READ "${src}/rc_client.c" source)
    foreach(field badge_url badge_locked_url)
        set(copy "rc_buffer_strcpy(buffer, read->${field})")
        string(FIND "${source}" "${copy}" position)
        if(position EQUAL -1)
            message(FATAL_ERROR "The pinned rcheevos ${field} handling changed")
        endif()
        string(REPLACE "${copy}" "read->${field} ? ${copy} : NULL" source "${source}")
    endforeach()
    file(CONFIGURE OUTPUT "${client}" CONTENT "${source}" @ONLY)
    add_library(rcheevos STATIC ${runtime}
        "${client}" "${src}/rc_compat.c" "${src}/rc_util.c" "${src}/rc_version.c"
        "${src}/rhash/hash.c" "${src}/rhash/hash_rom.c" "${src}/rhash/md5.c")
    set_source_files_properties("${client}" PROPERTIES INCLUDE_DIRECTORIES "${src}")
    target_include_directories(rcheevos PUBLIC "${rcheevos_SOURCE_DIR}/include")
    target_compile_definitions(rcheevos PUBLIC RC_HASH_NO_DISC RC_HASH_NO_ZIP RC_HASH_NO_ENCRYPTED)
    find_package(Threads REQUIRED)
    target_link_libraries(rcheevos PRIVATE Threads::Threads)

    set(tag "$ENV{LUFIA2_RELEASE_TAG}")
    if(NOT tag)
        execute_process(COMMAND git describe --tags --abbrev=0 --match "v[0-9]*"
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" OUTPUT_VARIABLE tag ERROR_QUIET)
    endif()
    if(tag MATCHES "^v?([0-9]+\\.[0-9]+\\.[0-9]+)")
        set(version "${CMAKE_MATCH_1}")
    else()
        set(version "1.0.1")
    endif()
    set_source_files_properties(src/achievements/http.c PROPERTIES
        COMPILE_DEFINITIONS "LUFIA2_VERSION=\"${version}\"")
    add_library(lufia2_achievements STATIC
        src/achievements/client.c
        src/achievements/credentials.c
        src/achievements/http.c
        src/achievements/unlock.c
        src/achievements/sound.c
        src/achievements/effect.c)
    target_include_directories(lufia2_achievements PRIVATE src "${SNESRECOMP_ROOT}/runner/src")
    target_link_libraries(lufia2_achievements PRIVATE rcheevos CURL::libcurl SDL3::SDL3
        Lufia2::Decomp snesrecomp::snes_dsp)
    target_sources(${target} PRIVATE src/achievements/menu.c src/achievements/settings.cpp)
    set_property(SOURCE src/lufia2_runtime.c APPEND PROPERTY COMPILE_DEFINITIONS LUFIA2_HAVE_ACHIEVEMENTS)
    target_link_libraries(${target} PRIVATE lufia2_achievements)
endfunction()
