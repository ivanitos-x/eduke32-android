"""Pinned JPEG pipeline parity using only synthetic encoded JPEGs.

Decoder, progressive allocation, marker/bit cursor and custom raster callback
remain in the original client. Padded invalid marker cases test only existing
safe exits, not arbitrary truncated JPEG hardening.
"""
from hashlib import sha256
from pathlib import Path
import struct
import subprocess
import tempfile

root=Path(__file__).resolve().parents[2]
old=subprocess.check_output(['git','show','26ffc6a8e:source/build/src/kplib.cpp'],cwd=root).decode('utf-8')
cur=(root/'source/build/src/kplib.cpp').read_text(encoding='utf-8')
def span(s,a,b):
    i=s.index(a);return s[i:s.index(b,i)]
regions=[
 ('static void initkpeg()','#if defined(__ANDROID__)','#include "android_kplib_jpeg_tables_client.inc"\n','65ea97db1490f26feea62a3950fb4ba2b072675f379a7d44f1898e5cc408eb05'),
 ('static void yrbrend(','void (*kplib_yrbrend_func)','#include "android_kplib_jpeg_raster_client.inc"\n','a8cbb2c6c2e3300aeac26771b2370166d226f1dc485f43f2c811b58f6780e573'),
 ('                    v = 0; hufcnt[index] = 0;','\n\n                }\n                while (leng > 0);',
  '                    jpegBuildHuffman(index, kfileptr, leng);\n','b9f8942ec50679561e951bd4270b2c60dc362caff3cd95deaa4476fc4f4bbede'),
 ('                    for (z=0; z<64; z++)\n                    {\n                        v = (int32_t)(*kfileptr++);',
  '                    leng -= 64;','                    jpegPrepareQuant(index, prec, kfileptr);\n','6154e381f80b0e52df8f853124af3049a03f44a9cc0c0013bd75f195ceda8a30'),
]
expected=old
for begin,end,route,digest in regions:
    body=span(old,begin,end)
    assert sha256(body.encode()).hexdigest()==digest
    expected=expected.replace(body,'#if defined(__ANDROID__)\n'+route+'#else\n'+body+'\n#endif\n',1)
# PNG and ZIP have independent pinned oracles and may evolve separately.
# Keep every JPEG statement, plus its shared bit constants and metadata
# declarations, compared exactly to the original bounded transformation.
for begin,end in (
    ('static int32_t kpeginited = 0;','//==============================  KPEGILIB ends'),
    ('static CONSTEXPR const int32_t pow2mask[32] =','//Hack for peekbits'),
    ('static intptr_t kp_frameplace;','static CONSTEXPR const int32_t pow2mask[32] ='),
    ('static int8_t kcoltype, filtype, bitdepth;','//============================ KPNGILIB begins'),
):
    assert span(cur,begin,end)==span(expected,begin,end), 'JPEG marker/entropy/parser/resource code changed outside the four bounded regions'

def fixture(source,candidate):
    mask=span(source,'static CONSTEXPR const int32_t pow2mask[32] =','//Hack for peekbits')
    jpeg=span(source,'static int32_t kpeginited = 0;','//==============================  KPEGILIB ends')
    if candidate:jpeg=jpeg.replace('#if defined(__ANDROID__)','#if 1')
    return mask+jpeg

def marker(code,payload):
    return b'\xff'+bytes([code])+struct.pack('>H',len(payload)+2)+payload

def huffman(symbols, long_symbols, ident):
    lengths=[0]*16; lengths[2]=len(symbols);lengths[11]=len(long_symbols)
    assert len(symbols)<8
    values=list(symbols)+list(long_symbols)
    result={};code=0;i=0
    for n,count in enumerate(lengths,1):
        for _ in range(count):
            assert code<1<<n
            result[values[i]]=(code,n);i+=1;code+=1
        code<<=1
    return bytes([ident])+bytes(lengths)+bytes(values),result

def signed(v):
    bits=abs(v).bit_length()
    return (v if v>=0 else ((1<<bits)-1)+v,bits)
