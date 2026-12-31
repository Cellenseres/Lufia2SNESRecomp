include_guard(GLOBAL)

function(lufia2_android_replace source_var old new)
    string(FIND "${${source_var}}" "${old}" _position)
    if(_position EQUAL -1)
        message(FATAL_ERROR "The pinned recomp-ui Android code changed: ${old}")
    endif()
    string(REPLACE "${old}" "${new}" _patched "${${source_var}}")
    set(${source_var} "${_patched}" PARENT_SCOPE)
endfunction()

# The pinned recomp-ui supports Android with SDL2 only. Give its SDL3 window
# code the same GLES context, fullscreen window and scale limit.
function(lufia2_android_target_launcher target recomp_ui_root)
    set(_upstream "${recomp_ui_root}/src/common/launcher_platform_sdl3.c")
    set(_overlay "${CMAKE_BINARY_DIR}/generated/lufia2-android/launcher_platform_sdl3.c")
    file(READ "${_upstream}" _source)
    lufia2_android_replace(_source
        "SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);\n    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);"
        "SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);\n    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);")
    lufia2_android_replace(_source
        "SDL_GL_CONTEXT_PROFILE_CORE" "SDL_GL_CONTEXT_PROFILE_ES")
    lufia2_android_replace(_source
        "SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY"
        "SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY")
    lufia2_android_replace(_source
        "if (!(flags & SDL_WINDOW_HIDDEN)) fit_window_to_display(p, logical_w, logical_h);" "")
    lufia2_android_replace(_source
        "    forced = forced_display_scale();\n    if (forced > 0.0f) s = forced;"
        "    {\n        const float fit_w = (float)p->pixel_w / 820.0f;\n        const float fit_h = (float)p->pixel_h / 600.0f;\n        const float fit = SDL_max(1.0f, SDL_min(fit_w, fit_h));\n        if (s > fit) s = fit;\n    }\n    forced = forced_display_scale();\n    if (forced > 0.0f) s = forced;")
    file(CONFIGURE OUTPUT "${_overlay}" CONTENT "${_source}" @ONLY)
    set_source_files_properties("${_overlay}" PROPERTIES
        INCLUDE_DIRECTORIES "${recomp_ui_root}/src/common;${recomp_ui_root}/src")

    # SDL3 renamed the call the launcher uses to find its assets.
    set(_imgui "${CMAKE_BINARY_DIR}/generated/snesrecomp-platform/recomp-ui/common/backends/imgui/launcher_imgui.cpp")
    file(READ "${_imgui}" _source)
    lufia2_android_replace(_source
        "SDL_AndroidGetInternalStoragePath()" "SDL_GetAndroidInternalStoragePath()")
    file(WRITE "${_imgui}" "${_source}")

    get_target_property(_sources "${target}" SOURCES)
    list(REMOVE_ITEM _sources "${_upstream}")
    set_property(TARGET "${target}" PROPERTY SOURCES "${_sources}")
    target_sources("${target}" PRIVATE "${_overlay}")
endfunction()

function(lufia2_android_target target)
    set_target_properties(${target} PROPERTIES OUTPUT_NAME main)
    target_sources(${target} PRIVATE
        "${CMAKE_SOURCE_DIR}/ports/android/src/android_host.c"
        "${CMAKE_SOURCE_DIR}/ports/android/src/abi_check.c"
        "${CMAKE_SOURCE_DIR}/ports/android/src/stb_image.c")
    target_include_directories(${target} PRIVATE
        "${CMAKE_SOURCE_DIR}/ports/android/src")
    # SDL's Java side starts the game through SDL_main in android_host.c.
    set_property(SOURCE src/main.c APPEND PROPERTY
        COMPILE_DEFINITIONS main=Lufia2Main)
    target_link_libraries(${target} PRIVATE log)
    # Without the export list the system could swap in its own copies of the
    # bundled C++ runtime, and every internal call would take a detour.
    set(_exports "${CMAKE_SOURCE_DIR}/ports/android/exports.map")
    target_link_options(${target} PRIVATE
        LINKER:-z,max-page-size=16384
        "LINKER:--version-script=${_exports}"
        LINKER:--gc-sections)
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${_exports}")
endfunction()
