#pragma once

// ============================================================================
//  INI Parser API — configuration file parsing
// ============================================================================

enum IniTokenType {
    INI_TOKEN_SECTION,
    INI_TOKEN_KEY,
    INI_TOKEN_VALUE,
    INI_TOKEN_COMMENT,
    INI_TOKEN_EOF,
    INI_TOKEN_ERROR
};

bool ini_open(const char *filename);
void ini_close();
enum IniTokenType ini_read_token(char *buffer, int buffer_size);
