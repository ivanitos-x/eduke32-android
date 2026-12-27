// Compare output bytes with the preceding revision, same compiler/options.
// Link imgui.cpp, imgui_draw.cpp, imgui_tables.cpp and imgui_widgets.cpp.
// Shared builds add core_imgui_geometry.cpp and core_imgui_palette.cpp.
#include "imgui.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifdef NDEBUG
#error Enable assertions for this test
#endif

static int live, allocations;
static void* allocate(size_t size, void*) { ++allocations; ++live; return malloc(size); }
static void release(void* p, void*) { if (p) --live; free(p); }
static FILE* output;
using SetPalette = void (*)(ImGuiStyle*);
static SetPalette const palettes[] = {ImGui::StyleColorsDark, ImGui::StyleColorsClassic, ImGui::StyleColorsLight};

static void emit(const ImGuiStyle& s)
{
    for (const ImVec4& c : s.Colors)
        assert(c.x >= 0 && c.x <= 1 && c.y >= 0 && c.y <= 1 && c.z >= 0 && c.z <= 1 && c.w >= 0 && c.w <= 1);
    assert(fwrite(s.Colors, sizeof(s.Colors), 1, output) == 1);
}

static void exercise(ImGuiStyle& target, ImGuiStyle* dst, SetPalette set)
{
    target.Alpha = .375f;
    target.WindowPadding = ImVec2(19.f,37.f);
    for (ImVec4& c : target.Colors)
        c = ImVec4(-1,-2,-3,-4);
    unsigned char before[sizeof(target)];
    memcpy(before, &target, sizeof(target));
    const int calls = allocations, outstanding = live;
    ImGuiContext* context = ImGui::GetCurrentContext();
    set(dst);
    assert(context == ImGui::GetCurrentContext());
    assert(allocations == calls && live == outstanding);
    memcpy(before + offsetof(ImGuiStyle, Colors), target.Colors, sizeof(target.Colors));
    assert(!memcmp(&target,before,sizeof(target)));
    emit(target);
}

int main(int argc,char** argv)
{
    static_assert(ImGuiCol_COUNT == 60, "Review the palette ABI");
    assert(argc == 2 && (output=fopen(argv[1],"wb")));
    ImGui::SetAllocatorFunctions(allocate,release);
    assert(!ImGui::GetCurrentContext());
    struct Guarded { unsigned long long head; ImGuiStyle style; unsigned long long tail; };
    Guarded external{123456789u,ImGuiStyle(),987654321u};
    emit(external.style); // Default construction before any context exists.
    for (auto set : palettes)
        exercise(external.style,&external.style,set);
    ImGuiContext* a = ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGuiContext* b = ImGui::CreateContext();
    ImGui::SetCurrentContext(b);
    ImGui::GetIO().IniFilename = nullptr;
    for (int i=0;i<24;++i)
    {
        ImGui::SetCurrentContext(i%2 ? a:b);
        ImGuiStyle& other = ImGui::GetStyle();
        unsigned char saved[sizeof(other)];
        memcpy(saved,&other,sizeof(other));
        ImGui::SetCurrentContext(i%2 ? b:a);
        auto& active = ImGui::GetStyle();
        exercise(active,nullptr,palettes[i%3]);
        unsigned char current[sizeof(active)];
        memcpy(current,&active,sizeof(active));
        exercise(external.style,&external.style,palettes[(i+1)%3]);
        assert(!memcmp(&active,current,sizeof(current)));
        assert(!memcmp(&other,saved,sizeof(saved)));
    }
    assert(external.head==123456789u && external.tail==987654321u);
    ImGui::DestroyContext(b);
    ImGui::DestroyContext(a);
    assert(!live && !ImGui::GetCurrentContext());
    assert(!fclose(output));
}
