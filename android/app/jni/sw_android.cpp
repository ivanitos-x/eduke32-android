#include "android_host.h"
#include "build.h"
#include "control.h"
#include "common_game.h"
#include "crc32.h"
#include "game.h"
#include "menus.h"
#include "demo.h"
#include "in_android.h"
#include "vfs.h"
#include "android_core_input.h"
#include "android_atomic_file.h"
#include <SDL.h>
#include <jni.h>
#include <SDL_system.h>
#include <atomic>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdarg>
#include <time.h>
#include <sys/syscall.h>
#include <vector>
#include <cmath>
#include <dirent.h>
#include <fstream>
#include <string>
#include <strings.h>
#include <unistd.h>

extern "C" int eduke32_android_main(int argc, char const *argv[]);
int32_t SW_CheckedBaseGroupFlags(uint32_t crc, int32_t size);

namespace {
std::atomic<int> touchMode{TOUCH_SCREEN_BLANK_TAP}, consoleShown{0};
CoreInput::Settings sensitivity;
std::string rtsPath, midiOverride, addonGroup;

std::string findFile(char const *folder, char const *name)
{
    auto *dir = opendir(folder);
    if (!dir) return {};
    std::string result;
    while (auto *entry = readdir(dir))
        if (!strcasecmp(entry->d_name, name))
        {
            result = std::string(folder) + "/" + entry->d_name;
            break;
        }
    closedir(dir);
    return result;
}

int groupFlags(std::string const &path,bool wanton=false)
{
    std::ifstream group(path, std::ios::binary | std::ios::ate);
    int64_t const size = group.tellg();
    if (!group || size <= 16 || size > 64 * 1024 * 1024) return -1;
    group.seekg(0);
    char signature[12];
    group.read(signature, sizeof(signature));
    if (!group || memcmp(signature, "KenSilverman", sizeof(signature))) return -1;
    group.seekg(0);
    initcrc32table();
    uint32_t crc = 0;
    char block[8192];
    int64_t count = 0;
    while (group.read(block, sizeof(block)) || group.gcount())
    {
        auto const read = group.gcount();
        crc = Bcrc32(block, int(read), crc);
        count += read;
    }
    if(group.bad() || count!=size)return -1;
    if(wanton)return crc==0xA9AAA7B7u && size==48698128 ? GAMEFLAG_SWWD : -1;
    return SW_CheckedBaseGroupFlags(crc,int(size));
}

bool peekFile(std::string const &path,const char *magic,size_t n)
{
    if(path.empty() || n>16)return false;
    std::ifstream in(path,std::ios::binary);char bytes[16]{};
    return bool(in.read(bytes,n)) && !memcmp(bytes,magic,n);
}
bool packDragon(std::string const &dir,std::string const &target)
{
    static const char *const maps[]={"$AIRPORT.MAP","$BATH.MAP","$BOAT.MAP","$DMSHRIN.MAP","$DMWOODS.MAP","$GARDEN.MAP","$HIDTEMP.MAP","$NEWMINE.MAP","$OUTPOST.MAP","$PLAX1.MAP","$REFINER.MAP","$SHORE.MAP","$TANK.MAP","$VOLCANO.MAP","$WHIRL.MAP","TANK.MAP"};
    for(auto n:maps)if(!peekFile(findFile(dir.c_str(),n),"\x07\0\0\0",4))return false;
    for(auto n:{"TILES021.ART","TILES022.ART","TILES023.ART"})if(!peekFile(findFile(dir.c_str(),n),"\x01\0\0\0",4))return false;
    if(findFile(dir.c_str(),"ZFCIN.ANM").empty() || findFile(dir.c_str(),"ZC1.VOC").empty())return false;
    struct Entry{std::string name,path;uint32_t size;};std::vector<Entry> entries;
    uint64_t bytes=0;
    DIR *folder=opendir(dir.c_str());if(!folder)return false;
    bool valid=true;
    while(auto *e=readdir(folder))
    {
        std::string n=e->d_name;
        auto dot=n.rfind('.');if(dot==std::string::npos)continue;
        std::string ext=n.substr(dot);
        if(strcasecmp(ext.c_str(),".MAP") && strcasecmp(ext.c_str(),".VOC") &&
            strcasecmp(ext.c_str(),".ART") && strcasecmp(ext.c_str(),".ANM"))continue;
        if(n.size()>12 || n.find('/')!=std::string::npos || entries.size()>=128){valid=false;break;}
        auto path=dir+"/"+n;
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        int64_t const size=in.tellg();
        if(!in || size<=0 || size>32*1024*1024 || (bytes+=size)>64*1024*1024){valid=false;break;}
        for(char &c:n)c=toupper((unsigned char)c);
        entries.push_back({n,path,uint32_t(size)});
    }
    closedir(folder);
    if(!valid || entries.size()<72)return false;
    std::sort(entries.begin(),entries.end(),[](const Entry &a,const Entry &b){return a.name<b.name;});
    for(size_t i=1;i<entries.size();++i)if(entries[i-1].name==entries[i].name)return false;
    return AndroidWriteFileAtomically(target.c_str(),[&](FILE *out){
        auto number=[&](uint32_t v){uint8_t b[]={uint8_t(v),uint8_t(v>>8),uint8_t(v>>16),uint8_t(v>>24)};return fwrite(b,1,4,out)==4;};
        if(fwrite("KenSilverman",1,12,out)!=12 || !number(uint32_t(entries.size())))return false;
        for(auto const &e:entries){
            char name[12]{};memcpy(name,e.name.data(),e.name.size());
            if(fwrite(name,1,12,out)!=12 || !number(e.size))return false;
        }
        char block[16384];
        for(auto const &e:entries){
            std::ifstream in(e.path,std::ios::binary);uint32_t left=e.size;
            while(left){auto n=std::min(left,uint32_t(sizeof(block)));if(!in.read(block,n)||fwrite(block,1,n,out)!=n)return false;left-=n;}
        }
        return true;
    });
}
bool validRts(std::string const &path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    int64_t const length = file.tellg();
    if (length < 12 || length > INT32_MAX) return false;
    auto integer = [&file] {
        uint8_t bytes[4]{};
        file.read(reinterpret_cast<char *>(bytes), sizeof(bytes));
        return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) | (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
    };
    file.seekg(0);
    char magic[4]{};
    file.read(magic, sizeof(magic));
    uint32_t const count = integer(), offset = integer();
    if (!file || memcmp(magic, "IWAD", sizeof(magic)) || !count || count > 4096
        || uint64_t(offset) + uint64_t(count) * 16 > uint64_t(length))
        return false;
    file.seekg(offset);
    for (uint32_t i = 0; i < count; ++i)
    {
        uint32_t const start = integer(), size = integer();
        if (!file || uint64_t(start) + size > uint64_t(length)) return false;
        file.ignore(8);
    }
    return bool(file);
}
}

