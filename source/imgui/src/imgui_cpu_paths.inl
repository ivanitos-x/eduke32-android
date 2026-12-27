// Dear ImGui (MIT). All storage belongs to the calling client.
#pragma once
using ImPathGrow = void (*)(ImVector<ImVec2>&, int, bool);

static inline ImDrawFlags FixRectCornerFlags(ImDrawFlags flags)
{
    /*
    IM_STATIC_ASSERT(ImDrawFlags_RoundCornersTopLeft == (1 << 4));
#ifndef IMGUI_DISABLE_OBSOLETE_FUNCTIONS
    // Obsoleted in 1.82 (from February 2021). This code was stripped/simplified and mostly commented in 1.90 (from September 2023)
    // - Legacy Support for hard coded ~0 (used to be a suggested equivalent to ImDrawCornerFlags_All)
    if (flags == ~0)                    { return ImDrawFlags_RoundCornersAll; }
    // - Legacy Support for hard coded 0x01 to 0x0F (matching 15 out of 16 old flags combinations). Read details in older version of this code.
    if (flags >= 0x01 && flags <= 0x0F) { return (flags << 4); }
    // We cannot support hard coded 0x00 with 'float rounding > 0.0f' --> replace with ImDrawFlags_RoundCornersNone or use 'float rounding = 0.0f'
#endif
    */
    // If this assert triggers, please update your code replacing hardcoded values with new ImDrawFlags_RoundCorners* values.
    // Note that ImDrawFlags_Closed (== 0x01) is an invalid flag for AddRect(), AddRectFilled(), PathRect() etc. anyway.
    // See details in 1.82 Changelog as well as 2021/03/12 and 2023/09/08 entries in "API BREAKING CHANGES" section.
    IM_ASSERT((flags & 0x0F) == 0 && "Misuse of legacy hardcoded ImDrawCornerFlags values!");

    if ((flags & ImDrawFlags_RoundCornersMask_) == 0)
        flags |= ImDrawFlags_RoundCornersAll;

    return flags;
}

#if defined(EDUKE_IMGUI_GEOMETRY) && !defined(EDUKE_IMGUI_CPU_IMPL)
extern "C" {
void AndroidImPathArcToFastEx(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, float radius, int a_min_sample, int a_max_sample, int a_step);
void AndroidImPathArcToN(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, float radius, float a_min, float a_max, int num_segments);
void AndroidImPathArcToFast(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, float radius, int a_min_of_12, int a_max_of_12);
void AndroidImPathArcTo(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, float radius, float a_min, float a_max, int num_segments);
void AndroidImPathEllipticalArcTo(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, const ImVec2& radius, float rot, float a_min, float a_max, int num_segments);
void AndroidImPathBezierCubicCurveTo(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& p2, const ImVec2& p3, const ImVec2& p4, int num_segments);
void AndroidImPathBezierQuadraticCurveTo(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& p2, const ImVec2& p3, int num_segments);
void AndroidImPathRect(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& a, const ImVec2& b, float rounding, ImDrawFlags flags);
void AndroidImPathPolygon(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& p1, const ImVec2& p2, const ImVec2& p3, const ImVec2* p4);
void AndroidImPathRound(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, float radius, int num_segments, bool clamp_segments);
void AndroidImPathClosedEllipse(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, const ImVec2& radius, float rot, int num_segments);
float AndroidImPathCheckMark(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, ImVec2 pos, float sz);
void AndroidImPathRangeH(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImRect& rect, const ImVec2& p0, const ImVec2& p1, float rounding);
}
#else
#ifdef EDUKE_IMGUI_CPU_IMPL
#define IM_CPU_FN extern "C"
#else
#define IM_CPU_FN static inline
#endif

namespace {
// Borrow the caller's vector for one synchronous operation. Only its owner
// may grow it. Never cache Data across a callback, or call ImGui::MemAlloc here.
struct ImPathBuilder
{
    ImVector<ImVec2>& _Path;
    const ImDrawListSharedData* _Data;
    ImPathGrow grow;

    void reserve(int size)
    {
        if (size > _Path.Capacity)
            grow(_Path, size, false);
    }
    void resize(int size)
    {
        if (size > _Path.Capacity)
            grow(_Path, size, true);
        _Path.Size = size;
    }
    void push_back(const ImVec2& point)
    {
        if (_Path.Size == _Path.Capacity)
            grow(_Path, _Path.Size + 1, true);
        memcpy(&_Path.Data[_Path.Size], &point, sizeof(point));
        _Path.Size++;
    }