class Bits:
    def __init__(self):self.out=bytearray();self.acc=0;self.n=0
    def put(self,v,n):
        assert 0<=v<(1<<n)
        self.acc=(self.acc<<n)+v;self.n+=n
        while self.n>=8:
            self.n-=8;b=(self.acc>>self.n)&255;self.out.append(b)
            if b==255:self.out.append(0)
        self.acc &= (1<<self.n)-1
    def symbol(self,table,value):self.put(*table[value])
    def amplitude(self,v):self.put(*signed(v))
    def align(self):
        if self.n:self.put((1<<(8-self.n))-1,8-self.n)
    def rst(self,i):
        self.align();self.out.extend((255,0xd0+(i&7)))
    def finish(self):self.align();return bytes(self.out)
def ceil(a,b):return (a+b-1)//b

def jpeg(width,height,hs,vs,components,progressive,wide_q,restart,seed):
    assert components in (1,3)
    if components==1:hs=vs=1
    samp=[(hs,vs)]+[(1,1)]*(components-1)
    # Long codes force huffgetval fallback in addition to 10-bit quick LUT.
    d0,dc0=huffman((0,1,3,4,5,6),(2,7),0)
    a0,ac0=huffman((0,1,2,0x11,0x12,0xf0),(3,0x21),0x10)
    d1,dc1=huffman((0,2,3,4,5,6),(1,7),1)
    a1,ac1=huffman((0,1,3,0x11,0x12,0xf0),(2,0x21),0x11)
    tables=d0+a0+(d1+a1 if components>1 else b'')
    data=bytearray(b'\xff\xd8')
    data+=marker(0xe0,b'JFIF\0\x01\x01\x00\x00\x01\x00\x01\x00\x00')
    quant=[]
    for i in range(2 if components>1 else 1):
        values=[1+((j*3+i*7+seed)%7) for j in range(64)]
        quant.append(bytes([(0x10 if wide_q else 0)|i])+b''.join(struct.pack('>H',v) if wide_q else bytes([v]) for v in values))
    data+=marker(0xdb,b''.join(quant))
    sof=0xc2 if progressive else (0xc1 if wide_q else 0xc0)
    data+=marker(sof,struct.pack('>BHHB',8,height,width,components)+b''.join(bytes([i+1,(h<<4)|v,int(i>0)]) for i,(h,v) in enumerate(samp)))
    data+=marker(0xc4,tables)
    if restart:data+=marker(0xdd,struct.pack('>H',restart))
    mx,my=ceil(width,hs*8),ceil(height,vs*8)
    def coefficient(c,bx,by):return ((bx*3+by*5+c*7+seed)%21)-10
    def ac(bits,c,bx,by):
        table=ac1 if c else ac0
        v=1+((bx+by+c+seed)%6)
        if (bx+by+c)&1:v=-v
        category=abs(v).bit_length()
        bits.symbol(table,category);bits.amplitude(v)
        # A second nonzero coefficient with run one and short or long coding.
        u=1+((bx*3+by+seed)%2);u=-u if (bx&1) else u
        bits.symbol(table,0x10|abs(u).bit_length());bits.amplitude(u)
        bits.symbol(table,0)
    def dc(bits,c,bx,by,predictors):
        d=coefficient(c,bx,by)-predictors[c];predictors[c]+=d
        bits.symbol(dc1 if c else dc0,abs(d).bit_length());bits.amplitude(d)
    def scan(interleaved,cc,ss,se):
        if interleaved:
            groups=[[(c,x*samp[c][0]+ix,y*samp[c][1]+iy)
                for c in cc for iy in range(samp[c][1]) for ix in range(samp[c][0])]
                for y in range(my) for x in range(mx)]
        else:
            c=cc[0];h,v=samp[c]
            groups=[[(c,x,y)] for y in range(ceil(height*v,vs*8)) for x in range(ceil(width*h,hs*8))]
        data.extend(marker(0xda,bytes([len(cc)])+b''.join(bytes([c+1,0x11 if c else 0]) for c in cc)+bytes([ss,se,0])))
        bits=Bits();predictors=[0]*components;ri=0
        for idx,group in enumerate(groups):
            for c,bx,by in group:
                if ss==0:dc(bits,c,bx,by,predictors)
                if se>0:ac(bits,c,bx,by)
            if restart and (idx+1)%restart==0 and idx+1<len(groups):
                bits.rst(ri);ri+=1;predictors=[0]*components
        data.extend(bits.finish())
    if progressive:
        scan(True,list(range(components)),0,0)
        for c in range(components):scan(False,[c],1,63)
    else:scan(True,list(range(components)),0,63)
    data+=b'\xff\xd9'
    return bytes(data)

