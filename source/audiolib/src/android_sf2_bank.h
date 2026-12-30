#pragma once

// The client owns all handles and the active synth. Neither callback is retained.
enum { SF2_VfsMissing = -1, SF2_VfsInvalid = 0, SF2_VfsLoaded = 1 };
enum { SF2_NoBank, SF2_AbsoluteBank, SF2_ModBank, SF2_BundledBank };
enum { SF2_PathCapacity = 256 };
extern "C" int AndroidSF2_LoadBank(const char *name, int (*loadFile)(const char *),
                                   int (*loadVfs)(const char *));
