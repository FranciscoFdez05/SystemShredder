/*
 * safety.c - Implementación de las comprobaciones de seguridad (Unicode).
 */
#include <windows.h>
#include <stdio.h>
#include <wchar.h>

#include "safety.h"
#include "lang.h"
#include "ui.h"
#include "util.h"

/* True si 'path' es 'dir' o, con 'children', algo contenido en ella. */
static bool is_inside(const wchar_t* path, const wchar_t* dir, bool children) {
    size_t n = wcslen(dir);
    while (n && dir[n - 1] == L'\\') n--;
    if (n == 0 || _wcsnicmp(path, dir, n) != 0) return false;
    if (path[n] == L'\0' || (path[n] == L'\\' && path[n + 1] == L'\0')) return true;
    return children && path[n] == L'\\';
}

/* Ruta real y completa, sin enlaces ni nombres cortos ni prefijo "\\?\". */
static bool real_path(const wchar_t* path, wchar_t* out, size_t count) {
    HANDLE h = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    DWORD n;
    if (h != INVALID_HANDLE_VALUE) {
        n = GetFinalPathNameByHandleW(h, out, (DWORD)count, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
        CloseHandle(h);
    } else {
        n = GetFullPathNameW(path, (DWORD)count, out, NULL);
    }
    if (n == 0 || n >= count) return false;

    if (wcsncmp(out, L"\\\\?\\UNC\\", 8) == 0)
        wmemmove(out + 1, out + 7, wcslen(out + 7) + 1);
    else if (wcsncmp(out, L"\\\\?\\", 4) == 0)
        wmemmove(out, out + 4, wcslen(out + 4) + 1);
    return true;
}

bool safety_is_protected_path(const wchar_t* path) {
    wchar_t full[FT_PATH_MAX];
    if (!real_path(path, full, FT_PATH_MAX)) return true;  /* ante la duda, proteger */

    /* Raíz de cualquier unidad ("C:\"). */
    if (full[0] && full[1] == L':' && wcslen(full) <= 3) return true;

    static const struct { const wchar_t* dir; bool children; } PROT[] = {
        { L"%SystemRoot%", true },
        { L"%ProgramFiles%", true },
        { L"%ProgramFiles(x86)%", true },
        { L"%ProgramW6432%", true },
        { L"%ProgramData%", true },
        { L"%SystemDrive%\\Boot", true },
        { L"%SystemDrive%\\Recovery", true },
        { L"%SystemDrive%\\System Volume Information", true },
        { L"%SystemDrive%\\Users", false },   /* la carpeta en sí, no su contenido */
        { L"%USERPROFILE%", false },
    };
    for (size_t i = 0; i < sizeof(PROT) / sizeof(PROT[0]); i++) {
        wchar_t dir[MAX_PATH];
        DWORD n = ExpandEnvironmentStringsW(PROT[i].dir, dir, MAX_PATH);
        if (n == 0 || n > MAX_PATH || dir[0] == L'%') continue;
        if (is_inside(full, dir, PROT[i].children)) return true;
    }
    return false;
}

bool safety_confirm(const Options* opt, const char* action, const wchar_t* path) {
    if (opt->assumeYes) return true;
    fprintf(stderr, "\n  %s%s%s:\n     %s\n  %s ",
            ui_seq(A_YELLOW), tr(action), ui_seq(A_RESET), u8(path), tr("¿Confirmar? [s/N]:"));
    fflush(stderr);
    int c = getchar();
    for (int d = c; d != '\n' && d != EOF; ) d = getchar();  /* vaciar la línea */
    return (c == 's' || c == 'S' || c == 'y' || c == 'Y');
}
