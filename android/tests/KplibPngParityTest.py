"""End-to-end parity for KPLIB PNG and DEFLATE table kernels.

Only synthetic, padded test data; legacy PNG accepts an externally supplied
length but does not enforce arbitrary truncation bounds. Invalid headers and
stored-block length mismatches are exercised without undefined memory reads.
"""
import binascii
from hashlib import sha256
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

root = Path(__file__).resolve().parents[2]
baseline = subprocess.check_output(
    ['git','show','e41a722b6:source/build/src/kplib.cpp'],cwd=root).decode('utf-8')
current = (root/'source/build/src/kplib.cpp').read_text(encoding='utf-8')
start = baseline.index('static void qhufgencode(')
end = baseline.index('static int32_t kpngrend(',start)
# Only math adapters may replace these two bounded regions. Every real
# decoder, compressed-byte cursor, ZIP/VFS and metadata statement is pinned.
branch = '''#if defined(__ANDROID__)
#include "android_kplib_huffman_client.inc"
#include "android_kplib_png_client.inc"
#else
'''
# JPEG now has its own pinned pipeline parity oracle. Do not invalidate
# this PNG/ZIP oracle when independent JPEG kernels are refactored.
def without_jpeg(text):
    a=text.index('//============================ KPEGILIB begins')
    b=text.index('//==============================  KPEGILIB ends',a)
    return text[:a]+text[b:]
expected=baseline[:start]+branch+baseline[start:end]+'#endif\n\n'+baseline[end:]
# Keep the original full-block oracle under the Android alternatives.
import re
metadata_legacy, metadata_blocks = re.subn(r'#if defined\(__ANDROID__\) // shared PNG (?:metadata|preset)\n[^#]+#else\n(.*?)\n#endif',r'\1',current,flags=re.S)
assert metadata_blocks == 2
legacy_current, blocks = re.subn(r'#if defined\(__ANDROID__\) // shared DEFLATE block tables\n[^#]+#else\n(.*?)\n#endif',
                             r'\1', metadata_legacy, flags=re.S)
assert blocks == 2
legacy_current, dim_blocks = re.subn(
    r'#if defined\(__ANDROID__\)\n#include "android_kplib_dim_client.inc"\n#else\n(.*?)\n#endif\n\n(?=int32_t kprender\()', r'\1\n', legacy_current, flags=re.S)
assert dim_blocks == 1
assert without_jpeg(legacy_current)==without_jpeg(expected)
assert sha256(baseline[start:baseline.index('static int32_t initpass(',start)].encode()).hexdigest() == '835e34d037bc3a9297a0a834ee5d58c1c35f655a9e2fec56558d2b1fc015c9bd'

def png_fixture(source):
    a = source.index('static intptr_t kp_frameplace;')
    b = source.index('//============================= KPNGILIB ends',a)
    # Preserve the actual ZIP and PNG bit refill paths. The fixture supplies
    # the usual FILE-backed VFS and initializes the synthetic member metadata.
    text = source[a:b]
    first = source.index('static char *gzbufptr;')
    last = source.index('//====================== ZIP decompression code ends',first)
    return text + source[first:last]


def chunk(name, payload):
    return struct.pack('>I',len(payload))+name+payload+struct.pack('>I',binascii.crc32(name+payload)&0xffffffff)

def paeth(a,b,c):
    p=a+b-c; distances=[abs(p-a),abs(p-b),abs(p-c)]
    return (a,b,c)[distances.index(min(distances))]

