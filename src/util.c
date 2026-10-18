/*
 * util.c - Implementacion de las utilidades de conversion.
 */
#include <windows.h>

#include "util.h"

#define U8_NBUF  4
#define U8_BUFSZ 1024

const char* u8(const wchar_t* w) {
    static char bufs[U8_NBUF][U8_BUFSZ];
    static int idx = 0;

    char* out = bufs[idx];
    idx = (idx + 1) % U8_NBUF;

    if (!w) { out[0] = '\0'; return out; }

    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, out, U8_BUFSZ, NULL, NULL);
    if (n <= 0) out[0] = '\0';
    return out;
}
