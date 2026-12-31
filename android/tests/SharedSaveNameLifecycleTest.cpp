#include "android_menu_runtime.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <initializer_list>

int main()
{
    // No active zero token can ever be edited or consumed.
    AndroidMenuSubmitSaveName(0,"bad",true);
    AndroidMenuUpdateSaveName(0,"bad");
    assert(!AndroidMenuSaveNamePending(0));
    assert(!AndroidMenuAbortSaveName(0));
    assert(AndroidMenuPollSaveName(0).status==-1);
    // Native limits are enforced independently of Java or malformed input.
    unsigned cases=0;
    for(int cap=-2;cap<=82;++cap)for(bool allowEmpty:{false,true}){
        int const bounded=cap<1?1:cap>79?79:cap;
        int request=AndroidMenuBeginSaveName(cap,allowEmpty);
        assert(AndroidMenuSaveNamePending(request));
        char text[100];memset(text,'A',99);text[99]=0;
        AndroidMenuUpdateSaveName(request,text);
        auto draft=AndroidMenuPollSaveName(request);
        assert(draft.status==0 && int(strlen(draft.name))==bounded);
        AndroidMenuSubmitSaveName(request,text,true);
        assert(!AndroidMenuSaveNamePending(request));
        auto done=AndroidMenuPollSaveName(request);
        assert(done.status==1&&int(strlen(done.name))==bounded);
        assert(AndroidMenuPollSaveName(request).status==-1);
        request=AndroidMenuBeginSaveName(cap,allowEmpty);
        AndroidMenuSubmitSaveName(request,"   ",true);
        done=AndroidMenuPollSaveName(request);
        assert(done.status==(allowEmpty?1:-1) && !done.name[0]);
        cases+=2;
    }
    // Original 79-char nonempty SW contract and draft/cancel ownership remain.
    int old=AndroidMenuBeginSaveName();
    AndroidMenuUpdateSaveName(old," draft ");
    assert(!strcmp(AndroidMenuPollSaveName(old).name," draft "));
    int next=AndroidMenuBeginSaveName(16,false);
    AndroidMenuSubmitSaveName(old,"old",true);
    assert(!AndroidMenuAbortSaveName(old));
    assert(AndroidMenuSaveNamePending(next));
    assert(AndroidMenuPollSaveName(old).status==-1);
    AndroidMenuUpdateSaveName(next,"current\x01\xff");
    assert(!strcmp(AndroidMenuPollSaveName(next).name,"current"));
    // UI Done may race native menu invalidation. Cancellation wins until Poll consumes.
    AndroidMenuSubmitSaveName(next,"accepted",true);
    assert(AndroidMenuAbortSaveName(next));
    assert(AndroidMenuPollSaveName(next).status==-1);
    int fresh=AndroidMenuBeginSaveName(24,false);
    AndroidMenuSubmitSaveName(next,"late",true);
    assert(!AndroidMenuAbortSaveName(next));
    assert(AndroidMenuSaveNamePending(fresh));
    AndroidMenuSubmitSaveName(fresh,"  saved  ",true);
    AndroidMenuSubmitSaveName(fresh,"ignored",true);
    auto final=AndroidMenuPollSaveName(fresh);
    assert(final.status==1&&!strcmp(final.name,"saved"));
    assert(!AndroidMenuAbortSaveName(fresh));
    printf("Shared save-name transaction limits/empty/native abort/stale tokens: %u cases + lifecycle PASS\n",cases);
}
