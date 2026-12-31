#include "android_menu_runtime.h"
#include "android_cheats.h"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <cmath>

namespace
{
std::atomic<uint64_t> fpsLayout{0};
}

void AndroidSetFpsLayout(float x, float y, float size)
{
    auto fixed = [](float v) { return uint64_t(v * 10000.f + .5f); };
    if (!(x >= 0 && x <= 1 && y >= 0 && y <= 1 && size >= .65f && size <= 1.5f)) return;
    fpsLayout.store(fixed(x) | (fixed(y) << 16) | (fixed(size) << 32), std::memory_order_relaxed);
}

AndroidFpsPosition AndroidGetFpsPosition(int width, int height)
{
    uint64_t const layout = fpsLayout.load(std::memory_order_relaxed);
    if (!layout || height <= 0) return { 20, 13, 65536 };
    int const span = std::max(80, int(240LL * width / height));
    int const x = int((layout & 65535) * span / 10000);
    int const y = int(((layout >> 16) & 65535) * 200 / 10000);
    int const zoom = int((layout >> 32) * 65536 / 10000);
    int const edge = 20 * zoom / 65536;
    return { std::clamp(x, edge, span - edge), std::clamp(y, 12, 188), zoom };
}

namespace
{
using Item = AndroidMenuItem;

template <int N>
const Item *GetItems(const Item (&items)[N], int *count)
{
    *count = N;
    return items;
}
}

const AndroidMenuItem *AndroidMenuItems(AndroidMenuScreen screen, int *count)
{
    switch (screen)
    {
        case AndroidMenuScreen::Main:
        {
            static constexpr Item items[] = {
                Item::NewGame, Item::Load, Item::Options,
                Item::Help, Item::Credits, Item::Quit,
            };
            return GetItems(items, count);
        }
        case AndroidMenuScreen::Pause:
        {
            static constexpr Item items[] = {
                Item::NewGameInProgress, Item::Save, Item::Load,
                Item::Options, Item::Help, Item::EndGame,
                Item::QuitGame,
            };
            return GetItems(items, count);
        }
        case AndroidMenuScreen::ConfirmQuit:
        {
            static constexpr Item items[]={Item::ConfirmYes,Item::ConfirmNo};
            return GetItems(items,count);
        }
        case AndroidMenuScreen::Options:
        {
            static constexpr Item items[] = {
                Item::GameSetup, Item::Display, Item::Sound,
                Item::TouchSetup, Item::Cheats,
            };
            return GetItems(items, count);
        }
        case AndroidMenuScreen::GameSetup:
        {
            static constexpr Item items[] = {
                Item::ParentalLock, Item::AutoAim, Item::QuickSwitch,
                Item::CrouchLock, Item::SaveSetup, Item::Interactive, Item::ShowUse,
#if DIAGNOSTICS
                Item::Diagnostics,
#endif
            };
            return GetItems(items, count);
        }
        case AndroidMenuScreen::Video:
        {
            static constexpr Item items[] = {
                Item::Renderer, Item::TextureFilter, Item::Anisotropy,
                Item::PolymerSetup, Item::YShearing, Item::FrameLimit, Item::FPSCounter, Item::Apply,
            };
            return GetItems(items, count);
        }
        case AndroidMenuScreen::TouchSetup:
        {
            static constexpr Item items[] = {
                Item::Sensitivity, Item::Buttons, Item::Arrange,
            };
            return GetItems(items, count);
        }
        case AndroidMenuScreen::TouchSensitivity:
        {
            static constexpr Item items[] = {
                Item::RunSensitivity, Item::StrafeSensitivity, Item::LookSensitivity,
                Item::TurnSensitivity, Item::Spacer, Item::Invert,
            };
            return GetItems(items, count);
        }
    }

    *count = 0;
    return nullptr;
}

