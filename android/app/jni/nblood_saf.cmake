set(saf_header "${EDUKE_ROOT}/source/build/include/android_saf_io.h")
set(saf_resource "${EDUKE_ROOT}/source/build/include/android_saf_virtual_resource.inc")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${saf_header}" "${saf_resource}")
foreach(unit vfs kplib common)
    set(original "${blood_root}/build/src/${unit}.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${original}")
    file(READ "${original}" body)
    if(unit STREQUAL "vfs")
        string(REPLACE [=[    if (findfrompath(fn, where) < 0)
        return -1;

    return Bopen(*where, flags, mode);]=] [=[    if (strncmp(fn,"saf://",6) && findfrompath(fn,where)>=0)
        return Bopen(*where,flags,mode);
#if defined(__ANDROID__) && !defined(USE_PHYSFS)
    if ((flags & (BO_WRONLY|BO_RDWR|BO_CREAT|BO_TRUNC))==0) {
        *where=nullptr;
        int fd=safOpenRead(fn);
        if(fd>=0){
            *where=(char *)Xmalloc(strlen(fn)+7);
            strcpy(*where,"saf://");
            strcat(*where,!strncmp(fn,"saf://",6)?fn+6:fn);
        }
        return fd;
    }
#endif
    return -1;]=] body "${body}")
        string(REPLACE [=[#ifndef USE_PHYSFS
#ifdef WITHKPLIB
    if (!(type & BUILDVFS_FIND_NOCURDIR))]=] [=[#if defined(__ANDROID__) && !defined(USE_PHYSFS)
    if(safReadEnabled() && !(type & BUILDVFS_OPT_NOSTACK) && !(type & BUILDVFS_FIND_NOCURDIR))
        for(int dirs=0;dirs<=1;dirs++){
            if((dirs && (type&BUILDVFS_FIND_FILE)) || (!dirs && (type&BUILDVFS_FIND_DIR)))continue;
            for(auto const &name:safListEntries(path,dirs))
                if(Bwildmatch(name.c_str(),mask))klistaddentry(&rec,name.c_str(),dirs?BUILDVFS_FIND_DIR:BUILDVFS_FIND_FILE,BUILDVFS_SOURCE_PATH);
        }
#endif
#ifndef USE_PHYSFS
#ifdef WITHKPLIB
    if (!(type & BUILDVFS_FIND_NOCURDIR))]=] body "${body}")
        string(REPLACE "\nbuildvfs_kfd openfrompath(const char *fn, int32_t flags, int32_t mode)\n"
            "\n#include \"${saf_resource}\"\n\nbuildvfs_kfd openfrompath(const char *fn, int32_t flags, int32_t mode)\n" body "${body}")
        string(REPLACE "(fil = openfrompath_internal(filename, lastpfn, BO_BINARY|BO_RDONLY, BS_IREAD))"
            "(fil = openGameResourceFromPath(filename, lastpfn, BO_BINARY|BO_RDONLY, BS_IREAD))" body "${body}")
        if(NOT body MATCHES "safOpenRead" OR NOT body MATCHES "safListEntries" OR
           NOT body MATCHES "android_saf_virtual_resource.inc" OR NOT body MATCHES "openGameResourceFromPath")
            message(FATAL_ERROR "NBlood scoped VFS adaptation did not match pinned source")
        endif()
        set(body "#include \"${saf_header}\"\n${body}")
    elseif(unit STREQUAL "kplib")
        string(REPLACE "fil = buildvfs_fopen_read(filnam);" "fil = !strncmp(filnam,\"saf://\",6) ? fopenfrompath(filnam,\"rb\") : buildvfs_fopen_read(filnam);" body "${body}")
        string(REPLACE "fil = buildvfs_fopen_read(zipnam);" "fil = !strncmp(zipnam,\"saf://\",6) ? fopenfrompath(zipnam,\"rb\") : buildvfs_fopen_read(zipnam);" body "${body}")
        if(NOT body MATCHES "saf://")
            message(FATAL_ERROR "NBlood ZIP adaptation not applied")
        endif()
    else()
        string(REPLACE "int32_t check_file_exist(const char *fn)\n{" "int32_t check_file_exist(const char *fn)\n{\n#ifdef __ANDROID__\n    if(safResourceExists(fn))return 0;\n#endif" body "${body}")
        set(body "#include \"${saf_header}\"\n${body}")
    endif()
    list(REMOVE_ITEM blood_engine "${original}")
    set(generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-saf-${unit}.cpp")
    file(CONFIGURE OUTPUT "${generated}" CONTENT "${body}" @ONLY)
    list(APPEND blood_engine "${generated}")
endforeach()
