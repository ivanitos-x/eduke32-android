#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>
#include "compat.h"

// Exercise real Ogg/Vorbis APIs with isolated host-test allocation.
static void *requireAllocation(void *memory)
{
    if (!memory) std::abort();
    return memory;
}

static bool failFramingAllocation = false;
static int mallocCalls = 0;

static bool takeFramingFailure()
{
    bool const fail = failFramingAllocation;
    failFramingAllocation = false;
    return fail;
}

#undef Xmalloc
#undef Xcalloc
#undef Xrealloc
#undef Xfree
#define Xmalloc(n) (++mallocCalls, takeFramingFailure() ? nullptr : requireAllocation(std::malloc(n)))
#define Xcalloc(n,s) requireAllocation(std::calloc(n,s))
#define Xrealloc(p,n) (takeFramingFailure() ? nullptr : requireAllocation(std::realloc(p,n)))
#define Xfree(p) std::free(p)
#define OGG_IMPL
#define VORBIS_IMPL
#define OV_EXCLUDE_STATIC_CALLBACKS
#include "minivorbis.h"

#ifdef _WIN32
#include "log.h"
namespace loguru {
void log_and_abort(int, char const *, char const *, unsigned, char const *, ...) { std::abort(); }
}
#endif

namespace {
using Bytes = std::vector<unsigned char>;

void require(bool condition, char const *reason)
{
    if (condition) return;
    std::fprintf(stderr, "Vorbis stream fixture: %s\n", reason);
    std::abort();
}

// Cold metadata parser regression: real Ogg bit cursors, same comment APIs
// for local and shared builds, plus exact trace across valid/truncated packets.
void commentScenario(std::ofstream &out)
{
    auto emitInt = [&](int value) { out.write(reinterpret_cast<char *>(&value),sizeof(value)); };
    for (int i = 0; i < 128; ++i)
    {
        vorbis_comment input{}, first{}, second{};
        vorbis_comment_init(&input);
        vorbis_comment_add(&input,"TiTLe=Synthetic");
        vorbis_comment_add_tag(&input,"loopstart","4");
        vorbis_comment_add_tag(&input,"LOOPSTART","19");
        std::vector<char> value(1 + 2*i, char('A' + i%26));
        value.back() = '\0';
        vorbis_comment_add_tag(&input,"PAYLOAD",value.data());
        require(vorbis_comment_query_count(&input,"LoOpStArT")==2, "case insensitive count");
        char *start=vorbis_comment_query(&input,"loopstart",0);
        require(start==input.user_comments[1]+10 && !strcmp(start,"4"),"borrowed comment string");
        require(!strcmp(vorbis_comment_query(&input,"loopstart",1),"19"),"duplicate ordering");
        require(!vorbis_comment_query(&input,"loopstart",2) && !vorbis_comment_query_count(&input,"missing"),"missing tag");

        oggpack_buffer writer{};
        oggpack_writeinit(&writer);
        require(_vorbis_pack_comment(&writer,&input)==0,"pack comment");
        const auto *raw=oggpack_get_buffer(&writer);
        Bytes bytes(raw+7,raw+oggpack_bytes(&writer));
        vorbis_comment_clear(&input);
        require(!input.vendor && !input.user_comments && !input.comment_lengths && !input.comments,"comment clear");

        auto parse = [&](vorbis_comment &comment,int n){
            oggpack_buffer reader{};
            oggpack_readinit(&reader,bytes.data(),n);
            int rc = _vorbis_unpack_comment(&comment,&reader);
            emitInt(rc); emitInt(int(oggpack_bytes(&reader))); emitInt(int(oggpack_bits(&reader)));
            emitInt(comment.comments);
            if (comment.vendor) out.write(comment.vendor,strlen(comment.vendor)+1);
            for (int c=0;c<comment.comments;c++)
            {
                emitInt(comment.comment_lengths[c]);
                out.write(comment.user_comments[c],comment.comment_lengths[c]+1);
            }
            return rc;
        };
        require(parse(first,int(bytes.size()))==0 && parse(second,int(bytes.size()))==0,"two independent parses");
        require(first.user_comments!=second.user_comments && first.vendor!=second.vendor,"separate comment allocations");
        require(!strcmp(vorbis_comment_query(&second,"title",0),"Synthetic"),"unpacked title");
        vorbis_comment_clear(&first);
        require(!strcmp(vorbis_comment_query(&second,"payload",0),value.data()),"second allocation survives clear");
        vorbis_comment_clear(&second);
        for (unsigned n=0;n<bytes.size();n++)
        {
            vorbis_comment malformed{};
            const int rc=parse(malformed,int(n));
            require(rc==OV_EBADHEADER,"truncated comment fails");
            require(!malformed.vendor && !malformed.user_comments && !malformed.comment_lengths && !malformed.comments,"error clears allocation");
            vorbis_comment_clear(&malformed);
        }
        oggpack_writeclear(&writer);
    }
}

void appendPages(ogg_stream_state &stream, Bytes &output)
{
    ogg_page page{};
    while (ogg_stream_flush(&stream, &page))
    {
        output.insert(output.end(), page.header, page.header + page.header_len);
        output.insert(output.end(), page.body, page.body + page.body_len);
    }
}

Bytes encode(bool sparse)
{
    constexpr int packetCount = 36;
    static char phraseLength[] = { 1 };
    char lengths[] = { 1, 2, 3, 4, 5, 6, 7, 8, 8, 0 };
    long levels[20] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 0 };
    if (sparse)
    {
        lengths[9] = lengths[3];
        lengths[3] = 0;
        for (int i=0; i<10; ++i)
        {
            int const level = i==9 ? 3 : i;
            levels[i*2] = level;
            levels[i*2+1] = 8-level;
        }
    }
    static_codebook phrase{1, 1, phraseLength};
    static_codebook stage{sparse ? 2 : 1, sparse ? 10 : 9, lengths, sparse ? 2 : 1,
                          _float32_pack(-.683f), _float32_pack(.213f), 4, sparse, levels, 0};
    codebook encoder{};
    require(vorbis_book_init_encode(&encoder, &stage) == 0, "encoder codebook");