    int _CalcCircleAutoSegmentCount(float radius) const
    {
        // Automatic segment count
        const int radius_idx = (int)(radius + 0.999999f); // ceil to never reduce accuracy
        if (radius_idx >= 0 && radius_idx < IM_COUNTOF(_Data->CircleSegmentCounts))
            return _Data->CircleSegmentCounts[radius_idx]; // Use cached value
        else
            return IM_DRAWLIST_CIRCLE_AUTO_SEGMENT_CALC(radius, _Data->CircleSegmentMaxError);
    }

    void _PathArcToFastEx(const ImVec2& center, float radius, int a_min_sample, int a_max_sample, int a_step)
    {
        if (radius < 0.5f)
        {
            push_back(center);
            return;
        }

        // Calculate arc auto segment step size
        if (a_step <= 0)
            a_step = IM_DRAWLIST_ARCFAST_SAMPLE_MAX / _CalcCircleAutoSegmentCount(radius);

        // Make sure we never do steps larger than one quarter of the circle
        a_step = ImClamp(a_step, 1, IM_DRAWLIST_ARCFAST_TABLE_SIZE / 4);

        const int sample_range = ImAbs(a_max_sample - a_min_sample);
        const int a_next_step = a_step;

        int samples = sample_range + 1;
        bool extra_max_sample = false;
        if (a_step > 1)
        {
            samples            = sample_range / a_step + 1;
            const int overstep = sample_range % a_step;

            if (overstep > 0)
            {
                extra_max_sample = true;
                samples++;

                // When we have overstep to avoid awkwardly looking one long line and one tiny one at the end,
                // distribute first step range evenly between them by reducing first step size.
                if (sample_range > 0)
                    a_step -= (a_step - overstep) / 2;
            }
        }

        resize(_Path.Size + samples);
        ImVec2* out_ptr = _Path.Data + (_Path.Size - samples);

        out_ptr = AndroidImArcSamples(out_ptr, _Data->ArcFastVtx, center, radius, a_min_sample, a_max_sample, a_step, a_next_step, extra_max_sample);
        IM_UNUSED(out_ptr);
        IM_ASSERT_PARANOID(_Path.Data + _Path.Size == out_ptr);
    }

    void _PathArcToN(const ImVec2& center, float radius, float a_min, float a_max, int num_segments)
    {
        if (radius < 0.5f)
        {
            push_back(center);
            return;
        }

        // Note that we are adding a point at both a_min and a_max.
        // If you are trying to draw a full closed circle you don't want the overlapping points!
        reserve(_Path.Size + (num_segments + 1));
        AndroidImArc(_Path.Data + _Path.Size, center, radius, a_min, a_max, num_segments);
        _Path.Size += num_segments + 1;
    }

    // 0: East, 3: South, 6: West, 9: North, 12: East
    void PathArcToFast(const ImVec2& center, float radius, int a_min_of_12, int a_max_of_12)
    {
        if (radius < 0.5f)
        {
            push_back(center);
            return;
        }
        _PathArcToFastEx(center, radius, a_min_of_12 * IM_DRAWLIST_ARCFAST_SAMPLE_MAX / 12, a_max_of_12 * IM_DRAWLIST_ARCFAST_SAMPLE_MAX / 12, 0);
    }

