// The KPLIB decoder is singleton; logical cursor ownership remains client-local.
static void detachZip(int32_t *arraypos)
{
    int32_t const pos = kztell();
    if (pos >= 0)
    {
        if (kzcurhand >= 0) arraypos[kzcurhand] = pos;
        kzclose();
    }
    kzcurhand = -1;
}

static bool selectZip(int32_t const handle, int32_t *arraypos)
{
    if (kzcurhand == handle && kztell() >= 0) return true;
    detachZip(arraypos);
    if (!kzipopen(filenamsav[handle])) return false;
    if (kzseek(arraypos[handle], SEEK_SET) < 0)
    {
        kzclose();
        return false;
    }
    kzcurhand = handle;
    return true;
}