namespace {
constexpr AndroidGameSetupRuntimeRow gameRuntimeRows[]={
    {Item::Interactive,AndroidGameRuntimeInteractive,"Interactive Objects:","INTERACTIVE OBJECTS:","Interactive Objects","INTERACTIVE OBJECTS  ON","INTERACTIVE OBJECTS  OFF"},
    {Item::ShowUse,AndroidGameRuntimeShowUse,"  Show Use Button:","  SHOW USE BUTTON:","  Show Use Button","  SHOW USE BUTTON  ON","  SHOW USE BUTTON  OFF"},
#if DIAGNOSTICS
    {Item::Diagnostics,AndroidGameRuntimeDiagnostics,"Diagnostics:","DIAGNOSTICS:","Diagnostics","DIAGNOSTICS  ON","DIAGNOSTICS  OFF"},
#endif
};
}
const AndroidGameSetupRuntimeRow *AndroidGameSetupRuntimeGet(AndroidMenuItem item)
{
    for(auto const &row:gameRuntimeRows)if(row.item==item)return &row;
    return nullptr;
}
int AndroidGameSetupRuntimeRows(unsigned capabilities,bool interactive,bool includeHidden,
    const AndroidGameSetupRuntimeRow **out,int capacity)
{
    if(!out||capacity<=0)return 0;
    // A dependent Show Use Button cannot be exposed by a client without Interactive Objects.
    if(!(capabilities&AndroidGameRuntimeInteractive))capabilities&=~AndroidGameRuntimeShowUse;
    int count=0,n=0;
    auto const *order=AndroidMenuItems(AndroidMenuScreen::GameSetup,&n);
    for(int i=0;i<n&&count<capacity;++i)
    {
        auto const *row=AndroidGameSetupRuntimeGet(order[i]);
        if(row&&(capabilities&row->capability)&&(includeHidden||AndroidGameSetupRuntimeVisible(row->item,interactive)))
            out[count++]=row;
    }
    return count;
}

namespace
{
using Cheat = AndroidCheat;
constexpr AndroidCheatDescriptor cheatRows[] = {
    {Cheat::GodMode, "GOD MODE", true},
    {Cheat::NoClip, "NO CLIP", true},
    {Cheat::AllWeapons, "ALL WEAPONS", false},
    {Cheat::FullAmmo, "FULL AMMO", false},
    {Cheat::UnlimitedAmmo, "UNLIMITED AMMO", true},
    {Cheat::FullHealth, "FULL HEALTH", false},
    {Cheat::FullArmor, "FULL ARMOR", false},
    {Cheat::AllKeys, "ALL KEYS", false},
    {Cheat::Inventory, "INVENTORY", false},
    {Cheat::FullMap, "FULL MAP", true},
    {Cheat::FreezeAI, "FREEZE AI", true},
    {Cheat::Everything, "GIVE EVERYTHING", false},
    {Cheat::ItemsWeaponsKeys, "ITEMS, WEAPONS, KEYS", false},
};
static_assert(sizeof(cheatRows) / sizeof(cheatRows[0]) == AndroidCheatCount,
              "Every shared semantic cheat must have exactly one descriptor");
constexpr bool orderedCheatRows()
{
    for (int i = 0; i < AndroidCheatCount; ++i)
        if (static_cast<int>(cheatRows[i].id) != i) return false;
    return true;
}
static_assert(orderedCheatRows(), "Shared cheat row order and semantic IDs must agree");
}

const AndroidCheatDescriptor *AndroidCheatGet(AndroidCheat id)
{
    return AndroidCheatBit(id) ? &cheatRows[static_cast<unsigned>(id)] : nullptr;
}

int AndroidCheatRows(AndroidCheatMask supported, const AndroidCheatDescriptor **rows, int capacity)
{
    if (!rows || capacity <= 0) return 0;
    int count = 0;
    for (auto const &row : cheatRows)
        if (supported & AndroidCheatBit(row.id))
        {
            rows[count++] = &row;
            if (count == capacity) break;
        }
    return count;
}

bool AndroidCheatInvoke(AndroidCheatMask supported, AndroidCheat id, void *context,
                        AndroidCheatAllowed allowed, AndroidCheatExecute execute)
{
    return (supported & AndroidCheatBit(id)) && allowed && execute &&
           allowed(context, id) && execute(context, id);
}

