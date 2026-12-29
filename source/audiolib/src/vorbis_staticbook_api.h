#pragma once
// Explicit caller-owned cursor, allocator and decoder callbacks. These
// are setup-header operations, never per-sample or codeword hot loops.
struct VorbisStaticBookOps
{
    void (*write)(oggpack_buffer *,unsigned long,int);
    long (*read)(oggpack_buffer *,int);
    long (*bytes)(oggpack_buffer *);
    int (*ilog)(ogg_uint32_t);
    long (*quantvals)(const static_codebook *);
    void *(*allocate)(size_t);
    void *(*allocateZero)(size_t,size_t);
    void (*destroy)(static_codebook *);
};
extern "C" int AndroidVorbis_StaticBookPack(const static_codebook *,oggpack_buffer *,const VorbisStaticBookOps *);
extern "C" static_codebook *AndroidVorbis_StaticBookUnpack(oggpack_buffer *,const VorbisStaticBookOps *);
