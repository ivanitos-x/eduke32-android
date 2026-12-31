set(saf_header "${EDUKE_ROOT}/source/build/include/android_saf_io.h")
set(saf_resource "${EDUKE_ROOT}/source/build/include/android_saf_virtual_resource.inc")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${saf_header}" "${saf_resource}")
# KPLIB is checked by the pinned full-source hash below before these local
# CPU-region replacements. The generated file retains NBlood's own parser.
function(eduke_kplib_replace_region variable start_marker end_marker replacement)
    set(text "${${variable}}")
    string(FIND "${text}" "${start_marker}" first)
    string(FIND "${text}" "${end_marker}" last)
    if(first LESS 0 OR last LESS_EQUAL first)
        message(FATAL_ERROR "NBlood JPEG kernel boundaries did not match pinned source")
    endif()
    string(SUBSTRING "${text}" 0 ${first} prefix)
    string(SUBSTRING "${text}" ${last} -1 suffix)
    set(${variable} "${prefix}${replacement}${suffix}" PARENT_SCOPE)
endfunction()
foreach(unit vfs kplib common)
    set(original "${blood_root}/build/src/${unit}.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${original}")
    file(READ "${original}" body)
    if(unit STREQUAL "vfs")
        file(SHA256 "${original}" grp_vfs_hash)
        if(NOT grp_vfs_hash STREQUAL "41f4c5fe164bdc48bf5d874fbf3025a8398653d17f7c9d61a2b491f66b83f20e")
            message(FATAL_ERROR "Revalidate pinned NBlood GRP directory source before sharing")
        endif()
        # Same pinned file-list algorithm; retain per-client list ownership and allocation.
        set(vfs_list_client "${EDUKE_ROOT}/source/build/include/android_vfs_list_client.inc")
        set(vfs_list_plan "${EDUKE_ROOT}/source/build/include/android_vfs_list_plan.h")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${vfs_list_client}" "${vfs_list_plan}")
        string(FIND "${body}" "int32_t klistaddentry(" vfs_list_start)
        string(FIND "${body}" "void klistfree(" vfs_list_end)
        if(vfs_list_start LESS 0 OR vfs_list_end LESS_EQUAL vfs_list_start)
            message(FATAL_ERROR "Missing pinned NBlood file-list insertion function")
        endif()
        math(EXPR vfs_list_bytes "${vfs_list_end} - ${vfs_list_start}")
        string(SUBSTRING "${body}" ${vfs_list_start} ${vfs_list_bytes} vfs_list_old)
        string(REPLACE "\r\n" "\n" vfs_list_old "${vfs_list_old}")
        string(SHA256 vfs_list_hash "${vfs_list_old}")
        if(NOT vfs_list_hash STREQUAL "265bfb2a7709bd1fb7cfd5d59a7da8bf0d8a0968d8dc210b1ec445fee679e9f2")
            message(FATAL_ERROR "Revalidate pinned NBlood file-list insertion before sharing")
        endif()
        eduke_kplib_replace_region(body "int32_t klistaddentry(" "void klistfree("
            "#include \"${vfs_list_client}\"\n\n")
        # Return success only after the ZIP directory has been committed.
        set(zip_mount_original [=[            kzaddstack(zfn);
            Xfree(zfn);
            return MAXGROUPFILES;]=])
        string(FIND "${body}" "${zip_mount_original}" zip_mount_pos)
        if(zip_mount_pos LESS 0)
            message(FATAL_ERROR "NBlood ZIP mount result adaptation did not match pinned source")
        endif()
        string(REPLACE "${zip_mount_original}" [=[            int32_t const mountResult = kzaddstack(zfn);
            Xfree(zfn);
            return mountResult < 0 ? -1 : MAXGROUPFILES;]=] body "${body}")
        string(REPLACE "else if (arraygrp[handle] == GRP_ZIP)"
            "else if (arraygrp[handle] == GRP_ZIP && kzcurhand == handle)" body "${body}")
        if(NOT body MATCHES "GRP_ZIP && kzcurhand == handle")
            message(FATAL_ERROR "NBlood ZIP ownership adaptation did not match pinned source")
        endif()
        set(zip_cursor_client "${EDUKE_ROOT}/source/build/include/android_zip_cursor_client.inc")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${zip_cursor_client}")
        string(REPLACE "static int32_t kzcurhand = -1;"
            "static int32_t kzcurhand = -1;\n#include \"${zip_cursor_client}\"" body "${body}")
        string(REPLACE [=[        if ((kzcurhand != newhandle) && (kztell() >= 0))
        {
            if (kzcurhand >= 0) arraypos[kzcurhand] = kztell();
            kzclose();
            kzcurhand = -1;
        }]=] "        detachZip(arraypos);" body "${body}")
        string(REPLACE [=[        if (kzcurhand != handle)
        {
            if (kztell() >= 0) { arraypos[kzcurhand] = kztell(); kzclose(); }
            kzcurhand = handle;
            kzipopen(filenamsav[handle]);
            kzseek(arraypos[handle],SEEK_SET);
        }
        return kzread(buffer,leng);]=] [=[        if (!selectZip(handle, arraypos)) return 0;
        return kzread(buffer,leng);]=] body "${body}")
        string(REPLACE [=[        if (kzcurhand != handle)
        {
            if (kztell() >= 0) { arraypos[kzcurhand] = kztell(); kzclose(); }
            kzcurhand = handle;
            kzipopen(filenamsav[handle]);
            kzseek(arraypos[handle],SEEK_SET);
        }
        return kzseek(offset,whence);]=] [=[        if (!selectZip(handle, arraypos)) return -1;
        return kzseek(offset,whence);]=] body "${body}")
        string(REPLACE [=[        if (kzcurhand != handle)
        {
            if (kztell() >= 0) { arraypos[kzcurhand] = kztell(); kzclose(); }
            kzcurhand = handle;
            kzipopen(filenamsav[handle]);
            kzseek(arraypos[handle],SEEK_SET);
        }
        return kzfilelength();]=] [=[        if (!selectZip(handle, arraypos)) return 0;
        return kzfilelength();]=] body "${body}")
        string(REPLACE [=[        if (kzcurhand != handle)
        {
            if (kztell() >= 0) { arraypos[kzcurhand] = kztell(); kzclose(); }
            kzcurhand = handle;
            kzipopen(filenamsav[handle]);
            kzseek(arraypos[handle],SEEK_SET);
        }
        return kztell();]=] [=[        if (!selectZip(handle, arraypos)) return -1;
        return kztell();]=] body "${body}")
        string(FIND "${body}" "if (kzcurhand != handle)" stale_zip_selector)
        string(FIND "${body}" "detachZip(arraypos)" zip_detach)
        if(NOT body MATCHES "android_zip_cursor_client.inc" OR zip_detach LESS 0 OR NOT stale_zip_selector EQUAL -1)
            message(FATAL_ERROR "NBlood ZIP cursor adaptation did not match pinned source")
        endif()
        set(grp_client "${EDUKE_ROOT}/source/build/include/android_grp_directory_client.inc")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${grp_client}")
        string(REPLACE "static void kclose_grp(int32_t handle);" "static void kclose_grp(int32_t handle);\n#define EDUKE_SHARED_GRP_DIRECTORY 1\n#include \"${grp_client}\"" body "${body}")
        eduke_kplib_replace_region(body "    // check if GRP\n" "    klseek_grp(numgroupfiles, 0, BSEEK_SET);"
            [=[    // check if GRP (short recognized headers must not fall into SSI parsing)
    int32_t const grpHeaderBytes = kread_grp(numgroupfiles, buf, 16);
    if (grpHeaderBytes >= 12 && !Bmemcmp(buf, "KenSilverman", 12))
        return loadGrpDirectory(filename, buf, grpHeaderBytes);
]=])
        if(NOT body MATCHES "android_grp_directory_client.inc" OR NOT body MATCHES "return loadGrpDirectory")
            message(FATAL_ERROR "NBlood GRP adaptation did not match pinned source")
        endif()
        eduke_kplib_replace_region(body "    // check if SSI\n" "void uninitgroupfile(void)\n{\n    int32_t i;"
            "    return loadSsiDirectory(filename);\n}\n")
        set(grp_unmount_client "${EDUKE_ROOT}/source/build/include/android_grp_unmount_client.inc")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${grp_unmount_client}")
        eduke_kplib_replace_region(body "void uninitgroupfile(void)\n{\n    int32_t i;"
            "#ifdef FILENAME_CASE_CHECK\n// See"
            "#include \"${grp_unmount_client}\"\n\n")
        set(grp_cursor_client "${EDUKE_ROOT}/source/build/include/android_grp_cursor_client.inc")
        set(grp_cursor_header "${EDUKE_ROOT}/source/build/include/android_grp_cursor.h")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${grp_cursor_client}" "${grp_cursor_header}")
        string(REPLACE "\nint32_t kread_internal("
            "\n#include \"${grp_cursor_client}\"\n\nint32_t kread_internal(" body "${body}")
        eduke_kplib_replace_region(body "    if (EDUKE32_PREDICT_FALSE(groupfil[groupnum] == -1))"
            "int32_t klseek_internal("
            "    return readGrpMember(groupnum,filenum,arraypos[handle],buffer,leng);\n}\n\n")
        eduke_kplib_replace_region(body "    if (groupfil[groupnum] != -1)"
            "int32_t kfilelength_internal("
            "    return seekGrpMember(groupnum,arrayhan[handle],arraypos[handle],offset,whence);\n}\n\n")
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
        # The validated pinned decoder bodies are identical to the Build copy.
        set(kplib_pin_text "${body}")
        string(REPLACE "\r\n" "\n" kplib_pin_text "${kplib_pin_text}")
        string(SHA256 kplib_pin_hash "${kplib_pin_text}")
        if(NOT kplib_pin_hash STREQUAL "a01a4f8478ed52d29ae3de55e6021d2a0b76a6abffd2eb47878b80738b81913e")
            message(FATAL_ERROR "NBlood KPLIB source changed; revalidate simple decoder ABI")
        endif()
        # Preserve the original caller table; only the pure matching loop moves.
        set(wildmatch_header "${EDUKE_ROOT}/source/build/include/android_compat_path.h")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${wildmatch_header}")
        eduke_kplib_replace_region(body "int32_t wildmatch(const char *match, const char *wild)" "//===================== ZIP decompression code begins"
            "#include \"${wildmatch_header}\"\nint32_t wildmatch(const char *match, const char *wild)\n{\n    return AndroidCompatWildMatch(match, wild, toupperlookup);\n}\n\n")
        # The full source hash above pins the PNG scanline and DEFLATE
        # table routines, too; only their math moves, not the bit reader.
        set(huffman_client "${EDUKE_ROOT}/source/build/include/android_kplib_huffman_client.inc")
        set(png_client "${EDUKE_ROOT}/source/build/include/android_kplib_png_client.inc")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${huffman_client}" "${png_client}")
        string(FIND "${body}" "static void qhufgencode(" png_begin)
        string(FIND "${body}" "static int32_t kpngrend(" png_end)
        if(png_begin LESS 0 OR png_end LESS_EQUAL png_begin)
            message(FATAL_ERROR "NBlood PNG and DEFLATE kernel region did not match")
        endif()
        string(SUBSTRING "${body}" 0 ${png_begin} png_prefix)
        string(SUBSTRING "${body}" ${png_end} -1 png_suffix)
        set(body "${png_prefix}#include \"${huffman_client}\"\n#include \"${png_client}\"\n\n${png_suffix}")
        # Full pinned KPLIB hash above proves these PNG/ZIP parser blocks.
        eduke_kplib_replace_region(body "\n        if (btype == 1) //Fixed Huffman" "\n\n        while (1)"
            "\n        if (btype != 1) numhufblocks++;\n        buildDeflateTables(btype);")
        eduke_kplib_replace_region(body "\n            if (btype == 1) //Fixed Huffman" "\n\n            while (1)"
            "\n            buildDeflateTables(btype);")
        # Retain cursor, VFS and decoder in the pinned client; only PNG setup moves.
        eduke_kplib_replace_region(body "    trnsrgb = 0; filter1st = -1; filterest = 0;" "    //Initialize this for the getbits() function"
            "    if (readPngMetadata(leng) < 0) return -1;\n\n")
        eduke_kplib_replace_region(body "    kp_yres = dayres;\n    switch (kcoltype)" "    initpass();"
            "    kp_yres = dayres;\n    if (presetPngMetadata() < 0) return -1;\n\n")
        set(zip_stack_client "${EDUKE_ROOT}/source/build/include/android_kplib_zip_stack_client.inc")
        set(zip_directory_header "${EDUKE_ROOT}/source/build/include/android_kplib_zip_directory.h")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${zip_stack_client}" "${zip_directory_header}")
        eduke_kplib_replace_region(body "int32_t kzaddstack(" "//this allows the use of kplib.c"
            "#include \"${zip_stack_client}\"\n\n")
        string(REPLACE "if (wildmatch(&kzhashbuf[srchzoff+21],newildst))"
            "if (strlen(&kzhashbuf[srchzoff+21]) <= BMAX_PATH-2 && wildmatch(&kzhashbuf[srchzoff+21],newildst))"
            body "${body}")
        set(kplib_dim_client "${EDUKE_ROOT}/source/build/include/android_kplib_dim_client.inc")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${kplib_dim_client}")
        eduke_kplib_replace_region(body "void kpgetdim(" "int32_t kprender("
            "#include \"${kplib_dim_client}\"\n\n")
        set(kplib_client "${EDUKE_ROOT}/source/build/include/android_kplib_simple_client.inc")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${kplib_client}")
        string(FIND "${body}" "static int32_t ktgarend" kplib_begin)
        string(FIND "${body}" "//==============================  DDS begins" kplib_end)
        if(kplib_begin LESS 0 OR kplib_end LESS_EQUAL kplib_begin)
            message(FATAL_ERROR "NBlood simple decoder region did not match")
        endif()
        string(SUBSTRING "${body}" 0 ${kplib_begin} kplib_prefix)
        string(SUBSTRING "${body}" ${kplib_end} -1 kplib_suffix)
        set(body "${kplib_prefix}#include \"${kplib_client}\"\n\n${kplib_suffix}")
        set(kplib_gif_client "${EDUKE_ROOT}/source/build/include/android_kplib_gif_client.inc")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${kplib_gif_client}")
        string(FIND "${body}" "static int32_t kgifrend(" gif_begin)
        string(FIND "${body}" "//===============================  GIF ends" gif_end)
        if(gif_begin LESS 0 OR gif_end LESS_EQUAL gif_begin)
            message(FATAL_ERROR "NBlood GIF decoder region did not match")
        endif()
        string(SUBSTRING "${body}" 0 ${gif_begin} gif_prefix)
        string(SUBSTRING "${body}" ${gif_end} -1 gif_suffix)
        set(body "${gif_prefix}#include \"${kplib_gif_client}\"\n\n${gif_suffix}")
        set(kplib_jpeg_client "${EDUKE_ROOT}/source/build/include/android_kplib_jpeg_client.inc")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${kplib_jpeg_client}")
        string(FIND "${body}" "static void invdct8x8(" jpeg_begin)
        string(FIND "${body}" "static void yrbrend(" jpeg_end)
        if(jpeg_begin LESS 0 OR jpeg_end LESS_EQUAL jpeg_begin)
            message(FATAL_ERROR "NBlood JPEG math region did not match")
        endif()
        string(SUBSTRING "${body}" 0 ${jpeg_begin} jpeg_prefix)
        string(SUBSTRING "${body}" ${jpeg_end} -1 jpeg_suffix)
        set(body "${jpeg_prefix}#include \"${kplib_jpeg_client}\"\n\n${jpeg_suffix}")

        set(jpeg_tables "${EDUKE_ROOT}/source/build/include/android_kplib_jpeg_tables_client.inc")
        set(jpeg_raster "${EDUKE_ROOT}/source/build/include/android_kplib_jpeg_raster_client.inc")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${jpeg_tables}" "${jpeg_raster}")
        eduke_kplib_replace_region(body "static void initkpeg()" "#include \"${kplib_jpeg_client}\""
            "#include \"${jpeg_tables}\"\n\n")
        eduke_kplib_replace_region(body "static void yrbrend(" "void (*kplib_yrbrend_func)"
            "#include \"${jpeg_raster}\"\n\n")
        eduke_kplib_replace_region(body "                    v = 0; hufcnt[index] = 0;"
            "\n\n                }\n                while (leng > 0);" "                    jpegBuildHuffman(index, kfileptr, leng);\n")
        eduke_kplib_replace_region(body "                    for (z=0; z<64; z++)\n                    {\n                        v = (int32_t)(*kfileptr++);"
            "                    leng -= 64;" "                    jpegPrepareQuant(index, prec, kfileptr);\n")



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
