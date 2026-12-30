#ifdef POLYMER
#include "polymer_voxel_pose.h"
#if defined(__ANDROID__) && (defined(EDUKE_ANDROID_VOIDSW) || defined(NBLOOD_ANDROID_RENDER))
static bool polymer_voxdraw_impl(voxmodel_t *model, tspriteptr_t tspr, int voxelId, bool legacyPose)
#else
bool polymer_voxdraw(voxmodel_t *model, tspriteptr_t tspr, int voxelId)
#endif
{
    if (!model || model == (voxmodel_t *)-1 || !model->qcnt || !model->vertex || !model->index
        || (unsigned)tspr->owner >= MAXSPRITES
        || (tspr->cstat & CSTAT_SPRITE_ALIGNMENT) >= CSTAT_SPRITE_ALIGNMENT_FLOOR)
        return false;

    auto const &ext = spriteext[tspr->owner];
    int const pal = tspr->pal;
    buildgl_activeTexture(GL_TEXTURE0);
    glClientActiveTexture(GL_TEXTURE0);
    if (!model->texid[pal])
        model->texid[pal] = gloadtex(model->mytex, model->mytexx, model->mytexy, model->is8bit, pal);
    if (!model->texid[pal])
        return false;

    auto const program = gl.currentShaderProgramID;
    buildgl_useShaderProgram(0);
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_TEXTURE_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    bool originalWall = false;
#if defined(__ANDROID__) && (defined(EDUKE_ANDROID_VOIDSW) || defined(NBLOOD_ANDROID_RENDER))
    if (legacyPose)
        originalWall = (sprite[tspr->owner].cstat & CSTAT_SPRITE_ALIGNMENT) == CSTAT_SPRITE_ALIGNMENT_WALL;
#else
    bool const legacyPose = false;
#endif
    auto const pose = polymerVoxelPose({
        tspr->x, tspr->y, tspr->z, ext.mdposition_offset.x, ext.mdposition_offset.y, ext.mdposition_offset.z,
        tspr->ang, ext.mdangoff, tspr->xrepeat, tspr->yrepeat, tspr->yoffset, model->siz.z,
        model->scale, model->bscale, model->piv.x, model->piv.y, model->piv.z,
        bool(tspr->cstat & 4), bool(tspr->cstat & 8), bool(tspr->cstat & 128),
        bool(tspr->clipdist & TSPR_FLAGS_SLAB),
        (tspr->cstat & CSTAT_SPRITE_ALIGNMENT) == CSTAT_SPRITE_ALIGNMENT_FACING, legacyPose, originalWall});
    glTranslatef(pose.translateX, pose.translateY, pose.translateZ);
    glRotatef(pose.yaw, 0.f, 1.f, 0.f);
    glScalef(pose.scaleX, pose.scaleY, pose.scaleZ);
    glRotatef(-90.f, 1.f, 0.f, 0.f);
    glTranslatef(pose.pivotX, pose.pivotY, pose.pivotZ);


    float const shade = 1.f - clamp((tspr->shade * shadescale + model->shadeoff) / numshades, 0.f, 1.f);
    bool const translucent = (tspr->cstat & CSTAT_SPRITE_TRANSLUCENT)
        && ((unsigned)voxelId >= MAXVOXELS || !(voxflags[voxelId] & VF_NOTRANS));
    handle_blend(translucent, tspr->blend, !!(tspr->cstat & CSTAT_SPRITE_TRANSLUCENT_INVERT));
    float const alpha = translucent ? glblend[tspr->blend].def[!!(tspr->cstat & CSTAT_SPRITE_TRANSLUCENT_INVERT)].alpha : 1.f;
    glColor4f(shade, shade, shade, alpha * (1.f - ext.alpha));
    buildgl_setDisabled(GL_CULL_FACE);
    buildgl_setEnabled(GL_TEXTURE_2D);
    buildgl_bindTexture(GL_TEXTURE_2D, model->texid[pal]);
    buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
    buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, 5*sizeof(float), model->vertex);
    glTexCoordPointer(2, GL_FLOAT, 5*sizeof(float), model->vertex + 3);
    // Attribute errors already pending from earlier GL work to that work,
    // otherwise a visible voxel can also trigger the sprite fallback.
    for (int i = 0; i < 8 && glGetError() != GL_NO_ERROR; ++i) {}
    glDrawElements(GL_TRIANGLES, model->qcnt * 6, GL_UNSIGNED_INT, model->index);
    GLenum const drawError = glGetError();
    glPopMatrix();
    glPopClientAttrib();
    glPopAttrib();
    buildgl_resetStateAccounting();
    buildgl_useShaderProgram(program);
    static uint8_t reported[bitmap_size(MAXTILES)];
    if (!bitmap_test(reported, tspr->picnum))
    {
        bitmap_set(reported, tspr->picnum);
        LOG_F(INFO, "Polymer voxel draw: tile=%d voxel=%d quads=%d GL error=0x%x",
              tspr->picnum, voxelId, model->qcnt, (unsigned)drawError);
    }
    return drawError == GL_NO_ERROR;
}
#if defined(__ANDROID__) && (defined(EDUKE_ANDROID_VOIDSW) || defined(NBLOOD_ANDROID_RENDER))
bool polymer_voxdraw(voxmodel_t *model, tspriteptr_t tspr, int voxelId)
{
    return polymer_voxdraw_impl(model, tspr, voxelId, false);
}

#if defined(EDUKE_ANDROID_VOIDSW)
bool polymer_voxdraw_sw_legacy(voxmodel_t *model, tspriteptr_t tspr, int voxelId)
{
    return polymer_voxdraw_impl(model, tspr, voxelId, true);
}
#endif
#if defined(NBLOOD_ANDROID_RENDER)
bool polymer_voxdraw_nblood_legacy(voxmodel_t *model, tspriteptr_t tspr, int voxelId)
{
    return polymer_voxdraw_impl(model, tspr, voxelId, true);
}
#endif
#endif
#endif
