#pragma once
#include <cstddef>
#include <cstdint>

// Fill a caller-owned 128 angle by 128 distance table of left/right bytes.
// The game retains its original writable table and mixer ABI.
extern "C" void AndroidMvBuildPanTable(void *table);
template<class Pan>
static inline void AndroidMvBuildPanTableChecked(Pan (&table)[128][128])
{
    static_assert(sizeof(Pan)==2 && offsetof(Pan,left)==0 && offsetof(Pan,right)==1,
                  "shared pan-table byte layout");
    static_assert(sizeof(table)==32768,"shared pan-table dimensions");
    AndroidMvBuildPanTable(&table);
}
