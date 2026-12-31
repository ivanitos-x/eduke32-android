# Shared by the source-built Duke and VoidSW clients. Keep third-party engine
# source lists and compile options independent from this target.
set(core_units)
# The Android game clients only read these built-in bitmap glyphs. Keep the
# original char-array ABI for already-compiled legacy users; desktop tools still
# build their own local arrays (including Blood mapedit's editable font).
foreach(unit IN ITEMS colmatch crc32 fix16 tilepacker textfont smalltextfont)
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
add_library(eduke_core SHARED ${core_units} ${codec_units} core_music.cpp core_mp3.cpp core_input.cpp core_touch_settings.cpp
    core_stbtt.cpp core_imgui_geometry.cpp core_imgui_palette.cpp core_imgui_cpu.cpp core_miniz_allocator.c core_sjson.cpp core_kplib_simple.cpp core_kplib_jpeg.cpp core_kplib_png.cpp
    core_sprite_layout.cpp core_map_clip.cpp core_tess.cpp core_unproject.cpp core_art_expand.cpp core_texture_mip.cpp core_ogg_crc.cpp core_vorbis_transforms.cpp core_md4.cpp core_xa_decode.cpp core_tsf.cpp core_sf2_bank.cpp core_voxel_cache.cpp core_pcm.cpp core_pcm_ring.cpp core_pan_table.cpp core_midi.cpp pcm_adapter.cpp)
target_include_directories(eduke_core PRIVATE
    "${EDUKE_ROOT}/source/build/include" "${EDUKE_ROOT}/source/audiolib/include"
    "${EDUKE_ROOT}/source/audiolib/src" "${EDUKE_ROOT}/source/glad/include"
    "${EDUKE_ROOT}/source/voidwrap/include" "${EDUKE_ROOT}/source/imgui/include")
target_compile_definitions(eduke_core PRIVATE RENDERTYPESDL=1 SDL_TARGET=2 USE_OPENGL=1
    POLYMER=1 HAVE_VORBIS=1 NOASM=1 NETCODE_DISABLE)
