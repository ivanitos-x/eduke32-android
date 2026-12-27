// Dear ImGui geometry from imgui_draw.cpp (MIT). Included once by the Android
// core, or locally by imgui_draw.cpp on targets without shared geometry.
#if defined(EDUKE_IMGUI_GEOMETRY)
#define IM_STROKE_IMPL extern "C"
#else
#define IM_STROKE_IMPL static inline
#endif

// On AddPolyline() and AddConvexPolyFilled() we intentionally avoid using ImVec2 and superfluous function calls to optimize debug/non-inlined builds.
// - Those macros expects l-values and need to be used as their own statement.
// - Those macros are intentionally not surrounded by the 'do {} while (0)' idiom because even that translates to runtime with debug compilers.
#define IM_NORMALIZE2F_OVER_ZERO(VX,VY)     { float d2 = VX*VX + VY*VY; if (d2 > 0.0f) { float inv_len = ImRsqrt(d2); VX *= inv_len; VY *= inv_len; } } (void)0
#define IM_FIXNORMAL2F_MAX_INVLEN2          100.0f // 500.0f (see #4053, #3366)
#define IM_FIXNORMAL2F(VX,VY)               { float d2 = VX*VX + VY*VY; if (d2 > 0.000001f) { float inv_len2 = 1.0f / d2; if (inv_len2 > IM_FIXNORMAL2F_MAX_INVLEN2) inv_len2 = IM_FIXNORMAL2F_MAX_INVLEN2; VX *= inv_len2; VY *= inv_len2; } } (void)0

