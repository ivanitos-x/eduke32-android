// Included only in paletteMakeLookupTable, after native allocation.
// Retain the native divscale16 call for its per-engine divisor cache.
    if ((r|g|b) == 0)
        AndroidRemapShadeLookup(palookup[palnum], palookup[0], remapbuf, numshades);
    else
    {
        for (i=0; i<numshades; ++i)
            AndroidShadeFogLookupRow(palookup[palnum]+256*i, palette, remapbuf, r, g, b,
                                     divscale16(i, numshades-1), paletteGetClosestColorWithBlacklist);
    }