target_compile_options(eduke_core PRIVATE -funsigned-char -fno-strict-aliasing -fexceptions)
include(vorbis_tables.cmake)
target_sources(eduke_core PRIVATE core_vorbis_codebooks.cpp core_vorbis_staticbook.cpp core_vorbis_comments.cpp)
target_sources(eduke_core PRIVATE core_vorbis_synthesis.cpp core_vorbis_psy.cpp core_vorbis_tone_setup.cpp)
target_sources(eduke_core PRIVATE core_vorbis_lpc.cpp core_vorbis_floor.cpp)
target_sources(eduke_core PRIVATE core_ogg_framing.cpp)
target_sources(eduke_core PRIVATE core_ogg_bitwriter.cpp)
target_sources(eduke_core PRIVATE core_palette_surface_init.cpp)
target_sources(eduke_core PRIVATE core_palette_lookup.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/palette.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_PALETTE_LOOKUP=1)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/glsurface.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_PALETTE_SURFACE_INIT=1)
target_sources(eduke_core PRIVATE core_md3_bounds.cpp)
target_sources(eduke_core PRIVATE core_md3_geometry.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/mdsprite.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_MD3_GEOMETRY=1)
target_sources(eduke_core PRIVATE core_hash.cpp core_scancode_table.cpp)
set_property(SOURCE core_scancode_table.cpp APPEND PROPERTY COMPILE_OPTIONS "-I${EDUKE_ROOT}/source/mact/include")
target_sources(eduke_core PRIVATE core_screenshot_raster.cpp)
target_sources(eduke_core PRIVATE core_map_gestures.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/screenshot.cpp" APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_SCREENSHOT_RASTER=1)
target_sources(eduke_core PRIVATE core_png_writer.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/pngwrite.cpp" APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_PNG_WRITER=1)
target_sources(eduke_core PRIVATE core_klzw.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/klzw.cpp" APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_KLZW=1)
target_sources(eduke_core PRIVATE core_light_sort.cpp)
target_sources(eduke_core PRIVATE core_mhk_tokens.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/mhk.cpp" APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_MHK_TOKENS=1)
target_sources(eduke_core PRIVATE core_immutable_tables.cpp)
target_sources(eduke_core PRIVATE core_polymer_shader_bits.cpp)
target_sources(eduke_core PRIVATE core_polymer_frustum.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/polymer.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_POLYMER_FRUSTUM=1)
target_sources(eduke_core PRIVATE core_texture_prep.cpp)
target_sources(eduke_core PRIVATE core_art_metadata.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/tiles.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_ART_METADATA=1)
target_sources(eduke_core PRIVATE core_texture_cache_policy.cpp core_cache_plan.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/cache1d.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_CACHE_PLAN=1)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/polymost.cpp" "${EDUKE_ROOT}/source/build/src/tiles.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_TEXTURE_PREP=1)

set_property(SOURCE "${EDUKE_ROOT}/source/build/src/polymer.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_POLYMER_SHADER_BITS=1)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/polymer.cpp" "${EDUKE_ROOT}/source/audiolib/src/driver_adlib.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_IMMUTABLE_TABLES=1)
target_sources(eduke_core PRIVATE core_softsurface_blit.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/softsurface.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_SOFTSURFACE_BLIT=1)
target_sources(eduke_core PRIVATE core_anim_decode.cpp)
set_property(SOURCE core_anim_decode.cpp APPEND PROPERTY COMPILE_OPTIONS "-I${EDUKE_ROOT}/source/mact/include")
set_property(SOURCE "${EDUKE_ROOT}/source/mact/src/animlib.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_ANM_DECODER=1)
target_sources(eduke_core PRIVATE core_pragmas_memory.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/pragmas.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_PRAGMA_MEMORY=1)
target_sources(eduke_core PRIVATE core_script_preparse.cpp core_script_lexer.cpp)
target_sources(eduke_core PRIVATE core_script_parse.cpp)
target_sources(eduke_core PRIVATE core_compat_path.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/compat.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_COMPAT_PATH=1)
target_sources(eduke_core PRIVATE core_grp_directory.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/vfs.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_GRP_DIRECTORY=1)
set_property(SOURCE "${EDUKE_ROOT}/source/mact/src/scriplib.cpp" APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_SCRIPT_PARSE=1)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/scriptfile.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_SCRIPT_PREPARSE=1)
target_sources(eduke_core PRIVATE core_voxel_bitmap.cpp)
target_sources(eduke_core PRIVATE core_voxel_faces.cpp)
target_sources(eduke_core PRIVATE core_voxel_mesh.cpp core_kvx_decoder.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/engine.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_KVX_DECODER=1)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/voxmodel.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_VOXEL_BITMAP=1 EDUKE_SHARED_VOXEL_FACES=1 EDUKE_SHARED_VOXEL_MESH=1 EDUKE_SHARED_KVX_DECODER=1)
target_link_libraries(eduke_core PRIVATE SDL2 m)

add_library(eduke_colmatch_adapter OBJECT colmatch_adapter.cpp)
set_target_properties(eduke_colmatch_adapter PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(eduke_colmatch_adapter PRIVATE "${EDUKE_ROOT}/source/build/include")
target_compile_options(eduke_colmatch_adapter PRIVATE -funsigned-char -fno-strict-aliasing)

add_library(eduke_tilepacker_adapter OBJECT tilepacker_adapter.cpp)
set_target_properties(eduke_tilepacker_adapter PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(eduke_tilepacker_adapter PRIVATE $<TARGET_PROPERTY:eduke_core,INCLUDE_DIRECTORIES>)
target_link_libraries(eduke_tilepacker_adapter PRIVATE SDL2)
target_compile_definitions(eduke_tilepacker_adapter PRIVATE USE_OPENGL=1 SDL_TARGET=2 RENDERTYPESDL=1 NOASM=1 DEBUGGINGAIDS=0)
target_compile_options(eduke_tilepacker_adapter PRIVATE -funsigned-char -fno-strict-aliasing)

if(TARGET nblood)
    if(NBLOOD_POLYMER_PROBE)
        target_sources(nblood PRIVATE $<TARGET_OBJECTS:eduke_tilepacker_adapter>)
    endif()
    foreach(file IN ITEMS build/src/colmatch.cpp build/include/colmatch.h)
        set(upstream "${blood_root}/${file}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${upstream}")
        file(SHA256 "${upstream}" hash)
        if(file STREQUAL "build/src/colmatch.cpp")
            set(expected "2326465c869821715e144bbccbce26a09488af9a349d9d78c69745620472d62c")
        else()
            set(expected "93059eb4d549057d0815a68330bbd828abfa69ffc623d56cc7cc3e9efc5956e2")
        endif()
        if(NOT hash STREQUAL expected)
            message(FATAL_ERROR "Revalidate NBlood closest-color client: ${file}")
        endif()
    endforeach()
    target_sources(nblood PRIVATE $<TARGET_OBJECTS:eduke_colmatch_adapter>)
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
    eduke_pin_imgui_source(imgui_widgets.cpp 1b95214f2171aeee621528b01a6ef358c1975b1cc991083560ad13f95540ede0)
    eduke_pin_imgui_source(imgui_draw.cpp 56888a362c4074687cba8a2d4b80adef8dedbc5efbcc88dfaffcb56c6eb186f6)
    eduke_pin_imgui_source(imgui.cpp 684474dc686cd1d45e8b10332268a65dae34b93288066b8754b274d116676430)
    # The pinned client uses original declarations; the shared implementation supplies explicit allocators.
    foreach(unit IN ITEMS hash.h libdivide.h libdivide_config.h)
        file(SHA256 "${blood_root}/build/include/${unit}" hash_upstream)
        file(SHA256 "${EDUKE_ROOT}/source/build/include/${unit}" hash_local)
        if(NOT hash_local STREQUAL hash_upstream)
            message(FATAL_ERROR "NBlood hash ABI changed: ${unit}")
        endif()
    endforeach()
    file(SHA256 "${blood_root}/build/src/hash.cpp" hash_original)
    if(NOT hash_original STREQUAL "ed072ed510dacffed8acdde16742bcd95d0242c9556d709ce0ac062af3373771")
        message(FATAL_ERROR "NBlood hash implementation changed")
    endif()
    set(tess_pinned "${blood_root}/build/include/libtess2.h")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${tess_pinned}")
    file(READ "${tess_pinned}" tess_pinned_text)
    string(REPLACE "\r\n" "\n" tess_pinned_text "${tess_pinned_text}")
    string(SHA256 tess_pinned_hash "${tess_pinned_text}")
    if(NOT tess_pinned_hash STREQUAL "62efeb143ecfb2528e12b2a8a32048ac7946dfa24d55e51586f8cb03132a79c4")
        message(FATAL_ERROR "NBlood tessellation declarations changed; revalidate shared ABI")
    endif()
    # XA decoder source is byte-identical at the pinned revision. Keep the
    # upstream VoiceNode ABI by compiling an adapted copy in the config dir.
    set(xa_upstream "${blood_root}/audiolib/src/xa.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${xa_upstream}")
    file(SHA256 "${xa_upstream}" xa_hash)
    if(NOT xa_hash STREQUAL "4748c21e95a4a0f45bf3926d8c3a36093fc3ee51a383702da3adc237b0a01683")
        message(FATAL_ERROR "NBlood XA source changed; review decoder adapter")
    endif()
    set(xa_adapted "${CMAKE_CURRENT_BINARY_DIR}/nblood-xa-shared.cpp")
    set(xa_local "${EDUKE_ROOT}/source/audiolib/src/xa.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${xa_local}")
    file(READ "${xa_local}" xa_contents)
    string(REPLACE "#include \"_multivc.h\"" "#include \"${blood_root}/audiolib/src/_multivc.h\"" xa_contents "${xa_contents}")
    file(CONFIGURE OUTPUT "${xa_adapted}" CONTENT "${xa_contents}" @ONLY)
    set_property(SOURCE "${xa_adapted}" APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_XA=1)
    set_property(SOURCE "${xa_adapted}" APPEND PROPERTY COMPILE_OPTIONS
        "-I${blood_root}/audiolib/src" "-I${EDUKE_ROOT}/source/build/include")
    # Compile the same callback adapter with NBlood's own VoiceNode and task type.
    target_sources(nblood PRIVATE pcm_adapter.cpp)
    set_property(SOURCE pcm_adapter.cpp APPEND PROPERTY COMPILE_OPTIONS
        "$<$<STREQUAL:$<TARGET_PROPERTY:NAME>,nblood>:-I${blood_root}/audiolib/src>")
    # CRC32 and fix16 use the same already-shipped core ABI. Pin both the
    # implementations and their direct/transitive math headers before sharing.
    function(eduke_pin_shared_math file expected)
        foreach(root IN ITEMS "${EDUKE_ROOT}/source" "${blood_root}")
            set(path "${root}/${file}")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
            file(READ "${path}" contents)
            string(REPLACE "\r\n" "\n" contents "${contents}")
            string(SHA256 actual "${contents}")
            if(NOT actual STREQUAL expected)
                message(FATAL_ERROR "Revalidate shared CRC32/fix16: ${path}")
            endif()
        endforeach()
    endfunction()
    eduke_pin_shared_math(build/src/crc32.cpp d93f570489a6609c7f9f4eeaf3eb1252f67fbb90a754b7b62ef6b9f1552e5d9b)
    eduke_pin_shared_math(build/src/fix16.cpp fbe5ab3b13233fbc22d2ebb22e9cfc29b185e6a14b0260c5a8dab2a4f84db49b)
    eduke_pin_shared_math(build/include/crc32.h 733a0d0adf0e3d39ffdaef13b8881467226c82fe0d427a9bbc97d7ef27260c85)
    eduke_pin_shared_math(build/include/fix16.h a45b52b076b4063ab38ddb6f72d21de2639e047387064664146a46d7022d7bcd)
    eduke_pin_shared_math(build/include/fix16_int64.h d9f9d3f3a3d4ca31951f84cc52fe07791d9f65abaee91870e03827ebacc1c55c)
    eduke_pin_shared_math(build/include/fix16.hpp 4b9528f350cee74a87705671c94d534d0fa6f0442840a2ba9609dfca998f9cb4)
    eduke_pin_shared_math(build/include/compat.h 019e02273b68b38d95f7e97ae33bca3ec45289e0c47e5aaf7095a7e005cec351)
    eduke_pin_shared_math(build/include/pragmas.h 5f834c5a6c6aa3248a8dcc824a0e108ffca88a5ffabffab52cdb963692d967ec)
    eduke_pin_shared_math(build/include/libdivide.h c8ebf63f51fc42dcd959eb2b95f4b3a41f41ff08a7eb6b56d4b960696093c9ed)
    eduke_pin_shared_math(build/include/libdivide_config.h 67fba16d0bf6f1c7933126a32ea3d34f4fda466480c37e5b60fe2d0d3e250967)
    # Both original glyph definitions are identical at the pinned Android
    # revision. Fail closed on a source change; mapedit is not an Android target.
    foreach(unit IN ITEMS textfont smalltextfont)
        foreach(root IN ITEMS "${EDUKE_ROOT}/source" "${blood_root}")
            set(path "${root}/build/src/${unit}.cpp")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
            file(READ "${path}" glyph_source)
            string(REPLACE "\r\n" "\n" glyph_source "${glyph_source}")
            string(SHA256 actual "${glyph_source}")
            if(unit STREQUAL "textfont")
                set(expected "962c30bd26b65ed2adb83ba1120c6c4b2b5c1083dfccfc21640df50658f328ad")
            else()
                set(expected "0aa13f6175602ec02a89cc4e7da4eb719333bfc422027923df29dd697699ca68")
            endif()
            if(NOT actual STREQUAL expected)
                message(FATAL_ERROR "Revalidate shared built-in bitmap glyphs: ${path}")
            endif()
        endforeach()
    endforeach()
    # NBlood keeps its own headers. A revision change must not silently change its ABI.
    foreach(file IN ITEMS
            build/src/lz4.c build/src/xxhash.c build/include/lz4.h build/include/xxhash.h build/include/xxhash_config.h
            build/src/sjson.cpp build/include/sjson.h build/src/md4.cpp build/include/md4.h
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
            # Blood's editor intentionally rewrites textfont glyphs; this is
            # never valid for an Android game client using the shared arrays.
            list(FIND client_units "${blood_root}/blood/src/mapedit.cpp" editor_font_writer)
            if(NOT editor_font_writer EQUAL -1)
                message(FATAL_ERROR "NBlood map editor must keep private bitmap fonts")
            endif()
            foreach(unit IN ITEMS imgui.cpp imgui_draw.cpp imgui_widgets.cpp)
                list(FIND client_units "${blood_root}/imgui/src/${unit}" idx)
                if(idx EQUAL -1)
                    message(FATAL_ERROR "Missing NBlood ${unit}")
                endif()
                list(REMOVE_AT client_units ${idx})
                list(APPEND client_units "${EDUKE_ROOT}/source/imgui/src/${unit}")
            endforeach()
            list(FIND client_units "${xa_upstream}" xa_index)
            if(xa_index EQUAL -1)
                message(FATAL_ERROR "Missing pinned NBlood XA implementation")
            endif()
            list(REMOVE_AT client_units ${xa_index})
            list(APPEND client_units "${xa_adapted}")
            set(audio_dir "${blood_root}/audiolib/src")
            set(shared_units
                "${blood_root}/build/src/colmatch.cpp"
                "${blood_root}/build/src/crc32.cpp" "${blood_root}/build/src/fix16.cpp"
                "${blood_root}/build/src/textfont.cpp" "${blood_root}/build/src/smalltextfont.cpp"
                "${blood_root}/build/src/sjson.cpp" "${blood_root}/build/src/md4.cpp"
                "${blood_root}/build/src/lz4.c" "${blood_root}/build/src/xxhash.c"
                "${blood_root}/build/src/miniz.c" "${blood_root}/build/src/miniz_tdef.c" "${blood_root}/build/src/miniz_tinfl.c"
                "${blood_root}/audiolib/src/opl3.cpp" "${blood_root}/audiolib/src/pitch.cpp")
        else()
            set(audio_dir "${EDUKE_ROOT}/source/audiolib/src")
            set(shared_units ${core_units} ${codec_units} "${EDUKE_ROOT}/source/build/src/sjson.cpp" "${EDUKE_ROOT}/source/build/src/md4.cpp")
            set_property(TARGET ${client} PROPERTY EDUKE_CORE_CLIENT ON)
        endif()
        if(client STREQUAL "nblood")
            list(APPEND shared_units "${blood_root}/build/src/hash.cpp")
        else()
            list(APPEND shared_units "${EDUKE_ROOT}/source/build/src/hash.cpp")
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
        target_sources(${client} PRIVATE core_hash_adapter.cpp)
        if(client STREQUAL "nblood")
            set_property(SOURCE core_hash_adapter.cpp APPEND PROPERTY COMPILE_OPTIONS "-idirafter${EDUKE_ROOT}/source/build/include")
        endif()
        target_sources(${client} PRIVATE core_miniz_adapter.c core_sjson_adapter.cpp core_stbtt_adapter.cpp core_md4_adapter.cpp)
        target_link_libraries(${client} PRIVATE eduke_core)
    endif()
endforeach()

# These client translation units suppress implementations supplied by the shared core.
foreach(unit IN ITEMS multivoc mp3 vorbis xa)
    set_property(SOURCE "${EDUKE_ROOT}/source/audiolib/src/${unit}.cpp" APPEND PROPERTY
        COMPILE_DEFINITIONS "$<$<BOOL:$<TARGET_PROPERTY:EDUKE_CORE_CLIENT>>:EDUKE_CORE_CLIENT=1>")
endforeach()

set_property(SOURCE core_imgui_geometry.cpp
    "${EDUKE_ROOT}/source/imgui/src/imgui.cpp" "${EDUKE_ROOT}/source/imgui/src/imgui_draw.cpp"
    "${EDUKE_ROOT}/source/imgui/src/imgui_widgets.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_IMGUI_GEOMETRY=1)
set_property(SOURCE "${EDUKE_ROOT}/source/imgui/src/imgui_draw.cpp" APPEND PROPERTY COMPILE_DEFINITIONS IMGUI_DISABLE_STB_TRUETYPE_IMPLEMENTATION)

target_sources(eduke_core PRIVATE core_sector_graph.cpp core_engine_lookup.cpp core_legacy_map_records.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/engine.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_ENGINE_LOOKUP=1 EDUKE_SHARED_LEGACY_MAP_RECORDS=1)

# Cold WAV header parsing; voice state and sample delivery remain local.
target_sources(eduke_core PRIVATE core_wav_metadata.cpp)
set_property(SOURCE "${EDUKE_ROOT}/source/audiolib/src/formats.cpp"
    APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_WAV_METADATA=1)