const char *AndroidMenuTextureFilterName(int index)
{
    static constexpr const char *names[AndroidMenuTextureFilterCount] = {
        "Nearest", "Bilinear", "Nearest mipmap", "Bilinear mipmap", "Nearest + mip blend", "Trilinear",
    };
    return names[index];
}

const char *AndroidMenuAnisotropyName(int index)
{
    static constexpr const char *names[AndroidMenuAnisotropyCount] = { "Off", "2x", "4x", "8x", "16x" };
    return names[index];
}

AndroidMenuMetrics AndroidMenuMeasure(int count, int32_t top, int32_t bottom, const void *context, AndroidMenuGetRow getRow)
{
    int32_t spacing = 0;
    if (bottom < 0)
    {
        int32_t height = 0;
        int visible = 0;
        for (int index = 0; index < count; ++index)
        {
            const auto row = getRow(context, index);
            if (!row.visible)
                continue;

            height += row.height;
            ++visible;
        }
        spacing = (-bottom - top - height) / std::max(visible - 1, 1);
    }

    int32_t position = 0;
    int32_t height = 0;
    for (int index = 0; index < count; ++index)
    {
        const auto row = getRow(context, index);
        if (!row.visible)
            continue;

        height = position + row.height;
        position = height + (spacing ? std::min(spacing, row.margin) : row.margin);
    }
    return { height, spacing };
}

int AndroidMenuMove(int count, int current, AndroidMenuMovement movement, const void *context, AndroidMenuIsRowActive isActive)
{
    if (count <= 0)
        return -1;

    const bool backward = movement == AndroidMenuMovement::Last || movement == AndroidMenuMovement::Previous;
    const int step = backward ? -1 : 1;
    if (movement == AndroidMenuMovement::First)
        current = -1;
    else if (movement == AndroidMenuMovement::Last)
        current = count;
    else if (current < 0 || current >= count)
        current = backward ? count : -1;

    for (int checked = 0; checked < count; ++checked)
    {
        current += step;
        if (current < 0)
            current = count - 1;
        else if (current >= count)
            current = 0;

        if (isActive(context, current))
            return current;
    }
    return -1;
}

int AndroidMenuPickRow(int count, int pressX, int pressY, int releaseX, int releaseY, const void *context, AndroidMenuGetHitBox getBox)
{
    auto pick = [&](int x,int y) {
        int result=-1, best=0x7fffffff;
        for (int i=0;i<count;++i)
        {
            auto const b=getBox(context,i);
            if (!b.active || x<b.left || x>=b.right || y<b.top || y>=b.bottom) continue;
            int const d=std::abs(2*y-b.top-b.bottom);
            if (d<best) { best=d; result=i; }
        }
        return result;
    };
    int const a=pick(pressX,pressY), b=pick(releaseX,releaseY);
    return a==b?a:-1;
}

int AndroidMenuSwipeRows(int pressX, int pressY, int releaseX, int releaseY)
{
    int const dx=releaseX-pressX, dy=releaseY-pressY;
    if (std::abs(dy)<12 || std::abs(dy)<=std::abs(dx)) return 0;
    int const steps=std::clamp(std::abs(dy)/14,1,6);
    return dy<0?steps:-steps;
}

int32_t AndroidMenuScrollToRow(int32_t scroll, int32_t top, int32_t bottom, int32_t rowTop, int32_t rowBottom)
{
    if (rowBottom - scroll > bottom)
        return rowBottom - bottom;
    if (rowTop - scroll < top)
        return rowTop - top;
    return scroll;
}

