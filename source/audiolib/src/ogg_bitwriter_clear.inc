// Ogg bitpacking from minivorbis.h (Xiph.Org BSD license).

static void oggBitWriterClear(oggpack_buffer *b OGG_WRITE_ALLOC_PARAM){
  if(b->buffer)_ogg_free(b->buffer);
  memset(b,0,sizeof(*b));
}
