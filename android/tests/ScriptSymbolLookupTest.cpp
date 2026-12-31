#include <stdint.h>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>
#include <random>
#include <cassert>
#include <clocale>
#ifdef _WIN32
#define Bstrcasecmp _stricmp
#else
#include <strings.h>
#define Bstrcasecmp strcasecmp
#endif
#include "scriptfile_symbols_kernel.inc"
// Exact former record loop from scriptfile_getsymbolvalue / add; only pointer result adapted.
static char *oldValueAddress(char *symbtab, int32_t symbtablength, char const *name)
{
    char *scanner = symbtab;
    if (!symbtab) return nullptr;
    while (scanner - symbtab < symbtablength)
    {
        if (!Bstrcasecmp(name, scanner))
            return scanner + strlen(scanner) + 1;
        scanner += strlen(scanner) + 1 + sizeof(int32_t);
    }
    return nullptr;
}
static void check(bool x){if(!x)std::abort();}
static void append(std::vector<char> &table,const std::string &name,uint32_t value){table.insert(table.end(),name.begin(),name.end());table.push_back(0); auto p=reinterpret_cast<char const*>(&value);table.insert(table.end(),p,p+4);}
int main(){
 std::setlocale(LC_ALL,"C");std::mt19937 rng(0xf14d85ee);uint64_t cases=0;
 check(scriptSymbolValueAddress(nullptr,0,"")==nullptr);
 char empty=0;check(scriptSymbolValueAddress(&empty,0,"")==nullptr);check(scriptSymbolValueAddress(&empty,-1,"")==nullptr);
 for(int i=0;i<4096;++i){
  std::vector<char> t; std::vector<std::string> names={"", "duplicate", "DUPLICATE", "0xAB", "a b", "a-b", "0", "symbol_1"};
  for(int j=0;j<int(rng()%64);++j){std::string s;for(int k=0;k<int(rng()%64);++k){char c=char(1+rng()%255);s+=c;}names.push_back(s);}
  for(auto const &name:names)append(t,name,rng()); auto const before=t;
  std::vector<std::string> queries=names;queries.push_back("UNKNOWN_"+std::to_string(i));
  for(auto const &name:names){std::string s=name;for(char &c:s){if(c>='a'&&c<='z')c-='a'-'A';else if(c>='A'&&c<='Z')c+='a'-'A';}queries.push_back(s);}
  for(auto const &q:queries){auto a=oldValueAddress(t.data(),int32_t(t.size()),q.c_str());auto b=scriptSymbolValueAddress(t.data(),int32_t(t.size()),q.c_str());check(a==b);check(t==before);++cases;if(b){uint32_t value;memcpy(&value,b,4);std::vector<char> separate=t;auto c=scriptSymbolValueAddress(separate.data(),int32_t(separate.size()),q.c_str());check(c&&c-separate.data()==b-t.data());uint32_t n=value^0xffffffffu;memcpy(c,&n,4);check(t==before);}}
 }
 printf("PASS %llu actual packed symbol lookup traces, first alias, misses, C locale/case, high bytes, null/zero/negative length, immutability and separate owners\n",(unsigned long long)cases);
}