// The same bounds are used by painting and pointer hit testing. Keep the
// selected row inside the viewport, even in long lists on touch devices.
AndroidMenuHitBox AndroidMenuListRow(int count, int current, int index, const void *context, AndroidMenuIsRowActive visible)
{
    constexpr int top=40, bottom=184, rowHeight=14, capacity=(bottom-top)/rowHeight;
    if (!visible || index<0 || index>=count || !visible(context,index)) return {};
    int total=0, rank=0, selected=0;
    for (int i=0;i<count;++i)
    {
        if (!visible(context,i)) continue;
        if (i==index) rank=total;
        if (i==current) selected=total;
        ++total;
    }
    int const start=std::clamp(selected-capacity/2,0,std::max(0,total-capacity));
    if(rank<start || rank>=start+capacity) return {};
    int const inset=std::max(0,(bottom-top-total*rowHeight)/2);
    int const y=top+inset+(rank-start)*rowHeight;
    return {26,y,294,y+rowHeight,true};
}

void AndroidMenuDrawList(int count, int current, void *context, AndroidMenuIsRowActive visible, AndroidMenuDrawRow draw)
{
    if (!draw || !visible) return;
    for (int i=0;i<count;++i)
    {
        auto box=AndroidMenuListRow(count,current,i,context,visible);
        if(box.active) draw(context,i,box,i==current);
    }
}

int32_t AndroidMenuAdvanceRow(int32_t height,int32_t margin,int32_t spacing)
{
    return height+(!spacing?margin:std::min(spacing,margin));
}

