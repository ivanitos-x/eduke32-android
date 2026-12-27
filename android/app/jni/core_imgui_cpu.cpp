// Caller-owned CPU helpers. Never import client state into the shared library.
#define IMGUI_DEFINE_MATH_OPERATORS
#include <stdint.h>
#include "imgui.h"
#include "imgui_internal.h"
#define EDUKE_IMGUI_CPU_IMPL
#include "../../../source/imgui/src/imgui_cpu_fonts.inl"
#include "../../../source/imgui/src/imgui_cpu_ranges.inl"
#include "../../../source/imgui/src/imgui_cpu_atlas.inl"
#include "../../../source/imgui/src/imgui_cpu_font_decode.inl"
#include "../../../source/imgui/src/imgui_cpu_utf8.inl"
#include "../../../source/imgui/src/imgui_cpu_ids.inl"
#include "../../../source/imgui/src/imgui_cpu_closest.inl"
#include "../../../source/imgui/src/imgui_cpu_mask.inl"
#include "../../../source/imgui/src/imgui_cpu_arc.inl"
#include "../../../source/imgui/src/imgui_cpu_colors.inl"
