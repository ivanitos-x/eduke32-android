#ifdef __ANDROID__
// Worker-safe equivalent: the original scale() writes shared libdivide caches.
// qradarang is immutable after engine initialization.
fix16_t __fastcall gethiq16angle_threadsafe(int32_t xvect, int32_t yvect)
{
    fix16_t rv;

    if ((xvect | yvect) == 0)
        rv = 0;
    else if (xvect == 0)
        rv = F16(512) + fix16_from_int(((yvect < 0) << 10));
    else if (yvect == 0)
        rv = fix16_from_int(((xvect < 0) << 10));
    else if (xvect == yvect)
        rv = F16(256) + fix16_from_int(((xvect < 0) << 10));
    else if (xvect == -yvect)
        rv = F16(768) + fix16_from_int(((xvect > 0) << 10));
    else if (klabs(xvect) > klabs(yvect))
        rv = ((qradarang[5120 + int32_t((int64_t(1280) * yvect) / xvect)] >> 6) + fix16_from_int(((xvect < 0) << 10))) & 0x7FFFFFF;
    else rv = ((qradarang[5120 - int32_t((int64_t(1280) * xvect) / yvect)] >> 6) + F16(512) + fix16_from_int(((yvect < 0) << 10))) & 0x7FFFFFF;

    return rv;
}

#endif
