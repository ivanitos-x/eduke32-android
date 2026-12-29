// Pure GRP metadata validation, no archive IO or engine-owned state.
static uint32_t grpReadLe32(const uint8_t *p)
{
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
static bool grpDirectoryFits(uint32_t count, int64_t archiveBytes)
{
    // Existing VFS group offsets and read lengths are signed 32-bit.
    return archiveBytes >= 16 && archiveBytes <= INT32_MAX && uint64_t(count) * 16 <= uint64_t(archiveBytes - 16);
}
static int32_t grpDirectoryCount(const void *header, int32_t headerBytes, int64_t archiveBytes)
{
    if (!header || headerBytes != 16 || memcmp(header, "KenSilverman", 12)) return -1;
    auto count = grpReadLe32(static_cast<const uint8_t *>(header) + 12);
    return grpDirectoryFits(count, archiveBytes) ? int32_t(count) : -1;
}
static int32_t grpDirectoryOffsets(void *directory, int32_t directoryBytes, int32_t count,
                                   int64_t archiveBytes, int32_t *offsets)
{
    if (count < 0 || !offsets || !grpDirectoryFits(uint32_t(count), archiveBytes) ||
        directoryBytes != count * 16 || (count && !directory)) return -1;
    auto entries = static_cast<uint8_t *>(directory);
    int64_t pos = 16 + int64_t(directoryBytes);
    // Validate before mutating either output; accept unused trailing bytes.
    for (int32_t i = 0; i < count; ++i)
    {
        pos += grpReadLe32(entries + i * 16 + 12);
        if (pos > archiveBytes) return -1;
    }
    pos = 16 + int64_t(directoryBytes);
    for (int32_t i = 0; i < count; ++i)
    {
        auto entry = entries + i * 16;
        offsets[i] = int32_t(pos);
        pos += grpReadLe32(entry + 12);
        entry[12] = 0; // Existing 12-byte name followed by nul; retain bytes 13..15.
    }
    offsets[count] = int32_t(pos);
    return 0;
}
