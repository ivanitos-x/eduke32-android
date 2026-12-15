set(NBLOOD_REVISION af094bfa6b6f29df6ac45ab72138e92ac00ca583)
execute_process(COMMAND git -C "${NBLOOD_SOURCE_DIR}" rev-parse HEAD
    OUTPUT_VARIABLE upstream_revision OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT upstream_revision STREQUAL NBLOOD_REVISION)
    message(FATAL_ERROR "NBlood source must be checked out at ${NBLOOD_REVISION}")
endif()

set(blood_root "${NBLOOD_SOURCE_DIR}/source")
option(NBLOOD_POLYMER_PROBE "Build the experimental GL4ES renderer without exposing it in the launcher" OFF)
file(GLOB blood_engine CONFIGURE_DEPENDS "${blood_root}/build/src/*.cpp" "${blood_root}/build/src/*.c")
list(FILTER blood_engine EXCLUDE REGEX "/(build|config|rawinput|winlayer|sdlayer12|sdlkeytrans|startgtk[.]editor|startwin[.]editor|winbits|wiibits|gtkbits|dynamicgtk|animvpx|engine|glbuild|glsurface|mdsprite|polymer|polymost|tilepacker|voxmodel|sdlayer|baselayer)[.]cpp$")
file(GLOB blood_game CONFIGURE_DEPENDS "${blood_root}/blood/src/*.cpp")
list(FILTER blood_game EXCLUDE REGEX "/(m32[^/]*|mapedit|startgtk[.]game|startwin[.]game|winbits|config|controls|menu|gamemenu|mirrors|screen|sound|levels|view|blood)[.]cpp$")
file(GLOB blood_audio CONFIGURE_DEPENDS "${blood_root}/audiolib/src/*.cpp")
list(FILTER blood_audio EXCLUDE REGEX "/(music_external|music|driver_sf2|driver_alsa|driver_directsound|driver_winmm|driver_sdl|drivers|fx_man)[.]cpp$")
file(GLOB blood_controls CONFIGURE_DEPENDS "${blood_root}/mact/src/*.cpp")
list(FILTER blood_controls EXCLUDE REGEX "/control[.]cpp$")
file(GLOB blood_smacker CONFIGURE_DEPENDS "${blood_root}/libsmackerdec/src/*.cpp")
file(GLOB blood_imgui CONFIGURE_DEPENDS "${blood_root}/imgui/src/*.cpp")
list(FILTER blood_imgui EXCLUDE REGEX "/imgui_impl_(opengl3|win32)[.]cpp$")

