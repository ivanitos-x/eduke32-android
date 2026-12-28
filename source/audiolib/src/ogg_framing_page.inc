// Ogg framing from minivorbis.h (Xiph.Org BSD license).

OGG_FRAME_PAGE_SCOPE int OGG_FRAME_PAGE(version)(const ogg_page *og){
  return((int)(og->header[4]));
}

OGG_FRAME_PAGE_SCOPE int OGG_FRAME_PAGE(continued)(const ogg_page *og){
  return((int)(og->header[5]&0x01));
}

OGG_FRAME_PAGE_SCOPE int OGG_FRAME_PAGE(bos)(const ogg_page *og){
  return((int)(og->header[5]&0x02));
}

OGG_FRAME_PAGE_SCOPE int OGG_FRAME_PAGE(eos)(const ogg_page *og){
  return((int)(og->header[5]&0x04));
}

OGG_FRAME_PAGE_SCOPE ogg_int64_t OGG_FRAME_PAGE(granulepos)(const ogg_page *og){
  unsigned char *page=og->header;
  ogg_uint64_t granulepos=page[13]&(0xff);
  granulepos= (granulepos<<8)|(page[12]&0xff);
  granulepos= (granulepos<<8)|(page[11]&0xff);
  granulepos= (granulepos<<8)|(page[10]&0xff);
  granulepos= (granulepos<<8)|(page[9]&0xff);
  granulepos= (granulepos<<8)|(page[8]&0xff);
  granulepos= (granulepos<<8)|(page[7]&0xff);
  granulepos= (granulepos<<8)|(page[6]&0xff);
  return((ogg_int64_t)granulepos);
}

OGG_FRAME_PAGE_SCOPE int OGG_FRAME_PAGE(serialno)(const ogg_page *og){
  return((int)((ogg_uint32_t)og->header[14]) |
              ((ogg_uint32_t)og->header[15]<<8) |
              ((ogg_uint32_t)og->header[16]<<16) |
              ((ogg_uint32_t)og->header[17]<<24));
}

OGG_FRAME_PAGE_SCOPE long OGG_FRAME_PAGE(pageno)(const ogg_page *og){
  return((long)((ogg_uint32_t)og->header[18]) |
               ((ogg_uint32_t)og->header[19]<<8) |
               ((ogg_uint32_t)og->header[20]<<16) |
               ((ogg_uint32_t)og->header[21]<<24));
}



/* returns the number of packets that are completed on this page (if
   the leading packet is begun on a previous page, but ends on this
   page, it's counted */

/* NOTE:
   If a page consists of a packet begun on a previous page, and a new
   packet begun (but not completed) on this page, the return will be:
     ogg_page_packets(page)   ==1,
     ogg_page_continued(page) !=0

   If a page happens to be a single packet that was begun on a
   previous page, and spans to the next page (in the case of a three or
   more page packet), the return will be:
     ogg_page_packets(page)   ==0,
     ogg_page_continued(page) !=0
*/

OGG_FRAME_PAGE_SCOPE int OGG_FRAME_PAGE(packets)(const ogg_page *og){
  int i,n=og->header[26],count=0;
  for(i=0;i<n;i++)
    if(og->header[27+i]<255)count++;
  return(count);
}

OGG_FRAME_PAGE_SCOPE void OGG_FRAME_PAGE(checksum_set)(ogg_page *og){
  if(og){
    ogg_uint32_t crc_reg=0;

    /* safety; needed for API behavior, but not framing code */
    og->header[22]=0;
    og->header[23]=0;
    og->header[24]=0;
    og->header[25]=0;

#ifdef EDUKE_SHARED_OGG_CRC
    crc_reg=AndroidOgg_page_crc(og->header,og->header_len,og->body,og->body_len);
#else
    crc_reg=_os_update_crc(crc_reg,og->header,og->header_len);
    crc_reg=_os_update_crc(crc_reg,og->body,og->body_len);
#endif

    og->header[22]=(unsigned char)(crc_reg&0xff);
    og->header[23]=(unsigned char)((crc_reg>>8)&0xff);
    og->header[24]=(unsigned char)((crc_reg>>16)&0xff);
    og->header[25]=(unsigned char)((crc_reg>>24)&0xff);
  }
}
