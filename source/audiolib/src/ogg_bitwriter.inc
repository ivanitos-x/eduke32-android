// Ogg bitpacking from minivorbis.h (Xiph.Org BSD license).

/* Takes only up to 32 bits. */
void OGG_WRITE_FUNCTION(oggpack_write)(oggpack_buffer *b,unsigned long value,int bits OGG_WRITE_ALLOC_PARAM){
  if(bits<0 || bits>32) goto err;
  if(b->endbyte>=b->storage-4){
    unsigned char *ret;
    if(!b->ptr)return;
    if(b->storage>LONG_MAX-BUFFER_INCREMENT) goto err;
    ret=(unsigned char *)_ogg_realloc(b->buffer,b->storage+BUFFER_INCREMENT);
    if(!ret) goto err;
    b->buffer=ret;
    b->storage+=BUFFER_INCREMENT;
    b->ptr=b->buffer+b->endbyte;
  }

  value&=mask[bits];
  bits+=b->endbit;

  b->ptr[0]|=value<<b->endbit;

  if(bits>=8){
    b->ptr[1]=(unsigned char)(value>>(8-b->endbit));
    if(bits>=16){
      b->ptr[2]=(unsigned char)(value>>(16-b->endbit));
      if(bits>=24){
        b->ptr[3]=(unsigned char)(value>>(24-b->endbit));
        if(bits>=32){
          if(b->endbit)
            b->ptr[4]=(unsigned char)(value>>(32-b->endbit));
          else
            b->ptr[4]=0;
        }
      }
    }
  }

  b->endbyte+=bits/8;
  b->ptr+=bits/8;
  b->endbit=bits&7;
  return;
 err:
  oggBitWriterClear(b OGG_WRITE_ALLOC_ARG);
}

/* Takes only up to 32 bits. */
void OGG_WRITE_FUNCTION(oggpackB_write)(oggpack_buffer *b,unsigned long value,int bits OGG_WRITE_ALLOC_PARAM){
  if(bits<0 || bits>32) goto err;
  if(b->endbyte>=b->storage-4){
    unsigned char *ret;
    if(!b->ptr)return;
    if(b->storage>LONG_MAX-BUFFER_INCREMENT) goto err;
    ret=(unsigned char *)_ogg_realloc(b->buffer,b->storage+BUFFER_INCREMENT);
    if(!ret) goto err;
    b->buffer=ret;
    b->storage+=BUFFER_INCREMENT;
    b->ptr=b->buffer+b->endbyte;
  }

  value=(value&mask[bits])<<(32-bits);
  bits+=b->endbit;

  b->ptr[0]|=value>>(24+b->endbit);

  if(bits>=8){
    b->ptr[1]=(unsigned char)(value>>(16+b->endbit));
    if(bits>=16){
      b->ptr[2]=(unsigned char)(value>>(8+b->endbit));
      if(bits>=24){
        b->ptr[3]=(unsigned char)(value>>(b->endbit));
        if(bits>=32){
          if(b->endbit)
            b->ptr[4]=(unsigned char)(value<<(8-b->endbit));
          else
            b->ptr[4]=0;
        }
      }
    }
  }

  b->endbyte+=bits/8;
  b->ptr+=bits/8;
  b->endbit=bits&7;
  return;
 err:
  oggBitWriterClear(b OGG_WRITE_ALLOC_ARG);
}

static void oggpack_writecopy_helper(oggpack_buffer *b,
                                     void *source,
                                     long bits,
                                     void (*w)(oggpack_buffer *,
                                               unsigned long,
                                               int OGG_WRITE_ALLOC_TYPE),
                                     int msb OGG_WRITE_ALLOC_PARAM){
  unsigned char *ptr=(unsigned char *)source;

  long bytes=bits/8;
  long pbytes=(b->endbit+bits)/8;
  bits-=bytes*8;

  /* expand storage up-front */
  if(b->endbyte+pbytes>=b->storage){
    unsigned char *ret;
    if(!b->ptr) goto err;
    if(b->storage>b->endbyte+pbytes+BUFFER_INCREMENT) goto err;
    b->storage=b->endbyte+pbytes+BUFFER_INCREMENT;
    ret=(unsigned char *)_ogg_realloc(b->buffer,b->storage);
    if(!ret) goto err;
    b->buffer=ret;
    b->ptr=b->buffer+b->endbyte;
  }

  /* copy whole octets */
  if(b->endbit){
    int i;
    /* unaligned copy.  Do it the hard way. */
    for(i=0;i<bytes;i++)
      w(b,(unsigned long)(ptr[i]),8 OGG_WRITE_ALLOC_ARG);
  }else{
    /* aligned block copy */
    memmove(b->ptr,source,bytes);
    b->ptr+=bytes;
    b->endbyte+=bytes;
    *b->ptr=0;
  }

  /* copy trailing bits */
  if(bits){
    if(msb)
      w(b,(unsigned long)(ptr[bytes]>>(8-bits)),bits OGG_WRITE_ALLOC_ARG);
    else
      w(b,(unsigned long)(ptr[bytes]),bits OGG_WRITE_ALLOC_ARG);
  }
  return;
 err:
  oggBitWriterClear(b OGG_WRITE_ALLOC_ARG);
}

void OGG_WRITE_FUNCTION(oggpack_writecopy)(oggpack_buffer *b,void *source,long bits OGG_WRITE_ALLOC_PARAM){
  oggpack_writecopy_helper(b,source,bits,OGG_WRITE_FUNCTION(oggpack_write),0 OGG_WRITE_ALLOC_ARG);
}

void OGG_WRITE_FUNCTION(oggpackB_writecopy)(oggpack_buffer *b,void *source,long bits OGG_WRITE_ALLOC_PARAM){
  oggpack_writecopy_helper(b,source,bits,OGG_WRITE_FUNCTION(oggpackB_write),1 OGG_WRITE_ALLOC_ARG);
}
