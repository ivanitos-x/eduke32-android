// Build v5/v6 record loops from engine.cpp. See BUILDLIC.TXT.
bool AndroidLegacyMapReadSectors(
    int version, sectortype *destination, int count, void *context, LegacyMapRead read,
    LegacyMapSectorWriter write)
{
    switch (version)
    {
        case 5:
        {
            struct sectortypev5 v5sect;
            struct sectortypev6 v6sect;

            for (int i = 0; i < count; i++)
            {
                if (!read(context, &v5sect, sizeof(v5sect)))
                    return false;

                v5sect.wallptr       = B_LITTLE16(v5sect.wallptr);
                v5sect.wallnum       = B_LITTLE16(v5sect.wallnum);
                v5sect.ceilingpicnum = B_LITTLE16(v5sect.ceilingpicnum);
                v5sect.floorpicnum   = B_LITTLE16(v5sect.floorpicnum);
                v5sect.ceilingheinum = B_LITTLE16(v5sect.ceilingheinum);
                v5sect.floorheinum   = B_LITTLE16(v5sect.floorheinum);
                v5sect.ceilingz      = B_LITTLE32(v5sect.ceilingz);
                v5sect.floorz        = B_LITTLE32(v5sect.floorz);
                v5sect.lotag         = B_LITTLE16(v5sect.lotag);
                v5sect.hitag         = B_LITTLE16(v5sect.hitag);
                v5sect.extra         = B_LITTLE16(v5sect.extra);

                convertv5sectv6(&v5sect, &v6sect);
                write(&v6sect, &destination[i]);
            }
            break;
        }

        case 6:
        {
            struct sectortypev6 v6sect;

            for (int i = 0; i < count; i++)
            {
                if (!read(context, &v6sect, sizeof(v6sect)))
                    return false;

                v6sect.wallptr       = B_LITTLE16(v6sect.wallptr);
                v6sect.wallnum       = B_LITTLE16(v6sect.wallnum);
                v6sect.ceilingpicnum = B_LITTLE16(v6sect.ceilingpicnum);
                v6sect.floorpicnum   = B_LITTLE16(v6sect.floorpicnum);
                v6sect.ceilingheinum = B_LITTLE16(v6sect.ceilingheinum);
                v6sect.floorheinum   = B_LITTLE16(v6sect.floorheinum);
                v6sect.ceilingz      = B_LITTLE32(v6sect.ceilingz);
                v6sect.floorz        = B_LITTLE32(v6sect.floorz);
                v6sect.lotag         = B_LITTLE16(v6sect.lotag);
                v6sect.hitag         = B_LITTLE16(v6sect.hitag);
                v6sect.extra         = B_LITTLE16(v6sect.extra);

                write(&v6sect, &destination[i]);
            }
            break;
        }
    }
    return true;
}

bool AndroidLegacyMapReadWalls(
    int version, walltype *destination, int count, const sectortype *sectors, int sectorCount,
    void *context, LegacyMapRead read, LegacyMapWallWriter write)
{
    switch (version)
    {
        case 5:
        {
            struct walltypev5 v5wall;
            struct walltypev6 v6wall;

            for (int i = 0; i < count; i++)
            {
                if (!read(context, &v5wall, sizeof(v5wall)))
                    return false;

                v5wall.x           = B_LITTLE32(v5wall.x);
                v5wall.y           = B_LITTLE32(v5wall.y);
                v5wall.point2      = B_LITTLE16(v5wall.point2);
                v5wall.picnum      = B_LITTLE16(v5wall.picnum);
                v5wall.overpicnum  = B_LITTLE16(v5wall.overpicnum);
                v5wall.cstat       = B_LITTLE16(v5wall.cstat);
                v5wall.nextsector1 = B_LITTLE16(v5wall.nextsector1);
                v5wall.nextwall1   = B_LITTLE16(v5wall.nextwall1);
                v5wall.nextsector2 = B_LITTLE16(v5wall.nextsector2);
                v5wall.nextwall2   = B_LITTLE16(v5wall.nextwall2);
                v5wall.lotag       = B_LITTLE16(v5wall.lotag);
                v5wall.hitag       = B_LITTLE16(v5wall.hitag);
                v5wall.extra       = B_LITTLE16(v5wall.extra);

                convertv5wallv6(&v5wall, &v6wall, i, sectors, sectorCount);
                write(&v6wall, &destination[i]);
            }
            break;
        }

        case 6:
        {
            struct walltypev6 v6wall;

            for (int i = 0; i < count; i++)
            {
                if (!read(context, &v6wall, sizeof(v6wall)))
                    return false;

                v6wall.x          = B_LITTLE32(v6wall.x);
                v6wall.y          = B_LITTLE32(v6wall.y);
                v6wall.point2     = B_LITTLE16(v6wall.point2);
                v6wall.nextsector = B_LITTLE16(v6wall.nextsector);
                v6wall.nextwall   = B_LITTLE16(v6wall.nextwall);
                v6wall.picnum     = B_LITTLE16(v6wall.picnum);
                v6wall.overpicnum = B_LITTLE16(v6wall.overpicnum);
                v6wall.cstat      = B_LITTLE16(v6wall.cstat);
                v6wall.lotag      = B_LITTLE16(v6wall.lotag);
                v6wall.hitag      = B_LITTLE16(v6wall.hitag);
                v6wall.extra      = B_LITTLE16(v6wall.extra);

                write(&v6wall, &destination[i]);
            }
            break;
        }
    }
    return true;
}

