/*
 * util.c - Implementación de las utilidades comunes.
 */
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>

#include "util.h"
#include "common.h"
#include "lang.h"

#define U8_NBUF  4
#define U8_BUFSZ (FT_PATH_MAX * 3 + 1)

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

void wfmt(wchar_t* out, size_t count, const wchar_t* fmt, ...) {
    if (!count) return;
    va_list ap; va_start(ap, fmt);
    _vsnwprintf(out, count, wtr(fmt), ap);
    va_end(ap);
    out[count - 1] = L'\0';
}

void wappend(wchar_t* out, size_t count, const wchar_t* fmt, ...) {
    size_t used = wcslen(out);
    if (used + 1 >= count) return;
    va_list ap; va_start(ap, fmt);
    _vsnwprintf(out + used, count - used, wtr(fmt), ap);
    va_end(ap);
    out[count - 1] = L'\0';
}

const wchar_t* path_base(const wchar_t* path) {
    const wchar_t* base = path;
    for (const wchar_t* p = path; *p; p++)
        if (*p == L'\\' || *p == L'/') base = p + 1;
    return base;
}

int ft_from_win32(unsigned long err) {
    switch (err) {
        case ERROR_SUCCESS:           return FT_OK;
        case ERROR_FILE_NOT_FOUND:
        case ERROR_PATH_NOT_FOUND:
        case ERROR_INVALID_NAME:
        case ERROR_BAD_NETPATH:
        case ERROR_BAD_NET_NAME:      return FT_ERR_NOTFOUND;
        case ERROR_ACCESS_DENIED:
        case ERROR_SHARING_VIOLATION:
        case ERROR_LOCK_VIOLATION:    return FT_ERR_DENIED;
        default:                      return FT_ERR_INTERNAL;
    }
}
