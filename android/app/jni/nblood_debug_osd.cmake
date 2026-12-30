# Keep pinned NBlood native developer-console registration consistent with
# main baselayer.cpp. Leave DEBUGGINGAIDS, symbols, renderer state and normal
# OSD/logging unchanged; only gate three complete registration blocks.
function(nblood_gate_debug_osd variable)
    string(REPLACE "\r\n" "\n" code "${${variable}}")
    set(counter [=[#ifdef DEBUGGINGAIDS
        { "debug1","debug counter",]=])
    set(mask [=[#ifdef DEBUG_MASK_DRAWING
        { "debug_maskdrawmode", "Show mask draw orders",]=])
    set(tint [=[# ifdef DEBUGGINGAIDS
    OSD_RegisterFunction("hicsetpalettetint",]=])
    foreach(anchor counter mask tint)
        string(FIND "${code}" "${${anchor}}" position)
        if(position LESS 0)
            message(FATAL_ERROR "Pinned NBlood debug OSD registration changed: ${anchor}")
        endif()
    endforeach()
    string(REPLACE "${counter}" [=[#if defined(DEBUGGINGAIDS) && (!defined(__ANDROID__) || (defined(DIAGNOSTICS) && DIAGNOSTICS))
        { "debug1","debug counter",]=] code "${code}")
    string(REPLACE "${mask}" [=[#if defined(DEBUG_MASK_DRAWING) && (!defined(__ANDROID__) || (defined(DIAGNOSTICS) && DIAGNOSTICS))
        { "debug_maskdrawmode", "Show mask draw orders",]=] code "${code}")
    string(REPLACE "${tint}" [=[# if defined(DEBUGGINGAIDS) && (!defined(__ANDROID__) || (defined(DIAGNOSTICS) && DIAGNOSTICS))
    OSD_RegisterFunction("hicsetpalettetint",]=] code "${code}")
    set(${variable} "${code}" PARENT_SCOPE)
endfunction()
