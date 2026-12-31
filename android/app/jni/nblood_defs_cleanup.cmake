# Pinned NBlood parser: keep its private token table, declarations and behavior.
set(blood_defs "${blood_root}/build/src/defs.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_defs}")
file(SHA256 "${blood_defs}" blood_defs_hash)
if(NOT blood_defs_hash STREQUAL "b5a3e91c155be65198eb31578a90a41ebe07616d9327cc9a18a7887256219b7d")
    message(FATAL_ERROR "Revalidate pinned NBlood DEF ownership cleanup")
endif()
file(READ "${blood_defs}" blood_defs_contents)
set(old_pal [=[                            LOG_F(ERROR, "%s:%d: palookup: shade tables must be loaded before creating additional lookups", script->filename, scriptfile_getlinum(script,cmdtokptr));
                            break;]=])
set(new_pal [=[                            LOG_F(ERROR, "%s:%d: palookup: shade tables must be loaded before creating additional lookups", script->filename, scriptfile_getlinum(script,cmdtokptr));
                            Xfree(palookupbuf);
                            kclose(fil);
                            break;]=])
set(old_highpal [=[                    kclose(fd); Xfree(highpaldata);
                    break;]=])
set(new_highpal [=[                    kclose(fd); Xfree(highpaldata); Xfree(filebuf);
                    break;]=])
foreach(anchor old_pal old_highpal)
    string(FIND "${blood_defs_contents}" "${${anchor}}" anchor_position)
    if(anchor_position LESS 0)
        message(FATAL_ERROR "Missing NBlood DEF ownership cleanup anchor: ${anchor}")
    endif()
endforeach()
string(REPLACE "${old_pal}" "${new_pal}" blood_defs_contents "${blood_defs_contents}")
string(REPLACE "${old_highpal}" "${new_highpal}" blood_defs_contents "${blood_defs_contents}")
set(blood_defs_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-defs-cleanup.cpp")
file(CONFIGURE OUTPUT "${blood_defs_generated}" CONTENT "${blood_defs_contents}" @ONLY)
list(REMOVE_ITEM blood_engine "${blood_defs}")
list(APPEND blood_engine "${blood_defs_generated}")
