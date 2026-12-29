"""Exact old screenshot writer vs new client/core, real miniz/CRC and guarded owners."""
from pathlib import Path
import hashlib,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]; compiler=sys.argv[1] if len(sys.argv)>1 else 'cl'
path='source/build/src/pngwrite.cpp'; old=subprocess.check_output(['git','show','50b8276a7:'+path],cwd=root)
# Git stores LF while Windows worktree contains CRLF.
assert hashlib.sha256(old).hexdigest()=='c8a9bd526717f9d4265bf4ef11084902247a55b1e6fecf272a0b750c18ee450c'
ref=old.decode();ref=ref[ref.index('pngwrite_t png;'):]
client=(root/path).read_text();client=client[client.index('pngwrite_t png;'):]
fixture=r"""
#include "compat.h"
#include "android_png_writer.h"
#include "crc32.h"
#include <vector>
#include <string>
#include <map>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
namespace loguru { void log_and_abort(int, char const *, char const *, unsigned, char const *, ...) { std::abort(); } }
using Bytes=std::vector<uint8_t>;
static void require(bool b){if(!b){std::fprintf(stderr,"PNG writer parity assertion failed\n");std::abort();}}
struct HeapRecord{size_t requested;int owner;};
static std::map<void*,HeapRecord> heap;
static std::vector<std::string> traces[3];static int owner=1;static bool failEncode=false,failResize=false;
static void trace(char const *kind,size_t n=0){traces[owner].emplace_back(std::string(kind)+":"+std::to_string(n));}
// Real, exact-sized allocation. The original writer is called only with safe lengths.
static void *allocate(size_t n,bool zero){void *p=std::malloc(n?n:1);require(p!=nullptr);std::memset(p,zero?0:0xA5,n);heap[p]={n,owner};return p;}
extern "C" void *_xmalloc(bsize_t n){trace("malloc",n);return allocate(n,false);}
extern "C" void *_xcalloc(bsize_t n,bsize_t size){trace("calloc",n*size);return allocate(n*size,true);}
extern "C" void _xfree(void *p){if(!p)return;require(heap.count(p)&&heap[p].owner==owner);trace("free",heap[p].requested);heap.erase(p);std::free(p);}
extern "C" void *_xrealloc(void *p,bsize_t n){trace("realloc",n);if(failResize)return nullptr;if(p)require(heap.count(p)&&heap[p].owner==owner);if(p)heap.erase(p);void *q=std::realloc(p,n?n:1);require(q!=nullptr);heap[q]={n,owner};return q;}
#undef Xmalloc
#undef Xcalloc
#undef Xrealloc
#undef Xfree
#define Xmalloc _xmalloc
#define Xcalloc _xcalloc
#define Xrealloc _xrealloc
#define Xfree _xfree
struct Sink{Bytes bytes;int writes=0, failAt=0,owner=1;};
static size_t testFwrite(void const *p,size_t n,size_t count,buildvfs_FILE file){auto&s=*reinterpret_cast<Sink*>(file);require(s.owner==owner);trace("write",n*count);s.writes++;if(s.writes==s.failAt)return 0;auto b=static_cast<uint8_t const*>(p);s.bytes.insert(s.bytes.end(),b,b+n*count);return count;}
static mz_ulong testBound(mz_ulong n){trace("bound",n);return mz_compressBound(n);}
static int testCompress(unsigned char *p,mz_ulong*n,unsigned char const*in,mz_ulong size){trace("encode",size);if(failEncode)return MZ_BUF_ERROR;return mz_compress(p,n,in,size);}
static uint32_t testCrc(void const*p,int n,uint32_t c){trace("crc",n);return Bcrc32(p,n,c);}
#undef buildvfs_fwrite
#define buildvfs_fwrite testFwrite
#undef compressBound
#define compressBound testBound
#undef compress
#define compress testCompress
#define Bcrc32 testCrc
#undef Bassert
#define Bassert(b) do {trace("check",(b)?1:0);require(b);}while(0)
#define png ref_png
#define png_set_pal RefSetPal
#define png_set_text RefSetText
#define png_write RefWrite
@REFERENCE@
#undef png
#undef png_set_pal
#undef png_set_text
#undef png_write
#undef png_write_buf
@CLIENT@
#undef Bcrc32
static uint32_t be32(uint8_t const *p){return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];}
static void decode(Bytes const &pngBytes,Bytes const &pixels,int w,int h,int type){require(pngBytes.size()>8&&std::memcmp(pngBytes.data(),"\x89PNG\r\n\x1a\n",8)==0);size_t at=8;Bytes idat;int chunks=0;while(at<pngBytes.size()){auto n=be32(pngBytes.data()+at);require(at+n+12<=pngBytes.size());auto p=pngBytes.data()+at+4;require(Bcrc32(p,n+4,0)==be32(p+n+4));if(!std::memcmp(p,"IDAT",4)){idat.insert(idat.end(),p+4,p+4+n);}if(!std::memcmp(p,"IHDR",4)){require(be32(p+4)==unsigned(w)&&be32(p+8)==unsigned(h)&&p[13]==type);}chunks++;at+=n+12;}
 int stride=w*(type==PNG_TRUECOLOR?3:1);Bytes decoded((stride+1)*h);mz_ulong sz=static_cast<mz_ulong>(decoded.size());require(mz_uncompress(decoded.data(),&sz,idat.data(),static_cast<mz_ulong>(idat.size()))==MZ_OK && sz==decoded.size());for(int y=0;y<h;y++){require(decoded[y*(stride+1)]==0);require(!std::memcmp(decoded.data()+y*(stride+1)+1,pixels.data()+y*stride,stride));}require(chunks>=3);}
struct Result{Bytes bytes;std::vector<std::string> calls;unsigned paletteCount,textLength;};
static Result run(bool reference,int w,int h,int type,int entries,int totalText,int failWrite,bool failCompress,std::string key="k"){owner=1;require(heap.empty());traces[owner].clear();png={};ref_png={};failEncode=failCompress;Bytes pixels(w*h*(type==PNG_TRUECOLOR?3:1));for(size_t i=0;i<pixels.size();i++)pixels[i]=uint8_t(i*67+w*3+h);Bytes pal(entries*3);for(size_t i=0;i<pal.size();i++)pal[i]=uint8_t(i*41);require(totalText==0||size_t(totalText)>key.size());std::string txt(totalText?totalText-key.size()-1:0,'x');if(entries){if(reference)RefSetPal(pal.data(),entries);else png_set_pal(pal.data(),entries);}if(totalText){if(reference)RefSetText(key.c_str(),txt.c_str());else png_set_text(key.c_str(),txt.c_str());}
 auto &s=reference?ref_png:png;unsigned paletteCount=s.pal_entries,textLength=s.textlen;Sink out{{},0,failWrite,owner};if(reference)RefWrite(reinterpret_cast<buildvfs_FILE>(&out),w,h,type,pixels.data());else png_write(reinterpret_cast<buildvfs_FILE>(&out),w,h,type,pixels.data());require(!s.text&&!s.pal_data&&heap.empty());Result result{out.bytes,traces[owner],paletteCount,textLength};if(!failWrite&&!failCompress)decode(result.bytes,pixels,w,h,type);return result;}
int main(){initcrc32table();int cases=0;for(int w:{1,5,16,37})for(int h:{1,3,11})for(int type:{PNG_TRUECOLOR,PNG_INDEXED})for(int total:{0,2,80,254,255})for(int f:{0,2,7,-1}){int entries=type==PNG_INDEXED?256:0;auto a=run(true,w,h,type,entries,total,f>0?f:0,f<0),b=run(false,w,h,type,entries,total,f>0?f:0,f<0);require(a.bytes==b.bytes&&a.calls==b.calls&&a.paletteCount==b.paletteCount&&a.textLength==b.textLength);cases++;}
 // Compare long inputs to the original writer fed the exact truncated safe value.
 for(auto key:{std::string("k"),std::string("Software"),std::string(78,'K')})for(int total:{254,255,256,257,1024,65536})for(int type:{PNG_TRUECOLOR,PNG_INDEXED}){int entries=type==PNG_INDEXED?256:0;auto a=run(true,5,3,type,entries,(std::min)(total,255),0,false,key),b=run(false,5,3,type,entries,total,0,false,key);require(a.bytes==b.bytes&&a.calls==b.calls&&a.textLength==b.textLength);cases++;}
 // Exact Software boundary: 246 bytes of value fit, 247 must truncate (never run old on 247).
 auto below=run(false,1,1,PNG_TRUECOLOR,0,254,0,false,"Software");auto fit=run(false,1,1,PNG_TRUECOLOR,0,255,0,false,"Software");auto overflow=run(false,1,1,PNG_TRUECOLOR,0,256,0,false,"Software");require(below.textLength==254&&fit.textLength==255&&overflow.bytes==fit.bytes);
 // Reject null/invalid keyword and failed resize without altering pending metadata.
 owner=1;png={};png_set_text("Software","old");auto original=png.text;unsigned n=png.textlen;Bytes pending(original,original+n);size_t before=traces[1].size();png_set_text(nullptr,"new");png_set_text("Software",nullptr);require(traces[1].size()==before&&png.text==original&&png.textlen==n);
 AndroidPngWriterOps permissive=pngOps;permissive.checkKeyword=[](unsigned keylen){trace("invalidKeyword",keylen);};std::string invalid(79,'k');AndroidPngWriter_SetText(&png,&permissive,invalid.c_str(),"new");require(traces[1].back()=="invalidKeyword:79"&&png.text==original&&png.textlen==n&&Bytes(png.text,png.text+n)==pending);
 failResize=true;png_set_text("Software","new");require(png.text==original&&png.textlen==n&&Bytes(png.text,png.text+n)==pending);pngwrite_t empty{};AndroidPngWriter_SetText(&empty,&pngOps,"Software","new");require(!empty.text&&empty.textlen==0);failResize=false;png_set_text("Software",std::string(247,'x').c_str());require(png.textlen==255&&heap.at(png.text).requested==255);
 Sink pendingOut{{},0,0,1};uint8_t rgb[3]={1,2,3};png_write(reinterpret_cast<buildvfs_FILE>(&pendingOut),1,1,PNG_TRUECOLOR,rgb);require(heap.empty());decode(pendingOut.bytes,Bytes{1,2,3},1,1,PNG_TRUECOLOR);
 // Interleave metadata allocations between two distinct contexts before either write.
 failEncode=false;owner=1;png={};traces[1].clear();traces[2].clear();png_set_text("A","old");png_set_text("A","new");owner=2;pngwrite_t other{};AndroidPngWriter_SetText(&other,&pngOps,"B","independent");Bytes pal(3,42);AndroidPngWriter_SetPal(&other,&pngOps,pal.data(),1);Sink b{{},0,0,2};uint8_t pixel=0;AndroidPngWriter_Write(&other,&pngOps,reinterpret_cast<buildvfs_FILE>(&b),1,1,PNG_INDEXED,&pixel);owner=1;Sink a{{},0,0,1};png_write(reinterpret_cast<buildvfs_FILE>(&a),1,1,PNG_INDEXED,&pixel);require(heap.empty());decode(a.bytes,Bytes{0},1,1,PNG_INDEXED);decode(b.bytes,Bytes{0},1,1,PNG_INDEXED);require(a.bytes!=b.bytes);std::printf("PASS %d PNG exact bytes, callbacks, CRC/miniz decode, failed write/compression + real allocator textlen bounds and A/B/A independent metadata\n",cases);}
"""
with tempfile.TemporaryDirectory() as tmp:
 t=Path(tmp); (t/'fixture.cpp').write_text(fixture.replace('@REFERENCE@',ref).replace('@CLIENT@',client),encoding='utf-8')
 includes=root/'source/build/include'; jni=root/'android/app/jni'; units=[]
 for src,prefix in [(root/'source/build/src'/(name+'.c'),jni/'core_miniz_prefix.h') for name in ('miniz','miniz_tdef','miniz_tinfl')]+[(jni/'core_miniz_allocator.c',None),(jni/'core_miniz_adapter.c',None)]:
  obj=t/(src.stem+'.obj');args=[compiler,'/nologo','/O2','/TC','/std:c11','/I'+str(includes),'/I'+str(jni)];args+=['/FI'+str(prefix)] if prefix else [];subprocess.run(args+['/c',str(src),'/Fo'+str(obj)],cwd=t,check=True);units.append(str(obj))
 support=[str(root/'source/build/src'/unit) for unit in ('smmalloc.cpp','smmalloc_generic.cpp','smmalloc_tls.cpp','crc32.cpp')]
 args=[compiler,'/nologo','/std:c++20','/EHsc','/J','/O2','/DNDEBUG','/DNOASM=1','/DEDUKE_SHARED_PNG_WRITER=1','/I'+str(includes),'/I'+str(root/'source/voidwrap/include'),str(t/'fixture.cpp'),str(jni/'core_png_writer.cpp'),*support,*units,'/Fe:'+str(t/'parity.exe')]
 subprocess.run(args,cwd=t,check=True);subprocess.run([str(t/'parity.exe')],cwd=t,check=True)
