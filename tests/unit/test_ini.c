#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"

int main(void)
{
    const char *fname = "tmp_test.ini";
    FILE *f = fopen(fname, "w");
    assert(f != NULL);
    fprintf(f, "[general]\narchive_file_name=Balatro.exe\nhand_size=4\n");
    fclose(f);

    assert(ini_open(fname));

    char buf[128];
    enum IniTokenType t;

    t = ini_read_token(buf, sizeof(buf));
    assert(t == INI_TOKEN_SECTION);
    assert(strcmp(buf, "general") == 0);

    t = ini_read_token(buf, sizeof(buf));
    assert(t == INI_TOKEN_KEY);
    assert(strcmp(buf, "archive_file_name") == 0);

    t = ini_read_token(buf, sizeof(buf));
    assert(t == INI_TOKEN_VALUE);
    assert(strcmp(buf, "Balatro.exe") == 0);

    t = ini_read_token(buf, sizeof(buf));
    assert(t == INI_TOKEN_KEY);
    assert(strcmp(buf, "hand_size") == 0);

    t = ini_read_token(buf, sizeof(buf));
    assert(t == INI_TOKEN_VALUE);
    assert(strcmp(buf, "4") == 0);

    t = ini_read_token(buf, sizeof(buf));
    assert(t == INI_TOKEN_EOF);

    ini_close();
    remove(fname);

    printf("OK: ini unit tests passed\n");
    return 0;
}