    vorbis_info_floor1 floor{};
    floor.mult = 1;
    floor.postlist[1] = 128;
    vorbis_info_residue0 residue{};
    residue.end = 128;
    residue.grouping = 8;
    residue.partitions = 1;
    residue.secondstages[0] = 1;
    residue.booklist[0] = 1;
    vorbis_info_mapping0 mapping{};
    mapping.submaps = 1;
    vorbis_info_mode modes[] = {{0, 0, 0, 0}, {1, 0, 0, 0}};
    codec_setup_info setup{};
    setup.blocksizes[0] = 64;
    setup.blocksizes[1] = 256;
    setup.maps = setup.floors = setup.residues = 1;
    setup.modes = setup.books = 2;
    setup.mode_param[0] = &modes[0];
    setup.mode_param[1] = &modes[1];
    setup.map_param[0] = reinterpret_cast<vorbis_info_mapping *>(&mapping);
    setup.floor_type[0] = 1;
    setup.floor_param[0] = reinterpret_cast<vorbis_info_floor *>(&floor);
    setup.residue_type[0] = 1;
    setup.residue_param[0] = reinterpret_cast<vorbis_info_residue *>(&residue);
    setup.book_param[0] = &phrase;
    setup.book_param[1] = &stage;
    vorbis_info info{};
    info.channels = 1;
    info.rate = sparse ? 32000 : 24000;
    info.codec_setup = &setup;
    vorbis_comment comment{};

    ogg_stream_state stream{};
    require(ogg_stream_init(&stream, sparse ? 2899 : 2898) == 0, "Ogg encoder state");
    oggpack_buffer bits{};
    oggpack_writeinit(&bits);
    Bytes output;
    ogg_int64_t number = 0;
    auto submit = [&](ogg_int64_t granule, bool first, bool last) {
        ogg_packet packet{oggpack_get_buffer(&bits), oggpack_bytes(&bits), first, last, granule, number++};
        require(ogg_stream_packetin(&stream, &packet) == 0, "submit packet");
        oggpack_reset(&bits);
    };
    require(_vorbis_pack_info(&bits, &info) == 0, "identification header");
    submit(0, true, false);
    appendPages(stream, output);
    require(_vorbis_pack_comment(&bits, &comment) == 0, "comment header");
    submit(0, false, false);
    require(_vorbis_pack_books(&bits, &info) == 0, "setup header");
    submit(0, false, false);
    appendPages(stream, output);

    mdct_lookup analysis[2]{};
    mdct_init(&analysis[0], 64);
    mdct_init(&analysis[1], 256);
    auto longBlock = [sparse](int frame) { return (frame + int(sparse)) % 4 != 0; };
    ogg_int64_t granule = 0;
    unsigned seed = sparse ? 0x7323u : 0x8725u;
    for (int frame = 0; frame < packetCount; ++frame)
    {
        bool const longCurrent = longBlock(frame);
        int const count = analysis[longCurrent].n;
        if (frame) granule += (analysis[longBlock(frame - 1)].n + count)/4;
        float samples[256], spectrum[128];
        for (int i = 0; i < count; ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            samples[i] = (int(seed >> 16) - 32768) * (1.f / 32768.f);
        }
        samples[(frame*13) % count] = 1.f;
        mdct_forward(&analysis[longCurrent], samples, spectrum);

        oggpack_write(&bits, 0, 1); // Audio packet
        oggpack_write(&bits, longCurrent, 1);
        if (longCurrent)
        {
            oggpack_write(&bits, frame && longBlock(frame - 1), 1);
            oggpack_write(&bits, frame + 1 < packetCount && longBlock(frame + 1), 1);
        }
        oggpack_write(&bits, 1, 1); // Floor is present
        oggpack_write(&bits, 205 + frame%20, 8);
        oggpack_write(&bits, 188 + frame%36, 8);
        for (int i = 0; i < count/2; i += stage.dim)
        {
            if (i % 8 == 0) oggpack_write(&bits, 0, 1); // Single residue class
            float const sample = sparse ? spectrum[i]-spectrum[i+1] : spectrum[i];
            int entry = std::clamp(int(sample*36.f + 4.5f), 0, 8);
            // Exercise the less frequent canonical codes as well as the usual levels.
            if ((frame+i)%19 == 0) entry = 8;
            if (sparse && entry == 3) entry = 9;
            require(vorbis_book_encode(&encoder, entry, &bits) > 0, "encode residue symbol");
        }
        bool const last = frame + 1 == packetCount;
        submit(granule, false, last);
        if (last || frame%3 == 2) appendPages(stream, output);
    }
    mdct_clear(&analysis[0]);
    mdct_clear(&analysis[1]);
    vorbis_book_clear(&encoder);
    oggpack_writeclear(&bits);
    ogg_stream_clear(&stream);
    require(output.size() < 16384, "bounded fixture size");
    return output;
}