namespace {
constexpr int menuTop=40,menuBottom=184,menuRowHeight=14;
std::mutex menuPointerMutex;
std::deque<AndroidMenuPointer> menuPointers;
int menuRowCount(int n,const void *context,AndroidMenuIsRowActive visible)
{
    int total=0;for(int i=0;visible&&i<n;++i)total+=visible(context,i);return total;
}
int menuRowRank(int n,int row,const void *context,AndroidMenuIsRowActive visible)
{
    int rank=0;for(int i=0;visible&&i<n;++i)if(visible(context,i)){if(i==row)return rank;++rank;}return -1;
}
}
void AndroidMenuDragBegin(AndroidMenuDragState &s,int x,int y)
{
    s.origin=s.offset;s.pressX=x;s.pressY=y;s.active=true;s.dragged=false;
}
bool AndroidMenuDragMove(AndroidMenuDragState &s,int x,int y,int maxOffset)
{
    if(!s.active)return false;
    int const dx=x-s.pressX,dy=y-s.pressY;
    if(!s.dragged && std::abs(dy)>=5 && std::abs(dy)>std::abs(dx))s.dragged=true;
    if(s.dragged)s.offset=std::clamp(s.origin-dy,0,std::max(0,maxOffset));
    return s.dragged;
}
bool AndroidMenuDragEnd(AndroidMenuDragState &s,int x,int y,int maxOffset)
{
    AndroidMenuDragMove(s,x,y,maxOffset);
    bool const moved=s.active&&s.dragged;s.active=false;s.dragged=false;return moved;
}
double AndroidMenuSliderFraction(int x,int left,int right)
{
    return right>left?std::clamp(double(x-left)/double(right-left),0.,1.):0.;
}
int AndroidMenuSliderStepAt(int x,int left,int right,int maxStep)
{
    return int(std::lround(AndroidMenuSliderFraction(x,left,right)*std::max(0,maxStep)));
}
AndroidMenuSliderTrack AndroidMenuSliderLayout(AndroidMenuHitBox row,AndroidMenuSliderRange range)
{
    int const left=row.left+134,right=row.right-48;
    int const knob=left+int(std::lround(double(right-left)*std::clamp(range.step,0,std::max(0,range.maxStep))/std::max(1,range.maxStep)));
    return {left,right,(row.top+row.bottom)/2,knob};
}
AndroidMenuGestureResult AndroidMenuListGesture(AndroidMenuDragState &s,int phase,int x,int y,int count,
    int maxOffset,bool allowBack,const void *context,AndroidMenuGetHitBox getBox,AndroidMenuGetSlider getSlider)
{
    if(phase==3){s.active=false;s.dragged=false;s.sliderRow=-1;s.sliderDragging=false;return {};}
    if(phase==0){
        AndroidMenuDragBegin(s,x,y);s.sliderRow=-1;s.sliderDragging=false;
        int const row=AndroidMenuPickRow(count,x,y,x,y,context,getBox);
        if(getSlider&&row>=0){auto range=getSlider(context,row);auto track=AndroidMenuSliderLayout(getBox(context,row),range);
            if(range.maxStep>0 && x>=track.left-5 && x<=track.right+5)s.sliderRow=row;}
        return {};
    }
    if(!s.active)return {};
    if((phase==1||phase==2)&&s.sliderRow>=0&&getSlider){
        int const dx=std::abs(x-s.pressX),dy=std::abs(y-s.pressY);
        if(!s.sliderDragging&&dy>=5&&dy>dx)s.sliderRow=-1;
        else if(s.sliderDragging||(dx>=4&&dx>=dy)||(phase==2&&dx<15&&dy<5)){
            s.sliderDragging=true;
            int const row=s.sliderRow;auto range=getSlider(context,row);auto box=getBox(context,row);
            auto track=AndroidMenuSliderLayout(box,range);
            int const step=box.active&&range.maxStep>0?AndroidMenuSliderStepAt(x,track.left,track.right,range.maxStep):-1;
            if(phase==2){s.active=false;s.dragged=false;s.sliderRow=-1;s.sliderDragging=false;}
            return {row,false,false,step};
        }
        else if(phase==2)s.sliderRow=-1;
    }
    auto focus=[&](){return AndroidMenuGestureResult{AndroidMenuPickRow(count,x,y,x,y,context,getBox),false,false};};
    if(phase==1)return AndroidMenuDragMove(s,x,y,maxOffset)?focus():AndroidMenuGestureResult{};
    if(phase!=2)return {};
    int const px=s.pressX,py=s.pressY;
    bool const dragged=AndroidMenuDragEnd(s,x,y,maxOffset);s.sliderRow=-1;s.sliderDragging=false;
    if(dragged)return focus();
    if(std::abs(x-px)>=15 || std::abs(y-py)>=5)return {};
    if(allowBack && py>=menuBottom && y>=menuBottom)return {-1,false,true};
    int const row=AndroidMenuPickRow(count,px,py,x,y,context,getBox);
    return {row,row>=0,false};
}
int AndroidMenuListScrollMax(int n,const void *context,AndroidMenuIsRowActive visible)
{
    return std::max(0,menuRowCount(n,context,visible)*menuRowHeight-(menuBottom-menuTop));
}
int AndroidMenuListEnsureVisible(int n,int current,int scroll,const void *context,AndroidMenuIsRowActive visible)
{
    int rank=menuRowRank(n,current,context,visible);
    if(rank<0)return std::clamp(scroll,0,AndroidMenuListScrollMax(n,context,visible));
    int start=rank*menuRowHeight,end=start+menuRowHeight;
    if(start<scroll)scroll=start;
    if(end-scroll>menuBottom-menuTop)scroll=end-(menuBottom-menuTop);
    return std::clamp(scroll,0,AndroidMenuListScrollMax(n,context,visible));
}
AndroidMenuHitBox AndroidMenuListRowScrolled(int n,int index,int scroll,const void *context,AndroidMenuIsRowActive visible)
{
    int rank=menuRowRank(n,index,context,visible);if(rank<0)return {};
    int const total=menuRowCount(n,context,visible)*menuRowHeight;
    int const inset=std::max(0,(menuBottom-menuTop-total)/2);
    int const y=menuTop+inset+rank*menuRowHeight-std::clamp(scroll,0,AndroidMenuListScrollMax(n,context,visible));
    // Fully visible rows keep paint/hit geometry identical, without drawing over
    // game-specific title/footer. Rows move in logical pixels while held.
    if(y<menuTop||y+menuRowHeight>menuBottom)return {};
    return {26,y,294,y+menuRowHeight,true};
}
void AndroidMenuDrawListScrolled(int n,int current,int scroll,void *context,AndroidMenuIsRowActive visible,AndroidMenuDrawRow draw)
{
    if(!draw||!visible)return;
    for(int i=0;i<n;++i){auto box=AndroidMenuListRowScrolled(n,i,scroll,context,visible);if(box.active)draw(context,i,box,i==current);}
}
void AndroidMenuPushPointer(AndroidMenuPointer event)
{
    if(event.phase<0||event.phase>3||!std::isfinite(event.x)||!std::isfinite(event.y))return;
    std::lock_guard<std::mutex> lock(menuPointerMutex);
    if(event.phase==1 && !menuPointers.empty() && menuPointers.back().phase==1)menuPointers.back()=event;
    else {if(menuPointers.size()>=64){menuPointers.clear();menuPointers.push_back({3,0,0});}menuPointers.push_back(event);}
}
bool AndroidMenuTakePointer(AndroidMenuPointer &event)
{
    std::lock_guard<std::mutex> lock(menuPointerMutex);
    if(menuPointers.empty())return false;
    event=menuPointers.front();menuPointers.pop_front();return true;
}
void AndroidMenuClearPointers()
{
    std::lock_guard<std::mutex> lock(menuPointerMutex);menuPointers.clear();
}