// Close each checkpoint before entering driver code, even if loguru is not up yet.
void SW_StartupTrace(const char *format, ...)
{
#if DIAGNOSTICS
    char const *path = getenv("VOIDSW_STARTUP_LOG");
    if (!path || !*path) return;
    FILE *out = fopen(path, "a");
    if (!out) return;
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);
    fprintf(out, "%lld.%03ld tid=%ld ", (long long)now.tv_sec, now.tv_nsec / 1000000, syscall(SYS_gettid));
    va_list args;
    va_start(args, format);
    vfprintf(out, format, args);
    va_end(args);
    fputc('\n', out);
    fclose(out);
#else
    (void)format;
#endif
}

float SW_MenuSensitivity(int index,int delta)
{
    float *values[]={&sensitivity.forward,&sensitivity.strafe,&sensitivity.pitch,&sensitivity.yaw};
    if(unsigned(index)>=4) return 5.f;
    float &value=*values[index];
    if(delta)
    {
        float const old=value;
        value=clamp(value+0.5f*delta,1.f,9.f);
        const char *path=getenv("EDUKE32_TOUCH_SETTINGS");
        if(!path || !AndroidWriteFileAtomically(path,[&](FILE *out) {
            return fprintf(out,"%.1f %.1f %.1f %.1f\n",sensitivity.pitch,sensitivity.yaw,sensitivity.forward,sensitivity.strafe)>0;
        })) value=old;
    }
    return value;
}

const char *SW_AndroidAddonGroup() { return addonGroup.empty()?nullptr:addonGroup.c_str(); }
char *SW_AndroidMidiOverride() { return midiOverride.empty()?nullptr:midiOverride.data(); }