    void PathArcTo(const ImVec2& center, float radius, float a_min, float a_max, int num_segments)
    {
        if (radius < 0.5f)
        {
            push_back(center);
            return;
        }

        if (num_segments > 0)
        {
            _PathArcToN(center, radius, a_min, a_max, num_segments);
            return;
        }

        // Automatic segment count
        if (radius <= _Data->ArcFastRadiusCutoff)
        {
            const bool a_is_reverse = a_max < a_min;

            // We are going to use precomputed values for mid samples.
            // Determine first and last sample in lookup table that belong to the arc.
            const float a_min_sample_f = IM_DRAWLIST_ARCFAST_SAMPLE_MAX * a_min / (IM_PI * 2.0f);
            const float a_max_sample_f = IM_DRAWLIST_ARCFAST_SAMPLE_MAX * a_max / (IM_PI * 2.0f);

            const int a_min_sample = a_is_reverse ? (int)ImFloor(a_min_sample_f) : (int)ImCeil(a_min_sample_f);
            const int a_max_sample = a_is_reverse ? (int)ImCeil(a_max_sample_f) : (int)ImFloor(a_max_sample_f);
            const int a_mid_samples = a_is_reverse ? ImMax(a_min_sample - a_max_sample, 0) : ImMax(a_max_sample - a_min_sample, 0);

            const float a_min_segment_angle = a_min_sample * IM_PI * 2.0f / IM_DRAWLIST_ARCFAST_SAMPLE_MAX;
            const float a_max_segment_angle = a_max_sample * IM_PI * 2.0f / IM_DRAWLIST_ARCFAST_SAMPLE_MAX;
            const bool a_emit_start = ImAbs(a_min_segment_angle - a_min) >= 1e-5f;
            const bool a_emit_end = ImAbs(a_max - a_max_segment_angle) >= 1e-5f;

            reserve(_Path.Size + (a_mid_samples + 1 + (a_emit_start ? 1 : 0) + (a_emit_end ? 1 : 0)));
            if (a_emit_start)
                push_back(ImVec2(center.x + ImCos(a_min) * radius, center.y + ImSin(a_min) * radius));
            if (a_mid_samples > 0)
                _PathArcToFastEx(center, radius, a_min_sample, a_max_sample, 0);
            if (a_emit_end)
                push_back(ImVec2(center.x + ImCos(a_max) * radius, center.y + ImSin(a_max) * radius));
        }
        else
        {
            const float arc_length = ImAbs(a_max - a_min);
            const int circle_segment_count = _CalcCircleAutoSegmentCount(radius);
            const int arc_segment_count = ImMax((int)ImCeil(circle_segment_count * arc_length / (IM_PI * 2.0f)), (int)(2.0f * IM_PI / arc_length));
            _PathArcToN(center, radius, a_min, a_max, arc_segment_count);
        }
    }

    void PathEllipticalArcTo(const ImVec2& center, const ImVec2& radius, float rot, float a_min, float a_max, int num_segments)
    {
        if (num_segments <= 0)
            num_segments = _CalcCircleAutoSegmentCount(ImMax(radius.x, radius.y)); // A bit pessimistic, maybe there's a better computation to do here.

        reserve(_Path.Size + (num_segments + 1));

        AndroidImEllipse(_Path.Data + _Path.Size, center, radius, rot, a_min, a_max, num_segments);
        _Path.Size += num_segments + 1;
    }

    static ImVec2 ImBezierCubicCalc(const ImVec2& p1, const ImVec2& p2, const ImVec2& p3, const ImVec2& p4, float t)
    {
        float u = 1.0f - t;
        float w1 = u * u * u;
        float w2 = 3 * u * u * t;
        float w3 = 3 * u * t * t;
        float w4 = t * t * t;
        return ImVec2(w1 * p1.x + w2 * p2.x + w3 * p3.x + w4 * p4.x, w1 * p1.y + w2 * p2.y + w3 * p3.y + w4 * p4.y);
    }

    static ImVec2 ImBezierQuadraticCalc(const ImVec2& p1, const ImVec2& p2, const ImVec2& p3, float t)
    {
        float u = 1.0f - t;
        float w1 = u * u;
        float w2 = 2 * u * t;
        float w3 = t * t;
        return ImVec2(w1 * p1.x + w2 * p2.x + w3 * p3.x, w1 * p1.y + w2 * p2.y + w3 * p3.y);
    }

    // Closely mimics ImBezierCubicClosestPointCasteljau() in imgui.cpp
    static void PathBezierCubicCurveToCasteljau(ImPathBuilder* path, float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, float tess_tol, int level)
    {
        float dx = x4 - x1;
        float dy = y4 - y1;
        float d2 = (x2 - x4) * dy - (y2 - y4) * dx;
        float d3 = (x3 - x4) * dy - (y3 - y4) * dx;
        d2 = (d2 >= 0) ? d2 : -d2;
        d3 = (d3 >= 0) ? d3 : -d3;
        if ((d2 + d3) * (d2 + d3) < tess_tol * (dx * dx + dy * dy))
        {
            path->push_back(ImVec2(x4, y4));
        }
        else if (level < 10)
        {
            float x12 = (x1 + x2) * 0.5f, y12 = (y1 + y2) * 0.5f;
            float x23 = (x2 + x3) * 0.5f, y23 = (y2 + y3) * 0.5f;
            float x34 = (x3 + x4) * 0.5f, y34 = (y3 + y4) * 0.5f;
            float x123 = (x12 + x23) * 0.5f, y123 = (y12 + y23) * 0.5f;
            float x234 = (x23 + x34) * 0.5f, y234 = (y23 + y34) * 0.5f;
            float x1234 = (x123 + x234) * 0.5f, y1234 = (y123 + y234) * 0.5f;
            PathBezierCubicCurveToCasteljau(path, x1, y1, x12, y12, x123, y123, x1234, y1234, tess_tol, level + 1);
            PathBezierCubicCurveToCasteljau(path, x1234, y1234, x234, y234, x34, y34, x4, y4, tess_tol, level + 1);
        }
    }

