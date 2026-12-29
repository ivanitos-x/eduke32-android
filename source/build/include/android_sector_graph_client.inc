    static_assert(sizeof(usectortype)==40 && sizeof(sectortype)==40 &&
                  sizeof(uwalltype)==32 && sizeof(walltype)==32 &&
                  offsetof(usectortype, wallptr)==0 && offsetof(usectortype, wallnum)==2 &&
                  offsetof(uwalltype, nextsector)==12, "Build v7 graph ABI");
    AndroidSectorGraph graph{sector, wall,
        numsectors, wallsect, sectlist, reachablesectors, nullptr, nullptr};
#ifdef YAX_ENABLE
# ifndef NEW_MAP_FORMAT
    if (!editstatus)
        graph.yaxNextwall = yax_nextwall;
    else
# endif
        graph.verticalNeighbor = yax_vnextsec;
#endif
    AndroidSectorGraphBuild(&graph);
