# Shared by the source-built Duke and VoidSW clients. Keep third-party engine
# source lists and compile options independent from this target.
set(core_units)
foreach(unit IN ITEMS colmatch crc32 fix16 tilepacker)
    list(APPEND core_units "${EDUKE_ROOT}/source/build/src/${unit}.cpp")
endforeach()
foreach(unit IN ITEMS gmtimbre opl3 pitch)
    list(APPEND core_units "${EDUKE_ROOT}/source/audiolib/src/${unit}.cpp")
endforeach()

set(miniz_units
    "${EDUKE_ROOT}/source/build/src/miniz.c"
    "${EDUKE_ROOT}/source/build/src/miniz_tdef.c"
    "${EDUKE_ROOT}/source/build/src/miniz_tinfl.c")
set(codec_units
    "${EDUKE_ROOT}/source/build/src/lz4.c"
    "${EDUKE_ROOT}/source/build/src/xxhash.c"
    ${miniz_units})
# Prefix only the shared miniz implementation; original client C ABI is
# preserved by thin forwarding adapters. Keep upstream codec sources intact.
set_property(SOURCE ${miniz_units} APPEND PROPERTY COMPILE_OPTIONS
    "-include${CMAKE_CURRENT_LIST_DIR}/core_miniz_prefix.h")
add_library(eduke_core SHARED ${core_units} ${codec_units} core_music.cpp core_mp3.cpp core_input.cpp
    core_stbtt.cpp core_imgui_geometry.cpp core_miniz_allocator.c core_sjson.cpp core_kplib_simple.cpp core_kplib_jpeg.cpp
    core_sprite_layout.cpp core_map_clip.cpp core_tess.cpp core_unproject.cpp core_art_expand.cpp core_texture_mip.cpp core_ogg_crc.cpp core_tsf.cpp core_voxel_cache.cpp core_pcm.cpp core_pcm_ring.cpp core_midi.cpp pcm_adapter.cpp)
target_include_directories(eduke_core PRIVATE
    "${EDUKE_ROOT}/source/build/include" "${EDUKE_ROOT}/source/audiolib/include"
    "${EDUKE_ROOT}/source/audiolib/src" "${EDUKE_ROOT}/source/glad/include"
    "${EDUKE_ROOT}/source/voidwrap/include" "${EDUKE_ROOT}/source/imgui/include")
target_compile_definitions(eduke_core PRIVATE RENDERTYPESDL=1 SDL_TARGET=2 USE_OPENGL=1
    POLYMER=1 HAVE_VORBIS=1 NOASM=1 NETCODE_DISABLE)
target_compile_options(eduke_core PRIVATE -funsigned-char -fno-strict-aliasing -fexceptions)
target_link_libraries(eduke_core PRIVATE SDL2 m)