struct Cursor {
    Bytes const &data;
    size_t offset = 0;
    int closes = 0;

    static size_t read(void *dst, size_t size, size_t count, void *opaque)
    {
        auto &self = *static_cast<Cursor *>(opaque);
        if (!size) return 0;
        size_t const items = (std::min)(count, (self.data.size()-self.offset)/size);
        if (items) std::memcpy(dst, self.data.data()+self.offset, size*items);
        self.offset += size*items;
        return items;
    }

    static int seek(void *opaque, ogg_int64_t offset, int whence)
    {
        auto &self = *static_cast<Cursor *>(opaque);
        if (whence != SEEK_SET && whence != SEEK_CUR && whence != SEEK_END) return -1;
        auto const origin = ogg_int64_t(whence==SEEK_END ? self.data.size() : whence==SEEK_CUR ? self.offset : 0);
        if (offset < -origin || offset > ogg_int64_t(self.data.size())-origin) return -1;
        self.offset = size_t(origin+offset);
        return 0;
    }

    static long tell(void *opaque) { return long(static_cast<Cursor *>(opaque)->offset); }
    static int close(void *opaque) { ++static_cast<Cursor *>(opaque)->closes; return 0; }
};

struct Decoder {
    Cursor cursor;
    OggVorbis_File file{};
    int status;

    explicit Decoder(Bytes const &bytes) : cursor{bytes}
    {
        status = ov_open_callbacks(&cursor, &file, nullptr, 0,
                                   {Cursor::read, Cursor::seek, Cursor::close, Cursor::tell});
    }

    ~Decoder()
    {
        if (status == 0)
        {
            ov_clear(&file);
            require(cursor.closes == 1, "callback ownership");
        }
    }
};

template<class T> void emit(std::ofstream &output, T value)
{
    output.write(reinterpret_cast<char const *>(&value), sizeof(value));
}

struct WriterApi {
    void (*init)(oggpack_buffer *);
    int (*check)(oggpack_buffer *);
    void (*write)(oggpack_buffer *,unsigned long,int);
    void (*align)(oggpack_buffer *);
    void (*copy)(oggpack_buffer *,void *,long);
    void (*truncate)(oggpack_buffer *,long);
    void (*reset)(oggpack_buffer *);
    void (*clear)(oggpack_buffer *);
};

void bitWriterScenario(WriterApi const &api, bool msb, std::ofstream &output)
{
    oggpack_buffer writer{};
    api.init(&writer);
    require(api.check(&writer) == 0, "bit writer initialized");
    Bytes bits, source(1300);
    unsigned seed = 2916;
    for (auto &byte : source)
    {
        seed = seed*1664525u+1013904223u;
        byte = static_cast<unsigned char>(seed >> 24);
    }

    auto const write = [&](unsigned long value, int width) {
        api.write(&writer, value, width);
        for (int i=0; i<width; ++i)
            bits.push_back(static_cast<unsigned char>((value >> (msb ? width-1-i : i)) & 1));
    };
    auto const copy = [&](int count) {
        api.copy(&writer, source.data(), count);
        for (int i=0; i<count; ++i)
            bits.push_back((source[i/8] >> (msb ? 7-i%8 : i%8)) & 1);
    };
    auto const verify = [&] {
        require(oggpack_bits(&writer) == long(bits.size()) && writer.ptr == writer.buffer+writer.endbyte,
                "bit writer cursor");
        Bytes expected((bits.size()+7)/8);
        for (size_t i=0; i<bits.size(); ++i)
            expected[i/8] |= bits[i] << (msb ? 7-i%8 : i%8);
        require(oggpack_bytes(&writer) == long(expected.size()) &&
                std::memcmp(writer.buffer, expected.data(), expected.size()) == 0, "scalar bit order and padding");
        output.write(reinterpret_cast<char const *>(expected.data()), expected.size());
    };

    copy(9013); // Aligned growth with a partial final byte.
    verify();
    api.truncate(&writer, 7);
    bits.resize(7);
    copy(10007); // Unaligned copy after truncation.
    verify();
    api.reset(&writer);
    bits.clear();
    for (int i=0; i<768; ++i)
    {
        seed=seed*1664525u+1013904223u;
        write(seed, 1+i%32);
    }
    api.align(&writer);
    bits.resize((bits.size()+7)&~size_t(7), 0);
    verify();
    api.write(&writer, 0, 33);
    require(api.check(&writer) == -1 && !writer.buffer, "reject invalid write width");

    api.init(&writer);
    failFramingAllocation = true;
    api.copy(&writer, source.data(), 10000);
    require(api.check(&writer) == -1 && !writer.buffer && !writer.storage, "writer growth failure cleanup");
    api.clear(&writer);
}