// Output spans are reserved by PrimReserve. A null scratch buffer selects solid
// lines. AA needs 3 vectors per point (5 for thick non-textured lines).
IM_STROKE_IMPL void AndroidImStroke(const ImVec2* points, int points_count, ImU32 col, bool closed, float thickness,
                     float fringe, ImVec2 opaque_uv, const ImVec4* line_uv, ImVec2* temp_normals,
                     ImDrawVert* vertices, ImDrawIdx* indices, unsigned base, bool thick_line)
{
    const int count = closed ? points_count : points_count - 1;
    if (temp_normals)
    {
        const bool use_texture = line_uv != nullptr;
        const ImU32 col_trans = col & ~IM_COL32_A_MASK;
        ImVec2* temp_points = temp_normals + points_count;

        // Calculate normals (tangents) for each line segment
        for (int i1 = 0; i1 < count; i1++)
        {
            const int i2 = (i1 + 1) == points_count ? 0 : i1 + 1;
            float dx = points[i2].x - points[i1].x;
            float dy = points[i2].y - points[i1].y;
            IM_NORMALIZE2F_OVER_ZERO(dx, dy);
            temp_normals[i1].x = dy;
            temp_normals[i1].y = -dx;
        }
        if (!closed)
            temp_normals[points_count - 1] = temp_normals[points_count - 2];

        // If we are drawing a one-pixel-wide line without a texture, or a textured line of any width, we only need 2 or 3 vertices per point
        if (use_texture || !thick_line)
        {
            // [PATH 1] Texture-based lines (thick or non-thick)
            // [PATH 2] Non texture-based lines (non-thick)

            // The width of the geometry we need to draw - this is essentially <thickness> pixels for the line itself, plus "one pixel" for AA.
            // - In the texture-based path, we don't use fringe here because the +1 is tied to the generated texture
            //   (see ImFontAtlasBuildRenderLinesTexData() function), and so alternate values won't work without changes to that code.
            // - In the non texture-based paths, we would allow fringe to potentially be != 1.0f with a patch (e.g. fringe_scale patch to
            //   allow scaling geometry while preserving one-screen-pixel AA fringe).
            const float half_draw_size = use_texture ? ((thickness * 0.5f) + 1) : fringe;

            // If line is not closed, the first and last points need to be generated differently as there are no normals to blend
            if (!closed)
            {
                temp_points[0] = points[0] + temp_normals[0] * half_draw_size;
                temp_points[1] = points[0] - temp_normals[0] * half_draw_size;
                temp_points[(points_count-1)*2+0] = points[points_count-1] + temp_normals[points_count-1] * half_draw_size;
                temp_points[(points_count-1)*2+1] = points[points_count-1] - temp_normals[points_count-1] * half_draw_size;
            }

            // Generate the indices to form a number of triangles for each line segment, and the vertices for the line edges
            // This takes points n and n+1 and writes into n+1, with the first point in a closed line being generated from the final one (as n+1 wraps)
            // FIXME-OPT: Merge the different loops, possibly remove the temporary buffer.
            unsigned int idx1 = base; // Vertex index for start of line segment
            for (int i1 = 0; i1 < count; i1++) // i1 is the first point of the line segment
            {
                const int i2 = (i1 + 1) == points_count ? 0 : i1 + 1; // i2 is the second point of the line segment
                const unsigned int idx2 = ((i1 + 1) == points_count) ? base : (idx1 + (use_texture ? 2 : 3)); // Vertex index for end of segment

                // Average normals
                float dm_x = (temp_normals[i1].x + temp_normals[i2].x) * 0.5f;
                float dm_y = (temp_normals[i1].y + temp_normals[i2].y) * 0.5f;
                IM_FIXNORMAL2F(dm_x, dm_y);
                dm_x *= half_draw_size; // dm_x, dm_y are offset to the outer edge of the AA area
                dm_y *= half_draw_size;

                // Add temporary vertices for the outer edges
                ImVec2* out_vtx = &temp_points[i2 * 2];
                out_vtx[0].x = points[i2].x + dm_x;
                out_vtx[0].y = points[i2].y + dm_y;
                out_vtx[1].x = points[i2].x - dm_x;
                out_vtx[1].y = points[i2].y - dm_y;

                if (use_texture)
                {
                    // Add indices for two triangles
                    indices[0] = (ImDrawIdx)(idx2 + 0); indices[1] = (ImDrawIdx)(idx1 + 0); indices[2] = (ImDrawIdx)(idx1 + 1); // Right tri
                    indices[3] = (ImDrawIdx)(idx2 + 1); indices[4] = (ImDrawIdx)(idx1 + 1); indices[5] = (ImDrawIdx)(idx2 + 0); // Left tri
                    indices += 6;
                }
                else
                {
                    // Add indexes for four triangles
                    indices[0] = (ImDrawIdx)(idx2 + 0); indices[1] = (ImDrawIdx)(idx1 + 0); indices[2] = (ImDrawIdx)(idx1 + 2); // Right tri 1
                    indices[3] = (ImDrawIdx)(idx1 + 2); indices[4] = (ImDrawIdx)(idx2 + 2); indices[5] = (ImDrawIdx)(idx2 + 0); // Right tri 2
                    indices[6] = (ImDrawIdx)(idx2 + 1); indices[7] = (ImDrawIdx)(idx1 + 1); indices[8] = (ImDrawIdx)(idx1 + 0); // Left tri 1
                    indices[9] = (ImDrawIdx)(idx1 + 0); indices[10] = (ImDrawIdx)(idx2 + 0); indices[11] = (ImDrawIdx)(idx2 + 1); // Left tri 2
                    indices += 12;
                }

                idx1 = idx2;
            }

            // Add vertices for each point on the line
            if (use_texture)
            {
                // If we're using textures we only need to emit the left/right edge vertices
                const ImVec4 tex_uvs = *line_uv;
                ImVec2 tex_uv0(tex_uvs.x, tex_uvs.y);
                ImVec2 tex_uv1(tex_uvs.z, tex_uvs.w);
                for (int i = 0; i < points_count; i++)
                {
                    vertices[0].pos = temp_points[i * 2 + 0]; vertices[0].uv = tex_uv0; vertices[0].col = col; // Left-side outer edge
                    vertices[1].pos = temp_points[i * 2 + 1]; vertices[1].uv = tex_uv1; vertices[1].col = col; // Right-side outer edge
                    vertices += 2;
                }
            }
            else
            {
                // If we're not using a texture, we need the center vertex as well
                for (int i = 0; i < points_count; i++)
                {
                    vertices[0].pos = points[i];              vertices[0].uv = opaque_uv; vertices[0].col = col;       // Center of line
                    vertices[1].pos = temp_points[i * 2 + 0]; vertices[1].uv = opaque_uv; vertices[1].col = col_trans; // Left-side outer edge
                    vertices[2].pos = temp_points[i * 2 + 1]; vertices[2].uv = opaque_uv; vertices[2].col = col_trans; // Right-side outer edge
                    vertices += 3;
                }
            }
        }
        else
        {
            // [PATH 2] Non texture-based lines (thick): we need to draw the solid line core and thus require four vertices per point
            const float half_inner_thickness = (thickness - fringe) * 0.5f;

            // If line is not closed, the first and last points need to be generated differently as there are no normals to blend
            if (!closed)
            {
                const int points_last = points_count - 1;
                temp_points[0] = points[0] + temp_normals[0] * (half_inner_thickness + fringe);
                temp_points[1] = points[0] + temp_normals[0] * (half_inner_thickness);
                temp_points[2] = points[0] - temp_normals[0] * (half_inner_thickness);
                temp_points[3] = points[0] - temp_normals[0] * (half_inner_thickness + fringe);
                temp_points[points_last * 4 + 0] = points[points_last] + temp_normals[points_last] * (half_inner_thickness + fringe);
                temp_points[points_last * 4 + 1] = points[points_last] + temp_normals[points_last] * (half_inner_thickness);
                temp_points[points_last * 4 + 2] = points[points_last] - temp_normals[points_last] * (half_inner_thickness);
                temp_points[points_last * 4 + 3] = points[points_last] - temp_normals[points_last] * (half_inner_thickness + fringe);
            }

            // Generate the indices to form a number of triangles for each line segment, and the vertices for the line edges
            // This takes points n and n+1 and writes into n+1, with the first point in a closed line being generated from the final one (as n+1 wraps)
            // FIXME-OPT: Merge the different loops, possibly remove the temporary buffer.
            unsigned int idx1 = base; // Vertex index for start of line segment
            for (int i1 = 0; i1 < count; i1++) // i1 is the first point of the line segment
            {
                const int i2 = (i1 + 1) == points_count ? 0 : (i1 + 1); // i2 is the second point of the line segment
                const unsigned int idx2 = (i1 + 1) == points_count ? base : (idx1 + 4); // Vertex index for end of segment

                // Average normals
                float dm_x = (temp_normals[i1].x + temp_normals[i2].x) * 0.5f;
                float dm_y = (temp_normals[i1].y + temp_normals[i2].y) * 0.5f;
                IM_FIXNORMAL2F(dm_x, dm_y);
                float dm_out_x = dm_x * (half_inner_thickness + fringe);
                float dm_out_y = dm_y * (half_inner_thickness + fringe);
                float dm_in_x = dm_x * half_inner_thickness;
                float dm_in_y = dm_y * half_inner_thickness;

                // Add temporary vertices
                ImVec2* out_vtx = &temp_points[i2 * 4];
                out_vtx[0].x = points[i2].x + dm_out_x;
                out_vtx[0].y = points[i2].y + dm_out_y;
                out_vtx[1].x = points[i2].x + dm_in_x;
                out_vtx[1].y = points[i2].y + dm_in_y;
                out_vtx[2].x = points[i2].x - dm_in_x;
                out_vtx[2].y = points[i2].y - dm_in_y;
                out_vtx[3].x = points[i2].x - dm_out_x;
                out_vtx[3].y = points[i2].y - dm_out_y;

                // Add indexes
                indices[0]  = (ImDrawIdx)(idx2 + 1); indices[1]  = (ImDrawIdx)(idx1 + 1); indices[2]  = (ImDrawIdx)(idx1 + 2);
                indices[3]  = (ImDrawIdx)(idx1 + 2); indices[4]  = (ImDrawIdx)(idx2 + 2); indices[5]  = (ImDrawIdx)(idx2 + 1);
                indices[6]  = (ImDrawIdx)(idx2 + 1); indices[7]  = (ImDrawIdx)(idx1 + 1); indices[8]  = (ImDrawIdx)(idx1 + 0);
                indices[9]  = (ImDrawIdx)(idx1 + 0); indices[10] = (ImDrawIdx)(idx2 + 0); indices[11] = (ImDrawIdx)(idx2 + 1);
                indices[12] = (ImDrawIdx)(idx2 + 2); indices[13] = (ImDrawIdx)(idx1 + 2); indices[14] = (ImDrawIdx)(idx1 + 3);
                indices[15] = (ImDrawIdx)(idx1 + 3); indices[16] = (ImDrawIdx)(idx2 + 3); indices[17] = (ImDrawIdx)(idx2 + 2);
                indices += 18;

                idx1 = idx2;
            }

            // Add vertices
            for (int i = 0; i < points_count; i++)
            {
                vertices[0].pos = temp_points[i * 4 + 0]; vertices[0].uv = opaque_uv; vertices[0].col = col_trans;
                vertices[1].pos = temp_points[i * 4 + 1]; vertices[1].uv = opaque_uv; vertices[1].col = col;
                vertices[2].pos = temp_points[i * 4 + 2]; vertices[2].uv = opaque_uv; vertices[2].col = col;
                vertices[3].pos = temp_points[i * 4 + 3]; vertices[3].uv = opaque_uv; vertices[3].col = col_trans;
                vertices += 4;
            }
        }
    }
    else
    {
        for (int i1 = 0; i1 < count; i1++)
        {
            const int i2 = (i1 + 1) == points_count ? 0 : i1 + 1;
            const ImVec2& p1 = points[i1];
            const ImVec2& p2 = points[i2];

            float dx = p2.x - p1.x;
            float dy = p2.y - p1.y;
            IM_NORMALIZE2F_OVER_ZERO(dx, dy);
            dx *= (thickness * 0.5f);
            dy *= (thickness * 0.5f);

            vertices[0].pos.x = p1.x + dy; vertices[0].pos.y = p1.y - dx; vertices[0].uv = opaque_uv; vertices[0].col = col;
            vertices[1].pos.x = p2.x + dy; vertices[1].pos.y = p2.y - dx; vertices[1].uv = opaque_uv; vertices[1].col = col;
            vertices[2].pos.x = p2.x - dy; vertices[2].pos.y = p2.y + dx; vertices[2].uv = opaque_uv; vertices[2].col = col;
            vertices[3].pos.x = p1.x - dy; vertices[3].pos.y = p1.y + dx; vertices[3].uv = opaque_uv; vertices[3].col = col;
            vertices += 4;

            indices[0] = (ImDrawIdx)(base); indices[1] = (ImDrawIdx)(base + 1); indices[2] = (ImDrawIdx)(base + 2);
            indices[3] = (ImDrawIdx)(base); indices[4] = (ImDrawIdx)(base + 2); indices[5] = (ImDrawIdx)(base + 3);
            indices += 6;
            base += 4;
        }
    }
}