# Upstream's Android defaults expect the old mobile frontend globals.
# Use SDL's desktop-mode query and upstream's default sample rate instead.
set(blood_config "${blood_root}/blood/src/config.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_config}")
file(READ "${blood_config}" blood_config_contents)
string(REPLACE "# include \"android.h\"" "" blood_config_contents "${blood_config_contents}")
string(REPLACE "#ifdef __ANDROID__\n    droidinput" "#if 0\n    droidinput" blood_config_contents "${blood_config_contents}")
string(REPLACE "#elif defined __ANDROID__\n    MixRate" "#elif 0\n    MixRate" blood_config_contents "${blood_config_contents}")
set(blood_config_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-config.cpp")
file(CONFIGURE OUTPUT "${blood_config_generated}" CONTENT "${blood_config_contents}" @ONLY)

set(blood_input "${blood_root}/blood/src/controls.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${blood_input}")
file(READ "${blood_input}" blood_input_contents)
string(REPLACE "CONTROL_GetInput(&info);" "CONTROL_GetInput(&info);\n    int touchYaw = 0, touchPitch = 0;\n    NBloodAndroidInput(touchYaw, touchPitch);" blood_input_contents "${blood_input_contents}")
string(REPLACE "        if (CONTROL_JoystickEnabled) // controller input" [=[
        // Touch axes are available independently of a connected controller.
        input.q16turn = fix16_sadd(input.q16turn, fix16_sdiv(fix16_from_float(scaleAdjustmentToInterval(touchYaw) / 16.f), F16(32)));
        input.q16mlook = fix16_sadd(input.q16mlook, fix16_sdiv(fix16_from_float(scaleAdjustmentToInterval(gMouseAimingFlipped ? touchPitch : -touchPitch) / 16.f), F16(128)));

        if (CONTROL_JoystickEnabled) // controller input]=] blood_input_contents "${blood_input_contents}")
set(blood_input_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-controls.cpp")
file(CONFIGURE OUTPUT "${blood_input_generated}" CONTENT "#include \"control.h\"\nvoid NBloodAndroidInput(int &yaw, int &pitch);\n${blood_input_contents}" @ONLY)

foreach(layer sdlayer baselayer engine)
    set(layer_source "${blood_root}/build/src/${layer}.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${layer_source}")
    file(READ "${layer_source}" layer_contents)
    if(layer STREQUAL "sdlayer")
        string(REPLACE "eduke32_android_main(int argc, char const *argv[])" "nblood_android_main(int argc, char *argv[])" layer_contents "${layer_contents}")
        string(REPLACE "            if (mobile_halted == 1)\n                G_Shutdown();\n\n            mobile_halted = 1;" "" layer_contents "${layer_contents}")
        string(REPLACE "        case SDL_APP_WILLENTERBACKGROUND:\n            mobile_halted = 1;" "        case SDL_APP_WILLENTERBACKGROUND:\n            AndroidUpdateMobileHalt(&mobile_halted, event->type);" layer_contents "${layer_contents}")
        string(REPLACE "        case SDL_APP_DIDENTERFOREGROUND:\n            mobile_halted = 0;" "        case SDL_APP_DIDENTERFOREGROUND:\n            AndroidUpdateMobileHalt(&mobile_halted, event->type);\n            nblood_resumed = true;" layer_contents "${layer_contents}")
        string(REPLACE "#ifdef __ANDROID__\n    if (mobile_halted) return 0;\n#endif\n" "" layer_contents "${layer_contents}")
        string(REPLACE "int mobile_halted = 0;" "extern \"C\" void AndroidUpdateMobileHalt(int *, Uint32);\nint mobile_halted = 0;\nbool nblood_resumed = false;" layer_contents "${layer_contents}")
        if(NBLOOD_POLYMER_PROBE)
            string(REPLACE "        SDL_GL_ATTRIBUTES(i, sdlayer_gl_attributes);" [=[
        SDL_GL_ResetAttributes();
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);]=] layer_contents "${layer_contents}")
            string(REPLACE "        gladLoadGLES2Loader(SDL_GL_GetProcAddress);" [=[
        if (nogl)
        {
            destroy_window_resources();
            return c > 8 ? -1 : videoSetMode(x, y, c, fs);
        }
        if (!AndroidLoadGL4ES(gladLoadGLLoader))
        {
            SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Could not load GL4ES OpenGL functions");
            nogl = 1;
        }]=] layer_contents "${layer_contents}")
            set(layer_contents "#include \"${EDUKE_ROOT}/source/build/include/android_gl4es.h\"\n${layer_contents}")
        endif()
        string(REPLACE "    if (SDL_MUSTLOCK(sdl_surface)) SDL_LockSurface(sdl_surface);" [=[
    if (!sdl_surface && sdl_window)
        sdl_surface = SDL_GetWindowSurface(sdl_window);
    if (!sdl_surface || !sdl_surface->pixels || !sdl_surface->format)
        return;
    if (SDL_MUSTLOCK(sdl_surface) && SDL_LockSurface(sdl_surface) < 0)
        return;]=] layer_contents "${layer_contents}")
        string(REPLACE "            gltexinvalidatetype(INVALIDATE_ALL);" "" layer_contents "${layer_contents}")
        string(REPLACE "#if !defined EDUKE32_IOS\n        case SDL_MOUSEMOTION:" [=[
#if !defined EDUKE32_IOS
        case SDL_FINGERDOWN:
        case SDL_FINGERMOTION:
        case SDL_FINGERUP:
        {
            static SDL_FingerID menuFinger;
            static bool menuFingerActive;
            if (NBloodAndroidUsesTouchControls())
            {
                menuFingerActive = false;
                break;
            }
            if (ev->type == SDL_FINGERDOWN)
            {
                if (menuFingerActive) break;
                menuFinger = ev->tfinger.fingerId;
                menuFingerActive = true;
            }
            if (!menuFingerActive || menuFinger != ev->tfinger.fingerId) break;
            bool const down = ev->type == SDL_FINGERDOWN;
            bool const up = ev->type == SDL_FINGERUP;
            AndroidTrackMenuPointer(g_mouseAbs, g_nbloodMenuPress,
                vec2_t{ Blrintf(ev->tfinger.x * xres), Blrintf(ev->tfinger.y * yres) }, down);
            if (down || up)
            {
                handleevents_updatemousestate(down ? SDL_PRESSED : SDL_RELEASED);
                g_nbloodMenuTouchPending = true;
            }
            if (up) menuFingerActive = false;
            break;
        }
        case SDL_MOUSEMOTION:
            if (ev->motion.which == SDL_TOUCH_MOUSEID) break;]=] layer_contents "${layer_contents}")
        string(REPLACE "        case SDL_MOUSEBUTTONUP:\n        {\n            int32_t j;" [=[
        case SDL_MOUSEBUTTONUP:
        {
            if (ev->button.which == SDL_TOUCH_MOUSEID) break;
            int32_t j;]=] layer_contents "${layer_contents}")
        set(layer_contents "#include \"${EDUKE_ROOT}/source/build/include/android_touch_input.h\"\nbool NBloodAndroidUsesTouchControls();\n${layer_contents}")
        string(REPLACE "int mobile_halted = 0;" "vec2_t g_nbloodMenuPress;\nbool g_nbloodMenuTouchPending;\nint mobile_halted = 0;" layer_contents "${layer_contents}")
    elseif(layer STREQUAL "engine")
        string(REPLACE "fix16_t __fastcall getq16angledelta(" "#include \"${EDUKE_ROOT}/source/build/include/android_angle_threadsafe.inc\"\nfix16_t __fastcall getq16angledelta("
            layer_contents "${layer_contents}")
        string(REPLACE "        if (videoGetRenderMode() == REND_POLYMOST)\n            PolymostProcessVoxels();"
            "        PolymostProcessVoxels();" layer_contents "${layer_contents}")
        string(APPEND layer_contents "\n#include \"${EDUKE_ROOT}/source/build/include/android_video_mode.inc\"\n")
    else()
        string(REPLACE "    if (!g_mouseEnabled || !appactive || !g_mouseInsideWindow || (osd && osd->flags & OSD_CAPTURE))\n        return 0;"
            "    if (!appactive || (osd && osd->flags & OSD_CAPTURE))\n        return 0;" layer_contents "${layer_contents}")
        string(REPLACE "        *stdout = *fp;\n        *stderr = *fp;" "#ifndef __ANDROID__\n        *stdout = *fp;\n        *stderr = *fp;\n#endif" layer_contents "${layer_contents}")
    endif()
    set(layer_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-${layer}.cpp")
    file(CONFIGURE OUTPUT "${layer_generated}" CONTENT "${layer_contents}" @ONLY)
    list(APPEND blood_android_engine "${layer_generated}")
endforeach()

foreach(source mact/src/control audiolib/src/driver_sdl audiolib/src/drivers audiolib/src/fx_man blood/src/menu blood/src/gamemenu blood/src/mirrors blood/src/screen blood/src/sound blood/src/levels blood/src/view blood/src/blood)
    set(source_path "${blood_root}/${source}.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source_path}")
    file(READ "${source_path}" source_contents)
    get_filename_component(source_name "${source}" NAME)
    if(source_name STREQUAL "menu")
        if(NBLOOD_POLYMER_PROBE)
            string(REPLACE "\"POLYMOST\"\n};" "\"POLYMOST\",\n    \"POLYMER\"\n};" source_contents "${source_contents}")
            string(REPLACE "    REND_POLYMOST\n};" "    REND_POLYMOST,\n    REND_POLYMER\n};" source_contents "${source_contents}")
            string(REPLACE "NULL, pzRendererStrings, 2, 0" "NULL, pzRendererStrings, 3, 0" source_contents "${source_contents}")
            string(REPLACE "i < 2; i++)\n    {\n        if (videoGetRenderMode() == nRendererValues[i])" "i < ARRAY_SIZE(nRendererValues); i++)\n    {\n        if (videoGetRenderMode() == nRendererValues[i])" source_contents "${source_contents}")
            string(REPLACE "    UNREFERENCED_PARAMETER(pItem);\n    resolution_t p = { xres" [=[
    UNREFERENCED_PARAMETER(pItem);
    int const current = videoGetRenderMode() == REND_CLASSIC ? 0 : videoGetRenderMode() == REND_POLYMER ? 3 : 2;
    int const selected = nRendererValues[itemOptionsDisplayModeRenderer.m_nFocus];
    AndroidMenuSelectRenderer(current, selected == REND_CLASSIC ? 0 : selected == REND_POLYMER ? 3 : 2);
    return;
    resolution_t p = { xres]=] source_contents "${source_contents}")
            string(REPLACE "    menuOptionsDisplayMode.Add(&itemOptionsDisplayModeResolution, true);" "" source_contents "${source_contents}")
            string(REPLACE [=[
    menuOptionsDisplayMode.Add(&itemOptionsDisplayModeRenderer, false);
#endif
    menuOptionsDisplayMode.Add(&itemOptionsDisplayModeFullscreen, false);
#ifdef USE_OPENGL
    menuOptionsDisplayMode.Add(&itemOptionsDisplayModeVSync, false);
#endif
    menuOptionsDisplayMode.Add(&itemOptionsDisplayModeFrameLimit, false);
    menuOptionsDisplayMode.Add(&itemOptionsDisplayModeApply, false);]=] [=[
#endif
    int videoItemCount;
    auto const *videoItems = AndroidMenuItems(AndroidMenuScreen::Video, &videoItemCount);
    int videoRow = 0;
    for (int i = 0; i < videoItemCount; ++i)
    {
        CGameMenuItem *item = nullptr;
        switch (videoItems[i])
        {
            case AndroidMenuItem::Renderer: item = &itemOptionsDisplayModeRenderer; break;
            case AndroidMenuItem::FrameLimit: item = &itemOptionsDisplayModeFrameLimit; break;
            case AndroidMenuItem::Apply: item = &itemOptionsDisplayModeApply; break;
            default: break;
        }
        if (item)
        {
            item->m_nY = 70 + 20 * videoRow;
            menuOptionsDisplayMode.Add(item, videoRow == 0);
            ++videoRow;
        }
    }]=] source_contents "${source_contents}")
            string(REPLACE "        pItem->bEnable = gResolution[itemOptionsDisplayModeResolution.m_nFocus].bppmax > 8;" "        pItem->bEnable = !nogl;" source_contents "${source_contents}")
        endif()
        string(REPLACE "void SetupOptionsMenu(void)\n{" [=[
extern "C" void AndroidOpenControlLayout();

static CGameMenuItemChain androidTouchLayout("ARRANGE TOUCH CONTROLS", 1, 0, 150, 320, 1,
    nullptr, -1, [](CGameMenuItemChain *) { AndroidOpenControlLayout(); }, 0);

void SetupOptionsMenu(void)
{]=] source_contents "${source_contents}")
        string(REPLACE "    menuOptions.Add(&itemOptionsChainControl, false);" "    menuOptions.Add(&itemOptionsChainControl, false);\n    menuOptions.Add(&androidTouchLayout, false);" source_contents "${source_contents}")
        string(REPLACE "    menuMainWithSave.Add(&itemMainSave1, true);" "" source_contents "${source_contents}")
        string(REGEX REPLACE "    menuMainWithSave[.]Add[(]&itemMainSave[2-8], false[)];\n" "" source_contents "${source_contents}")
        string(REPLACE "    menuMainWithSave.Add(&itemBloodQAV, false);" [=[
    int count;
    auto const *items = AndroidMenuItems(AndroidMenuScreen::Pause, &count);
    int row = 0;
    for (int i = 0; i < count; ++i)
    {
        CGameMenuItemChain *item = nullptr;
        switch (items[i])
        {
            case AndroidMenuItem::NewGameInProgress: item = &itemMainSave1; break;
            case AndroidMenuItem::Options: item = &itemMainSave2; break;
            case AndroidMenuItem::Save: item = &itemMainSave3; break;
            case AndroidMenuItem::Load: item = &itemMainSave4; break;
            case AndroidMenuItem::Help: item = &itemMainSave5; break;
            case AndroidMenuItem::EndGame: item = &itemMainSave7; break;
            case AndroidMenuItem::QuitGame: item = &itemMainSave8; break;
            default: break;
        }
        if (item)
        {
            item->m_nY = 42 + 18 * row + (row >= 5 ? 5 : 0);
            menuMainWithSave.Add(item, row == 0);
            ++row;
        }
    }
    menuMainWithSave.Add(&itemBloodQAV, false);]=] source_contents "${source_contents}")
        set(source_contents "#include \"${EDUKE_ROOT}/source/build/include/android_menu_runtime.h\"\n${source_contents}")
    elseif(source_name STREQUAL "gamemenu")
        string(REPLACE [=[
    gMenuTextMgr.DrawText(m_pzText, m_nFont, x, m_nY, shade, pal, true);
    if (bEnable && MOUSEACTIVECONDITIONAL(!gGameMenuMgr.MouseOutsideBounds(&gGameMenuMgr.m_mousepos, x<<16, y<<16, width<<16, height<<16)))]=] [=[
    gMenuTextMgr.DrawText(m_pzText, m_nFont, x, m_nY, shade, pal, true);
    extern CGameMenu menuMainWithSave;
    if (pMenu == &menuMainWithSave)
    {
        x = m_nX;
        y -= 3;
        width = m_nWidth;
        height = 17;
    }
    if (bEnable && MOUSEACTIVECONDITIONAL(!gGameMenuMgr.MouseOutsideBounds(&gGameMenuMgr.m_mousepos, x<<16, y<<16, width<<16, height<<16)))]=] source_contents "${source_contents}")
        string(REPLACE [=[
    // Display the mouse cursor, except on touch devices.
    if (MOUSEACTIVECONDITION)
    {
        vec2_t cursorpos = { m_mousepos.x + (7 << 16), m_mousepos.y + (6 << 16) };

        if ((unsigned) mousetile < MAXTILES)
        {
            int32_t scale = 65536;
            int16_t rotate = 768;
            uint32_t stat = 2|4|8;
            int8_t alpha = MOUSEALPHA; //CURSORALPHA;
            rotatesprite_fs_alpha(cursorpos.x, cursorpos.y, scale, rotate, mousetile, 0, 0, stat, alpha);
        }
    }
    else
]=] "    if (!MOUSEACTIVECONDITION)\n" source_contents "${source_contents}")
        string(REPLACE "    gInputMode = INPUT_MODE_1;" "    gInputMode = INPUT_MODE_1;\n    NBloodAndroidMenuMode(pActiveMenu == &menuUserMap ? 8 : 3);" source_contents "${source_contents}")
        string(REPLACE "            pActiveMenu = pMenuStack[nMenuPointer-1];" "        {\n            pActiveMenu = pMenuStack[nMenuPointer-1];\n            NBloodAndroidMenuMode(pActiveMenu == &menuUserMap ? 8 : 3);\n        }" source_contents "${source_contents}")
        string(REPLACE "    gInputMode = INPUT_MODE_0;" "    gInputMode = INPUT_MODE_0;\n    NBloodAndroidMenuMode(0);" source_contents "${source_contents}")
        string(REPLACE "    if (mousestatus && g_mouseClickState == MOUSE_PRESSED)\n        m_mousedownpos = m_mousepos;" [=[
    extern vec2_t g_nbloodMenuPress;
    if (mousestatus && g_mouseClickState == MOUSE_RELEASED)
        mouseReadAbs(&m_mousedownpos, &g_nbloodMenuPress);
    if (mousestatus && g_mouseClickState == MOUSE_PRESSED)
        m_mousedownpos = m_mousepos;]=] source_contents "${source_contents}")
        string(REPLACE "void CGameMenuMgr::Draw(void)\n{" [=[
void CGameMenuMgr::Draw(void)
{
    extern bool g_nbloodMenuTouchPending;
    extern vec2_t g_nbloodMenuPress;
    if (g_nbloodMenuTouchPending)
    {
        g_nbloodMenuTouchPending = false;
        if (mouseReadAbs(&m_mousepos, &g_mouseAbs))
        {
            mouseReadAbs(&m_mousedownpos, &g_nbloodMenuPress);
            m_mouselastactivity = (int)totalclock;
            m_mousewake_watchpoint = 0;
            m_mousecaught = 0;
        }
    }]=] source_contents "${source_contents}")
        string(REPLACE "bool CGameMenuFileSelect::Event(CGameMenuEvent &event)\n{" [=[
bool CGameMenuFileSelect::Event(CGameMenuEvent &event)
{
    if (event.at0 == kMenuEventBackSpace && NBloodAndroidIsUserMap())
    {
        SetDestinationToParentDir();
        FileSelectInit();
        return false;
    }]=] source_contents "${source_contents}")
        set(source_contents "class CGameMenu;\nextern CGameMenu menuUserMap;\nvoid NBloodAndroidMenuMode(int);\nbool NBloodAndroidIsUserMap();\n${source_contents}")
    elseif(source_name STREQUAL "mirrors")
        string(REPLACE "#ifdef POLYMER\nvoid PolymerRORCallback" [=[
#ifdef POLYMER
using BloodPortalCallback = void (*)(int16_t, int16_t, int8_t, int16_t *, int32_t *, int32_t *, int32_t *);
void polymer_setrorcallback(BloodPortalCallback);
void PolymerRORCallback]=] source_contents "${source_contents}")
        string(REPLACE "    int nMirror;\n\n    if ((nMirror = ROR_FindBySector(sectnum, rorstat)) >= 0)"
            "    // The renderer passes the sector holding the source surface.\n    int nMirror = mirrorcnt;\n    while (--nMirror >= 0 && (mirror[nMirror].type != rorstat || mirror[nMirror].thisID != sectnum)) {}\n\n    if (nMirror >= 0)"
            source_contents "${source_contents}")
    elseif(source_name STREQUAL "screen")
        string(REPLACE "#ifdef USE_OPENGL\n    glrendmode = REND_POLYMOST;\n#endif\n    engineInit();"
            "    engineInit();" source_contents "${source_contents}")
    elseif(source_name STREQUAL "sound")
        string(REPLACE "void InitMusicDevice(void)\n{" "void InitMusicDevice(void)\n{\n    NBloodAndroidMidiDefaults(MusicDevice, SF2_BankFile, sizeof(SF2_BankFile));" source_contents "${source_contents}")
        string(REPLACE "        int32_t retval = MUSIC_PlaySong" "        MUSIC_SetVolume(MusicVolume);\n        int32_t retval = MUSIC_PlaySong" source_contents "${source_contents}")
        string(REPLACE "        bWaveMusic = false;\n        ALIGNED_FREE_AND_NULL(pSongPtr);" "        bWaveMusic = false;\n        LOG_F(INFO, \"NBlood MIDI playing: %s%s\", fp < 0 ? \"SOUND.RFF/\" : \"\", songName);\n        ALIGNED_FREE_AND_NULL(pSongPtr);" source_contents "${source_contents}")
        string(REPLACE "        MUSIC_SetVolume(MusicVolume);\n        MUSIC_SetVolume(MusicVolume);" "        MUSIC_SetVolume(MusicVolume);" source_contents "${source_contents}")
        string(REPLACE "    int32_t fp = S_OpenAudio(songName, 0, 1);" "    hSong = gSoundRes.Lookup(songName, \"MID\");\n    int32_t fp = hSong ? -1 : S_OpenAudio(songName, 0, 1);" source_contents "${source_contents}")
        set(source_contents "#include <stddef.h>\nvoid NBloodAndroidMidiDefaults(int &, char *, size_t);\n${source_contents}")
    elseif(source_name STREQUAL "view")
        set(source_contents "#include <SDL.h>\n${source_contents}")
        string(REPLACE "void viewDrawScreen(void)\n{" [=[
void viewDrawScreen(void)
{
    struct SceneProfile
    {
        uint64_t start = SDL_GetPerformanceCounter();
        uint64_t input = 0, rooms = 0, sprites = 0, masks = 0;
        unsigned calls = 0;
        ~SceneProfile()
        {
            if (!calls || videoGetRenderMode() != REND_POLYMER) return;
            static uint64_t inputTicks, roomsTicks, spritesTicks, masksTicks, tailTicks;
            static unsigned frames, roomCalls;
            inputTicks += input;
            roomsTicks += rooms;
            spritesTicks += sprites;
            masksTicks += masks;
            tailTicks += SDL_GetPerformanceCounter() - start - input - rooms - sprites - masks;
            roomCalls += calls;
            if (++frames == 120)
            {
                double const scale = 1000.0 / (SDL_GetPerformanceFrequency() * frames);
                LOG_F(INFO, "NBlood view profile: beforeRooms=%.2f ms rooms=%.2f ms sprites=%.2f ms masks=%.2f ms other=%.2f ms calls=%.2f",
                      inputTicks * scale, roomsTicks * scale, spritesTicks * scale,
                      masksTicks * scale, tailTicks * scale, double(roomCalls) / frames);
                inputTicks = roomsTicks = spritesTicks = masksTicks = tailTicks = 0;
                frames = roomCalls = 0;
            }
        }
    } sceneProfile;]=] source_contents "${source_contents}")
        string(REPLACE "        renderDrawRoomsQ16(cX, cY, cZ, cA, q16horiz + fix16_from_int(defaultHoriz) + deliriumPitchI, nSectnum);" [=[
        auto const roomsStart = SDL_GetPerformanceCounter();
        if (sceneProfile.calls++ == 0) sceneProfile.input = roomsStart - sceneProfile.start;
        renderDrawRoomsQ16(cX, cY, cZ, cA, q16horiz + fix16_from_int(defaultHoriz) + deliriumPitchI, nSectnum);
        auto const spritesStart = SDL_GetPerformanceCounter();
        sceneProfile.rooms += spritesStart - roomsStart;]=] source_contents "${source_contents}")
        string(REPLACE "        sub_5571C(1);" [=[
        auto const masksStart = SDL_GetPerformanceCounter();
        sceneProfile.sprites += masksStart - spritesStart;
        sub_5571C(1);]=] source_contents "${source_contents}")
        string(REPLACE "        gView->pSprite->cstat = bakCstat;\n\n        if (nTilt" [=[
        sceneProfile.masks += SDL_GetPerformanceCounter() - masksStart;
        gView->pSprite->cstat = bakCstat;

        if (nTilt]=] source_contents "${source_contents}")
    elseif(source_name STREQUAL "blood")
        string(REPLACE "                    viewDrawScreen();" [=[
                    auto const sceneStart = SDL_GetPerformanceCounter();
                    viewDrawScreen();
                    sceneTicks += SDL_GetPerformanceCounter() - sceneStart;]=] source_contents "${source_contents}")
        string(REPLACE "            frameJustDrawn = true;\n            videoNextPage();" [=[
            frameJustDrawn = true;
            auto const presentStart = SDL_GetPerformanceCounter();
            videoNextPage();
            presentTicks += SDL_GetPerformanceCounter() - presentStart;
            if (++measuredFrames == 120)
            {
                double const tickToAverageMs = 1000.0 / (performanceFrequency * measuredFrames);
                LOG_F(INFO, "NBlood frame timing: renderer=%d scene=%.2f ms present=%.2f ms",
                      videoGetRenderMode(), sceneTicks * tickToAverageMs, presentTicks * tickToAverageMs);
                measuredFrames = 0;
                sceneTicks = presentTicks = 0;
            }]=] source_contents "${source_contents}")
        string(REPLACE "    scrSetGameMode(gSetup.fullscreen, gSetup.xdim, gSetup.ydim, gSetup.bpp);"
            "    scrSetGameMode(gSetup.fullscreen, gSetup.xdim, gSetup.ydim, gSetup.bpp);\n    LOG_F(INFO, \"NBlood video startup: renderer=%s (%d) depth=%d\", videoGetRenderMode() == REND_POLYMER ? \"Polymer\" : videoGetRenderMode() == REND_POLYMOST ? \"Polymost\" : \"Classic\", videoGetRenderMode(), bpp);"
            source_contents "${source_contents}")
        if(NBLOOD_POLYMER_PROBE)
            string(REPLACE "            MUSIC_Update();\n            CONTROL_BindsEnabled" [=[
            if (int const mode = AndroidMenuTakeRenderer(); mode >= 0)
            {
                int const renderer = mode == 0 ? REND_CLASSIC : mode == 3 ? REND_POLYMER : REND_POLYMOST;
                bool const applied = videoSetAndroidRenderer(renderer);
                if (applied)
                {
                    gSetup.fullscreen = fullscreen;
                    gSetup.xdim = xres;
                    gSetup.ydim = yres;
                    gSetup.bpp = bpp;
                    onvideomodechange(bpp > 8);
                    viewResizeView(gViewSize);
                    CONFIG_WriteSetup(0);
                }
                LOG_F(INFO, "NBlood renderer switch: requested=%d active=%d success=%d", renderer, videoGetRenderMode(), applied);
                AndroidMenuReportRenderer(applied ? mode : -1);
            }
            MUSIC_Update();
            CONTROL_BindsEnabled]=] source_contents "${source_contents}")
            set(source_contents "#include \"${EDUKE_ROOT}/source/build/include/android_menu_runtime.h\"\nbool videoSetAndroidRenderer(int32_t renderer);\n${source_contents}")
        endif()
        string(REPLACE "    static bool frameJustDrawn;\n    while (!gQuitGame)\n    {" [=[
    static bool frameJustDrawn;
    extern int mobile_halted;
    extern bool nblood_resumed;
    uint64_t sceneTicks = 0, presentTicks = 0;
    int measuredFrames = 0;
    uint64_t const performanceFrequency = SDL_GetPerformanceFrequency();
    while (!gQuitGame)
    {
        gameHandleEvents();
        if (quitevent)
        {
            quitevent = 0;
            break;
        }
        // SDL blocks its event pump and pauses audio until Activity resumes.
        if (mobile_halted)
            continue;
        if (nblood_resumed)
        {
            nblood_resumed = false;
            gNetFifoClock = totalclock;
        }
]=] source_contents "${source_contents}")
        string(REPLACE "            if (gameHandleEvents() && quitevent)\n            {\n                KB_KeyDown[sc_Escape] = 1;\n                quitevent = 0;\n            }" "" source_contents "${source_contents}")
        string(REPLACE "                gameHandleEvents();\n                videoClearScreen(0);\n                gGameMenuMgr.Draw();" [=[
                gameHandleEvents();
                if (quitevent)
                {
                    quitevent = 0;
                    ShutDown();
                    return 0;
                }
                if (mobile_halted)
                    continue;
                videoClearScreen(0);
                gGameMenuMgr.Draw();]=] source_contents "${source_contents}")
    elseif(source_name MATCHES "^(drivers|fx_man)$")
        string(REPLACE "#ifdef __linux__" "#if defined(__linux__) && !defined(__ANDROID__)" source_contents "${source_contents}")
    else()
        # These two files only use the Android macro for the legacy frontend.
        string(REPLACE "#ifdef __ANDROID__" "#if 0" source_contents "${source_contents}")
        if(source_name STREQUAL "driver_sdl")
            string(REPLACE "\"driver_sdl.h\"" "\"${blood_root}/audiolib/src/driver_sdl.h\"" source_contents "${source_contents}")
        endif()
    endif()
    set(source_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-${source_name}.cpp")
    file(CONFIGURE OUTPUT "${source_generated}" CONTENT "${source_contents}" @ONLY)
    get_filename_component(source_parent "${source_path}" DIRECTORY)
    set_source_files_properties("${source_generated}" PROPERTIES INCLUDE_DIRECTORIES "${source_parent}")
    list(APPEND blood_android_engine "${source_generated}")
endforeach()

add_library(nblood SHARED nblood_android.cpp "${blood_config_generated}" "${blood_input_generated}"
    "${EDUKE_ROOT}/source/audiolib/src/music.cpp"
    "${EDUKE_ROOT}/source/audiolib/src/driver_sf2.cpp"
    ${blood_android_engine} ${blood_engine} ${blood_game} ${blood_audio} ${blood_controls} ${blood_smacker} ${blood_imgui})
target_include_directories(nblood PRIVATE "${blood_root}/build/src")
target_include_directories(nblood PRIVATE "${blood_root}/blood/src")
foreach(component build audiolib mact libsmackerdec voidwrap glad imgui)
    target_include_directories(nblood PRIVATE "${blood_root}/${component}/include")
endforeach()
target_compile_definitions(nblood PRIVATE RENDERTYPESDL=1 SDL_TARGET=2 NOASM=1
    NOONE_EXTENSIONS=1 NETCODE_DISABLE DEBUGGINGAIDS=0)
target_compile_options(nblood PRIVATE -funsigned-char -fno-strict-aliasing -fexceptions)
target_link_libraries(nblood PRIVATE SDL2 eduke_menu log android dl m)

if(NBLOOD_POLYMER_PROBE)
    set(polymost_source "${blood_root}/build/src/polymost.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${polymost_source}")
    file(READ "${polymost_source}" polymost_contents)
    string(REPLACE "((!glinfo.bufferstorage) || (!glinfo.sync))"
        "(!glinfo.bufferstorage || !glinfo.sync || !glIsSync || !glDeleteSync || !glFenceSync || !glClientWaitSync || !glBufferStorage || !glMapBufferRange)"
        polymost_contents "${polymost_contents}")
    string(REPLACE [=[
    for (int i=0; i<ARRAY_SSIZE(drawpolyVertsSync); i++)
        if (glIsSync(drawpolyVertsSync[i]))
            glDeleteSync(drawpolyVertsSync[i]);]=] [=[
    if (glIsSync && glDeleteSync)
        for (int i=0; i<ARRAY_SSIZE(drawpolyVertsSync); i++)
            if (drawpolyVertsSync[i] && glIsSync(drawpolyVertsSync[i]))
                glDeleteSync(drawpolyVertsSync[i]);]=] polymost_contents "${polymost_contents}")
    string(REPLACE "void polymost_glinit()\n{" [=[
void polymost_glinit()
{
    r_useindexedcolortextures = 0;
    LOG_F(INFO, "Android Polymost: RGBA ART textures enabled");]=] polymost_contents "${polymost_contents}")
    string(REPLACE "void polymost_finishBufferedDrawing(int mode)\n{"
        "void polymost_finishBufferedDrawing(int mode)\n{\n    constexpr bool androidPolymerUseClientArrays = true;\n#include \"${EDUKE_ROOT}/source/build/include/android_polymost_draw.inc\""
        polymost_contents "${polymost_contents}")
    string(REPLACE "    static int32_t fullbrightloadingpass = 0;" [=[
    if (!waloff[dapic] && (!bitmap_test(faketile, dapic) || faketiledata[dapic]))
        tileLoad(dapic);

    static int32_t fullbrightloadingpass = 0;]=] polymost_contents "${polymost_contents}")
    string(REPLACE "        sprintf(texcacheid, \"%08x\", firstint);"
        "        snprintf(texcacheid, sizeof(texcacheid), \"android-rgba-v2-%08x\", firstint);"
        polymost_contents "${polymost_contents}")
    string(REPLACE "    int32_t gotcache = texcache_readtexheader(texcacheid, &cachead, 0);\n\n    if (gotcache"
        "    int32_t gotcache = waloff[dapic] && texcache_readtexheader(texcacheid, &cachead, 0);\n\n    if (gotcache"
        polymost_contents "${polymost_contents}")
    string(REPLACE "        coltype *pic = (coltype *)Xmalloc(siz.x*siz.y*sizeof(coltype));\n\n        if (!waloff[dapic])" [=[
        if (!waloff[dapic])
            siz = tsiz = { 1, 1 };

        coltype *pic = (coltype *)Xmalloc(siz.x*siz.y*sizeof(coltype));

        if (!waloff[dapic])]=] polymost_contents "${polymost_contents}")
    string(REPLACE "        else if (polymost_want_npotytex(dameth, siz.y) && tsiz.x == siz.x && tsiz.y == siz.y)"
        "        else if (waloff[dapic] && polymost_want_npotytex(dameth, siz.y) && tsiz.x == siz.x && tsiz.y == siz.y)"
        polymost_contents "${polymost_contents}")
    string(REPLACE "    if (!gotcache && glinfo.texcompr && glusetexcache && glusetexcompr == 2 && dapic < MAXUSERTILES)"
        "    if (!gotcache && waloff[dapic] && glinfo.texcompr && glusetexcache && glusetexcompr == 2 && dapic < MAXUSERTILES)"
        polymost_contents "${polymost_contents}")
    set(polymost_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-polymost.cpp")
    file(CONFIGURE OUTPUT "${polymost_generated}" CONTENT "${polymost_contents}" @ONLY)
    target_sources(nblood PRIVATE "${polymost_generated}")
    set(polymer_source "${EDUKE_ROOT}/source/build/src/polymer.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${polymer_source}")
    set(polymer_header_overlay "${CMAKE_CURRENT_BINARY_DIR}/nblood-polymer-headers.json")
    file(CONFIGURE OUTPUT "${polymer_header_overlay}" CONTENT [=[
{
  "version": 0,
  "roots": [
    {
      "type": "file",
      "name": "@blood_root@/build/include/polymer.h",
      "external-contents": "@EDUKE_ROOT@/source/build/include/polymer.h",
      "use-external-name": false
    }
  ]
}
]=] @ONLY)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${EDUKE_ROOT}/source/build/include/polymer.h")
    target_compile_options(nblood PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-ivfsoverlay \"${polymer_header_overlay}\">")
    target_include_directories(nblood PRIVATE "${EDUKE_ROOT}/source/build/src")
    file(READ "${polymer_source}" polymer_contents)
    string(REPLACE "#include \"polymer_android_visibility.h\"" [=[
fix16_t __fastcall gethiq16angle_threadsafe(int32_t, int32_t);
static bool polymost_prepareHudClientArrays() { return false; }
#include "polymer_android_visibility.h"]=] polymer_contents "${polymer_contents}")
    string(REPLACE "getshadefactor(shade)" "getshadefactor(shade, palnum)" polymer_contents "${polymer_contents}")
    string(REPLACE "(GLubyte)(getshadefactor(shade, palnum) * 0xFF)" "(GLubyte)(getshadefactor(shade, pal) * 0xFF)"
        polymer_contents "${polymer_contents}")
    string(REPLACE "    int32_t         i, j, t = timerGetTicks();" [=[
    pr_artmapping = 0;
    pr_shadows = 0;
    pr_maxlightpasses = r_pr_maxlightpasses = clamp(r_pr_maxlightpasses, 1, 2);
    LOG_F(INFO, "NBlood shared Polymer initialization");
    int32_t         i, j, t = timerGetTicks();]=] polymer_contents "${polymer_contents}")
    string(REPLACE [=[
    if (usevoxels && !(spriteext[spritenum].flags & SPREXT_NOTMD)
        && (!depth || mirrors[depth-1].plane))
    {
        int const voxelId = (tsprflags & TSPR_FLAGS_SLAB) ? tspr->picnum : tiletovox[tspr->picnum];
        if ((unsigned)voxelId < MAXVOXELS && polymer_voxdraw(voxmodels[voxelId], tspr, voxelId))
            return;
    }]=] [=[
    extern bool NBloodDrawPolymerVoxel(tspriteptr_t);
    if ((!depth || mirrors[depth-1].plane) && NBloodDrawPolymerVoxel(tspr))
        return;
    if (tsprflags & TSPR_FLAGS_SLAB)
        return;]=] polymer_contents "${polymer_contents}")
    string(REPLACE "    lightcount++;" [=[
    lightcount++;
    static bool reportedRegistration;
    if (!reportedRegistration)
    {
        LOG_F(INFO, "NBlood Polymer point light registered: id=%d sector=%d range=%d",
              lighti, light->sector, light->range);
        reportedRegistration = true;
    }]=] polymer_contents "${polymer_contents}")
    string(REPLACE "_pranimatespritesinfo asi;" [=[
_pranimatespritesinfo asi;
using BloodPortalCallback = void (*)(int16_t, int16_t, int8_t, int16_t *, int32_t *, int32_t *, int32_t *);
static BloodPortalCallback bloodPortalCallback;
void polymer_setrorcallback(BloodPortalCallback callback) { bloodPortalCallback = callback; }]=]
        polymer_contents "${polymer_contents}")
    string(REPLACE "        polymer_scansprites(sectorqueue[front], localtsprite, &localspritesortcnt);\n\n        doquery = 0;" [=[
        polymer_scansprites(sectorqueue[front], localtsprite, &localspritesortcnt);
        if (!depth && bloodPortalCallback)
        {
            int const sect = sectorqueue[front];
            auto queuePortal = [&](int tile, _prplane *plane, int8_t kind) {
                if (mirrorcount < ARRAY_SIZE(mirrorlist) && tile >= r_rortexture
                    && tile < r_rortexture + r_rortexturerange)
                    mirrorlist[mirrorcount++] = { plane, static_cast<int16_t>(sect), static_cast<int16_t>(-kind) };
            };
            queuePortal(sec->ceilingpicnum, &prsectors[sect]->ceil, 1);
            queuePortal(sec->floorpicnum, &prsectors[sect]->floor, 2);
        }
        doquery = 0;]=] polymer_contents "${polymer_contents}")
    string(REPLACE "        glClipPlane(GL_CLIP_PLANE0, plane);\n        polymer_inb4mirror" [=[
        int16_t portalSector = mirrorlist[i].sectnum;
        bool const bloodPortal = bloodPortalCallback && mirrorlist[i].wallnum < 0;
        glClipPlane(GL_CLIP_PLANE0, plane);
        if (!bloodPortal)
        {
        polymer_inb4mirror]=] polymer_contents "${polymer_contents}")
    string(REPLACE "        set_globalpos(-pz, px, -py * 16);\n\n        mirrors[depth++] = mirrorlist[i];\n        polymer_displayrooms(mirrorlist[i].sectnum);" [=[
        set_globalpos(-pz, px, -py * 16);
        }
        else
        {
            gx = px = globalposx;
            gy = py = globalposy;
            gz = pz = globalposz;
            bloodPortalCallback(portalSector, -1, -mirrorlist[i].wallnum, &portalSector, &px, &py, &pz);
            float const x = float(py - gy), y = -(pz - gz) / 16.f, z = float(gx - px);
            glTranslatef(-x, -y, -z);
            glPushMatrix();
            glLoadMatrixf(curskymodelviewmatrix);
            glTranslatef(-x, -y, -z);
            glGetFloatv(GL_MODELVIEW_MATRIX, curskymodelviewmatrix);
            glPopMatrix();
            set_globalpos(px, py, pz);
        }

        mirrors[depth++] = mirrorlist[i];
        polymer_displayrooms(portalSector);]=] polymer_contents "${polymer_contents}")
    string(REPLACE "        buildgl_setDisabled(GL_CLIP_PLANE0);\n        SWITCH_CULL_DIRECTION;\n        glMatrixMode(GL_MODELVIEW);" [=[
        buildgl_setDisabled(GL_CLIP_PLANE0);
        if (!bloodPortal)
            SWITCH_CULL_DIRECTION;
        glMatrixMode(GL_MODELVIEW);]=] polymer_contents "${polymer_contents}")
    string(REPLACE "        polymer_unbindmaterial(materialbits);\n\n        if (plane->lightcount" [=[
        static bool reportedWorldLight;
        if (!reportedWorldLight && (materialbits & (1 << PR_BIT_POINT_LIGHT)))
        {
            LOG_F(INFO, "NBlood shared Polymer submitted dynamic point lighting on world geometry");
            reportedWorldLight = true;
        }
        polymer_unbindmaterial(materialbits);

        if (plane->lightcount]=] polymer_contents "${polymer_contents}")
    string(REPLACE [=[
                if (!depth && (overridematerial & (1 << PR_BIT_MIRROR_MAP)) &&
                     wall[sec->wallptr + i].overpicnum == 560 &&
                     wall[sec->wallptr + i].cstat & 32)
                {
                    mirrorlist[mirrorcount].plane = &prwalls[sec->wallptr + i]->mask;
                    mirrorlist[mirrorcount].sectnum = sectorqueue[front];
                    mirrorlist[mirrorcount].wallnum = sec->wallptr + i;
                    mirrorcount++;
                }]=] [=[
                if (!depth && mirrorcount < ARRAY_SIZE(mirrorlist) && (overridematerial & (1 << PR_BIT_MIRROR_MAP)))
                {
                    int16_t const wallId = sec->wallptr + i;
                    auto const &portalWall = wall[wallId];
                    if (portalWall.overpicnum == 560 && (portalWall.cstat & 32))
                        mirrorlist[mirrorcount++] = { &prwalls[wallId]->mask, sectorqueue[front], wallId };
                    else if (portalWall.picnum >= r_rortexture && portalWall.picnum < r_rortexture + r_rortexturerange)
                        mirrorlist[mirrorcount++] = { &prwalls[wallId]->wall, sectorqueue[front], wallId };
                }]=] polymer_contents "${polymer_contents}")
    string(REPLACE "            bloodPortalCallback(portalSector, -1, -mirrorlist[i].wallnum, &portalSector, &px, &py, &pz);" [=[
            bloodPortalCallback(portalSector, -1, -mirrorlist[i].wallnum, &portalSector, &px, &py, &pz);
            static bool reportedPortal;
            if (!reportedPortal && portalSector != mirrorlist[i].sectnum)
            {
                LOG_F(INFO, "NBlood Polymer portal: sector=%d linked=%d kind=%d",
                      mirrorlist[i].sectnum, portalSector, -mirrorlist[i].wallnum);
                reportedPortal = true;
            }]=] polymer_contents "${polymer_contents}")
    string(REPLACE "    tileUpdatePicnum(&tspr->picnum, (unsigned)spritenum < MAXSPRITES ? spritenum+32768 : 0);"
        "    if (!(tsprflags & TSPR_FLAGS_SLAB))\n        tileUpdatePicnum(&tspr->picnum, (unsigned)spritenum < MAXSPRITES ? spritenum+32768 : 0);"
        polymer_contents "${polymer_contents}")
    string(REPLACE "    buildgl_setEnabled(GL_TEXTURE_2D);\n    i = 0;\n    j = 0;\n    int32_t const increment" [=[
    static int16_t reportedSky = -1;
    if (reportedSky != tilenum)
    {
        LOG_F(INFO, "NBlood Polymer sky: base=%d first=%d size=%dx%d tiles=%d shade=%d",
              tilenum, skyTiles[0], tilesiz[skyTiles[0]].x, tilesiz[skyTiles[0]].y, numskytiles, shade);
        reportedSky = tilenum;
    }
    bool const skyCull = glIsEnabled(GL_CULL_FACE);
    buildgl_setDisabled(GL_CULL_FACE);
    buildgl_setEnabled(GL_TEXTURE_2D);
    i = 0;
    j = 0;
    int32_t const increment]=] polymer_contents "${polymer_contents}")
    string(REPLACE "    buildgl_bindSamplerObject(0, 0);\n    buildgl_setDisabled(GL_TEXTURE_2D);\n}\n\nstatic void         polymer_drawskybox"
        "    buildgl_bindSamplerObject(0, 0);\n    buildgl_setDisabled(GL_TEXTURE_2D);\n    if (skyCull) buildgl_setEnabled(GL_CULL_FACE);\n}\n\nstatic void         polymer_drawskybox"
        polymer_contents "${polymer_contents}")
    set(polymer_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-polymer.cpp")
    file(CONFIGURE OUTPUT "${polymer_generated}" CONTENT "${polymer_contents}" @ONLY)
    target_sources(nblood PRIVATE "${polymer_generated}")
    set(voxel_source "${blood_root}/build/src/voxmodel.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${voxel_source}")
    file(READ "${voxel_source}" voxel_contents)
    string(REPLACE "int32_t polymost_voxdraw(" "#include \"${EDUKE_ROOT}/source/build/include/polymer_voxel_draw.inc\"\nint32_t polymost_voxdraw("
        voxel_contents "${voxel_contents}")
    set(voxel_generated "${CMAKE_CURRENT_BINARY_DIR}/nblood-voxmodel.cpp")
    file(CONFIGURE OUTPUT "${voxel_generated}" CONTENT "${voxel_contents}" @ONLY)
    target_sources(nblood PRIVATE "${voxel_generated}")
    target_sources(nblood PRIVATE "${EDUKE_ROOT}/source/build/src/glsurface.cpp")
    foreach(module glbuild mdsprite tilepacker)
        target_sources(nblood PRIVATE "${blood_root}/build/src/${module}.cpp")
    endforeach()
    foreach(shader polymost1Frag polymost1Vert)
        file(READ "${blood_root}/build/src/${shader}.glsl" shader_source)
        set(shader_cpp "${CMAKE_CURRENT_BINARY_DIR}/nblood-${shader}.cpp")
        file(CONFIGURE OUTPUT "${shader_cpp}" CONTENT
            "extern char const *${shader};\nchar const *${shader} = R\"shader(\n${shader_source})shader\";\n" @ONLY)
        target_sources(nblood PRIVATE "${shader_cpp}")
    endforeach()
    target_sources(nblood PRIVATE "${blood_root}/glad/src/glad.c" "${blood_root}/imgui/src/imgui_impl_opengl3.cpp")
    target_compile_definitions(nblood PRIVATE USE_OPENGL=1 POLYMER=1 POLYMER_FRAME_PROFILE=1 USE_GLEXT=1 IMGUI_IMPL_OPENGL_ES2=1)
    target_include_directories(nblood PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../../third_party/gl4es/include")
    target_link_libraries(nblood PRIVATE GL EGL GLESv2)
endif()
