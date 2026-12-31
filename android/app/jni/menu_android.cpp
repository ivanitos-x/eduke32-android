#include "android_runtime_options.h"
#include "android_menu_runtime.h"
#include "android_sdl_key_event.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <jni.h>
#include <SDL.h>
#include <SDL_system.h>

extern "C" int AndroidPushKeyEvent(int down, int scancode)
{
    SDL_Event event{};
    event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    event.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    event.key.keysym.scancode = static_cast<SDL_Scancode>(scancode);
    event.key.keysym.sym = SDL_GetKeyFromScancode(event.key.keysym.scancode);
    return SDL_PushEvent(&event);
}

namespace
{
std::atomic<int> pendingRenderer{-1};

struct GameActivity
{
    JNIEnv *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    jobject activity = env ? static_cast<jobject>(SDL_AndroidGetActivity()) : nullptr;
    jclass type = activity ? env->GetObjectClass(activity) : nullptr;

    ~GameActivity()
    {
        if (type)
            env->DeleteLocalRef(type);
        if (activity)
            env->DeleteLocalRef(activity);
        if (env && env->ExceptionCheck())
        {
            env->ExceptionClear();
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Android video menu call failed");
        }
    }

    jmethodID method(const char *name, const char *signature) const
    {
        return type ? env->GetMethodID(type, name, signature) : nullptr;
    }

    void set(const char *name, int value) const
    {
        if (auto id = method(name, "(I)V"))
            env->CallVoidMethod(activity, id, static_cast<jint>(value));
    }
};
}

int AndroidMenuFrameRates(int *rates, int capacity)
{
    if (capacity <= 0)
        return 0;

    const GameActivity game;
    if (auto method = game.method("getMenuFrameRates", "()[I"))
    {
        auto values = static_cast<jintArray>(game.env->CallObjectMethod(game.activity, method));
        if (values)
        {
            const int count = std::min(capacity, game.env->GetArrayLength(values));
            game.env->GetIntArrayRegion(values, 0, count, rates);
            game.env->DeleteLocalRef(values);
            if (count > 0 && !game.env->ExceptionCheck())
                return count;
        }
    }
    rates[0] = 60;
    return 1;
}

int AndroidMenuCurrentRefreshRate()
{
    const GameActivity game;
    if (auto method = game.method("getMenuCurrentRefreshRate", "()I"))
    {
        const int rate = game.env->CallIntMethod(game.activity, method);
        if (rate >= 30 && rate <= 1000)
            return rate;
    }
    return 60;
}

void AndroidMenuSelectFrameRate(int rate)
{
    GameActivity{}.set("setMenuFrameRate", rate);
}

void AndroidMenuSelectRenderer(int current, int mode)
{
    if (mode == current || (mode != 0 && mode != 2 && mode != 3))
        return;
    int empty = -1;
    pendingRenderer.compare_exchange_strong(empty, mode);
}

int AndroidMenuTakeRenderer()
{
    int request = pendingRenderer.exchange(-1);
    return request >= 16 ? request - 16 : request;
}

