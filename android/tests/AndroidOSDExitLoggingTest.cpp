// Host harness: compile real extracted engineLogCallback and original Loguru
// using a minimal console and allocator stub. No renderer or device required.
#include "compat.h"
#include "log.h"
#include <atomic>
#include <cassert>
#include <thread>
#include <fstream>
#include <string>
#define __ANDROID__ 1
#define Bstrlen strlen
#define Balloca _alloca
#define Bsnprintf snprintf
#define UNREFERENCED_PARAMETER(x) (void)(x)
struct Console {
    struct { int errfmtlen=6; const char *warnfmt="WARN:"; const char *errorfmt="ERROR:"; } draw;
};
static Console *osd=nullptr;
static bool windowOpen=true;
static std::atomic<int> windowLines{0},consoleLines{0},otherLines{0};
bool g_useLogCallback=true;
static int startwin_isopen(){return windowOpen;}
static void initputs(const char *s){(void)s;++windowLines;}
static void OSD_Puts(const char *s){assert(osd);assert(*s);++consoleLines;}
#include "callback.inc"

int main(int argc,char **argv)
{
    loguru::Options opts;
    opts.verbosity_flag=nullptr;
    loguru::g_preamble=false;
    loguru::init(argc,argv,opts);
    assert(loguru::add_file("exit.log",loguru::Truncate,loguru::Verbosity_MAX));
    loguru::add_callback("other",[](void*,const loguru::Message&){++otherLines;},nullptr,loguru::Verbosity_MAX);
    loguru::add_callback(CB_ENGINE,engineLogCallback,nullptr,loguru::Verbosity_MAX);
    LOG_F(INFO,"startup before OSD");
    assert(windowLines==1 && consoleLines==0);
    osd=new Console;
    windowOpen=false;
    LOG_F(WARNING,"running with OSD");
    assert(consoleLines==1);
    std::atomic<bool> ready{false},keep{true};
    std::thread worker([&]{
        while(keep.load()){LOG_F(INFO,"worker");ready=true;std::this_thread::yield();}
    });
    while(!ready.load())std::this_thread::yield();
    // Exact fixed shutdown order: remove only the OSD sink while it is valid,
    // then allow destruction and post-OSD exit diagnostics with file/stderr intact.
    assert(loguru::remove_callback(CB_ENGINE));
    auto count=consoleLines.load();auto *old=osd;osd=nullptr;delete old;
    LOG_F(ERROR,"SAF engine exit: 0");
    keep=false;worker.join();loguru::flush();
    assert(consoleLines==count && otherLines>2);
    std::ifstream f("exit.log");std::string log((std::istreambuf_iterator<char>(f)),{});
    assert(log.find("SAF engine exit: 0")!=std::string::npos);
    // Registration on a new engine launch is unaffected.
    osd=new Console;loguru::add_callback(CB_ENGINE,engineLogCallback,nullptr,loguru::Verbosity_MAX);
    LOG_F(INFO,"next launch");assert(consoleLines==count+1);
    assert(loguru::remove_callback(CB_ENGINE));delete osd;osd=nullptr;
    puts("OSD exit logging regression passed");
}
