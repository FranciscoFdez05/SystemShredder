/*
 * gui_hash.c - Ventana de cálculo y verificación de hashes.
 *
 * El cálculo se hace en un hilo aparte que solo se comunica con la ventana
 * mediante PostMessage; cerrar la ventana lo cancela y espera a que termine.
 */
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "gui.h"
#include "hash.h"
#include "lang.h"
#include "resource.h"
#include "ui.h"
#include "util.h"
#include "verify.h"

#define WM_APP_PROGRESS (WM_APP + 1)   /* wParam: 0..1000, lParam: MB/s */
#define WM_APP_DONE     (WM_APP + 2)   /* wParam: código FT_* */

typedef struct {
    const wchar_t* path;
    bool           verify;
    HWND           hwnd;
    HANDLE         thread;
    volatile LONG  cancel;
    bool           ready;
    int            rc;
    COLORREF       color;      /* del veredicto */
    HashResult     result;
} HashWnd;

static bool on_progress(void* ctx, double frac, double mbps) {
    HashWnd* w = (HashWnd*)ctx;
    PostMessageW(w->hwnd, WM_APP_PROGRESS, (WPARAM)(frac * 1000.0), (LPARAM)mbps);
    return !w->cancel;
}

static DWORD WINAPI hash_thread(LPVOID param) {
    HashWnd* w = (HashWnd*)param;
    int rc = hash_compute(w->path, HASH_ALL, &w->result, on_progress, w);
    PostMessageW(w->hwnd, WM_APP_DONE, (WPARAM)rc, 0);
    return 0;
}

/* Pega en el campo esperado si el portapapeles contiene un hash. */
static bool paste_digest(HWND hwnd) {
    if (!OpenClipboard(hwnd)) return false;
    bool ok = false;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const wchar_t* text = h ? (const wchar_t*)GlobalLock(h) : NULL;
    if (text) {
        char hex[HASH_HEX_MAX];
        wchar_t whex[HASH_HEX_MAX];
        HashAlgo algo;
        ok = hash_parse_digest(text, hex, &algo);
        GlobalUnlock(h);
        if (ok) {
            wfmt(whex, HASH_HEX_MAX, L"%hs", hex);
            SetDlgItemTextW(hwnd, IDC_EXPECTED, whex);
        }
    }
    CloseClipboard();
    return ok;
}

static void set_verdict(HashWnd* w, COLORREF color, const wchar_t* text) {
    w->color = color;
    SetDlgItemTextW(w->hwnd, IDC_VERDICT, wtr(text));
    InvalidateRect(GetDlgItem(w->hwnd, IDC_VERDICT), NULL, TRUE);
}

static void update_verdict(HashWnd* w) {
    wchar_t text[512], msg[128];
    char hex[HASH_HEX_MAX];
    HashAlgo algo;
    GetDlgItemTextW(w->hwnd, IDC_EXPECTED, text, 512);

    if (!text[0]) {
        set_verdict(w, GetSysColor(COLOR_GRAYTEXT), L"Pegue el hash publicado por el autor para comprobar el archivo.");
    } else if (!hash_parse_digest(text, hex, &algo)) {
        set_verdict(w, RGB(156, 87, 0), L"No parece un hash válido (longitud o caracteres incorrectos).");
    } else if (!w->ready) {
        set_verdict(w, GetSysColor(COLOR_GRAYTEXT),
                    w->rc == FT_OK ? L"Se comprobará al terminar el cálculo..." : L"");
    } else if (strcmp(hex, w->result.hex[algo]) == 0) {
        wfmt(msg, 128, L"✔  Coincide (%hs): el archivo es íntegro.", hash_algo_display(algo));
        set_verdict(w, RGB(16, 124, 16), msg);
    } else {
        wfmt(msg, 128, L"✖  NO coincide (%hs): el archivo es distinto o está dañado.", hash_algo_display(algo));
        set_verdict(w, RGB(196, 43, 28), msg);
    }
}

