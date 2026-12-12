#pragma once

// ============================================================================
//  Archive API — .love file archive loading
// ============================================================================

bool archive_open(const char *filename);
void archive_close();
uint8_t *archive_load_file_entry(const char *filename, size_t *file_size);
size_t archive_get_file_entry_size(const char *filename);

// ─── Archive streaming API (for OGG audio streaming) ───
typedef struct ArchiveStream ArchiveStream;

ArchiveStream *archive_open_stream(const char *path);
int archive_stream_read(ArchiveStream *s, void *buf, int count);
int archive_stream_seek(ArchiveStream *s, int64_t offset, int whence);
void archive_stream_close(ArchiveStream *s);
int64_t archive_stream_tell(ArchiveStream *s);
