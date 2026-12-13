/* vorbis/vorbisfile.h — HOST TEST SHIM (#2063).
 *
 * The host has no libvorbis. src/audio.c includes <vorbis/vorbisfile.h> for the
 * OggVorbis_File type it embeds in struct OggFile and for the ov_callbacks struct
 * it hands to ov_open_callbacks. Without this header the real audio.c cannot be
 * COMPILED on the host at all — which is why it was linked by no test target, and
 * why test_audio.c carries hand-copied duplicates of the callbacks instead of
 * the real ones. A copy agrees with the source by construction: it cannot catch
 * the source changing.
 *
 * This declares just enough for audio.c to compile and link. The ov_ entry
 * points are defined weakly in the suite that uses this shim, so no decoder is
 * needed: the callbacks under test are the real ones in audio.c, called
 * directly with a real malloc'd buffer.
 *
 * The layouts here only have to be self-consistent (audio.c allocates them and
 * passes their addresses to libvorbis on the PSP). They are not a claim about
 * the real libvorbis ABI, and no test inspects a field.
 */
#ifndef VORBISFILE_H_SHIM
#define VORBISFILE_H_SHIM

#include <stddef.h>
#include <stdio.h>

typedef long long ogg_int64_t;

typedef struct {
    void *body_data;
    void *body_storage;
    int *body_decode;
    int *body_length;
} OggVorbis_File;

typedef struct {
    int vorbis_version;
    int channels;
    long rate;
    long bitrate_nominal;
    long bitrate_lower;
    long bitrate_upper;
    long blocksize_0;
    long blocksize_1;
} vorbis_info;

typedef struct {
    char **user_comments;
    int *count;
    char *vendor;
} vorbis_comment;

typedef struct {
    size_t (*read_func)(void *ptr, size_t size, size_t nmemb, void *f);
    int (*seek_func)(void *f, ogg_int64_t off, int whence);
    long (*tell_func)(void *f);
    int (*close_func)(void *f);
} ov_callbacks;

#ifdef __cplusplus
extern "C" {
#endif

int ov_open_callbacks(void *f, OggVorbis_File *vf, char **filename, int flags, ov_callbacks cbs);
int ov_clear(OggVorbis_File *vf);
long ov_read(OggVorbis_File *vf, char *buffer, int length, int *bitstream, int word, int sgned, int *bitstream_index);
vorbis_info *ov_info(OggVorbis_File *vf, int stream);
vorbis_comment *ov_comment(OggVorbis_File *vf, int stream);
long ov_pcm_total(OggVorbis_File *vf, int stream);
int ov_pcm_seek(OggVorbis_File *vf, long sample);

#ifdef __cplusplus
}
#endif

#endif /* VORBISFILE_H_SHIM */