namespace {
std::mutex saveNameLock;
int saveNameSequence=0,saveNameRequest=0,saveNameLimit=79;
bool saveNameAllowEmpty=false;
AndroidMenuSaveNameResult saveNameResult;
}
AndroidMenuHitBox AndroidMenuSaveSlotRow(int index,int count,bool enabled)
{
    if(index<0||index>=count||count>10)return {};
    int const top=49+13*index;
    return {185,top,306,top+13,enabled};
}
int AndroidMenuBeginSaveName() { return AndroidMenuBeginSaveName(79, false); }
int AndroidMenuBeginSaveName(int maxLength, bool allowEmpty)
{
    std::lock_guard<std::mutex> lock(saveNameLock);
    if(saveNameSequence>=0x7ffffffe)saveNameSequence=0;
    saveNameRequest=++saveNameSequence;saveNameResult={};
    saveNameLimit=std::clamp(maxLength,1,79);saveNameAllowEmpty=allowEmpty;
    return saveNameRequest;
}
bool AndroidMenuSaveNamePending(int request)
{
    std::lock_guard<std::mutex> lock(saveNameLock);
    return request>0 && request==saveNameRequest && saveNameResult.status==0;
}
bool AndroidMenuAbortSaveName(int request)
{
    std::lock_guard<std::mutex> lock(saveNameLock);
    if(request<=0 || request!=saveNameRequest)return false;
    saveNameResult={-1,{}};
    return true;
}
void AndroidMenuUpdateSaveName(int request,const char *name)
{
    std::lock_guard<std::mutex> lock(saveNameLock);
    if(request<=0||request!=saveNameRequest||saveNameResult.status||!name)return;
    int n=0;for(auto p=(unsigned char const*)name;*p&&n<saveNameLimit;++p)if(*p>=32&&*p<=126)saveNameResult.name[n++]=char(*p);
    saveNameResult.name[n]=0;
}
void AndroidMenuSubmitSaveName(int request,const char *name,bool accepted)
{
    std::lock_guard<std::mutex> lock(saveNameLock);
    if(request<=0||request!=saveNameRequest||saveNameResult.status)return;
    if(!accepted||!name){saveNameResult.status=-1;return;}
    int n=0;for(auto p=(unsigned char const*)name;*p&&n<saveNameLimit;++p){
        if(*p>=32&&*p<=126&&(n||*p!=' '))saveNameResult.name[n++]=char(*p);
    }
    while(n>0&&saveNameResult.name[n-1]==' ')--n;
    saveNameResult.name[n]=0;saveNameResult.status=(n||saveNameAllowEmpty)?1:-1;
}
AndroidMenuSaveNameResult AndroidMenuPollSaveName(int request)
{
    std::lock_guard<std::mutex> lock(saveNameLock);
    if(request<=0||request!=saveNameRequest)return {-1,{}};
    auto result=saveNameResult;
    if(result.status){saveNameRequest=0;saveNameResult={};}
    return result;
}
