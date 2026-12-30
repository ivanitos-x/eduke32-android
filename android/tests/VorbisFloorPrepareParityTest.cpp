#include "vorbis_floor_api.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <numeric>
#include <random>
int main(){
  std::mt19937 random(317); unsigned cases=0;
  for(int count=0;count<=VIF_POSIT;++count) for(int mul=1;mul<=4;++mul) for(int r=0;r<80;++r){
    vorbis_info_floor1 info{};info.mult=mul;info.postlist[1]=128<<r%5;
    info.class_dim[0]=8; info.partitions=count/8;
    if(count%8){info.class_dim[1]=count%8;info.partitionclass[info.partitions++]=1;}
    std::array<int,2047> values{};std::iota(values.begin(),values.end(),1);
    std::shuffle(values.begin(),values.begin()+info.postlist[1]-1,random);
    for(int i=0;i<count;++i)info.postlist[i+2]=values[i];
    auto copy=info;vorbis_look_floor1 result{};result.frames=123;result.phrasebits=5;result.postbits=7;
    AndroidVorbis_FloorPrepare(&result,&info);
    assert(!std::memcmp(&copy,&info,sizeof(info)));assert(result.vi==&info && result.posts==count+2 && result.n==info.postlist[1]);
    assert(result.frames==123 && result.phrasebits==5 && result.postbits==7);
    int q[]={0,256,128,86,64};assert(result.quant_q==q[mul]);
    std::array<int,VIF_POSIT+2> indices{};std::iota(indices.begin(),indices.end(),0);
    std::sort(indices.begin(),indices.begin()+count+2,[&](int a,int b){return info.postlist[a]<info.postlist[b];});
    for(int i=0;i<count+2;++i){assert(result.forward_index[i]==indices[i]);assert(result.reverse_index[indices[i]]==i);assert(result.sorted_index[i]==info.postlist[indices[i]]);}
    for(int i=2;i<count+2;++i){int lo=0,hi=1;for(int j=0;j<i;++j){if(info.postlist[j]<info.postlist[i] && info.postlist[j]>info.postlist[lo])lo=j;if(info.postlist[j]>info.postlist[i] && info.postlist[j]<info.postlist[hi])hi=j;}assert(result.loneighbor[i-2]==lo && result.hineighbor[i-2]==hi);}
    ++cases;
  }
  printf("PASS %u floor lookup cases\n",cases);
}
