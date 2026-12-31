# Keep external overrides first for every embedded/missing node; only an
# already-external dictionary entry is stable across AddExternalResource.
set(resource_source "${blood_root}/blood/src/resource.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${resource_source}")
file(READ "${resource_source}" resource_contents)
set(resource_lookup_old [=[    // Try to load external resource first
    AddExternalResource(name, type);
    strcpy(name2, name);
    strcpy(type2, type);
    Bstrupr(type2);
    Bstrupr(name2);
    return *Probe(name2, type2);]=])
set(resource_lookup_new [=[    // A registered external node is returned unchanged even if the next
    // external open fails or resolves to another file. Avoid that redundant open.
    if (dict && indexName)
    {
        strcpy(name2, name);
        strcpy(type2, type);
        Bstrupr(type2);
        Bstrupr(name2);
        DICTNODE *node = *Probe(name2, type2);
        if (node && (node->flags & DICT_EXTERNAL))
            return node;
    }
    // Keep the original external-first probe, including a re-probe after Grow.
    AddExternalResource(name, type);
    strcpy(name2, name);
    strcpy(type2, type);
    Bstrupr(type2);
    Bstrupr(name2);
    return *Probe(name2, type2);]=])
string(FIND "${resource_contents}" "${resource_lookup_old}" resource_lookup_offset)
if(resource_lookup_offset LESS 0)
    message(FATAL_ERROR "Missing pinned NBlood external resource lookup")
endif()
string(REPLACE "${resource_lookup_old}" "${resource_lookup_new}" resource_contents "${resource_contents}")
set(resource_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-resource.cpp")
file(CONFIGURE OUTPUT "${resource_generated}" CONTENT "${resource_contents}" @ONLY)
list(REMOVE_ITEM blood_game "${resource_source}")
list(APPEND blood_game "${resource_generated}")
