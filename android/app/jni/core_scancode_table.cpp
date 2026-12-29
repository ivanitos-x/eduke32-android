#include "android_scancode_table.h"

extern "C" const AndroidScanCodeEntry AndroidScanCodeTable[102] = {
#include "scancode_table.inc"
};
static_assert(sizeof(AndroidScanCodeTable)/sizeof(AndroidScanCodeEntry) == 102, "scan code extent");