def cases(work):
    manifest=[];count=0
    def add(data,w,h,declared=None,expected=-1):
        nonlocal count
        name=f'case-{count:03}.jpg'
        (work/name).write_bytes(data+b'\0'*64)
        manifest.append(f'{name} {w} {h} {len(data) if declared is None else declared} {expected}')
        count+=1
    for c,hs,vs in ((1,1,1),(3,1,1),(3,2,1),(3,2,2),(3,1,2),(3,4,1),(3,4,2)):
        for w,h in ((8,8),(17,15),(37,25),(64,48)):
            for wide in (False,True):
                for restart in (0,2):
                    add(jpeg(w,h,hs,vs,c,False,wide,restart,count%7),max(1,w+(count%5)-2),max(1,h+(count%7)-3),expected=ceil(w,hs*8)*ceil(h,vs*8))
        # Aligned MCU grids make the original progressive path deterministic;
        # also cover odd final sizes for common 1x1 and 2x2 sampling.
        for w,h in ((hs*16,vs*16),(hs*24,vs*16),(19,21)):
            if (w,h)==(19,21) and (hs,vs) not in ((1,1),(2,2)):continue
            for wide in (False,True):
                add(jpeg(w,h,hs,vs,c,True,wide,0,count%7),max(1,w-1),h+2,expected=ceil(w,hs*8)*ceil(h,vs*8))
    add(b'bad JPEG signature',9,9,2)
    add(b'\xff\xd8'+marker(0xda,b'\x01\x01\x00\x00\x3f\x00')+b'\xff\xd9',9,9)
    add(b'\xff\xd8'+marker(0xc0,struct.pack('>BHHB',8,9,9,1)+b'\x01\x11\x00')+marker(0xda,b'\x00\x00\x3f\x00')+b'\xff\xd9',9,9)
    add(b'\xff\xd8\xff\xd9',9,9)
    (work/'manifest.txt').write_text('\n'.join(manifest)+'\n',encoding='ascii')
    return count
with tempfile.TemporaryDirectory(prefix='kplib-jpeg-303-') as temp:
    work=Path(temp);n=cases(work)
    (work/'baseline_jpeg_pipeline.inc').write_text(fixture(old,False),encoding='utf-8')
    (work/'candidate_jpeg_pipeline.inc').write_text(fixture(cur,True),encoding='utf-8')
    cpp=root/'android/tests/CommonKplibJpegPipelineParityTest.cpp'
    support=[str(root/'source/build/src'/name) for name in ('smmalloc.cpp','smmalloc_generic.cpp','smmalloc_tls.cpp')]
    transcripts={}
    for mode in ('baseline','candidate'):
        cmd=['cl','/nologo','/O2','/EHsc','/std:c++17','/J','/DNOASM=1','/I'+str(root/'source/build/include'),'/I'+str(work)]
        if mode=='baseline':cmd+=['/DKPLIB_BASELINE=1']
        cmd+=[str(cpp)]+([str(root/'android/app/jni/core_kplib_jpeg.cpp')] if mode=='candidate' else [])+support+['/Fe:'+str(work/(mode+'.exe'))]
        subprocess.run(cmd,cwd=work,check=True)
        run=subprocess.run([str(work/(mode+'.exe')),mode+'.bin'],cwd=work,check=True,timeout=90,capture_output=True,text=True)
        transcripts[mode]=run.stdout
    a=(work/'baseline.bin').read_bytes();b=(work/'candidate.bin').read_bytes()
    if a!=b:
        first=next((i for i,(x,y) in enumerate(zip(a,b)) if x!=y),min(len(a),len(b)))
        print('JPEG trace mismatch',first,'lengths',len(a),len(b),'before',a[first:first+32].hex(),'after',b[first:first+32].hex(),flush=True)
        for mode,trace in transcripts.items():
            print(mode, next((line for line in trace.splitlines() if len(line.split())==4 and line.split()[2].isdigit() and int(line.split()[2])<=first<int(line.split()[3])),trace.splitlines()[-1]),flush=True)
    assert a==b,'JPEG pixels/table/state or callback trace differs'
    print('PASS exact JPEG baseline/extended/progressive pipeline, DQT/DHT tables, clipping, callback/allocation traces for',n,'images',sha256(a).hexdigest())
