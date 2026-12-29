/*
 * filelist.c - Lista de archivos, con recorrido recursivo de carpetas.
 */
#include <windows.h>
#include <stdlib.h>
#include <wchar.h>

#include "filelist.h"
#include "common.h"
#include "util.h"

void path_join(wchar_t* out, size_t count, const wchar_t* dir, const wchar_t* name) {
    size_t n = wcslen(dir);
    bool sep = n && (dir[n - 1] == L'\\' || dir[n - 1] == L'/');
    wfmt(out, count, L"%s%s%s", dir, sep ? L"" : L"\\", name);
}

static void push(FileList* l, const wchar_t* path, const WIN32_FIND_DATAW* fd) {
    if (l->count == l->cap) {
        size_t cap = l->cap ? l->cap * 2 : 64;
        FileItem* p = (FileItem*)realloc(l->items, cap * sizeof *p);
        if (!p) { l->failed = true; return; }
        l->items = p;
        l->cap = cap;
    }
    FileItem it;
    it.path = _wcsdup(path);
    if (!it.path) { l->failed = true; return; }
    it.attr = fd->dwFileAttributes;
    it.link = (it.attr & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(fd->dwReserved0);
    it.size = it.link ? 0 : ((unsigned long long)fd->nFileSizeHigh << 32) | fd->nFileSizeLow;
    l->bytes += it.size;
    l->items[l->count++] = it;
}

static void walk(FileList* l, const wchar_t* dir) {
    if (wcslen(dir) + MAX_PATH + 2 >= FT_PATH_MAX) { l->failed = true; return; }
    wchar_t* path = (wchar_t*)malloc(FT_PATH_MAX * sizeof(wchar_t));
    if (!path) { l->failed = true; return; }

    WIN32_FIND_DATAW fd;
    path_join(path, FT_PATH_MAX, dir, L"*");
    HANDLE h = FindFirstFileW(path, &fd);
    if (h == INVALID_HANDLE_VALUE) {
        /* La raíz vacía de una unidad no contiene ni "." ni "..". */
        if (GetLastError() != ERROR_FILE_NOT_FOUND) l->failed = true;
        free(path);
        return;
    }
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        path_join(path, FT_PATH_MAX, dir, fd.cFileName);
        bool link = (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
                    IsReparseTagNameSurrogate(fd.dwReserved0);
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) push(l, path, &fd);
        else if (!link) walk(l, path);
    } while (FindNextFileW(h, &fd));
    if (GetLastError() != ERROR_NO_MORE_FILES) l->failed = true;
    FindClose(h);
    free(path);
}

static int by_path(const void* a, const void* b) {
    return _wcsicmp(((const FileItem*)a)->path, ((const FileItem*)b)->path);
}

int filelist_add(FileList* l, const wchar_t* path) {
    DWORD attr = GetFileAttributesW(path);
    if (attr == INVALID_FILE_ATTRIBUTES) return ft_from_win32(GetLastError());
    if (attr & FILE_ATTRIBUTE_DIRECTORY) {
        size_t first = l->count;
        walk(l, path);
        if (l->count > first) qsort(l->items + first, l->count - first, sizeof(FileItem), by_path);
        return FT_OK;
    }
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(path, &fd);
    if (h == INVALID_HANDLE_VALUE) return ft_from_win32(GetLastError());
    FindClose(h);
    push(l, path, &fd);
    return FT_OK;
}

void filelist_free(FileList* l) {
    for (size_t i = 0; i < l->count; i++) free(l->items[i].path);
    free(l->items);
    ZeroMemory(l, sizeof *l);
}