def scanlines(w,h,ctype,depth,interlace,filters,seed):
    components={0:1,2:3,3:1,4:2,6:4}[ctype]
    passes=[(0,0,8,8),(4,0,8,8),(0,4,4,8),(2,0,4,4),(0,2,2,4),(1,0,2,2),(0,1,1,2)] if interlace else [(0,0,1,1)]
    maxval=(1<<depth)-1
    out=bytearray()
    for x0,y0,dx,dy in passes:
        if x0>=w or y0>=h:continue
        previous=None
        for row,y in enumerate(range(y0,h,dy)):
            pixels=[((x//4+y//3+ch*11+seed)^(y//7))&maxval for x in range(x0,w,dx) for ch in range(components)]
            if depth<8:
                raw=bytearray((len(pixels)*depth+7)//8)
                for i,v in enumerate(pixels): raw[i*depth//8] |= v << (8-depth-(i*depth)%8)
            else: raw=bytearray(pixels)
            if previous is None: previous=bytearray(len(raw))
            filt=filters[row%len(filters)]
            out.append(filt)
            bpp=max(1,(components*depth+7)//8)
            for i,v in enumerate(raw):
                a=raw[i-bpp] if i>=bpp else 0;b=previous[i];c=previous[i-bpp] if i>=bpp else 0
                predictor=(0,a,b,(a+b)//2,paeth(a,b,c))[filt]
                out.append((v-predictor)&255)
            previous=raw
    return bytes(out)

def compress(data, mode):
    obj=zlib.compressobj(0 if mode==0 else 6,zlib.DEFLATED,zlib.MAX_WBITS,8,zlib.Z_FIXED if mode==1 else zlib.Z_DEFAULT_STRATEGY)
    return obj.compress(data)+obj.flush()

def png(w,h,ctype,depth,interlace,z,split,meta,header_values=None):
    header=struct.pack('>IIBBBBB',w,h,depth,ctype,0,0,int(interlace)) if header_values is None else header_values
    body=chunk(b'IHDR',header)
    if ctype==3:
        colors=1<<depth
        body+=chunk(b'PLTE',bytes((i*31+j*67)&255 for i in range(colors) for j in range(3)))
        if meta: body+=chunk(b'tRNS',bytes((i*97)&255 for i in range(colors)))+chunk(b'bKGD',b'\0')
    if ctype==2 and meta:
        body+=chunk(b'tRNS',struct.pack('>HHH',0,11,22))+chunk(b'bKGD',struct.pack('>HHH',22,33,44))
    if ctype in (0,4) and meta:
        if ctype==0: body+=chunk(b'tRNS',struct.pack('>H',0))
        body+=chunk(b'bKGD',struct.pack('>H',1))
    cuts=[0,len(z)] if not split or len(z)<30 else [0,len(z)//3,2*len(z)//3,len(z)]
    body+=b''.join(chunk(b'IDAT',z[a:b]) for a,b in zip(cuts,cuts[1:]))
    return b'\x89PNG\r\n\x1a\n'+body+chunk(b'IEND',b'')

def cases(work):
    count=0;modes={0:0,1:0,2:0}
    manifest=[]
    def save(data,w,h,declared=None):
        nonlocal count
        name=f'case-{count:04}.png'
        # KPLIB's old bit-reader prefetches bytes; padding does not alter the
        # declared length and keeps the fixture deterministic.
        (work/name).write_bytes(data+b'\0'*64)
        manifest.append(f'{name} {w} {h} {len(data) if declared is None else declared}')
        count+=1
    for ctype,depth in [(0,1),(0,2),(0,4),(0,8),(3,1),(3,2),(3,4),(3,8),(2,8),(4,8),(6,8)]:
        for interlace in (False,True):
            for filters in [(0,),(1,),(2,),(3,),(4,),(0,1,2,3,4)]:
                for mode in (0,1,2):
                    w,h=(31,23) if mode<2 else (127,83)
                    raw=scanlines(w,h,ctype,depth,interlace,filters,count%19)
                    z=compress(raw,mode)
                    if ((z[2]>>1)&3)!=mode and mode==2:
                        w,h=257,105
                        raw=scanlines(w,h,ctype,depth,interlace,filters,count%19)
                        z=compress(raw,mode)
                    actual=(z[2]>>1)&3
                    # An incompressible input may legally select another
                    # DEFLATE representation; record actual modes, not hints.
                    assert actual in modes
                    modes[actual]+=1
                    data=png(w,h,ctype,depth,interlace,z,count%2==0,count%3==0)
                    save(data,w+(count%5)-2,h+(count%7)-3)
    # Tiny Adam7 dimensions skip empty passes; one-pixel rows, clipping,
    # and explicitly padded length-zero legacy behavior.
    for w,h in ((1,1),(1,9),(7,1),(2,3),(3,2)):
        for ctype,depth in ((0,1),(2,8),(6,8)):
            for it in (False,True):
                z=compress(scanlines(w,h,ctype,depth,it,(0,1,2,3,4),1),1)
                save(png(w,h,ctype,depth,it,z,False,False),w+2,h+3,0 if count%5==0 else None)
    raw=scanlines(5,4,2,8,False,(0,),0);z=compress(raw,0)
    valid=png(5,4,2,8,False,z,False,False)
    save(b'notPNG!!'+valid[8:],6,5,2)
    for vals in ((0,4,8,2,0,0,0),(5,0,8,2,0,0,0),(5,4,3,2,0,0,0),
                 (5,4,8,1,0,0,0),(5,4,8,2,1,0,0),(5,4,8,2,0,1,0),(5,4,8,2,0,0,2),
                 (40000,4,8,6,0,0,0)):
        save(png(5,4,2,8,False,z,False,False,struct.pack('>IIBBBBB',*vals)),6,5)
    broken=bytearray(z);broken[5]^=1
    save(png(5,4,2,8,False,bytes(broken),False,False),6,5)
    # Raw DEFLATE members exercising input refill and 16/32 KiB output resume.
    import random
    rng=random.Random(842)
    payloads=[bytes(rng.randrange(256) for _ in range(180000)),
              bytes((i//17+i//113)%251 for i in range(220000)),
              (b'ABCDEF'+bytes(range(50)))*4000]
    for idx,data in enumerate(payloads):
        for mode in range(3):
            c=zlib.compressobj(0 if mode==0 else 6,zlib.DEFLATED,-15,8,zlib.Z_FIXED if mode==1 else zlib.Z_DEFAULT_STRATEGY)
            raw=c.compress(data)+c.flush()
            (work/f'zip-{idx}-{mode}.bin').write_bytes(raw)
            (work/f'zip-{idx}-{mode}.expected').write_bytes(data)
    assert all(n>50 for n in modes.values()), modes
    (work/'manifest.txt').write_text('\n'.join(manifest)+'\n',encoding='ascii')
    print('PNG first DEFLATE blocks: stored/fixed/dynamic',modes,'cases',count,flush=True)
    return count

with tempfile.TemporaryDirectory(prefix='kplib-png-302-') as temp:
    work=Path(temp);n=cases(work)
    # Direct legacy metadata oracle, extracted verbatim from baseline source.
    ma=baseline.index('    trnsrgb = 0; filter1st = -1; filterest = 0;')
    mb=baseline.index('    //Initialize this for the getbits() function',ma)
    sa=baseline.index('    switch (kcoltype)',baseline.index('    kp_yres = dayres;',mb))
    sb=baseline.index('    initpass();',sa)
    (work/'metadata_oracle.inc').write_text('static int32_t legacyReadMetadata(int32_t &leng) { int32_t i,j,k;\n'+baseline[ma:mb]+'return 0; }\nstatic int32_t legacyPresetMetadata() { int32_t i;\n'+baseline[sa:sb]+'return 0; }\n',encoding='utf-8')
    # Metadata-only images around the exact pitch/scratch-buffer limit. Never
    # feed these intentionally tiny IDAT payloads to the full raster decoder.
    boundaries=[]
    for ctype,depth,multiple in [(6,8,4),(2,8,3),(0,1,0),(3,4,0)]:
        limit=131071//multiple if multiple else 131071*(8//depth)
        for width in (limit-1,limit,limit+1):
            data=png(width,1,ctype,depth,False,compress(b'\0',0),False,False)
            name=f'meta-{len(boundaries)}.png';(work/name).write_bytes(data+b'\0'*64);boundaries.append(name)
    (work/'meta-only.txt').write_text('\n'.join(boundaries)+'\n',encoding='ascii')
    (work/'baseline_png.inc').write_text(png_fixture(baseline),encoding='utf-8')
    # Replace only the Android adapter condition in fixture, not real parser.
    (work/'candidate_png.inc').write_text(png_fixture(current).replace('#if defined(__ANDROID__) // shared PNG','#if 1 // PNG').replace('#if defined(__ANDROID__) // shared DEFLATE block tables','#if 1').replace('#if defined(__ANDROID__)\n#include "android_kplib_huffman_client.inc"','#if 1\n#include "android_kplib_huffman_client.inc"'),encoding='utf-8')
    fixture=root/'android/tests/CommonKplibPngParityTest.cpp'
    support=[str(root/'source/build/src'/name) for name in ('smmalloc.cpp','smmalloc_generic.cpp','smmalloc_tls.cpp','pragmas.cpp')]
    for mode in ('baseline','candidate'):
        cmd=['cl','/nologo','/O2','/EHsc','/std:c++17','/J','/DNOASM=1','/I'+str(root/'source/build/include'),'/I'+str(work)]
        if mode=='baseline':cmd+=['/DKPLIB_BASELINE=1']
        cmd+=[str(fixture)]+([str(root/'android/app/jni/core_kplib_png.cpp')] if mode=='candidate' else [])+support+['/Fe:'+str(work/(mode+'.exe'))]
        subprocess.run(cmd,cwd=work,check=True)
        subprocess.run([str(work/(mode+'.exe')),mode+'.bin'],cwd=work,check=True,timeout=120)
    a=(work/'baseline.bin').read_bytes();b=(work/'candidate.bin').read_bytes()
    assert a==b,'PNG or Huffman output/state mismatch'
    print('PASS exact PNG/ZIP pixels, member bytes, seek/read state and Huffman scratch on',n,'images, 12 ZIP members plus 192 Huffman codebooks',sha256(a).hexdigest())

    # Immediate predecessor (shared DEFLATE tables, unshared metadata).
    import os, statistics
    if os.environ.get('KPLIB_PNG_BENCHMARK')=='1':
        previous=subprocess.check_output(['git','show','08eaa23a1:source/build/src/kplib.cpp'],cwd=root).decode('utf-8')
        (work/'candidate_png.inc').write_text(png_fixture(previous).replace('#if defined(__ANDROID__) // shared DEFLATE block tables','#if 1').replace('#if defined(__ANDROID__)\n#include "android_kplib_huffman_client.inc"','#if 1\n#include "android_kplib_huffman_client.inc"'),encoding='utf-8')
        cmd=['cl','/nologo','/O2','/EHsc','/std:c++17','/J','/DNOASM=1','/DKPLIB_PREVIOUS_METADATA=1','/I'+str(root/'source/build/include'),'/I'+str(work),str(fixture),str(root/'android/app/jni/core_kplib_png.cpp')]+support+['/Fe:'+str(work/'previous.exe')]
        subprocess.run(cmd,cwd=work,check=True)
        subprocess.run([str(work/'previous.exe'),'previous.bin'],cwd=work,check=True,timeout=120)
        assert (work/'previous.bin').read_bytes()==b
        timings={'previous':[],'candidate':[]}
        for names in [('previous','candidate','previous'),('candidate','previous','candidate')]:
            for name in names:
                result=subprocess.check_output([str(work/(name+'.exe')),'--png-bench'],cwd=work,text=True,timeout=180)
                samples=[int(line.split()[1]) for line in result.splitlines() if line.startswith('PNG_BENCH_NS ')];timings[name].extend(samples);print(name,'median',statistics.median(samples))
        med={name:statistics.median(samples) for name,samples in timings.items()};print('PNG decode median ns (host only):',med,'ratio',med['candidate']/med['previous'])
