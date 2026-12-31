#include "android_nblood_menu_choices.h"
#include <cstdlib>
#include <cstring>
#include <vector>
#include <limits>
static void check(bool x){if(!x)std::abort();}
static std::vector<int> rates;
static int actual=90, refreshReads=0;
extern "C" int AndroidMenuFrameRates(int *dst,int capacity){check(int(rates.size())<=capacity&&!rates.empty());for(int i=0;i<int(rates.size());++i)dst[i]=rates[i];return int(rates.size());}
extern "C" int AndroidMenuCurrentRefreshRate(){++refreshReads;return actual;}
static void validate(NBloodFrameLimitChoices &c,int selected,int expected){check(selected>=0&&selected<c.count&&c.values[selected]==expected);check(c.count<=c.capacity&&c.values[c.count-1]==-2&&!strcmp(c.names[c.count-1],"UNLIMITED"));for(int i=0;i<c.count-1;++i){check(c.values[i]>0);if(i)check(c.values[i-1]<c.values[i]);char label[16];snprintf(label,sizeof(label),"%d FPS",c.values[i]);check(!strcmp(label,c.names[i]));}}
int main(){
 NBloodFrameLimitChoices c;check(c.count==2&&c.values[0]==60&&c.values[1]==-2);
 rates={60,90,120};validate(c,c.read(90),90);check(c.count==4&&refreshReads==0);validate(c,c.read(-2),-2);check(refreshReads==0);validate(c,c.read(-1),90);check(refreshReads==1);validate(c,c.read(75),75);check(c.count==5&&c.values[1]==75&&refreshReads==1);actual=144;validate(c,c.read(-1),144);check(refreshReads==2);
 rates.clear();for(int i=0;i<16;++i)rates.push_back(30+i*10);validate(c,c.read(95),95);check(c.count==18);validate(c,c.read(-2),-2);check(c.count==17);
 for(int low: {0,1}) for(int i=-100;i<=10100;++i){float v=i/100.f;float const saved=v;float expected=std::clamp(std::floor(v+0.5f),float(low),100.f);check(NBloodSnapMenuSensitivity(v,float(low),100.f)==expected&&v==saved);}
 check(NBloodSnapMenuSensitivity(std::numeric_limits<float>::quiet_NaN(),1.f,100.f)==1.f);check(NBloodSnapMenuSensitivity(std::numeric_limits<float>::infinity(),0.f,100.f)==0.f);
 puts("PASS NBlood current modes/90 Hz/unlimited/auto/custom/full capacity and 20402 unit-step sensitivity samples; read-only helper");
}
