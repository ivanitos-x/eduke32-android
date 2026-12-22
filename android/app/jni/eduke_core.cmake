# Shared by the source-built Duke and VoidSW clients. Keep third-party engine
# source lists and compile options independent from this target.
set(core_units)
foreach(unit IN ITEMS colmatch crc32 fix16 tilepacker)
    list(APPEND core_units "${EDUKE_ROOT}/source/build/src/${unit}.cpp")
endforeach()
foreach(unit IN ITEMS mix mixst gmtimbre opl3 pitch)
    list(APPEND core_units "${EDUKE_ROOT}/source/audiolib/src/${unit}.cpp")
endforeach()

add_library(eduke_core SHARED ${core_units} core_music.cpp core_mp3.cpp core_input.cpp)
target_include_directories(eduke_core PRIVATE
    "${EDUKE_ROOT}/source/build/include" "${EDUKE_ROOT}/source/audiolib/include"
    "${EDUKE_ROOT}/source/audiolib/src" "${EDUKE_ROOT}/source/glad/include"
    "${EDUKE_ROOT}/source/voidwrap/include")
target_compile_definitions(eduke_core PRIVATE RENDERTYPESDL=1 SDL_TARGET=2 USE_OPENGL=1
    POLYMER=1 HAVE_VORBIS=1 NOASM=1 NETCODE_DISABLE)
target_compile_options(eduke_core PRIVATE -funsigned-char -fno-strict-aliasing -fexceptions)
target_link_libraries(eduke_core PRIVATE SDL2 m)

foreach(client IN ITEMS main voidsw)
    if(TARGET ${client})
        get_target_property(client_units ${client} SOURCES)
        foreach(unit IN LISTS core_units)
            if(NOT unit IN_LIST client_units)
                message(FATAL_ERROR "Missing shared unit in ${client}: ${unit}")
            endif()
            list(REMOVE_ITEM client_units "${unit}")
        endforeach()
        set_property(TARGET ${client} PROPERTY SOURCES "${client_units}")
        set_property(TARGET ${client} PROPERTY EDUKE_CORE_CLIENT ON)
        target_link_libraries(${client} PRIVATE eduke_core)
    endif()
endforeach()

# Only these two translation units need to suppress the local definitions.
foreach(unit IN ITEMS multivoc mp3)
    set_property(SOURCE "${EDUKE_ROOT}/source/audiolib/src/${unit}.cpp" APPEND PROPERTY
        COMPILE_DEFINITIONS "$<$<BOOL:$<TARGET_PROPERTY:EDUKE_CORE_CLIENT>>:EDUKE_CORE_CLIENT=1>")
endforeach()
