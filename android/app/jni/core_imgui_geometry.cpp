// Dear ImGui CPU geometry, adapted from imgui.cpp and imgui_draw.cpp (MIT).
// No draw-list, context, atlas or allocator is retained by this translation unit.
#define IMGUI_DEFINE_MATH_OPERATORS
#include "imgui.h"
#include "imgui_internal.h"
#include "../../../source/imgui/src/imgui_geometry.h"
#include "../../../source/imgui/src/imgui_stroke.inl"

// Keep even the legacy single-step entry points off the hot loop's PLT path.
namespace {
bool ContainsPointLocal(const ImVec2& a, const ImVec2& b, const ImVec2& c, const ImVec2& p);
void TriInitLocal(ImTriangulator* state, const ImVec2* points, int points_count, void* scratch_buffer);
void TriBuildNodesLocal(ImTriangulator* state, const ImVec2* points, int points_count);
void TriBuildReflexesLocal(ImTriangulator* state);
void TriBuildEarsLocal(ImTriangulator* state);
void TriGetNextTriangleLocal(ImTriangulator* state, unsigned int out_triangle[3]);
void TriFlipNodeListLocal(ImTriangulator* state);
bool TriIsEarLocal(const ImTriangulator* state, int i0, int i1, int i2, const ImVec2& v0, const ImVec2& v1, const ImVec2& v2);
void TriReclassifyNodeLocal(ImTriangulator* state, ImTriangulatorNode* n1);

bool ContainsPointLocal(const ImVec2& a, const ImVec2& b, const ImVec2& c, const ImVec2& p)
{
    bool b1 = ((p.x - b.x) * (a.y - b.y) - (p.y - b.y) * (a.x - b.x)) < 0.0f;
    bool b2 = ((p.x - c.x) * (b.y - c.y) - (p.y - c.y) * (b.x - c.x)) < 0.0f;
    bool b3 = ((p.x - a.x) * (c.y - a.y) - (p.y - a.y) * (c.x - a.x)) < 0.0f;
    return (b1 == b2) && (b2 == b3);
}

void TriInitLocal(ImTriangulator* state, const ImVec2* points, int points_count, void* scratch_buffer)
{
    IM_ASSERT(scratch_buffer != NULL && points_count >= 3);
    state->_TrianglesLeft = ImTriangulator::EstimateTriangleCount(points_count);
    state->_Nodes         = (ImTriangulatorNode*)scratch_buffer;                          // points_count x Node
    state->_Ears.Data     = (ImTriangulatorNode**)(state->_Nodes + points_count);                // points_count x Node*
    state->_Reflexes.Data = (ImTriangulatorNode**)(state->_Nodes + points_count) + points_count; // points_count x Node*
    TriBuildNodesLocal(state, points, points_count);
    TriBuildReflexesLocal(state);
    TriBuildEarsLocal(state);
}

void TriBuildNodesLocal(ImTriangulator* state, const ImVec2* points, int points_count)
{
    for (int i = 0; i < points_count; i++)
    {
        state->_Nodes[i].Type = ImTriangulatorNodeType_Convex;
        state->_Nodes[i].Index = i;
        state->_Nodes[i].Pos = points[i];
        state->_Nodes[i].Next = state->_Nodes + i + 1;
        state->_Nodes[i].Prev = state->_Nodes + (i ? i - 1 : points_count - 1);
    }
    state->_Nodes[points_count - 1].Next = state->_Nodes;
}

void TriBuildReflexesLocal(ImTriangulator* state)
{
    ImTriangulatorNode* n1 = state->_Nodes;
    for (int i = state->_TrianglesLeft; i >= 0; i--, n1 = n1->Next)
    {
        if (ImTriangleIsClockwise(n1->Prev->Pos, n1->Pos, n1->Next->Pos))
            continue;
        n1->Type = ImTriangulatorNodeType_Reflex;
        state->_Reflexes.push_back(n1);
    }
}

void TriBuildEarsLocal(ImTriangulator* state)
{
    ImTriangulatorNode* n1 = state->_Nodes;
    for (int i = state->_TrianglesLeft; i >= 0; i--, n1 = n1->Next)
    {
        if (n1->Type != ImTriangulatorNodeType_Convex)
            continue;
        if (!TriIsEarLocal(state, n1->Prev->Index, n1->Index, n1->Next->Index, n1->Prev->Pos, n1->Pos, n1->Next->Pos))
            continue;
        n1->Type = ImTriangulatorNodeType_Ear;
        state->_Ears.push_back(n1);
    }
}

void TriGetNextTriangleLocal(ImTriangulator* state, unsigned int out_triangle[3])
{
    if (state->_Ears.Size == 0)
    {
        TriFlipNodeListLocal(state);

        ImTriangulatorNode* node = state->_Nodes;
        for (int i = state->_TrianglesLeft; i >= 0; i--, node = node->Next)
            node->Type = ImTriangulatorNodeType_Convex;
        state->_Reflexes.Size = 0;
        TriBuildReflexesLocal(state);
        TriBuildEarsLocal(state);

        // If we still don't have ears, it means geometry is degenerated.
        if (state->_Ears.Size == 0)
        {
            // Return first triangle available, mimicking the behavior of convex fill.
            IM_ASSERT(state->_TrianglesLeft > 0); // Geometry is degenerated
            state->_Ears.Data[0] = state->_Nodes;
            state->_Ears.Size    = 1;
        }
    }

    ImTriangulatorNode* ear = state->_Ears.Data[--state->_Ears.Size];
    out_triangle[0] = ear->Prev->Index;
    out_triangle[1] = ear->Index;
    out_triangle[2] = ear->Next->Index;

    ear->Unlink();
    if (ear == state->_Nodes)
        state->_Nodes = ear->Next;

    TriReclassifyNodeLocal(state, ear->Prev);
    TriReclassifyNodeLocal(state, ear->Next);
    state->_TrianglesLeft--;
}

void TriFlipNodeListLocal(ImTriangulator* state)
{
    ImTriangulatorNode* prev = state->_Nodes;
    ImTriangulatorNode* temp = state->_Nodes;
    ImTriangulatorNode* current = state->_Nodes->Next;
    prev->Next = prev;
    prev->Prev = prev;
    while (current != state->_Nodes)
    {
        temp = current->Next;

        current->Next = prev;
        prev->Prev = current;
        state->_Nodes->Next = current;
        current->Prev = state->_Nodes;

        prev = current;
        current = temp;
    }
    state->_Nodes = prev;
}

bool TriIsEarLocal(const ImTriangulator* state, int i0, int i1, int i2, const ImVec2& v0, const ImVec2& v1, const ImVec2& v2)
{
    ImTriangulatorNode** p_end = state->_Reflexes.Data + state->_Reflexes.Size;
    for (ImTriangulatorNode** p = state->_Reflexes.Data; p < p_end; p++)
    {
        ImTriangulatorNode* reflex = *p;
        if (reflex->Index != i0 && reflex->Index != i1 && reflex->Index != i2)
            if (ContainsPointLocal(v0, v1, v2, reflex->Pos))
                return false;
    }
    return true;
}

void TriReclassifyNodeLocal(ImTriangulator* state, ImTriangulatorNode* n1)
{
    // Classify node
    ImTriangulatorNodeType type;
    const ImTriangulatorNode* n0 = n1->Prev;
    const ImTriangulatorNode* n2 = n1->Next;
    if (!ImTriangleIsClockwise(n0->Pos, n1->Pos, n2->Pos))
        type = ImTriangulatorNodeType_Reflex;
    else if (TriIsEarLocal(state, n0->Index, n1->Index, n2->Index, n0->Pos, n1->Pos, n2->Pos))
        type = ImTriangulatorNodeType_Ear;
    else
        type = ImTriangulatorNodeType_Convex;

    // Update lists when a type changes
    if (type == n1->Type)
        return;
    if (n1->Type == ImTriangulatorNodeType_Reflex)
        state->_Reflexes.find_erase_unsorted(n1->Index);
    else if (n1->Type == ImTriangulatorNodeType_Ear)
        state->_Ears.find_erase_unsorted(n1->Index);
    if (type == ImTriangulatorNodeType_Reflex)
        state->_Reflexes.push_back(n1);
    else if (type == ImTriangulatorNodeType_Ear)
        state->_Ears.push_back(n1);
    n1->Type = type;
}

} // namespace

