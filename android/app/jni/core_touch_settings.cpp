#include "android_touch_settings.h"
#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#if defined(_WIN32)
// Test host counterpart; production Android uses the existing proven POSIX writer.
#define NOMINMAX
#include <windows.h>
#include <io.h>
#else
#include "android_atomic_file.h"
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace CoreInput {
namespace {
constexpr char inversionTag[]="touch-invert-v1";
bool valid(float value) { return value>=1.f && value<=9.f; }
Settings sanitized(Settings values)
{
    for(float *v:{&values.pitch,&values.yaw,&values.forward,&values.strafe})
        if(!valid(*v)) *v=5.f;
    return values;
}
float *axisValue(Settings &s, TouchAxis axis)
{
    switch(axis) {
    case TouchAxis::Forward:return &s.forward;
    case TouchAxis::Strafe:return &s.strafe;
    case TouchAxis::Pitch:return &s.pitch;
    case TouchAxis::Yaw:return &s.yaw;
    }
    return nullptr;
}
int skipSpace(std::FILE *file)
{
    int c;
    do { c=std::fgetc(file); } while(c!=EOF && std::isspace(static_cast<unsigned char>(c)));
    return c;
}
Load readTouchSettings(char const *path,TouchSettings &out)
{
    if(!path || !*path) return Load::Missing;
    auto *file=std::fopen(path,"r");
    if(!file) return errno==ENOENT?Load::Missing:Load::Invalid;
    TouchSettings candidate;
    auto &s=candidate.axes;
    bool ok=std::fscanf(file,"%f %f %f %f",&s.pitch,&s.yaw,&s.forward,&s.strafe)==4
        && valid(s.pitch)&&valid(s.yaw)&&valid(s.forward)&&valid(s.strafe);
    if(ok) {
        int const next=skipSpace(file);
        if(next!=EOF) {
            char tag[32]{}, value[8]{};
            ok=std::ungetc(next,file)!=EOF && std::fscanf(file,"%31s %7s",tag,value)==2
                && std::strcmp(tag,inversionTag)==0
                && (std::strcmp(value,"0")==0||std::strcmp(value,"1")==0)
                && skipSpace(file)==EOF;
            if(ok) candidate.invert=value[0]=='1'?TouchInvert::Inverted:TouchInvert::Normal;
        }
    }
    if(std::ferror(file))ok=false;
    if(std::fclose(file)!=0)ok=false;
    if(!ok)return Load::Invalid;
    out=candidate;
    return Load::Ready;
}
bool writeTouchSettings(std::FILE *file,TouchSettings const &value)
{
    if(!writeSettings(file,value.axes,SettingsText::Exact))return false;
    return value.invert==TouchInvert::Unset || std::fprintf(file,"%s %d\n",inversionTag,int(value.invert))>0;
}
// Serialize upgraded writers across sessions/processes. The persistent empty lock
// file is deliberately not unlinked: removing it could split the lock inode.
class FileLease {
#if defined(_WIN32)
    HANDLE handle=INVALID_HANDLE_VALUE;
#else
    int fd=-1;
#endif
    bool locked=false;
public:
    explicit FileLease(std::string const &path) {
        std::string const lock=path+".lock";
#if defined(_WIN32)
        handle=CreateFileA(lock.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
            nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        OVERLAPPED region{};
        if(handle!=INVALID_HANDLE_VALUE)locked=LockFileEx(handle,LOCKFILE_EXCLUSIVE_LOCK,0,1,0,&region)!=0;
#else
        fd=::open(lock.c_str(),O_CREAT|O_RDWR|O_CLOEXEC,0600);
        if(fd>=0) {int rc;do {rc=flock(fd,LOCK_EX);}while(rc<0&&errno==EINTR);locked=rc==0;}
#endif
    }
    ~FileLease(){
#if defined(_WIN32)
        if(handle!=INVALID_HANDLE_VALUE){if(locked){OVERLAPPED region{};UnlockFileEx(handle,0,1,0,&region);}CloseHandle(handle);}
#else
        if(fd>=0)close(fd);
#endif
    }
    explicit operator bool()const{return locked;}
    FileLease(FileLease const&)=delete;
    FileLease &operator=(FileLease const&)=delete;
};
bool atomicWrite(std::string const &path,TouchSettings const &value)
{
#if defined(_WIN32)
    auto const cut=path.find_last_of("/\\");
    std::string const directory=cut==std::string::npos?".":path.substr(0,cut+1);
    char temp[MAX_PATH]{};
    if(!GetTempFileNameA(directory.c_str(),"tch",0,temp))return false;
    bool complete=false;
    if(auto *file=std::fopen(temp,"wb")) {
        complete=writeTouchSettings(file,value)&&!std::ferror(file)&&std::fflush(file)==0&&_commit(_fileno(file))==0;
        if(std::fclose(file)!=0)complete=false;
    }
    if(complete&&MoveFileExA(temp,path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    DeleteFileA(temp);return false;
#else
    return AndroidWriteFileAtomically(path.c_str(),[&](std::FILE *file){return writeTouchSettings(file,value);});
#endif
}
}
int touchSliderIndex(float value)
{
    return valid(value)?int(std::lround((value-1.f)*2.f)):8;
}
struct TouchSettingsOwner::Impl {
    std::mutex io, data;
    std::string path;
    Settings fallback{};
    TouchSettings current{};
    Load source=Load::Missing;
    void publish(TouchSettings const &s,Load status) {
        std::lock_guard<std::mutex> lock(data);current=s;source=status;
    }
    template<class Change> TouchEdit edit(Change change) {
        std::lock_guard<std::mutex> guard(io);
        if(path.empty())return TouchEdit::Unavailable;
        FileLease lease(path);
        if(!lease)return TouchEdit::Unavailable;
        TouchSettings latest{fallback,TouchInvert::Unset};
        Load const status=readTouchSettings(path.c_str(),latest);
        if(status==Load::Invalid)return TouchEdit::Invalid;
        // A disappeared existing file requires a fresh explicit session open.
        if(status==Load::Missing && source==Load::Ready)return TouchEdit::Unavailable;
        auto const result=change(latest);
        if(result==TouchEdit::Invalid)return result;
        if(result==TouchEdit::Unchanged) {publish(latest,status);return result;}
        if(!atomicWrite(path,latest))return TouchEdit::Unavailable;
        publish(latest,Load::Ready);return TouchEdit::Applied;
    }
};
TouchSettingsOwner::TouchSettingsOwner():impl(new Impl){}
TouchSettingsOwner::~TouchSettingsOwner(){delete impl;}
Load TouchSettingsOwner::open(char const *path,Settings const &legacyFallback)
{
    std::lock_guard<std::mutex> guard(impl->io);
    impl->path=path?path:"";
    impl->fallback=sanitized(legacyFallback);
    TouchSettings loaded{impl->fallback,TouchInvert::Unset};
    Load const status=readTouchSettings(impl->path.c_str(),loaded);
    impl->publish(loaded,status);
    return status;
}
TouchSettings TouchSettingsOwner::snapshot()const
{
    std::lock_guard<std::mutex> lock(impl->data);return impl->current;
}
TouchEdit TouchSettingsOwner::setStep(TouchAxis axis,int index)
{
    if(unsigned(axis)>unsigned(TouchAxis::Yaw)||index<0||index>=TouchSliderSteps)return TouchEdit::Invalid;
    return impl->edit([=](TouchSettings &s){
        float *v=axisValue(s.axes,axis);if(!v)return TouchEdit::Invalid;
        float const next=1.f+.5f*index;if(*v==next)return TouchEdit::Unchanged;
        *v=next;return TouchEdit::Applied;
    });
}
TouchEdit TouchSettingsOwner::step(TouchAxis axis,int direction)
{
    if(unsigned(axis)>unsigned(TouchAxis::Yaw)||(direction!=-1&&direction!=1))return TouchEdit::Invalid;
    return impl->edit([=](TouchSettings &s){
        float *v=axisValue(s.axes,axis);if(!v)return TouchEdit::Invalid;
        int const index=std::clamp(touchSliderIndex(*v)+direction,0,TouchSliderSteps-1);
        float const next=1.f+.5f*index;if(*v==next)return TouchEdit::Unchanged;
        *v=next;return TouchEdit::Applied;
    });
}
TouchEdit TouchSettingsOwner::setInvert(TouchInvert value)
{
    if(value!=TouchInvert::Unset&&value!=TouchInvert::Normal&&value!=TouchInvert::Inverted)return TouchEdit::Invalid;
    return impl->edit([=](TouchSettings &s){if(s.invert==value)return TouchEdit::Unchanged;s.invert=value;return TouchEdit::Applied;});
}
}