// Convex and concave AA fills have the same perimeter after the interior indices.
IM_STROKE_IMPL void AndroidImFillFringe(const ImVec2* points, int points_count, ImU32 col, float fringe, ImVec2 uv,
                         ImVec2* temp_normals, ImDrawVert* vertices, ImDrawIdx* indices, unsigned base)
{
    const ImU32 col_trans = col & ~IM_COL32_A_MASK;
    const unsigned outer = base + 1;
    for (int i0 = points_count - 1, i1 = 0; i1 < points_count; i0 = i1++)
    {
        const ImVec2& p0 = points[i0];
        const ImVec2& p1 = points[i1];
        float dx = p1.x - p0.x;
        float dy = p1.y - p0.y;
        IM_NORMALIZE2F_OVER_ZERO(dx, dy);
        temp_normals[i0].x = dy;
        temp_normals[i0].y = -dx;
    }

    for (int i0 = points_count - 1, i1 = 0; i1 < points_count; i0 = i1++)
    {
        // Average normals
        const ImVec2& n0 = temp_normals[i0];
        const ImVec2& n1 = temp_normals[i1];
        float dm_x = (n0.x + n1.x) * 0.5f;
        float dm_y = (n0.y + n1.y) * 0.5f;
        IM_FIXNORMAL2F(dm_x, dm_y);
        dm_x *= fringe * 0.5f;
        dm_y *= fringe * 0.5f;

        // Add vertices
        vertices[0].pos.x = (points[i1].x - dm_x); vertices[0].pos.y = (points[i1].y - dm_y); vertices[0].uv = uv; vertices[0].col = col;        // Inner
        vertices[1].pos.x = (points[i1].x + dm_x); vertices[1].pos.y = (points[i1].y + dm_y); vertices[1].uv = uv; vertices[1].col = col_trans;  // Outer
        vertices += 2;

        // Add indexes for fringes
        indices[0] = (ImDrawIdx)(base + (i1 << 1)); indices[1] = (ImDrawIdx)(base + (i0 << 1)); indices[2] = (ImDrawIdx)(outer + (i0 << 1));
        indices[3] = (ImDrawIdx)(outer + (i0 << 1)); indices[4] = (ImDrawIdx)(outer + (i1 << 1)); indices[5] = (ImDrawIdx)(base + (i1 << 1));
        indices += 6;
    }
}

#undef IM_NORMALIZE2F_OVER_ZERO
#undef IM_FIXNORMAL2F_MAX_INVLEN2
#undef IM_FIXNORMAL2F
#undef IM_STROKE_IMPL