bool AndroidImContainsPoint(const ImVec2& a, const ImVec2& b, const ImVec2& c, const ImVec2& p)
{
    return ContainsPointLocal(a, b, c, p);
}

void AndroidImTriInit(ImTriangulator* state, const ImVec2* points, int points_count, void* scratch_buffer)
{
    TriInitLocal(state, points, points_count, scratch_buffer);
}

void AndroidImTriBuildNodes(ImTriangulator* state, const ImVec2* points, int points_count)
{
    TriBuildNodesLocal(state, points, points_count);
}

void AndroidImTriBuildReflexes(ImTriangulator* state)
{
    TriBuildReflexesLocal(state);
}

void AndroidImTriBuildEars(ImTriangulator* state)
{
    TriBuildEarsLocal(state);
}

void AndroidImTriGetNextTriangle(ImTriangulator* state, unsigned int out_triangle[3])
{
    TriGetNextTriangleLocal(state, out_triangle);
}

void AndroidImTriFlipNodeList(ImTriangulator* state)
{
    TriFlipNodeListLocal(state);
}

bool AndroidImTriIsEar(const ImTriangulator* state, int i0, int i1, int i2, const ImVec2& v0, const ImVec2& v1, const ImVec2& v2)
{
    return TriIsEarLocal(state, i0, i1, i2, v0, v1, v2);
}

