# Use the common decoder with NBlood's own VoiceNode, allocator and mixer.
# A VFS overlay also covers quoted includes from the pinned audio headers.
set(mp3_header "${blood_root}/audiolib/include/multivoc.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${mp3_header}")
file(READ "${mp3_header}" mp3_types)
function(blood_audio_replace var old new)
    string(FIND "${${var}}" "${old}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "Revalidate NBlood audio binding: ${old}")
    endif()
    string(REPLACE "${old}" "${new}" result "${${var}}")
    set(${var} "${result}" PARENT_SCOPE)
endfunction()
blood_audio_replace(mp3_types "    FMT_XMP,\n    FMT_MAX" "    FMT_XMP,\n    FMT_MP3,\n    FMT_MAX")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/nblood-multivoc.h" CONTENT "${mp3_types}" @ONLY)
configure_file("${EDUKE_ROOT}/source/audiolib/src/mp3.cpp" "${CMAKE_CURRENT_BINARY_DIR}/nblood-mp3.cpp" COPYONLY)
list(APPEND blood_audio "${CMAKE_CURRENT_BINARY_DIR}/nblood-mp3.cpp")
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/nblood-mp3.cpp" PROPERTIES
    COMPILE_DEFINITIONS EDUKE_CORE_CLIENT=1
    COMPILE_OPTIONS "-iquote${blood_root}/audiolib/src;-idirafter${EDUKE_ROOT}/source/audiolib/src")
blood_audio_replace(pan_contents "#include \"_multivc.h\"" [=[#include "_multivc.h"
decltype(MV_ReleaseXMPVoice) MV_ReleaseMP3Voice;
decltype(MV_GetXMPPosition) MV_GetMP3Position;
decltype(MV_SetXMPPosition) MV_SetMP3Position;]=])
foreach(call IN ITEMS "MV_ReleaseXMPVoice(voice)" "*position = MV_GetXMPPosition(voice)" "MV_SetXMPPosition(voice, position)")
    string(REPLACE "XMP" "MP3" mp3_call "${call}")
    blood_audio_replace(pan_contents "case FMT_XMP:    ${call}; break;"
        "case FMT_XMP:    ${call}; break;\n        case FMT_MP3:    ${mp3_call}; break;")
endforeach()
