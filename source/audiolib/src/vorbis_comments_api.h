#pragma once
// Cold comment operations. All memory, cursor reads, and cleanup belong to
// the codec client that owns vorbis_comment and oggpack_buffer.
struct VorbisCommentOps
{
    void *(*allocate)(size_t);
    void *(*resize)(void *,size_t);
    void *(*allocateZero)(size_t,size_t);
    void (*release)(void *);
    long (*read)(oggpack_buffer *,int);
    long (*bytes)(oggpack_buffer *);
    void (*readString)(oggpack_buffer *,char *,int);
};
extern "C" {
void AndroidVorbisComment_vorbis_comment_add(vorbis_comment *,const char *,const VorbisCommentOps *);
void AndroidVorbisComment_vorbis_comment_add_tag(vorbis_comment *,const char *,const char *,const VorbisCommentOps *);
char *AndroidVorbisComment_vorbis_comment_query(vorbis_comment *,const char *,int,const VorbisCommentOps *);
int AndroidVorbisComment_vorbis_comment_query_count(vorbis_comment *,const char *,const VorbisCommentOps *);
void AndroidVorbisComment_vorbis_comment_clear(vorbis_comment *,const VorbisCommentOps *);
int AndroidVorbisComment__vorbis_unpack_comment(vorbis_comment *,oggpack_buffer *,const VorbisCommentOps *);
}