void compareBitWriters(std::ofstream &output)
{
    bitWriterScenario({oggpack_writeinit, oggpack_writecheck, oggpack_write, oggpack_writealign,
                       oggpack_writecopy, oggpack_writetrunc, oggpack_reset, oggpack_writeclear}, false, output);
    bitWriterScenario({oggpackB_writeinit, oggpackB_writecheck, oggpackB_write, oggpackB_writealign,
                       oggpackB_writecopy, oggpackB_writetrunc, oggpackB_reset, oggpackB_writeclear}, true, output);
}

struct SynthesisState {
    static constexpr float guard = -381.25f;
    codec_setup_info setup{};
    private_state backend{};
    vorbis_info info{};
    vorbis_dsp_state dsp{};
    float ring[2][514]{};
    float input[2][512]{};
    float *ringPointers[2] = {ring[0]+1, ring[1]+1};
    float *inputPointers[2] = {input[0], input[1]};
    float *returned[2]{};

    SynthesisState(int halfRate, int channels)
    {
        setup.blocksizes[0] = 128;
        setup.blocksizes[1] = 512;
        setup.halfrate_flag = halfRate;
        backend.window[0] = 1;
        backend.window[1] = 3;
        info.channels = channels;
        info.codec_setup = &setup;
        dsp.vi = &info;
        dsp.backend_state = &backend;
        dsp.pcm = ringPointers;
        dsp.pcmret = returned;
        dsp.pcm_storage = int(setup.blocksizes[1] >> halfRate);
        for (auto &channel : ring)
            channel[0] = channel[dsp.pcm_storage+1] = guard;
        require(vorbis_synthesis_restart(&dsp) == 0, "synthetic synthesis restart");
    }

    void emitPcm(std::ofstream &output, float **pcm, int count)
    {
        emit(output, count);
        emit(output, dsp.granulepos);
        emit(output, backend.sample_count);
        for (int channel=0; channel<info.channels; ++channel)
        {
            require(ring[channel][0] == guard && ring[channel][dsp.pcm_storage+1] == guard,
                    "synthesis ring guards");
            if (count)
            {
                require(pcm && pcm[channel] >= ringPointers[channel] &&
                        pcm[channel] - ringPointers[channel] + count <= dsp.pcm_storage,
                        "synthesis PCM bounds");
                output.write(reinterpret_cast<char const *>(pcm[channel]), count*sizeof(float));
            }
        }
    }

    void block(std::ofstream &output, int frame, int large, bool last)
    {
        bool const trackOnly = frame == 4;
        vorbis_block next{};
        next.pcm = trackOnly ? nullptr : inputPointers;
        next.W = large;
        next.sequence = frame + (frame>=7);
        next.granulepos = frame==0 ? 0 : frame==7 ? 303 : -1;
        next.eofflag = last;
        if (last)
            next.granulepos = dsp.granulepos + setup.blocksizes[dsp.W]/4 + setup.blocksizes[large]/4 - 13;
        next.glue_bits = frame+1;
        next.floor_bits = frame+7;
        int const width = int(setup.blocksizes[large] >> setup.halfrate_flag);
        unsigned seed = 209u + 429u*frame + 883u*info.channels;
        for (int channel=0; channel<info.channels; ++channel)
            for (int i=0; i<width; ++i)
            {
                seed = 1664525u*seed + 1013904223u;
                input[channel][i] = (int(seed>>16)-32768)*(1.f/32768.f);
            }

        require(vorbis_synthesis_blockin(&dsp, &next) == 0, "synthetic block input");
        float **pcm = nullptr;
        int const n = vorbis_synthesis_pcmout(&dsp, &pcm);
        if (n)
            require(vorbis_synthesis_blockin(&dsp, &next) == OV_EINVAL, "buffered synthesis rejects next block");
        if (frame == 0 || trackOnly)
            require(n == 0, "track-only and initial blocks emit no PCM");
        emitPcm(output, pcm, n);
        require(vorbis_synthesis_read(&dsp,n) == 0, "consume synthesized samples");
    }

    void lap(std::ofstream &output)
    {
        float **pcm = nullptr;
        int const count = vorbis_synthesis_lapout(&dsp, &pcm);
        require(count > 0, "lap-out supplies the trailing samples");
        emitPcm(output, pcm, count);
    }
};

void synthesisScenario(std::ofstream &output)
{
    SynthesisState full(0, 1), half(1, 2);
    require(vorbis_synthesis_blockin(&full.dsp, nullptr) == OV_EINVAL, "null synthesis block");
    constexpr int order[] = {0,0,1,1,0,1,0,0,1,1,0,1};
    for (int i=0; i<12; ++i)
    {
        full.block(output, i, order[i], i==11);
        if (i<10) half.block(output, i, 1-order[i], i==9);
    }
    require(full.dsp.eofflag && half.dsp.eofflag, "synthesis end flags");
    full.lap(output);
    half.lap(output);
}

