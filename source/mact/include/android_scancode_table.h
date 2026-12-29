#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct AndroidScanCodeEntry {
    const char *key;
    uint8_t sc;
} AndroidScanCodeEntry;
// Immutable, fixed-size table: no sentinel and no owner-specific binding state.
extern const AndroidScanCodeEntry AndroidScanCodeTable[102];
#ifdef __cplusplus
}
#endif
