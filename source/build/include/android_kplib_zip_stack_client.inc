#include "android_kplib_zip_directory.h"

int32_t kzaddstack(const char *filnam)
{
    buildvfs_FILE fil;
    int32_t i, j, k, leng, hashind, zipnamoffs, numfiles;
    char tempbuf[260+46];

    #if defined(__ANDROID__) && !defined(USE_PHYSFS)
    fil = !strncmp(filnam,"saf://",6) ? fopenfrompath(filnam,"rb") : buildvfs_fopen_read(filnam);
#else
    fil = buildvfs_fopen_read(filnam);
#endif
    if (!fil) //if file not found, assume it's a directory
    {
        //Add directory name to internal list (using kzhashbuf for convenience of dynamic allocation)
        i = strlen(filnam)+5; if (!kzcheckhashsiz(i)) return -1;
        B_BUF32(&kzhashbuf[kzhashpos], kzdirnamhead); kzdirnamhead = kzhashpos;
        strcpy(&kzhashbuf[kzhashpos+4],filnam);
        kzhashpos += i;

        return -1;
    }

    //Write ZIP/GRP filename to hash
    i = strlen(filnam)+1; if (!kzcheckhashsiz(i)) { buildvfs_fclose(fil); return -1; }
    strcpy(&kzhashbuf[kzhashpos],filnam);
    zipnamoffs = kzhashpos; kzhashpos += i;

    if (buildvfs_fread(&i,1,4,fil)!=4)
    {
        kzhashpos = zipnamoffs;
        buildvfs_fclose(fil);
        return -1;
    }
    if (i == B_LITTLE32(0x04034b50)) //'PK\3\4' is ZIP file id
    {
        int32_t oldHeads[ARRAY_SIZE(kzhashead)];
        Bmemcpy(oldHeads,kzhashead,sizeof(oldHeads));
        int32_t const oldLast = kzlastfnam;
        // FILE and PHYSFS use different seek-success conventions.
        // Byte-sized fread returns an exact byte count in both.
        auto const read = [fil](uint64_t offset, void *dst, size_t count)
        {
            buildvfs_fseek_abs(fil,(int32_t)offset);
            return buildvfs_ftell(fil) == (int64_t)offset &&
                   (int64_t)buildvfs_fread(dst,1,count,fil) == (int64_t)count;
        };
        auto const emit = [zipnamoffs](const char *name, uint32_t offset)
        {
            int32_t const len = (int32_t)strlen(name)+22;
            if (!kzcheckhashsiz(len)) return false;
            int32_t const hash = kzcalchash(name);
            B_BUF32(&kzhashbuf[kzhashpos], kzhashead[hash]);
            B_BUF32(&kzhashbuf[kzhashpos+4], kzlastfnam);
            B_BUF32(&kzhashbuf[kzhashpos+8], zipnamoffs);
            B_BUF32(&kzhashbuf[kzhashpos+12], offset);
            B_BUF32(&kzhashbuf[kzhashpos+16], 0);
            kzhashbuf[kzhashpos+20] = 1;
            strcpy(&kzhashbuf[kzhashpos+21],name);
            kzhashead[hash] = kzhashpos; kzlastfnam = kzhashpos; kzhashpos += len;
            return true;
        };
        if (!AndroidKplibZipDirectory::scan<260>(buildvfs_flength(fil),read,emit))
        {
            // Do not leave a partial index or disturb previously mounted archives.
            Bmemcpy(kzhashead,oldHeads,sizeof(oldHeads));
            kzlastfnam = oldLast;
            kzhashpos = zipnamoffs;
            buildvfs_fclose(fil);
            return -1;
        }
    }
    else if (i == B_LITTLE32(0x536e654b)) //'KenS' is GRP file id
    {
        buildvfs_fread(tempbuf,12,1,fil);
        if ((B_UNBUF32(&tempbuf[0]) != B_LITTLE32(0x65766c69u)) || //'ilve'
                (B_UNBUF32(&tempbuf[4]) != B_LITTLE32(0x6e616d72u)))   //'rman'
            { buildvfs_fclose(fil); return 0; }
        numfiles = B_LITTLE32(B_UNBUF32(&tempbuf[8])); k = ((numfiles+1)<<4);
        for (i=0; i<numfiles; i++,k+=leng)
        {
            buildvfs_fread(tempbuf,16,1,fil);
            leng = B_LITTLE32(B_UNBUF32(&tempbuf[12])); //File length
            tempbuf[12] = 0;

            //Write information into hash
            j = strlen(tempbuf)+22; if (!kzcheckhashsiz(j)) { buildvfs_fclose(fil); return -1; }
            hashind = kzcalchash(tempbuf);
            B_BUF32(&kzhashbuf[kzhashpos], kzhashead[hashind]);
            B_BUF32(&kzhashbuf[kzhashpos+4], kzlastfnam);
            B_BUF32(&kzhashbuf[kzhashpos+8], zipnamoffs);
            B_BUF32(&kzhashbuf[kzhashpos+12], k); //fileoffs
            B_BUF32(&kzhashbuf[kzhashpos+16], leng); //fileleng
            kzhashbuf[kzhashpos+20] = 0; //iscomp
            strcpy(&kzhashbuf[kzhashpos+21],tempbuf);
            kzhashead[hashind] = kzhashpos; kzlastfnam = kzhashpos; kzhashpos += j;
        }
    }
    buildvfs_fclose(fil);
    return 0;
}
