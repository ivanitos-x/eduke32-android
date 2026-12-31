// Compiled in each client's mdsprite translation unit. GL dispatch, model
// storage and the current context remain owned by that client.
template <typename Visit>
static void md_visitSkinTextures(md2model_t *model, Visit visit)
{
    for (int32_t i = 0; i < model->numskins * HICTINT_MEMORY_COMBINATIONS; ++i)
        visit(model->texid[i]);
    for (auto *skin = model->skinmap; skin; skin = skin->next)
        for (int32_t i = 0; i < HICTINT_MEMORY_COMBINATIONS; ++i)
            visit(skin->texid[i]);
}

static void md_deleteTexture(GLuint &name)
{
    if (name)
    {
        glDeleteTextures(1, &name);
        name = 0;
    }
}

static void md_deleteSkinTexture(GLuint &name)
{
    if (!name) return;
    GLuint const deleted = name;
    md_deleteTexture(name);

    // A texture may occur in multiple models and in both skin tables.
    // Clear every alias before the next deletion, preserving registry order.
    for (int32_t i = 0; i < nextmodelid; ++i)
    {
        auto *model = models[i];
        if (model->mdnum == 2 || model->mdnum == 3)
            md_visitSkinTextures((md2model_t *)model, [deleted](GLuint &slot) {
                if (slot == deleted) slot = 0;
            });
    }
}

static void md_clearVoxelPalettes(voxmodel_t *voxel)
{
    for (int32_t i = 0; i < MAXPALOOKUPS; ++i)
        md_deleteTexture(voxel->texid[i]);
}

void clearskins(int32_t type)
{
    for (int32_t i = 0; i < nextmodelid; ++i)
    {
        auto *model = models[i];
        if (model->mdnum == 1)
            md_clearVoxelPalettes((voxmodel_t *)model);
        else if ((model->mdnum == 2 || model->mdnum == 3) && type == INVALIDATE_ALL)
            md_visitSkinTextures((md2model_t *)model, md_deleteSkinTexture);
    }

    // Only the voxel registry owns the additional indexed texture.
    for (int32_t i = 0; i < MAXVOXELS; ++i)
    {
        auto *voxel = voxmodels[i];
        if (!voxel) continue;
        md_clearVoxelPalettes(voxel);
        md_deleteTexture(voxel->texid8bit);
    }
}