void AndroidMenuReportRenderer(int mode)
{
    GameActivity{}.set("onMenuRendererResult", mode);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeFpsLayout(JNIEnv *, jclass, jfloat x, jfloat y, jfloat size)
{
    AndroidSetFpsLayout(x, y, size);
}

// Requests are consumed on the game thread at an existing video-safe boundary.
// The Activity can cancel an unconsumed launcher request, never a menu action.
extern "C" JNIEXPORT jboolean JNICALL
Java_com_codex_eduke32_GameActivity_nativeLiveRenderer(JNIEnv *, jclass, jint mode, jboolean cancel)
{
    if (mode != 0 && mode != 2 && mode != 3) return JNI_FALSE;
    int expected = cancel ? mode + 16 : -1;
    return pendingRenderer.compare_exchange_strong(expected, cancel ? -1 : mode + 16);
}

namespace {
constexpr int diagnosticBit = 1, mp3Bit = 2, interactiveBit = 4, showUseBit = 8, bloodBit = 16;
std::mutex tapLock;
struct WorldTap { float x, y, capX, capY; Uint32 ticks; bool pending; };
WorldTap tap{};
std::atomic<int> runtimeFlags{mp3Bit};

void setOption(int bit, bool enabled)
{
    int const old = enabled ? runtimeFlags.fetch_or(bit) : runtimeFlags.fetch_and(~bit);
    int const next = enabled ? old | bit : old & ~bit;
    if (old != next) GameActivity{}.set("setRuntimeOptions", next);
}
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeRuntimeOptions(JNIEnv *, jclass, jboolean diagnostics, jboolean mp3, jint options)
{
    int flags = mp3 ? mp3Bit : 0;
#if DIAGNOSTICS
    if (diagnostics) flags |= diagnosticBit;
#endif
    runtimeFlags.store(flags | (options & (interactiveBit | showUseBit | bloodBit)));
    std::lock_guard<std::mutex> guard(tapLock);
    tap.pending = false;
}

bool AndroidInteractiveEnabled() { return (runtimeFlags.load() & interactiveBit) != 0; }
bool AndroidShowUseEnabled() { return (runtimeFlags.load() & showUseBit) != 0; }
bool AndroidBloodLightsEnabled() { return (runtimeFlags.load() & bloodBit) != 0; }
void AndroidSetInteractive(bool enabled) { setOption(interactiveBit, enabled); }
void AndroidSetShowUse(bool enabled) { setOption(showUseBit, enabled); }
void AndroidSetBloodLights(bool enabled) { setOption(bloodBit, enabled); }

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeWorldTap(JNIEnv *, jclass, jfloat x, jfloat y, jfloat capX, jfloat capY)
{
    std::lock_guard<std::mutex> guard(tapLock);
    tap = {x, y, capX, capY, SDL_GetTicks(), AndroidInteractiveEnabled() && x >= 0 && x < 1 && y >= 0 && y < 1};
}

bool AndroidTakeWorldTap(float *x, float *y)
{
    float capX,capY;
    return AndroidTakeWorldTap(x,y,&capX,&capY);
}

bool AndroidTakeWorldTap(float *x, float *y, float *capX, float *capY)
{
    std::lock_guard<std::mutex> guard(tapLock);
    if (!tap.pending) return false;
    tap.pending = false;
    if (!AndroidInteractiveEnabled() || SDL_GetTicks() - tap.ticks > 200) return false;
    *x = tap.x;
    *y = tap.y;
    *capX = tap.capX;
    *capY = tap.capY;
#if DIAGNOSTICS
    if (AndroidDiagnosticsEnabled()) SDL_Log("Interactive world tap accepted x=%.3f y=%.3f", *x, *y);
#endif
    return true;
}

bool AndroidMusicMp3Enabled() { return (runtimeFlags.load() & mp3Bit) != 0; }
void AndroidSetMusicMp3(bool enabled) { setOption(mp3Bit, enabled); }

#if DIAGNOSTICS
bool AndroidDiagnosticsEnabled() { return (runtimeFlags.load(std::memory_order_relaxed) & diagnosticBit) != 0; }
void AndroidSetDiagnostics(bool enabled) { setOption(diagnosticBit, enabled); }

void AndroidReportDisplay(const char *gpu, int renderer, int width, int height, int fps, int hz)
{
    GameActivity game;
    if (auto id = game.method("updateDiagnostics", "(Ljava/lang/String;IIIII)V"))
    {
        auto name = game.env->NewStringUTF(gpu ? gpu : "");
        if (!name) return;
        game.env->CallVoidMethod(game.activity, id, name, renderer, width, height, fps, hz);
        game.env->DeleteLocalRef(name);
    }
}

void AndroidReportTileInspector(const char *line, const char *caption, int width, int height, const uint32_t *argb)
{
    GameActivity game;
    if (auto id = game.method("updateTileInspector", "(Ljava/lang/String;Ljava/lang/String;II[I)V"))
    {
        auto text = game.env->NewStringUTF(line ? line : "");
        auto title = game.env->NewStringUTF(caption ? caption : "");
        jintArray data = nullptr;
        if (argb && width > 0 && height > 0 && width <= 96 && height <= 96) {
            data = game.env->NewIntArray(width*height);
            if (data)
                game.env->SetIntArrayRegion(data, 0, width*height, reinterpret_cast<const jint *>(argb));
        }
        if (text && title && !game.env->ExceptionCheck())
            game.env->CallVoidMethod(game.activity, id, text, title, width, height, data);
        if (data) game.env->DeleteLocalRef(data);
        if (title) game.env->DeleteLocalRef(title);
        if (text) game.env->DeleteLocalRef(text);
    }
}
#endif

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeMenuPointer(JNIEnv *,jclass,jint phase,jfloat x,jfloat y)
{
    AndroidMenuPushPointer({phase,x,y});
}

// Native games keep their save file logic. Android owns text entry and
// delivers exactly one confirmed name or cancellation back to the game thread.
int AndroidMenuRequestSaveName(const char *initial,bool overwrite,int maxLength)
{
    return AndroidMenuRequestSaveName(initial,overwrite,maxLength,false);
}
int AndroidMenuRequestSaveName(const char *initial,bool overwrite,int maxLength,bool allowEmpty)
{
    int const request=AndroidMenuBeginSaveName(maxLength,allowEmpty);
    AndroidMenuUpdateSaveName(request,initial?initial:"");
    // Use the broker's bounded ASCII draft, including old non-ASCII slot names.
    auto const draft=AndroidMenuPollSaveName(request);
    if(draft.status)return request;
    GameActivity game;
    if(auto method=game.method("beginInlineSaveName","(ILjava/lang/String;ZI)V")){
        auto name=game.env->NewStringUTF(draft.name);
        if(name){game.env->CallVoidMethod(game.activity,method,request,name,jboolean(overwrite),jint(maxLength));
            game.env->DeleteLocalRef(name);
            if(!game.env->ExceptionCheck())return request;}
    }
    AndroidMenuSubmitSaveName(request,nullptr,false);return request;
}
void AndroidMenuCancelSaveName(int request)
{
    if(request<=0)return;
    // An invalidated menu/slot owner must not consume an earlier accepted UI result.
    AndroidMenuAbortSaveName(request);
    GameActivity game;
    if(auto method=game.method("cancelInlineSaveName","(I)V"))
        game.env->CallVoidMethod(game.activity,method,jint(request));
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_codex_eduke32_GameActivity_nativeSaveNamePending(JNIEnv *,jclass,jint request)
{
    return AndroidMenuSaveNamePending(request);
}
extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeSaveNameChanged(JNIEnv *env,jclass,jint request,jstring name)
{
    auto chars=name?env->GetStringUTFChars(name,nullptr):nullptr;
    if(chars){AndroidMenuUpdateSaveName(request,chars);env->ReleaseStringUTFChars(name,chars);}
}
extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeSaveNameResult(JNIEnv *env,jclass,jint request,jstring name,jboolean accepted)
{
    auto chars=name?env->GetStringUTFChars(name,nullptr):nullptr;
    AndroidMenuSubmitSaveName(request,chars,accepted);
    if(chars)env->ReleaseStringUTFChars(name,chars);
}
void AndroidMenuTextKeyboard(bool enabled){if(enabled)SDL_StartTextInput();else SDL_StopTextInput();}
