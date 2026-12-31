#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "android_compat_path.h"
static char toupperlookup[256];
static int32_t originalWildMatch(const char *match, const char *wild)
{
    do
    {
        int const match_deref = *match, wild_deref = *wild;

        if (match_deref && (toupperlookup[wild_deref] == toupperlookup[match_deref] || wild_deref == '?'))
        {
            wild++, match++;
            continue;
        }
        else if ((match_deref|wild_deref) == '\0')
            return 1;
        else if (wild_deref == '*')
        {
            do { wild++; } while (*wild == '*');
            int const wild_deref = *wild;
            do
            {
                if (wild_deref == '\0')
                    return 1;
                while (*match && toupperlookup[*match] != toupperlookup[wild_deref]) match++;
                if (*match && *(match+1) && toupperlookup[*(match+1)] != toupperlookup[*(wild+1)])
                {
                    match++;
                    continue;
                }
                break;
            }
            while (1);
            if (toupperlookup[*match] == toupperlookup[wild_deref])
                continue;
        }
        return 0;
    }
    while (1);
}
int main() {
    for(int i=0;i<256;i++) toupperlookup[i]=(char)i;
    for(int i='a';i<='z';i++)toupperlookup[i]=i-'a'+'A';
    toupperlookup['\\']='/';
    std::vector<std::string> vals={""};
    std::string chars="aAbB*?/";
    chars.push_back('\\'); chars.push_back(char(0x80)); chars.push_back(char(0xff));
    size_t begin=0;
    for(int len=1;len<=3;len++) {
        size_t end=vals.size();
        for(size_t i=begin;i<end;i++)for(char c:chars)vals.push_back(vals[i]+c);
        begin=end;
    }
    uint64_t count=0;
    for(int table=0;table<2;table++){
        if(table)for(int i=0;i<256;i++)toupperlookup[i]=(char)((i*17)%251);
        for(auto const &m:vals)for(auto const &p:vals){
            int ref=originalWildMatch(m.c_str(),p.c_str());
            int got=AndroidCompatWildMatch(m.c_str(),p.c_str(),toupperlookup);
            if(ref!=got) std::abort();
            count++;
        }
    }
    std::printf("PASS %llu wildcard pairs across two caller tables\n",(unsigned long long)count);
}
