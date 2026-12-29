/*
 * collect.c - Agrupa la selección múltiple en un solo proceso.
 */
#include <windows.h>
#include <stdlib.h>
#include <wchar.h>

#include "collect.h"
#include "common.h"
#include "util.h"

#define CLASS_NAME L"SystemShredderCollect"
#define QUIET_MS   300     /* espera tras la última ruta recibida */
#define COPY_ID    0x46544F4Cu

bool paths_add(PathList* l, const wchar_t* path) {
    for (size_t i = 0; i < l->n; i++)
        if (_wcsicmp(l->v[i], path) == 0) return true;
    if (l->n == l->cap) {
        size_t cap = l->cap ? l->cap * 2 : 16;
        wchar_t** p = (wchar_t**)realloc(l->v, cap * sizeof *p);
        if (!p) return false;
        l->v = p;
        l->cap = cap;
    }
    if (!(l->v[l->n] = _wcsdup(path))) return false;
    l->n++;
    return true;
}

static LRESULT CALLBACK wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_COPYDATA) {
        const COPYDATASTRUCT* cd = (const COPYDATASTRUCT*)lParam;
        PathList* l = (PathList*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        size_t n = cd->cbData / sizeof(wchar_t);
        const wchar_t* text = (const wchar_t*)cd->lpData;
        if (cd->dwData != COPY_ID || n < 2 || n > FT_PATH_MAX || text[n - 1] != L'\0') return FALSE;
        SetTimer(hwnd, 1, QUIET_MS, NULL);
        return paths_add(l, text);
    }
    if (msg == WM_TIMER) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static bool send_to_leader(const wchar_t* action, const wchar_t* path) {
    COPYDATASTRUCT cd = { COPY_ID, (DWORD)((wcslen(path) + 1) * sizeof(wchar_t)), (PVOID)path };
    for (int i = 0; i < 40; i++) {   /* puede estar aún creando su ventana */
        HWND w = FindWindowExW(HWND_MESSAGE, NULL, CLASS_NAME, action);
        DWORD_PTR ok = 0;
        if (w && SendMessageTimeoutW(w, WM_COPYDATA, 0, (LPARAM)&cd, SMTO_ABORTIFHUNG, 2000, &ok) && ok)
            return true;
        Sleep(25);
    }
    return false;
}

bool collect_paths(const wchar_t* action, PathList* l) {
    wchar_t name[96];
    wfmt(name, 96, L"Local\\SystemShredder-%s", action);
    HANDLE mutex = CreateMutexW(NULL, FALSE, name);
    if (!mutex) return true;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        return !send_to_leader(action, l->v[0]);   /* sin respuesta: seguir solo */
    }

    WNDCLASSW wc; ZeroMemory(&wc, sizeof wc);
    wc.lpfnWndProc = wndproc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = CLASS_NAME;
    RegisterClassW(&wc);
    HWND w = CreateWindowExW(0, CLASS_NAME, action, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, wc.hInstance, NULL);
    if (w) {
        SetWindowLongPtrW(w, GWLP_USERDATA, (LONG_PTR)l);
        SetTimer(w, 1, QUIET_MS, NULL);
        MSG m;
        while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
        DestroyWindow(w);
    }
    CloseHandle(mutex);
    return true;
}
