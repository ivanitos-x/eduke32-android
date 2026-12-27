#pragma once
#include <stdint.h>
struct AndroidXaHistory
{
    int t1, t2, t1_x, t2_x;
};
#ifdef __cplusplus
extern "C" {
#endif
void AndroidXa_decodeMono(const int8_t *sector, AndroidXaHistory *history, int8_t *output);
void AndroidXa_decodeStereo(const int8_t *sector, AndroidXaHistory *history, int8_t *output);
#ifdef __cplusplus
}
#endif
