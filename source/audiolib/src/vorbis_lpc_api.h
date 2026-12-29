#pragma once

// Linear prediction uses caller-provided arrays and transient stack scratch.
extern "C" float AndroidVorbis_LpcFromData(float *data, float *lpc, int n, int m);
extern "C" void AndroidVorbis_LpcPredict(float *coeff, float *prime, int m, float *data, long n);
extern "C" int AndroidVorbis_LpcToLsp(float *lpc, float *lsp, int m);
