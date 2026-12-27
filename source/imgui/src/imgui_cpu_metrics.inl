// Dear ImGui (MIT). All storage belongs to the calling client.
#pragma once
#if defined(EDUKE_IMGUI_GEOMETRY) && !defined(EDUKE_IMGUI_CPU_IMPL)
extern "C" {
void AndroidImStyleDefaults(ImGuiStyle& style);
void AndroidImStyleScale(ImGuiStyle& style, float scale_factor);
}
#else
#ifdef EDUKE_IMGUI_CPU_IMPL
#define IM_CPU_FN extern "C"
#else
#define IM_CPU_FN static inline
#endif

IM_CPU_FN void AndroidImStyleDefaults(ImGuiStyle& style)
{
    style.FontSizeBase                = 0.0f;             // Will default to io.Fonts->Fonts[0] on first frame.
    style.FontScaleMain               = 1.0f;             // Main scale factor. May be set by application once, or exposed to end-user.
    style.FontScaleDpi                = 1.0f;             // Additional scale factor from viewport/monitor contents scale. When io.ConfigDpiScaleFonts is enabled, this is automatically overwritten when changing monitor DPI.

    style.Alpha                       = 1.0f;             // Global alpha applies to everything in Dear ImGui.
    style.DisabledAlpha               = 0.60f;            // Additional alpha multiplier applied by BeginDisabled(). Multiply over current value of style.Alpha.
    style.WindowPadding               = ImVec2(8,8);      // Padding within a window
    style.WindowRounding              = 0.0f;             // Radius of window corners rounding. Set to 0.0f to have rectangular windows. Large values tend to lead to variety of artifacts and are not recommended.
    style.WindowBorderSize            = 1.0f;             // Thickness of border around windows. Generally set to 0.0f or 1.0f. Other values not well tested.
    style.WindowBorderHoverPadding    = 4.0f;             // Hit-testing extent outside/inside resizing border. Also extend determination of hovered window. Generally meaningfully larger than style.WindowBorderSize to make it easy to reach borders.
    style.WindowMinSize               = ImVec2(32,32);    // Minimum window size
    style.WindowTitleAlign            = ImVec2(0.0f,0.5f);// Alignment for title bar text
    style.WindowMenuButtonPosition    = ImGuiDir_Left;    // Position of the collapsing/docking button in the title bar (left/right). Defaults to ImGuiDir_Left.
    style.ChildRounding               = 0.0f;             // Radius of child window corners rounding. Set to 0.0f to have rectangular child windows
    style.ChildBorderSize             = 1.0f;             // Thickness of border around child windows. Generally set to 0.0f or 1.0f. Other values not well tested.
    style.PopupRounding               = 0.0f;             // Radius of popup window corners rounding. Set to 0.0f to have rectangular child windows
    style.PopupBorderSize             = 1.0f;             // Thickness of border around popup or tooltip windows. Generally set to 0.0f or 1.0f. Other values not well tested.
    style.FramePadding                = ImVec2(4,3);      // Padding within a framed rectangle (used by most widgets)
    style.FrameRounding               = 0.0f;             // Radius of frame corners rounding. Set to 0.0f to have rectangular frames (used by most widgets).
    style.FrameBorderSize             = 0.0f;             // Thickness of border around frames. Generally set to 0.0f or 1.0f. Other values not well tested.
    style.ItemSpacing                 = ImVec2(8,4);      // Horizontal and vertical spacing between widgets/lines
    style.ItemInnerSpacing            = ImVec2(4,4);      // Horizontal and vertical spacing between within elements of a composed widget (e.g. a slider and its label)
    style.CellPadding                 = ImVec2(4,2);      // Padding within a table cell. Cellpadding.x is locked for entire table. style.CellPadding.y may be altered between different rows.
    style.TouchExtraPadding           = ImVec2(0,0);      // Expand reactive bounding box for touch-based system where touch position is not accurate enough. Unfortunately we don't sort widgets so priority on overlap will always be given to the first widget. So don't grow this too much!
    style.IndentSpacing               = 21.0f;            // Horizontal spacing when e.g. entering a tree node. Generally == (FontSize + style.FramePadding.x*2).
    style.ColumnsMinSpacing           = 6.0f;             // Minimum horizontal spacing between two columns. Preferably > (style.FramePadding.x + 1).
    style.ScrollbarSize               = 14.0f;            // Width of the vertical scrollbar, Height of the horizontal scrollbar
    style.ScrollbarRounding           = 9.0f;             // Radius of grab corners rounding for scrollbar
    style.ScrollbarPadding            = 2.0f;             // Padding of scrollbar grab within its frame (same for both axises)
    style.GrabMinSize                 = 12.0f;            // Minimum width/height of a grab box for slider/scrollbar
    style.GrabRounding                = 0.0f;             // Radius of grabs corners rounding. Set to 0.0f to have rectangular slider grabs.
    style.LogSliderDeadzone           = 4.0f;             // The size in pixels of the dead-zone around zero on logarithmic sliders that cross zero.
    style.ImageRounding               = 0.0f;             // Rounding of Image() calls.
    style.ImageBorderSize             = 0.0f;             // Thickness of border around tabs.
    style.TabRounding                 = 5.0f;             // Radius of upper corners of a tab. Set to 0.0f to have rectangular tabs.
    style.TabBorderSize               = 0.0f;             // Thickness of border around tabs.
    style.TabMinWidthBase             = 1.0f;             // Minimum tab width, to make tabs larger than their contents. TabBar buttons are not affected.
    style.TabMinWidthShrink           = 80.0f;            // Minimum tab width after shrinking, when using ImGuiTabBarFlags_FittingPolicyMixed policy.
    style.TabCloseButtonMinWidthSelected   = -1.0f;       // -1: always visible. 0.0f: visible when hovered. >0.0f: visible when hovered if minimum width.
    style.TabCloseButtonMinWidthUnselected = 0.0f;        // -1: always visible. 0.0f: visible when hovered. >0.0f: visible when hovered if minimum width. FLT_MAX: never show close button when unselected.
    style.TabBarBorderSize            = 1.0f;             // Thickness of tab-bar separator, which takes on the tab active color to denote focus.
    style.TabBarOverlineSize          = 1.0f;             // Thickness of tab-bar overline, which highlights the selected tab-bar.
    style.TableAngledHeadersAngle     = 35.0f * (IM_PI / 180.0f); // Angle of angled headers (supported values range from -50 degrees to +50 degrees).
    style.TableAngledHeadersTextAlign = ImVec2(0.5f,0.0f);// Alignment of angled headers within the cell
    style.TreeLinesFlags              = ImGuiTreeNodeFlags_DrawLinesNone;
    style.TreeLinesSize               = 1.0f;             // Thickness of outlines when using ImGuiTreeNodeFlags_DrawLines.
    style.TreeLinesRounding           = 0.0f;             // Radius of lines connecting child nodes to the vertical line.
    style.DragDropTargetRounding      = 0.0f;             // Radius of the drag and drop target frame.
    style.DragDropTargetBorderSize    = 2.0f;             // Thickness of the drag and drop target border.
    style.DragDropTargetPadding       = 3.0f;             // Size to expand the drag and drop target from actual target item size.
    style.ColorMarkerSize             = 3.0f;             // Size of R/G/B/A color markers for ColorEdit4() and for Drags/Sliders when using ImGuiSliderFlags_ColorMarkers.
    style.ColorButtonPosition         = ImGuiDir_Right;   // Side of the color button in the ColorEdit4 widget (left/right). Defaults to ImGuiDir_Right.
    style.ButtonTextAlign             = ImVec2(0.5f,0.5f);// Alignment of button text when button is larger than text.
    style.SelectableTextAlign         = ImVec2(0.0f,0.0f);// Alignment of selectable text. Defaults to (0.0f, 0.0f) (top-left aligned). It's generally important to keep this left-aligned if you want to lay multiple items on a same line.
    style.SeparatorTextBorderSize     = 3.0f;             // Thickness of border in SeparatorText()
    style.SeparatorTextAlign          = ImVec2(0.0f,0.5f);// Alignment of text within the separator. Defaults to (0.0f, 0.5f) (left aligned, center).
    style.SeparatorTextPadding        = ImVec2(20.0f,3.f);// Horizontal offset of text from each edge of the separator + spacing on other axis. Generally small values. .y is recommended to be == style.FramePadding.y.
    style.DisplayWindowPadding        = ImVec2(19,19);    // Window position are clamped to be visible within the display area or monitors by at least this amount. Only applies to regular windows.
    style.DisplaySafeAreaPadding      = ImVec2(3,3);      // If you cannot see the edge of your screen (e.g. on a TV) increase the safe area padding. Covers popups/tooltips as well regular windows.
    style.MouseCursorScale            = 1.0f;             // Scale software rendered mouse cursor (when io.MouseDrawCursor is enabled). May be removed later.
    style.AntiAliasedLines            = true;             // Enable anti-aliased lines/borders. Disable if you are really tight on CPU/GPU.
    style.AntiAliasedLinesUseTex      = true;             // Enable anti-aliased lines/borders using textures where possible. Require backend to render with bilinear filtering (NOT point/nearest filtering).
    style.AntiAliasedFill             = true;             // Enable anti-aliased filled shapes (rounded rectangles, circles, etc.).
    style.CurveTessellationTol        = 1.25f;            // Tessellation tolerance when using PathBezierCurveTo() without a specific number of segments. Decrease for highly tessellated curves (higher quality, more polygons), increase to reduce quality.
    style.CircleTessellationMaxError  = 0.30f;            // Maximum error (in pixels) allowed when using AddCircle()/AddCircleFilled() or drawing rounded corner rectangles with no explicit segment count specified. Decrease for higher quality but more geometry.

    // Behaviors
    style.HoverStationaryDelay        = 0.15f;            // Delay for IsItemHovered(ImGuiHoveredFlags_Stationary). Time required to consider mouse stationary.
    style.HoverDelayShort             = 0.15f;            // Delay for IsItemHovered(ImGuiHoveredFlags_DelayShort). Usually used along with style.HoverStationaryDelay.
    style.HoverDelayNormal            = 0.40f;            // Delay for IsItemHovered(ImGuiHoveredFlags_DelayNormal). "
    style.HoverFlagsForTooltipMouse   = ImGuiHoveredFlags_Stationary | ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled;    // Default flags when using IsItemHovered(ImGuiHoveredFlags_ForTooltip) or BeginItemTooltip()/SetItemTooltip() while using mouse.
    style.HoverFlagsForTooltipNav     = ImGuiHoveredFlags_NoSharedDelay | ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled;  // Default flags when using IsItemHovered(ImGuiHoveredFlags_ForTooltip) or BeginItemTooltip()/SetItemTooltip() while using keyboard/gamepad.

    // [Internal]
    style._MainScale                  = 1.0f;
    style._NextFrameFontSizeBase      = 0.0f;
}