    static void PathBezierQuadraticCurveToCasteljau(ImPathBuilder* path, float x1, float y1, float x2, float y2, float x3, float y3, float tess_tol, int level)
    {
        float dx = x3 - x1, dy = y3 - y1;
        float det = (x2 - x3) * dy - (y2 - y3) * dx;
        if (det * det * 4.0f < tess_tol * (dx * dx + dy * dy))
        {
            path->push_back(ImVec2(x3, y3));
        }
        else if (level < 10)
        {
            float x12 = (x1 + x2) * 0.5f, y12 = (y1 + y2) * 0.5f;
            float x23 = (x2 + x3) * 0.5f, y23 = (y2 + y3) * 0.5f;
            float x123 = (x12 + x23) * 0.5f, y123 = (y12 + y23) * 0.5f;
            PathBezierQuadraticCurveToCasteljau(path, x1, y1, x12, y12, x123, y123, tess_tol, level + 1);
            PathBezierQuadraticCurveToCasteljau(path, x123, y123, x23, y23, x3, y3, tess_tol, level + 1);
        }
    }

    void PathBezierCubicCurveTo(const ImVec2& p2, const ImVec2& p3, const ImVec2& p4, int num_segments)
    {
        ImVec2 p1 = _Path.back();
        if (num_segments == 0)
        {
            IM_ASSERT(_Data->CurveTessellationTol > 0.0f);
            PathBezierCubicCurveToCasteljau(this, p1.x, p1.y, p2.x, p2.y, p3.x, p3.y, p4.x, p4.y, _Data->CurveTessellationTol, 0); // Auto-tessellated
        }
        else
        {
            float t_step = 1.0f / (float)num_segments;
            for (int i_step = 1; i_step <= num_segments; i_step++)
                push_back(ImBezierCubicCalc(p1, p2, p3, p4, t_step * i_step));
        }
    }

    void PathBezierQuadraticCurveTo(const ImVec2& p2, const ImVec2& p3, int num_segments)
    {
        ImVec2 p1 = _Path.back();
        if (num_segments == 0)
        {
            IM_ASSERT(_Data->CurveTessellationTol > 0.0f);
            PathBezierQuadraticCurveToCasteljau(this, p1.x, p1.y, p2.x, p2.y, p3.x, p3.y, _Data->CurveTessellationTol, 0);// Auto-tessellated
        }
        else
        {
            float t_step = 1.0f / (float)num_segments;
            for (int i_step = 1; i_step <= num_segments; i_step++)
                push_back(ImBezierQuadraticCalc(p1, p2, p3, t_step * i_step));
        }
    }

    void PathRect(const ImVec2& a, const ImVec2& b, float rounding, ImDrawFlags flags)
    {
        if (rounding >= 0.5f)
        {
            flags = FixRectCornerFlags(flags);
            rounding = ImMin(rounding, ImFabs(b.x - a.x) * (((flags & ImDrawFlags_RoundCornersTop) == ImDrawFlags_RoundCornersTop) || ((flags & ImDrawFlags_RoundCornersBottom) == ImDrawFlags_RoundCornersBottom) ? 0.5f : 1.0f) - 1.0f);
            rounding = ImMin(rounding, ImFabs(b.y - a.y) * (((flags & ImDrawFlags_RoundCornersLeft) == ImDrawFlags_RoundCornersLeft) || ((flags & ImDrawFlags_RoundCornersRight) == ImDrawFlags_RoundCornersRight) ? 0.5f : 1.0f) - 1.0f);
        }
        if (rounding < 0.5f || (flags & ImDrawFlags_RoundCornersMask_) == ImDrawFlags_RoundCornersNone)
        {
            push_back(a);
            push_back(ImVec2(b.x, a.y));
            push_back(b);
            push_back(ImVec2(a.x, b.y));
        }
        else
        {
            const float rounding_tl = (flags & ImDrawFlags_RoundCornersTopLeft)     ? rounding : 0.0f;
            const float rounding_tr = (flags & ImDrawFlags_RoundCornersTopRight)    ? rounding : 0.0f;
            const float rounding_br = (flags & ImDrawFlags_RoundCornersBottomRight) ? rounding : 0.0f;
            const float rounding_bl = (flags & ImDrawFlags_RoundCornersBottomLeft)  ? rounding : 0.0f;
            PathArcToFast(ImVec2(a.x + rounding_tl, a.y + rounding_tl), rounding_tl, 6, 9);
            PathArcToFast(ImVec2(b.x - rounding_tr, a.y + rounding_tr), rounding_tr, 9, 12);
            PathArcToFast(ImVec2(b.x - rounding_br, b.y - rounding_br), rounding_br, 0, 3);
            PathArcToFast(ImVec2(a.x + rounding_bl, b.y - rounding_bl), rounding_bl, 3, 6);
        }
    }
};
} // namespace

