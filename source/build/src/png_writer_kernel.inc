// Derived from pngwrite.cpp; all dynamic storage and I/O remain caller-owned.
#define png_write_buf(p, size) ops.write(state.file, p, size)

static FORCE_INLINE void png_write_uint32(pngwrite_t &state, AndroidPngWriterOps const &ops, uint32_t const in)
{
    uint32_t const buf = B_BIG32(in);
    png_write_buf(&buf, sizeof(uint32_t));
}

static void png_write_chunk(pngwrite_t &state, AndroidPngWriterOps const &ops, uint32_t const size, char const *const type,
                            uint8_t const *const data, uint32_t flags)
{
    mz_ulong chunk_size = (flags & CHUNK_COMPRESSED) ? ops.bound(size) : size;
    uint8_t * const chunk = (uint8_t *) ops.zeroAlloc(1, 4 + chunk_size);

    Bmemcpy(chunk, type, 4);

    if (flags & CHUNK_COMPRESSED)
        ops.encode(chunk + 4, (mz_ulong *) &chunk_size, data, size);
    else
        Bmemcpy(chunk + 4, data, size);

    png_write_uint32(state, ops, chunk_size);
    png_write_buf(chunk, chunk_size + 4);

    uint32_t crc = ops.crc(NULL, 0, 0L);
    crc = ops.crc(chunk, chunk_size + 4, crc);
    png_write_uint32(state, ops, crc);

    ops.release(chunk);
}

static void pngSetPalKernel(pngwrite_t &state, AndroidPngWriterOps const &ops, uint8_t const * const data, int numentries)
{
    state.pal_entries = numentries;
    state.pal_data    = (uint8_t *)ops.alloc(numentries * 3);

    Bmemcpy(state.pal_data, data, numentries * 3);
}

static void pngSetTextKernel(pngwrite_t &state, AndroidPngWriterOps const &ops, char const * const keyword, char const * const text)
{
    if (!keyword || !text)
        return;

    size_t const keylen = Bstrlen(keyword);
    ops.checkKeyword(keylen <= UINT_MAX ? unsigned(keylen) : UINT_MAX);
    if (keylen >= 79)
        return;

    // The packed state ABI stores the entire tEXt chunk length in one byte.
    // Keep the keyword and separator intact; truncate only the metadata value.
    size_t textlen = Bstrlen(text);
    size_t const available = UINT8_MAX - keylen - 1;
    if (textlen > available)
        textlen = available;

    size_t const length = keylen + textlen + 1;
    auto * const buffer = (uint8_t *) ops.resize(state.text, length);
    if (!buffer)
        return;

    state.text = buffer;
    state.textlen = uint8_t(length);
    Bmemcpy(state.text, keyword, keylen);
    *(state.text + keylen) = 0;
    Bmemcpy(state.text + keylen + 1, text, textlen);
}

static void pngWriteKernel(pngwrite_t &state, AndroidPngWriterOps const &ops, buildvfs_FILE const file, int const width, int const height,
               uint8_t const type, uint8_t const * const data)
{
    state.file = file;

    png_write_buf("\x89\x50\x4E\x47\x0D\x0A\x1A\x0A", 8);

    png_ihdr_t const png_header = { B_BIG32((unsigned)width), B_BIG32((unsigned)height), 8, type, 0  };
    png_write_chunk(state, ops, sizeof(png_ihdr_t), "IHDR", (uint8_t const *)&png_header, 0);

    if (state.text)
    {
        png_write_chunk(state, ops, state.textlen, "tEXt", state.text, 0);
        ops.release(state.text); state.text = nullptr;
    }

    int const bytesPerPixel = (type == PNG_TRUECOLOR ? 3 : 1);
    int const bytesPerLine  = width * bytesPerPixel;

    if (state.pal_data)
    {
        png_write_chunk(state, ops, state.pal_entries * 3, "PLTE", state.pal_data, 0);
        ops.release(state.pal_data); state.pal_data = nullptr;
    }

    int const linesiz = height * bytesPerLine + height;
    uint8_t *lines = (uint8_t *) ops.zeroAlloc(1, linesiz);

    for (int i = 0; i < height; i++)
        Bmemcpy(lines + i * bytesPerLine + i + 1, data + i * bytesPerLine, bytesPerLine);

    png_write_chunk(state, ops, linesiz, "IDAT", lines, CHUNK_COMPRESSED);
    png_write_chunk(state, ops, 0,       "IEND", NULL,  0);

    ops.release(lines);
}

#undef png_write_buf