void framingScenario(std::ofstream &output)
{
    constexpr int serial = 2907;
    Bytes payload(270337);
    for (size_t i=0; i<payload.size(); ++i)
        payload[i] = static_cast<unsigned char>(i*63u + (i>>8));
    Bytes bytes{0,1,2,3,4,5,6};
    ogg_stream_state encoder{};
    require(ogg_stream_init(&encoder, serial) == 0, "framing encoder init");
    ogg_iovec_t slices[] = {{payload.data(), 120000}, {payload.data()+120000, payload.size()-120000}};
    require(ogg_stream_iovecin(&encoder, slices, 2, 0, 0) == 0, "segmented packet submission");
    ogg_packet end{payload.data(), 0, 0, 1, 42, 1};
    require(ogg_stream_packetin(&encoder, &end) == 0, "empty final packet");

    int pages = 0;
    ogg_page page{};
    while (ogg_stream_pageout_fill(&encoder, &page, 4096) > 0)
    {
        bytes.insert(bytes.end(), page.header, page.header+page.header_len);
        bytes.insert(bytes.end(), page.body, page.body+page.body_len);
        ++pages;
    }
    appendPages(encoder, bytes);
    require(pages >= 5 && bytes.size() < 300000, "bounded multi-page packet");
    require(ogg_stream_clear(&encoder) == 0, "framing encoder clear");

    ogg_sync_state sync{};
    ogg_stream_state decoder{};
    require(ogg_sync_init(&sync) == 0 && ogg_stream_init(&decoder, serial) == 0, "framing decoder init");
    int separators = 0, packets = 0;
    for (size_t pos=0; pos<bytes.size();)
    {
        size_t const count = (std::min)(size_t(4093), bytes.size()-pos);
        auto *const dst = ogg_sync_buffer(&sync, long(count));
        require(dst != nullptr, "sync input capacity");
        std::memcpy(dst, bytes.data()+pos, count);
        require(ogg_sync_wrote(&sync, long(count)) == 0, "sync input written");
        pos += count;
        for (int pageStatus; (pageStatus=ogg_sync_pageout(&sync, &page)) != 0;)
        {
            if (pageStatus == -1)
            {
                ++separators;
                continue;
            }
            require(ogg_stream_pagein(&decoder, &page) == 0, "logical page input");
            ogg_packet peek{}, packet{};
            for (int packetStatus; (packetStatus=ogg_stream_packetpeek(&decoder, &peek)) != 0;)
            {
                require(packetStatus == 1 && ogg_stream_packetout(&decoder, &packet) == 1 &&
                        packet.packetno == peek.packetno && packet.bytes == peek.bytes, "packet peek and output");
                if (packets == 0)
                    require(packet.bytes == long(payload.size()) &&
                            std::memcmp(packet.packet, payload.data(), payload.size()) == 0, "continued payload bytes");
                else
                    require(packets == 1 && packet.bytes == 0 && packet.e_o_s && packet.granulepos == 42,
                            "final packet values");
                ++packets;
            }
        }
    }
    require(separators == 1 && packets == 2, "sync recovery and packet count");
    emit(output, pages);
    emit(output, separators);
    emit(output, packets);
    output.write(reinterpret_cast<char const *>(bytes.data()), bytes.size());
    require(ogg_stream_reset_serialno(&decoder, serial+1) == 0 && decoder.serialno == serial+1 &&
            ogg_stream_clear(&decoder) == 0 && ogg_sync_clear(&sync) == 0, "framing reset and clear");

    failFramingAllocation = true;
    require(ogg_stream_init(&encoder, serial) == -1 && !encoder.body_data && !encoder.lacing_vals &&
            !encoder.granule_vals, "stream allocation failure cleanup");
    require(ogg_sync_init(&sync) == 0 && ogg_sync_buffer(&sync, 5) != nullptr, "sync allocation");
    failFramingAllocation = true;
    require(!ogg_sync_buffer(&sync, 8192) && !sync.data && sync.storage == 0, "sync resize failure cleanup");
}

void codebookErrors(std::ofstream &output)
{
    char lengths[][3] = {{1, 1, 1}, {3, 3, 3}};
    for (auto &words : lengths)
    {
        static_codebook config{1, 3, words};
        codebook decode{};
        int const result = vorbis_book_init_decode(&decode, &config);
        require(result == -1 && !decode.codelist && !decode.dec_firsttable, "reject incomplete or overfull code tree");
        emit(output, result);
    }
}