void AndroidImTriReclassifyNode(ImTriangulator* state, ImTriangulatorNode* n1)
{
    TriReclassifyNodeLocal(state, n1);
}

ImDrawIdx* AndroidImTriangulate(const ImVec2* points, int count, void* scratch, ImDrawIdx* dst, unsigned base, unsigned stride)
{
    // Same preconditions as AddConcavePolyFilled after PrimReserve.
    if (count < 3)
        return dst;
    ImTriangulator state;
    TriInitLocal(&state, points, count, scratch);
    while (state._TrianglesLeft > 0)
    {
        unsigned triangle[3];
        TriGetNextTriangleLocal(&state, triangle);
        for (unsigned index : triangle)
            *dst++ = (ImDrawIdx)(base + index * stride);
    }
    return dst;
}

void AndroidImShadeVertsLinearColorGradientKeepAlpha(ImDrawVert* vert_start, ImDrawVert* vert_end, ImVec2 gradient_p0, ImVec2 gradient_p1, ImU32 col0, ImU32 col1)
{
    ImVec2 gradient_extent = gradient_p1 - gradient_p0;
    float gradient_inv_length2 = 1.0f / ImLengthSqr(gradient_extent);
    const int col0_r = (int)(col0 >> IM_COL32_R_SHIFT) & 0xFF;
    const int col0_g = (int)(col0 >> IM_COL32_G_SHIFT) & 0xFF;
    const int col0_b = (int)(col0 >> IM_COL32_B_SHIFT) & 0xFF;
    const int col_delta_r = ((int)(col1 >> IM_COL32_R_SHIFT) & 0xFF) - col0_r;
    const int col_delta_g = ((int)(col1 >> IM_COL32_G_SHIFT) & 0xFF) - col0_g;
    const int col_delta_b = ((int)(col1 >> IM_COL32_B_SHIFT) & 0xFF) - col0_b;
    for (ImDrawVert* vert = vert_start; vert < vert_end; vert++)
    {
        float d = ImDot(vert->pos - gradient_p0, gradient_extent);
        float t = ImClamp(d * gradient_inv_length2, 0.0f, 1.0f);
        int r = (int)(col0_r + col_delta_r * t);
        int g = (int)(col0_g + col_delta_g * t);
        int b = (int)(col0_b + col_delta_b * t);
        vert->col = (r << IM_COL32_R_SHIFT) | (g << IM_COL32_G_SHIFT) | (b << IM_COL32_B_SHIFT) | (vert->col & IM_COL32_A_MASK);
    }
}

void AndroidImShadeVertsLinearUV(ImDrawVert* vert_start, ImDrawVert* vert_end, const ImVec2& a, const ImVec2& b, const ImVec2& uv_a, const ImVec2& uv_b, bool clamp)
{
    const ImVec2 size = b - a;
    const ImVec2 uv_size = uv_b - uv_a;
    const ImVec2 scale = ImVec2(
        size.x != 0.0f ? (uv_size.x / size.x) : 0.0f,
        size.y != 0.0f ? (uv_size.y / size.y) : 0.0f);

    if (clamp)
    {
        const ImVec2 min = ImMin(uv_a, uv_b);
        const ImVec2 max = ImMax(uv_a, uv_b);
        for (ImDrawVert* vertex = vert_start; vertex < vert_end; ++vertex)
            vertex->uv = ImClamp(uv_a + ImMul(ImVec2(vertex->pos.x, vertex->pos.y) - a, scale), min, max);
    }
    else
    {
        for (ImDrawVert* vertex = vert_start; vertex < vert_end; ++vertex)
            vertex->uv = uv_a + ImMul(ImVec2(vertex->pos.x, vertex->pos.y) - a, scale);
    }
}

void AndroidImShadeVertsTransformPos(ImDrawVert* vert_start, ImDrawVert* vert_end, const ImVec2& pivot_in, float cos_a, float sin_a, const ImVec2& pivot_out)
{
    for (ImDrawVert* vertex = vert_start; vertex < vert_end; ++vertex)
        vertex->pos = ImRotate(vertex->pos- pivot_in, cos_a, sin_a) + pivot_out;
}