IM_CPU_FN void AndroidImPathArcToFastEx(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, float radius, int a_min_sample, int a_max_sample, int a_step)
{
    ImPathBuilder{path, data, grow}._PathArcToFastEx(center, radius, a_min_sample, a_max_sample, a_step);
}

IM_CPU_FN void AndroidImPathArcToN(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, float radius, float a_min, float a_max, int num_segments)
{
    ImPathBuilder{path, data, grow}._PathArcToN(center, radius, a_min, a_max, num_segments);
}

IM_CPU_FN void AndroidImPathArcToFast(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, float radius, int a_min_of_12, int a_max_of_12)
{
    ImPathBuilder{path, data, grow}.PathArcToFast(center, radius, a_min_of_12, a_max_of_12);
}

IM_CPU_FN void AndroidImPathArcTo(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, float radius, float a_min, float a_max, int num_segments)
{
    ImPathBuilder{path, data, grow}.PathArcTo(center, radius, a_min, a_max, num_segments);
}

IM_CPU_FN void AndroidImPathEllipticalArcTo(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, const ImVec2& radius, float rot, float a_min, float a_max, int num_segments)
{
    ImPathBuilder{path, data, grow}.PathEllipticalArcTo(center, radius, rot, a_min, a_max, num_segments);
}

IM_CPU_FN void AndroidImPathBezierCubicCurveTo(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& p2, const ImVec2& p3, const ImVec2& p4, int num_segments)
{
    ImPathBuilder{path, data, grow}.PathBezierCubicCurveTo(p2, p3, p4, num_segments);
}

IM_CPU_FN void AndroidImPathBezierQuadraticCurveTo(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& p2, const ImVec2& p3, int num_segments)
{
    ImPathBuilder{path, data, grow}.PathBezierQuadraticCurveTo(p2, p3, num_segments);
}

IM_CPU_FN void AndroidImPathRect(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& a, const ImVec2& b, float rounding, ImDrawFlags flags)
{
    ImPathBuilder{path, data, grow}.PathRect(a, b, rounding, flags);
}

IM_CPU_FN void AndroidImPathPolygon(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& p1, const ImVec2& p2, const ImVec2& p3, const ImVec2* p4)
{
    ImPathBuilder builder{path, data, grow};
    builder.push_back(p1);
    builder.push_back(p2);
    builder.push_back(p3);
    if (p4)
        builder.push_back(*p4);
}

IM_CPU_FN void AndroidImPathRound(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, float radius, int num_segments, bool clamp_segments)
{
    ImPathBuilder builder{path, data, grow};
    if (num_segments <= 0)
    {
        builder._PathArcToFastEx(center, radius, 0, IM_DRAWLIST_ARCFAST_SAMPLE_MAX, 0);
        path.Size--;
        return;
    }
    // Circles clamp explicit counts. Regular polygons honor the requested count.
    if (clamp_segments)
        num_segments = ImClamp(num_segments, 3, IM_DRAWLIST_CIRCLE_AUTO_SEGMENT_MAX);
    const float a_max = (IM_PI * 2.0f) * ((float)num_segments - 1.0f) / (float)num_segments;
    builder.PathArcTo(center, radius, 0.0f, a_max, num_segments - 1);
}