void staticbookScenario(std::ofstream &output)
{
    int cases=0;
    for (long entries : {4L, 8L, 16L, 32L, 64L})
    for (long dim : {1L, 2L, 3L})
    for (int kind=0;kind<3;++kind)
    for (int map=0;map<3;++map)
    for (int quantBits : {1,4,16})
    {
        std::vector<char> lengths(entries);
        for (int i=0;i<entries;++i)
            lengths[i]=kind==0?char(6+i/(entries/4)):kind==1?char(6+(i%3)):
                       (i%7==0?char(0):char(6+(i%3)));
        static_codebook config{};
        config.entries=entries;config.dim=dim;config.lengthlist=lengths.data();
        config.maptype=map;config.q_min=0x40900000L;config.q_delta=0x40800000L;
        config.q_quant=quantBits;config.q_sequencep=cases&1;
        std::vector<long> values(entries*dim);
        for (int i=0;i<entries*dim;++i) values[i]=(i*13+cases)&((1u<<quantBits)-1);
        config.quantlist=values.data();
        oggpack_buffer writer{};
        oggpack_writeinit(&writer);
        // Include a variable bit offset and a sentinel after the book.
        int const offset=cases%8;
        oggpack_write(&writer,0,offset);
        require(vorbis_staticbook_pack(&config,&writer)==0,"pack staticbook");
        long const bits=oggpack_bits(&writer);
        oggpack_write(&writer,0x15,5);
        oggpack_write(&writer,0,16);
        long const bytes=oggpack_bytes(&writer);
        emit(output,bits);
        output.write(reinterpret_cast<char const*>(oggpack_get_buffer(&writer)),bytes);
        for(long cap : {bytes,bits/8-1,bits/16,1L})
        {
            oggpack_buffer reader{};
            oggpack_readinit(&reader,oggpack_get_buffer(&writer),cap);
            oggpack_adv(&reader,offset);
            static_codebook *book=vorbis_staticbook_unpack(&reader);
            emit(output,int(book!=nullptr));emit(output,oggpack_bits(&reader));
            if(book)
            {
                emit(output,book->dim);emit(output,book->entries);emit(output,book->maptype);
                emit(output,book->q_min);emit(output,book->q_delta);emit(output,book->q_quant);
                emit(output,book->q_sequencep);
                output.write(book->lengthlist,book->entries);
                int const count=book->maptype==1?_book_maptype1_quantvals(book):
                    book->maptype==2?book->entries*book->dim:0;
                if(count) output.write(reinterpret_cast<char const*>(book->quantlist),count*sizeof(long));
                if(cap==bytes)
                {
                    require(book->entries==entries && book->dim==dim && book->maptype==map &&
                        !std::memcmp(book->lengthlist,lengths.data(),entries),"complete book contents");
                    require(oggpack_bits(&reader)==bits && oggpack_read(&reader,5)==0x15,"cursor exact");
                    if(count) require(!std::memcmp(book->quantlist,values.data(),count*sizeof(long)),"quantized values");
                }
                vorbis_staticbook_destroy(book);
            }
            else if(cap==bytes) { std::fprintf(stderr,"case=%d entries=%ld dim=%ld kind=%d map=%d quant=%d offset=%d bits=%ld bytes=%ld\n",cases,entries,dim,kind,map,quantBits,offset,bits,bytes); require(false,"valid book accepted"); }
        }
        oggpack_writeclear(&writer);
        ++cases;
    }
    require(cases==405,"staticbook cases");
}

long decodeBlock(Decoder &decoder, std::ofstream &output, int cap, bool &nonzero)
{
    float **pcm = nullptr;
    int section = -1;
    auto const decoded = ov_read_float(&decoder.file, &pcm, cap, &section);
    emit(output, decoded);
    emit(output, section);
    emit(output, ov_pcm_tell(&decoder.file));
    if (decoded > 0)
    {
        require(decoded <= cap && pcm != nullptr, "decoded block bounds");
        for (int i=0; i<decoded; ++i)
            nonzero |= pcm[0][i] != 0.f;
        output.write(reinterpret_cast<char const *>(pcm[0]), decoded*sizeof(float));
    }
    return decoded;
}

void compareScenario(Bytes const &a, Bytes const &b, std::ofstream &output)
{
    Decoder left(a), right(b);
    require(left.status == 0 && right.status == 0, "open intact streams");
    auto const nleft = ov_pcm_total(&left.file, -1), nright = ov_pcm_total(&right.file, -1);
    require(nleft > 2000 && nright > 2000, "positive stream duration");
    emit(output, nleft);
    emit(output, nright);
    bool moreLeft = true, moreRight = true, nonzeroLeft = false, nonzeroRight = false;
    long countLeft = 0, countRight = 0;
    for (int i=0; i<1024 && (moreLeft || moreRight); ++i)
    {
        if (moreLeft)
        {
            auto const result = decodeBlock(left, output, 31, nonzeroLeft);
            require(result >= 0, "left decode status");
            moreLeft = result > 0;
            countLeft += result;
        }
        if (moreRight)
        {
            auto const result = decodeBlock(right, output, 47, nonzeroRight);
            require(result >= 0, "right decode status");
            moreRight = result > 0;
            countRight += result;
        }
    }
    require(countLeft == nleft && countRight == nright && nonzeroLeft && nonzeroRight, "complete nonzero PCM");
    for (auto position : {ogg_int64_t(0), ogg_int64_t(71), nleft/2, nleft-19})
    {
        auto const code = ov_pcm_seek(&left.file, position);
        require(code == 0 && ov_pcm_tell(&left.file) == position, "left seek position");
        require(ov_pcm_seek(&right.file, position/2) == 0, "right seek position");
        require(decodeBlock(left, output, 59, nonzeroLeft) > 0, "left seek PCM");
        require(decodeBlock(right, output, 37, nonzeroRight) > 0, "right seek PCM");
    }
    auto const invalid = ov_pcm_seek(&left.file, nleft + 1);
    require(invalid < 0, "out-of-range seek");
    emit(output, invalid);

    Bytes header(a.begin(), a.begin()+22);
    Decoder truncatedHeader(header);
    require(truncatedHeader.status < 0, "truncated header rejected");
    emit(output, truncatedHeader.status);

    Bytes tail(b.begin(), b.end()-23);
    Decoder truncatedTail(tail);
    emit(output, truncatedTail.status);
    if (truncatedTail.status == 0)
    {
        long total = 0;
        for (int i=0; i<1024; ++i)
        {
            auto const result = decodeBlock(truncatedTail, output, 47, nonzeroRight);
            if (result <= 0) break;
            total += result;
        }
        require(total < countRight, "truncated tail shortened PCM");
        emit(output, total);
    }
}

