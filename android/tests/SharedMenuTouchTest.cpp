#include "android_menu_runtime.h"
#include <cassert>
#include <cstdio>
#include <string>
static const AndroidMenuHitBox rows[]={
    {12,40,308,67,true}, {12,56,308,83,true}, {12,77,308,99,false}, {12,92,308,117,true}
};
static AndroidMenuHitBox box(const void*,int i){return rows[i];}
static bool active(const void*,int i){return rows[i].active;}
static bool all(const void*,int){return true;}
static int drawn=0,focused=0;
static void paint(void*,int i,AndroidMenuHitBox b,bool selected) {
    assert(b.active && b.top>=40 && b.bottom<=184 && b.left<b.right);
    assert(b.bottom-b.top==14);++drawn;
    if(selected){++focused; assert(i==16);}
}
int main(){
    assert(AndroidMenuPickRow(4,100,52,100,52,nullptr,box)==0);
    assert(AndroidMenuPickRow(4,100,64,100,64,nullptr,box)==1); // overlapping rows choose nearest, not first
    assert(AndroidMenuPickRow(4,100,90,100,90,nullptr,box)==-1);
    assert(AndroidMenuPickRow(4,100,52,100,104,nullptr,box)==-1);
    assert(AndroidMenuPickRow(4,0,104,0,104,nullptr,box)==-1);
    assert(AndroidMenuSwipeRows(100,100,100,60)>0);
    assert(AndroidMenuSwipeRows(100,60,100,100)<0);
    assert(AndroidMenuSwipeRows(100,60,140,63)==0);
    assert(AndroidMenuMove(4,1,AndroidMenuMovement::Next,nullptr,active)==3);
    assert(AndroidMenuMove(4,3,AndroidMenuMovement::Next,nullptr,active)==0);
    assert(AndroidMenuMove(4,0,AndroidMenuMovement::Previous,nullptr,active)==3);
    int n=0; auto options=AndroidMenuItems(AndroidMenuScreen::Options,&n);
    assert(n>=4 && options[0]==AndroidMenuItem::GameSetup && options[1]==AndroidMenuItem::Display && options[2]==AndroidMenuItem::Sound && options[3]==AndroidMenuItem::TouchSetup);
    auto quit=AndroidMenuItems(AndroidMenuScreen::ConfirmQuit,&n);
    assert(n==2 && quit[0]==AndroidMenuItem::ConfirmYes && quit[1]==AndroidMenuItem::ConfirmNo);
    assert(AndroidMenuAdvanceRow(8,4,0)==12);
    assert(AndroidMenuAdvanceRow(8,4,2)==10);
    assert(AndroidMenuAdvanceRow(8,4,9)==12);
    auto top=AndroidMenuListRow(3,0,0,nullptr,all), next=AndroidMenuListRow(3,0,1,nullptr,all);
    assert(top.active && top.bottom==next.top && top.top>40);
    assert(!AndroidMenuListRow(20,16,0,nullptr,all).active);
    auto current=AndroidMenuListRow(20,16,16,nullptr,all);
    assert(current.active && current.top>=40 && current.bottom<=184);
    AndroidMenuDrawList(20,16,nullptr,all,paint);
    assert(drawn==10 && focused==1);
    AndroidMenuDragState drag;
    int maximum=AndroidMenuListScrollMax(20,nullptr,all);
    assert(maximum==136);
    AndroidMenuDragBegin(drag,160,145);
    assert(!AndroidMenuDragMove(drag,160,142,maximum) && drag.offset==0);
    assert(AndroidMenuDragMove(drag,160,120,maximum) && drag.offset==25);
    auto moved=AndroidMenuListRowScrolled(20,3,drag.offset,nullptr,all);
    assert(moved.active && moved.top==57);
    assert(AndroidMenuDragMove(drag,160,130,maximum) && drag.offset==15);
    assert(AndroidMenuDragEnd(drag,160,-100,maximum) && drag.offset==maximum);
    AndroidMenuDragBegin(drag,160,50);
    assert(!AndroidMenuDragEnd(drag,161,51,maximum) && drag.offset==maximum);
    assert(AndroidMenuListEnsureVisible(20,0,maximum,nullptr,all)==0);
    // Short lists have zero content offset but still track the row under a dragged pointer.
    auto scrollBox=[](const void*,int i){return AndroidMenuListRowScrolled(4,i,0,nullptr,all);};
    AndroidMenuDragState shortDrag;
    auto first=scrollBox(nullptr,0),last=scrollBox(nullptr,3);
    AndroidMenuDragBegin(shortDrag,160,first.top+2);
    assert(AndroidMenuDragMove(shortDrag,160,last.top+2,0) && shortDrag.offset==0);
    assert(AndroidMenuPickRow(4,160,last.top+2,160,last.top+2,nullptr,scrollBox)==3);
    assert(AndroidMenuDragMove(shortDrag,160,first.top+2,0));
    assert(AndroidMenuPickRow(4,160,first.top+2,160,first.top+2,nullptr,scrollBox)==0);
    assert(AndroidMenuDragEnd(shortDrag,160,first.top+2,0));
    AndroidMenuDragState gesture;
    auto eventResult=AndroidMenuListGesture(gesture,0,160,first.top+2,4,0,true,nullptr,scrollBox);
    assert(eventResult.focus<0 && !eventResult.activate);
    eventResult=AndroidMenuListGesture(gesture,1,160,last.top+2,4,0,true,nullptr,scrollBox);
    assert(eventResult.focus==3 && !eventResult.activate);
    eventResult=AndroidMenuListGesture(gesture,1,160,first.top+2,4,0,true,nullptr,scrollBox);
    assert(eventResult.focus==0 && !eventResult.activate);
    eventResult=AndroidMenuListGesture(gesture,2,160,first.top+2,4,0,true,nullptr,scrollBox);
    assert(eventResult.focus==0 && !eventResult.activate);
    AndroidMenuListGesture(gesture,0,160,last.top+2,4,0,true,nullptr,scrollBox);
    eventResult=AndroidMenuListGesture(gesture,2,160,last.top+2,4,0,true,nullptr,scrollBox);
    assert(eventResult.focus==3 && eventResult.activate);
    AndroidMenuListGesture(gesture,0,160,190,4,0,true,nullptr,scrollBox);
    eventResult=AndroidMenuListGesture(gesture,2,160,190,4,0,true,nullptr,scrollBox);
    assert(eventResult.back && !eventResult.activate);
    auto longBox=[](const void* context,int i){return AndroidMenuListRowScrolled(20,i,static_cast<const AndroidMenuDragState*>(context)->offset,nullptr,all);};
    AndroidMenuDragState longGesture;
    AndroidMenuListGesture(longGesture,0,160,145,20,maximum,true,&longGesture,longBox);
    eventResult=AndroidMenuListGesture(longGesture,1,160,100,20,maximum,true,&longGesture,longBox);
    assert(longGesture.offset==45 && eventResult.focus>=0 && !eventResult.activate);
    eventResult=AndroidMenuListGesture(longGesture,2,160,100,20,maximum,true,&longGesture,longBox);
    assert(!eventResult.activate && longGesture.offset==45);
    AndroidMenuListGesture(longGesture,0,160,100,20,maximum,true,&longGesture,longBox);
    AndroidMenuListGesture(longGesture,3,0,0,20,maximum,true,&longGesture,longBox);
    assert(!AndroidMenuListGesture(longGesture,2,160,100,20,maximum,true,&longGesture,longBox).activate);
    auto slider=[](const void*,int i){return i==0?AndroidMenuSliderRange{5,16}:AndroidMenuSliderRange{};};
    auto track=AndroidMenuSliderLayout(first,slider(nullptr,0));
    assert(AndroidMenuSliderStepAt(track.left,track.left,track.right,16)==0);
    assert(AndroidMenuSliderStepAt(track.right+100,track.left,track.right,16)==16);
    assert(AndroidMenuSliderStepAt((track.left+track.right)/2,track.left,track.right,16)==8);
    AndroidMenuListGesture(gesture,0,track.left,track.y,4,0,true,nullptr,scrollBox,slider);
    eventResult=AndroidMenuListGesture(gesture,1,track.right,track.y,4,0,true,nullptr,scrollBox,slider);
    assert(eventResult.focus==0 && eventResult.sliderStep==16 && !eventResult.activate);
    eventResult=AndroidMenuListGesture(gesture,2,track.left-100,track.y,4,0,true,nullptr,scrollBox,slider);
    assert(eventResult.sliderStep==0 && !eventResult.activate);
    AndroidMenuListGesture(gesture,0,track.left,track.y,4,0,true,nullptr,scrollBox,slider);
    eventResult=AndroidMenuListGesture(gesture,1,track.left,last.top+2,4,0,true,nullptr,scrollBox,slider);
    assert(eventResult.focus==3 && eventResult.sliderStep<0 && !eventResult.activate);
    AndroidMenuListGesture(gesture,2,track.left,last.top+2,4,0,true,nullptr,scrollBox,slider);
    AndroidMenuClearPointers();AndroidMenuPushPointer({0,.5f,.9f});AndroidMenuPushPointer({1,.5f,.8f});
    AndroidMenuPushPointer({1,.5f,.6f});AndroidMenuPushPointer({2,.5f,.6f});
    AndroidMenuPointer event{};
    assert(AndroidMenuTakePointer(event)&&event.phase==0);
    assert(AndroidMenuTakePointer(event)&&event.phase==1&&event.y==.6f);
    assert(AndroidMenuTakePointer(event)&&event.phase==2);
    assert(!AndroidMenuTakePointer(event));
    auto saveRow=AndroidMenuSaveSlotRow(0,10,true),saveLast=AndroidMenuSaveSlotRow(9,10,true);
    assert(saveRow.left==185 && saveRow.top==49 && saveLast.bottom==179);
    assert(!AndroidMenuSaveSlotRow(10,10,true).active && !AndroidMenuSaveSlotRow(0,10,false).active);
    int request=AndroidMenuBeginSaveName();assert(AndroidMenuPollSaveName(request).status==0);
    AndroidMenuUpdateSaveName(request,"Typing ");auto draft=AndroidMenuPollSaveName(request);
    assert(draft.status==0 && std::string(draft.name)=="Typing ");
    AndroidMenuSubmitSaveName(request,"  Test save  ",true);auto saved=AndroidMenuPollSaveName(request);
    assert(saved.status==1 && std::string(saved.name)=="Test save");
    assert(AndroidMenuPollSaveName(request).status==-1);
    int nextRequest=AndroidMenuBeginSaveName();AndroidMenuSubmitSaveName(request,"old",true);
    assert(AndroidMenuPollSaveName(nextRequest).status==0);
    AndroidMenuSubmitSaveName(nextRequest,"",false);assert(AndroidMenuPollSaveName(nextRequest).status==-1);
    puts("Shared list tests: drawing, hit geometry, live drag, reversed drag, bounds, coalesced pointer queue, tap, wrapping and disabled entries passed");
}