// Ogg bitpacking from minivorbis.h (Xiph.Org BSD license).

OGG_WRITE_API_ALLOC(void,oggpack_write,(oggpack_buffer *b,unsigned long value,int bits),(b,value,bits))
OGG_WRITE_API_ALLOC(void,oggpack_writecopy,(oggpack_buffer *b,void *source,long bits),(b,source,bits))
OGG_WRITE_API_ALLOC(void,oggpackB_write,(oggpack_buffer *b,unsigned long value,int bits),(b,value,bits))
OGG_WRITE_API_ALLOC(void,oggpackB_writecopy,(oggpack_buffer *b,void *source,long bits),(b,source,bits))