Bytes readBytes(char const *path)
{
    std::ifstream input(path, std::ios::binary);
    require(bool(input), "read fixture");
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void writeBytes(char const *path, Bytes const &bytes)
{
    std::ofstream output(path, std::ios::binary);
    output.write(reinterpret_cast<char const *>(bytes.data()), bytes.size());
    require(bool(output), "write fixture");
}

void psychoacousticScenario(std::ostream &out)
{
    vorbis_info_psy_global global{};
    global.eighth_octave_lines = 8;
    vorbis_info_psy settings[2]{};
    vorbis_look_psy look[2]{};
    for (int context = 0; context < 2; ++context)
    {
        auto &v = settings[context];
        v.noisewindowlo = 0.5f;
        v.noisewindowhi = 0.8f;
        v.noisewindowlomin = 3;
        v.noisewindowhimin = 3;
        v.noisewindowfixed = context ? 15 : -1;
        v.ath_adjatt = -18.f;
        v.ath_maxatt = -96.f;
        v.max_curve_dB = 90.f;
        v.tone_abs_limit = -12.f;
        v.noisemaxsupp = -8.f;
        v.tone_centerboost = context ? -2.f : 4.f;
        v.tone_decay = context ? 0.22f : -0.35f;
        for (int band = 0; band < P_BANDS; ++band)
        {
            v.toneatt[band] = (band % 5) * 1.25f;
            for (int curve = 0; curve < P_NOISECURVES; ++curve)
                v.noiseoff[curve][band] = -curve * 3.f + band * 0.25f;
        }
        for (int i = 0; i < NOISE_COMPAND_LEVELS; ++i)
            v.noisecompand[i] = (i % 7) * 0.65f - 3.f;
        int const before = mallocCalls;
        _vp_psy_init(&look[context], &v, &global, context ? 1024 : 128, context ? 48000 : 22050);
        int const expected = 3 + 1 + P_BANDS * (1 + P_LEVELS) + 1 + P_NOISECURVES;
        require(mallocCalls - before == expected, "all psychoacoustic allocations use the client allocator");
    }

    require(look[0].tonecurves != look[1].tonecurves, "independent tone-curve contexts");
    for (auto &p : look)
        for (int band = 0; band < P_BANDS; ++band)
            for (int level = 0; level < P_LEVELS; ++level)
            {
                auto const *curve = p.tonecurves[band][level];
                if (level) require(curve != p.tonecurves[band][level - 1], "independent tone-curve levels");
                out.write(reinterpret_cast<char const *>(curve), (EHMER_MAX + 2) * sizeof(float));
            }

    for (int frame = 0; frame < 12; ++frame)
        for (auto &p : look)
        {
            std::vector<float> logmdct(p.n), fft(p.n), noise(p.n), tone(p.n), mask(p.n), mdct(p.n);
            for (int i = 0; i < p.n; ++i)
            {
                logmdct[i] = -125.f + ((i * 37 + frame * 7) % 181) * 0.625f;
                fft[i] = i % 13 == frame ? -10.f : logmdct[i] - 13.f;
                mdct[i] = (i % 11 - 5) * 0.125f;
            }
            _vp_noisemask(&p, logmdct.data(), noise.data());
            _vp_tonemask(&p, fft.data(), tone.data(), -2.f, frame % 2 ? -20.f : -105.f);
            _vp_offset_and_mix(&p, noise.data(), tone.data(), frame % P_NOISECURVES,
                               mask.data(), mdct.data(), logmdct.data());
            for (auto *values : {&noise, &tone, &mask, &mdct})
            {
                require(std::all_of(values->begin(), values->end(), [](float v) { return std::isfinite(v); }), "finite psychoacoustic trace");
                out.write(reinterpret_cast<char const *>(values->data()), values->size() * sizeof(float));
            }
        }
    for (auto &p : look) _vp_psy_clear(&p);
}

void linearPredictionScenario(std::ostream &out)
{
    uint32_t rng = 0x976ab541;
    for (int n : {64, 257, 1024})
        for (int order : {3, 8, 16, 32})
            for (int style = 0; style < 4; ++style)
            {
                std::vector<float> data(n), lpc(order), lsp(order, -1.f), output(n + order);
                float prev = 0.f;
                for (int i = 0; i < n; ++i)
                {
                    rng = rng * 1664525u + 1013904223u;
                    float const sample = (int(rng >> 16) - 32768) / 32768.f;
                    prev = sample + prev * (style == 1 ? 0.65f : 0.125f);
                    data[i] = style == 0 ? 0.f : style == 3 ? prev * 0.001f : prev;
                }
                float const error = vorbis_lpc_from_data(data.data(), lpc.data(), n, order);
                int const status = style == 0 ? -2 : vorbis_lpc_to_lsp(lpc.data(), lsp.data(), order);
                require(status == 0 || style == 0, "stable LPC converts to LSP");
                auto write = [&](std::vector<float> const &v) {
                    require(std::all_of(v.begin(), v.end(), [](float f) { return std::isfinite(f); }), "finite linear prediction trace");
                    out.write(reinterpret_cast<char const *>(v.data()), v.size() * sizeof(float));
                };
                out.write(reinterpret_cast<char const *>(&error), sizeof(error));
                out.write(reinterpret_cast<char const *>(&status), sizeof(status));
                write(lpc);
                write(lsp);
                vorbis_lpc_predict(lpc.data(), nullptr, order, output.data(), n);
                write(output);
                std::copy(data.end() - order, data.end(), output.begin());
                // The client can use one buffer for both the seed and output.
                vorbis_lpc_predict(lpc.data(), output.data(), order, output.data() + order - 1, n);
                write(output);
            }
}
}

