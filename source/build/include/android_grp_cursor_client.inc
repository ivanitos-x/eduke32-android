#include "android_grp_cursor.h"

static int32_t readGrpMember(int32_t groupnum, int32_t filenum, int32_t &cursor,
                             void *buffer, int32_t leng)
{
    if (groupfil[groupnum] == -1) return 0;

    int32_t rootgroupnum = groupnum;
    int64_t parent = 0;
    while (groupfilgrp[rootgroupnum] != GRP_FILESYSTEM)
    {
        parent += gfileoffs[groupfilgrp[rootgroupnum]][groupfil[rootgroupnum]];
        rootgroupnum = groupfilgrp[rootgroupnum];
    }
    if (groupfil[rootgroupnum] == -1) return 0;

    int32_t absolute = 0;
    int32_t const count = AndroidGrpCursor::readWindow(parent,
        gfileoffs[groupnum][filenum],gfileoffs[groupnum][filenum+1],cursor,leng,absolute);
    if (count <= 0) return count;
    if (absolute != groupfilpos[rootgroupnum])
    {
        if (Blseek(groupfil[rootgroupnum],absolute,BSEEK_SET) != absolute)
        {
            groupfilpos[rootgroupnum] = -1;
            return -1;
        }
        groupfilpos[rootgroupnum] = absolute;
    }
    int32_t const actual = Bread(groupfil[rootgroupnum],buffer,count);
    if (actual > 0)
    {
        cursor += actual;
        groupfilpos[rootgroupnum] += actual;
    }
    else if (actual < 0)
        groupfilpos[rootgroupnum] = -1;  // invalidate cached physical cursor on failure
    return actual;
}

static int32_t seekGrpMember(int32_t groupnum, intptr_t filenum, int32_t &cursor,
                             int32_t offset, int32_t whence)
{
    if (groupfil[groupnum] == -1) return -1;
    int32_t const position = AndroidGrpCursor::seekPosition(gfileoffs[groupnum][filenum],
        gfileoffs[groupnum][filenum+1],cursor,offset,whence);
    if (position >= 0) cursor = position;
    return position;
}
