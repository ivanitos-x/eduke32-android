// Static codebook packet codec from minivorbis.h (Xiph.Org BSD license).
/* packs the given codebook into the bitstream **************************/

VSB_PACK {
  long i,j;
  int ordered=0;

  /* first the basic parameters */
  VSB_WRITE(opb,0x564342,24);
  VSB_WRITE(opb,c->dim,16);
  VSB_WRITE(opb,c->entries,24);

  /* pack the codewords.  There are two packings; length ordered and
     length random.  Decide between the two now. */

  for(i=1;i<c->entries;i++)
    if(c->lengthlist[i-1]==0 || c->lengthlist[i]<c->lengthlist[i-1])break;
  if(i==c->entries)ordered=1;

  if(ordered){
    /* length ordered.  We only need to say how many codewords of
       each length.  The actual codewords are generated
       deterministically */

    long count=0;
    VSB_WRITE(opb,1,1);  /* ordered */
    VSB_WRITE(opb,c->lengthlist[0]-1,5); /* 1 to 32 */

    for(i=1;i<c->entries;i++){
      char leng=c->lengthlist[i];
      char last=c->lengthlist[i-1];
      if(leng>last){
        for(j=last;j<leng;j++){
          VSB_WRITE(opb,i-count,VSB_ILOG(c->entries-count));
          count=i;
        }
      }
    }
    VSB_WRITE(opb,i-count,VSB_ILOG(c->entries-count));

  }else{
    /* length random.  Again, we don't code the codeword itself, just
       the length.  This time, though, we have to encode each length */
    VSB_WRITE(opb,0,1);   /* unordered */

    /* algortihmic mapping has use for 'unused entries', which we tag
       here.  The algorithmic mapping happens as usual, but the unused
       entry has no codeword. */
    for(i=0;i<c->entries;i++)
      if(c->lengthlist[i]==0)break;

    if(i==c->entries){
      VSB_WRITE(opb,0,1); /* no unused entries */
      for(i=0;i<c->entries;i++)
        VSB_WRITE(opb,c->lengthlist[i]-1,5);
    }else{
      VSB_WRITE(opb,1,1); /* we have unused entries; thus we tag */
      for(i=0;i<c->entries;i++){
        if(c->lengthlist[i]==0){
          VSB_WRITE(opb,0,1);
        }else{
          VSB_WRITE(opb,1,1);
          VSB_WRITE(opb,c->lengthlist[i]-1,5);
        }
      }
    }
  }

  /* is the entry number the desired return value, or do we have a
     mapping? If we have a mapping, what type? */
  VSB_WRITE(opb,c->maptype,4);
  switch(c->maptype){
  case 0:
    /* no mapping */
    break;
  case 1:case 2:
    /* implicitly populated value mapping */
    /* explicitly populated value mapping */

    if(!c->quantlist){
      /* no quantlist?  error */
      return(-1);
    }

    /* values that define the dequantization */
    VSB_WRITE(opb,c->q_min,32);
    VSB_WRITE(opb,c->q_delta,32);
    VSB_WRITE(opb,c->q_quant-1,4);
    VSB_WRITE(opb,c->q_sequencep,1);

    {
      int quantvals;
      switch(c->maptype){
      case 1:
        /* a single column of (c->entries/c->dim) quantized values for
           building a full value list algorithmically (square lattice) */
        quantvals=VSB_QUANTVALS(c);
        break;
      case 2:
        /* every value (c->entries*c->dim total) specified explicitly */
        quantvals=c->entries*c->dim;
        break;
      default: /* NOT_REACHABLE */
        quantvals=-1;
      }

      /* quantized values */
      for(i=0;i<quantvals;i++)
        VSB_WRITE(opb,labs(c->quantlist[i]),c->q_quant);

    }
    break;
  default:
    /* error case; we don't have any other map types now */
    return(-1);
  }

  return(0);
}

/* unpacks a codebook from the packet buffer into the codebook struct,
   readies the codebook auxiliary structures for decode *************/