// Build valid floor post trees in breadth-first order, including the 65-post limit.
static void floorScenario(std::ostream &out)
{
    for (int intervals = 1; intervals <= 64; intervals *= 2)
    {
        vorbis_info_floor1 info{};
        vorbis_look_floor1 look{};
        look.vi = &info;
        look.posts = intervals + 1;
        look.n = info.postlist[1] = 256;
        look.reverse_index[1] = intervals;
        for (int i = 0; i <= intervals; ++i)
            look.sorted_index[i] = 256 * i / intervals;
        int next = 2;
        for (int step = 128; step; step /= 2)
            for (int x = step; x < 256 && next < look.posts; x += 2 * step, ++next)
            {
                info.postlist[next] = x;
                look.reverse_index[next] = x * intervals / 256;
                for (int j = 0; j < next; ++j)
                {
                    if (info.postlist[j] == x - step) look.loneighbor[next - 2] = j;
                    if (info.postlist[j] == x + step) look.hineighbor[next - 2] = j;
                }
            }

        for (int k = 0; k < 128; ++k)
        {
            vorbis_block block{};
            float mask[256], mdct[256];
            info.maxover = 1 + k % 32;
            info.maxunder = 2 + k % 17;
            info.maxerr = k * 3;
            info.twofitweight = k % 11;
            info.twofitatten = k % 8;
            for (int i = 0; i < 256; ++i)
            {
                mask[i] = k == 0 ? -160.f : -float((i * k + i / 7) % 140);
                mdct[i] = mask[i] + float((i + k) % 13 - 6);
            }
            auto record = [&](int *values) {
                int count = values ? look.posts : 0;
                out.write(reinterpret_cast<char *>(&count), sizeof(count));
                out.write(reinterpret_cast<char *>(&block.localtop), sizeof(block.localtop));
                if (values) out.write(reinterpret_cast<char *>(values), count * sizeof(int));
            };
            int *fit = floor1_fit(&block, &look, mdct, mask);
            require((fit != nullptr) == (k != 0), "floor silence and activity");
            record(fit);
            int other[VIF_POSIT + 2];
            for (int i = 0; i < look.posts; ++i)
                other[i] = ((k + i * 23) & 1023) | ((i & 1) << 15);
            for (int delta : {0, 1, 32768, 65535, 65536})
                record(floor1_interpolate_fit(&block, &look, fit, other, delta));
            record(floor1_interpolate_fit(&block, &look, other, nullptr, 0));
            vorbis_block_clear(&block);
        }
    }
}

int main(int argc, char **argv)
{
    if (argc == 3 && std::strcmp(argv[1], "floor") == 0)
    {
        std::ofstream trace(argv[2], std::ios::binary);
        floorScenario(trace);
        require(bool(trace), "floor trace");
        return 0;
    }
    if (argc == 3 && std::strcmp(argv[1], "lpc") == 0)
    {
        std::ofstream output(argv[2], std::ios::binary);
        linearPredictionScenario(output);
        require(bool(output), "write linear prediction trace");
        return 0;
    }
    if (argc == 3 && std::strcmp(argv[1], "psy") == 0)
    {
        std::ofstream output(argv[2], std::ios::binary);
        psychoacousticScenario(output);
        require(bool(output), "write psychoacoustic trace");
        return 0;
    }
    if (argc == 4 && std::strcmp(argv[1], "encode") == 0)
    {
        writeBytes(argv[2], encode(false));
        writeBytes(argv[3], encode(true));
        return 0;
    }
    if (argc == 3 && std::strcmp(argv[1], "comments") == 0)
    {
        std::ofstream trace(argv[2], std::ios::binary);
        commentScenario(trace);
        require(bool(trace),"comment trace");
        return 0;
    }
    if (argc == 3 && std::strcmp(argv[1], "book") == 0)
    {
        std::ofstream trace(argv[2], std::ios::binary);
        staticbookScenario(trace);
        require(bool(trace), "staticbook trace");
        return 0;
    }
    require(argc == 5 && std::strcmp(argv[1], "decode") == 0, "fixture mode");
    std::ofstream output(argv[4], std::ios::binary);
    synthesisScenario(output);
    compareBitWriters(output);
    framingScenario(output);
    codebookErrors(output);
    compareScenario(readBytes(argv[2]), readBytes(argv[3]), output);
    require(bool(output), "write PCM and seek trace");
}
