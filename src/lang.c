/*
 * lang.c - Traducción español -> inglés mediante una tabla.
 */
#include <windows.h>
#include <string.h>
#include <wchar.h>

#include "lang.h"

static const struct { const char *es, *en; } NARROW[] = {
#define S(es, en) { es, en },
#include "strings.inc"
#undef S
};
static const struct { const wchar_t *es, *en; } WIDE[] = {
#define S(es, en) { L"" es, L"" en },
#include "strings.inc"
#undef S
};

bool lang_spanish(void) {
    static int cached = -1;
    if (cached < 0) {
        wchar_t v[8];
        DWORD n = GetEnvironmentVariableW(L"FTOOL_LANG", v, 8);
        cached = (n > 0 && n < 8) ? _wcsnicmp(v, L"es", 2) == 0
                                  : PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH;
    }
    return cached != 0;
}

const char* tr(const char* es) {
    if (!es || lang_spanish()) return es;
    for (size_t i = 0; i < sizeof(NARROW) / sizeof(NARROW[0]); i++)
        if (strcmp(NARROW[i].es, es) == 0) return NARROW[i].en;
    return es;
}

const wchar_t* wtr(const wchar_t* es) {
    if (!es || lang_spanish()) return es;
    for (size_t i = 0; i < sizeof(WIDE) / sizeof(WIDE[0]); i++)
        if (wcscmp(WIDE[i].es, es) == 0) return WIDE[i].en;
    return es;
}
