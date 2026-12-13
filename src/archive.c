#include "global.h"
#include <zip.h>

zip_source_t *g_archive_source = NULL;
zip_t *g_archive_file = NULL;

bool archive_open(const char *filename)
{
    char str[64];
    snprintf(str, sizeof(str), "Opening archive \"%s\"", filename);
    game_draw_loading_text(str, COLOR_WHITE, COLOR_BLACK);

    // ponytail: try multiple paths — the PSP CWD might not match archive location
    // Try original path first, then common PSP memory stick locations.
    const char *fallback_paths[] = {
        filename,
        "ms0:/PSP/game.love",
        "ms0:/game.love",
        "ms0:/PSP/Balatro.exe",
        "ms0:/Balatro.exe",
        "game.love",
        "Balatro.exe",
    };
    int n_paths = sizeof(fallback_paths) / sizeof(fallback_paths[0]);

    const char *opened_path = NULL;
    FILE *fp = NULL;
    for (int i = 0; i < n_paths && !fp; i++)
    {
        fp = fopen(fallback_paths[i], "rb");
        if (fp) opened_path = fallback_paths[i];
    }

    if (!fp)
    {
        snprintf(str, sizeof(str), "Can't open archive (tried %d paths)", n_paths);
        game_draw_loading_text(str, COLOR_TEXT_RED, COLOR_BLACK);
        return false;
    }

    // Look for start of archive in the file
    size_t count = 0;
    uint8_t buffer[4];
    while(true)
    {
        uint8_t c = fgetc(fp);
        if (feof(fp))
        {
            snprintf(str, sizeof(str), "Error finding archive header in file \"%s\"", opened_path);
            fclose(fp);
            return false;
        }

        if (count < 4)
        {
            buffer[count] = c;
        }
        else
        {
            buffer[3] = c;
        }

        if (count >= 3 && buffer[0] == 'P' && buffer[1] == 'K' && buffer[2] == 0x03 && buffer[3] == 0x04)
        {
            count -= 3;
            break;
        }

        count++;

        if (count > 3)
        {
            buffer[0] = buffer[1];
            buffer[1] = buffer[2];
            buffer[2] = buffer[3];
        }
    }
    fclose(fp);

    DEBUG_PRINTF("Archive header found in %s at offset %zu\n", opened_path, count);

    zip_error_t error;
    g_archive_source = zip_source_file_create(opened_path, count, -1, &error);
    g_archive_file = zip_open_from_source(g_archive_source, 0, &error);
    if (!g_archive_file)
    {
        snprintf(str, sizeof(str), "Error opening archive in file \"%s\"", opened_path);
        game_draw_loading_text(str, COLOR_TEXT_RED, COLOR_BLACK);
        return false;
    }

    return true;
}

void archive_close(void) {
    if (g_archive_file)
    {
        zip_close(g_archive_file);
        g_archive_source = NULL;
        g_archive_file = NULL;
    }
}

uint8_t *archive_load_file_entry(const char *filename, size_t *file_size)
{
    if (g_archive_file == NULL) return NULL;

    *file_size = archive_get_file_entry_size(filename);

    if (*file_size == 0) return NULL;

    uint8_t *buffer = (uint8_t *)malloc(*file_size);
    if (!buffer) return NULL;
    // #1350: an entry can pass zip_stat and still fail to open. The streaming API
    // below guards this; this one did not, so a missing entry dereferenced NULL.
    zip_file_t *f = zip_fopen(g_archive_file, filename, 0);
    if (!f) {
        free(buffer);
        return NULL;
    }
    // zip_fread may return short (compressed entries stream in chunks); read
    // to the end rather than trusting a single call.
    size_t total = 0;
    while (total < *file_size) {
        zip_int64_t got = zip_fread(f, buffer + total, *file_size - total);
        if (got <= 0) break;
        total += (size_t)got;
    }
    zip_fclose(f);
    if (total != *file_size) {
        free(buffer);
        return NULL;
    }

    return buffer;
}

size_t archive_get_file_entry_size(const char *filename)
{
    zip_stat_t stat;
    if (g_archive_file == NULL) return 0;
    if (zip_stat(g_archive_file, filename, 0, &stat) != 0) return 0;
    
    return stat.size;
}

// ─── Archive streaming API (for OGG audio streaming) ────────────────────

struct ArchiveStream {
    zip_file_t *zf;
    int64_t pos;
};

ArchiveStream *archive_open_stream(const char *path)
{
    if (!g_archive_file) return NULL;
    ArchiveStream *s = (ArchiveStream *)malloc(sizeof(ArchiveStream));
    if (!s) return NULL;
    s->zf = zip_fopen(g_archive_file, path, 0);
    if (!s->zf) {
        free(s);
        return NULL;
    }
    s->pos = 0;
    return s;
}

int archive_stream_read(ArchiveStream *s, void *buf, int count)
{
    if (!s || !s->zf) return -1;
    zip_int64_t ret = zip_fread(s->zf, buf, (zip_uint64_t)count);
    if (ret > 0) s->pos += ret;
    return (int)ret;
}

int archive_stream_seek(ArchiveStream *s, int64_t offset, int whence)
{
    if (!s || !s->zf) return -1;
    if (zip_fseek(s->zf, offset, whence) != 0) return -1;
    s->pos = zip_ftell(s->zf);
    return 0;
}

void archive_stream_close(ArchiveStream *s)
{
    if (!s) return;
    if (s->zf) zip_fclose(s->zf);
    free(s);
}

int64_t archive_stream_tell(ArchiveStream *s)
{
    if (!s) return -1;
    return s->pos;
}
