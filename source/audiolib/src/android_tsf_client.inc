// Keep the original C entry points and resolve defaults in the owning game.
#define TSF_FORWARD(result, name, params, args) \
    extern "C" result AndroidTsf_##name params; \
    extern "C" result tsf_##name params { return AndroidTsf_##name args; }
#include "android_tsf_api.inc"
#undef TSF_FORWARD

extern "C" tsf* tsf_load(tsf_stream* stream)
{
    auto const config = TSF_DEFAULT_CONFIG();
    return AndroidTsf_load_configured(stream, &config);
}

extern "C" tsf* tsf_load_memory(const void* buffer, int size)
{
    auto const config = TSF_DEFAULT_CONFIG();
    return AndroidTsf_load_memory_configured(buffer, size, &config);
}

extern "C" tsf* tsf_load_filename(const char* filename)
{
    auto const config = TSF_DEFAULT_CONFIG();
    return AndroidTsf_load_filename_configured(filename, &config);
}
