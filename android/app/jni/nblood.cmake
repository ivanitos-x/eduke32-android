include("${CMAKE_CURRENT_LIST_DIR}/nblood_diagnostics.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/nblood_debug_osd.cmake")
set(NBLOOD_REVISION af094bfa6b6f29df6ac45ab72138e92ac00ca583)
execute_process(COMMAND git -C "${NBLOOD_SOURCE_DIR}" rev-parse HEAD
    OUTPUT_VARIABLE upstream_revision OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT upstream_revision STREQUAL NBLOOD_REVISION)
    message(FATAL_ERROR "NBlood source must be checked out at ${NBLOOD_REVISION}")
endif()

set(blood_root "${NBLOOD_SOURCE_DIR}/source")
option(NBLOOD_POLYMER_PROBE "Build the experimental GL4ES renderer without exposing it in the launcher" OFF)
file(GLOB blood_engine CONFIGURE_DEPENDS "${blood_root}/build/src/*.cpp" "${blood_root}/build/src/*.c")
include("${CMAKE_CURRENT_LIST_DIR}/nblood_clipmap_rebase.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/nblood_defs_cleanup.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/nblood_cache_plan.cmake")
# Exact pinned compat.cpp matches the Build source before path sharing.
set(blood_compat "${blood_root}/build/src/compat.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_compat}")
file(SHA256 "${blood_compat}" blood_compat_hash)
if(NOT blood_compat_hash STREQUAL "6d67bbde31fb15eb5bd318bfc8341a881e7d2f3fe658dea91f44a87cd48f5f3e")
    message(FATAL_ERROR "Revalidate pinned NBlood compat.cpp before sharing path functions")
