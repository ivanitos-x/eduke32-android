// Shared source, but game-local GL model and scratch ownership. RFF memory
// and VFS files retain their distinct provider/cache/error routes.
static inline void voxelFinalizeLoadedModel(voxmodel_t *vm, int32_t is8bit)
{
    // The RFF legacy path wrote x/y/z individually; no vector padding exists.
    static_assert(sizeof(voxsiz) == 3 * sizeof(voxsiz.x));
    static_assert(sizeof(voxpiv) == 3 * sizeof(voxpiv.x));
    if (vm)
    {
        vm->mdnum = 1; //VOXel model id
        vm->scale = vm->bscale = 1.f;
        vm->siz = voxsiz;
        vm->piv = voxpiv;
        vm->is8bit = is8bit;

        vm->texid = (uint32_t*)Xcalloc(MAXPALOOKUPS, sizeof(uint32_t));
    }
}

static inline void voxelResetLoadScratch()
{
    DO_FREE_AND_NULL(shcntmal);
    DO_FREE_AND_NULL(vbit);
    DO_FREE_AND_NULL(vcol);
    vnum = vmax = 0;
    DO_FREE_AND_NULL(vcolhashead);
}

void voxfree(voxmodel_t *m)
{
    if (!m)
        return;

#ifdef USE_GLEXT
    voxvbofree(m);
#endif

    DO_FREE_AND_NULL(m->mytex);
    DO_FREE_AND_NULL(m->vertex);
    DO_FREE_AND_NULL(m->index);
    DO_FREE_AND_NULL(m->texid);

    Xfree(m);
}

voxmodel_t *voxload(const char *filnam)
{
    int32_t is8bit, ret;

    const int32_t i = Bstrlen(filnam)-4;
    if (i < 0)
        return NULL;

    if (!Bstrcasecmp(&filnam[i], ".vox")) { ret = loadvox(filnam); is8bit = 1; }
    else if (!Bstrcasecmp(&filnam[i], ".kvx")) { ret = loadkvx(filnam); is8bit = 1; }
    else if (!Bstrcasecmp(&filnam[i], ".kv6")) { ret = loadkv6(filnam); is8bit = 0; }
    //else if (!Bstrcasecmp(&filnam[i],".vxl")) { ret = loadvxl(filnam); is8bit = 0; }
    else return NULL;

    voxmodel_t* vm = NULL;
    if (ret >= 0)
    {
        // file presence is guaranteed
        buildvfs_kfd filh = kopen4load(filnam, 0);
        int32_t const filelen = kfilelength(filh);
        kclose(filh);

        char voxcacheid[BMAX_PATH];
        texcache_calcid(voxcacheid, filnam, filelen, -1, -1);

        // static variable 'gvox' is normally defined by 'vox2poly' -- do same here for safety
        if (!(gvox = vm = voxcache_fetchvoxmodel(voxcacheid)))
        {
            vm = vox2poly();
            voxcache_writevoxmodel(voxcacheid, vm);
        }

        voxelFinalizeLoadedModel(vm, is8bit);
    }

    voxelResetLoadScratch();

    return vm;
}