IM_CPU_FN void AndroidImPathClosedEllipse(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImVec2& center, const ImVec2& radius, float rot, int num_segments)
{
    ImPathBuilder builder{path, data, grow};
    if (num_segments <= 0)
        num_segments = builder._CalcCircleAutoSegmentCount(ImMax(radius.x, radius.y)); // A bit pessimistic, maybe there's a better computation to do here.

    // Because we are filling a closed shape we remove 1 from the count of segments/points
    const float a_max = IM_PI * 2.0f * ((float)num_segments - 1.0f) / (float)num_segments;
    builder.PathEllipticalArcTo(center, radius, rot, 0.0f, a_max, num_segments - 1);
}

IM_CPU_FN float AndroidImPathCheckMark(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, ImVec2 pos, float sz)
{
    ImPathBuilder builder{path, data, grow};
    float thickness = ImMax(sz / 5.0f, 1.0f);
    sz -= thickness * 0.5f;
    pos += ImVec2(thickness * 0.25f, thickness * 0.25f);

    float third = sz / 3.0f;
    float bx = pos.x + third;
    float by = pos.y + sz - third * 0.5f;
    builder.push_back(ImVec2(bx - third, by - third));
    builder.push_back(ImVec2(bx, by));
    builder.push_back(ImVec2(bx + third * 2.0f, by - third * 2.0f));
    return thickness;
}

static inline float ImAcos01(float x)
{
    if (x <= 0.0f) return IM_PI * 0.5f;
    if (x >= 1.0f) return 0.0f;
    return ImAcos(x);
    //return (-0.69813170079773212f * x * x - 0.87266462599716477f) * x + 1.5707963267948966f; // Cheap approximation, may be enough for what we do.
}

IM_CPU_FN void AndroidImPathRangeH(ImVector<ImVec2>& path, const ImDrawListSharedData* data, ImPathGrow grow, const ImRect& rect, const ImVec2& p0, const ImVec2& p1, float rounding)
{
    ImPathBuilder builder{path, data, grow};
    rounding = ImClamp(ImMin((rect.Max.x - rect.Min.x) * 0.5f, (rect.Max.y - rect.Min.y) * 0.5f) - 1.0f, 0.0f, rounding);
    const float inv_rounding = 1.0f / rounding;
    const float arc0_b = ImAcos01(1.0f - (p0.x - rect.Min.x) * inv_rounding);
    const float arc0_e = ImAcos01(1.0f - (p1.x - rect.Min.x) * inv_rounding);
    const float half_pi = IM_PI * 0.5f; // We will == compare to this because we know this is the exact value ImAcos01 can return.
    const float x0 = ImMax(p0.x, rect.Min.x + rounding);
    if (arc0_b == arc0_e)
    {
        builder.push_back(ImVec2(x0, p1.y));
        builder.push_back(ImVec2(x0, p0.y));
    }
    else if (arc0_b == 0.0f && arc0_e == half_pi)
    {
        builder.PathArcToFast(ImVec2(x0, p1.y - rounding), rounding, 3, 6); // BL
        builder.PathArcToFast(ImVec2(x0, p0.y + rounding), rounding, 6, 9); // TR
    }
    else
    {
        builder.PathArcTo(ImVec2(x0, p1.y - rounding), rounding, IM_PI - arc0_e, IM_PI - arc0_b, 0); // BL
        builder.PathArcTo(ImVec2(x0, p0.y + rounding), rounding, IM_PI + arc0_b, IM_PI + arc0_e, 0); // TR
    }
    if (p1.x > rect.Min.x + rounding)
    {
        const float arc1_b = ImAcos01(1.0f - (rect.Max.x - p1.x) * inv_rounding);
        const float arc1_e = ImAcos01(1.0f - (rect.Max.x - p0.x) * inv_rounding);
        const float x1 = ImMin(p1.x, rect.Max.x - rounding);
        if (arc1_b == arc1_e)
        {
            builder.push_back(ImVec2(x1, p0.y));
            builder.push_back(ImVec2(x1, p1.y));
        }
        else if (arc1_b == 0.0f && arc1_e == half_pi)
        {
            builder.PathArcToFast(ImVec2(x1, p0.y + rounding), rounding, 9, 12); // TR
            builder.PathArcToFast(ImVec2(x1, p1.y - rounding), rounding, 0, 3);  // BR
        }
        else
        {
            builder.PathArcTo(ImVec2(x1, p0.y + rounding), rounding, -arc1_e, -arc1_b, 0); // TR
            builder.PathArcTo(ImVec2(x1, p1.y - rounding), rounding, +arc1_b, +arc1_e, 0); // BR
        }
    }
}

#undef IM_CPU_FN
#endif
