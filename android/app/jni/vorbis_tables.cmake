# Generate the core translation unit from the same literals used by desktop.
set(vorbis_header "${EDUKE_ROOT}/source/audiolib/src/minivorbis.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${vorbis_header}")
file(READ "${vorbis_header}" vorbis_source)
string(REPLACE "\r\n" "\n" vorbis_source "${vorbis_source}")

function(eduke_vorbis_table output start end trailer expected_hash)
    string(FIND "${vorbis_source}" "${start}" begin)
    if(begin LESS 0)
        message(FATAL_ERROR "Missing Vorbis table ${output}")
    endif()
    string(SUBSTRING "${vorbis_source}" ${begin} -1 tail)
    string(FIND "${tail}" "${end}" length)
    if(length LESS 0)
        message(FATAL_ERROR "Missing end of Vorbis table ${output}")
    endif()
    math(EXPR length "${length}+${trailer}")
    string(SUBSTRING "${tail}" 0 ${length} data)
    string(SHA256 hash "${data}")
    if(NOT hash STREQUAL expected_hash)
        message(FATAL_ERROR "Revalidate shared Vorbis table ${output}")
    endif()
    set(${output} "${data}" PARENT_SCOPE)
endfunction()

eduke_vorbis_table(vorbis_tone_masks "static const float tonemasks[" "\n};\n" 4
    "9658db0bea48ad03c9f6cb5155c4e4017a8296a6707d4ea4f87bbb011f398f35")
eduke_vorbis_table(vorbis_windows "static const float vwin64[" "#endif\n\nstatic inline const float *vorbis_window_at(" 0
    "9d582b5a3ada96979c48409f11a9ed2a7083f0130ff7bf1b80197eb085361e36")

set(vorbis_generated "${CMAKE_CURRENT_BINARY_DIR}/core_vorbis_tables.cpp")
configure_file("${CMAKE_CURRENT_LIST_DIR}/core_vorbis_tables.cpp.in" "${vorbis_generated}" @ONLY)
target_sources(eduke_core PRIVATE "${vorbis_generated}")
