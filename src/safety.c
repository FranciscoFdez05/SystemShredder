/*
 * safety.c - Implementacion de las comprobaciones de seguridad (Unicode).
 */
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <wctype.h>

#include "safety.h"
#include "util.h"

static void wstr_to_upper(wchar_t* s) {
    for (; *s; s++) *s = (wchar_t)towupper(*s);
}

bool safety_is_protected_path(const wchar_t* path) {
    wchar_t full[MAX_PATH];
    if (GetFullPathNameW(path, MAX_PATH, full, NULL) == 0)
        return true;  /* ante la duda, proteger */

    wstr_to_upper(full);

    /* Raiz de cualquier unidad (p. ej. "C:\"). */
    if (wcslen(full) <= 3 && full[1] == L':')
        return true;

    static const wchar_t* protectedDirs[] = {
        L"C:\\WINDOWS", L"C:\\PROGRAM FILES", L"C:\\PROGRAM FILES (X86)",
        L"C:\\PROGRAMDATA", L"C:\\BOOT", L"C:\\SYSTEM VOLUME INFORMATION"
    };
    for (size_t i = 0; i < sizeof(protectedDirs) / sizeof(protectedDirs[0]); i++) {
        size_t n = wcslen(protectedDirs[i]);
        if (_wcsnicmp(full, protectedDirs[i], n) == 0)
            return true;
    }
    return false;
}

bool safety_confirm(const Options* opt, const char* action, const wchar_t* path) {
    if (opt->assumeYes) return true;
    fprintf(stdout, "\n  >> %s:\n     %s\n  Confirmar? [s/N]: ", action, u8(path));
    fflush(stdout);
    int c = getchar();
    int d; while ((d = getchar()) != '\n' && d != EOF) {}  /* vaciar linea */
    return (c == 's' || c == 'S' || c == 'y' || c == 'Y');
}
