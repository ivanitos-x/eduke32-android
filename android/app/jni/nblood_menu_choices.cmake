# These generated NBlood menu changes are guarded by exact pinned source regions.
function(NBloodMenuChoiceRegion variable start_marker end_marker expected output_prefix output_region output_suffix)
    set(text "${${variable}}")
    string(FIND "${text}" "${start_marker}" first)
    if(first LESS 0)
        message(FATAL_ERROR "Missing pinned NBlood menu choice start")
    endif()
    string(SUBSTRING "${text}" ${first} -1 tail)
    string(FIND "${tail}" "${end_marker}" size)
    if(size LESS_EQUAL 0)
        message(FATAL_ERROR "Missing pinned NBlood menu choice end")
    endif()
    math(EXPR last "${first}+${size}")
    string(SUBSTRING "${text}" 0 ${first} prefix)
    string(SUBSTRING "${tail}" 0 ${size} region)
    string(SUBSTRING "${text}" ${last} -1 suffix)
    string(REPLACE "\r\n" "\n" normalized "${region}")
    string(SHA256 actual "${normalized}")
    if(NOT actual STREQUAL expected)
        message(FATAL_ERROR "Revalidate pinned NBlood menu choice region: ${start_marker}")
    endif()
    set(${output_prefix} "${prefix}" PARENT_SCOPE)
    set(${output_region} "${region}" PARENT_SCOPE)
    set(${output_suffix} "${suffix}" PARENT_SCOPE)
endfunction()

function(NBloodConnectFrameChoices variable)
    set(text "${${variable}}")
    NBloodMenuChoiceRegion(text "const char *pzFrameLimitStrings[] = {" "void PreDrawVideoModeMenu("
        "d173a82584ee8e83e688705a66053c7094b61bcaf8e0191b5e6820f6fad7d8b4" prefix region suffix)
    # Keep the old globally exported label array byte-for-byte for native ABI;
    # only the actual menu constructor and callback use dynamic choices.
    string(FIND "${region}" "const int nFrameLimitValues[]" old_values)
    if(old_values LESS 0)
        message(FATAL_ERROR "Missing pinned legacy frame label ABI")
    endif()
    string(SUBSTRING "${region}" 0 ${old_values} legacy_labels)
    set(text "${prefix}${legacy_labels}#include \"${EDUKE_ROOT}/source/build/include/android_nblood_menu_choices.h\"\nstatic NBloodFrameLimitChoices nbFrameLimits;\n\n${suffix}")
    string(REPLACE "pzFrameLimitStrings, ARRAY_SIZE(nFrameLimitValues), 0" "nbFrameLimits.names, nbFrameLimits.count, 0" text "${text}")
    NBloodMenuChoiceRegion(text "    const int kMaxFps = r_maxfps == -1 ? round(refreshfreq) : r_maxfps;" "\n}\n\nvoid PreDrawVideoModeMenu("
        "a815724f9f76069758430458cd099dd5c28664286f6b505d46faaea661247da6" prefix region suffix)
    set(text "${prefix}    int const selected = nbFrameLimits.read(r_maxfps);\n    itemOptionsDisplayModeFrameLimit.SetTextArray(nbFrameLimits.names, nbFrameLimits.count, selected);${suffix}")
    NBloodMenuChoiceRegion(text "void UpdateVideoModeMenuFrameLimit(CGameMenuItemZCycle *pItem)\n{" "void UpdateVideoColorMenu("
        "38fcda28f9d24bbfbe9223d2c188f02b5acae721215b824a98768b14e11b9279" prefix region suffix)
    string(REPLACE "    r_maxfps = nFrameLimitValues[pItem->m_nFocus];" "    if (unsigned(pItem->m_nFocus) >= unsigned(nbFrameLimits.count)) return;\n    r_maxfps = nbFrameLimits.values[pItem->m_nFocus];" region "${region}")
    set(text "${prefix}${region}${suffix}")
    if(text MATCHES "nFrameLimitValues" OR NOT text MATCHES "nbFrameLimits.names, nbFrameLimits.count")
        message(FATAL_ERROR "NBlood frame choices did not fully replace pinned menu")
    endif()
    set(${variable} "${text}" PARENT_SCOPE)
endfunction()

function(NBloodConnectSteppedSensitivity variable)
    set(text "${${variable}}")
    NBloodMenuChoiceRegion(text "void CGameMenuItemSliderFloat::Draw(void)\n{" "bool CGameMenuItemSliderFloat::Event("
        "95f931ade923e4eac65f01c044c8283b84446c1c6fabe8f5cdd484cbc391ede7" prefix region suffix)
    set(identity [=[
extern CGameMenuItemSliderFloat itemOptionsControlMouseSensitivity;
extern CGameMenuItemSliderFloat itemOptionsControlMouseXSensitivity;
extern CGameMenuItemSliderFloat itemOptionsControlMouseYSensitivity;
static bool NBloodSteppedMouseSensitivity(const CGameMenuItemSliderFloat *row)
{
    return row == &itemOptionsControlMouseSensitivity || row == &itemOptionsControlMouseXSensitivity ||
           row == &itemOptionsControlMouseYSensitivity;
}
]=])
    string(REPLACE [=[        snprintf(buffer, 16, "%.3f ", fValue);]=] [=[        if (NBloodSteppedMouseSensitivity(this))
            snprintf(buffer, 16, "%.0f ", NBloodSnapMenuSensitivity(fValue, fRangeLow, fRangeHigh));
        else
            snprintf(buffer, 16, "%.3f ", fValue);]=] region "${region}")
    string(REPLACE "                fValue = ClipRangeF(fValue, fRangeLow, fRangeHigh);" "                fValue = ClipRangeF(fValue, fRangeLow, fRangeHigh);\n                if (NBloodSteppedMouseSensitivity(this)) fValue = NBloodSnapMenuSensitivity(fValue, fRangeLow, fRangeHigh);" region "${region}")
    set(text "${prefix}#include \"${EDUKE_ROOT}/source/build/include/android_nblood_menu_choices.h\"\n${identity}\n${region}${suffix}")
    NBloodMenuChoiceRegion(text "bool CGameMenuItemSliderFloat::Event(CGameMenuEvent &event)\n{" "CGameMenuItemZEdit::CGameMenuItemZEdit()"
        "2a62df642c5ae8b9b4518cfda2027b5cbe0c445a4876b94d61d9cbcfe07f6112" prefix region suffix)
    string(REPLACE "        fValue = ClipRangeF(fValue, fRangeLow, fRangeHigh);" "        fValue = ClipRangeF(fValue, fRangeLow, fRangeHigh);\n        if (NBloodSteppedMouseSensitivity(this)) fValue = NBloodSnapMenuSensitivity(fValue, fRangeLow, fRangeHigh);" region "${region}")
    set(${variable} "${prefix}${region}${suffix}" PARENT_SCOPE)
endfunction()