IM_CPU_FN void AndroidImStyleScale(ImGuiStyle& style, float scale_factor)
{
    style._MainScale *= scale_factor;
    style.WindowPadding = ImTrunc(style.WindowPadding * scale_factor);
    style.WindowRounding = ImTrunc(style.WindowRounding * scale_factor);
    style.WindowMinSize = ImTrunc(style.WindowMinSize * scale_factor);
    style.WindowBorderHoverPadding = ImTrunc(style.WindowBorderHoverPadding * scale_factor);
    style.ChildRounding = ImTrunc(style.ChildRounding * scale_factor);
    style.PopupRounding = ImTrunc(style.PopupRounding * scale_factor);
    style.FramePadding = ImTrunc(style.FramePadding * scale_factor);
    style.FrameRounding = ImTrunc(style.FrameRounding * scale_factor);
    style.ItemSpacing = ImTrunc(style.ItemSpacing * scale_factor);
    style.ItemInnerSpacing = ImTrunc(style.ItemInnerSpacing * scale_factor);
    style.CellPadding = ImTrunc(style.CellPadding * scale_factor);
    style.TouchExtraPadding = ImTrunc(style.TouchExtraPadding * scale_factor);
    style.IndentSpacing = ImTrunc(style.IndentSpacing * scale_factor);
    style.ColumnsMinSpacing = ImTrunc(style.ColumnsMinSpacing * scale_factor);
    style.ScrollbarSize = ImTrunc(style.ScrollbarSize * scale_factor);
    style.ScrollbarRounding = ImTrunc(style.ScrollbarRounding * scale_factor);
    style.ScrollbarPadding = ImTrunc(style.ScrollbarPadding * scale_factor);
    style.GrabMinSize = ImTrunc(style.GrabMinSize * scale_factor);
    style.GrabRounding = ImTrunc(style.GrabRounding * scale_factor);
    style.LogSliderDeadzone = ImTrunc(style.LogSliderDeadzone * scale_factor);
    style.ImageRounding = ImTrunc(style.ImageRounding * scale_factor);
    style.ImageBorderSize = ImTrunc(style.ImageBorderSize * scale_factor);
    style.TabRounding = ImTrunc(style.TabRounding * scale_factor);
    style.TabMinWidthBase = ImTrunc(style.TabMinWidthBase * scale_factor);
    style.TabMinWidthShrink = ImTrunc(style.TabMinWidthShrink * scale_factor);
    style.TabCloseButtonMinWidthSelected = (style.TabCloseButtonMinWidthSelected > 0.0f && style.TabCloseButtonMinWidthSelected != FLT_MAX) ? ImTrunc(style.TabCloseButtonMinWidthSelected * scale_factor) : style.TabCloseButtonMinWidthSelected;
    style.TabCloseButtonMinWidthUnselected = (style.TabCloseButtonMinWidthUnselected > 0.0f && style.TabCloseButtonMinWidthUnselected != FLT_MAX) ? ImTrunc(style.TabCloseButtonMinWidthUnselected * scale_factor) : style.TabCloseButtonMinWidthUnselected;
    style.TabBarOverlineSize = ImTrunc(style.TabBarOverlineSize * scale_factor);
    style.TreeLinesRounding = ImTrunc(style.TreeLinesRounding * scale_factor);
    style.DragDropTargetRounding = ImTrunc(style.DragDropTargetRounding * scale_factor);
    style.DragDropTargetBorderSize = ImTrunc(style.DragDropTargetBorderSize * scale_factor);
    style.DragDropTargetPadding = ImTrunc(style.DragDropTargetPadding * scale_factor);
    style.ColorMarkerSize = ImTrunc(style.ColorMarkerSize * scale_factor);
    style.SeparatorTextPadding = ImTrunc(style.SeparatorTextPadding * scale_factor);
    style.DisplayWindowPadding = ImTrunc(style.DisplayWindowPadding * scale_factor);
    style.DisplaySafeAreaPadding = ImTrunc(style.DisplaySafeAreaPadding * scale_factor);
    style.MouseCursorScale = ImTrunc(style.MouseCursorScale * scale_factor);
}
#undef IM_CPU_FN
#endif
