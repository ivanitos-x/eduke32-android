# Match the common Android binding invariant against exact pinned NBlood bodies.
function(NBloodVideoApplyRegion variable marker expected old_line replacement)
    set(text "${${variable}}")
    string(FIND "${text}" "${marker}" first)
    if(first LESS 0)
        message(FATAL_ERROR "Missing pinned Blood texture application function")
    endif()
    string(SUBSTRING "${text}" ${first} -1 tail)
    string(FIND "${tail}" "\n}\n" size)
    if(size LESS 0)
        message(FATAL_ERROR "Missing pinned Blood texture application end")
    endif()
    math(EXPR size "${size}+2")
    math(EXPR last "${first}+${size}")
    string(SUBSTRING "${text}" 0 ${first} prefix)
    string(SUBSTRING "${tail}" 0 ${size} region)
    string(SUBSTRING "${text}" ${last} -1 suffix)
    string(REPLACE "\r\n" "\n" normalized "${region}")
    string(SHA256 actual "${normalized}")
    if(NOT actual STREQUAL expected)
        message(FATAL_ERROR "Revalidate pinned Blood texture application function: ${marker}")
    endif()
    string(FIND "${region}" "${old_line}" position)
    if(position LESS 0)
        message(FATAL_ERROR "Missing Blood texture binding operation")
    endif()
    string(REPLACE "${old_line}" "${replacement}" region "${region}")
    set(${variable} "${prefix}${region}${suffix}" PARENT_SCOPE)
endfunction()

function(NBloodConnectTextureApply variable)
    set(text "${${variable}}")
    NBloodVideoApplyRegion(text "void bind_2d_texture(" "442033817ebc93919e9148ba0e17b44918f0386aa981f0f3dba4289aca0d7665"
        "    UNREFERENCED_PARAMETER(texture);" [=[#ifdef __ANDROID__
    if (!texture)
        return;
    buildgl_bindTexture(GL_TEXTURE_2D, texture);
#else
    UNREFERENCED_PARAMETER(texture);
#endif]=])
    NBloodVideoApplyRegion(text "void gltexapplyprops(" "dc8bb215dddaa3564983812de0d991ccfb9884c83b158839af1262dd87f4420c"
        "    buildgl_resetSamplerObjects();" [=[    buildgl_resetSamplerObjects();
#ifdef __ANDROID__
    buildgl_activeTexture(GL_TEXTURE0);
#endif]=])
    set(${variable} "${text}" PARENT_SCOPE)
endfunction()
