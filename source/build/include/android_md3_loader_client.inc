// Cold MD3 loader shared in source; each engine owns its VFS, memory and GL state.
#include "android_md3_geometry.h"
static md3model_t *md3load(buildvfs_kfd fil)
{
    int32_t i, surfi, ofsurf, offs[4], leng[4];
    int32_t maxtrispersurf;
    md3model_t *m;
    md3surf_t *s;

    m = (md3model_t *)Xcalloc(1,sizeof(md3model_t));
    m->mdnum = 3; m->texid = 0; m->scale = .01f;

    m->muladdframes = NULL;

    if (kread_and_test(fil, &m->head, SIZEOF_MD3HEAD_T)) { md3free(m); return nullptr; }

#if B_BIG_ENDIAN != 0
    m->head.id = B_LITTLE32(m->head.id);             m->head.vers = B_LITTLE32(m->head.vers);
    m->head.flags = B_LITTLE32(m->head.flags);       m->head.numframes = B_LITTLE32(m->head.numframes);
    m->head.numtags = B_LITTLE32(m->head.numtags);   m->head.numsurfs = B_LITTLE32(m->head.numsurfs);
    m->head.numskins = B_LITTLE32(m->head.numskins); m->head.ofsframes = B_LITTLE32(m->head.ofsframes);
    m->head.ofstags = B_LITTLE32(m->head.ofstags); m->head.ofssurfs = B_LITTLE32(m->head.ofssurfs);
    m->head.eof = B_LITTLE32(m->head.eof);
#endif

    if ((m->head.id != IDP3_MAGIC) && (m->head.vers != 15)) { md3free(m); return nullptr; }

    const int64_t length = kfilelength(fil);
    AndroidMD3HeaderPlan headerPlan;
    if (!EDukeMD3PlanHeader(&m->head, length, &headerPlan)) { md3free(m); return nullptr; }

    m->numskins = m->head.numskins; //<- dead code?
    m->numframes = m->head.numframes;

    ofsurf = m->head.ofssurfs;

    i = headerPlan.frameBytes;
    if (klseek(fil,m->head.ofsframes,SEEK_SET) != m->head.ofsframes) { md3free(m); return nullptr; }
    m->head.frames = (md3frame_t *)Xmalloc(i);
    if (kread_and_test(fil,m->head.frames,i)) { md3free(m); return nullptr; }

    if (m->head.numtags == 0) m->head.tags = NULL;
    else
    {
        i = headerPlan.tagBytes;
        if (klseek(fil,m->head.ofstags,SEEK_SET) != m->head.ofstags) { md3free(m); return nullptr; }
        m->head.tags = (md3tag_t *)Xmalloc(i);
        if (kread_and_test(fil,m->head.tags,i)) { md3free(m); return nullptr; }
    }

    if (klseek(fil,m->head.ofssurfs,SEEK_SET) != m->head.ofssurfs) { md3free(m); return nullptr; }
    m->head.surfs = (md3surf_t *)Xcalloc(m->head.numsurfs, sizeof(md3surf_t));
    // NOTE: We assume that NULL is represented by all-zeros.
    // surfs[0].geometry is for POLYMER_MD_PROCESS_CHECK (else: crashes).
    // surfs[i].geometry is for FREE_SURFS_GEOMETRY.
    Bassert(m->head.surfs[0].geometry == NULL);

#if B_BIG_ENDIAN != 0
    {
        int32_t j, *l;

        for (i = m->head.numframes-1; i>=0; i--)
        {
            l = (int32_t *)&m->head.frames[i].min;
            for (j=3+3+3+1-1; j>=0; j--) l[j] = B_LITTLE32(l[j]);
        }

        for (i = m->head.numtags-1; i>=0; i--)
        {
            l = (int32_t *)&m->head.tags[i].p;
            for (j=3+3+3+3-1; j>=0; j--) l[j] = B_LITTLE32(l[j]);
        }
    }
#endif

    maxtrispersurf = 0;

    for (surfi=0; surfi<m->head.numsurfs; surfi++)
    {
        s = &m->head.surfs[surfi];
        if (klseek(fil,ofsurf,SEEK_SET) != ofsurf) { md3free(m); return nullptr; }
        if (kread_and_test(fil,s,SIZEOF_MD3SURF_T)) { md3free(m); return nullptr; }

#if B_BIG_ENDIAN != 0
        {
            int32_t j, *l;
            s->id = B_LITTLE32(s->id);
            l =	(int32_t *)&s->flags;
            for	(j=1+1+1+1+1+1+1+1+1+1-1; j>=0; j--) l[j] = B_LITTLE32(l[j]);
        }
#endif

        AndroidMD3SurfacePlan plan;
        if (!EDukeMD3PlanSurface(&m->head, s, ofsurf, surfi + 1 < m->head.numsurfs, length, &plan))
        {
            md3free(m);
            return nullptr;
        }
        Bmemcpy(offs, plan.offsets, sizeof(offs));
        Bmemcpy(leng, plan.lengths, sizeof(leng));
        s->tris = (md3tri_t *)Xmalloc(plan.totalBytes);

        s->shaders = (md3shader_t *)(((intptr_t)s->tris)+leng[0]);
        s->uv      = (md3uv_t *)(((intptr_t)s->shaders)+leng[1]);
        s->xyzn    = (md3xyzn_t *)(((intptr_t)s->uv)+leng[2]);

        if (klseek(fil,offs[0],SEEK_SET) != offs[0] && leng[0]) { md3free(m); return nullptr; }
        if (kread_and_test(fil,s->tris   ,leng[0])) { md3free(m); return nullptr; }
        if (klseek(fil,offs[1],SEEK_SET) != offs[1] && leng[1]) { md3free(m); return nullptr; }
        if (kread_and_test(fil,s->shaders,leng[1])) { md3free(m); return nullptr; }
        if (klseek(fil,offs[2],SEEK_SET) != offs[2] && leng[2]) { md3free(m); return nullptr; }
        if (kread_and_test(fil,s->uv     ,leng[2])) { md3free(m); return nullptr; }
        if (klseek(fil,offs[3],SEEK_SET) != offs[3] && leng[3]) { md3free(m); return nullptr; }
        if (kread_and_test(fil,s->xyzn   ,leng[3])) { md3free(m); return nullptr; }

#if B_BIG_ENDIAN != 0
        {
            int32_t j, *l;

            for (i=s->numtris-1; i>=0; i--)
            {
                for (j=2; j>=0; j--) s->tris[i].i[j] = B_LITTLE32(s->tris[i].i[j]);
            }
            for (i=s->numshaders-1; i>=0; i--)
            {
                s->shaders[i].i = B_LITTLE32(s->shaders[i].i);
            }
            for (i=s->numverts-1; i>=0; i--)
            {
                l = (int32_t *)&s->uv[i].u;
                l[0] = B_LITTLE32(l[0]);
                l[1] = B_LITTLE32(l[1]);
            }
            for (i=s->numframes*s->numverts-1; i>=0; i--)
            {
                s->xyzn[i].x = (int16_t)B_LITTLE16((uint16_t)s->xyzn[i].x);
                s->xyzn[i].y = (int16_t)B_LITTLE16((uint16_t)s->xyzn[i].y);
                s->xyzn[i].z = (int16_t)B_LITTLE16((uint16_t)s->xyzn[i].z);
            }
        }
#endif
        if (!EDukeMD3ValidateIndices(s->tris, s->numtris, s->numverts)) { md3free(m); return nullptr; }

        maxmodelverts = max(maxmodelverts, s->numverts);
        maxmodeltris = max(maxmodeltris, s->numtris);
        maxtrispersurf = max(maxtrispersurf, s->numtris);
        ofsurf = plan.nextOffset;
    }

    m->indexes = (uint16_t *)Xmalloc(sizeof(uint16_t) * maxtrispersurf);
    m->vindexes = (uint16_t *)Xmalloc(sizeof(uint16_t) * maxtrispersurf * 3);
    m->maxdepths = (float *)Xmalloc(sizeof(float) * maxtrispersurf);

    m->vbos = NULL;

    return m;
}
