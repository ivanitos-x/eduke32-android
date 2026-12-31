#ifdef EDUKE_SHARED_GRP_DIRECTORY
#include "android_vfs_list_plan.h"
#define vfsPlanListEntry AndroidVfsPlanListEntry
#else
#include "android_vfs_list_plan_kernel.inc"
#endif

int32_t klistaddentry(BUILDVFS_FIND_REC **rec, const char *name, int32_t type, int32_t source)
{
    BUILDVFS_FIND_REC *r = nullptr, *attach = nullptr;
#ifdef _WIN32
    int16_t const *editStatus = nullptr;
#else
    extern int16_t editstatus;
    int16_t const *editStatus = &editstatus;
#endif
    if (vfsPlanListEntry(*rec, name, type, source, editStatus, &attach, &r))
        return 1;

    if (r)
    {
        r->type = type;
        r->source = source;
        return 0;
    }

    r = (BUILDVFS_FIND_REC *)Xmalloc(sizeof(BUILDVFS_FIND_REC)+strlen(name)+1);

    r->name = (char *)r + sizeof(BUILDVFS_FIND_REC); strcpy(r->name, name);
    r->type = type;
    r->source = source;
    r->usera = r->userb = NULL;

    if (!attach)  	// we are the first item
    {
        r->prev = NULL;
        r->next = *rec;
        if (*rec)(*rec)->prev = r;
        *rec = r;
    }
    else
    {
        r->prev = attach;
        r->next = attach->next;
        if (attach->next) attach->next->prev = r;
        attach->next = r;
    }

    return 0;
}
