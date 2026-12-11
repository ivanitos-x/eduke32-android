#pragma once

namespace AndroidMenu
{
constexpr MenuMenuFormat_t saveListFormat = { { 200 << 16, 49 << 16 }, 180 << 16 };
constexpr MenuEntryFormat_t saveSlotFormat = { 2 << 16, -1, 78 << 16 };

inline MenuFont_t userMapFont(MenuFont_t font)
{
    if (font.emptychar.y > 0)
        font.zoom = divscale16(10 << 16, font.emptychar.y);
    return font;
}

inline MenuFont_t saveSlotFont(MenuFont_t font)
{
    if (font.emptychar.y > 0)
        font.zoom = divscale16(8 << 16, font.emptychar.y);
    return font;
}

inline void openUserMap(MenuFileSelect_t *menu, char *lastDirectory, const char *root)
{
    if (!menu->destination[0])
        Bstrcpy(menu->destination, lastDirectory[0] ? lastDirectory : root);

    Bcorrectfilename(menu->destination, 1);
    fnlist_getnames(&menu->fnlist, menu->destination, menu->pattern, 0, 0);

    if (!lastDirectory[0])
    {
        for (auto directory = menu->fnlist.finddirs; directory; directory = directory->next)
        {
            char path[BMAX_PATH];
            Bsnprintf(path, sizeof(path), "%s%s/", root, directory->name);
            if (Bstrcmp(path, menu->startdir) == 0)
            {
                Bstrcpy(menu->destination, path);
                Bcorrectfilename(menu->destination, 1);
                fnlist_getnames(&menu->fnlist, menu->destination, menu->pattern, 0, 0);
                break;
            }
        }
    }
    Bstrcpy(lastDirectory, menu->destination);
}

inline bool selectParentDirectory(MenuFileSelect_t *menu)
{
    size_t const length = Bstrlen(menu->destination);
    if (length <= 1 || length + sizeof("../") > BMAX_PATH)
        return false;

    Bstrcat(menu->destination, "../");
    Bcorrectfilename(menu->destination, 1);
    return true;
}

template <typename SaveList>
int findSaveSlot(SaveList const &saves, int count, const char *path, int offset)
{
    for (int i = 0; i < count; ++i)
        if (Bstrcmp(saves[i].brief.path, path) == 0)
            return i + offset;

    return -1;
}
}
