// Comment management and header parsing adapted from minivorbis.h (Xiph.Org BSD license).
// Same bodies for local codec builds and Android shared-core builds.
static int _v_toupper(int c) {
  return (c >= 'a' && c <= 'z') ? (c & ~('a' - 'A')) : c;
}

void VC_FN(vorbis_comment_add)(vorbis_comment *vc,const char *comment VC_PARAMS){
  vc->user_comments=(char **)VC_REALLOC(vc->user_comments,
                            (vc->comments+2)*sizeof(*vc->user_comments));
  vc->comment_lengths=(int *)VC_REALLOC(vc->comment_lengths,
                                  (vc->comments+2)*sizeof(*vc->comment_lengths));
  vc->comment_lengths[vc->comments]=strlen(comment);
  vc->user_comments[vc->comments]=(char *)VC_MALLOC(vc->comment_lengths[vc->comments]+1);
  strcpy(vc->user_comments[vc->comments], comment);
  vc->comments++;
  vc->user_comments[vc->comments]=NULL;
}

void VC_FN(vorbis_comment_add_tag)(vorbis_comment *vc, const char *tag, const char *contents VC_PARAMS){
  /* Length for key and value +2 for = and \0 */
  char *comment=(char *)VC_MALLOC(strlen(tag)+strlen(contents)+2);
  strcpy(comment, tag);
  strcat(comment, "=");
  strcat(comment, contents);
  VC_FN(vorbis_comment_add)(vc, comment VC_ARGS);
  VC_FREE(comment);
}

/* This is more or less the same as strncasecmp - but that doesn't exist
 * everywhere, and this is a fairly trivial function, so we include it */
static int tagcompare(const char *s1, const char *s2, int n){
  int c=0;
  while(c < n){
    if(_v_toupper(s1[c]) != _v_toupper(s2[c]))
      return !0;
    c++;
  }
  return 0;
}

char *VC_FN(vorbis_comment_query)(vorbis_comment *vc, const char *tag, int count VC_PARAMS){
  long i;
  int found = 0;
  int taglen = strlen(tag)+1; /* +1 for the = we append */
  char *fulltag = (char *)VC_MALLOC(taglen+1);

  strcpy(fulltag, tag);
  strcat(fulltag, "=");

  for(i=0;i<vc->comments;i++){
    if(!tagcompare(vc->user_comments[i], fulltag, taglen)){
      if(count == found) {
        /* We return a pointer to the data, not a copy */
        VC_FREE(fulltag);
        return vc->user_comments[i] + taglen;
      } else {
        found++;
      }
    }
  }
  VC_FREE(fulltag);
  return NULL; /* didn't find anything */
}

int VC_FN(vorbis_comment_query_count)(vorbis_comment *vc, const char *tag VC_PARAMS){
  int i,count=0;
  int taglen = strlen(tag)+1; /* +1 for the = we append */
  char *fulltag = (char *)VC_MALLOC(taglen+1);
  strcpy(fulltag,tag);
  strcat(fulltag, "=");

  for(i=0;i<vc->comments;i++){
    if(!tagcompare(vc->user_comments[i], fulltag, taglen))
      count++;
  }

  VC_FREE(fulltag);
  return count;
}

void VC_FN(vorbis_comment_clear)(vorbis_comment *vc VC_PARAMS){
  if(vc){
    long i;
    if(vc->user_comments){
      for(i=0;i<vc->comments;i++)
        if(vc->user_comments[i])VC_FREE(vc->user_comments[i]);
      VC_FREE(vc->user_comments);
    }
    if(vc->comment_lengths)VC_FREE(vc->comment_lengths);
    if(vc->vendor)VC_FREE(vc->vendor);
    memset(vc,0,sizeof(*vc));
  }
}

VC_UNPACK_SCOPE int VC_FN(_vorbis_unpack_comment)(vorbis_comment *vc,oggpack_buffer *opb VC_PARAMS){
  int i;
  int vendorlen=VC_READ(opb,32);
  if(vendorlen<0)goto err_out;
  if(vendorlen>opb->storage-8)goto err_out;
  vc->vendor=(char *)VC_CALLOC(vendorlen+1,1);
  VC_READSTRING(opb,vc->vendor,vendorlen);
  i=VC_READ(opb,32);
  if(i<0)goto err_out;
  if(i>((opb->storage-VC_BYTES(opb))>>2))goto err_out;
  vc->comments=i;
  vc->user_comments=(char **)VC_CALLOC(vc->comments+1,sizeof(*vc->user_comments));
  vc->comment_lengths=(int *)VC_CALLOC(vc->comments+1, sizeof(*vc->comment_lengths));

  for(i=0;i<vc->comments;i++){
    int len=VC_READ(opb,32);
    if(len<0)goto err_out;
    if(len>opb->storage-VC_BYTES(opb))goto err_out;
    vc->comment_lengths[i]=len;
    vc->user_comments[i]=(char *)VC_CALLOC(len+1,1);
    VC_READSTRING(opb,vc->user_comments[i],len);
  }
  if(VC_READ(opb,1)!=1)goto err_out; /* EOP check */

  return(0);
 err_out:
  VC_FN(vorbis_comment_clear)(vc VC_ARGS);
  return(OV_EBADHEADER);
}