endif()
set(blood_compat_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-compat.cpp")
file(CONFIGURE OUTPUT "${blood_compat_generated}"
    CONTENT "#include \"${EDUKE_ROOT}/source/build/src/compat.cpp\"\n" @ONLY)
set_property(SOURCE "${blood_compat_generated}" APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_COMPAT_PATH=1)
set_property(SOURCE "${blood_compat_generated}" APPEND PROPERTY COMPILE_OPTIONS "-idirafter${EDUKE_ROOT}/source/build/include")
list(REMOVE_ITEM blood_engine "${blood_compat}")
list(APPEND blood_engine "${blood_compat_generated}")
# The pinned loader matches the local pre-extraction source byte for byte.
set(blood_mhk "${blood_root}/build/src/mhk.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_mhk}")
file(SHA256 "${blood_mhk}" blood_mhk_hash)
if(NOT blood_mhk_hash STREQUAL "bbba9bee3e1e2d079823d7c3aaadfc375c6be21e8d251c060ca519ce9703ce6d")
    message(FATAL_ERROR "Revalidate the pinned NBlood map hack loader before sharing its command lookup")
endif()
list(REMOVE_ITEM blood_engine "${blood_mhk}")
list(APPEND blood_engine "${EDUKE_ROOT}/source/build/src/mhk.cpp")

set(blood_klzw "${blood_root}/build/src/klzw.cpp")
set(blood_klzw_header "${blood_root}/build/include/klzw.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_klzw}" "${blood_klzw_header}")
file(SHA256 "${blood_klzw}" blood_klzw_hash)
file(SHA256 "${blood_klzw_header}" blood_klzw_header_hash)
if(NOT blood_klzw_hash STREQUAL "fb12fca7e254d042f6076f72ef8285d5f9522fff03391ba677cbe94abc94d321" OR
   NOT blood_klzw_header_hash STREQUAL "bb9554395605691c7c58cbfe80c7da073c49b035c1b280758a32be62512ba8da")
    message(FATAL_ERROR "Revalidate pinned NBlood KLZW before sharing its codec")
endif()
list(REMOVE_ITEM blood_engine "${blood_klzw}")
list(APPEND blood_engine "${EDUKE_ROOT}/source/build/src/klzw.cpp")
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/klzw.cpp" APPEND PROPERTY COMPILE_OPTIONS "-idirafter${EDUKE_ROOT}/source/build/include")
# Pin the identical screenshot wrapper, including its filename/callback ABI.
set(blood_screenshot "${blood_root}/build/src/screenshot.cpp")
set(blood_screenshot_header "${blood_root}/build/include/screenshot.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_screenshot}" "${blood_screenshot_header}")
file(SHA256 "${blood_screenshot}" blood_screenshot_hash)
file(SHA256 "${blood_screenshot_header}" blood_screenshot_header_hash)
if(NOT blood_screenshot_hash STREQUAL "a363ad5dd59559f299a2e98856c0e1277690ce0332fa7514b8d9f5be0e8bbca9" OR
   NOT blood_screenshot_header_hash STREQUAL "79e079e89342da1f36d611a338acb7a91b9cdaa61f9daa1809541292b9fa55f5")
    message(FATAL_ERROR "Revalidate pinned NBlood screenshot wrapper")
endif()
list(REMOVE_ITEM blood_engine "${blood_screenshot}")
list(APPEND blood_engine "${EDUKE_ROOT}/source/build/src/screenshot.cpp")
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/screenshot.cpp" APPEND PROPERTY COMPILE_OPTIONS "-idirafter${EDUKE_ROOT}/source/build/include")
set(blood_png_writer "${blood_root}/build/src/pngwrite.cpp")
set(blood_png_writer_header "${blood_root}/build/include/pngwrite.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_png_writer}" "${blood_png_writer_header}")
file(SHA256 "${blood_png_writer}" blood_png_writer_hash)
file(SHA256 "${blood_png_writer_header}" blood_png_writer_header_hash)
if(NOT blood_png_writer_hash STREQUAL "dc536bd45c7b31857ccd4874d92c7fd7008e6bc6b9507ac286f5904d761666cf" OR
   NOT blood_png_writer_header_hash STREQUAL "116af021b07a9cafb9bd1d6dfbaabac9fba68bdbe0c13cef81e368317eb620a9")
    message(FATAL_ERROR "Revalidate pinned NBlood PNG writer before sharing")
endif()
list(REMOVE_ITEM blood_engine "${blood_png_writer}")
list(APPEND blood_engine "${EDUKE_ROOT}/source/build/src/pngwrite.cpp")
set_property(SOURCE "${EDUKE_ROOT}/source/build/src/pngwrite.cpp" APPEND PROPERTY COMPILE_OPTIONS "-idirafter${EDUKE_ROOT}/source/build/include")
set(blood_softsurface "${blood_root}/build/src/softsurface.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_softsurface}")
file(SHA256 "${blood_softsurface}" blood_softsurface_hash)
if(NOT blood_softsurface_hash STREQUAL "f8b0f92eee21fc5c1c07aeceeee92862fc0398a4d043e9a93fb52ef80ca11c79")
    message(FATAL_ERROR "Revalidate NBlood software surface before sharing its Android blitter")
endif()
list(REMOVE_ITEM blood_engine "${blood_softsurface}")
list(APPEND blood_engine "${EDUKE_ROOT}/source/build/src/softsurface.cpp")
set(blood_pragmas "${blood_root}/build/src/pragmas.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_pragmas}")
file(SHA256 "${blood_pragmas}" blood_pragmas_hash)
if(NOT blood_pragmas_hash STREQUAL "6cc7badfe0deb74e3ebd1b1f99d74b65745f841060fd5034b5a3c707c88e8006")
    message(FATAL_ERROR "Revalidate NBlood pragmas before sharing the memory routines")
endif()
list(REMOVE_ITEM blood_engine "${blood_pragmas}")
list(APPEND blood_engine "${EDUKE_ROOT}/source/build/src/pragmas.cpp")
set(blood_scriptfile "${blood_root}/build/src/scriptfile.cpp")
set(blood_scriptfile_header "${blood_root}/build/include/scriptfile.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_scriptfile}" "${blood_scriptfile_header}")
file(READ "${blood_scriptfile}" blood_script_text)
file(READ "${blood_scriptfile_header}" blood_script_header)
string(REPLACE "\r\n" "\n" blood_script_text "${blood_script_text}")
string(REPLACE "\r\n" "\n" blood_script_header "${blood_script_header}")
string(FIND "${blood_script_text}" "void scriptfile_preparse(" blood_script_start)
string(FIND "${blood_script_text}" "\nscriptfile *scriptfile_fromfile(" blood_script_end)
if(blood_script_start LESS 0 OR blood_script_end LESS_EQUAL blood_script_start)
    message(FATAL_ERROR "Missing pinned NBlood script preprocessor")
endif()
math(EXPR blood_script_length "${blood_script_end} - ${blood_script_start}")
string(SUBSTRING "${blood_script_text}" ${blood_script_start} ${blood_script_length} blood_script_preparse)
string(SHA256 blood_script_hash "${blood_script_preparse}")
string(SHA256 blood_script_header_hash "${blood_script_header}")
if(NOT blood_script_hash STREQUAL "8d92324516cf7345f6970ea48a537b628ca6186f7206fbf5e20cdc7e8b3f8c42"
   OR NOT blood_script_header_hash STREQUAL "19af0f27e725e40d529a748d0dfe967d8ddddbeb86db20934f20ee79cbfd2783")
    message(FATAL_ERROR "Revalidate NBlood script preprocessing and declarations before sharing")
endif()
string(SHA256 blood_script_full_hash "${blood_script_text}")
if(NOT blood_script_full_hash STREQUAL "940eebb44ff8f77a7762b9930e5d093b96e071e35475754a46f909beb17f047b")
    message(FATAL_ERROR "Revalidate pinned NBlood script lexer before sharing")
endif()
set(blood_script_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-scriptfile.cpp")
file(CONFIGURE OUTPUT "${blood_script_generated}"
    CONTENT "#include \"${EDUKE_ROOT}/source/build/src/scriptfile.cpp\"\n" @ONLY)
set_property(SOURCE "${blood_script_generated}" APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_SCRIPT_PREPARSE=1)
set_property(SOURCE "${blood_script_generated}" APPEND PROPERTY COMPILE_OPTIONS "-idirafter${EDUKE_ROOT}/source/build/include")
list(REMOVE_ITEM blood_engine "${blood_scriptfile}")
list(APPEND blood_engine "${blood_script_generated}")
# Only the pure ART conversion kernel is shared; NBlood owns its tile/palette state.
set(blood_tiles "${blood_root}/build/src/tiles.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_tiles}")
file(READ "${blood_tiles}" blood_tiles_text)
string(REPLACE "\r\n" "\n" blood_tiles_text "${blood_tiles_text}")
# Replace only hash-pinned CPU preparation blocks; preserve native state and all other source.
function(texture_prep_replace variable marker ending suffix expected replacement)
    string(FIND "${${variable}}" "${marker}" begin)
    if(begin LESS 0)
        message(FATAL_ERROR "Missing pinned texture preparation block ${marker}")
    endif()
    string(SUBSTRING "${${variable}}" ${begin} -1 tail)
    string(FIND "${tail}" "${ending}" size)
    if(size LESS 0)
        message(FATAL_ERROR "Unterminated pinned texture preparation block ${marker}")
    endif()
    math(EXPR size "${size} + ${suffix}")
    string(SUBSTRING "${tail}" 0 ${size} original)
    string(SHA256 actual "${original}")
    if(NOT actual STREQUAL expected)
        message(FATAL_ERROR "Revalidate NBlood texture preparation block ${marker}")
    endif()
    string(REPLACE "${original}" "${replacement}" result "${${variable}}")
    set(${variable} "${result}" PARENT_SCOPE)
endfunction()

texture_prep_replace(blood_tiles_text "void artConvertRGB(" "\n}\n" 2
    "1f479e78b811cce8572c90b126bdcd389535e431c27d1aceb9f5275766ba6b06"
    [=[void artConvertRGB(palette_t * const pic, uint8_t const * const buf, int32_t const bufsizx, int32_t const sizx, int32_t const sizy)
{
    static_assert(sizeof(palette_t) == 4 && offsetof(palette_t, f) == 3);
    EDukeTextureConvertArtRGB(pic, buf, palette, bufsizx, sizx, sizy);
}]=])
# Decode only the original ART metadata; the native Blood extra nibble stays.
texture_prep_replace(blood_tiles_text "int32_t artReadHeaderFromBuffer(" "\n}\n" 2
    "d51390593b91cd7311eff8f4039f55a7bbe63fa497f09b7836583cb752de648e"
    [=[int32_t artReadHeaderFromBuffer(uint8_t const * const buf, artheader_t * const local)
{
    int const result = AndroidArtDecodeHeader(buf, MAXUSERTILES, &local->tilestart, &local->tileend, &local->numtiles);
    if (EDUKE32_PREDICT_FALSE(result == 1))
        LOG_F(ERROR, "Unable to load art: bad version.");
    else if (EDUKE32_PREDICT_FALSE(result == 2))
        LOG_F(ERROR, "Unable to load art: tile range is reversed, negative, or exceeds MAXTILES: data likely corrupt.");
    return result != 0;
}]=])
texture_prep_replace(blood_tiles_text "void tileConvertAnimFormat(" "\n}\n" 2
    "e5461da789e8d7887648bd5dbf9e41baf081bd2396630db2eed62e771039310a"
    [=[void tileConvertAnimFormat(int32_t const picnum, uint32_t const picanmdisk)
{
    EDUKE32_STATIC_ASSERT(PICANM_ANIMTYPE_MASK == 192);
    picanm_t * const thispicanm = &picanm[picnum];
    auto const value = AndroidArtDecodeAnimation(picanmdisk);
    thispicanm->num = value.num;
    thispicanm->xofs = value.xofs;
    thispicanm->yofs = value.yofs;
    thispicanm->sf = value.sf;
    thispicanm->extra = value.extra;
}]=])
set(blood_tiles_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-tiles.cpp")
file(CONFIGURE OUTPUT "${blood_tiles_generated}" CONTENT "#include \"${EDUKE_ROOT}/source/build/include/android_texture_prep.h\"\n#include \"${EDUKE_ROOT}/source/build/include/android_art_metadata.h\"\n${blood_tiles_text}" @ONLY)
set_property(SOURCE "${blood_tiles_generated}" APPEND PROPERTY COMPILE_OPTIONS "-iquote${blood_root}/build/src")
list(REMOVE_ITEM blood_engine "${blood_tiles}")
list(APPEND blood_engine "${blood_tiles_generated}")
list(FILTER blood_engine EXCLUDE REGEX "/(build|config|rawinput|winlayer|sdlayer12|sdlkeytrans|startgtk[.]editor|startwin[.]editor|winbits|wiibits|gtkbits|dynamicgtk|animvpx|engine|glbuild|glsurface|mdsprite|polymer|polymost|tilepacker|voxmodel|sdlayer|baselayer|palette)[.]cpp$")
include("${CMAKE_CURRENT_LIST_DIR}/nblood_saf.cmake")
file(GLOB blood_game CONFIGURE_DEPENDS "${blood_root}/blood/src/*.cpp")
list(FILTER blood_game EXCLUDE REGEX "/(m32[^/]*|mapedit|startgtk[.]game|startwin[.]game|winbits|config|controls|menu|gamemenu|mirrors|screen|sound|loadsave|levels|actor|demo|view|player|blood|replace|db)[.]cpp$")
# Keep NBlood's resource lookup/lock on the game side. Only the bounded
# immutable mip boundaries are shared, with pinned source verification.
set(blood_classic_voxel_tile "${blood_root}/blood/src/tile.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_classic_voxel_tile}")
file(READ "${blood_classic_voxel_tile}" blood_classic_voxel_contents)
string(REPLACE "\r\n" "\n" blood_classic_voxel_contents "${blood_classic_voxel_contents}")
string(FIND "${blood_classic_voxel_contents}" "void qloadvoxel(" classic_voxel_begin)
string(FIND "${blood_classic_voxel_contents}" "void CalcPicsiz(" classic_voxel_end)
if(classic_voxel_begin LESS 0 OR classic_voxel_end LESS_EQUAL classic_voxel_begin)
    message(FATAL_ERROR "Missing NBlood Classic KVX resource loader")
endif()
math(EXPR classic_voxel_length "${classic_voxel_end}-${classic_voxel_begin}")
string(SUBSTRING "${blood_classic_voxel_contents}" ${classic_voxel_begin} ${classic_voxel_length} classic_voxel)
string(SHA256 classic_voxel_hash "${classic_voxel}")
if(NOT classic_voxel_hash STREQUAL "85886f289b079290c913566e2004f702311fc9a7998e3074677b21eb1ff1148a")
    message(FATAL_ERROR "Revalidate NBlood Classic KVX resource loader before sharing")
endif()
string(REPLACE "${classic_voxel}" "#include \"${EDUKE_ROOT}/source/build/include/kvx_nblood_classic_client.inc\"\n\n"
    blood_classic_voxel_contents "${blood_classic_voxel_contents}")
set(blood_classic_voxel_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-classic-voxel-tile.cpp")
file(CONFIGURE OUTPUT "${blood_classic_voxel_generated}" CONTENT "${blood_classic_voxel_contents}" @ONLY)
list(REMOVE_ITEM blood_game "${blood_classic_voxel_tile}")
list(APPEND blood_game "${blood_classic_voxel_generated}")
include("${CMAKE_CURRENT_LIST_DIR}/nblood_selection.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/nblood_resource.cmake")

file(GLOB blood_audio CONFIGURE_DEPENDS "${blood_root}/audiolib/src/*.cpp")
include("${CMAKE_CURRENT_LIST_DIR}/nblood_pan.cmake")
# NBlood VOC handling differs; adapt only its exact WAV metadata prefix.
set(wav_source "${blood_root}/audiolib/src/formats.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${wav_source}" "${EDUKE_ROOT}/source/audiolib/src/formats.cpp")
file(READ "${wav_source}" wav_text)
string(FIND "${wav_text}" "    riff_header   riff;" wav_start)
string(FIND "${wav_text}" "    // Request a voice" wav_end)
if(wav_start LESS 0 OR wav_end LESS_EQUAL wav_start)
    message(FATAL_ERROR "Revalidate NBlood WAV metadata prefix")
endif()
math(EXPR wav_len "${wav_end}-${wav_start}")
string(SUBSTRING "${wav_text}" ${wav_start} ${wav_len} wav_old)
string(SHA256 wav_hash "${wav_old}")
if(NOT wav_hash STREQUAL "4ea32852cc18f1293f40d67ac4d66ae549a6bbe1feef3b624862f8531537701a")
    message(FATAL_ERROR "Revalidate NBlood WAV metadata prefix")
endif()
file(READ "${EDUKE_ROOT}/source/audiolib/src/formats.cpp" wav_main)
string(FIND "${wav_main}" "    AndroidWavMetadata metadata{};" wav_new_start)
string(SUBSTRING "${wav_main}" ${wav_new_start} -1 wav_tail)
string(FIND "${wav_tail}" "#else" wav_new_len)
string(SUBSTRING "${wav_tail}" 0 ${wav_new_len} wav_new)
string(REPLACE "${wav_old}" "${wav_new}\n" wav_text "${wav_text}")
set(wav_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-formats.cpp")
file(CONFIGURE OUTPUT "${wav_generated}" CONTENT "#include \"${EDUKE_ROOT}/source/build/include/android_wav_metadata.h\"\n${wav_text}" @ONLY)
set_property(SOURCE "${wav_generated}" APPEND PROPERTY COMPILE_OPTIONS "-iquote${blood_root}/audiolib/src")
list(REMOVE_ITEM blood_audio "${wav_source}")
list(APPEND blood_audio "${wav_generated}")

# Immutable table extraction: exact checked-in NBlood input, all voice state remains local.
set(adlib_source "${blood_root}/audiolib/src/driver_adlib.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${adlib_source}")
file(READ "${adlib_source}" adlib_contents)
string(FIND "${adlib_contents}" "static uint32_t constexpr NotePitch" adlib_table_start)
if(adlib_table_start LESS 0)
    message(FATAL_ERROR "NBlood AdLib pitch table missing; revalidate immutable tables")
endif()
string(SUBSTRING "${adlib_contents}" ${adlib_table_start} -1 adlib_table_tail)
string(FIND "${adlib_table_tail}" "\n};" adlib_table_end)
math(EXPR adlib_table_length "${adlib_table_end}+3")
string(SUBSTRING "${adlib_table_tail}" 0 ${adlib_table_length} adlib_table)
string(SHA256 adlib_table_sha "${adlib_table}")
if(NOT adlib_table_sha STREQUAL "281fc9c91208e3154e81a90ca307de205b0d068ed68a05611315c02ac94a8503")
    message(FATAL_ERROR "NBlood AdLib pitch table changed; revalidate immutable tables")
endif()
string(REPLACE "${adlib_table}" "#include \"${EDUKE_ROOT}/source/build/include/android_immutable_tables.h\"\n#define NotePitch AndroidAdlibNotePitch" adlib_contents "${adlib_contents}")
# These note quotient/remainder tables are deterministic and never written
# outside the startup loop. Keep the pinned NBlood clamp and note lookup.
set(adlib_note_decl [=[static uint32_t NoteMod12[MAX_NOTE+1];
static uint32_t NoteDiv12[MAX_NOTE+1];]=])
set(adlib_note_init [=[    for (int note = 0; note <= MAX_NOTE; note++)
    {
        NoteMod12[note] = note % 12;
        NoteDiv12[note] = note / 12;
    }]=])
foreach(fragment IN ITEMS adlib_note_decl adlib_note_init)
    string(FIND "${adlib_contents}" "${${fragment}}" note_offset)
    if(note_offset LESS 0)
        message(FATAL_ERROR "NBlood AdLib note table changed: ${fragment}")
    endif()
endforeach()
string(REPLACE "${adlib_note_decl}" "#include \"${EDUKE_ROOT}/source/build/include/android_immutable_tables.h\"\nstatic_assert(MAX_NOTE + 1 == 96, \"AdLib note range changed\");\n#define NoteMod12 AndroidAdlibNoteMod12\n#define NoteDiv12 AndroidAdlibNoteDiv12" adlib_contents "${adlib_contents}")
string(REPLACE "${adlib_note_init}" "" adlib_contents "${adlib_contents}")
set(adlib_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-driver_adlib.cpp")
file(CONFIGURE OUTPUT "${adlib_generated}" CONTENT "${adlib_contents}" @ONLY)
set_property(SOURCE "${adlib_generated}" APPEND PROPERTY COMPILE_OPTIONS "-iquote${blood_root}/audiolib/src")
list(REMOVE_ITEM blood_audio "${adlib_source}")
list(APPEND blood_audio "${adlib_generated}")

list(FILTER blood_audio EXCLUDE REGEX "/(music_external|music|driver_sf2|driver_alsa|driver_directsound|driver_winmm|driver_sdl|drivers|fx_man|midi)[.]cpp$")
file(GLOB blood_controls CONFIGURE_DEPENDS "${blood_root}/mact/src/*.cpp")
list(FILTER blood_controls EXCLUDE REGEX "/control[.]cpp$")
set(blood_script_parse "${blood_root}/mact/src/scriplib.cpp")
set(blood_script_parse_private "${blood_root}/mact/src/_scrplib.h")
set(blood_script_parse_header "${blood_root}/mact/include/scriplib.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_script_parse}" "${blood_script_parse_private}" "${blood_script_parse_header}")
file(SHA256 "${blood_script_parse}" blood_script_parse_hash)
file(SHA256 "${blood_script_parse_private}" blood_script_parse_private_hash)
file(SHA256 "${blood_script_parse_header}" blood_script_parse_header_hash)
if(NOT blood_script_parse_header_hash STREQUAL "c57ef0dfcc63ec6f5c99376340b9c0d47945b0cd58363a6badd929000d125b2a" OR
   NOT blood_script_parse_hash STREQUAL "d374ff1a143ce7a2928047dc559a8554d8d4ef543630b6e4819a636357ad5bd1" OR
   NOT blood_script_parse_private_hash STREQUAL "5b000489019ff763bb9a40384152896a1b62b7b82e5309a67b1395e6dfd2f96b")
    message(FATAL_ERROR "Revalidate pinned NBlood MACT parser before sharing")
endif()
list(REMOVE_ITEM blood_controls "${blood_script_parse}")
list(APPEND blood_controls "${EDUKE_ROOT}/source/mact/src/scriplib.cpp")
set_property(SOURCE "${EDUKE_ROOT}/source/mact/src/scriplib.cpp" APPEND PROPERTY COMPILE_OPTIONS "-idirafter${EDUKE_ROOT}/source/build/include")
set(blood_anim_source "${blood_root}/mact/src/animlib.cpp")
set(blood_anim_header "${blood_root}/mact/include/animlib.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_anim_source}" "${blood_anim_header}")
file(SHA256 "${blood_anim_source}" blood_anim_source_hash)
file(SHA256 "${blood_anim_header}" blood_anim_header_hash)
if(NOT blood_anim_source_hash STREQUAL "bc7b45f6684ba96e7dd227513c52d1eeb39b121a3820d36778697f76f8bc6e53"
   OR NOT blood_anim_header_hash STREQUAL "fc177adbd2aa3f9b61f2a091866be608452c9f545dd7b78573d21fec1c88c61a")
    message(FATAL_ERROR "Revalidate NBlood ANM playback before sharing the decoder")
endif()
list(REMOVE_ITEM blood_controls "${blood_anim_source}")
list(APPEND blood_controls "${EDUKE_ROOT}/source/mact/src/animlib.cpp")
file(GLOB blood_smacker CONFIGURE_DEPENDS "${blood_root}/libsmackerdec/src/*.cpp")
file(GLOB blood_imgui CONFIGURE_DEPENDS "${blood_root}/imgui/src/*.cpp")
list(FILTER blood_imgui EXCLUDE REGEX "/imgui_impl_(opengl3|win32)[.]cpp$")

# Upstream's Android defaults expect the old mobile frontend globals.
# Use SDL's desktop-mode query and upstream's default sample rate instead.
set(blood_config "${blood_root}/blood/src/config.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_config}")
file(READ "${blood_config}" blood_config_contents)
string(REPLACE "# include \"android.h\"" "" blood_config_contents "${blood_config_contents}")
string(REPLACE "#ifdef __ANDROID__\n    droidinput" "#if 0\n    droidinput" blood_config_contents "${blood_config_contents}")
string(REPLACE "#elif defined __ANDROID__\n    MixRate" "#elif 0\n    MixRate" blood_config_contents "${blood_config_contents}")
# Android defaults: preserve explicit cvar preferences loaded after CONFIG_SetDefaults.
foreach(default_name IN ITEMS gAimReticle gCenterHoriz gAutoRun)
    string(FIND "${blood_config_contents}" "    ${default_name} = 0;" default_pos)
    if(default_pos LESS 0)
        message(FATAL_ERROR "NBlood ${default_name} default changed; review Android defaults")
    endif()
    string(REPLACE "    ${default_name} = 0;" "    ${default_name} = 1;" blood_config_contents "${blood_config_contents}")
endforeach()
# Bound the pinned config's sentinel-dependent search before sharing the table.
file(SHA256 "${blood_config}" blood_keyboard_config_hash)
if(NOT blood_keyboard_config_hash STREQUAL "656c3f3a14be1f1d8794e21019380b86f8380e807a7f0f9dae672df943fc2b07")
    message(FATAL_ERROR "Revalidate NBlood key configuration before sharing scan codes")
endif()
string(REPLACE "for (; sctokeylut[match].key; match++)" "for (; match < ARRAY_SSIZE(sctokeylut); ++match)" blood_config_contents "${blood_config_contents}")
string(REPLACE [=[sctokeylut[match].key ? sctokeylut[match].key : "<?>"]=]
               [=[match < ARRAY_SSIZE(sctokeylut) ? sctokeylut[match].key : "<?>"]=] blood_config_contents "${blood_config_contents}")
set(blood_config_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-config.cpp")
file(CONFIGURE OUTPUT "${blood_config_generated}" CONTENT "${blood_config_contents}" @ONLY)

set(blood_input "${blood_root}/blood/src/controls.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_input}")
file(READ "${blood_input}" blood_input_contents)
string(REPLACE "CONTROL_GetInput(&info);" "CONTROL_GetInput(&info);\n    int touchYaw = 0, touchPitch = 0;\n    NBloodAndroidInput(touchYaw, touchPitch);" blood_input_contents "${blood_input_contents}")
string(REPLACE "        if (CONTROL_JoystickEnabled) // controller input" [=[
        // Touch axes are available independently of a connected controller.
        input.q16turn = fix16_sadd(input.q16turn, fix16_sdiv(fix16_from_float(scaleAdjustmentToInterval(touchYaw) / 16.f), F16(32)));
        input.q16mlook = fix16_sadd(input.q16mlook, fix16_sdiv(fix16_from_float(scaleAdjustmentToInterval(touchPitch) / 16.f), F16(128)));

        if (CONTROL_JoystickEnabled) // controller input]=] blood_input_contents "${blood_input_contents}")
if(NOT blood_input_contents MATCHES "scaleAdjustmentToInterval\\(touchPitch\\)")
    message(FATAL_ERROR "NBlood independent touch inversion no longer matches pinned input source")
endif()
set(blood_input_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-controls.cpp")
file(CONFIGURE OUTPUT "${blood_input_generated}" CONTENT "#include \"control.h\"\nvoid NBloodAndroidInput(int &yaw, int &pitch);\n${blood_input_contents}" @ONLY)

foreach(layer sdlayer baselayer engine)
    set(layer_source "${blood_root}/build/src/${layer}.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${layer_source}")
    file(READ "${layer_source}" layer_contents)
    if(layer STREQUAL "baselayer")
        nblood_gate_debug_osd(layer_contents)
    endif()
    if(layer STREQUAL "sdlayer")
        string(REPLACE "eduke32_android_main(int argc, char const *argv[])" "nblood_android_main(int argc, char *argv[])" layer_contents "${layer_contents}")
        string(REPLACE "            if (mobile_halted == 1)\n                G_Shutdown();\n\n            mobile_halted = 1;" "" layer_contents "${layer_contents}")
        string(REPLACE "        case SDL_APP_WILLENTERBACKGROUND:\n            mobile_halted = 1;" "        case SDL_APP_WILLENTERBACKGROUND:\n            AndroidUpdateMobileHalt(&mobile_halted, event->type);" layer_contents "${layer_contents}")
        string(REPLACE "        case SDL_APP_DIDENTERFOREGROUND:\n            mobile_halted = 0;" "        case SDL_APP_DIDENTERFOREGROUND:\n            AndroidUpdateMobileHalt(&mobile_halted, event->type);\n            nblood_resumed = true;" layer_contents "${layer_contents}")
        string(REPLACE "#ifdef __ANDROID__\n    if (mobile_halted) return 0;\n#endif\n" "" layer_contents "${layer_contents}")
        string(REPLACE "int mobile_halted = 0;" "extern \"C\" void AndroidUpdateMobileHalt(int *, Uint32);\nint mobile_halted = 0;\nbool nblood_resumed = false;" layer_contents "${layer_contents}")
        if(NBLOOD_POLYMER_PROBE)
            # Launcher ScreenBPP=16 is a real RGB565 request, as in Duke.
            string(REPLACE "        if (!nogl)\n            SDL_ADDMODE(dispmode.w, dispmode.h, 32, 1);" [=[        if (!nogl)
        {
            SDL_ADDMODE(dispmode.w, dispmode.h, 16, 1);
            SDL_ADDMODE(dispmode.w, dispmode.h, 32, 1);
        }]=] layer_contents "${layer_contents}")
            string(REPLACE "        SDL_ADDMODE(mode.x, mode.y, 32, 0);"
                "        SDL_ADDMODE(mode.x, mode.y, 16, 0);\n        SDL_ADDMODE(mode.x, mode.y, 32, 0);" layer_contents "${layer_contents}")
            string(REPLACE "        SDL_GL_ATTRIBUTES(i, sdlayer_gl_attributes);" [=[
        SDL_GL_ResetAttributes();
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        SDL_GL_SetAttribute(SDL_GL_RED_SIZE, c == 16 ? 5 : 8);
        SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, c == 16 ? 6 : 8);
        SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, c == 16 ? 5 : 8);
        SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, c == 16 ? 0 : 8);
        SDL_GL_SetAttribute(SDL_GL_BUFFER_SIZE, c == 16 ? 16 : 32);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);]=] layer_contents "${layer_contents}")
            string(REPLACE "        gladLoadGLES2Loader(SDL_GL_GetProcAddress);" [=[
        if (nogl)
        {
            destroy_window_resources();
            return c > 8 ? -1 : videoSetMode(x, y, c, fs);
        }
        if (!AndroidLoadGL4ES(gladLoadGLLoader))
        {
            SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Could not load GL4ES OpenGL functions");
            nogl = 1;
        }]=] layer_contents "${layer_contents}")
            set(layer_contents "#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT\n#include \"client.h\"\n#else\n#include \"${EDUKE_ROOT}/source/build/include/android_gl4es.h\"\n#endif\n${layer_contents}")
        endif()
        string(REPLACE "int32_t handleevents_pollsdl(void);"
            "#include \"${EDUKE_ROOT}/source/build/include/android_surface.inc\"\nint32_t handleevents_pollsdl(void);" layer_contents "${layer_contents}")
        string(REPLACE "                switch (ev.window.event)"
            "                androidSurfaceEvent(ev.window.event);\n                switch (ev.window.event)" layer_contents "${layer_contents}")
        string(REPLACE "    rv = handleevents_pollsdl();"
            "    rv = handleevents_pollsdl();\n    androidRestoreSurface();" layer_contents "${layer_contents}")
        string(REPLACE "case SDL_WINDOWEVENT_RESIZED:\n                        if (fullscreen) break;"
            "case SDL_WINDOWEVENT_RESIZED:\n                        if (fullscreen || mobile_halted || !appactive || sdl_minimized || ev.window.data2 <= 0 || ev.window.data1 < ev.window.data2) break;" layer_contents "${layer_contents}")
        string(REPLACE "void videoShowFrame(int32_t w)" "static void androidTracePresent();\nvoid softsurface_blitBuffer(void *, uint32_t, size_t);\nvoid videoShowFrame(int32_t w)" layer_contents "${layer_contents}")
        string(REPLACE "softsurface_blitBuffer((uint32_t*) sdl_surface->pixels, sdl_surface->format->BitsPerPixel);"
            "softsurface_blitBuffer(sdl_surface->pixels, sdl_surface->format->BitsPerPixel, sdl_surface->pitch);" layer_contents "${layer_contents}")
        string(REPLACE "SDL_GL_SwapWindow(sdl_window);" "androidTracePresent();\n            SDL_GL_SwapWindow(sdl_window);" layer_contents "${layer_contents}")
        string(REPLACE "    if (SDL_UpdateWindowSurface(sdl_window))" "#if DIAGNOSTICS\n    androidTracePresent();\n#endif\n    if (SDL_UpdateWindowSurface(sdl_window))" layer_contents "${layer_contents}")
        include("${CMAKE_CURRENT_LIST_DIR}/nblood_frame_gate.cmake")
        nblood_guard_frame_admission(layer_contents)
        foreach(hook "androidSurfaceEvent(ev.window.event)" "androidRestoreSurface();" "android_surface.inc")
            string(FIND "${layer_contents}" "${hook}" hook_index)
            if(hook_index LESS 0)
                message(FATAL_ERROR "Missing Android surface hook: ${hook}")
            endif()
        endforeach()
        string(REPLACE "    if (SDL_MUSTLOCK(sdl_surface)) SDL_LockSurface(sdl_surface);" [=[
    if (!sdl_surface && sdl_window)
        sdl_surface = SDL_GetWindowSurface(sdl_window);
    if (!sdl_surface || !sdl_surface->pixels || !sdl_surface->format)
        return;
    if (SDL_MUSTLOCK(sdl_surface) && SDL_LockSurface(sdl_surface) < 0)
        return;]=] layer_contents "${layer_contents}")
        string(REPLACE "            gltexinvalidatetype(INVALIDATE_ALL);" "" layer_contents "${layer_contents}")
        # Private GL4ES prototype only; NBlood's existing Android invalidation
        # removal above stays unchanged. Clean up ImGui before closing GL4ES,
        # and close the lease before SDL deletes/unloads EGL.
        string(REPLACE "void uninitsystem(void)\n{" [=[
#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
static void destroy_window_resources();
__attribute__((visibility("hidden"))) void AndroidPreparePrivateGL4ESShutdown()
{
    AndroidRequirePrivateGL4ESCleanup();
}
#endif
void uninitsystem(void)
{]=] layer_contents "${layer_contents}")
        string(REPLACE "    SDL_GL_UnloadLibrary();" [=[
#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
    if (sdl_window || sdl_context || g_ImGui_IO) destroy_window_resources();
#endif
    SDL_GL_UnloadLibrary();]=] layer_contents "${layer_contents}")
        string(REPLACE "static void destroy_window_resources()\n{" [=[
static void destroy_window_resources()
{
#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
    AndroidRequirePrivateGL4ESCleanup();
#endif]=] layer_contents "${layer_contents}")
        string(REPLACE "        SDL_GL_DeleteContext(sdl_context);" [=[
#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
        AndroidStopGL4ES();
#endif
        SDL_GL_DeleteContext(sdl_context);]=] layer_contents "${layer_contents}")
        string(REPLACE "#if !defined EDUKE32_IOS\n        case SDL_MOUSEMOTION:" [=[
#if !defined EDUKE32_IOS
        case SDL_FINGERDOWN:
        case SDL_FINGERMOTION:
        case SDL_FINGERUP:
        {
            static SDL_FingerID menuFinger;
            static bool menuFingerActive;
            if (NBloodAndroidUsesTouchControls())
            {
                menuFingerActive = false;
                break;
            }
            if (ev->type == SDL_FINGERDOWN)
            {
                if (menuFingerActive) break;
                menuFinger = ev->tfinger.fingerId;
                menuFingerActive = true;
            }
            if (!menuFingerActive || menuFinger != ev->tfinger.fingerId) break;
            bool const down = ev->type == SDL_FINGERDOWN;
            bool const up = ev->type == SDL_FINGERUP;
            AndroidTrackMenuPointer(g_mouseAbs, g_nbloodMenuPress,
                vec2_t{ Blrintf(ev->tfinger.x * xres), Blrintf(ev->tfinger.y * yres) }, down);
            if (down || up)
            {
                handleevents_updatemousestate(down ? SDL_PRESSED : SDL_RELEASED);
                g_nbloodMenuTouchPending = true;
            }
            if (up) menuFingerActive = false;
            break;
        }
        case SDL_MOUSEMOTION:
            if (ev->motion.which == SDL_TOUCH_MOUSEID) break;]=] layer_contents "${layer_contents}")
        string(REPLACE "        case SDL_MOUSEBUTTONUP:\n        {\n            int32_t j;" [=[
        case SDL_MOUSEBUTTONUP:
        {
            if (ev->button.which == SDL_TOUCH_MOUSEID) break;
            int32_t j;]=] layer_contents "${layer_contents}")
        set(layer_contents "#include \"${EDUKE_ROOT}/source/build/include/android_touch_input.h\"\nbool NBloodAndroidUsesTouchControls();\n${layer_contents}")
        string(REPLACE "int mobile_halted = 0;" "vec2_t g_nbloodMenuPress;\nbool g_nbloodMenuTouchPending;\nint mobile_halted = 0;" layer_contents "${layer_contents}")
    elseif(layer STREQUAL "engine")
        # NBlood DEF-file KVX path is byte-identical to source-built Build;
        # its native RFF path remains the separate provider above.
        string(FIND "${layer_contents}" "int32_t qloadkvx(" nb_def_kvx_begin)
        string(FIND "${layer_contents}" "void vox_clearid(" nb_def_kvx_end)
        if(nb_def_kvx_begin LESS 0 OR nb_def_kvx_end LESS_EQUAL nb_def_kvx_begin)
            message(FATAL_ERROR "Missing pinned NBlood DEF KVX loader")
        endif()
        math(EXPR nb_def_kvx_length "${nb_def_kvx_end}-${nb_def_kvx_begin}")
        string(SUBSTRING "${layer_contents}" ${nb_def_kvx_begin} ${nb_def_kvx_length} nb_def_kvx)
        string(SHA256 nb_def_kvx_hash "${nb_def_kvx}")
        if(NOT nb_def_kvx_hash STREQUAL "554596742f9b7c035fb4e2d1abfdd85f7777bdbfcad6821430eb3edb96b5329b")
            message(FATAL_ERROR "Revalidate pinned NBlood DEF KVX loader before sharing")
        endif()
        string(REPLACE "${nb_def_kvx}" "#include \"${EDUKE_ROOT}/source/build/include/kvx_classic_client.inc\"\n\n"
            layer_contents "${layer_contents}")

        # The pinned Build cold generation is shared; all actual arrays and startup
        # CRC / diagnostics / reciprocal and slope fill remain with this engine.
        file(SHA256 "${layer_source}" blood_engine_lookup_hash)
        if(NOT blood_engine_lookup_hash STREQUAL "37544478fbae11f2d0f4507dc2b0f830ec2ba64f15cc2f36573b652d980cf5ee")
            message(FATAL_ERROR "Revalidate NBlood engine lookup initialization")
        endif()
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
            "${EDUKE_ROOT}/source/build/include/engine_lookup_sqrt.inc"
            "${EDUKE_ROOT}/source/build/include/engine_lookup_brightness.inc"
            "${EDUKE_ROOT}/source/build/include/engine_lookup_angles.inc")
        include("${CMAKE_CURRENT_LIST_DIR}/engine_lookup_extract.cmake")
        eduke_share_engine_lookups(layer_contents)

        get_filename_component(blood_engine_dir "${layer_source}" DIRECTORY)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
            "${blood_engine_dir}/engine_oldmap.h" "${EDUKE_ROOT}/source/build/src/engine.cpp")
        include("${CMAKE_CURRENT_LIST_DIR}/legacy_map_records_extract.cmake")
        eduke_share_legacy_map_records(layer_contents "${blood_engine_dir}/engine_oldmap.h")
        # The pinned NBlood Polymer path uses the reflected transform only.
        # Its DrawMirrors returns early for Polymer and its native pass never consumes this flag.
        # Keep Classic/Polymost behavior and reject any unexpected upstream change.
        set(mirror_arm "    inpreparemirror = 1;\n")
        string(FIND "${layer_contents}" "${mirror_arm}" mirror_arm_first)
        string(FIND "${layer_contents}" "${mirror_arm}" mirror_arm_last REVERSE)
        if(mirror_arm_first LESS 0 OR NOT mirror_arm_first EQUAL mirror_arm_last)
            message(FATAL_ERROR "NBlood mirror prepare flag changed; review Polymer path")
        endif()
        string(REPLACE "${mirror_arm}" "    inpreparemirror = (videoGetRenderMode() != REND_POLYMER);\n" layer_contents "${layer_contents}")
        string(REPLACE "void engineUnInit(void)\n{" [=[
void engineUnInit(void)
{
#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
    extern __attribute__((visibility("hidden"))) void AndroidPreparePrivateGL4ESShutdown();
    AndroidPreparePrivateGL4ESShutdown();
#endif]=] layer_contents "${layer_contents}")
        # Only use the shared layout for a matching NBlood fixed-point implementation.
        set(sprite_engine "${EDUKE_ROOT}/source/build/src/engine.cpp")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${sprite_engine}")
        file(READ "${sprite_engine}" sprite_build)
        string(FIND "${layer_contents}" "void dorotspr_handle_bit2(" sprite_begin)
        string(FIND "${layer_contents}" "\n\n\n//\n// dorotatesprite (internal)" sprite_end)
        if(sprite_begin LESS 0 OR sprite_end LESS_EQUAL sprite_begin)
            message(FATAL_ERROR "Missing NBlood sprite layout")
        endif()
        math(EXPR sprite_len "${sprite_end} - ${sprite_begin}")
        string(SUBSTRING "${layer_contents}" ${sprite_begin} ${sprite_len} sprite_old)
        string(FIND "${sprite_build}" "#ifdef __ANDROID__\n#include \"android_sprite_layout.h\"" sprite_start)
        string(FIND "${sprite_build}" "#else\n${sprite_old}\n#endif" sprite_stop)
        if(sprite_start LESS 0 OR sprite_stop LESS_EQUAL sprite_start)
            message(FATAL_ERROR "NBlood sprite layout differs from Build")
        endif()
        math(EXPR sprite_len "${sprite_stop} - ${sprite_start}")
        string(SUBSTRING "${sprite_build}" ${sprite_start} ${sprite_len} sprite_android)
        string(REPLACE "\"android_sprite_layout.h\"" "\"${EDUKE_ROOT}/source/build/include/android_sprite_layout.h\"" sprite_android "${sprite_android}")
        string(REPLACE "${sprite_old}" "${sprite_android}#endif" layer_contents "${layer_contents}")

        # Replace only the identical map polygon clipper. Keep NBlood's scratch buffers.
        set(map_engine "${EDUKE_ROOT}/source/build/src/engine.cpp")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${map_engine}")
        file(READ "${map_engine}" map_build)
        string(FIND "${layer_contents}" "static inline int32_t addscaleclamp" map_begin)
        string(FIND "${layer_contents}" "\n\n\n//\n// clippoly4" map_end)
        if(map_begin LESS 0 OR map_end LESS_EQUAL map_begin)
            message(FATAL_ERROR "Missing NBlood map clipper")
        endif()
        math(EXPR map_len "${map_end} - ${map_begin}")
        string(SUBSTRING "${layer_contents}" ${map_begin} ${map_len} map_old)
        string(FIND "${map_build}" "#ifdef __ANDROID__\n#include \"android_map_clip.h\"" map_start)
        string(FIND "${map_build}" "#else\n${map_old}\n#endif" map_stop)
        if(map_start LESS 0 OR map_stop LESS_EQUAL map_start)
            message(FATAL_ERROR "NBlood map clipper differs from Build")
        endif()
        math(EXPR map_len "${map_stop} - ${map_start}")
        string(SUBSTRING "${map_build}" ${map_start} ${map_len} map_android)
        string(REPLACE "\"android_map_clip.h\"" "\"${EDUKE_ROOT}/source/build/include/android_map_clip.h\"" map_android "${map_android}")
        string(REPLACE "${map_old}" "${map_android}#endif" layer_contents "${layer_contents}")

        # Exact shared reachability region, keeping every owner cache/allocation intact.
        string(FIND "${layer_contents}" "void calc_sector_reachability(void)" reach_begin)
        string(FIND "${layer_contents}" "static int32_t engineFinishLoadBoard" reach_end)
        if(reach_begin LESS 0 OR reach_end LESS_EQUAL reach_begin)
            message(FATAL_ERROR "NBlood sector reachability anchor missing")
        endif()
        math(EXPR reach_len "${reach_end} - ${reach_begin}")
        string(SUBSTRING "${layer_contents}" ${reach_begin} ${reach_len} reach_old)
        string(SHA256 reach_hash "${reach_old}")
        if(NOT reach_hash STREQUAL "7a3dde79bd2acfe624cf4098fcba0353855493cdc4f53cf58298d089aa03a51c")
            message(FATAL_ERROR "NBlood sector reachability differs from pinned Build source")
        endif()
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
            "${EDUKE_ROOT}/source/build/include/android_sector_graph.h"
            "${EDUKE_ROOT}/source/build/include/android_sector_graph_client.inc")
        string(FIND "${reach_old}" "    for (int sectnum=0; sectnum<numsectors; sectnum++)" reach_loop)
        if(reach_loop LESS 0)
            message(FATAL_ERROR "NBlood sector reachability loop missing")
        endif()
        string(SUBSTRING "${reach_old}" 0 ${reach_loop} reach_wrapper)
        math(EXPR reach_loop_len "${reach_len} - ${reach_loop}")
        string(SUBSTRING "${reach_old}" ${reach_loop} ${reach_loop_len} reach_tail)
        set(reach_new "#include \"${EDUKE_ROOT}/source/build/include/android_sector_graph.h\"\n${reach_wrapper}#ifndef NEW_MAP_FORMAT\n#include \"${EDUKE_ROOT}/source/build/include/android_sector_graph_client.inc\"\n}\n\n#else\n${reach_tail}#endif\n")
        string(REPLACE "${reach_old}" "${reach_new}" layer_contents "${layer_contents}")

        string(REPLACE "fix16_t __fastcall getq16angledelta(" "#include \"${EDUKE_ROOT}/source/build/include/android_angle_threadsafe.inc\"\nfix16_t __fastcall getq16angledelta("
            layer_contents "${layer_contents}")
        string(REPLACE "        if (videoGetRenderMode() == REND_POLYMOST)\n            PolymostProcessVoxels();"
            "        PolymostProcessVoxels();" layer_contents "${layer_contents}")
        string(APPEND layer_contents "\n#include \"${EDUKE_ROOT}/source/build/include/android_video_mode.inc\"\n")
        string(APPEND layer_contents "\n#if defined(__ANDROID__) && DIAGNOSTICS\n#include \"${EDUKE_ROOT}/source/build/include/android_tile_inspector.h\"\n#define ANDROID_TILE_INSPECTOR_LOAD_PIXELS tileLoad\n#include \"${EDUKE_ROOT}/source/build/include/android_tile_inspector.inc\"\n#undef ANDROID_TILE_INSPECTOR_LOAD_PIXELS\n#endif\n")
    else()
        string(REPLACE "int engineFPSLimit(bool const throttle)\n{" [=[extern "C" double AndroidGetDisplayRefreshRate();
int engineFPSLimit(bool const throttle)
{
    double const actual = AndroidGetDisplayRefreshRate();
    if (actual >= 30.0 && actual <= 1000.0) refreshfreq = actual;]=] layer_contents "${layer_contents}")
        string(REPLACE "    if (r_maxfps == -2)\n        return true;" "    if (r_maxfps == -2) { g_frameDelay = 0; return true; }" layer_contents "${layer_contents}")
        string(REPLACE "    if (!g_mouseEnabled || !appactive || !g_mouseInsideWindow || (osd && osd->flags & OSD_CAPTURE))\n        return 0;"
            "    if (!appactive || (osd && osd->flags & OSD_CAPTURE))\n        return 0;" layer_contents "${layer_contents}")
        string(REPLACE "        *stdout = *fp;\n        *stderr = *fp;" "#ifndef __ANDROID__\n        *stdout = *fp;\n        *stderr = *fp;\n#endif" layer_contents "${layer_contents}")
    endif()
    set(layer_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-${layer}.cpp")
    nblood_diagnostics(layer_contents)
    file(CONFIGURE OUTPUT "${layer_generated}" CONTENT "${layer_contents}" @ONLY)
    list(APPEND blood_android_engine "${layer_generated}")
endforeach()

foreach(source build/src/palette mact/src/control audiolib/src/driver_sdl audiolib/src/drivers audiolib/src/fx_man audiolib/src/midi blood/src/menu blood/src/gamemenu blood/src/mirrors blood/src/screen blood/src/sound blood/src/loadsave blood/src/levels blood/src/actor blood/src/demo blood/src/view blood/src/player blood/src/blood blood/src/replace blood/src/db)
    set(source_path "${blood_root}/${source}.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source_path}")
    file(READ "${source_path}" source_contents)
    get_filename_component(source_name "${source}" NAME)
    if(source_name STREQUAL "actor" OR source_name STREQUAL "view")
        string(REPLACE "#include \"db.h\"" "#include \"db.h\"\n#include \"${EDUKE_ROOT}/source/build/include/android_runtime_options.h\"\n#include \"${CMAKE_CURRENT_LIST_DIR}/nblood_emission.h\"" source_contents "${source_contents}")
    endif()
    if(source_name STREQUAL "palette")
        # Share only the exact pinned CPU lookup loops, not palette state.
        set(palette_lookup_path "${EDUKE_ROOT}/source/build/include")
        set(palette_lookup_begin [=[    maybe_alloc_palookup(palnum);

    if ((r|g|b) == 0)]=])
        set(palette_lookup_end [=[#if defined(USE_OPENGL)
    palookupfog[palnum].r = r;]=])
        string(FIND "${source_contents}" "${palette_lookup_begin}" palette_lookup_start_index)
        string(FIND "${source_contents}" "${palette_lookup_end}" palette_lookup_end_index)
        if(palette_lookup_start_index LESS 0 OR palette_lookup_end_index LESS palette_lookup_start_index)
            message(FATAL_ERROR "NBlood palette lookup loop changed; revalidate shared generation")
        endif()
        math(EXPR palette_lookup_length "${palette_lookup_end_index} - ${palette_lookup_start_index}")
        string(SUBSTRING "${source_contents}" ${palette_lookup_start_index} ${palette_lookup_length} palette_lookup_original)
        string(SHA256 palette_lookup_hash "${palette_lookup_original}")
        if(NOT palette_lookup_hash STREQUAL "74bffd5462eb08735cf0cc8641c1ed5e31fa12e76906192a67841c15a12b9166")
            message(FATAL_ERROR "NBlood palette lookup arithmetic changed")
        endif()
        string(REPLACE "#include \"colmatch.h\"" "#include \"colmatch.h\"\n#include \"${palette_lookup_path}/android_palette_lookup.h\""
            source_contents "${source_contents}")
        string(REPLACE "${palette_lookup_begin}" "    maybe_alloc_palookup(palnum);\n#include \"${palette_lookup_path}/android_palette_lookup_client.inc\"\n#if 0\n    if ((r|g|b) == 0)"
            source_contents "${source_contents}")
        string(REPLACE "${palette_lookup_end}" "#endif\n${palette_lookup_end}"
            source_contents "${source_contents}")
        # Pinned cold post-load palette transforms; preserve NBlood duke64 guard.
        set(palette_postload_0_begin [=[    // Bmemset(PaletteIndexFullbright]=])
        set(palette_postload_0_end [=[    if (realmaxshade == 0)]=])
        string(FIND "${source_contents}" "${palette_postload_0_begin}" palette_postload_0_start)
        string(FIND "${source_contents}" "${palette_postload_0_end}" palette_postload_0_stop)
        if(palette_postload_0_start LESS 0 OR palette_postload_0_stop LESS palette_postload_0_start)
            message(FATAL_ERROR "Missing pinned NBlood palette post-load region 0")
        endif()
        math(EXPR palette_postload_0_length "${palette_postload_0_stop} - ${palette_postload_0_start}")
        string(SUBSTRING "${source_contents}" ${palette_postload_0_start} ${palette_postload_0_length} palette_postload_0_old)
        string(SHA256 palette_postload_0_hash "${palette_postload_0_old}")
        if(NOT palette_postload_0_hash STREQUAL "db8513e28483c6f3f7ed4fcce190a99cd095d1e86f41eff95268ab27511d023a")
            message(FATAL_ERROR "NBlood palette post-load region 0 changed")
        endif()
        string(REPLACE "${palette_postload_0_old}" [=[    if (!duke64)
        AndroidPaletteAccumulateFullbright(PaletteIndexFullbright, palette, palookup0, numshades);

]=] source_contents "${source_contents}")
        set(palette_postload_1_begin [=[    if (realmaxshade == 0)]=])
        set(palette_postload_1_end [=[    for (size_t i = 0; i<256; i++)]=])
        string(FIND "${source_contents}" "${palette_postload_1_begin}" palette_postload_1_start)
        string(FIND "${source_contents}" "${palette_postload_1_end}" palette_postload_1_stop)
        if(palette_postload_1_start LESS 0 OR palette_postload_1_stop LESS palette_postload_1_start)
            message(FATAL_ERROR "Missing pinned NBlood palette post-load region 1")
        endif()
        math(EXPR palette_postload_1_length "${palette_postload_1_stop} - ${palette_postload_1_start}")
        string(SUBSTRING "${source_contents}" ${palette_postload_1_start} ${palette_postload_1_length} palette_postload_1_old)
        string(SHA256 palette_postload_1_hash "${palette_postload_1_old}")
        if(NOT palette_postload_1_hash STREQUAL "f58ba1d266f090419be6aa1a1379119548ea2ab491dff0cb29333315c39bd4ac")
            message(FATAL_ERROR "NBlood palette post-load region 1 changed")
        endif()
        string(REPLACE "${palette_postload_1_old}" [=[    if (realmaxshade == 0)
        frealmaxshade = (float)(realmaxshade = AndroidPaletteFindRealMaxShade(PaletteIndexFullbright, palette, palookup0, numshades, blackcol));

]=] source_contents "${source_contents}")
        set(palette_postload_2_begin [=[    for (auto thispalookup : palookup)]=])
        set(palette_postload_2_end "\n}\n\n// Load LOOKUP.DAT")
        string(FIND "${source_contents}" "${palette_postload_2_begin}" palette_postload_2_start)
        string(FIND "${source_contents}" "${palette_postload_2_end}" palette_postload_2_stop)
        if(palette_postload_2_start LESS 0 OR palette_postload_2_stop LESS palette_postload_2_start)
            message(FATAL_ERROR "Missing pinned NBlood palette post-load region 2")
        endif()
        math(EXPR palette_postload_2_length "${palette_postload_2_stop} - ${palette_postload_2_start}")
        string(SUBSTRING "${source_contents}" ${palette_postload_2_start} ${palette_postload_2_length} palette_postload_2_old)
        string(SHA256 palette_postload_2_hash "${palette_postload_2_old}")
        if(NOT palette_postload_2_hash STREQUAL "3ec2ba048f1fb7b56372b4496826092773a934a8c8ea8f0b6bfd1719823dc41f")
            message(FATAL_ERROR "NBlood palette post-load region 2 changed")
        endif()
        string(REPLACE "${palette_postload_2_old}" [=[    AndroidPaletteFixTransparency(palookup, MAXPALOOKUPS, blendtable, MAXBLENDTABS, numshades, blackcol);
]=] source_contents "${source_contents}")
        # Exact pinned lookup stream and provisioning loops; native VFS/log/allocator callbacks.
        set(palette_load_begin [=[int32_t paletteLoadLookupTable(buildvfs_kfd fp)]=])
        set(palette_load_end [=[static int32_t palookup_isdefault]=])
        string(FIND "${source_contents}" "${palette_load_begin}" palette_load_start)
        string(FIND "${source_contents}" "${palette_load_end}" palette_load_stop)
        if(palette_load_start LESS 0 OR palette_load_stop LESS palette_load_start)
            message(FATAL_ERROR "Missing pinned NBlood palette load region")
        endif()
        math(EXPR palette_load_length "${palette_load_stop} - ${palette_load_start}")
        string(SUBSTRING "${source_contents}" ${palette_load_start} ${palette_load_length} palette_load_old)
        string(SHA256 palette_load_hash "${palette_load_old}")
        if(NOT palette_load_hash STREQUAL "29f1651d5012e43cee089903632277f7a7f207dbca052e1c801455a29b1a03ca")
            message(FATAL_ERROR "NBlood palette load/provisioning changed")
        endif()
        string(REPLACE "${palette_load_old}" [=[int32_t paletteLoadLookupTable(buildvfs_kfd fp)
{
    return AndroidPaletteLoadLookups(&fp, 256-RESERVEDPALS,
        [](void *handle, void *data, int32_t bytes) -> bool { return kread_and_test(*static_cast<buildvfs_kfd *>(handle), data, bytes); },
        [](int32_t palnum) { LOG_F(ERROR, "attempt to load lookup for reserved pal %d", palnum); },
        paletteMakeLookupTable);
}

void paletteSetupDefaultFog(void)
{
    AndroidPaletteSetupDefaultFog(palookup, paletteMakeLookupTable);
}

void palettePostLoadLookups(void)
{
    AndroidPaletteNormalizeLookups(palookup, MAXPALOOKUPS, numshades, paletteFreeLookupTable, paletteMakeLookupTable);
}

]=] source_contents "${source_contents}")
        # GL4ES may batch glEnd across an equation change. Submit each signed
        # color pass before changing the equation so green/blue stay subtractive.
        foreach(eq GL_FUNC_REVERSE_SUBTRACT GL_FUNC_ADD)
            string(REPLACE "    glBlendEquation(${eq});"
                "    glFlush();\n    glBlendEquation(${eq});" source_contents "${source_contents}")
        endforeach()
    elseif(source_name STREQUAL "player")
        string(REPLACE "void CheckPickUp(PLAYER *pPlayer)" "#include \"${EDUKE_ROOT}/source/build/include/android_nblood_use.h\"\nstatic void CheckSelectedPickup(PLAYER *pPlayer, int requested)" source_contents "${source_contents}")
        string(REPLACE "        if (pItem->flags&32)" "        if (requested >= 0 && nSprite != requested) continue;\n        if (pItem->flags&32)" source_contents "${source_contents}")
        string(REPLACE "int ActionScan(PLAYER *pPlayer, int *a2, int *a3)" "void CheckPickUp(PLAYER *pPlayer) { CheckSelectedPickup(pPlayer, -1); }\nint ActionScan(PLAYER *pPlayer, int *a2, int *a3)" source_contents "${source_contents}")
        string(FIND "${source_contents}" "if (hitDist < 64)" blood_use_range_index)
        if(blood_use_range_index LESS 0)
            message(FATAL_ERROR "Missing NBlood native Use range hook")
        endif()
        string(REPLACE "if (hitDist < 64)" "if (hitDist < (kAndroidBloodUseReach >> 4))" source_contents "${source_contents}")
        string(REPLACE "    if (pInput->keyFlags.action)\n    {\n        int a2, a3;\n        int hit = ActionScan(pPlayer, &a2, &a3);" [=[    AndroidWorldTap tap;
    AndroidPrepareBloodTap(tap);
    int a2 = -1, a3 = -1, hit = -1;
    if (pPlayer == gMe && numplayers == 1 && !pInput->keyFlags.action &&
        tap.take(pPlayer->nSprite, {pSprite->x, pSprite->y, pPlayer->zView}, pSprite->ang,
                 100 + fix16_to_int(pPlayer->q16horiz), kAndroidBloodUseReach,
                 [](int i) { return sprite[i].statnum == kStatItem ||
                                    (sprite[i].extra > 0 && sprite[i].extra < kMaxXSprites && xsprite[sprite[i].extra].Push); }))
    {
        // Match direct ActionScan targets, leaving all key and lock checks
        // and trigger dispatch in the original switch.
        if (tap.hit.sprite >= 0)
        {
            a2 = tap.hit.sprite;
            a3 = sprite[a2].extra;
            if (a3 > 0 && a3 < kMaxXSprites && xsprite[a3].Push) hit = 3;
            else if (sprite[a2].statnum == kStatItem) CheckSelectedPickup(pPlayer, a2);
        }
        else if (tap.hit.wall >= 0)
        {
            a2 = tap.hit.wall;
            a3 = wall[a2].extra;
            if (a3 > 0 && xwall[a3].triggerPush) hit = 0;
            else if (wall[a2].nextsector >= 0)
            {
                a2 = wall[a2].nextsector;
                a3 = sector[a2].extra;
                if (a3 > 0 && xsector[a3].Wallpush) hit = 6;
            }
        }
        else
        {
            a2 = tap.hit.sect;
            a3 = sector[a2].extra;
            if (a3 > 0 && xsector[a3].Push) hit = 6;
        }
    }
    // A lift may be activated by pushing the sector the player stands in.
    // The player is on the platform: a scene tap without a direct object
    // uses the same current-sector fallback as native ActionScan.
    if (hit < 0 && AndroidTappedBloodCurrentSector(tap, pSprite->sectnum))
    {
        a2 = pSprite->sectnum;
        a3 = sector[a2].extra;
        if (a3 > 0 && a3 < kMaxXSectors && xsector[a3].Push) hit = 6;
    }
    if (tap.accepted && hit < 0 && AndroidDiagnosticsEnabled()) LOG_F(INFO, "NBlood tap: no action current=%d hitSector=%d wall=%d sprite=%d", pSprite->sectnum, tap.hit.sect, tap.hit.wall, tap.hit.sprite);
    if (pInput->keyFlags.action || hit >= 0)
    {
        if (pInput->keyFlags.action) hit = ActionScan(pPlayer, &a2, &a3);
#if DIAGNOSTICS
        if (AndroidDiagnosticsEnabled()) LOG_F(INFO, "NBlood Use: source=%s current=%d hitSector=%d wall=%d sprite=%d result=%d object=%d extra=%d", pInput->keyFlags.action ? "button" : "tap", pSprite->sectnum, tap.hit.sect, tap.hit.wall, tap.hit.sprite, hit, a2, a3);
#endif
]=] source_contents "${source_contents}")
        if(NOT source_contents MATCHES "AndroidWorldTap tap")
            message(FATAL_ERROR "NBlood player interaction hook no longer matches")
        endif()
    elseif(source_name STREQUAL "menu")
        string(REPLACE "short gQuickLoadSlot = -1;" "__attribute__((visibility(\"hidden\"))) bool NBloodMenuSavePath(char *, size_t, int, bool);\n__attribute__((visibility(\"hidden\"))) bool NBloodWriteMenuSave(char *);\nshort gQuickLoadSlot = -1;" source_contents "${source_contents}")
        foreach(slot nSlot gQuickSaveSlot)
            string(REPLACE "G_ModDirSnprintf(strSaveGameName, BMAX_PATH, \"game00%02d.sav\", ${slot})"
                "!NBloodMenuSavePath(strSaveGameName, BMAX_PATH, ${slot}, true)" source_contents "${source_contents}")
        endforeach()
        foreach(slot nSlot gQuickLoadSlot)
            string(REPLACE "G_ModDirSnprintf(strLoadGameName, BMAX_PATH, \"game00%02d.sav\", ${slot})"
                "!NBloodMenuSavePath(strLoadGameName, BMAX_PATH, ${slot}, false)" source_contents "${source_contents}")
        endforeach()
        string(REPLACE "    gSaveGameNum = nSlot;\n    gQuickSaveSlot = nSlot;\n    LoadSave::SaveGame(strSaveGameName);" [=[
    if (!NBloodWriteMenuSave(strSaveGameName))
    {
        gGameMenuMgr.Deactivate();
        viewSetMessage("Could not save game");
        return;
    }
    gSaveGameNum = nSlot;
    gQuickSaveSlot = nSlot;]=] source_contents "${source_contents}")
        string(REPLACE "    LoadSave::SaveGame(strSaveGameName);" [=[
    if (!NBloodWriteMenuSave(strSaveGameName))
    {
        gGameMenuMgr.Deactivate();
        viewSetMessage("Could not save game");
        return;
    }]=] source_contents "${source_contents}")
        if(source_contents MATCHES "G_ModDirSnprintf\\(str(Save|Load)GameName" OR source_contents MATCHES "LoadSave::SaveGame\\(strSaveGameName" OR
           NOT source_contents MATCHES "NBloodWriteMenuSave\\(strSaveGameName")
            message(FATAL_ERROR "NBlood save slot routing did not match pinned menu source")
        endif()
        string(REPLACE "    \"240 FPS\"\n};" "    \"240 FPS\", \"UNLIMITED\"\n};" source_contents "${source_contents}")
        string(REPLACE "    240\n};" "    240, -2\n};" source_contents "${source_contents}")
        string(REPLACE "pzFrameLimitStrings, 8, 0" "pzFrameLimitStrings, ARRAY_SIZE(nFrameLimitValues), 0" source_contents "${source_contents}")
        string(REPLACE "for (int i = 0; i < 8; i++)\n    {\n        if (kMaxFps" "for (unsigned i = 0; i < ARRAY_SIZE(nFrameLimitValues); i++)\n    {\n        if (kMaxFps" source_contents "${source_contents}")
        string(REPLACE "#include \"menu.h\"" "#include \"menu.h\"\n#include \"${EDUKE_ROOT}/source/build/include/android_menu_frame_limit.h\"" source_contents "${source_contents}")
        string(REPLACE "    r_maxfps = nFrameLimitValues[pItem->m_nFocus];\n    g_frameDelay = calcFrameDelay(r_maxfps);" "    r_maxfps = nFrameLimitValues[pItem->m_nFocus];\n    AndroidVideoApplyFrameLimit();\n    extern void CONFIG_WriteSettings();\n    CONFIG_WriteSettings();" source_contents "${source_contents}")
        string(FIND "${source_contents}" "    AndroidVideoApplyFrameLimit();" frame_limit_hook)
        if(frame_limit_hook EQUAL -1)
            message(FATAL_ERROR "NBlood frame limit callback did not match")
        endif()
        include("${CMAKE_CURRENT_LIST_DIR}/nblood_menu_choices.cmake")
        NBloodConnectFrameChoices(source_contents)
        if(NBLOOD_POLYMER_PROBE)
            set(renderer_strings_old [=[const char *pzRendererStrings[] = {
    "CLASSIC",
    "POLYMOST"
};]=])
            set(renderer_strings_new [=[const char *pzRendererStrings[] = {
    AndroidMenuRenderers[0].upperTitle,
    AndroidMenuRenderers[1].upperTitle,
    AndroidMenuRenderers[2].upperTitle
};]=])
            string(FIND "${source_contents}" "${renderer_strings_old}" renderer_strings_position)
            if(renderer_strings_position EQUAL -1)
                message(FATAL_ERROR "NBlood renderer descriptor binding did not match")
            endif()
            string(REPLACE "${renderer_strings_old}" "${renderer_strings_new}" source_contents "${source_contents}")
            string(REPLACE "    REND_POLYMOST\n};" "    REND_POLYMOST,\n    REND_POLYMER\n};" source_contents "${source_contents}")
            string(REPLACE "NULL, pzRendererStrings, 2, 0" "NULL, pzRendererStrings, 3, 0" source_contents "${source_contents}")
            string(REPLACE "i < 2; i++)\n    {\n        if (videoGetRenderMode() == nRendererValues[i])" "i < ARRAY_SIZE(nRendererValues); i++)\n    {\n        if (videoGetRenderMode() == nRendererValues[i])" source_contents "${source_contents}")
            string(REPLACE "    UNREFERENCED_PARAMETER(pItem);\n    resolution_t p = { xres" [=[
    UNREFERENCED_PARAMETER(pItem);
    int const current = videoGetRenderMode() == REND_CLASSIC ? AndroidMenuRenderers[0].protocol : videoGetRenderMode() == REND_POLYMER ? AndroidMenuRenderers[2].protocol : AndroidMenuRenderers[1].protocol;
    int const selected = nRendererValues[itemOptionsDisplayModeRenderer.m_nFocus];
    AndroidMenuSelectRenderer(current, selected == REND_CLASSIC ? AndroidMenuRenderers[0].protocol : selected == REND_POLYMER ? AndroidMenuRenderers[2].protocol : AndroidMenuRenderers[1].protocol);
    return;
    resolution_t p = { xres]=] source_contents "${source_contents}")
            string(REPLACE "    menuOptionsDisplayPolymost.Add(&itemOptionsDisplayPolymostYShearing, false);" "" source_contents "${source_contents}")
            string(REPLACE "    itemOptionsDisplayModeRenderer.pPreDrawCallback = PreDrawVideoModeMenu;" [=[
    itemOptionsDisplayModeRenderer.pPreDrawCallback = [](CGameMenuItem *it) {
        PreDrawVideoModeMenu(it);
        BloodRefreshVideoChoices();
        int const mode = videoGetRenderMode();
        androidPolymerLink.bEnable = androidPolymerLink.bCanSelect = mode == REND_POLYMER;
        androidPolymerLink.bNoDraw = !androidPolymerLink.bEnable;
        auto &shear = itemOptionsDisplayPolymostYShearing;
        shear.bEnable = shear.bCanSelect = BloodIsGLVideo();
        shear.bNoDraw = !shear.bEnable;
        shear.at20 = r_yshearing;
        CGameMenuItem *rows[] = { &itemOptionsDisplayModeRenderer, &bloodFilterRow, &bloodAnisoRow, &androidPolymerLink,
            &shear, &itemOptionsDisplayModeFrameLimit, &fpsCounter, &itemOptionsDisplayModeApply };
        int y=43;
        for (auto *row: rows)
            if (!row->bNoDraw) { row->m_nY=y; y+=18; }
    };]=] source_contents "${source_contents}")
            string(REPLACE "    menuOptionsDisplayMode.Add(&itemOptionsDisplayModeResolution, true);" "" source_contents "${source_contents}")
            string(REPLACE [=[
    menuOptionsDisplayMode.Add(&itemOptionsDisplayModeRenderer, false);
#endif
    menuOptionsDisplayMode.Add(&itemOptionsDisplayModeFullscreen, false);
#ifdef USE_OPENGL
    menuOptionsDisplayMode.Add(&itemOptionsDisplayModeVSync, false);
#endif
    menuOptionsDisplayMode.Add(&itemOptionsDisplayModeFrameLimit, false);
    menuOptionsDisplayMode.Add(&itemOptionsDisplayModeApply, false);]=] [=[
#endif
    BloodPolymerSetup();
    BloodRefreshVideoChoices();
    androidPolymerLink.pPreDrawCallback = [](CGameMenuItem *it) {
        it->bEnable = it->bCanSelect = videoGetRenderMode() == REND_POLYMER;
        it->bNoDraw = !it->bEnable;
    };
    static CGameMenuItemZBool fpsCounter("FPS COUNTER:", 3, 66, 0, 180, false,
        [](CGameMenuItemZBool *it) {
            gShowFps = it->at20;
            extern void CONFIG_WriteSettings();
            CONFIG_WriteSettings();
            if (DIAGNOSTICS) LOG_F(INFO, "NBlood FPS enabled=%d", gShowFps);
        }, "ON", "OFF");
    fpsCounter.pPreDrawCallback = [](CGameMenuItem *) { fpsCounter.at20 = gShowFps != 0; };
    int videoItemCount;
    auto const *videoItems = AndroidMenuItems(AndroidMenuScreen::Video, &videoItemCount);
    int videoRow = 0;
    for (int i = 0; i < videoItemCount; ++i)
    {
        CGameMenuItem *item = nullptr;
        switch (videoItems[i])
        {
            case AndroidMenuItem::Renderer: item = &itemOptionsDisplayModeRenderer; break;
            case AndroidMenuItem::TextureFilter: item = &bloodFilterRow; break;
            case AndroidMenuItem::Anisotropy: item = &bloodAnisoRow; break;
            case AndroidMenuItem::FrameLimit: item = &itemOptionsDisplayModeFrameLimit; break;
            case AndroidMenuItem::PolymerSetup: item = &androidPolymerLink; break;
            case AndroidMenuItem::FPSCounter: item = &fpsCounter; break;
            case AndroidMenuItem::YShearing: item = &itemOptionsDisplayPolymostYShearing; break;
            case AndroidMenuItem::Apply: item = &itemOptionsDisplayModeApply; break;
            default: break;
        }
        if (item)
        {
            item->m_nY = 43 + 18 * videoRow;
            menuOptionsDisplayMode.Add(item, videoRow == 0);
            ++videoRow;
        }
    }]=] source_contents "${source_contents}")
            if(NOT source_contents MATCHES "BloodRefreshVideoChoices" OR NOT source_contents MATCHES "item = &bloodFilterRow" OR NOT source_contents MATCHES "item = &bloodAnisoRow")
                message(FATAL_ERROR "NBlood common video choices did not match pinned menu source")
            endif()
            string(REPLACE "        pItem->bEnable = gResolution[itemOptionsDisplayModeResolution.m_nFocus].bppmax > 8;" "        pItem->bEnable = !nogl;" source_contents "${source_contents}")
        endif()
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/nblood_cheats.inc")
        file(READ "${CMAKE_CURRENT_LIST_DIR}/nblood_cheats.inc" blood_cheats)
        string(REPLACE "void SetupOptionsMenu(void)\n{" "${blood_cheats}\nvoid SetupOptionsMenu(void)\n{" source_contents "${source_contents}")
        string(REPLACE "&FXVolume, 0, 256, 48" "&FXVolume, 0, 255, 48" source_contents "${source_contents}")
        string(REPLACE "&MusicVolume, 0, 256, 48" "&MusicVolume, 0, 255, 48" source_contents "${source_contents}")
        string(REPLACE "void SetupOptionsMenu(void)\n{" [=[
extern "C" void AndroidOpenControlLayout();

#include "NBLOOD_TOUCH_MENU_PLACEHOLDER"

void SetupOptionsMenu(void)
{]=] source_contents "${source_contents}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/nblood_touch_menu.inc")
        string(REPLACE "NBLOOD_TOUCH_MENU_PLACEHOLDER" "${CMAKE_CURRENT_LIST_DIR}/nblood_touch_menu.inc" source_contents "${source_contents}")
        string(REPLACE "    menuOptions.Add(&itemOptionsChainControl, false);" "    menuOptions.Add(&itemOptionsChainControl, false);\n    addBloodTouchSetup();\n    addBloodCheats();" source_contents "${source_contents}")
        if(source_contents MATCHES "NBLOOD_TOUCH_MENU_PLACEHOLDER" OR NOT source_contents MATCHES "nblood_touch_menu.inc" OR NOT source_contents MATCHES "addBloodTouchSetup\\(\\);" OR source_contents MATCHES "androidTouchLayout")
            message(FATAL_ERROR "NBlood Touch Setup route no longer matches pinned menu source")
        endif()
        string(REPLACE "    menuMainWithSave.Add(&itemMainSave1, true);" "" source_contents "${source_contents}")
        string(REGEX REPLACE "    menuMainWithSave[.]Add[(]&itemMainSave[2-8], false[)];\n" "" source_contents "${source_contents}")
        string(REPLACE "    menuMainWithSave.Add(&itemBloodQAV, false);" [=[
    int count;
    auto const *items = AndroidMenuItems(AndroidMenuScreen::Pause, &count);
    int row = 0;
    for (int i = 0; i < count; ++i)
    {
        CGameMenuItemChain *item = nullptr;
        switch (items[i])
        {
            case AndroidMenuItem::NewGameInProgress: item = &itemMainSave1; break;
            case AndroidMenuItem::Options: item = &itemMainSave2; break;
            case AndroidMenuItem::Save: item = &itemMainSave3; break;
            case AndroidMenuItem::Load: item = &itemMainSave4; break;
            case AndroidMenuItem::Help: item = &itemMainSave5; break;
            case AndroidMenuItem::EndGame: item = &itemMainSave7; break;
            case AndroidMenuItem::QuitGame: item = &itemMainSave8; break;
            default: break;
        }
        if (item)
        {
            item->m_nY = 42 + 18 * row + (row >= 5 ? 5 : 0);
            menuMainWithSave.Add(item, row == 0);
            ++row;
        }
    }
    menuMainWithSave.Add(&itemBloodQAV, false);]=] source_contents "${source_contents}")
        set(source_contents "#include \"${EDUKE_ROOT}/source/build/include/android_menu_runtime.h\"\n${source_contents}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/nblood_video_choices.inc")
        string(REPLACE "void SetupOptionsMenu(void)" "#include \"${CMAKE_CURRENT_LIST_DIR}/nblood_runtime_menu.inc\"\n#include \"${CMAKE_CURRENT_LIST_DIR}/nblood_video_choices.inc\"\nvoid SetupOptionsMenu(void)" source_contents "${source_contents}")
        if(NOT source_contents MATCHES "nblood_video_choices.inc")
            message(FATAL_ERROR "NBlood common video choices include did not match pinned menu source")
        endif()
        string(REPLACE "    menuOptionsGame.Add(&itemBloodQAV, false);" [=[
#if DIAGNOSTICS
    static CGameMenuItemZBool debugRow(AndroidGameSetupRuntimeGet(AndroidMenuItem::Diagnostics)->upperTitle, 3, 66, 180, 180, false,
        [](CGameMenuItemZBool *it) { AndroidSetDiagnostics(it->at20); }, "ON", "OFF");
    debugRow.pPreDrawCallback = [](CGameMenuItem *) { debugRow.at20 = AndroidDiagnosticsEnabled(); };
#endif
    static CGameMenuItemZBool objects(AndroidGameSetupRuntimeGet(AndroidMenuItem::Interactive)->upperTitle, 3, 66, 170, 180, false,
        [](CGameMenuItemZBool *it) { AndroidSetInteractive(it->at20); }, "ON", "OFF");
    static CGameMenuItemZBool showUse(AndroidGameSetupRuntimeGet(AndroidMenuItem::ShowUse)->upperTitle, 3, 66, 180, 180, false,
        [](CGameMenuItemZBool *it) { AndroidSetShowUse(it->at20); }, "ON", "OFF");
    objects.pPreDrawCallback = [](CGameMenuItem *) {
        objects.at20 = AndroidInteractiveEnabled();
        showUse.at20 = AndroidShowUseEnabled();
        bool const visible=AndroidGameSetupRuntimeVisible(AndroidMenuItem::ShowUse,objects.at20);
        showUse.bNoDraw = !visible;
        showUse.bCanSelect = showUse.bEnable = visible;
    };
    const AndroidGameSetupRuntimeRow *runtimeRows[3]{};
    int const runtimeCount=AndroidGameSetupRuntimeRows(AndroidGameRuntimeInteractive|AndroidGameRuntimeShowUse|AndroidGameRuntimeDiagnostics,
        false,true,runtimeRows,ARRAY_SSIZE(runtimeRows));
    int runtimeY=190-10*runtimeCount;
    for(int i=0;i<runtimeCount;++i)
    {
        CGameMenuItemZBool *row=nullptr;
        switch(runtimeRows[i]->item)
        {
            case AndroidMenuItem::Interactive:row=&objects;break;
            case AndroidMenuItem::ShowUse:row=&showUse;break;
#if DIAGNOSTICS
            case AndroidMenuItem::Diagnostics:row=&debugRow;break;
#endif
            default:break;
        }
        if(row){row->m_nY=runtimeY;runtimeY+=10;menuOptionsGame.Add(row,false);}
    }
    menuOptionsGame.Add(&itemBloodQAV, false);]=] source_contents "${source_contents}")
        string(REPLACE "    menuOptionsSound.Add(&itemOptionsSoundApplyChanges, false);" [=[
    static CGameMenuItemZBool mp3Row("ENABLE MP3:", 3, 66, 160, 180, true,
        [](CGameMenuItemZBool *it) { AndroidApplyMusicMp3(it->at20); }, "ON", "OFF");
    mp3Row.pPreDrawCallback = [](CGameMenuItem *) { mp3Row.at20 = AndroidMusicMp3Enabled(); };
    menuOptionsSound.Add(&mp3Row, false);
    itemOptionsSoundApplyChanges.m_nY = 173;
    menuOptionsSound.Add(&itemOptionsSoundApplyChanges, false);]=] source_contents "${source_contents}")
    elseif(source_name STREQUAL "gamemenu")
        string(REPLACE "    fnlist_getnames(&fnlist, destination, pattern, 0, 0);" [=[    fnlist_getnames(&fnlist, destination, pattern, 0, 0);
    extern void androidFilterUserMapList(fnlist_t *,const char *);
    if (!Bstrcasecmp(pattern, "*.map")) androidFilterUserMapList(&fnlist,destination);]=] source_contents "${source_contents}")

        set(source_contents "#include <SDL.h>\n${source_contents}")
        # Native save slots keep their callback; Android owns the name transaction.
        include("${CMAKE_CURRENT_LIST_DIR}/nblood_save_name.cmake")
        NBloodConnectSaveName(source_contents)
        include("${CMAKE_CURRENT_LIST_DIR}/nblood_menu_choices.cmake")
        NBloodConnectSteppedSensitivity(source_contents)
        set(touch_slider_value [=[        sprintf(buffer, "%i ", nValue);]=])
        string(FIND "${source_contents}" "${touch_slider_value}" touch_slider_value_pos)
        if(touch_slider_value_pos LESS 0)
            message(FATAL_ERROR "NBlood touch slider display no longer matches pinned native source")
        endif()
        string(REPLACE "${touch_slider_value}" [=[        extern __attribute__((visibility("hidden"))) bool NBloodIsTouchSensitivitySlider(CGameMenuItemSlider const *);
        if (NBloodIsTouchSensitivitySlider(this))
            snprintf(buffer, sizeof(buffer), "%.1f ", 1.f + .5f * nValue);
        else
            sprintf(buffer, "%i ", nValue);]=] source_contents "${source_contents}")


        string(REPLACE [=[
    gMenuTextMgr.DrawText(m_pzText, m_nFont, x, m_nY, shade, pal, true);
    if (bEnable && MOUSEACTIVECONDITIONAL(!gGameMenuMgr.MouseOutsideBounds(&gGameMenuMgr.m_mousepos, x<<16, y<<16, width<<16, height<<16)))]=] [=[
    gMenuTextMgr.DrawText(m_pzText, m_nFont, x, m_nY, shade, pal, true);
    extern CGameMenu menuMainWithSave;
    if (pMenu == &menuMainWithSave)
    {
        x = m_nX;
        y -= 3;
        width = m_nWidth;
        height = 17;
    }
    if (bEnable && MOUSEACTIVECONDITIONAL(!gGameMenuMgr.MouseOutsideBounds(&gGameMenuMgr.m_mousepos, x<<16, y<<16, width<<16, height<<16)))]=] source_contents "${source_contents}")
        string(REPLACE [=[
    // Display the mouse cursor, except on touch devices.
    if (MOUSEACTIVECONDITION)
    {
        vec2_t cursorpos = { m_mousepos.x + (7 << 16), m_mousepos.y + (6 << 16) };

        if ((unsigned) mousetile < MAXTILES)
        {
            int32_t scale = 65536;
            int16_t rotate = 768;
            uint32_t stat = 2|4|8;
            int8_t alpha = MOUSEALPHA; //CURSORALPHA;
            rotatesprite_fs_alpha(cursorpos.x, cursorpos.y, scale, rotate, mousetile, 0, 0, stat, alpha);
        }
    }
    else
]=] "    if (!MOUSEACTIVECONDITION)\n" source_contents "${source_contents}")
        string(REPLACE "    gInputMode = INPUT_MODE_1;" "    gInputMode = INPUT_MODE_1;\n    NBloodAndroidMenuMode(pActiveMenu == &menuUserMap ? 8 : 3);" source_contents "${source_contents}")
        string(REPLACE "            pActiveMenu = pMenuStack[nMenuPointer-1];" "        {\n            pActiveMenu = pMenuStack[nMenuPointer-1];\n            NBloodAndroidMenuMode(pActiveMenu == &menuUserMap ? 8 : 3);\n        }" source_contents "${source_contents}")
        string(REPLACE "    gInputMode = INPUT_MODE_0;" "    gInputMode = INPUT_MODE_0;\n    NBloodAndroidMenuMode(0);" source_contents "${source_contents}")
        string(REPLACE "    if (mousestatus && g_mouseClickState == MOUSE_PRESSED)\n        m_mousedownpos = m_mousepos;" [=[
    extern vec2_t g_nbloodMenuPress;
    if (mousestatus && g_mouseClickState == MOUSE_RELEASED)
        mouseReadAbs(&m_mousedownpos, &g_nbloodMenuPress);
    if (mousestatus && g_mouseClickState == MOUSE_PRESSED)
        m_mousedownpos = m_mousepos;]=] source_contents "${source_contents}")
        string(REPLACE "void CGameMenuMgr::Draw(void)\n{" [=[
void CGameMenuMgr::Draw(void)
{
    extern void androidBeginMenu2D();
    androidBeginMenu2D();
    extern bool g_nbloodMenuTouchPending;
    extern vec2_t g_nbloodMenuPress;
    if (g_nbloodMenuTouchPending)
    {
        g_nbloodMenuTouchPending = false;
        if (mouseReadAbs(&m_mousepos, &g_mouseAbs))
        {
            mouseReadAbs(&m_mousedownpos, &g_nbloodMenuPress);
            m_mouselastactivity = (int)totalclock;
            m_mousewake_watchpoint = 0;
            m_mousecaught = 0;
        }
    }]=] source_contents "${source_contents}")
        string(REPLACE "bool CGameMenuFileSelect::Event(CGameMenuEvent &event)\n{" [=[
bool CGameMenuFileSelect::Event(CGameMenuEvent &event)
{
    if (event.at0 == kMenuEventBackSpace && NBloodAndroidIsUserMap())
    {
        SetDestinationToParentDir();
        FileSelectInit();
        return false;
    }]=] source_contents "${source_contents}")
        set(source_contents "class CGameMenu;\nextern CGameMenu menuUserMap;\nvoid NBloodAndroidMenuMode(int);\nbool NBloodAndroidIsUserMap();\n${source_contents}")
    elseif(source_name STREQUAL "mirrors")
        string(REPLACE "#ifdef POLYMER\nvoid PolymerRORCallback" [=[
#ifdef POLYMER
using BloodPortalCallback = void (*)(int16_t, int16_t, int8_t, int16_t *, int32_t *, int32_t *, int32_t *);
void polymer_setrorcallback(BloodPortalCallback);
void PolymerRORCallback]=] source_contents "${source_contents}")
        string(REPLACE "    int nMirror;\n\n    if ((nMirror = ROR_FindBySector(sectnum, rorstat)) >= 0)"
            "    // The renderer passes the sector holding the source surface.\n    int nMirror = mirrorcnt;\n    while (--nMirror >= 0 && (mirror[nMirror].type != rorstat || mirror[nMirror].thisID != sectnum)) {}\n\n    if (nMirror >= 0)"
            source_contents "${source_contents}")
    elseif(source_name STREQUAL "screen")
        string(REPLACE "#ifdef USE_OPENGL\n    glrendmode = REND_POLYMOST;\n#endif\n    engineInit();"
            "    engineInit();" source_contents "${source_contents}")
    elseif(source_name STREQUAL "levels")
        string(REPLACE "void levelLoadDefaults(void)" "#include \"${CMAKE_CURRENT_LIST_DIR}/nblood_cryptic.inc\"\nvoid levelLoadDefaults(void)" source_contents "${source_contents}")
        string(REPLACE "gEpisodeCount = i;" "gEpisodeCount = i;\n    appendCryptic();" source_contents "${source_contents}")
        string(REPLACE "void levelAddUserMap(const char *pzMap)\n{" "void levelAddUserMap(const char *pzMap)\n{\n    if (selectActiveCampaignMap(pzMap) || selectCrypticMap(pzMap)) return;" source_contents "${source_contents}")
    elseif(source_name STREQUAL "loadsave")
        string(REPLACE "void LoadSavedInfo(void)\n{" "#include \"${CMAKE_CURRENT_LIST_DIR}/nblood_scoped_saves.inc\"\nvoid LoadSavedInfo(void)\n{\n    if (NBloodLoadScopedSaveHeaders()) return;"
            source_contents "${source_contents}")
        if(NOT source_contents MATCHES "NBloodLoadScopedSaveHeaders\\(\\)")
            message(FATAL_ERROR "NBlood save discovery hook did not match pinned source")
        endif()
        string(REPLACE "    InitSectorFX();" "    extern void androidEpisodeArt(const GAMEOPTIONS &);\n    androidEpisodeArt(gGameOptions);\n    InitSectorFX();" source_contents "${source_contents}")
    elseif(source_name STREQUAL "sound")
        string(REPLACE "    InitMusicDevice();" "    InitMusicDevice();\n    LOG_F(INFO, \"Blood MIDI device=%d FX=%d music=%d\", int(MIDI_GetDevice()), FXVolume, MusicVolume);" source_contents "${source_contents}")
        string(REPLACE "void InitMusicDevice(void)\n{" "void InitMusicDevice(void)\n{\n    NBloodAndroidMidiDefaults(MusicDevice, SF2_BankFile, sizeof(SF2_BankFile));" source_contents "${source_contents}")
        string(REPLACE "        int32_t retval = MUSIC_PlaySong" "        MUSIC_SetVolume(MusicVolume);\n        int32_t retval = MUSIC_PlaySong" source_contents "${source_contents}")
        string(REPLACE "        bWaveMusic = false;\n        ALIGNED_FREE_AND_NULL(pSongPtr);" "        bWaveMusic = false;\n        LOG_F(INFO, \"NBlood MIDI playing: %s%s\", fp < 0 ? \"SOUND.RFF/\" : \"\", songName);\n        ALIGNED_FREE_AND_NULL(pSongPtr);" source_contents "${source_contents}")
        string(REPLACE "        MUSIC_SetVolume(MusicVolume);\n        MUSIC_SetVolume(MusicVolume);" "        MUSIC_SetVolume(MusicVolume);" source_contents "${source_contents}")
        string(REPLACE "    int32_t fp = S_OpenAudio(songName, 0, 1);" "    hSong = gSoundRes.Lookup(songName, \"MID\");\n    int32_t fp = hSong ? -1 : S_OpenAudio(songName, 0, 1);" source_contents "${source_contents}")
        set(source_contents "#include <stddef.h>\nvoid NBloodAndroidMidiDefaults(int &, char *, size_t);\n${source_contents}")
        include("${CMAKE_CURRENT_LIST_DIR}/nblood-music.cmake")
    elseif(source_name STREQUAL "replace")
        # Keep all engine callers on the same pinned animation calculation.
        # The light samples the next simulation clock, which the renderer uses
        # after ProcessFrame increments gFrameClock.
        string(REPLACE "\r\n" "\n" source_contents "${source_contents}")
        string(SHA256 replace_hash "${source_contents}")
        if(NOT replace_hash STREQUAL "f26aed0d7e6637c746acc2a40400d14a5f4526d1ab94e13a4c98bab8abdb0f7f")
            message(FATAL_ERROR "Revalidate pinned NBlood animation clock")
        endif()
        string(REPLACE "int qanimateoffs(int a1, int a2)"
            "__attribute__((visibility(\"hidden\"))) int NBloodAnimationOffsetAtClock(int a1, int a2, int frameClock)" source_contents "${source_contents}")
        string(REPLACE "            int const frameClock = (int)(editstatus ? totalclocklock : gFrameClock);\n"
            "" source_contents "${source_contents}")
        string(REPLACE "void qloadpalette()" [=[
int qanimateoffs(int a1, int a2)
{
    return NBloodAnimationOffsetAtClock(a1, a2, (int)(editstatus ? totalclocklock : gFrameClock));
}

void qloadpalette()]=] source_contents "${source_contents}")
    elseif(source_name STREQUAL "actor")
        # A triggered object can change type immediately while actPostSprite
        # defers its stat change. Even vanilla must not index outside thingInfo.
        set(actor_thing_guard_old "if (VanillaMode() || (pSprite->type >= kThingBase && pSprite->type < kThingMax))")
        set(actor_thing_guard_new "if (pSprite->type >= kThingBase && pSprite->type < kThingMax)")
        string(FIND "${source_contents}" "${actor_thing_guard_old}" actor_thing_guard_offset)
        if(actor_thing_guard_offset LESS 0)
            message(FATAL_ERROR "Missing pinned NBlood post-trigger thing bounds guard")
        endif()
        string(REPLACE "${actor_thing_guard_old}" "${actor_thing_guard_new}" source_contents "${source_contents}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/nblood_lights.inc")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/nblood_prox_light.h")
        set(source_contents "#include \"${CMAKE_CURRENT_LIST_DIR}/nblood_prox_light.h\"\n#include \"crc32.h\"\n${source_contents}")
        file(READ "${CMAKE_CURRENT_LIST_DIR}/nblood_lights.inc" android_lights)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/nblood_held_prox_light.inc")
        set(held_actor_hook "void actDoLight(int nSprite)")
        string(FIND "${source_contents}" "${held_actor_hook}" held_actor_index)
        if(held_actor_index LESS 0)
            message(FATAL_ERROR "Missing NBlood held proximity owner hook")
        endif()
        string(REPLACE "${held_actor_hook}" "#include \"${CMAKE_CURRENT_LIST_DIR}/nblood_held_prox_light.inc\"\n${held_actor_hook}" source_contents "${source_contents}")
        # The renderer rebuilds its light array on map and mode changes.
        # Drop old ownership before any slot can be recycled for a map light.
        string(APPEND source_contents [=[
#ifdef POLYMER
void NBloodForgetLightSlots()
{
    NBloodForgetHeldProxSprite(-1);
    for (auto &entry : gPolymerLight)
    {
        entry.lightptr = nullptr;
        entry.lightId = -1;
        entry.lightcount = 0;
        entry.lightmaxrange = 0;
    }
}
#endif
]=])
        set(light_hook "        if (pr_lighting != 1)\n            return;\n\n        switch (pSprite->statnum)")
        string(FIND "${source_contents}" "${light_hook}" light_index)
        if(light_index LESS 0)
            message(FATAL_ERROR "Missing NBlood actDoLight hook")
        endif()
        string(REPLACE "${light_hook}" [=[
        auto &owned = gPolymerLight[nSprite];
        if (!owned.lightptr) owned.lightcount = 0;
        if (pr_lighting != 1)
        {
            if (owned.lightptr) DeleteLight(nSprite);
            owned.lightcount = 0;
            return;
        }
        /*ANDROID_DECORATION_LIGHTS*/
        // A disabled/deleted FX must not retain a previous decoration's slot.
        if (owned.lightcount && pSprite->statnum != kStatProjectile && pSprite->statnum != kStatFlare &&
            pSprite->statnum != kStatThing)
        {
            DeleteLight(nSprite);
            owned.lightcount = 0;
        }
        /*ANDROID_MOVING_LIGHTS*/
        switch (pSprite->statnum)]=] source_contents "${source_contents}")
        string(REPLACE "/*ANDROID_DECORATION_LIGHTS*/" "#include \"${CMAKE_CURRENT_LIST_DIR}/nblood_decorations.inc\"" source_contents "${source_contents}")
        string(REPLACE "/*ANDROID_MOVING_LIGHTS*/" "${android_lights}" source_contents "${source_contents}")
    elseif(source_name STREQUAL "db")
        set(held_db_hook "void DeleteLight(int32_t s)\n{")
        string(FIND "${source_contents}" "${held_db_hook}" held_db_index)
        if(held_db_index LESS 0)
            message(FATAL_ERROR "Missing NBlood held light deletion hook")
        endif()
        string(REPLACE "${held_db_hook}" [=[__attribute__((visibility("hidden"))) void NBloodForgetHeldProxSprite(int);
void DeleteLight(int32_t s)
{
    NBloodForgetHeldProxSprite(s);]=] source_contents "${source_contents}")
    elseif(source_name STREQUAL "demo")
        string(REPLACE "    if (!CGameMenuMgr::m_bActive)\n    {\n        gGameMenuMgr.Push(&menuMain, -1);"
            "    if (androidMenuDemo && !CGameMenuMgr::m_bActive)\n    {\n        gGameMenuMgr.Push(&menuMain, -1);" source_contents "${source_contents}")
        string(REPLACE "                    if (nDemosFound > 1)" [=[
                    if (!androidMenuDemo)
                    {
                        Close();
                        gQuitGame = true;
                        return;
                    }
                    if (nDemosFound > 1)]=] source_contents "${source_contents}")
        string(REPLACE "bool CDemo::SetupPlayback(const char *pzFile)\n{" [=[
bool androidMenuDemo = false;
bool CDemo::SetupPlayback(const char *pzFile)
{
    androidMenuDemo = pzFile == nullptr;]=] source_contents "${source_contents}")
    elseif(source_name STREQUAL "view")
        set(held_view_hook "void viewDrawScreen(void)\n{")
        string(FIND "${source_contents}" "${held_view_hook}" held_view_index)
        if(held_view_index LESS 0)
            message(FATAL_ERROR "Missing NBlood held proximity view hook")
        endif()
        string(REPLACE "${held_view_hook}" [=[#ifdef POLYMER
__attribute__((visibility("hidden"))) void NBloodUpdateHeldProxLight(PLAYER *, int);
#endif
void viewDrawScreen(void)
{
#ifdef POLYMER
    const bool heldProxVisible = gGameStarted && !gPaused && !CGameMenuMgr::m_bActive && !gDemo.at1 &&
        gView && gView == gMe && gViewMode == 3 && !gOverlayMap && gViewPos == VIEWPOS_0;
    if (!heldProxVisible) NBloodUpdateHeldProxLight(nullptr, (int)totalclock);
#endif]=] source_contents "${source_contents}")
        # Read the primary first-person camera once per frame. The common
        # Build inspector owns ray selection, ART sampling and overlay state.
        set(source_contents "#include \"${EDUKE_ROOT}/source/build/include/android_tile_inspector.h\"\n${source_contents}")
        string(REPLACE "void viewDrawScreen(void)\n{" [=[void viewDrawScreen(void)
{
#if DIAGNOSTICS
    bool const inspectTile = AndroidDiagnosticsEnabled() && gGameStarted && !gPaused &&
        !CGameMenuMgr::m_bActive && !gDemo.at1 && gViewMode == 3 && !gOverlayMap &&
        gViewPos == VIEWPOS_0;
    if (!inspectTile) AndroidTileInspector::clear();
#endif]=] source_contents "${source_contents}")
        string(REPLACE "        DrawMirrors(cX, cY, cZ, cA, q16horiz + fix16_from_int(defaultHoriz) + deliriumPitchI, gInterpolate, bLink && !VanillaMode() ? gViewIndex : -1);" [=[
#if DIAGNOSTICS
        if (inspectTile && !isCamera && (unsigned)nSectnum < (unsigned)numsectors)
            AndroidTileInspector::sample(timerGetTicks(), gView->pSprite->index, cX, cY, cZ, nSectnum,
                fix16_to_int(cA), fix16_to_float(q16horiz + fix16_from_int(defaultHoriz) + deliriumPitchI),
                float(defaultHoriz), [](int i) {
                    return sprite[i].statnum != kStatMarker && sprite[i].statnum != kStatPathMarker;
                });
        else AndroidTileInspector::clear();
#endif
        DrawMirrors(cX, cY, cZ, cA, q16horiz + fix16_from_int(defaultHoriz) + deliriumPitchI, gInterpolate, bLink && !VanillaMode() ? gViewIndex : -1);]=] source_contents "${source_contents}")
        string(FIND "${source_contents}" "AndroidTileInspector::sample(" inspector_hook)
        if(inspector_hook LESS 0)
            message(FATAL_ERROR "Missing NBlood tile inspector primary-camera hook")
        endif()
        # The primary view may redraw rooms up to 32 times (RORHACK). Update
        # the held light once before entering that retry loop, not per pass.
        set(held_draw_hook "        ClearGotSectorSectorFX();\nRORHACK:")
        string(FIND "${source_contents}" "${held_draw_hook}" held_draw_index)
        if(held_draw_index LESS 0)
            message(FATAL_ERROR "Missing NBlood held proximity primary render hook")
        endif()
        string(REPLACE "${held_draw_hook}" [=[#ifdef POLYMER
        if (heldProxVisible)
            NBloodUpdateHeldProxLight(!isCamera
#ifdef NOONE_EXTENSIONS
                && gView->sceneQav < 0
#endif
                ? gView : nullptr, (int)totalclock);
#endif
        ClearGotSectorSectorFX();
RORHACK:]=] source_contents "${source_contents}")
        # Retail CRC does not guarantee the optional widescreen pack exists.
        string(REPLACE "    if ((blood_globalflags&BLOOD_FORCE_WIDELOADSCREEN)"
            [=[    auto const hasTile = [](int id) { return tilesiz[id].x > 0 && tilesiz[id].y > 0; };
    bool const hasWideArt = hasTile(kLoadScreenWideBack) && hasTile(kLoadScreenWideLeft)
                         && hasTile(kLoadScreenWideRight) && hasTile(kLoadScreenWideMiddle);
    if (yxaspect < 65536 && !hasWideArt)
    {
        rotatesprite(160<<16, 100<<16, 65536, 0, kLoadScreen, 0, 0, 64+8+2, 0, 0, xdim-1, ydim-1);
        return;
    }
    if ((blood_globalflags&BLOOD_FORCE_WIDELOADSCREEN)]=] source_contents "${source_contents}")
        set(source_contents "#include \"${EDUKE_ROOT}/source/build/include/android_menu_runtime.h\"\n${source_contents}")
        string(REPLACE "        if (gShowFps)\n        {" [=[        if (gShowFps == 1)
        {
            auto const pos = AndroidGetFpsPosition(xdim, ydim);
            int const value = ClipRange(Blrintf(lastFPS), 0, 9999);
            // 2190 is the original HP art. 9220 lives in the optional widescreen pack.
            int const zoom = pos.zoom;
            int const tile = tilesiz[2190].x > 0 ? 2190 : kSBarNumberHealth;
            int const digits = value >= 1000 ? 4 : value >= 100 ? 3 : value >= 10 ? 2 : 1;
            int const halfWidth = (digits-1) * (tilesiz[tile].x+1) * zoom / 131072;
            int const left = max(0, pos.x - halfWidth);
            DrawStatNumber("%d", value, tile, left, pos.y, -128, 0, RS_ALIGN_L, zoom);
#if DIAGNOSTICS
            static bool reported = false;
            if (!reported && value > 0)
            {
                LOG_F(INFO, "NBlood FPS submitted tile=%d size=%dx%d value=%d x=%d y=%d zoom=%d",
                      tile, tilesiz[tile].x, tilesiz[tile].y, value, left, pos.y, zoom);
                reported = true;
            }
#endif
        }
        else if (gShowFps > 1)
        {]=] source_contents "${source_contents}")
        # Adjust temporary display sprites only. Keep unlit torches and original ART intact.
        string(REPLACE "                        pTSprite->picnum++;\n                        viewAddEffect(nTSprite, kViewEffectTorchHigh);" [=[                        pTSprite->picnum++;
                        if (AndroidBloodLightsEnabled()) pTSprite->shade = -128;
                        viewAddEffect(nTSprite, kViewEffectTorchHigh);]=] source_contents "${source_contents}")
        string(REPLACE "        pTSprite->shade = ClipRange(nShade, -128, 127);" [=[        pTSprite->shade = ClipRange(nShade, -128, 127);
        if ((pTSprite->statnum != kStatDecoration || AndroidBloodLightsEnabled()) && bloodEmission(pTSprite->statnum, pTSprite->type, nTile, !pTXSprite || pTXSprite->state).bright)
            pTSprite->shade = -128;
        if ((pTSprite->statnum == kStatProjectile || pTSprite->statnum == kStatFlare) &&
            (pTSprite->type == kMissileFlareRegular || pTSprite->type == kMissileFlareAlt))
            pTSprite->shade = -128;]=] source_contents "${source_contents}")
        string(REPLACE "void viewDrawScreen(void)\n{" [=[void viewDrawScreen(void)
{
    extern bool androidMenuDemo;
    bool const hideDemoHud = androidMenuDemo && gDemo.at1 && CGameMenuMgr::m_bActive;]=] source_contents "${source_contents}")
        string(REPLACE "if (gAimReticle)" "if (!hideDemoHud && gAimReticle)" source_contents "${source_contents}")
        # Preserve UpdateFrame for users with a reduced 3D viewport.
        string(REPLACE "    UpdateStatusBar(arg);" [=[    extern bool androidMenuDemo;
    if (!(androidMenuDemo && gDemo.at1 && CGameMenuMgr::m_bActive))
        UpdateStatusBar(arg);]=] source_contents "${source_contents}")
        string(REPLACE "    if (byte_1A76C6)\n    {\n        DrawStatSprite(2048," "    if (!hideDemoHud && byte_1A76C6)\n    {\n        DrawStatSprite(2048," source_contents "${source_contents}")
        string(REPLACE "    viewDisplayMessage();\n    CalcFrameRate();" "    if (!hideDemoHud) viewDisplayMessage();\n    CalcFrameRate();" source_contents "${source_contents}")
        string(REPLACE "    viewDrawMapTitle();\n    viewDrawAimedPlayerName();\n    viewPrintFPS();" [=[    if (!hideDemoHud)
    {
        viewDrawMapTitle();
        viewDrawAimedPlayerName();
        viewPrintFPS();
    }]=] source_contents "${source_contents}")
        string(REPLACE "        gViewMap.Process(cX, cY, nAng);" [=[
        extern void NBloodApplyMapGestures();
        NBloodApplyMapGestures();
        gViewMap.Process(cX, cY, nAng);]=] source_contents "${source_contents}")
        set(source_contents "#include <SDL.h>\n${source_contents}")
        if(DIAGNOSTICS)
        string(REPLACE "void viewDrawScreen(void)\n{" [=[
void viewDrawScreen(void)
{
    struct SceneProfile
    {
        uint64_t start = SDL_GetPerformanceCounter();
        uint64_t input = 0, rooms = 0, sprites = 0, masks = 0;
        unsigned calls = 0;
        ~SceneProfile()
        {
            if (!calls || videoGetRenderMode() != REND_POLYMER) return;
            static uint64_t inputTicks, roomsTicks, spritesTicks, masksTicks, tailTicks;
            static unsigned frames, roomCalls;
            inputTicks += input;
            roomsTicks += rooms;
            spritesTicks += sprites;
            masksTicks += masks;
            tailTicks += SDL_GetPerformanceCounter() - start - input - rooms - sprites - masks;
            roomCalls += calls;
            if (++frames == 120)
            {
                double const scale = 1000.0 / (SDL_GetPerformanceFrequency() * frames);
                LOG_F(INFO, "NBlood view profile: beforeRooms=%.2f ms rooms=%.2f ms sprites=%.2f ms masks=%.2f ms other=%.2f ms calls=%.2f",
                      inputTicks * scale, roomsTicks * scale, spritesTicks * scale,
                      masksTicks * scale, tailTicks * scale, double(roomCalls) / frames);
                inputTicks = roomsTicks = spritesTicks = masksTicks = tailTicks = 0;
                frames = roomCalls = 0;
            }
        }
    } sceneProfile;]=] source_contents "${source_contents}")
        string(REPLACE "        renderDrawRoomsQ16(cX, cY, cZ, cA, q16horiz + fix16_from_int(defaultHoriz) + deliriumPitchI, nSectnum);" [=[
        auto const roomsStart = SDL_GetPerformanceCounter();
        if (sceneProfile.calls++ == 0) sceneProfile.input = roomsStart - sceneProfile.start;
        renderDrawRoomsQ16(cX, cY, cZ, cA, q16horiz + fix16_from_int(defaultHoriz) + deliriumPitchI, nSectnum);
        auto const spritesStart = SDL_GetPerformanceCounter();
        sceneProfile.rooms += spritesStart - roomsStart;]=] source_contents "${source_contents}")
        string(REPLACE "        sub_5571C(1);" [=[
        auto const masksStart = SDL_GetPerformanceCounter();
        sceneProfile.sprites += masksStart - spritesStart;
        sub_5571C(1);]=] source_contents "${source_contents}")
        string(REPLACE "        gView->pSprite->cstat = bakCstat;\n\n        if (nTilt" [=[
        sceneProfile.masks += SDL_GetPerformanceCounter() - masksStart;
        gView->pSprite->cstat = bakCstat;

        if (nTilt]=] source_contents "${source_contents}")
        endif()
    elseif(source_name STREQUAL "blood")
        # The local Android stick is sampled at the native FIFO boundary, not
        # by frame-rate-dependent keyboard emulation. Keep all other input
        # and the original catch-up loop unchanged.
        set(tick_input_old "                        netGetInput();")
        string(FIND "${source_contents}" "${tick_input_old}" tick_input_pos)
        if(tick_input_pos LESS 0)
            message(FATAL_ERROR "Revalidate NBlood Android movement FIFO boundary")
        endif()
        string(REPLACE "${tick_input_old}" [=[                        extern void NBloodAndroidApplyTickMovement(GINPUT &);
                        int16_t const nativeForward = gNetInput.forward, nativeStrafe = gNetInput.strafe;
                        NBloodAndroidApplyTickMovement(gNetInput);
                        netGetInput();
                        gNetInput.forward = nativeForward;
                        gNetInput.strafe = nativeStrafe;]=] source_contents "${source_contents}")
        string(REPLACE [=[        if (findfrompath(pzFile, &pzFN)) return false; // failed to resolve the filename
        if (Bstat(pzFN, &st))
        {
            Xfree(pzFN);
            return false;
        } // failed to stat the file
        Xfree(pzFN);]=] [=[        if (getenv("EDUKE32_SAF_READ_TREE"))
        {
            auto fd=kopen4load(pzFile,0);
            if(fd<0)return false;
            kclose(fd);
        }
        else
        {
            if (findfrompath(pzFile, &pzFN)) return false;
            if (Bstat(pzFN, &st)){Xfree(pzFN);return false;}
            Xfree(pzFN);
        }]=] source_contents "${source_contents}")
        # Parse options before mounting resources, open explicit demos only after mounting.
        string(REPLACE "bool bNoDemo = false;" "static const char *androidPlaybackPath = nullptr;\nbool bNoDemo = false;" source_contents "${source_contents}")
        string(REPLACE "gDemo.SetupPlayback(OptArgv[0]);" "androidPlaybackPath = OptArgv[0];" source_contents "${source_contents}")
        string(REPLACE "    gDemo.LoadDemoInfo();" "    if (!androidPlaybackPath) gDemo.LoadDemoInfo();" source_contents "${source_contents}")
        string(REPLACE "    if (!bQuickStart)\n        credLogosDos();" "    if (!bQuickStart && !androidPlaybackPath)\n        credLogosDos();" source_contents "${source_contents}")
        string(REPLACE "    UpdateNetworkMenus();\n    if (!gDemo.at0" [=[    UpdateNetworkMenus();
    if (androidPlaybackPath)
    {
        if (bAddUserMap || bNoDemo || gGameOptions.nGameType != kGameTypeSinglePlayer ||
            !gDemo.SetupPlayback(androidPlaybackPath))
            ThrowError("Cannot play requested demo: %s", androidPlaybackPath);
        gGameMenuMgr.Deactivate();
        LOG_F(INFO, "Explicit demo opened: %s", androidPlaybackPath);
    }
    else if (!gDemo.at0]=] source_contents "${source_contents}")
        string(REPLACE "    if (dbLoadMap(pOpt" "    extern void androidEpisodeArt(const GAMEOPTIONS &);\n    androidEpisodeArt(*pOpt);\n    if (dbLoadMap(pOpt" source_contents "${source_contents}")
        string(REPLACE "    if (gDoQuickSave)" [=[
    extern int NBloodTakeQuickAction();
    if (!gDoQuickSave && gGameStarted && gGameOptions.nGameType == kGameTypeSinglePlayer)
        gDoQuickSave = NBloodTakeQuickAction();
    if (gDoQuickSave)]=] source_contents "${source_contents}")
        string(REPLACE "void StartLevel(GAMEOPTIONS *pOpt)\n{" [=[
void StartLevel(GAMEOPTIONS *pOpt)
{
    LOG_F(INFO, "NBlood level start E%dM%d", pOpt->nEpisode+1, pOpt->nLevel+1);]=] source_contents "${source_contents}")
        if(DIAGNOSTICS)
        string(REPLACE "                    viewDrawScreen();" [=[
                    auto const sceneStart = SDL_GetPerformanceCounter();
                    viewDrawScreen();
                    sceneTicks += SDL_GetPerformanceCounter() - sceneStart;]=] source_contents "${source_contents}")
        string(REPLACE "            frameJustDrawn = true;\n            videoNextPage();" [=[
            frameJustDrawn = true;
            auto const presentStart = SDL_GetPerformanceCounter();
            videoNextPage();
            presentTicks += SDL_GetPerformanceCounter() - presentStart;
            if (++measuredFrames == 120)
            {
                double const tickToAverageMs = 1000.0 / (performanceFrequency * measuredFrames);
                LOG_F(INFO, "NBlood frame timing: renderer=%d scene=%.2f ms present=%.2f ms",
                      videoGetRenderMode(), sceneTicks * tickToAverageMs, presentTicks * tickToAverageMs);
                measuredFrames = 0;
                sceneTicks = presentTicks = 0;
            }]=] source_contents "${source_contents}")
        endif()
        string(REPLACE "    scrSetGameMode(gSetup.fullscreen, gSetup.xdim, gSetup.ydim, gSetup.bpp);"
            "    scrSetGameMode(gSetup.fullscreen, gSetup.xdim, gSetup.ydim, gSetup.bpp);\n    LOG_F(INFO, \"NBlood video startup: renderer=%s (%d) depth=%d\", videoGetRenderMode() == REND_POLYMER ? \"Polymer\" : videoGetRenderMode() == REND_POLYMOST ? \"Polymost\" : \"Classic\", videoGetRenderMode(), bpp);"
            source_contents "${source_contents}")
        if(NBLOOD_POLYMER_PROBE)
            string(REPLACE "            MUSIC_Update();\n            CONTROL_BindsEnabled" [=[
            if (int const mode = AndroidMenuTakeRenderer(); mode >= 0)
            {
                int const renderer = mode == 0 ? REND_CLASSIC : mode == 3 ? REND_POLYMER : REND_POLYMOST;
                bool const applied = videoSetAndroidRenderer(renderer);
                if (applied)
                {
                    gSetup.fullscreen = fullscreen;
                    gSetup.xdim = xres;
                    gSetup.ydim = yres;
                    gSetup.bpp = bpp;
                    onvideomodechange(bpp > 8);
                    viewResizeView(gViewSize);
                    CONFIG_WriteSetup(0);
                }
                LOG_F(INFO, "NBlood renderer switch: requested=%d active=%d success=%d", renderer, videoGetRenderMode(), applied);
                AndroidMenuReportRenderer(applied ? (mode == 2 && bpp == 16 ? 1 : mode) : -1);
            }
            MUSIC_Update();
            CONTROL_BindsEnabled]=] source_contents "${source_contents}")
            set(source_contents "#include \"${EDUKE_ROOT}/source/build/include/android_menu_runtime.h\"\nbool videoSetAndroidRenderer(int32_t renderer);\n${source_contents}")
        endif()
        string(REPLACE "    static bool frameJustDrawn;\n    while (!gQuitGame)\n    {" [=[
    static bool frameJustDrawn;
    extern int mobile_halted;
    extern bool nblood_resumed;
#if DIAGNOSTICS
    uint64_t sceneTicks = 0, presentTicks = 0;
    int measuredFrames = 0;
    uint64_t const performanceFrequency = SDL_GetPerformanceFrequency();
#endif
    while (!gQuitGame)
    {
        gameHandleEvents();
        if (quitevent)
        {
            quitevent = 0;
            break;
        }
        // SDL blocks its event pump and pauses audio until Activity resumes.
        if (mobile_halted)
            continue;
        if (nblood_resumed)
        {
            nblood_resumed = false;
#ifdef POLYMER
            extern void NBloodReportPolymer(const char *);
            if (videoGetRenderMode() == REND_POLYMER) NBloodReportPolymer("resume");
#endif
            LOG_F(INFO, "NBlood resume active=%d E%dM%d ticks=%d", int(gGameStarted),
                  gGameOptions.nEpisode+1, gGameOptions.nLevel+1, int(gFrameClock));
            gNetFifoClock = totalclock;
        }
]=] source_contents "${source_contents}")
        string(REPLACE "            if (gameHandleEvents() && quitevent)\n            {\n                KB_KeyDown[sc_Escape] = 1;\n                quitevent = 0;\n            }" "" source_contents "${source_contents}")
        string(REPLACE "                gameHandleEvents();\n                videoClearScreen(0);\n                gGameMenuMgr.Draw();" [=[
                gameHandleEvents();
                if (quitevent)
                {
                    quitevent = 0;
                    ShutDown();
                    return 0;
                }
                if (mobile_halted)
                    continue;
                videoClearScreen(0);
                gGameMenuMgr.Draw();]=] source_contents "${source_contents}")
    elseif(source_name MATCHES "^(drivers|fx_man)$")
        if(source_name STREQUAL "fx_man")
            # Music calls MV_PlayMP3 directly. Keep sound effect dispatch unchanged.
            blood_audio_replace(source_contents "MV_PlayXA, MV_PlayXMP }" "MV_PlayXA, MV_PlayXMP, FX_BadFmt }")
            blood_audio_replace(source_contents "MV_PlayXA3D, MV_PlayXMP3D }" "MV_PlayXA3D, MV_PlayXMP3D, FX_BadFmt3D }")
        endif()
        string(REPLACE "#ifdef __linux__" "#if defined(__linux__) && !defined(__ANDROID__)" source_contents "${source_contents}")
    elseif(source_name STREQUAL "midi")
        # Keep NBlood's own sequencer headers and driver/state ABI. The exact
        # pinned implementation is the base of the Android-only numeric wrappers.
        file(SHA256 "${source_path}" midi_hash)
        if(NOT midi_hash STREQUAL "b73d515025329ea7551ca82c636bab870498de7f4df23936ba3fc5833434f639")
            message(FATAL_ERROR "NBlood pinned MIDI sequencer changed; review shared numeric wrappers")
        endif()
        set(midi_source "${EDUKE_ROOT}/source/audiolib/src/midi.cpp")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${midi_source}")
        file(READ "${midi_source}" source_contents)
        string(REPLACE "\"android_midi_core.h\"" "\"${EDUKE_ROOT}/source/build/include/android_midi_core.h\"" source_contents "${source_contents}")
    elseif(source_name STREQUAL "driver_sdl")
        # Same SDL driver, built with NBlood headers, 512 samples and no demo capture.
        set(sdl_driver "${EDUKE_ROOT}/source/audiolib/src/driver_sdl.cpp")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${sdl_driver}")
        file(READ "${sdl_driver}" source_contents)
        string(REPLACE "\"android_pcm_ring.h\"" "\"${EDUKE_ROOT}/source/build/include/android_pcm_ring.h\"" source_contents "${source_contents}")
        set(source_contents "#define EDUKE_SDL_DEFAULT_BUFFER 1\n${source_contents}")
    else()
        string(REPLACE "#ifdef __ANDROID__" "#if 0" source_contents "${source_contents}")
    endif()
    set(source_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-${source_name}.cpp")
    nblood_diagnostics(source_contents)
    file(CONFIGURE OUTPUT "${source_generated}" CONTENT "${source_contents}" @ONLY)
    get_filename_component(source_parent "${source_path}" DIRECTORY)
    set_source_files_properties("${source_generated}" PROPERTIES INCLUDE_DIRECTORIES "${source_parent}")
    list(APPEND blood_android_engine "${source_generated}")
endforeach()

# Keep the native Blood cache format and share the validated reader.
set(vox_source "${blood_root}/build/src/texcache.cpp")
set(vox_shared "${EDUKE_ROOT}/source/build/src/texcache.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${vox_source}" "${vox_shared}")
file(READ "${vox_source}" vox_original)
file(READ "${vox_shared}" vox_validated)
foreach(kind original validated)
    string(FIND "${vox_${kind}}" "voxmodel_t* voxcache_fetchvoxmodel(" begin_${kind})
    string(FIND "${vox_${kind}}" "void voxcache_writevoxmodel(" end_${kind})
    if(begin_${kind} LESS 0 OR end_${kind} LESS begin_${kind})
        message(FATAL_ERROR "Unexpected voxel cache reader")
    endif()
endforeach()
string(SUBSTRING "${vox_original}" 0 ${begin_original} vox_prefix)
string(SUBSTRING "${vox_original}" ${end_original} -1 vox_suffix)
math(EXPR reader_size "${end_validated} - ${begin_validated}")
string(SUBSTRING "${vox_validated}" ${begin_validated} ${reader_size} vox_reader)
# Share byte-identical cold key/header policy; retain Blood's file/GL ownership.
foreach(header hightile.h texcache.h)
    set(header_path "${blood_root}/build/include/${header}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${header_path}")
    file(READ "${header_path}" header_content)
    string(REPLACE "\r\n" "\n" header_content "${header_content}")
    string(SHA256 header_hash "${header_content}")
    if((header STREQUAL "hightile.h" AND NOT header_hash STREQUAL "0553fd41f690ecc322818cd72c4df79f86f8eb99cb0a92a6f6d2c2262b216fc6")
       OR (header STREQUAL "texcache.h" AND NOT header_hash STREQUAL "6d1a0bc00b1853443492a5dc706e347f31d1f9e9bc189b053a9551af29814432"))
        message(FATAL_ERROR "Revalidate NBlood texture cache policy ABI")
    endif()
endforeach()
# Isolate complete key function and header-policy block, then replace the
# exact original NBlood spans with the shared main Android variants.
foreach(kind key policy)
    if(kind STREQUAL "key")
        set(begin "char const * texcache_calcid(")
        set(end "\n}\n")
        set(expected "05e4c58212b2011d79d89a652a15dd70f32d03222cd0f71a9f32a98f5bd8c9b5")
    else()
        set(begin "    if (Bmemcmp(head->magic, TEXCACHEMAGIC, 4))")
        set(end "\n    return 1;")
        set(expected "e23a422b470bcea863b2e25f2efe811f39dc61573c11cf856d7ab4c29d849bbe")
    endif()
    string(FIND "${vox_prefix}" "${begin}" old_start)
    if(old_start LESS 0)
        message(FATAL_ERROR "NBlood texture cache ${kind} not found")
    endif()
    string(SUBSTRING "${vox_prefix}" ${old_start} -1 old_tail)
    string(FIND "${old_tail}" "${end}" old_len)
    if(old_len LESS 0)
        message(FATAL_ERROR "NBlood texture cache ${kind} end not found")
    endif()
    if(kind STREQUAL "key")
        math(EXPR old_len "${old_len}+3")
    endif()
    string(SUBSTRING "${old_tail}" 0 ${old_len} old_part)
    string(SHA256 old_hash "${old_part}")
    if(NOT old_hash STREQUAL expected)
        message(FATAL_ERROR "Revalidate NBlood texture cache ${kind} before sharing")
    endif()
    if(kind STREQUAL "key")
        string(FIND "${vox_validated}" "${begin}" new_start)
        string(SUBSTRING "${vox_validated}" ${new_start} -1 new_tail)
        string(FIND "${new_tail}" "${end}" new_len)
        math(EXPR new_len "${new_len}+3")
        string(SUBSTRING "${new_tail}" 0 ${new_len} new_part)
    else()
        string(FIND "${vox_validated}" "#ifdef __ANDROID__\n    err = EDukeTextureCacheHeaderPolicy(" new_start)
        if(new_start LESS 0)
            message(FATAL_ERROR "Shared texture cache header policy not found")
        endif()
        string(SUBSTRING "${vox_validated}" ${new_start} -1 new_tail)
        string(FIND "${new_tail}" "\n    return 1;" new_len)
        string(SUBSTRING "${new_tail}" 0 ${new_len} new_part)
        string(REGEX REPLACE "\n$" "" new_part "${new_part}")
        # Original old_policy ends immediately before a blank line.
        string(APPEND new_part "\n")
    endif()
    string(REPLACE "${old_part}" "${new_part}" vox_prefix "${vox_prefix}")
endforeach()
list(REMOVE_ITEM blood_engine "${vox_source}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/nblood-texcache.cpp" CONTENT "#include \"${EDUKE_ROOT}/source/build/include/android_voxel_cache.h\"\n#include \"${EDUKE_ROOT}/source/build/include/android_texture_cache_policy.h\"\n${vox_prefix}${vox_reader}${vox_suffix}" @ONLY)
list(APPEND blood_engine "${CMAKE_CURRENT_BINARY_DIR}/nblood-texcache.cpp")

add_library(nblood SHARED nblood_android.cpp "${blood_config_generated}" "${blood_input_generated}"
    "${EDUKE_ROOT}/source/audiolib/src/music.cpp"
    "${EDUKE_ROOT}/source/audiolib/src/driver_sf2.cpp"
    ${blood_android_engine} ${blood_engine} ${blood_game} ${blood_audio} ${blood_controls} ${blood_smacker} ${blood_imgui})
# Only replace the proven identical keyboard header, not its neighboring MACT headers.
set(blood_keyboard_header "${blood_root}/mact/include/keyboard.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_keyboard_header}")
file(SHA256 "${blood_keyboard_header}" blood_keyboard_hash)
if(NOT blood_keyboard_hash STREQUAL "4e2a4e6669314fa8694d65ffda02d8751ee6ba5d895490c9652ed95cf0e826a7")
    message(FATAL_ERROR "Revalidate NBlood keyboard header before sharing scan codes")
endif()
set(blood_keyboard_overlay "${CMAKE_CURRENT_BINARY_DIR}/nblood-keyboard-include")
file(MAKE_DIRECTORY "${blood_keyboard_overlay}")
foreach(header keyboard.h android_scancode_table.h)
    configure_file("${EDUKE_ROOT}/source/mact/include/${header}" "${blood_keyboard_overlay}/${header}" COPYONLY)
endforeach()
# Quoted includes from adjacent pinned MACT headers must resolve the same
# table, regardless of include order.
set(blood_keyboard_vfs "${CMAKE_CURRENT_BINARY_DIR}/nblood-keyboard-header.json")
file(CONFIGURE OUTPUT "${blood_keyboard_vfs}" CONTENT [=[
{
  "version": 0,
  "roots": [{
    "type": "file",
    "name": "@mp3_header@",
    "external-contents": "@CMAKE_CURRENT_BINARY_DIR@/nblood-multivoc.h",
    "use-external-name": false
  }, {
    "type": "file",
    "name": "@blood_root@/mact/include/keyboard.h",
    "external-contents": "@blood_keyboard_overlay@/keyboard.h",
    "use-external-name": false
  }]
}
]=] @ONLY)
target_compile_options(nblood PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-ivfsoverlay \"${blood_keyboard_vfs}\">")
target_include_directories(nblood BEFORE PRIVATE "${blood_keyboard_overlay}")
target_include_directories(nblood PRIVATE "${blood_root}/build/src")
target_include_directories(nblood PRIVATE "${blood_root}/blood/src")
foreach(component build audiolib mact libsmackerdec voidwrap glad imgui)
    target_include_directories(nblood PRIVATE "${blood_root}/${component}/include")
endforeach()

target_compile_definitions(nblood PRIVATE RENDERTYPESDL=1 SDL_TARGET=2 NOASM=1
    NOONE_EXTENSIONS=1 NETCODE_DISABLE DEBUGGINGAIDS=0)
target_compile_options(nblood PRIVATE -funsigned-char -fno-strict-aliasing -fexceptions)
target_link_libraries(nblood PRIVATE SDL2 eduke_menu log android dl m)

if(NBLOOD_POLYMER_PROBE)
    set(polymost_source "${blood_root}/build/src/polymost.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${polymost_source}")
    file(READ "${polymost_source}" polymost_contents)
    string(REPLACE [=[{ "r_pr_shadows",]=] [=[{ "r_pr_playershadow", "cast first-person player shadow", (void *) &pr_playerShadow, CVAR_BOOL, 0, 1 },
        { "r_pr_shadows",]=] polymost_contents "${polymost_contents}")
    string(REPLACE "((!glinfo.bufferstorage) || (!glinfo.sync))"
        "(!glinfo.bufferstorage || !glinfo.sync || !glIsSync || !glDeleteSync || !glFenceSync || !glClientWaitSync || !glBufferStorage || !glMapBufferRange)"
        polymost_contents "${polymost_contents}")
    string(REPLACE [=[
    for (int i=0; i<ARRAY_SSIZE(drawpolyVertsSync); i++)
        if (glIsSync(drawpolyVertsSync[i]))
            glDeleteSync(drawpolyVertsSync[i]);]=] [=[
    if (glIsSync && glDeleteSync)
        for (int i=0; i<ARRAY_SSIZE(drawpolyVertsSync); i++)
            if (drawpolyVertsSync[i] && glIsSync(drawpolyVertsSync[i]))
                glDeleteSync(drawpolyVertsSync[i]);]=] polymost_contents "${polymost_contents}")
    string(REPLACE "void polymost_glinit()\n{" [=[
void polymost_glinit()
{
    r_useindexedcolortextures = 0;
    LOG_F(INFO, "Android Polymost: RGBA ART textures enabled");]=] polymost_contents "${polymost_contents}")
    string(REPLACE "void polymost_finishBufferedDrawing(int mode)\n{"
        "void polymost_finishBufferedDrawing(int mode)\n{\n    constexpr bool androidPolymerUseClientArrays = true;\n#include \"${EDUKE_ROOT}/source/build/include/android_polymost_draw.inc\""
        polymost_contents "${polymost_contents}")
    string(REPLACE "    static int32_t fullbrightloadingpass = 0;" [=[
    if (!waloff[dapic] && (!bitmap_test(faketile, dapic) || faketiledata[dapic]))
        tileLoad(dapic);

    static int32_t fullbrightloadingpass = 0;]=] polymost_contents "${polymost_contents}")
    string(REPLACE "        sprintf(texcacheid, \"%08x\", firstint);"
        "        snprintf(texcacheid, sizeof(texcacheid), \"android-rgba-v2-%08x\", firstint);"
        polymost_contents "${polymost_contents}")
    string(REPLACE "    int32_t gotcache = texcache_readtexheader(texcacheid, &cachead, 0);\n\n    if (gotcache"
        "    int32_t gotcache = waloff[dapic] && texcache_readtexheader(texcacheid, &cachead, 0);\n\n    if (gotcache"
        polymost_contents "${polymost_contents}")
    string(REPLACE "        coltype *pic = (coltype *)Xmalloc(siz.x*siz.y*sizeof(coltype));\n\n        if (!waloff[dapic])" [=[
        if (!waloff[dapic])
            siz = tsiz = { 1, 1 };

        coltype *pic = (coltype *)Xmalloc(siz.x*siz.y*sizeof(coltype));

        if (!waloff[dapic])]=] polymost_contents "${polymost_contents}")
    string(REPLACE "        else if (polymost_want_npotytex(dameth, siz.y) && tsiz.x == siz.x && tsiz.y == siz.y)"
        "        else if (waloff[dapic] && polymost_want_npotytex(dameth, siz.y) && tsiz.x == siz.x && tsiz.y == siz.y)"
        polymost_contents "${polymost_contents}")
    string(REPLACE "    if (!gotcache && glinfo.texcompr && glusetexcache && glusetexcompr == 2 && dapic < MAXUSERTILES)"
        "    if (!gotcache && waloff[dapic] && glinfo.texcompr && glusetexcache && glusetexcompr == 2 && dapic < MAXUSERTILES)"
        polymost_contents "${polymost_contents}")
    # Share only the RGBA reduction. Refuse to replace a divergent upstream loop.
    set(mip_source "${EDUKE_ROOT}/source/build/src/polymost.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${mip_source}")
    file(READ "${mip_source}" mip_source_text)
    string(FIND "${polymost_contents}" "        for (bssize_t y=0; y<siz3.y; y++)" mip_begin)
    string(FIND "${polymost_contents}" "        if (!nomiptransfix)" mip_end)
    if(mip_begin LESS 0 OR mip_end LESS mip_begin)
        message(FATAL_ERROR "Missing NBlood mip reduction")
    endif()
    math(EXPR mip_length "${mip_end} - ${mip_begin}")
    string(SUBSTRING "${polymost_contents}" ${mip_begin} ${mip_length} mip_loop)
    string(STRIP "${mip_loop}" mip_body)
    string(FIND "${mip_source_text}" "#else\n        ${mip_body}\n#endif" mip_match)
    if(mip_match LESS 0)
        message(FATAL_ERROR "NBlood mip reduction differs from Build")
    endif()
    string(REPLACE "${mip_loop}" [=[        static_assert(sizeof(coltype) == 4 && offsetof(coltype, a) == 3);
        AndroidTexture_mipRGBA8(pic, siz2.x, siz2.y);

]=] polymost_contents "${polymost_contents}")
    set(polymost_contents "#include \"${EDUKE_ROOT}/source/build/include/android_texture_mip.h\"\n${polymost_contents}")
    # Share just the valid ART branch. NBlood owns its invalid-size fallback.
    set(art_start "            const int dofullbright")
    set(art_stop "\n        }\n\n        if (doalloc) glGenTextures")
    foreach(src IN ITEMS polymost_contents mip_source_text)
        string(FIND "${${src}}" "${art_start}" art_begin)
        string(FIND "${${src}}" "${art_stop}" art_end)
        if(art_begin LESS 0 OR art_end LESS_EQUAL art_begin)
            message(FATAL_ERROR "Missing valid ART conversion in ${src}")
        endif()
        math(EXPR art_length "${art_end} - ${art_begin}")
        string(SUBSTRING "${${src}}" ${art_begin} ${art_length} art_${src})
    endforeach()
    string(FIND "${art_mip_source_text}" "#ifdef __ANDROID__" art_if)
    string(FIND "${art_mip_source_text}" "#else\n" art_else)
    if(art_if LESS 0 OR art_else LESS_EQUAL art_if)
        message(FATAL_ERROR "Missing Build Android ART conversion")
    endif()
    string(SUBSTRING "${art_mip_source_text}" 0 ${art_if} art_prefix)
    math(EXPR art_body "${art_else} + 6")
    string(SUBSTRING "${art_mip_source_text}" ${art_body} -1 art_desktop)
    if(NOT "${art_prefix}${art_desktop}" STREQUAL "${art_polymost_contents}\n#endif")
        message(FATAL_ERROR "NBlood ART conversion differs from Build")
    endif()
    string(REPLACE "${art_polymost_contents}" "${art_mip_source_text}" polymost_contents "${polymost_contents}")
    set(polymost_contents "#include \"${EDUKE_ROOT}/source/build/include/android_art_expand.h\"\n${polymost_contents}")
    # Match the exact upstream bulk CPU texture preparation blocks.
    texture_prep_replace(polymost_contents "static void fixtransparency(" "\n}\n" 2
        "709cc82cc8096e2d731b15df101d44e05c6882754124a172a05a9f57a260f725"
        [=[static void fixtransparency(coltype *dapic, vec2_t dasiz, vec2_t dasiz2, int32_t dameth)
{
    static_assert(sizeof(coltype) == 4 && offsetof(coltype, a) == 3);
    EDukeTextureFixTransparency(dapic, dasiz.x, dasiz.y, dasiz2.x, dasiz2.y,
                                (dameth & DAMETH_MASKPROPS) != 0, (dameth & DAMETH_CLAMPED) != 0);
}]=])
    texture_prep_replace(polymost_contents "            if ((!(dameth & DAMETH_CLAMPED)) || facen) //Duplicate texture pixels"
        "\n\n            // end CODEDUP" 0
        "61df3873d791cd9ea1144b0356aa24c35f0df36c96b628367e2a94cc370b160b"
        [=[            EDukeTexturePrepareReplacement(pic, tsiz.x, tsiz.y, siz.x, siz.y,
                                           (!(dameth & DAMETH_CLAMPED)) || facen, !glinfo.bgra);]=])
    set(polymost_contents "#include \"${EDUKE_ROOT}/source/build/include/android_texture_prep.h\"\n${polymost_contents}")
    include("${CMAKE_CURRENT_LIST_DIR}/nblood_video_apply.cmake")
    NBloodConnectTextureApply(polymost_contents)
    set(polymost_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-polymost.cpp")
    nblood_diagnostics(polymost_contents)
    file(CONFIGURE OUTPUT "${polymost_generated}" CONTENT "${polymost_contents}" @ONLY)
    target_sources(nblood PRIVATE "${polymost_generated}")
    set(polymer_source "${EDUKE_ROOT}/source/build/src/polymer.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${polymer_source}")
    set(polymer_header_overlay "${CMAKE_CURRENT_BINARY_DIR}/nblood-polymer-headers.json")
    file(CONFIGURE OUTPUT "${polymer_header_overlay}" CONTENT [=[
{
  "version": 0,
  "roots": [
    {
      "type": "file",
      "name": "@blood_root@/build/include/polymer.h",
      "external-contents": "@EDUKE_ROOT@/source/build/include/polymer.h",
      "use-external-name": false
    },
    {
      "type": "file",
      "name": "@blood_root@/build/include/polymer_shader_bits.h",
      "external-contents": "@EDUKE_ROOT@/source/build/include/polymer_shader_bits.h",
      "use-external-name": false
    },
    {
      "type": "file",
      "name": "@blood_root@/build/include/android_palette_gl.h",
      "external-contents": "@EDUKE_ROOT@/source/build/include/android_palette_gl.h",
      "use-external-name": false
    }
  ]
}
]=] @ONLY)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${EDUKE_ROOT}/source/build/include/polymer.h" "${EDUKE_ROOT}/source/build/include/polymer_shader_bits.h" "${EDUKE_ROOT}/source/build/include/android_palette_gl.h")
    target_compile_options(nblood PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-ivfsoverlay \"${polymer_header_overlay}\">")
    target_include_directories(nblood PRIVATE "${EDUKE_ROOT}/source/build/src")
    file(READ "${polymer_source}" polymer_contents)
    string(FIND "${polymer_contents}" "static const GLfloat  skyboxdata" sky_table_start)
    if(sky_table_start LESS 0)
        message(FATAL_ERROR "NBlood Polymer skybox table missing; revalidate immutable tables")
    endif()
    string(SUBSTRING "${polymer_contents}" ${sky_table_start} -1 sky_table_tail)
    string(FIND "${sky_table_tail}" "\n};" sky_table_end)
    math(EXPR sky_table_length "${sky_table_end}+3")
    string(SUBSTRING "${sky_table_tail}" 0 ${sky_table_length} sky_table)
    string(SHA256 sky_table_sha "${sky_table}")
    if(NOT sky_table_sha STREQUAL "490900ae363d5ef8616c42d2e8452ed9403784ed665c357a1cdc4c8718c41902")
        message(FATAL_ERROR "NBlood Polymer skybox table changed; revalidate immutable tables")
    endif()
    string(REPLACE "${sky_table}" "#include \"${EDUKE_ROOT}/source/build/include/android_immutable_tables.h\"\n#define skyboxdata AndroidPolymerSkyboxData" polymer_contents "${polymer_contents}")

    string(REPLACE "#include \"polymer_android_visibility.h\"" [=[
fix16_t __fastcall gethiq16angle_threadsafe(int32_t, int32_t);
static bool polymost_prepareHudClientArrays() { return false; }
#include "polymer_android_visibility.h"]=] polymer_contents "${polymer_contents}")
    string(REPLACE "getshadefactor(shade)" "getshadefactor(shade, palnum)" polymer_contents "${polymer_contents}")
    string(REPLACE "(GLubyte)(getshadefactor(shade, palnum) * 0xFF)" "(GLubyte)(getshadefactor(shade, pal) * 0xFF)"
        polymer_contents "${polymer_contents}")
    string(REPLACE "    int32_t         i, j, t = AndroidProbeEnabled() ? timerGetTicks() : 0;" [=[
    // Use the configured pass budget, including zero. Shadow FBO limits
    // belong to the shared renderer and do not constrain point lights.
    pr_maxlightpasses = r_pr_maxlightpasses;
    int32_t         i, j, t = AndroidProbeEnabled() ? timerGetTicks() : 0;]=] polymer_contents "${polymer_contents}")
    string(REPLACE [=[
    if (usevoxels && !(spriteext[spritenum].flags & SPREXT_NOTMD)
        && (!depth || mirrors[depth-1].plane))
    {
        int const voxelId = (tsprflags & TSPR_FLAGS_SLAB) ? tspr->picnum : tiletovox[tspr->picnum];
        if ((unsigned)voxelId < MAXVOXELS && polymer_voxdraw(voxmodels[voxelId], tspr, voxelId))
            return;
    }]=] [=[
    extern bool NBloodDrawPolymerVoxel(tspriteptr_t);
    if ((!depth || mirrors[depth-1].plane) && NBloodDrawPolymerVoxel(tspr))
        return;
    if (tsprflags & TSPR_FLAGS_SLAB)
        return;]=] polymer_contents "${polymer_contents}")
    # DEF voxel models are handled above. A malformed model entry must not
    # dereference an unallocated model pointer in the unchanged MD2/MD3 path.
    string(REPLACE [=[
        tile2model[pTile].framenum >= 0 &&
        !(spriteext[spritenum].flags & SPREXT_NOTMD) &&
        models[tile2model[pTile].modelid]->mdnum != 1)]=] [=[
        tile2model[pTile].framenum >= 0 &&
        !(spriteext[spritenum].flags & SPREXT_NOTMD) && models &&
        (unsigned)tile2model[pTile].modelid < (unsigned)nextmodelid &&
        models[tile2model[pTile].modelid] &&
        models[tile2model[pTile].modelid] != (mdmodel_t *)-1 &&
        models[tile2model[pTile].modelid]->mdnum != 1)]=] polymer_contents "${polymer_contents}")
    string(REPLACE "    lightcount = 0;\n#ifdef __ANDROID__\n    androidLightOrderDirty = true;" [=[    lightcount = 0;
    extern void NBloodForgetLightSlots();
    NBloodForgetLightSlots();
#ifdef __ANDROID__
    androidLightOrderDirty = true;]=] polymer_contents "${polymer_contents}")
    # Only attempt indexed uploads when both original art and its palette are available.
    string(REPLACE "polymer_eligible_for_artmap(tilenum, pth))"
        "polymer_eligible_for_artmap(tilenum, pth) && waloff[tilenum] && basepaltable[curbasepal] && palookup[(uint8_t)pal])"
        polymer_contents "${polymer_contents}")
    string(REPLACE "    // --------- bit validation" [=[    if (!pr_lighting || !pr_maxlightpasses) matlightcount = 0;
    // --------- bit validation]=] polymer_contents "${polymer_contents}")
    string(REPLACE "int32_t             polymer_init(void)" [=[
void NBloodReportPolymer(const char *phase)
{
    if (DIAGNOSTICS) LOG_F(INFO, "Blood Polymer %s lighting=%d passes=%d/%d shadows=%d maps=%d/%d allocated=%d detail=%d/%d art=%d/%d",
          phase, pr_lighting, pr_maxlightpasses, r_pr_maxlightpasses, pr_shadows,
          pr_shadows ? min(pr_shadowcount, androidShadowTargets) : 0, pr_shadowcount,
          androidShadowTargets, clamp(pr_shadowdetail,0,2), pr_shadowdetail, int(polymer_useartmapping()), pr_artmapping);
}
int32_t             polymer_init(void)]=] polymer_contents "${polymer_contents}")
    string(REPLACE "    // Prime highpalookup maps" "    NBloodReportPolymer(\"init\");\n    // Prime highpalookup maps" polymer_contents "${polymer_contents}")
    string(REPLACE "            // smooth model shadows" [=[            static bool reportedShadow = false;
            if (DIAGNOSTICS && !reportedShadow)
            {
                LOG_F(INFO, "Blood Polymer first shadow target=%d", prlights[i].rtindex);
                reportedShadow = true;
            }
            // smooth model shadows]=] polymer_contents "${polymer_contents}")
    string(REPLACE "    lightcount++;" [=[
    lightcount++;
    static bool reportedRegistration;
    if (DIAGNOSTICS && !reportedRegistration)
    {
        LOG_F(INFO, "NBlood Polymer point light registered: id=%d sector=%d range=%d",
              lighti, light->sector, light->range);
        reportedRegistration = true;
    }]=] polymer_contents "${polymer_contents}")
    string(REPLACE "_pranimatespritesinfo asi;" [=[
_pranimatespritesinfo asi;
using BloodPortalCallback = void (*)(int16_t, int16_t, int8_t, int16_t *, int32_t *, int32_t *, int32_t *);
static BloodPortalCallback bloodPortalCallback;
void polymer_setrorcallback(BloodPortalCallback callback) { bloodPortalCallback = callback; }]=]
        polymer_contents "${polymer_contents}")
    string(REPLACE "        polymer_scansprites(sectorqueue[front], localtsprite, &localspritesortcnt);\n\n        doquery = 0;" [=[
        polymer_scansprites(sectorqueue[front], localtsprite, &localspritesortcnt);
        if (!depth && bloodPortalCallback)
        {
            int const sect = sectorqueue[front];
            auto queuePortal = [&](int tile, _prplane *plane, int8_t kind) {
                if (mirrorcount < ARRAY_SIZE(mirrorlist) && tile >= r_rortexture
                    && tile < r_rortexture + r_rortexturerange)
                    mirrorlist[mirrorcount++] = { plane, static_cast<int16_t>(sect), static_cast<int16_t>(-kind) };
            };
            queuePortal(sec->ceilingpicnum, &prsectors[sect]->ceil, 1);
            queuePortal(sec->floorpicnum, &prsectors[sect]->floor, 2);
        }
        doquery = 0;]=] polymer_contents "${polymer_contents}")
    string(REPLACE "        glClipPlane(GL_CLIP_PLANE0, plane);\n        polymer_inb4mirror" [=[
        int16_t portalSector = mirrorlist[i].sectnum;
        bool const bloodPortal = bloodPortalCallback && mirrorlist[i].wallnum < 0;
        glClipPlane(GL_CLIP_PLANE0, plane);
        if (!bloodPortal)
        {
        polymer_inb4mirror]=] polymer_contents "${polymer_contents}")
    string(REPLACE "        set_globalpos(-pz, px, -py * 16);\n\n        mirrors[depth++] = mirrorlist[i];\n        polymer_displayrooms(mirrorlist[i].sectnum);" [=[
        set_globalpos(-pz, px, -py * 16);
        }
        else
        {
            gx = px = globalposx;
            gy = py = globalposy;
            gz = pz = globalposz;
            bloodPortalCallback(portalSector, -1, -mirrorlist[i].wallnum, &portalSector, &px, &py, &pz);
            float const x = float(py - gy), y = -(pz - gz) / 16.f, z = float(gx - px);
            glTranslatef(-x, -y, -z);
            glPushMatrix();
            glLoadMatrixf(curskymodelviewmatrix);
            glTranslatef(-x, -y, -z);
            glGetFloatv(GL_MODELVIEW_MATRIX, curskymodelviewmatrix);
            glPopMatrix();
            set_globalpos(px, py, pz);
        }

        mirrors[depth++] = mirrorlist[i];
        polymer_displayrooms(portalSector);]=] polymer_contents "${polymer_contents}")
    string(REPLACE "        buildgl_setDisabled(GL_CLIP_PLANE0);\n        SWITCH_CULL_DIRECTION;\n        glMatrixMode(GL_MODELVIEW);" [=[
        buildgl_setDisabled(GL_CLIP_PLANE0);
        if (!bloodPortal)
            SWITCH_CULL_DIRECTION;
        glMatrixMode(GL_MODELVIEW);]=] polymer_contents "${polymer_contents}")
    string(REPLACE "        polymer_unbindmaterial(materialbits);\n\n        if (plane->lightcount" [=[
        static bool reportedWorldLight;
        if (DIAGNOSTICS && !reportedWorldLight && (materialbits & (1 << PR_BIT_POINT_LIGHT)))
        {
            LOG_F(INFO, "NBlood shared Polymer submitted dynamic point lighting on world geometry");
            reportedWorldLight = true;
        }
        polymer_unbindmaterial(materialbits);

        if (plane->lightcount]=] polymer_contents "${polymer_contents}")
    string(REPLACE [=[
                if (!depth && (overridematerial & (1 << PR_BIT_MIRROR_MAP)) &&
                     wall[sec->wallptr + i].overpicnum == 560 &&
                     wall[sec->wallptr + i].cstat & 32)
                {
                    mirrorlist[mirrorcount].plane = &prwalls[sec->wallptr + i]->mask;
                    mirrorlist[mirrorcount].sectnum = sectorqueue[front];
                    mirrorlist[mirrorcount].wallnum = sec->wallptr + i;
                    mirrorcount++;
                }]=] [=[
                if (!depth && mirrorcount < ARRAY_SIZE(mirrorlist) && (overridematerial & (1 << PR_BIT_MIRROR_MAP)))
                {
                    int16_t const wallId = sec->wallptr + i;
                    auto const &portalWall = wall[wallId];
                    if (portalWall.overpicnum == 560 && (portalWall.cstat & 32))
                        mirrorlist[mirrorcount++] = { &prwalls[wallId]->mask, sectorqueue[front], wallId };
                    else if (portalWall.picnum >= r_rortexture && portalWall.picnum < r_rortexture + r_rortexturerange)
                        mirrorlist[mirrorcount++] = { &prwalls[wallId]->wall, sectorqueue[front], wallId };
                }]=] polymer_contents "${polymer_contents}")
    string(REPLACE "            bloodPortalCallback(portalSector, -1, -mirrorlist[i].wallnum, &portalSector, &px, &py, &pz);" [=[
            bloodPortalCallback(portalSector, -1, -mirrorlist[i].wallnum, &portalSector, &px, &py, &pz);
            static bool reportedPortal;
            if (DIAGNOSTICS && !reportedPortal && portalSector != mirrorlist[i].sectnum)
            {
                LOG_F(INFO, "NBlood Polymer portal: sector=%d linked=%d kind=%d",
                      mirrorlist[i].sectnum, portalSector, -mirrorlist[i].wallnum);
                reportedPortal = true;
            }]=] polymer_contents "${polymer_contents}")
    string(REPLACE "    tileUpdatePicnum(&tspr->picnum, (unsigned)spritenum < MAXSPRITES ? spritenum+32768 : 0);"
        "    if (!(tsprflags & TSPR_FLAGS_SLAB))\n        tileUpdatePicnum(&tspr->picnum, (unsigned)spritenum < MAXSPRITES ? spritenum+32768 : 0);"
        polymer_contents "${polymer_contents}")
    string(REPLACE "    buildgl_setEnabled(GL_TEXTURE_2D);\n    i = 0;\n    j = 0;\n    int32_t const increment" [=[
    static int16_t reportedSky = -1;
    if (DIAGNOSTICS && reportedSky != tilenum)
    {
        LOG_F(INFO, "NBlood Polymer sky: base=%d first=%d size=%dx%d tiles=%d shade=%d",
              tilenum, skyTiles[0], tilesiz[skyTiles[0]].x, tilesiz[skyTiles[0]].y, numskytiles, shade);
        reportedSky = tilenum;
    }
    bool const skyCull = glIsEnabled(GL_CULL_FACE);
    buildgl_setDisabled(GL_CULL_FACE);
    buildgl_setEnabled(GL_TEXTURE_2D);
    i = 0;
    j = 0;
    int32_t const increment]=] polymer_contents "${polymer_contents}")
    string(REPLACE "    buildgl_bindSamplerObject(0, 0);\n    buildgl_setDisabled(GL_TEXTURE_2D);\n}\n\nstatic void         polymer_drawskybox"
        "    buildgl_bindSamplerObject(0, 0);\n    buildgl_setDisabled(GL_TEXTURE_2D);\n    if (skyCull) buildgl_setEnabled(GL_CULL_FACE);\n}\n\nstatic void         polymer_drawskybox"
        polymer_contents "${polymer_contents}")
    set(polymer_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-polymer.cpp")
    # The current shared Build source already contains the verified common light sorter.
    set(light_order_shared [=[    AndroidSortLightIds(androidOrderedLights, androidOrderedLightCount, &prlights,
                        sizeof(prlights[0]), offsetof(_prlight, priority));]=])
    string(FIND "${polymer_contents}" "${light_order_shared}" light_order_position)
    if(light_order_position LESS 0)
        message(FATAL_ERROR "NBlood Polymer light order changed; revalidate shared sorting")
    endif()
    string(REPLACE "#include \"android_light_sort.h\"" "#include \"${EDUKE_ROOT}/source/build/include/android_light_sort.h\"" polymer_contents "${polymer_contents}")
    string(REPLACE "#include \"android_art_sky_projection.h\"" "#include \"${EDUKE_ROOT}/source/build/include/android_art_sky_projection.h\"" polymer_contents "${polymer_contents}")
    string(REPLACE "#include \"android_engine_lookup.h\"" "#include \"${EDUKE_ROOT}/source/build/include/android_engine_lookup.h\"" polymer_contents "${polymer_contents}")
    string(REPLACE "#include \"android_polymer_frustum.h\"" "#include \"${EDUKE_ROOT}/source/build/include/android_polymer_frustum.h\"" polymer_contents "${polymer_contents}")
    nblood_diagnostics(polymer_contents)
    file(CONFIGURE OUTPUT "${polymer_generated}" CONTENT "${polymer_contents}" @ONLY)
    target_sources(nblood PRIVATE "${polymer_generated}")
    set_property(SOURCE "${polymer_generated}"
        APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_POLYMER_SHADER_BITS=1 EDUKE_SHARED_POLYMER_FRUSTUM=1)
    set(voxel_source "${blood_root}/build/src/voxmodel.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${voxel_source}")
    file(READ "${voxel_source}" voxel_contents)
    string(REPLACE "\r\n" "\n" voxel_contents "${voxel_contents}")
    string(FIND "${voxel_contents}" "static bool isrectfree(" voxel_bitmap_begin)
    string(FIND "${voxel_contents}" "static void cntquad(" voxel_bitmap_end)
    if(voxel_bitmap_begin LESS 0 OR voxel_bitmap_end LESS_EQUAL voxel_bitmap_begin)
        message(FATAL_ERROR "Missing NBlood voxel atlas bitmap operations")
    endif()
    math(EXPR voxel_bitmap_length "${voxel_bitmap_end}-${voxel_bitmap_begin}")
    string(SUBSTRING "${voxel_contents}" ${voxel_bitmap_begin} ${voxel_bitmap_length} voxel_bitmap)
    string(SHA256 voxel_bitmap_hash "${voxel_bitmap}")
    if(NOT voxel_bitmap_hash STREQUAL "580e49bf0adaab15a8fcd5fa059ba396501d2259b78b1247bc7334a3f021c1f7")
        message(FATAL_ERROR "Revalidate NBlood voxel atlas bitmap operations before sharing")
    endif()
    string(REPLACE "${voxel_bitmap}" "#include \"${EDUKE_ROOT}/source/build/include/voxel_bitmap_client.inc\"\n\n"
        voxel_contents "${voxel_contents}")
    string(FIND "${voxel_contents}" "static inline int32_t isolid(" voxel_solid_begin)
    string(FIND "${voxel_contents}" "static FORCE_INLINE int isair(" voxel_solid_end)
    string(FIND "${voxel_contents}" "    int32_t ov, oz=0;" voxel_faces_begin)
    string(FIND "${voxel_contents}" "        if (!cnt)" voxel_faces_end)
    if(voxel_solid_begin LESS 0 OR voxel_solid_end LESS_EQUAL voxel_solid_begin
       OR voxel_faces_begin LESS voxel_solid_end OR voxel_faces_end LESS_EQUAL voxel_faces_begin)
        message(FATAL_ERROR "Missing NBlood voxel face enumeration")
    endif()
    math(EXPR voxel_solid_length "${voxel_solid_end}-${voxel_solid_begin}")
    math(EXPR voxel_faces_length "${voxel_faces_end}-${voxel_faces_begin}")
    string(SUBSTRING "${voxel_contents}" ${voxel_solid_begin} ${voxel_solid_length} voxel_solid)
    string(SUBSTRING "${voxel_contents}" ${voxel_faces_begin} ${voxel_faces_length} voxel_faces)
    string(SHA256 voxel_solid_hash "${voxel_solid}")
    string(SHA256 voxel_faces_hash "${voxel_faces}")
    if(NOT voxel_solid_hash STREQUAL "1ae5f910db2179469747ae9814fb52edf8a4888dff9e532398548f73a609baab"
       OR NOT voxel_faces_hash STREQUAL "cc59d407ef720ebfc5e2776ee5639f0f1eb09f614768f650e681c27df6493e92")
        message(FATAL_ERROR "Revalidate NBlood voxel face enumeration before sharing")
    endif()
    string(FIND "${voxel_faces}" "        memset(by0," voxel_faces_start)
    string(SUBSTRING "${voxel_faces}" 0 ${voxel_faces_start} voxel_faces_prefix)
    string(REPLACE "    int32_t ov, oz=0;" "    VoxelFaceEnumeration scan{vbit, voxsiz.x, voxsiz.y, voxsiz.z, yzsiz, bx0, by0, 0};"
        voxel_faces_prefix "${voxel_faces_prefix}")
    string(REPLACE "${voxel_faces}" "${voxel_faces_prefix}        enumerateVoxelFaces(scan, daquad);\n\n" voxel_contents "${voxel_contents}")
    string(REPLACE "${voxel_solid}" "#include \"${EDUKE_ROOT}/source/build/include/voxel_faces_client.inc\"\n\n" voxel_contents "${voxel_contents}")
    foreach(header IN ITEMS mdsprite vec)
        set(voxel_mesh_header "${blood_root}/build/include/${header}.h")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${voxel_mesh_header}")
        file(READ "${voxel_mesh_header}" voxel_mesh_types)
        string(REPLACE "\r\n" "\n" voxel_mesh_types "${voxel_mesh_types}")
        string(SHA256 ${header}_mesh_hash "${voxel_mesh_types}")
    endforeach()
    string(FIND "${voxel_contents}" "    const float phack[2]" voxel_mesh_begin)
    string(FIND "${voxel_contents}" "    DO_FREE_AND_NULL(gquad);" voxel_mesh_end)
    if(voxel_mesh_begin LESS 0 OR voxel_mesh_end LESS_EQUAL voxel_mesh_begin)
        message(FATAL_ERROR "Missing NBlood voxel mesh emission")
    endif()
    math(EXPR voxel_mesh_length "${voxel_mesh_end}-${voxel_mesh_begin}")
    string(SUBSTRING "${voxel_contents}" ${voxel_mesh_begin} ${voxel_mesh_length} voxel_mesh)
    string(SHA256 voxel_mesh_hash "${voxel_mesh}")
    if(NOT voxel_mesh_hash STREQUAL "b0b6c748d58609105902982456617c477cb9c97f6ae2014077c81dbb80d0b9cd"
       OR NOT mdsprite_mesh_hash STREQUAL "726cbb289fceca2e241b771273b1eb0f5354b264bc2671467ccf9cc9d27e643c"
       OR NOT vec_mesh_hash STREQUAL "edc72fbd2eddfe3bbf8898eeace20223b56cea6d0c597b1a8ec0712674786972")
        message(FATAL_ERROR "Revalidate NBlood voxel mesh emission and types before sharing")
    endif()
    string(FIND "${voxel_mesh}" "    gvox->vertex =" voxel_alloc_begin)
    string(FIND "${voxel_mesh}" "\n\n    const float ru =" voxel_alloc_end)
    math(EXPR voxel_alloc_length "${voxel_alloc_end}-${voxel_alloc_begin}")
    string(SUBSTRING "${voxel_mesh}" ${voxel_alloc_begin} ${voxel_alloc_length} voxel_alloc)
    string(REPLACE "${voxel_mesh}" "${voxel_alloc}\n    emitVoxelMesh(gquad, gvox);\n\n"
        voxel_contents "${voxel_contents}")
    string(REPLACE "static FORCE_INLINE int isair(" "#include \"${EDUKE_ROOT}/source/build/include/voxel_mesh_client.inc\"\n\nstatic FORCE_INLINE int isair("
        voxel_contents "${voxel_contents}")
    string(REPLACE "            v = gvox->mytexx*gvox->mytexy;" "            int32_t const v = gvox->mytexx*gvox->mytexy;"
        voxel_contents "${voxel_contents}")
    string(REPLACE "int32_t polymost_voxdraw(" "#include \"${EDUKE_ROOT}/source/build/include/polymer_voxel_draw.inc\"\nint32_t polymost_voxdraw("
        voxel_contents "${voxel_contents}")
    # NBlood has the same packed first-mip GL consumer as Build, as well as
    # a separate RFF-backed buffer entry point. Preserve the latter's model
    # construction and cleanup; only replace the duplicated raw KVX decode.
    string(FIND "${voxel_contents}" "static int32_t loadkvx(" kvx_file_begin)
    string(FIND "${voxel_contents}" "static int32_t loadkv6(" kvx_file_end)
    string(FIND "${voxel_contents}" "voxmodel_t *loadkvxfrombuf(" kvx_buf_begin)
    if(kvx_file_begin LESS 0 OR kvx_file_end LESS_EQUAL kvx_file_begin
       OR kvx_buf_begin LESS 0)
        message(FATAL_ERROR "Missing pinned NBlood KVX loader")
    endif()
    math(EXPR kvx_file_length "${kvx_file_end}-${kvx_file_begin}")
    string(SUBSTRING "${voxel_contents}" ${kvx_file_begin} ${kvx_file_length} kvx_file)
    string(SUBSTRING "${voxel_contents}" ${kvx_buf_begin} -1 kvx_buf_suffix)
    string(FIND "${kvx_buf_suffix}" "    voxmodel_t *const vm = vox2poly();" kvx_buf_end)
    string(FIND "${kvx_buf_suffix}" "    return vm;" kvx_cleanup_end)
    if(kvx_buf_end LESS 0 OR kvx_cleanup_end LESS_EQUAL kvx_buf_end)
        message(FATAL_ERROR "Missing pinned NBlood KVX buffer body")
    endif()
    string(SUBSTRING "${kvx_buf_suffix}" 0 ${kvx_buf_end} kvx_buf)
    math(EXPR kvx_cleanup_length "${kvx_cleanup_end}+14-${kvx_buf_end}")
    string(SUBSTRING "${kvx_buf_suffix}" ${kvx_buf_end} ${kvx_cleanup_length} kvx_cleanup)
    string(SHA256 kvx_file_hash "${kvx_file}")
    string(SHA256 kvx_buf_hash "${kvx_buf}")
    string(SHA256 kvx_cleanup_hash "${kvx_cleanup}")
    if(NOT kvx_file_hash STREQUAL "cbf004a1f5e8d6bf95840c260cfe172255bae0b4b27ecf3afcd970dafe8ec501"
       OR NOT kvx_buf_hash STREQUAL "495efe17169911ff0dc2ae637896cb7fe5bd3a18723ca8677e9c56895c14a8eb"
       OR NOT kvx_cleanup_hash STREQUAL "f214719b56360f291a3e041335c7907ba41652b51b0a31b32fe5111f2617befe")
        message(FATAL_ERROR "Revalidate NBlood raw KVX loaders before sharing")
    endif()
    string(REPLACE "${kvx_file}" "#include \"${EDUKE_ROOT}/source/build/include/kvx_gl_client.inc\"\n\n"
        voxel_contents "${voxel_contents}")
    string(REPLACE "${kvx_buf}" [=[voxmodel_t *loadkvxfrombuf(const char *kvxbuffer, int32_t length)
{
    if (loadKVXMemoryForGL(reinterpret_cast<uint8_t const *>(kvxbuffer), length) != 0)
        return NULL;

]=] voxel_contents "${voxel_contents}")
    string(REPLACE "    Xfree(buffer);\n" "" kvx_cleanup_shared "${kvx_cleanup}")
    string(REPLACE "${kvx_cleanup}" "${kvx_cleanup_shared}" voxel_contents "${voxel_contents}")

    set(voxel_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-voxmodel.cpp")
    # Share the source-identical file loader/free without sharing mutable
    # model state across DSOs. RFF retains its native no-cache conversion path.
    string(FIND "${voxel_contents}" "void voxfree(voxmodel_t *m)" voxel_lifecycle_begin)
    string(FIND "${voxel_contents}" "voxmodel_t *loadkvxfrombuf(" voxel_lifecycle_end)
    if(voxel_lifecycle_begin LESS 0 OR voxel_lifecycle_end LESS_EQUAL voxel_lifecycle_begin)
        message(FATAL_ERROR "Missing pinned NBlood voxel model lifecycle")
    endif()
    math(EXPR voxel_lifecycle_length "${voxel_lifecycle_end}-${voxel_lifecycle_begin}")
    string(SUBSTRING "${voxel_contents}" ${voxel_lifecycle_begin} ${voxel_lifecycle_length} voxel_lifecycle)
    string(SHA256 voxel_lifecycle_hash "${voxel_lifecycle}")
    if(NOT voxel_lifecycle_hash STREQUAL "063077317c5d542e1d79f3bfdd7bb90fd7c95809a2e8ea526b0fe26c3e1376c9")
        message(FATAL_ERROR "Revalidate NBlood voxel model lifecycle before sharing")
    endif()
    string(REPLACE "${voxel_lifecycle}" "#include \"${EDUKE_ROOT}/source/build/include/voxel_model_lifecycle.inc\"\n\n"
        voxel_contents "${voxel_contents}")
    # kvx_cleanup_shared has already passed the exact pinned buffer cleanup hash.
    string(REPLACE "${kvx_cleanup_shared}" [=[    voxmodel_t *const vm = vox2poly();
    voxelFinalizeLoadedModel(vm, 1);
    voxelResetLoadScratch();
    return vm;]=] voxel_contents "${voxel_contents}")

    file(CONFIGURE OUTPUT "${voxel_generated}" CONTENT "${voxel_contents}" @ONLY)
    set_property(SOURCE "${voxel_generated}" APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_VOXEL_BITMAP=1 EDUKE_SHARED_VOXEL_FACES=1 EDUKE_SHARED_VOXEL_MESH=1)
    target_sources(nblood PRIVATE "${voxel_generated}")
    target_sources(nblood PRIVATE "${EDUKE_ROOT}/source/build/src/glsurface.cpp")
    nblood_profiled_mdsprite()
    # Share only the pure unproject block; retain NBlood's other GL routines.
    # The retained desktop block is the exact oracle for the pinned NBlood source.
    set(unproject_build "${EDUKE_ROOT}/source/build/src/glbuild.cpp")
    set(unproject_blood "${blood_root}/build/src/glbuild.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${unproject_build}" "${unproject_blood}")
    file(READ "${unproject_build}" build_gl_contents)
    file(READ "${unproject_blood}" blood_gl_contents)
    set(unproject_start "static inline void buildgl_multMatrix4f(")
    set(unproject_stop "\n\nvoid buildgl_setPerspective(")
    string(FIND "${build_gl_contents}" "#ifdef __ANDROID__\n#include \"android_unproject.h\"" new_begin)
    string(FIND "${build_gl_contents}" "${unproject_start}" old_begin)
    string(FIND "${build_gl_contents}" "\n#endif${unproject_stop}" old_end)
    string(FIND "${build_gl_contents}" "${unproject_stop}" new_end)
    string(FIND "${blood_gl_contents}" "${unproject_start}" blood_begin)
    string(FIND "${blood_gl_contents}" "${unproject_stop}" blood_end)
    if(new_begin LESS 0 OR old_begin LESS_EQUAL new_begin OR old_end LESS_EQUAL old_begin OR new_end LESS_EQUAL old_end
       OR blood_begin LESS 0 OR blood_end LESS_EQUAL blood_begin)
        message(FATAL_ERROR "Missing unproject block")
    endif()
    math(EXPR old_length "${old_end}-${old_begin}")
    math(EXPR new_length "${new_end}-${new_begin}")
    math(EXPR blood_length "${blood_end}-${blood_begin}")
    string(SUBSTRING "${build_gl_contents}" ${old_begin} ${old_length} old_unproject)
    string(SUBSTRING "${build_gl_contents}" ${new_begin} ${new_length} new_unproject)
    string(SUBSTRING "${blood_gl_contents}" ${blood_begin} ${blood_length} blood_unproject)
    if(NOT "${old_unproject}" STREQUAL "${blood_unproject}")
        message(FATAL_ERROR "Pinned NBlood unproject math diverges from Build")
    endif()
    string(REPLACE "#include \"android_unproject.h\"" "#include \"${EDUKE_ROOT}/source/build/include/android_unproject.h\"" new_unproject "${new_unproject}")
    string(REPLACE "${blood_unproject}" "${new_unproject}" blood_gl_contents "${blood_gl_contents}")
    set(glbuild_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-glbuild.cpp")
    file(CONFIGURE OUTPUT "${glbuild_generated}" CONTENT "${blood_gl_contents}" @ONLY)
    set(blood_tilepacker "${blood_root}/build/src/tilepacker.cpp")
    set(blood_tilepacker_header "${blood_root}/build/include/tilepacker.h")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_tilepacker}" "${blood_tilepacker_header}")
    file(SHA256 "${blood_tilepacker}" blood_tilepacker_hash)
    file(SHA256 "${blood_tilepacker_header}" blood_tilepacker_header_hash)
    if(NOT blood_tilepacker_hash STREQUAL "b35a449c46856f88662e54b66295478ac1dd9d6ee96b9d9c182fb4a89eab440f"
       OR NOT blood_tilepacker_header_hash STREQUAL "414ea71335eaf494c120b5202771fe28f1a0fd48441f0e57de08d76920756bba")
        message(FATAL_ERROR "Revalidate NBlood atlas packing before sharing the corrected implementation")
    endif()
    target_sources(nblood PRIVATE "${glbuild_generated}")
    foreach(shader polymost1Frag polymost1Vert)
        file(READ "${blood_root}/build/src/${shader}.glsl" shader_source)
        set(shader_cpp "${CMAKE_CURRENT_BINARY_DIR}/nblood-${shader}.cpp")
        file(CONFIGURE OUTPUT "${shader_cpp}" CONTENT
            "extern char const *${shader};\nchar const *${shader} = R\"shader(\n${shader_source})shader\";\n" @ONLY)
        target_sources(nblood PRIVATE "${shader_cpp}")
    endforeach()
    target_sources(nblood PRIVATE "${blood_root}/glad/src/glad.c" "${blood_root}/imgui/src/imgui_impl_opengl3.cpp")
    target_compile_definitions(nblood PRIVATE NBLOOD_ANDROID_RENDER=1 USE_OPENGL=1 POLYMER=1 POLYMER_FRAME_PROFILE=1 USE_GLEXT=1 IMGUI_IMPL_OPENGL_ES2=1)
    target_include_directories(nblood PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../../third_party/gl4es/include")
    target_link_libraries(nblood PRIVATE ${eduke_gl4es_target} EGL GLESv2)
    eduke_configure_gl4es_client(nblood "${blood_root}/imgui/src/imgui_impl_opengl3.cpp")
endif()
