#include "android_menu_runtime.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <initializer_list>
using Item=AndroidMenuItem;
int main(){
    assert(AndroidGameSetupRuntimeGet(Item::AutoAim)==nullptr);
    assert(AndroidGameSetupRuntimeGet(Item::ParentalLock)==nullptr);
    auto const *objects=AndroidGameSetupRuntimeGet(Item::Interactive),*use=AndroidGameSetupRuntimeGet(Item::ShowUse);
    assert(objects&&use&&objects->capability==AndroidGameRuntimeInteractive&&use->capability==AndroidGameRuntimeShowUse);
    assert(!std::strcmp(objects->title,"Interactive Objects:")&&!std::strcmp(objects->upperTitle,"INTERACTIVE OBJECTS:")&&!std::strcmp(objects->onText,"INTERACTIVE OBJECTS  ON")&&!std::strcmp(objects->offText,"INTERACTIVE OBJECTS  OFF"));
    assert(!std::strcmp(use->title,"  Show Use Button:")&&!std::strcmp(use->upperTitle,"  SHOW USE BUTTON:")&&!std::strcmp(use->onText,"  SHOW USE BUTTON  ON")&&!std::strcmp(use->offText,"  SHOW USE BUTTON  OFF"));
#if DIAGNOSTICS
    auto const *diag=AndroidGameSetupRuntimeGet(Item::Diagnostics);assert(diag&&!std::strcmp(diag->title,"Diagnostics:")&&!std::strcmp(diag->upperTitle,"DIAGNOSTICS:")&&!std::strcmp(diag->plainTitle,"Diagnostics")&&!std::strcmp(diag->onText,"DIAGNOSTICS  ON")&&!std::strcmp(diag->offText,"DIAGNOSTICS  OFF"));
#else
    assert(!AndroidGameSetupRuntimeGet(Item::Diagnostics));
#endif
    int tested=0;
    for(unsigned caps=0;caps<16;++caps)for(bool interactive:{false,true})for(bool includeHidden:{false,true})for(int capacity=-1;capacity<=4;++capacity){
        const AndroidGameSetupRuntimeRow *rows[4]={objects,objects,objects,objects};Item expected[3]{};int n=0;
        if(caps&AndroidGameRuntimeInteractive)expected[n++]=Item::Interactive;
        if((caps&AndroidGameRuntimeInteractive)&&(caps&AndroidGameRuntimeShowUse)&&(interactive||includeHidden))expected[n++]=Item::ShowUse;
#if DIAGNOSTICS
        if(caps&AndroidGameRuntimeDiagnostics)expected[n++]=Item::Diagnostics;
#endif
        if(capacity<0)n=0;else if(n>capacity)n=capacity;
        int actual=AndroidGameSetupRuntimeRows(caps,interactive,includeHidden,rows,capacity);assert(actual==n);
        for(int i=0;i<n;++i)assert(rows[i]->item==expected[i]);
        for(int i=n;i<4;++i)assert(rows[i]==objects);
        assert(!AndroidGameSetupRuntimeRows(caps,interactive,includeHidden,nullptr,capacity));++tested;
    }
    assert(AndroidGameSetupRuntimeVisible(Item::Interactive,false)&&!AndroidGameSetupRuntimeVisible(Item::ShowUse,false)&&AndroidGameSetupRuntimeVisible(Item::ShowUse,true));
    // SW capability never exposes fake interactive or show-use rows.
    const AndroidGameSetupRuntimeRow *sw[3]{};int n=AndroidGameSetupRuntimeRows(AndroidGameRuntimeDiagnostics,true,true,sw,3);
    assert(n==DIAGNOSTICS);if(n)assert(sw[0]->item==Item::Diagnostics);
    // Duke/RR/NB canonical tail including hidden possible row; Ex includes only visible.
    for(bool active:{false,true}){const AndroidGameSetupRuntimeRow *rows[3]{};int n=AndroidGameSetupRuntimeRows(7,active,false,rows,3);
        assert(n==1+int(active)+DIAGNOSTICS&&rows[0]->item==Item::Interactive);if(active)assert(rows[1]->item==Item::ShowUse);
#if DIAGNOSTICS
        assert(rows[n-1]->item==Item::Diagnostics);
#endif
    }
    std::printf("PASS %d Game Setup runtime cases DIAGNOSTICS=%d; capability/dependency/order/labels/capacity\n",tested,DIAGNOSTICS);
}