static void save_sidecar(HashWnd* w) {
    wchar_t file[FT_PATH_MAX];
    wfmt(file, FT_PATH_MAX, L"%s.sha256", w->path);
    if (GetFileAttributesW(file) != INVALID_FILE_ATTRIBUTES &&
        MessageBoxW(w->hwnd, wtr(L"Ya existe un archivo .sha256. ¿Desea reemplazarlo?"), L"SystemShredder",
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
        return;
    FILE* f = _wfopen(file, L"wb");
    bool ok = false;
    if (f) {
        ok = fprintf(f, "%s *%s\n", w->result.hex[HASH_SHA256], u8(path_base(w->path))) > 0;
        ok = fclose(f) == 0 && ok;
    }
    wchar_t msg[MAX_PATH + 64];
    wfmt(msg, MAX_PATH + 64, ok ? L"Guardado: %s" : L"No se pudo guardar: %s", path_base(file));
    SetDlgItemTextW(w->hwnd, IDC_STATUS, msg);
}

static void on_done(HashWnd* w, int rc) {
    w->rc = rc;
    w->ready = (rc == FT_OK);
    ShowWindow(GetDlgItem(w->hwnd, IDC_PROGRESS), SW_HIDE);
    if (!w->ready) {
        SetDlgItemTextW(w->hwnd, IDC_STATUS,
            wtr(rc == FT_ERR_DENIED   ? L"Acceso denegado, o el archivo está en uso." :
            rc == FT_ERR_NOTFOUND ? L"No se encontró el archivo."
                                  : L"No se pudo leer el archivo por completo."));
        update_verdict(w);
        return;
    }
    for (int a = 0; a < HASH_COUNT; a++) {
        wchar_t whex[HASH_HEX_MAX];
        wfmt(whex, HASH_HEX_MAX, L"%hs", w->result.hex[a]);
        SetDlgItemTextW(w->hwnd, IDC_HEX_BASE + a, whex);
        EnableWindow(GetDlgItem(w->hwnd, IDC_COPY_BASE + a), TRUE);
    }
    EnableWindow(GetDlgItem(w->hwnd, IDC_SAVE), TRUE);
    EnableWindow(GetDlgItem(w->hwnd, IDC_VIRUSTOTAL), TRUE);

    char sz[32];
    wchar_t st[96];
    ui_human_size(w->result.size, sz, sizeof sz);
    wfmt(st, 96, L"%hs en %.2f s", sz, w->result.secs);
    SetDlgItemTextW(w->hwnd, IDC_STATUS, st);
    update_verdict(w);
}

static INT_PTR CALLBACK hash_dlg(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    HashWnd* w = (HashWnd*)GetWindowLongPtrW(hwnd, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG: {
        w = (HashWnd*)lParam;
        w->hwnd = hwnd;
        gui_translate_dialog(hwnd);
        SetWindowLongPtrW(hwnd, DWLP_USER, (LONG_PTR)w);
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)LoadIconW(NULL, (LPCWSTR)IDI_SHIELD));

        wchar_t title[MAX_PATH + 32];
        wfmt(title, MAX_PATH + 32, L"%s - SystemShredder", path_base(w->path));
        SetWindowTextW(hwnd, title);
        SetDlgItemTextW(hwnd, IDC_FILE, w->path);
        SetDlgItemTextW(hwnd, IDC_STATUS, wtr(L"Calculando..."));
        SendDlgItemMessageW(hwnd, IDC_PROGRESS, PBM_SETRANGE32, 0, 1000);
        SendDlgItemMessageW(hwnd, IDC_EXPECTED, EM_SETLIMITTEXT, 500, 0);

        char hex[HASH_HEX_MAX];
        HashAlgo algo;
        wchar_t sidecar[FT_PATH_MAX];
        if (w->verify && !paste_digest(hwnd) &&
            verify_find_sidecar(w->path, hex, &algo, sidecar, FT_PATH_MAX)) {
            wchar_t whex[HASH_HEX_MAX], cap[MAX_PATH + 32];
            wfmt(whex, HASH_HEX_MAX, L"%hs", hex);
            wfmt(cap, MAX_PATH + 32, L"Hash esperado, leído de %s:", path_base(sidecar));
            SetDlgItemTextW(hwnd, IDC_EXPECTED, whex);
            SetDlgItemTextW(hwnd, IDC_CAPTION, cap);
        }
        update_verdict(w);

        w->thread = CreateThread(NULL, 0, hash_thread, w, 0, NULL);
        if (!w->thread) on_done(w, FT_ERR_INTERNAL);
        SetFocus(GetDlgItem(hwnd, w->verify ? IDC_EXPECTED : IDCANCEL));
        return FALSE;
    }
    case WM_APP_PROGRESS: {
        wchar_t st[64];
        SendDlgItemMessageW(hwnd, IDC_PROGRESS, PBM_SETPOS, wParam, 0);
        wfmt(st, 64, L"Calculando... %d %%  (%d MB/s)", (int)(wParam / 10), (int)lParam);
        SetDlgItemTextW(hwnd, IDC_STATUS, st);
        return TRUE;
    }
    case WM_APP_DONE:
        on_done(w, (int)wParam);
        return TRUE;

    case WM_CTLCOLORSTATIC:
        if (w && (HWND)lParam == GetDlgItem(hwnd, IDC_VERDICT)) {
            SetTextColor((HDC)wParam, w->color);
            SetBkMode((HDC)wParam, TRANSPARENT);
            return (INT_PTR)GetSysColorBrush(COLOR_3DFACE);
        }
        return FALSE;

    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDC_EXPECTED && HIWORD(wParam) == EN_CHANGE) {
            if (w) update_verdict(w);
        } else if (id == IDC_PASTE) {
            if (!paste_digest(hwnd))
                set_verdict(w, RGB(156, 87, 0), L"El portapapeles no contiene un hash.");
        } else if (id == IDC_SAVE) {
            save_sidecar(w);
        } else if (id == IDC_VIRUSTOTAL) {
            /* Solo se consulta el hash; el archivo nunca se envía. */
            wchar_t url[160];
            wfmt(url, 160, L"https://www.virustotal.com/gui/file/%hs", w->result.hex[HASH_SHA256]);
            ShellExecuteW(hwnd, L"open", url, NULL, NULL, SW_SHOWNORMAL);
        } else if (id >= IDC_COPY_BASE && id < IDC_COPY_BASE + HASH_COUNT) {
            wchar_t whex[HASH_HEX_MAX];
            GetDlgItemTextW(hwnd, IDC_HEX_BASE + (id - IDC_COPY_BASE), whex, HASH_HEX_MAX);
            gui_copy_text(hwnd, whex);
            SetDlgItemTextW(hwnd, IDC_STATUS, wtr(L"Copiado al portapapeles."));
        } else if (id == IDCANCEL) {
            if (w->thread) {
                InterlockedExchange(&w->cancel, 1);
                WaitForSingleObject(w->thread, INFINITE);
                CloseHandle(w->thread);
                w->thread = NULL;
            }
            EndDialog(hwnd, w->ready ? FT_OK : w->rc != FT_OK ? w->rc : FT_ERR_ABORTED);
        }
        return TRUE;
    }
    }
    return FALSE;
}

int gui_hash_window(const wchar_t* path, bool verify) {
    static HashWnd w;
    w.path = path;
    w.verify = verify;
    INT_PTR rc = DialogBoxParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDD_HASH),
                                 NULL, hash_dlg, (LPARAM)&w);
    return rc < 0 ? FT_ERR_INTERNAL : (int)rc;
}
