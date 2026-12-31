cmake_minimum_required(VERSION 3.22)
project(eduke32_android LANGUAGES C CXX)
option(DIAGNOSTICS "Enable optional Android tracing and profiling" ON)
option(EDUKE_SHARED_GL4ES "Use one shared GL4ES translator for scoped SAF Debug" OFF)
option(EDUKE_TEST_SW_NPOT_TRACE "Trace SW tile 3338 physical allocation and sampler state (SAF Debug only)" OFF)
option(EDUKE_TEST_SW_3338_PADDED_ART "Test CPU-expanded legacy ART on the known SW wall 2531 (SAF Debug only)" OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# Keep debug symbols while optimizing native gameplay code for usable FPS measurements.
add_compile_options($<$<CONFIG:Debug>:-O2>)
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../../SDL" SDL2)
# Frame history exists only in Debug diagnostics, and only the Android swap
# implementation needs the feature define (do not rebuild all SDL units).
if(DIAGNOSTICS)
    get_filename_component(frame_graph_sdl_root "${CMAKE_CURRENT_LIST_DIR}/../../SDL" ABSOLUTE)
    set_property(SOURCE "${frame_graph_sdl_root}/src/video/android/SDL_androidgl.c"
        TARGET_DIRECTORY SDL2 APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_DEBUG_FRAME_GRAPH=1)
    target_sources(SDL2 PRIVATE "${CMAKE_CURRENT_LIST_DIR}/frame_timing_android.c")
endif()
# Polymer uses the desktop OpenGL compatibility API. GL4ES translates that API
# to the SDL-created Android GLES context, keeping the actual Polymer renderer active.
set(NOEGL ON CACHE BOOL "" FORCE)
set(NOX11 ON CACHE BOOL "" FORCE)
set(STATICLIB ON CACHE BOOL "" FORCE)
set(NO_LOADER ON CACHE BOOL "" FORCE)
set(NO_INIT_CONSTRUCTOR ON CACHE BOOL "" FORCE)
set(DEFAULT_ES 2 CACHE STRING "" FORCE)
set(USE_ANDROID_LOG ON CACHE BOOL "" FORCE)
add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../../third_party/gl4es" gl4es)
# Leave the historical tracked legacy archive unmodified; source builds
# use their own CMake output in both modes.
set_target_properties(GL PROPERTIES ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/shared-gl4es-archive")
# Shared translator is deliberately opt-in at CMake level; Gradle enables it
# for the standard SAF Debug variant. Full-access still links GL.
if(EDUKE_SHARED_GL4ES)
    if(NOT ANDROID OR ANDROID_USE_DEBUG_DUKE_BASELINE)
        message(FATAL_ERROR "Shared GL4ES requires source-built Android engines")
    endif()
    set(shared_gl4es_dir "${CMAKE_CURRENT_LIST_DIR}/shared_gl4es")
    target_compile_definitions(SDL2 PRIVATE EDUKE_PRIVATE_GL4ES_EXPERIMENT=1)
    add_library(eduke_gl4es SHARED "${shared_gl4es_dir}/bridge.cpp")
    target_include_directories(eduke_gl4es PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/../../SDL/include"
        "${CMAKE_CURRENT_LIST_DIR}/../../third_party/gl4es/include")
    target_compile_options(eduke_gl4es PRIVATE -O2 -fvisibility=hidden -fno-exceptions -fno-rtti)
    target_link_options(eduke_gl4es PRIVATE -nostdlib++
        "-Wl,--version-script=${shared_gl4es_dir}/exports.map"
        -Wl,-Bsymbolic -Wl,--no-undefined -Wl,--build-id=sha1)
    set_property(TARGET eduke_gl4es APPEND PROPERTY LINK_DEPENDS "${shared_gl4es_dir}/exports.map")
    target_link_libraries(eduke_gl4es PRIVATE GL SDL2 log m EGL)
    set(eduke_gl4es_target eduke_gl4es)
else()
    set(eduke_gl4es_target GL)
endif()

# GLAD belongs to each engine; ImGui directly-linked GLES functions must use
# the same translator's 48-entry dispatch.
function(eduke_configure_gl4es_client target imgui_source)
    if(EDUKE_SHARED_GL4ES)
        target_compile_definitions(${target} PRIVATE EDUKE_PRIVATE_GL4ES_EXPERIMENT=1)
        target_include_directories(${target} PRIVATE "${shared_gl4es_dir}")
        get_property(configured SOURCE "${imgui_source}" PROPERTY EDUKE_GL4ES_DISPATCH_CONFIGURED)
        if(NOT configured)
            set_property(SOURCE "${imgui_source}" PROPERTY EDUKE_GL4ES_DISPATCH_CONFIGURED TRUE)
            set_property(SOURCE "${imgui_source}" APPEND PROPERTY COMPILE_DEFINITIONS ENGINE_IMGUI)
            set_property(SOURCE "${imgui_source}" APPEND PROPERTY COMPILE_OPTIONS
                -include "${shared_gl4es_dir}/dispatch.h")
        endif()
    endif()
endfunction()

get_filename_component(EDUKE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
add_library(eduke_menu SHARED menu_runtime.cpp menu_android.cpp android_host.cpp)
target_include_directories(eduke_menu PRIVATE "${EDUKE_ROOT}/source/build/include")
target_link_libraries(eduke_menu PRIVATE SDL2 android)

file(GLOB BUILD_CPP CONFIGURE_DEPENDS "${EDUKE_ROOT}/source/build/src/*.cpp")
list(FILTER BUILD_CPP EXCLUDE REGEX "/(build|config|rawinput|winlayer|sdlayer12|sdlkeytrans|startgtk.editor|startwin.editor|winbits|wiibits|gtkbits|dynamicgtk)\\.cpp$")
file(GLOB BUILD_C CONFIGURE_DEPENDS "${EDUKE_ROOT}/source/build/src/*.c")
file(GLOB DUKE_CPP CONFIGURE_DEPENDS "${EDUKE_ROOT}/source/duke3d/src/*.cpp")
list(FILTER DUKE_CPP EXCLUDE REGEX "/(astub|m32common|m32def|m32exec|m32vars|m32structures|mdump|sounds_mapster32|startgtk.game|startwin.game)\\.cpp$")
file(GLOB MACT_CPP CONFIGURE_DEPENDS "${EDUKE_ROOT}/source/mact/src/*.cpp")
file(GLOB AUDIOLIB_CPP CONFIGURE_DEPENDS "${EDUKE_ROOT}/source/audiolib/src/*.cpp")
list(FILTER AUDIOLIB_CPP EXCLUDE REGEX "/(music_external|driver_alsa|driver_directsound|driver_winmm)\\.cpp$")
file(GLOB IMGUI_CPP CONFIGURE_DEPENDS "${EDUKE_ROOT}/source/imgui/src/*.cpp")
list(FILTER IMGUI_CPP EXCLUDE REGEX "/imgui_impl_win32\\.cpp$")
set(POLYMOST_SHADER_SOURCES)
foreach(shader polymost1Frag polymost1Vert)
    file(READ "${EDUKE_ROOT}/source/build/src/${shader}.glsl" shader_source)
    set(shader_cpp "${CMAKE_CURRENT_BINARY_DIR}/${shader}.glsl.cpp")
    file(WRITE "${shader_cpp}" "extern char const *${shader};\nchar const *${shader} = R\"shader(\n${shader_source})shader\";\n")
    list(APPEND POLYMOST_SHADER_SOURCES "${shader_cpp}")
endforeach()
# Shared build contract for the two source-built Build Engine clients.
# Engine-specific definitions and include ordering stay at their call sites.
function(eduke_configure_build_client target)
    target_compile_definitions(${target} PRIVATE RENDERTYPESDL=1 SDL_TARGET=2 USE_OPENGL=1 POLYMER=1
        HAVE_VORBIS=1 IMGUI_IMPL_OPENGL_ES2=1 NOASM=1 NETCODE_DISABLE EDUKE32_TOUCH_DEVICES=1 ${ARGN})
    target_compile_options(${target} PRIVATE -funsigned-char -fno-strict-aliasing -fexceptions)
    target_link_libraries(${target} PRIVATE eduke_menu SDL2 ${eduke_gl4es_target} log android dl EGL GLESv2 m)
    eduke_configure_gl4es_client(${target} "${EDUKE_ROOT}/source/imgui/src/imgui_impl_opengl3.cpp")
endfunction()

option(ANDROID_USE_DEBUG_DUKE_BASELINE "Package a separately supplied verified Duke Debug library" OFF)
if(EDUKE_SHARED_GL4ES AND ANDROID_USE_DEBUG_DUKE_BASELINE)
    message(FATAL_ERROR "Shared GL4ES cannot use a prebuilt Duke baseline")
endif()
if(NOT ANDROID_USE_DEBUG_DUKE_BASELINE)
add_library(main SHARED ${BUILD_CPP} ${BUILD_C} ${DUKE_CPP} ${MACT_CPP} ${AUDIOLIB_CPP} ${IMGUI_CPP} ${POLYMOST_SHADER_SOURCES} "${EDUKE_ROOT}/source/glad/src/glad.c" main.cpp)
target_include_directories(main PRIVATE
    "${EDUKE_ROOT}/source/build/include"
    "${EDUKE_ROOT}/source/duke3d/src"
    "${EDUKE_ROOT}/source/audiolib/include"
    "${EDUKE_ROOT}/source/mact/include"
    "${EDUKE_ROOT}/source/imgui/include"
    "${EDUKE_ROOT}/source/glad/include"
    "${EDUKE_ROOT}/source/voidwrap/include"
    "${CMAKE_CURRENT_LIST_DIR}/../../third_party/gl4es/include")
eduke_configure_build_client(main DEBUGGINGAIDS=0 EDUKE32_ANDROID_MENU=1 EDUKE_ANDROID_DUKE_FRAME_GATE=1)
if(EDUKE_SHARED_GL4ES)
    # Keep the tested four-admitted-frame focus recovery, never a persistent cap.
    target_compile_definitions(main PRIVATE EDUKE_TEST_SHADE_RESUME_60=1)
endif()
endif()

set(NBLOOD_SOURCE_DIR "" CACHE PATH "Pinned NBlood source checkout")
if(NBLOOD_SOURCE_DIR)
    include(nblood.cmake)
endif()

file(GLOB VOIDSW_CPP CONFIGURE_DEPENDS "${EDUKE_ROOT}/source/sw/src/*.cpp")
list(FILTER VOIDSW_CPP EXCLUDE REGEX "/(bldscript|brooms|jbhlp|jnstub|startgtk[.]game|startwin[.]game)\\.cpp$")
add_library(voidsw SHARED ${BUILD_CPP} ${BUILD_C} ${VOIDSW_CPP} ${MACT_CPP} ${AUDIOLIB_CPP} ${IMGUI_CPP}
    ${POLYMOST_SHADER_SOURCES} "${EDUKE_ROOT}/source/glad/src/glad.c"
    "${EDUKE_ROOT}/source/sw/rsrc/game_icon.c" main.cpp sw_android.cpp)
target_include_directories(voidsw PRIVATE
    "${EDUKE_ROOT}/source/sw/src"
    "${EDUKE_ROOT}/source/build/include"
    "${EDUKE_ROOT}/source/audiolib/include"
    "${EDUKE_ROOT}/source/mact/include"
    "${EDUKE_ROOT}/source/imgui/include"
    "${EDUKE_ROOT}/source/glad/include"
    "${EDUKE_ROOT}/source/voidwrap/include"
    "${EDUKE_ROOT}/source/duke3d/src"
    "${CMAKE_CURRENT_LIST_DIR}/../../third_party/gl4es/include")
eduke_configure_build_client(voidsw EDUKE_ANDROID_LEGACY_ADAPTER=1 EDUKE_ANDROID_VOIDSW=1)
if(EDUKE_TEST_SW_3338_PADDED_ART OR (EDUKE_SHARED_GL4ES AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug"))
    if(NOT EDUKE_SHARED_GL4ES)
        message(FATAL_ERROR "SW padded ART compatibility requires shared GL4ES")
    endif()
    # Preserve the scoped compatibility workaround used by the accepted SAF Debug.
    # Optional NPOT traces remain Debug-only and disabled in Release.
    target_compile_definitions(voidsw PRIVATE EDUKE_TEST_SW_3338_PADDED_ART=1)
endif()
if(EDUKE_TEST_SW_NPOT_TRACE)
    if(NOT EDUKE_SHARED_GL4ES OR NOT DIAGNOSTICS OR NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        message(FATAL_ERROR "SW NPOT trace requires shared GL4ES SAF Debug diagnostics")
    endif()
    target_compile_definitions(GL PRIVATE EDUKE_SW_NPOT_TRACE=1)
    target_compile_definitions(voidsw PRIVATE EDUKE_SW_NPOT_TRACE=1)
endif()
include(eduke_core.cmake)

# The relink scripts inherit these options from the same compile database.
foreach(game main nblood voidsw eduke_menu)
    if(TARGET ${game})
        get_target_property(units ${game} SOURCES)
        foreach(unit IN LISTS units)
            if(unit MATCHES "(^|/|nblood-)(polymer|engine|sdlayer|polymost|texcache|game|sector|premap|jsector|rooms|menus|view|draw|blood|menu|main|demo|menu_android|nblood_android|sw_android|android_host|mdsprite|text|menu_runtime|sound|sounds|baselayer)[.]cpp$")
                set_property(SOURCE "${unit}" APPEND PROPERTY COMPILE_DEFINITIONS "DIAGNOSTICS=$<BOOL:${DIAGNOSTICS}>")
                if(game STREQUAL "nblood")
                    set_property(SOURCE "${unit}" APPEND PROPERTY COMPILE_OPTIONS "-idirafter${EDUKE_ROOT}/source/build/include")
                endif()
            endif()
        endforeach()
    endif()
endforeach()
