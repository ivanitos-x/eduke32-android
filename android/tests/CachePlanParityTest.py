"""Compare the actual historical cache scan against the shared read-only planner."""
from pathlib import Path
import os, subprocess, tempfile
root=Path(__file__).resolve().parents[2]
source=(root/'source/build/src/cache1d.cpp').read_text()
old=source[source.index('    bestval = INT32_MAX; o1 = m_totalSize;'):source.index('    //printf("%ld %ld %ld\\n",besto,newbytes,*newlockptr);')]
# Strip only the new local-fallback closing brace. Test the exact old loop.
assert old.endswith('    }\n\n')
old=old[:-7]
assert source.count('if (AndroidCachePlan(m_index,m_numBlocks,m_totalSize,newbytes,lockrecip,&sharedPlan))')==1
prefix=r"""
#include "android_cache_plan.h"
#include <cassert>
#include <climits>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
static int32_t mulscale32(int32_t a,int32_t b){return int32_t((int64_t(a)*b)>>32);}
static AndroidCachePlanResult oldPlan(cacheindex_t const*m_index,int m_numBlocks,int m_totalSize,int newbytes,int32_t*lockrecip)
{
 int i,z,zz,bestz=0,daval,bestval,besto=0,o1,o2;
"""
suffix=r"""
 return {bestval,besto,bestz};
}
bool same(AndroidCachePlanResult a,AndroidCachePlanResult b){
 return a.value==b.value&&a.offset==b.offset&&a.index==b.index;
}
int main(){
 static_assert(CHAR_MIN==0);
 int32_t recip[200]{};for(int i=1;i<200;++i)recip[i]=int32_t((1<<28)/(200-i));
 unsigned long long checked=0;
 auto check=[&](std::vector<cacheindex_t> const&blocks,int total,int req){
    auto old=oldPlan(blocks.data(),int(blocks.size()),total,req,recip);
    AndroidCachePlanResult now{INT32_MIN,-1,-1};
    assert(AndroidCachePlan(blocks.data(),int32_t(blocks.size()),total,req,recip,&now));
    assert(same(old,now));++checked;
 };
 // Every raw lock value, exact free/locked/permanent boundary, exact ties,
 // zero request, no-fit, and last-block preference.
 char locks[4]{};std::vector<cacheindex_t> b(4);intptr_t handles[4]={11,22,33,44};
 for(int i=0;i<4;++i)b[i]={&locks[i],&handles[i],16,0};
 for(int a=0;a<256;++a)for(int c=0;c<256;++c){
   locks[0]=char(a);locks[1]=char(c);locks[2]=char(a);locks[3]=char(c);
   auto before=b;char saved[4];std::memcpy(saved,locks,4);
   for(int req:{0,16,32,48,64})check(b,64,req);
   assert(std::memcmp(before.data(),b.data(),b.size()*sizeof(cacheindex_t))==0);
   assert(std::memcmp(saved,locks,4)==0&&handles[0]==11&&handles[1]==22&&handles[2]==33&&handles[3]==44);
 }
 // Random valid partitions and arbitrary request boundaries: exact original
 // tie order, cost/locked-block handling, and byte-for-byte nonmutation.
 std::mt19937 rng(338);std::vector<char> lk(40);std::vector<intptr_t> hs(40);
 for(int i=0;i<200000;++i){
   int n=int(rng()%40)+1,total=0;b.resize(n);
   for(int j=0;j<n;++j){
     int len=(int(rng()%4096)+1)*16;total+=len;
     lk[j]=char(rng()%256);hs[j]=intptr_t(rng());b[j]={&lk[j],&hs[j],len,int32_t(rng())};
   }
   auto before=b;auto kl=lk;auto h=hs;
   int req=int(rng()%unsigned(total+1));check(b,total,req);
   check(b,total,total);
   assert(std::memcmp(before.data(),b.data(),b.size()*sizeof(cacheindex_t))==0&&lk==kl&&hs==h);
 }
 // Maximum valid shared total; no signed sum overflow. Lock cost maxima.
 char lock=199;int total=INT32_MAX/2;
 b={{&lock,&handles[0],total,0}};check(b,total,total);check(b,total,0);
 // Signed arithmetic out of domain: rejected before dereferencing caller
 // pointers, so the original allocator retains its historical scan.
 AndroidCachePlanResult result{7,8,9};
 for(auto values: {std::vector<int>{1,INT32_MAX/2+1,16},
                   std::vector<int>{-1,16,16},std::vector<int>{1,-1,0},
                   std::vector<int>{1,16,-1},std::vector<int>{1,16,17},
                   std::vector<int>{524288,16,16}}) {
    assert(!AndroidCachePlan(nullptr,values[0],values[1],values[2],nullptr,&result));
    assert(result.value==7&&result.offset==8&&result.index==9);
 }
 // Largest safe count for a minimal valid partition with all locked.
 int n=int((uint64_t(INT32_MAX)*16)/(65536+16));char locked=200;
 b.assign(n,{&locked,&handles[0],16,0});check(b,n*16,16);
 assert(!AndroidCachePlan(nullptr,n+1,(n+1)*16,16,nullptr,&result));
 assert(result.value==7&&result.offset==8&&result.index==9);
 printf("PASS %llu exact historical scan cases, all lock values, bound/fallback and immutable ownership\n",checked);
}
"""
with tempfile.TemporaryDirectory() as tmp:
 work=Path(tmp);(work/'proof.cpp').write_text(prefix+old+suffix)
 inc=root/'source/build/include';core=root/'android/app/jni/core_cache_plan.cpp'
 if os.name=='nt':
  cmd=['cl','/nologo','/EHsc','/std:c++17','/O2','/J','/I'+str(inc),str(core),str(work/'proof.cpp'),'/Fe:proof.exe'];exe=work/'proof.exe'
 else:
  cmd=['c++','-std=c++17','-O2','-funsigned-char','-I'+str(inc),str(core),str(work/'proof.cpp'),'-o','proof'];exe=work/'proof'
 subprocess.run(cmd,cwd=work,check=True);subprocess.run([str(exe)],cwd=work,check=True)
