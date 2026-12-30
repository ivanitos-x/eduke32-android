// Codebook preparation from minivorbis.h (Xiph.Org BSD license).

static int vorbisMakeWords(const char *l,long n,long sparsecount,ogg_uint32_t *r){
  long i,j,count=0;
  ogg_uint32_t marker[33];
  memset(marker,0,sizeof(marker));

  for(i=0;i<n;i++){
    long length=l[i];
    if(length>0){
      ogg_uint32_t entry=marker[length];

      /* when we claim a node for an entry, we also claim the nodes
         below it (pruning off the imagined tree that may have dangled
         from it) as well as blocking the use of any nodes directly
         above for leaves */

      /* update ourself */
      if(length<32 && (entry>>length)){
        /* error condition; the lengths must specify an overpopulated tree */
        return(-1);
      }
      r[count++]=entry;

      /* Look to see if the next shorter marker points to the node
         above. if so, update it and repeat.  */
      {
        for(j=length;j>0;j--){

          if(marker[j]&1){
            /* have to jump branches */
            if(j==1)
              marker[1]++;
            else
              marker[j]=marker[j-1]<<1;
            break; /* invariant says next upper marker would already
                      have been moved if it was on the same path */
          }
          marker[j]++;
        }
      }

      /* prune the tree; the implicit invariant says all the longer
         markers were dangling from our just-taken node.  Dangle them
         from our *new* node. */
      for(j=length+1;j<33;j++)
        if((marker[j]>>1) == entry){
          entry=marker[j];
          marker[j]=marker[j-1]<<1;
        }else
          break;
    }else
      if(sparsecount==0)count++;
  }

  /* any underpopulated tree must be rejected. */
  /* Single-entry codebooks are a retconned extension to the spec.
     They have a single codeword '0' of length 1 that results in an
     underpopulated tree.  Shield that case from the underformed tree check. */
  if(!(count==1 && marker[2]==2)){
    for(i=1;i<33;i++)
      if(marker[i] & (0xffffffffUL>>(32-i))){
        return(-1);
      }
  }

  /* bitreverse the words because our bitwise packer/unpacker is LSb
     endian */
  for(i=0,count=0;i<n;i++){
    ogg_uint32_t temp=0;
    for(j=0;j<l[i];j++){
      temp<<=1;
      temp|=(r[count]>>j)&1;
    }

    if(sparsecount){
      if(l[i])
        r[count++]=temp;
    }else
      r[count++]=temp;
  }

  return(0);
}

static void vorbisExpandBook(const static_codebook *b,int quantvals,float mindel,float delta,
                             const int *sparsemap,float *r){
  long j,k,count=0;
  /* maptype 1 and 2 both use a quantized value vector, but
     different sizes */
  switch(b->maptype){
  case 1:
    /* most of the time, entries%dimensions == 0, but we need to be
       well defined.  We define that the possible vales at each
       scalar is values == entries/dim.  If entries%dim != 0, we'll
       have 'too few' values (values*dim<entries), which means that
       we'll have 'left over' entries; left over entries use zeroed
       values (and are wasted).  So don't generate codebooks like
       that */
    for(j=0;j<b->entries;j++){
      if((sparsemap && b->lengthlist[j]) || !sparsemap){
        float last=0.f;
        int indexdiv=1;
        for(k=0;k<b->dim;k++){
          int index= (j/indexdiv)%quantvals;
          float val=b->quantlist[index];
          val=fabs(val)*delta+mindel+last;
          if(b->q_sequencep)last=val;
          if(sparsemap)
            r[sparsemap[count]*b->dim+k]=val;
          else
            r[count*b->dim+k]=val;
          indexdiv*=quantvals;
        }
        count++;
      }

    }
    break;
  case 2:
    for(j=0;j<b->entries;j++){
      if((sparsemap && b->lengthlist[j]) || !sparsemap){
        float last=0.f;

        for(k=0;k<b->dim;k++){
          float val=b->quantlist[j*b->dim+k];
          val=fabs(val)*delta+mindel+last;
          if(b->q_sequencep)last=val;
          if(sparsemap)
            r[sparsemap[count]*b->dim+k]=val;
          else
            r[count*b->dim+k]=val;
        }
        count++;
      }
    }
    break;
  }
}

static void vorbisFillDecodeTable(codebook *c,int n,int tabn){
  int i,j;
  for(i=0;i<n;i++){
    if(c->dec_codelengths[i]<=c->dec_firsttablen){
      ogg_uint32_t orig=bitreverse(c->codelist[i]);
      for(j=0;j<(1<<(c->dec_firsttablen-c->dec_codelengths[i]));j++)
        c->dec_firsttable[orig|(j<<c->dec_codelengths[i])]=i+1;
    }
  }

  /* now fill in 'unused' entries in the firsttable with hi/lo search
     hints for the non-direct-hits */
  {
    ogg_uint32_t mask=0xfffffffeUL<<(31-c->dec_firsttablen);
    long lo=0,hi=0;

    for(i=0;i<tabn;i++){
      ogg_uint32_t word=i<<(32-c->dec_firsttablen);
      if(c->dec_firsttable[bitreverse(word)]==0){
        while((lo+1)<n && c->codelist[lo+1]<=word)lo++;
        while(    hi<n && word>=(c->codelist[hi]&mask))hi++;

        /* we only actually have 15 bits per hint to play with here.
           In order to overflow gracefully (nothing breaks, efficiency
           just drops), encode as the difference from the extremes. */
        {
          unsigned long loval=lo;
          unsigned long hival=n-hi;

          if(loval>0x7fff)loval=0x7fff;
          if(hival>0x7fff)hival=0x7fff;
          c->dec_firsttable[bitreverse(word)]=
            0x80000000UL | (loval<<15) | hival;
        }
      }
    }
  }
}
// Cold decode setup; all arrays are allocated by and remain owned by the caller.
static int vorbisSort32a(const void *a,const void *b){
  return ( **(ogg_uint32_t * const *)a>**(ogg_uint32_t * const *)b)-
    ( **(ogg_uint32_t * const *)a<**(ogg_uint32_t * const *)b);
}

static void vorbisSortDecodeWords(ogg_uint32_t *codes, ogg_uint32_t **codep, int n){
  for(int i=0;i<n;i++){
    codes[i]=bitreverse(codes[i]);
    codep[i]=codes+i;
  }
  qsort(codep,n,sizeof(*codep),vorbisSort32a);
}

static void vorbisBuildDecodeOrder(ogg_uint32_t *codes, ogg_uint32_t **codep, int n,
                                    int *sortindex, ogg_uint32_t *codelist){
  for(int i=0;i<n;i++){
    int position=codep[i]-codes;
    sortindex[position]=i;
  }
  for(int i=0;i<n;i++)
    codelist[sortindex[i]]=codes[i];
}

static int vorbisBuildDecodeIndex(const static_codebook *s,const int *sortindex,int *dec_index){
  int n=0;
  for(int i=0;i<s->entries;i++)
    if(s->lengthlist[i]>0)
      dec_index[sortindex[n++]]=i;
  return n;
}

static int vorbisBuildDecodeLengths(const static_codebook *s,const int *sortindex,
                                     char *dec_codelengths,int *dec_maxlength){
  int n=0;
  *dec_maxlength=0;
  for(int i=0;i<s->entries;i++)
    if(s->lengthlist[i]>0){
      dec_codelengths[sortindex[n++]]=s->lengthlist[i];
      if(s->lengthlist[i]>*dec_maxlength)
        *dec_maxlength=s->lengthlist[i];
    }
  return n;
}
