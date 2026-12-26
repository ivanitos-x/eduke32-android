// Android-only fallback for the Build virtual-resource namespace.
// General openfrompath()/fopenfrompath() and the Java SAF policy remain strict.
#if defined(__ANDROID__) && !defined(USE_PHYSFS)
static inline bool safVirtualSeparator(char value) { return value == '/' || value == '\\'; }

static inline bool safVirtualComponentEquals(char const *component, size_t length, char const *word)
{
    if (strlen(word) != length) return false;
    for (size_t i=0; i<length; ++i)
    {
        char c=component[i];
        if (c >= 'A' && c <= 'Z') c += 'a'-'A';
        if (c != word[i]) return false;
    }
    return true;
}

// Legacy resource names may begin with one virtual root separator (CON maps,
// music, usermaps); they are not arbitrary OS absolute paths. Return a path
// relative to the already granted tree only. Never retry through Bopen().
static inline char const *safVirtualResourceName(char const *name)
{
    if (!name || !safVirtualSeparator(name[0]) || !name[1] || safVirtualSeparator(name[1]))
        return nullptr;
    char const *relative=name+1, *component=relative;
    bool first=true;
    for (char const *p=relative;;++p)
    {
        if (*p==':') return nullptr;
        if (*p && !safVirtualSeparator(*p)) continue;
        size_t const length=p-component;
        // Reject empty components, . and ..; callers can use the unchanged
        // ordinary relative-path search for other spellings.
        if (!length || safVirtualComponentEquals(component,length,".") ||
                       safVirtualComponentEquals(component,length,"..")) return nullptr;
        if (first)
        {
            static char const *const osRoots[]={
                "data","storage","sdcard","mnt","proc","sys","dev","system","vendor",
                "apex","odm","product","system_ext","cache","metadata","acct","config",
                "debug_ramdisk","linkerconfig","oem","persist","root","tmp","home",
                "bin","etc","usr","var","opt","lib","lib64","sbin"
            };
            for (char const *root:osRoots)
                if (safVirtualComponentEquals(component,length,root)) return nullptr;
            first=false;
        }
        if (!*p) break;
        component=p+1;
    }
    return relative;
}
#endif

static inline buildvfs_kfd openGameResourceFromPath(char const *name, char **where, int32_t flags, int32_t mode)
{
    buildvfs_kfd fd=openfrompath_internal(name,where,flags,mode);
#if defined(__ANDROID__) && !defined(USE_PHYSFS)
    if (fd < 0 && safReadEnabled() && (flags & (BO_WRONLY|BO_RDWR|BO_CREAT|BO_TRUNC)) == 0)
    {
        if (char const *relative=safVirtualResourceName(name))
        {
            fd=safOpenRead(relative);
            if (fd>=0)
            {
                Xfree(*where);
                *where=(char *)Xmalloc(strlen(relative)+7);
                strcpy(*where,"saf://");
                strcat(*where,relative);
            }
        }
    }
#endif
    return fd;
}
