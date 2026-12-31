#include "android_art_metadata.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <initializer_list>
struct Header {int32_t start,end,count;};
static int reference(const uint8_t *buf,unsigned maxTiles,Header &h){
 int32_t version;memcpy(&version,buf,4);if(version!=1)return 1;
 memcpy(&h.start,buf+8,4);memcpy(&h.end,buf+12,4);
 if(unsigned(h.start)>=maxTiles||unsigned(h.end)>=maxTiles||h.end<h.start)return 2;
 h.count=h.end-h.start+1;return 0;
}
static uint32_t state=0x16594fb;
static uint32_t next(){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
int main(){unsigned cases=0;uint8_t data[17]{};auto *p=data+1;
 for(unsigned lim: {1u,30720u,61440u,65535u})for(unsigned i=0;i<250000;i++){
  uint32_t v=(i&3)?1:next(),a=(i&1)?next()%lim:next(),b=(i&2)?next()%lim:next();
  memcpy(p,&v,4);memcpy(p+8,&a,4);memcpy(p+12,&b,4);
  Header x{73,91,98},y=x;int r=reference(p,lim,x),s=AndroidArtDecodeHeader(p,lim,&y.start,&y.end,&y.count);
  assert(r==s&&!memcmp(&x,&y,sizeof(x)));++cases;
  auto w=next();auto z=AndroidArtDecodeAnimation(w);
  assert(z.num==(w&63)&&z.xofs==((w>>8)&255)&&z.yofs==((w>>16)&255)&&z.sf==(((w>>24)&15)|(w&192))&&z.extra==((w>>28)&15));
 }
 printf("PASS %u unaligned ART headers and packed animation metadata; preserve native error writes and Blood extra nibble\n",cases);
}
