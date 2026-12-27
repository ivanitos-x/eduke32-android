// Dear ImGui internal types, from imgui_draw.cpp (MIT, see Dear ImGui license).
// Include after imgui_internal.h. Storage belongs to the drawing client.
#pragma once

enum ImTriangulatorNodeType
{
    ImTriangulatorNodeType_Convex,
    ImTriangulatorNodeType_Ear,
    ImTriangulatorNodeType_Reflex
};

struct ImTriangulatorNode
{
    ImTriangulatorNodeType  Type;
    int                     Index;
    ImVec2                  Pos;
    ImTriangulatorNode*     Next;
    ImTriangulatorNode*     Prev;

    void    Unlink()        { Next->Prev = Prev; Prev->Next = Next; }
};

struct ImTriangulatorNodeSpan
{
    ImTriangulatorNode**    Data = NULL;
    int                     Size = 0;

    void    push_back(ImTriangulatorNode* node) { Data[Size++] = node; }
    void    find_erase_unsorted(int idx)        { for (int i = Size - 1; i >= 0; i--) if (Data[i]->Index == idx) { Data[i] = Data[Size - 1]; Size--; return; } }
};

struct ImTriangulator
{
    static int EstimateTriangleCount(int points_count)      { return (points_count < 3) ? 0 : points_count - 2; }
    static int EstimateScratchBufferSize(int points_count)  { return sizeof(ImTriangulatorNode) * points_count + sizeof(ImTriangulatorNode*) * points_count * 2; }

    void    Init(const ImVec2* points, int points_count, void* scratch_buffer);
    void    GetNextTriangle(unsigned int out_triangle[3]);     // Return relative indexes for next triangle

    // Internal functions
    void    BuildNodes(const ImVec2* points, int points_count);
    void    BuildReflexes();
    void    BuildEars();
    void    FlipNodeList();
    bool    IsEar(int i0, int i1, int i2, const ImVec2& v0, const ImVec2& v1, const ImVec2& v2) const;
    void    ReclassifyNode(ImTriangulatorNode* node);

    // Internal members
    int                     _TrianglesLeft = 0;
    ImTriangulatorNode*     _Nodes = NULL;
    ImTriangulatorNodeSpan  _Ears;
    ImTriangulatorNodeSpan  _Reflexes;
};

#if defined(EDUKE_IMGUI_GEOMETRY)
static_assert(sizeof(ImDrawIdx) == 2 && sizeof(ImDrawVert) == 20 && alignof(ImDrawVert) == 4, "ImGui index/vertex ABI");
static_assert(offsetof(ImDrawVert, pos) == 0 && offsetof(ImDrawVert, uv) == 8 && offsetof(ImDrawVert, col) == 16, "ImGui vertex fields");
static_assert(sizeof(ImVec2) == 8 && alignof(ImVec2) == 4 && IM_COL32_R_SHIFT == 0 && IM_COL32_A_SHIFT == 24, "ImGui packing");
static_assert(sizeof(ImTriangulatorNode) == 32 && sizeof(ImTriangulator) == 48 && alignof(ImTriangulatorNode) == 8, "64-bit scratch ABI");

static_assert(sizeof(ImVec4) == 16 && alignof(ImVec4) == 4, "ImGui line UV ABI");
extern "C" {
void AndroidImStroke(const ImVec2* points, int points_count, ImU32 col, bool closed, float thickness,
                     float fringe, ImVec2 opaque_uv, const ImVec4* line_uv, ImVec2* temp_normals,
                     ImDrawVert* vertices, ImDrawIdx* indices, unsigned base, bool thick_line);
void AndroidImFillFringe(const ImVec2* points, int points_count, ImU32 col, float fringe, ImVec2 uv,
                         ImVec2* temp_normals, ImDrawVert* vertices, ImDrawIdx* indices, unsigned base);
bool AndroidImContainsPoint(const ImVec2& a, const ImVec2& b, const ImVec2& c, const ImVec2& p);
void AndroidImTriInit(ImTriangulator* state, const ImVec2* points, int points_count, void* scratch_buffer);
void AndroidImTriBuildNodes(ImTriangulator* state, const ImVec2* points, int points_count);
void AndroidImTriBuildReflexes(ImTriangulator* state);
void AndroidImTriBuildEars(ImTriangulator* state);
void AndroidImTriGetNextTriangle(ImTriangulator* state, unsigned int out_triangle[3]);
void AndroidImTriFlipNodeList(ImTriangulator* state);
bool AndroidImTriIsEar(const ImTriangulator* state, int i0, int i1, int i2, const ImVec2& v0, const ImVec2& v1, const ImVec2& v2);
void AndroidImTriReclassifyNode(ImTriangulator* state, ImTriangulatorNode* n1);
ImDrawIdx* AndroidImTriangulate(const ImVec2* points, int count, void* scratch, ImDrawIdx* dst, unsigned base, unsigned stride);
void AndroidImShadeVertsLinearColorGradientKeepAlpha(ImDrawVert* vert_start, ImDrawVert* vert_end, ImVec2 gradient_p0, ImVec2 gradient_p1, ImU32 col0, ImU32 col1);
void AndroidImShadeVertsLinearUV(ImDrawVert* vert_start, ImDrawVert* vert_end, const ImVec2& a, const ImVec2& b, const ImVec2& uv_a, const ImVec2& uv_b, bool clamp);
void AndroidImShadeVertsTransformPos(ImDrawVert* vert_start, ImDrawVert* vert_end, const ImVec2& pivot_in, float cos_a, float sin_a, const ImVec2& pivot_out);
}
#endif
