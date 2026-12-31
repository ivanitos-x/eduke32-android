# Apply the shared cold append-index helper only to the exact pinned Build
# source. Keep NBlood's own headers, world globals and collision implementation.
set(clipmap_src "${blood_root}/build/src/clip.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${clipmap_src}")
file(SHA256 "${clipmap_src}" clipmap_source_hash)
if(NOT clipmap_source_hash STREQUAL "01e0a0feb995f8063de83ece0a5af64fa1732e68003993fa9404f2c5b491ac56")
    message(FATAL_ERROR "Revalidate pinned NBlood clipmap append source")
endif()
file(READ "${clipmap_src}" clipmap_text)
string(REPLACE "\r\n" "\n" clipmap_text "${clipmap_text}")
string(FIND "${clipmap_text}" "        for (i=ournumsectors; i<ournumsectors+numsectors; i++)" clipmap_first)
string(FIND "${clipmap_text}" "        ournumsectors += numsectors;" clipmap_last)
if(clipmap_first LESS 0 OR clipmap_last LESS_EQUAL clipmap_first)
    message(FATAL_ERROR "Missing NBlood clipmap append range")
endif()
math(EXPR clipmap_length "${clipmap_last}-${clipmap_first}")
string(SUBSTRING "${clipmap_text}" ${clipmap_first} ${clipmap_length} clipmap_range)
string(SHA256 clipmap_range_hash "${clipmap_range}")
if(NOT clipmap_range_hash STREQUAL "9ea2003a79e009c433342fcfb50ab8077d1de6a8f4dabf719bdca17e3438eb3f")
    message(FATAL_ERROR "Revalidate NBlood clipmap append index rebasing")
endif()
string(REPLACE "${clipmap_range}" [=[        ClipMapRebase::appended(loadsector+ournumsectors, numsectors,
                                loadwall+ournumwalls, numwalls,
                                loadsprite+ournumsprites, Numsprites,
                                { ournumsectors, ournumwalls });
]=] clipmap_text "${clipmap_text}")
set(clipmap_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-clip.cpp")
file(CONFIGURE OUTPUT "${clipmap_generated}" CONTENT "#include \"${EDUKE_ROOT}/source/build/include/clipmap_rebase.h\"\n${clipmap_text}" @ONLY)
set_property(SOURCE "${clipmap_generated}" APPEND PROPERTY COMPILE_OPTIONS "-iquote${blood_root}/build/src")
list(REMOVE_ITEM blood_engine "${clipmap_src}")
list(APPEND blood_engine "${clipmap_generated}")
