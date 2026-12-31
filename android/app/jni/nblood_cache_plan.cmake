# Pin the NBlood allocator independently: its purge/reinitialization and
# mutable index remain native. Only the read-only selection call is inserted.
function(eduke_prepare_nblood_cache_plan source header output shared_header)
    file(SHA256 "${source}" source_hash)
    file(SHA256 "${header}" header_hash)
    if(NOT source_hash STREQUAL "25149ad91c16c281d4597b73ab54cc31fbe4dedfcacb973ab2c536f0f1d41cdb" OR
       NOT header_hash STREQUAL "2a34faeee4d6f901a84545b90eb55971d06cab0d241e13078a0431c935c310fb")
        message(FATAL_ERROR "Revalidate pinned NBlood cache planner source/layout")
    endif()
    file(READ "${source}" contents)
    string(REPLACE "#include \"cache1d.h\"" "#include \"cache1d.h\"
#include \"${shared_header}\"" contents "${contents}")
    string(REPLACE [=[    //Find best place
]=] [=[    //Find best place
#if defined(EDUKE_SHARED_CACHE_PLAN)
    AndroidCachePlanResult sharedPlan;
    if (AndroidCachePlan(m_index,m_numBlocks,m_totalSize,newbytes,lockrecip,&sharedPlan))
    {
        bestval=sharedPlan.value;
        besto=sharedPlan.offset;
        bestz=sharedPlan.index;
    }
    else
#endif
    {
]=] contents "${contents}")
    string(REPLACE [=[    //printf("%ld %ld %ld\n",besto,newbytes,*newlockptr);]=] [=[    }

    //printf("%ld %ld %ld\n",besto,newbytes,*newlockptr);]=] contents "${contents}")
    file(CONFIGURE OUTPUT "${output}" CONTENT "${contents}" @ONLY)
endfunction()

set(cache_plan_source "${blood_root}/build/src/cache1d.cpp")
set(cache_plan_header "${blood_root}/build/include/cache1d.h")
set(cache_plan_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-cache-plan.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${cache_plan_source}" "${cache_plan_header}")
eduke_prepare_nblood_cache_plan("${cache_plan_source}" "${cache_plan_header}" "${cache_plan_generated}"
    "${EDUKE_ROOT}/source/build/include/android_cache_plan.h")
set_property(SOURCE "${cache_plan_generated}" APPEND PROPERTY COMPILE_DEFINITIONS EDUKE_SHARED_CACHE_PLAN=1)
set_property(SOURCE "${cache_plan_generated}" APPEND PROPERTY COMPILE_OPTIONS "-iquote${blood_root}/build/src")
list(REMOVE_ITEM blood_engine "${cache_plan_source}")
list(APPEND blood_engine "${cache_plan_generated}")
