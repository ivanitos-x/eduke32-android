#pragma once

#ifdef __cplusplus
extern "C" {
#endif

enum { AndroidVorbis_ToneBands = 17, AndroidVorbis_ToneLevels = 6, AndroidVorbis_ToneSamples = 56 };
typedef float AndroidVorbis_ToneBand[AndroidVorbis_ToneLevels][AndroidVorbis_ToneSamples];

const float *AndroidVorbis_Window(int index);
const AndroidVorbis_ToneBand *AndroidVorbis_ToneMasks(void);

#ifdef __cplusplus
}
#endif
