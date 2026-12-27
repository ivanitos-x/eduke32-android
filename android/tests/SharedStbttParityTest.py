"""Original ImGui/STBTT CPU font pipeline vs actual merged core and client adapter.
Synthetic TrueType and CFF/OpenType fonts are generated below; no installed or game fonts used.
Run in a Visual Studio x64 developer prompt: python SharedStbttParityTest.py cl
"""
from pathlib import Path
import struct, re, subprocess, sys, tempfile

root=Path(__file__).resolve().parents[2]
jni=root/'android/app/jni'
inc=root/'source/imgui/include'
cc=sys.argv[1] if len(sys.argv)>1 else 'cl'
if Path(cc).name.lower() not in ('cl','cl.exe'):raise SystemExit('Use MSVC x64 developer prompt.')
def H(*values):return struct.pack('>'+'H'*len(values),*values)
def h(*values):return struct.pack('>'+'h'*len(values),*values)
def I(*values):return struct.pack('>'+'I'*len(values),*values)
def sfnt(magic,tables):
    out=bytearray(magic+H(len(tables),0,0,0)+bytes(16*len(tables)))
    for i,(name,data) in enumerate(sorted(tables.items())):
        off=len(out); out[12+i*16:28+i*16]=name+I(0,off,len(data))
        out+=data;out+=bytes((-len(out))%4)
    return out
def glyph(points,bounds):
    flags=bytes(1 if on else 0 for _,_,on in points)
    dx=[];dy=[];x=y=0
    for nx,ny,_ in points:dx.append(nx-x);dy.append(ny-y);x=nx;y=ny
    return h(1,*bounds)+H(len(points)-1,0)+flags+h(*dx)+h(*dy)
def common():
    head=bytearray(54);head[18:20]=H(1000);head[50:52]=h(1)
    hhea=bytearray(36);hhea[4:10]=h(800,-200,100);hhea[34:36]=H(4)
    cmap=H(0,1,3,1)+I(12)+H(4,32,0,4,4,1,0,67,0xffff,0,65,0xffff)+h(-64,1)+H(0,0)
    return {b'head':head,b'hhea':hhea,b'hmtx':H(400,0,500,10,600,20,700,30),b'cmap':cmap,b'maxp':I(0x10000)+H(4)}
def truetype():
    d=common()
    rect=glyph([(0,0,1),(400,0,1),(400,700,1),(0,700,1)],(0,0,400,700))
    curve=glyph([(0,0,1),(300,760,0),(600,0,1),(300,-140,0)],(0,-140,600,760))
    compound=h(-1,40,-20,440,680)+H(3,1)+h(40,-20)
    glyphs=[b'',rect,curve,compound];offsets=[0];data=bytearray()
    for g in glyphs:data+=g;data+=bytes((-len(data))%2);offsets.append(len(data))
    d[b'glyf']=data;d[b'loca']=I(*offsets)
    return sfnt(b'\0\1\0\0',d)
def cff_index(items):
    if not items:return H(0)
    offsets=[1]
    for x in items:offsets.append(offsets[-1]+len(x))
    width=max(1,(offsets[-1].bit_length()+7)//8)
    return H(len(items))+bytes([width])+b''.join(v.to_bytes(width,'big') for v in offsets)+b''.join(items)
def nums(*v):return b''.join(bytes([139+x]) if -107<=x<=107 else b'\x1c'+h(x) for x in v)
def otf():
    d=common();d[b'maxp']=I(0x5000)+H(4)
    # Four CFF Type-2 charstrings: empty, rectangle, cubic curve, translated triangle.
    chars=[b'\x0e',nums(0,0)+b'\x15'+nums(400,0,0,700,-400,0,0,-700)+b'\x05\x0e',
           nums(0,0)+b'\x15'+nums(140,700,320,0,140,-700)+b'\x08'+nums(-600,0)+b'\x05\x0e',
           nums(40,-20)+b'\x15'+nums(200,650,200,-650,-400,0)+b'\x05\x0e']
    header=b'\x01\x00\x04\x04';name=cff_index([b'Synthetic']);empty=cff_index([])
    td=lambda pos:cff_index([b'\x1d'+I(pos)+b'\x11'])
    pos=len(header)+len(name)+len(td(0))+2*len(empty)
    d[b'CFF ']=header+name+td(pos)+empty+empty+cff_index(chars)
    return sfnt(b'OTTO',d)
with tempfile.TemporaryDirectory(prefix='stbtt-parity-') as d:
    wd=Path(d); (wd/'synthetic.ttf').write_bytes(truetype());(wd/'synthetic.otf').write_bytes(otf())
    draw=(root/'source/imgui/src/imgui_draw.cpp').read_text()
    config=draw[draw.index('#define STBTT_malloc(x,u)'):draw.index('#else\n#define STBTT_DEF extern')]
    lines=['#include "imgui.h"','#include "imgui_internal.h"',
           '#define STBRP_STATIC','#define STBRP_ASSERT(x) do { IM_ASSERT(x); } while (0)',
           '#define STBRP_SORT ImQsort','#define STB_RECT_PACK_IMPLEMENTATION','#include "imstb_rectpack.h"',
           config,'#include "imstb_truetype.h"']
    htext=(jni/'core_stbtt.h').read_text()
    for r,name,p in re.findall(r'^(int|float|void) EdukeFont_(\w+)\(([^;]+)\);',htext,re.M):
        p=p.removesuffix(', const EdukeFontAllocator *allocator')
        args=','.join(re.search(r'(\w+)\s*$',x).group(1) for x in p.split(','))
        lines.append(f'extern "C" {r} BaselineFont_{name}({p}) {{ {"return " if r!="void" else ""}stbtt_{name}({args}); }}')
    (wd/'oracle.cpp').write_text('\n'.join(lines))
    args=[cc,'/nologo','/O2','/EHsc','/std:c++17','/Gy','/I'+str(inc),'/I'+str(jni)]
    for src,obj in ((wd/'oracle.cpp','oracle.obj'),(jni/'core_stbtt.cpp','core.obj'),(jni/'core_stbtt_adapter.cpp','adapter.obj')):
        subprocess.run(args+['/c',str(src),'/Fo'+str(wd/obj)],cwd=wd,check=True)
    exe=wd/'test.exe'
    subprocess.run(args+[str(root/'android/tests/SharedStbttParityTest.cpp'),'oracle.obj','core.obj','adapter.obj','/Fe:'+str(exe),'/link','/OPT:REF'],cwd=wd,check=True)
    subprocess.run([str(exe),str(wd/'synthetic.ttf'),str(wd/'synthetic.otf')],cwd=wd,check=True)