int AndroidLaunchShadowWarrior(int argc, char **argv)
{
    midiOverride.clear();
    addonGroup.clear();
    CoreInput::loadSettings(getenv("EDUKE32_TOUCH_SETTINGS"), sensitivity);
    SW_StartupTrace("SDL native entry argc=%d", argc);
    if (argc < 4 || strcmp(argv[1], "-android-sw-session") || argv[2][0] != '/' || argv[3][0] != '/')
        return 1;
    std::string const group = findFile(argv[2], "SW.GRP");
    int const flags = groupFlags(group);
    SW_StartupTrace("SW.GRP validation flags=%d", flags);
    if (flags < 0)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Shadow Warrior",
                                 "Select a folder containing an original Shadow Warrior SW.GRP.", nullptr);
        return 1;
    }
    if (chdir(argv[3]) != 0)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Shadow Warrior",
                                 "Could not open the Shadow Warrior profile.", nullptr);
        return 1;
    }
    setenv("SWGRP", group.c_str(), 1);
    SW_GameFlags = uint8_t(flags);
    rtsPath = findFile(argv[2], "SW.RTS");
    if (!rtsPath.empty() && !validRts(rtsPath))
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Shadow Warrior",
                                 "SW.RTS is present but is not a readable IWAD.", nullptr);
        return 1;
    }
    SW_StartupTrace("profile ready rts=%d", !rtsPath.empty());
    std::vector<char const *> arguments{ "voidsw", "-usecwd", "-nosetup", "-nologo" };
    extern char DemoName[15][16];
    int count = 0;
    memset(DemoName, 0, sizeof(DemoName));
    for (int i = 4; i < argc; ++i)
    {
        if(!strncmp(argv[i],"-android-sw-addon=",18))
        {
            std::string choice=argv[i]+18;
            if(!addonGroup.empty() || flags!=0)return 1;
            auto split=choice.find(':');
            if(split==std::string::npos)return 1;
            std::string id=choice.substr(0,split),path=choice.substr(split+1);
            if(path.empty() || path[0]!='/' || path.find("..")!=std::string::npos || path.size()>1024)return 1;
            if(id=="wanton" && groupFlags(path,true)==GAMEFLAG_SWWD)
            {addonGroup=path;SW_GameFlags|=GAMEFLAG_SWWD;}
            else if(id=="dragon")
            {
                std::string target=std::string(argv[3])+"/android-twin-dragon.grp";
                if(!packDragon(path,target)){SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Twin Dragon","Incomplete or invalid Twin Dragon resources.",nullptr);return 1;}
                addonGroup=target;SW_GameFlags|=GAMEFLAG_SWTD;
            }
            else {SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Shadow Warrior","Invalid add-on resources.",nullptr);return 1;}
            SW_StartupTrace("validated add-on flags=%d",SW_GameFlags);
        }
        else if (!strncmp(argv[i], "-android-sw-midi=", 17))
        {
            std::string name=argv[i]+17;
            if (name.empty() || name.size()>=240 || name[0]=='/' || name.find("..")!=std::string::npos ||
                name.find('\\')!=std::string::npos || name.size()<4 || strcasecmp(name.c_str()+name.size()-4,".mid"))
                return 1;
            std::ifstream midi(std::string(argv[2])+"/"+name,std::ios::binary);
            char signature[4]{};
            if (!midi.read(signature,sizeof(signature)) || memcmp(signature,"MThd",4)) return 1;
            midiOverride=name;
        }
        else if (!strncmp(argv[i], "-attract=", 9) && count < 14 && strlen(argv[i]+9) < 16)
            strcpy(DemoName[count++], argv[i]+9);
        else if (!strcmp(argv[i], "-map") && i+1 < argc && strlen(argv[i+1]) < 16)
        {
            arguments.push_back("-map");
            arguments.push_back(argv[++i]);
        }
        else if (!strncmp(argv[i], "-dp", 3) && strlen(argv[i]+3) < 16)
            arguments.push_back(argv[i]);
        else return 1;
    }
    arguments.push_back(nullptr);
    SDL_Log("Entering VoidSW with the selected SW.GRP and separate writable profile");
    // Keep the original group authoritative. Mount loose data only for a
    // requested loose map or demo. Android music opens its own scoped files.
    auto loose = [&](const char *name) {
        return access((std::string(argv[2]) + "/" + name).c_str(), R_OK) == 0;
    };
    bool mount = !midiOverride.empty();
    for (int i = 0; i < count; ++i) mount |= loose(DemoName[i]);
    if (arguments.size() == 6) mount |= loose(arguments[4] + 3);
    if (arguments.size() == 7) mount |= loose(arguments[5]);
    if (mount)
    {
        if (addsearchpath(argv[2]) < 0) return 1;
    }
    SW_StartupTrace("enter engine argc=%d attract=%d loose=%d", int(arguments.size()-1), count, mount);
    int const result = eduke32_android_main(int(arguments.size()-1), arguments.data());
    SW_StartupTrace("engine returned %d", result);
    return result;
}

void AndroidPublishTouchMode()
{
    static bool wasNamingSave = false;
    extern bool SW_SaveDialogPending();
    bool const namingSave = MenuInputMode != 0 && !SW_SaveDialogPending();
    if (wasNamingSave != namingSave)
    {
        if (namingSave) SDL_StartTextInput();
        else if (!consoleShown.load()) SDL_StopTextInput();
        wasNamingSave = namingSave;
    }
    int mode = TOUCH_SCREEN_GAME;
    if (consoleShown.load() || MenuInputMode) mode = TOUCH_SCREEN_CONSOLE;
    else if (UsingMenus) mode = TOUCH_SCREEN_MENU;
    else if (DemoPlaying) mode = TOUCH_SCREEN_BLANK_TAP;
    touchMode.store(mode);
}
int AndroidPublishedTouchMode() { return touchMode.load(); }
void AndroidSetConsoleShown(int shown) { consoleShown.store(shown); }

int AndroidKeyEvent(int down, int code, int)
{
    SDL_Event event{};
    event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    event.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    event.key.keysym.scancode = SDL_Scancode(code);
    event.key.keysym.sym = SDL_GetKeyFromScancode(SDL_Scancode(code));
    return SDL_PushEvent(&event);
}

void AndroidAction(int down, int action)
{
    if (action >= MENU_UP && action <= MENU_BACK)
    {
        static SDL_Scancode const keys[] = { SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT,
                                            SDL_SCANCODE_RIGHT, SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE };
        AndroidKeyEvent(down, keys[action - MENU_UP], 0);
    }
    else if (unsigned(action) < NUMGAMEFUNCTIONS)
        CoreInput::button(action, down != 0);
}

void AndroidMove(float strafe, float forward) { CoreInput::move(strafe, forward); }
void AndroidLook(float yaw, float pitch) { CoreInput::look(yaw, pitch, false); }
void AndroidLookJoystick(float yaw, float pitch) { CoreInput::look(yaw, pitch, true); }

void AndroidSWInitRts()
{
    extern void RTS_Init(char *);
    if (!rtsPath.empty())
    {
        int const previousSearchMode = pathsearchmode;
        pathsearchmode = 1;
        RTS_Init(rtsPath.data());
        pathsearchmode = previousSearchMode;
    }
}
void CONTROL_Android_PollDevices(ControlInfo *info)
{
    extern double elapsedInputTicks;
    // SW also polls between simulation ticks to update its camera.
    float const ticks = PedanticMode ? 1.f : clamp(float(elapsedInputTicks * (120. / synctics) / 1000.), 0.f, 1.f);
    auto const frame = CoreInput::poll(sensitivity.pitch, sensitivity.yaw, ticks);
    float side, forward;
    CoreInput::movement(&side, &forward);
    info->dx = lrintf(clamp(side * sensitivity.strafe / 5.f, -1.f, 1.f) * 32767.f);
    info->dz = -lrintf(clamp(forward * sensitivity.forward / 5.f, -1.f, 1.f) * 32767.f);
    info->dyaw = frame.yaw;
    info->dpitch = gs.MouseInvert ? -frame.pitch : frame.pitch;
    CONTROL_ButtonState = frame.held | frame.pressed;
}
void CONTROL_Android_ClearButton(int32_t action) { CoreInput::button(action, false); }
void AndroidResetButtons() { CoreInput::reset(); }
extern "C" void AndroidPauseGame(int paused)
{
    extern void AndroidReleaseInputs();
    if (paused) AndroidReleaseInputs();
}
void AndroidMapZoom(float) {}
void AndroidMapPan(float, float) {}
void AndroidMapRotate(float) {}