bool AndroidLegacyMapReadSprites(
    int version, spritetype *destination, int count, const sectortype *sectors, void *context,
    LegacyMapRead read, LegacyMapSpriteWriter write, LegacyMapCheckSprite checkSprite)
{
    switch (version)
    {
        case 5:
        {
            struct spritetypev5 v5spr;
            struct spritetypev6 v6spr;

            for (int i = 0; i < count; i++)
            {
                if (!read(context, &v5spr, sizeof(v5spr)))
                    return false;

                v5spr.x       = B_LITTLE32(v5spr.x);
                v5spr.y       = B_LITTLE32(v5spr.y);
                v5spr.z       = B_LITTLE32(v5spr.z);
                v5spr.picnum  = B_LITTLE16(v5spr.picnum);
                v5spr.ang     = B_LITTLE16(v5spr.ang);
                v5spr.xvel    = B_LITTLE16(v5spr.xvel);
                v5spr.yvel    = B_LITTLE16(v5spr.yvel);
                v5spr.zvel    = B_LITTLE16(v5spr.zvel);
                v5spr.owner   = B_LITTLE16(v5spr.owner);
                v5spr.sectnum = B_LITTLE16(v5spr.sectnum);
                v5spr.statnum = B_LITTLE16(v5spr.statnum);
                v5spr.lotag   = B_LITTLE16(v5spr.lotag);
                v5spr.hitag   = B_LITTLE16(v5spr.hitag);
                v5spr.extra   = B_LITTLE16(v5spr.extra);

                convertv5sprv6(&v5spr, &v6spr, sectors);
                write(&v6spr, &destination[i]);
                checkSprite(i);
            }
            break;
        }

        case 6:
        {
            struct spritetypev6 v6spr;

            for (int i = 0; i < count; i++)
            {
                if (!read(context, &v6spr, sizeof(v6spr)))
                    return false;

                v6spr.x       = B_LITTLE32(v6spr.x);
                v6spr.y       = B_LITTLE32(v6spr.y);
                v6spr.z       = B_LITTLE32(v6spr.z);
                v6spr.cstat   = B_LITTLE16(v6spr.cstat);
                v6spr.picnum  = B_LITTLE16(v6spr.picnum);
                v6spr.ang     = B_LITTLE16(v6spr.ang);
                v6spr.xvel    = B_LITTLE16(v6spr.xvel);
                v6spr.yvel    = B_LITTLE16(v6spr.yvel);
                v6spr.zvel    = B_LITTLE16(v6spr.zvel);
                v6spr.owner   = B_LITTLE16(v6spr.owner);
                v6spr.sectnum = B_LITTLE16(v6spr.sectnum);
                v6spr.statnum = B_LITTLE16(v6spr.statnum);
                v6spr.lotag   = B_LITTLE16(v6spr.lotag);
                v6spr.hitag   = B_LITTLE16(v6spr.hitag);
                v6spr.extra   = B_LITTLE16(v6spr.extra);

                write(&v6spr, &destination[i]);
                checkSprite(i);
            }
            break;
        }
    }
    return true;
}