VSB_UNPACK {
  long i,j;
  static_codebook *s=(static_codebook *)VSB_CALLOC(1,sizeof(*s));
  s->allocedp=1;

  /* make sure alignment is correct */
  if(VSB_READ(opb,24)!=0x564342)goto _eofout;

  /* first the basic parameters */
  s->dim=VSB_READ(opb,16);
  s->entries=VSB_READ(opb,24);
  if(s->entries==-1)goto _eofout;

  if(VSB_ILOG(s->dim)+VSB_ILOG(s->entries)>24)goto _eofout;

  /* codeword ordering.... length ordered or unordered? */
  switch((int)VSB_READ(opb,1)){
  case 0:{
    long unused;
    /* allocated but unused entries? */
    unused=VSB_READ(opb,1);
    if((s->entries*(unused?1:5)+7)>>3>opb->storage-VSB_BYTES(opb))
      goto _eofout;
    /* unordered */
    s->lengthlist=(char *)VSB_MALLOC(sizeof(*s->lengthlist)*s->entries);

    /* allocated but unused entries? */
    if(unused){
      /* yes, unused entries */

      for(i=0;i<s->entries;i++){
        if(VSB_READ(opb,1)){
          long num=VSB_READ(opb,5);
          if(num==-1)goto _eofout;
          s->lengthlist[i]=num+1;
        }else
          s->lengthlist[i]=0;
      }
    }else{
      /* all entries used; no tagging */
      for(i=0;i<s->entries;i++){
        long num=VSB_READ(opb,5);
        if(num==-1)goto _eofout;
        s->lengthlist[i]=num+1;
      }
    }

    break;
  }
  case 1:
    /* ordered */
    {
      long length=VSB_READ(opb,5)+1;
      if(length==0)goto _eofout;
      s->lengthlist=(char *)VSB_MALLOC(sizeof(*s->lengthlist)*s->entries);

      for(i=0;i<s->entries;){
        long num=VSB_READ(opb,VSB_ILOG(s->entries-i));
        if(num==-1)goto _eofout;
        if(length>32 || num>s->entries-i ||
           (num>0 && (num-1)>>(length-1)>1)){
          goto _errout;
        }
        if(length>32)goto _errout;
        for(j=0;j<num;j++,i++)
          s->lengthlist[i]=length;
        length++;
      }
    }
    break;
  default:
    /* EOF */
    goto _eofout;
  }

  /* Do we have a mapping to unpack? */
  switch((s->maptype=VSB_READ(opb,4))){
  case 0:
    /* no mapping */
    break;
  case 1: case 2:
    /* implicitly populated value mapping */
    /* explicitly populated value mapping */

    s->q_min=VSB_READ(opb,32);
    s->q_delta=VSB_READ(opb,32);
    s->q_quant=VSB_READ(opb,4)+1;
    s->q_sequencep=VSB_READ(opb,1);
    if(s->q_sequencep==-1)goto _eofout;

    {
      int quantvals=0;
      switch(s->maptype){
      case 1:
        quantvals=(s->dim==0?0:VSB_QUANTVALS(s));
        break;
      case 2:
        quantvals=s->entries*s->dim;
        break;
      }

      /* quantized values */
      if(((quantvals*s->q_quant+7)>>3)>opb->storage-VSB_BYTES(opb))
        goto _eofout;
      s->quantlist=(long *)VSB_MALLOC(sizeof(*s->quantlist)*quantvals);
      for(i=0;i<quantvals;i++)
        s->quantlist[i]=VSB_READ(opb,s->q_quant);

      if(quantvals&&s->quantlist[quantvals-1]==-1)goto _eofout;
    }
    break;
  default:
    goto _errout;
  }

  /* all set */
  return(s);

 _errout:
 _eofout:
  VSB_DESTROY(s);
  return(NULL);
}


#undef VSB_PACK
#undef VSB_UNPACK
#undef VSB_WRITE
#undef VSB_READ
#undef VSB_BYTES
#undef VSB_ILOG
#undef VSB_QUANTVALS
#undef VSB_MALLOC
#undef VSB_CALLOC
#undef VSB_DESTROY
