// Host parity fixture: original libtess2 or Android client forwarding wrappers.
#include "compat.h"
using GLfloat = float;
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <vector>
#include <cstring>
#include <cstdint>
#include <cassert>
// The host linker sees smmalloc inline helpers; fatal logging remains fail-closed.
namespace loguru { [[noreturn]] void log_and_abort(int,const char*,const char*,unsigned,const char*,...) { std::abort(); } }

struct Ledger { std::unordered_map<void*, size_t> live; unsigned calls=0,failAt=0; };
static Ledger localHeap;
static void *countAlloc(void *p,unsigned n){auto &l=*static_cast<Ledger*>(p);if(++l.calls==l.failAt)return nullptr;void *x=std::malloc(n?n:1);assert(x);assert(l.live.emplace(x,n).second);return x;}
static void *countRealloc(void *p,void *x,unsigned n){auto &l=*static_cast<Ledger*>(p);if(++l.calls==l.failAt)return nullptr;if(x){assert(l.live.erase(x)==1);}void *y=std::realloc(x,n?n:1);assert(y);assert(l.live.emplace(y,n).second);return y;}
static void countFree(void *p,void *x){if(!x)return;auto &l=*static_cast<Ledger*>(p);assert(l.live.erase(x)==1);std::free(x);}
void *_xmalloc(bsize_t n){void*x=countAlloc(&localHeap,(unsigned)n);assert(x);return x;}
void *_xrealloc(void*x,bsize_t n){void*y=countRealloc(&localHeap,x,(unsigned)n);assert(y);return y;}
void _xfree(void*x){countFree(&localHeap,x);}
#ifndef TESS_CLIENT
#define LIBTESS2_IMPLEMENTATION
#include "libtess2.h"
#else
#include "libtess2.h"
#include "android_tess_client.inc"
#endif
static FILE *out;
static void bytes(const void *p,size_t n){if(n)assert(std::fwrite(p,1,n,out)==n);}
static void word(int x){bytes(&x,sizeof x);}
static void contour(TESStesselator *t,std::initializer_list<float> values){std::vector<float> v(values);assert(v.size()%2==0);tessAddContour(t,2,v.data(),2*sizeof(float),(int)v.size()/2);}
static void geometry(TESStesselator *t,int shape){
 switch(shape){
 case 0:contour(t,{0,0, 6,0, 6,6, 3,3, 0,6});break;
 case 1:contour(t,{0,0, 8,0, 8,8, 0,8});contour(t,{2,2, 2,6, 6,6, 6,2});break;
 case 2:contour(t,{0,0, 6,6, 0,6, 6,0});break;
 case 3:contour(t,{0,0, 5,0, 5,0, 5,5, 0,5});break;
 case 4:contour(t,{0,0, 0,5, 5,5, 5,0});break;
 case 5:contour(t,{0,0, 4,0, 8,0});break;
 case 6: {struct V{float x,y,z,pad;};V v[]={{0,0,2,9},{4,0,2,9},{4,4,2,9},{0,4,2,9}};tessAddContour(t,3,v,sizeof(V),4);break;}
 }
}
static void output(TESStesselator*t,int winding,int elem,int vertSize,bool cdt,bool reverse){
 tessSetOption(t,TESS_CONSTRAINED_DELAUNAY_TRIANGULATION,cdt);tessSetOption(t,TESS_REVERSE_CONTOURS,reverse);
 const GLfloat normal[]={0,0,1};int ok=tessTesselate(t,winding,elem,3,vertSize,normal);word(ok);if(!ok)return;
 int nv=tessGetVertexCount(t),ne=tessGetElementCount(t);word(nv);word(ne);assert(nv>=0&&nv<1000&&ne>=0&&ne<1000);
 bytes(tessGetVertices(t),(size_t)nv*vertSize*sizeof(float));bytes(tessGetVertexIndices(t),(size_t)nv*sizeof(int));int stride=elem==TESS_BOUNDARY_CONTOURS?2:elem==TESS_CONNECTED_POLYGONS?6:3;bytes(tessGetElements(t),(size_t)ne*stride*sizeof(int));
}
static TESSalloc alloc(Ledger &l){return {countAlloc,countRealloc,countFree,&l,0,0,0,0,0,0};}
int main(int argc,char**argv){assert(argc==2);out=std::fopen(argv[1],"wb");assert(out);int cases=0;
 // Default allocator and explicit independent heap contexts; repeatedly tessellate in same contexts.
 for(int shape=0;shape<7;++shape)for(int winding=0;winding<5;++winding)for(int elem=0;elem<3;++elem){
   Ledger a,b;TESSalloc ca=alloc(a),cb=alloc(b);auto *x=tessNewTess(&ca),*y=tessNewTess(&cb),*z=tessNewTess(nullptr);assert(x&&y&&z);
   for(int repeat=0;repeat<2;++repeat){geometry(x,shape);geometry(y,(shape+1)%7);geometry(z,shape);output(x,winding,elem,2,false,false);output(y,winding,elem,3,repeat!=0,false);output(z,winding,elem,2,false,false);cases+=3;}
   tessDeleteTess(y);tessDeleteTess(z);tessDeleteTess(x);assert(a.live.empty()&&b.live.empty()&&localHeap.live.empty());word(a.calls);word(b.calls);
 }
 {Ledger fail;fail.failAt=1;TESSalloc f=alloc(fail);assert(!tessNewTess(&f));assert(fail.calls==1&&fail.live.empty());}
 std::fclose(out);printf("Tessellation cases %d; allocator provenance and first allocation failure PASS\n",cases);return 0;
}
