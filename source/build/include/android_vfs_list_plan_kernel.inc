// Inspect only caller-owned nodes. The originating VFS performs all mutation and allocation.
static int32_t vfsPlanListEntry(BUILDVFS_FIND_REC *head, const char *name, int32_t type, int32_t source,
    int16_t const *editStatus, BUILDVFS_FIND_REC **outAttach, BUILDVFS_FIND_REC **outReplace)
{
    BUILDVFS_FIND_REC *attach = nullptr, *replace = nullptr, *last = nullptr;
    *outAttach = *outReplace = nullptr;
    for (attach = head; attach; last = attach, attach = attach->next)
    {
        if (type == BUILDVFS_FIND_DRIVE) continue;
#ifdef _WIN32
        int32_t const insensitive = 1;
#else
        int32_t const insensitive = source == BUILDVFS_SOURCE_GRP || attach->source == BUILDVFS_SOURCE_GRP ||
            source == BUILDVFS_SOURCE_ZIP || attach->source == BUILDVFS_SOURCE_ZIP || !*editStatus;
#endif
        int32_t const v = insensitive ? Bstrcasecmp(name, attach->name) : Bstrcmp(name, attach->name);
        if (v > 0) continue;
        if (v < 0)
        {
            attach = nullptr;
            break;
        }
        if (source >= attach->source) return 1;
        replace = attach;
        break;
    }
    if (!attach) attach = last;
    *outAttach = attach;
    *outReplace = replace;
    return 0;
}