if(TARGET nblood)
    # Both clients use the same adapted sources. Verify the original pinned revision first.
    function(eduke_pin_imgui_source unit expected)
        set(path "${blood_root}/imgui/src/${unit}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
        file(READ "${path}" revision)
        string(SHA256 actual "${revision}")
        if(NOT actual STREQUAL expected)
            message(FATAL_ERROR "NBlood ${unit} changed; review geometry ABI")
        endif()
    endfunction()
    eduke_pin_imgui_source(imgui_draw.cpp 56888a362c4074687cba8a2d4b80adef8dedbc5efbcc88dfaffcb56c6eb186f6)
    eduke_pin_imgui_source(imgui.cpp 684474dc686cd1d45e8b10332268a65dae34b93288066b8754b274d116676430)
    # The pinned client uses original declarations; the shared implementation supplies explicit allocators.
    set(tess_pinned "${blood_root}/build/include/libtess2.h")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${tess_pinned}")
    file(READ "${tess_pinned}" tess_pinned_text)
    string(REPLACE "\r\n" "\n" tess_pinned_text "${tess_pinned_text}")
    string(SHA256 tess_pinned_hash "${tess_pinned_text}")
    if(NOT tess_pinned_hash STREQUAL "62efeb143ecfb2528e12b2a8a32048ac7946dfa24d55e51586f8cb03132a79c4")
        message(FATAL_ERROR "NBlood tessellation declarations changed; revalidate shared ABI")
    endif()
    # Compile the same callback adapter with NBlood's own VoiceNode and task type.
    target_sources(nblood PRIVATE pcm_adapter.cpp)
    set_property(SOURCE pcm_adapter.cpp APPEND PROPERTY COMPILE_OPTIONS
        "$<$<STREQUAL:$<TARGET_PROPERTY:NAME>,nblood>:-I${blood_root}/audiolib/src>")
    # NBlood keeps its own headers. A revision change must not silently change its ABI.
    foreach(file IN ITEMS
            build/src/lz4.c build/src/xxhash.c build/include/lz4.h build/include/xxhash.h build/include/xxhash_config.h
            build/src/sjson.cpp build/include/sjson.h
            build/src/miniz.c build/src/miniz_tdef.c build/src/miniz_tinfl.c
            build/include/miniz.h build/include/miniz_common.h build/include/miniz_export.h
            build/include/miniz_tdef.h build/include/miniz_tinfl.h
            imgui/include/imstb_truetype.h imgui/include/imstb_rectpack.h
            imgui/include/imgui.h imgui/include/imgui_internal.h imgui/include/imconfig.h
            audiolib/src/opl3.cpp audiolib/include/opl3.h audiolib/src/pitch.cpp audiolib/src/pitch.h
            audiolib/src/midi.h audiolib/src/_midi.h)
        set(local "${EDUKE_ROOT}/source/${file}")
        set(upstream "${blood_root}/${file}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${local}" "${upstream}")
        file(SHA256 "${local}" local_hash)
        file(SHA256 "${upstream}" upstream_hash)
        if(NOT local_hash STREQUAL upstream_hash)
            message(FATAL_ERROR "NBlood shared unit mismatch: ${file}")
        endif()
    endforeach()
endif()

foreach(client IN ITEMS main voidsw nblood)
    if(TARGET ${client})
        get_target_property(client_units ${client} SOURCES)
        if(client STREQUAL "nblood")
            foreach(unit IN ITEMS imgui.cpp imgui_draw.cpp)
                list(FIND client_units "${blood_root}/imgui/src/${unit}" idx)
                if(idx EQUAL -1)
                    message(FATAL_ERROR "Missing NBlood ${unit}")
                endif()
                list(REMOVE_AT client_units ${idx})
                list(APPEND client_units "${EDUKE_ROOT}/source/imgui/src/${unit}")
            endforeach()
            set(audio_dir "${blood_root}/audiolib/src")
            set(shared_units
                "${blood_root}/build/src/sjson.cpp"
                "${blood_root}/build/src/lz4.c" "${blood_root}/build/src/xxhash.c"
                "${blood_root}/build/src/miniz.c" "${blood_root}/build/src/miniz_tdef.c" "${blood_root}/build/src/miniz_tinfl.c"
                "${blood_root}/audiolib/src/opl3.cpp" "${blood_root}/audiolib/src/pitch.cpp")
        else()
            set(audio_dir "${EDUKE_ROOT}/source/audiolib/src")
            set(shared_units ${core_units} ${codec_units} "${EDUKE_ROOT}/source/build/src/sjson.cpp")
            set_property(TARGET ${client} PROPERTY EDUKE_CORE_CLIENT ON)
        endif()
        list(APPEND shared_units "${audio_dir}/mix.cpp" "${audio_dir}/mixst.cpp")
        foreach(unit IN LISTS shared_units)
            list(LENGTH client_units before)
            list(REMOVE_ITEM client_units "${unit}")
            list(LENGTH client_units after)
            math(EXPR removed "${before} - ${after}")
            if(NOT removed EQUAL 1)
                message(FATAL_ERROR "Expected one shared unit in ${client}: ${unit}, found ${removed}")
            endif()
        endforeach()
        set_property(TARGET ${client} PROPERTY SOURCES "${client_units}")
        target_sources(${client} PRIVATE core_miniz_adapter.c core_sjson_adapter.cpp core_stbtt_adapter.cpp)
        target_link_libraries(${client} PRIVATE eduke_core)
    endif()
endforeach()

# Only these two translation units need to suppress the local definitions.
foreach(unit IN ITEMS multivoc mp3)
    set_property(SOURCE "${EDUKE_ROOT}/source/audiolib/src/${unit}.cpp" APPEND PROPERTY
        COMPILE_DEFINITIONS "$<$<BOOL:$<TARGET_PROPERTY:EDUKE_CORE_CLIENT>>:EDUKE_CORE_CLIENT=1>")
endforeach()

set_property(SOURCE core_imgui_geometry.cpp
    "${EDUKE_ROOT}/source/imgui/src/imgui.cpp" "${EDUKE_ROOT}/source/imgui/src/imgui_draw.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_IMGUI_GEOMETRY=1)
set_property(SOURCE "${EDUKE_ROOT}/source/imgui/src/imgui_draw.cpp" APPEND PROPERTY COMPILE_DEFINITIONS IMGUI_DISABLE_STB_TRUETYPE_IMPLEMENTATION)
