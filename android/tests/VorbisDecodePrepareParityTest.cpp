#include <stdint.h>
using ogg_uint32_t=uint32_t;
#include "vorbis_codebook.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <numeric>
#include <random>
#include <vector>

static uint32_t reverseBits(uint32_t x){
    uint32_t y=0;
    for(int j=0;j<32;++j){y=(y<<1)|(x&1u);x>>=1;}
    return y;
}

static void check(std::vector<char> lengths){
    static_codebook s{}; s.entries=long(lengths.size());s.dim=1;s.lengthlist=lengths.data();
    auto originalLengths=lengths;
    std::vector<int> positions;
    for(int i=0;i<s.entries;++i)if(lengths[i]>0)positions.push_back(i);
    int const n=int(positions.size());assert(n>=1);
    std::vector<uint32_t> codes(n+2,0xfeedbeef),codelist(n+2,0xdeadbeef);
    assert(AndroidVorbis_MakeWords(lengths.data(),s.entries,n,codes.data()+1)==0);
    auto originalCodes=codes;
    std::vector<int> indices(n);std::iota(indices.begin(),indices.end(),0);
    std::sort(indices.begin(),indices.end(),[&](int a,int b){return reverseBits(codes[a+1])<reverseBits(codes[b+1]);});
    std::vector<uint32_t*> ptrs(n+2,codes.data());
    std::vector<int> sortindex(n+2,-12345),decindex(n+2,-12345);
    std::vector<char> declength(n+2,127);
    AndroidVorbis_SortDecodeWords(codes.data()+1,ptrs.data()+1,n);
    AndroidVorbis_BuildDecodeOrder(codes.data()+1,ptrs.data()+1,n,sortindex.data()+1,codelist.data()+1);
    int actual=AndroidVorbis_BuildDecodeIndex(&s,sortindex.data()+1,decindex.data()+1);
    assert(actual==n);
    int maxLength=-1; actual=AndroidVorbis_BuildDecodeLengths(&s,sortindex.data()+1,declength.data()+1,&maxLength);assert(actual==n);
    assert(lengths==originalLengths);assert(maxLength==*std::max_element(lengths.begin(),lengths.end()));
    assert(codes.front()==0xfeedbeef && codes.back()==0xfeedbeef);
    assert(codelist.front()==0xdeadbeef && codelist.back()==0xdeadbeef);
    assert(ptrs.front()==codes.data() && ptrs.back()==codes.data());
    assert(sortindex.front()==-12345 && sortindex.back()==-12345 && decindex.front()==-12345 && decindex.back()==-12345);
    assert(declength.front()==127 && declength.back()==127);
    uint64_t end=0;
    for(int i=0;i<n;++i){
        int const index=indices[i]; uint32_t const code=reverseBits(originalCodes[index+1]);
        assert(codes[index+1]==code && ptrs[i+1]==&codes[index+1] && sortindex[index+1]==i);
        assert(codelist[i+1]==code && decindex[i+1]==positions[index] && declength[i+1]==lengths[positions[index]]);
        assert(uint64_t(code)>=end);end=uint64_t(code)+(uint64_t(1)<<(32-declength[i+1]));
    }
    if(n!=1)assert(end==uint64_t(1)<<32);
    if(n!=1){
        int bitCount=0;for(int v=n;v;v>>=1)++bitCount;
        int firstLen=std::max(5,std::min(8,bitCount-4));int tableSize=1<<firstLen;
        std::vector<uint32_t> table(tableSize+2);table.front()=table.back()=0x1234abcd;
        codebook cb{};cb.codelist=codelist.data()+1;cb.dec_codelengths=declength.data()+1;
        cb.dec_firsttable=table.data()+1;cb.dec_firsttablen=firstLen;
        AndroidVorbis_FillDecodeTable(&cb,n,tableSize);
        for(int t=0;t<tableSize;++t){
            uint32_t const word=reverseBits(uint32_t(t));
            uint32_t expected=0;int lo=0,hi=0;
            for(int i=0;i<n;++i){
                uint32_t const code=codelist[i+1];int len=declength[i+1];
                if(len<=firstLen && (word>>(32-len))==(code>>(32-len)))expected=i+1;
                if(code<=word)lo=i;
                if((code & (0xfffffffeu<<(31-firstLen)))<=word)++hi;
            }
            if(!expected)expected=0x80000000u | (uint32_t(std::min(lo,0x7fff))<<15) | uint32_t(std::min(n-hi,0x7fff));
            assert(table[t+1]==expected);
        }
        assert(table.front()==0x1234abcd && table.back()==0x1234abcd);
    }

}

int main(){
    std::mt19937 random(318);unsigned cases=0;
    check({0,1,0});++cases;
    std::vector<char> comb;for(int x=1;x<=32;++x)comb.push_back(char(x));comb.push_back(32);
    check(comb);++cases;std::shuffle(comb.begin(),comb.end(),random);check(comb);++cases;
    for(int seed=0;seed<4096;++seed){
        std::vector<char> lengths{0};int count=2+seed%127;
        while(int(lengths.size())<count){
            unsigned i=random()%lengths.size();if(lengths[i]==32)continue;
            ++lengths[i];lengths.push_back(lengths[i]);
        }
        int const sparse=seed%11;for(int i=0;i<sparse;++i)lengths.push_back(0);
        std::shuffle(lengths.begin(),lengths.end(),random);check(lengths);++cases;
    }
    for(int depth : {9,10,11}){
        std::vector<char> lengths(1<<depth,char(depth));
        lengths.insert(lengths.end(),53,0);
        std::shuffle(lengths.begin(),lengths.end(),random);check(lengths);++cases;
    }
    uint32_t invalid[5]{};
    char overfull[]={1,1,1},underfull[]={3,3,3};
    assert(AndroidVorbis_MakeWords(overfull,3,3,invalid)==-1);
    assert(AndroidVorbis_MakeWords(underfull,3,3,invalid)==-1);
    printf("PASS %u valid prefix trees and two invalid trees, order/indices/lengths, first tables and canaries\n",cases);
}
