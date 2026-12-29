// Derived from Build engine.cpp calc_sector_reachability. See BUILDLIC.TXT.
#include "android_sector_graph.h"
#include <string.h>
#include <assert.h>

namespace
{
inline int16_t read16(uint8_t const *p)
{
    int16_t value;
    memcpy(&value, p, sizeof(value));
    return value;
}
inline bool test(uint8_t const *row, int n)
{
    return (row[n>>3] & (1u<<(n&7))) != 0;
}
inline void add(int16_t *queue, uint8_t *row, int16_t &count, int next)
{
    if (next>=0 && !test(row,next))
    {
        row[next>>3] |= uint8_t(1u<<(next&7));
        queue[count++] = int16_t(next);
    }
}
}

extern "C" void AndroidSectorGraphBuild(AndroidSectorGraph const *graph)
{
    auto const &g = *graph;
    auto const *sectors = static_cast<uint8_t const *>(g.sectors);
    auto const *walls = static_cast<uint8_t const *>(g.walls);
    size_t const rowSize = (g.numsectors+7)>>3;
    for (int sectnum=0; sectnum<g.numsectors; ++sectnum)
    {
        auto *row = g.reachable + sectnum*rowSize;
        memset(row,0,rowSize);
        int16_t count=0;
        add(g.queue,row,count,sectnum);
        for (int listidx=0; listidx<count; ++listidx)
        {
            assert((unsigned)listidx < (unsigned)g.numsectors);
            int const other = g.queue[listidx];
            assert((unsigned)other < (unsigned)g.numsectors);
            auto const *sec = sectors + other*40;
            int const start = read16(sec);
            int const end = start+read16(sec+2);
            for (int j=start; j<end; ++j)
                g.wallsect[j]=int16_t(other);
            auto const *otherRow = g.reachable + other*rowSize;
            if (sectnum!=other && test(otherRow,sectnum))
            {
                memcpy(row,otherRow,rowSize);
                break;
            }
            auto const *w = walls + start*32 + 12;
            if (g.yaxNextwall)
            {
                for (int j=start; j<end; ++j,w+=32)
                {
                    add(g.queue,row,count,read16(w));
                    int const upper = g.yaxNextwall[j][0];
                    if (upper>=0)
                        add(g.queue,row,count,read16(walls+upper*32+12));
                    int const lower = g.yaxNextwall[j][1];
                    if (lower>=0)
                        add(g.queue,row,count,read16(walls+lower*32+12));
                }
            }
            else if (g.verticalNeighbor)
            {
                for (int j=start; j<end; ++j,w+=32)
                {
                    add(g.queue,row,count,read16(w));
                    add(g.queue,row,count,g.verticalNeighbor(int16_t(j),0));
                    add(g.queue,row,count,g.verticalNeighbor(int16_t(j),1));
                }
            }
            else
            {
                for (int j=start; j<end; ++j,w+=32)
                    add(g.queue,row,count,read16(w));
            }
        }
    }
}
