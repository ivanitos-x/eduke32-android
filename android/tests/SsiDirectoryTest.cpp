#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#define Xmalloc malloc
#define Xfree free
#define Xstrdup _strdup
#define Bmemcpy memcpy
static int numgroupfiles=0,groupfilgrp[1]={255},gnumfiles[1];
#define GRP_FILESYSTEM 255
static FILE *groupfil[1];
static int groupfilpos[1];
static char *gfilelist[1],*groupname[1];
static int32_t *gfileoffs[1];
static int64_t buildvfs_length(FILE *f){long p=ftell(f);fseek(f,0,SEEK_END);long n=ftell(f);fseek(f,p,SEEK_SET);return n;}
static int kfilelength_internal(int,const int*,FILE**,int*) {return -1;}
static int kread_grp(int,void *p,int n){return int(fread(p,1,n,groupfil[0]));}
static void kclose_grp(int){fclose(groupfil[0]);groupfil[0]=nullptr;}
// INSERT PRODUCTION SSI PARSER
void put(std::vector<uint8_t>& b,int p,uint32_t n){for(int i=0;i<4;i++)b[p+i]=uint8_t(n>>(8*i));}
void check(std::vector<uint8_t> b,bool valid,int count=0,int start=0){
groupfil[0]=tmpfile();assert(groupfil[0]);fwrite(b.data(),1,b.size(),groupfil[0]);rewind(groupfil[0]);assert(loadSsiDirectory("sample.ssi")== (valid?0:-1));
if(valid){assert(numgroupfiles==1);assert(gnumfiles[0]==count);assert(gfileoffs[0][0]==start);for(int i=0;i<count;i++){assert(gfileoffs[0][i]==start+3*i);assert(!strcmp(gfilelist[0]+16*i,"abc"));}assert(gfileoffs[0][count]==start+3*count);
free(gfilelist[0]);free(groupname[0]);free(gfileoffs[0]);kclose_grp(0);numgroupfiles=0;}else assert(!groupfil[0]&&numgroupfiles==0);}
int main(){int tests=0;for(int v=1;v<=2;v++){int h=v==1?254:267;for(int n=0;n<16;n++){int start=h+n*121;std::vector<uint8_t>b(start+n*3);put(b,0,v);put(b,4,n);for(int i=0;i<n;i++){int p=h+i*121;b[p]=3;memcpy(b.data()+p+1,"abc",3);put(b,p+13,3);}check(b,true,n,start);tests++;for(int len=0;len<(int)b.size();len+=n<4?1:127){auto q=b;q.resize(len);check(q,false);tests++;}auto q=b;put(q,4,0xffffffff);check(q,false);tests++;q=b;q[8]=32;check(q,false);tests++;if(n){q=b;put(q,h+13,0xffffffff);check(q,false);tests++;}}}printf("PASS %d SSI files\n",tests);}

