/*
 * gui_list.c - Ventana de lista: hashes de varios archivos, comprobación de
 *              sumas y duplicados.
 *
 * El hilo de trabajo entrega las filas con SendMessage. Por eso al cerrar no se
 * le espera: se pide la cancelación y la ventana se cierra al recibir DONE.
 */
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include "dupes.h"
#include "gui.h"
#include "hash.h"
#include "lang.h"
#include "resource.h"
#include "ui.h"
#include "util.h"
#include "verify.h"

#define WM_APP_PROGRESS (WM_APP + 1)
#define WM_APP_DONE     (WM_APP + 2)
#define WM_APP_ROW      (WM_APP + 3)

enum { ROW_PLAIN, ROW_GOOD, ROW_BAD, ROW_SHADE };
typedef struct { const wchar_t* col[3]; int kind; } Row;

typedef struct {
    GuiListMode     mode;
    const PathList* paths;
    wchar_t         base[FT_PATH_MAX];   /* carpeta común, terminada en '\' */
    HWND            hwnd, list;
    volatile LONG   cancel;
    bool            running, closing;
    int             rc;
    int             errors;
    ULONGLONG       lastPost;
    wchar_t         summary[256];
} ListWnd;

static const wchar_t* relative(const ListWnd* w, const wchar_t* path) {
    size_t n = wcslen(w->base);
    return _wcsnicmp(path, w->base, n) == 0 ? path + n : path;
}

/* ------------------------------------------------------- hilo de trabajo */

static void add_row(ListWnd* w, const wchar_t* a, const wchar_t* b, const wchar_t* c, int kind) {
    Row r = { { a, b, c }, kind };
    SendMessageW(w->hwnd, WM_APP_ROW, 0, (LPARAM)&r);
}

static bool on_progress(void* ctx, double frac, double mbps) {
    ListWnd* w = (ListWnd*)ctx;
    ULONGLONG now = GetTickCount64();
    if (now - w->lastPost >= 40) {
        w->lastPost = now;
        PostMessageW(w->hwnd, WM_APP_PROGRESS, (WPARAM)(frac * 1000.0), (LPARAM)mbps);
    }
    return !w->cancel;
}

typedef struct { ListWnd* w; unsigned long long done, size, total; ULONGLONG t0; } Overall;

static bool on_file_progress(void* ctx, double frac, double mbps) {
    (void)mbps;
    Overall* o = (Overall*)ctx;
    double bytes = (double)o->done + frac * (double)o->size;
    double secs = (double)(GetTickCount64() - o->t0) / 1000.0;
    return on_progress(o->w, o->total ? bytes / (double)o->total : 1.0, secs > 0 ? bytes / 1e6 / secs : 0.0);
}

static void size_text(unsigned long long size, wchar_t out[32]) {
    char sz[32];
    ui_human_size(size, sz, sizeof sz);
    wfmt(out, 32, L"%hs", sz);
}

static int work_hash(ListWnd* w, const FileList* l) {
    wchar_t own[FT_PATH_MAX];
    wfmt(own, FT_PATH_MAX, L"%sSHA256SUMS", w->base);
    Overall o = { w, 0, 0, l->bytes, GetTickCount64() };
    size_t ok = 0;
    for (size_t i = 0; i < l->count && !w->cancel; i++) {
        const FileItem* it = &l->items[i];
        if (it->link || _wcsicmp(it->path, own) == 0) continue;
        HashResult r;
        o.size = it->size;
        int rc = hash_compute(it->path, HASH_BIT(HASH_SHA256), &r, on_file_progress, &o);
        o.done += it->size;
        if (rc == FT_ERR_ABORTED) return rc;
        wchar_t hex[HASH_HEX_MAX], sz[32];
        size_text(it->size, sz);
        if (rc == FT_OK) { wfmt(hex, HASH_HEX_MAX, L"%hs", r.hex[HASH_SHA256]); ok++; }
        else             { wfmt(hex, HASH_HEX_MAX, L"No se pudo leer"); w->errors++; }
        add_row(w, relative(w, it->path), hex, sz, rc == FT_OK ? ROW_PLAIN : ROW_BAD);
    }
    wchar_t total[32];
    size_text(l->bytes, total);
    wfmt(w->summary, 256, L"%llu archivo(s), %s", (unsigned long long)ok, total);
    if (w->errors) wappend(w->summary, 256, L"; %d no se pudieron leer", w->errors);
    return w->errors ? FT_ERR_PARTIAL : FT_OK;
}

static void on_check(void* ctx, const wchar_t* name, CheckState st, HashAlgo algo) {
    static const wchar_t* TEXTS[] = { L"Correcto", L"NO coincide", L"No encontrado", L"No se pudo leer" };
    wchar_t alg[16];
    wfmt(alg, 16, L"%hs", hash_algo_display(algo));
    add_row((ListWnd*)ctx, name, wtr(TEXTS[st]), alg, st == CHECK_GOOD ? ROW_GOOD : ROW_BAD);
}

static int work_check(ListWnd* w) {
    CheckSummary s;
    int rc = verify_check_run(w->paths->v[0], on_progress, on_check, w, &s);
    if (s.good + s.bad + s.unchecked == 0)
        wfmt(w->summary, 256, rc == FT_ERR_USAGE ? L"El archivo no contiene ninguna suma válida."
                                                 : L"No se pudo leer el archivo de sumas.");
    else if (s.bad || s.unchecked)
        wfmt(w->summary, 256, L"✖  %d correctos, %d alterados, %d sin comprobar.", s.good, s.bad, s.unchecked);
    else
        wfmt(w->summary, 256, L"✔  Todo correcto: %d archivo(s) verificados.", s.good);
    if (s.invalid) wappend(w->summary, 256, L"  %d línea(s) no reconocidas.", s.invalid);
    return rc;
}

static void on_dupe(void* ctx, size_t group, const FileItem* it) {
    ListWnd* w = (ListWnd*)ctx;
    wchar_t sz[32], g[16];
    size_text(it->size, sz);
    wfmt(g, 16, L"%llu", (unsigned long long)group);
    add_row(w, relative(w, it->path), sz, g, group % 2 ? ROW_SHADE : ROW_PLAIN);
}

static int work_dupes(ListWnd* w, const FileList* l) {
    DupesSummary s;
    int rc = dupes_find(l, on_progress, on_dupe, w, &s);
    if (rc != FT_OK) return rc;
    if (s.groups) {
        wchar_t sz[32];
        size_text(s.wasted, sz);
        wfmt(w->summary, 256, L"%llu grupo(s); las copias sobrantes ocupan %s.", (unsigned long long)s.groups, sz);
    } else {
        wfmt(w->summary, 256, L"No hay archivos duplicados.");
    }
    if (s.cloud) wappend(w->summary, 256, L"  %llu omitidos por estar solo en la nube.", (unsigned long long)s.cloud);
    if (s.unreadable) wappend(w->summary, 256, L"  %llu no se pudieron leer.", (unsigned long long)s.unreadable);
    return s.unreadable ? FT_ERR_PARTIAL : FT_OK;
}

static DWORD WINAPI list_thread(LPVOID param) {
    ListWnd* w = (ListWnd*)param;
    int rc;
    if (w->mode == GUI_LIST_CHECK) {
        rc = work_check(w);
    } else {
        FileList l; ZeroMemory(&l, sizeof l);
        for (size_t i = 0; i < w->paths->n; i++)
            if (filelist_add(&l, w->paths->v[i]) != FT_OK) l.failed = true;
        rc = w->mode == GUI_LIST_HASH ? work_hash(w, &l) : work_dupes(w, &l);
        if (l.failed) wappend(w->summary, 256, L"  Algunas carpetas no se pudieron leer.");
        filelist_free(&l);
    }
    SendMessageW(w->hwnd, WM_APP_DONE, (WPARAM)rc, 0);
    return 0;
}

/* --------------------------------------------------------------- ventana */

static void cell(const ListWnd* w, int row, int col, wchar_t* out) {
    out[0] = L'\0';
    ListView_GetItemText(w->list, row, col, out, FT_PATH_MAX);
}

static void save_sums(ListWnd* w) {
    wchar_t file[FT_PATH_MAX], name[FT_PATH_MAX], hex[FT_PATH_MAX];
    wfmt(file, FT_PATH_MAX, L"%sSHA256SUMS", w->base);
    if (GetFileAttributesW(file) != INVALID_FILE_ATTRIBUTES &&
        MessageBoxW(w->hwnd, wtr(L"Ya existe un archivo SHA256SUMS en la carpeta. ¿Desea reemplazarlo?"),
                    L"SystemShredder", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
        return;
    FILE* f = _wfopen(file, L"wb");
    bool ok = f != NULL;
    int n = ListView_GetItemCount(w->list);
    for (int i = 0; ok && i < n; i++) {
        LVITEMW it; ZeroMemory(&it, sizeof it);
        it.mask = LVIF_PARAM;
        it.iItem = i;
        SendMessageW(w->list, LVM_GETITEMW, 0, (LPARAM)&it);
        if (it.lParam == ROW_BAD) continue;
        cell(w, i, 0, name);
        cell(w, i, 1, hex);
        ok = fprintf(f, "%s *%s\n", u8(hex), u8(name)) > 0;
    }
    if (f) ok = fclose(f) == 0 && ok;
    wchar_t msg[FT_PATH_MAX];
    wfmt(msg, FT_PATH_MAX, ok ? L"Guardado: %s" : L"No se pudo guardar: %s", file);
    SetDlgItemTextW(w->hwnd, IDC_STATUS, msg);
}

static void copy_rows(ListWnd* w) {
    int n = ListView_GetItemCount(w->list);
    size_t cap = 1, used = 0;
    wchar_t* text = NULL;
    static wchar_t c[3][FT_PATH_MAX];
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < 3; k++) cell(w, i, k, c[k]);
        size_t need = used + wcslen(c[0]) + wcslen(c[1]) + wcslen(c[2]) + 5;
        if (need > cap) {
            wchar_t* p = (wchar_t*)realloc(text, need * 2 * sizeof(wchar_t));
            if (!p) { free(text); return; }
            text = p;
            cap = need * 2;
        }
        used += (size_t)swprintf(text + used, cap - used, L"%ls\t%ls\t%ls\r\n", c[0], c[1], c[2]);
    }
    if (text) {
        gui_copy_text(w->hwnd, text);
        SetDlgItemTextW(w->hwnd, IDC_STATUS, wtr(L"Copiado al portapapeles."));
    }
    free(text);
}

/* True si las carpetas las abre un gestor distinto del Explorador. */
static bool other_file_manager(void) {
    wchar_t exe[FT_PATH_MAX];
    DWORD n = FT_PATH_MAX;
    return SUCCEEDED(AssocQueryStringW(ASSOCF_NONE, ASSOCSTR_EXECUTABLE, L"Directory", NULL, exe, &n)) &&
           _wcsicmp(path_base(exe), L"explorer.exe") != 0;
}

/* Doble clic en una fila: muestra el archivo en su carpeta. Otros gestores solo
 * garantizan abrir la carpeta; el Explorador además selecciona el archivo. */
static void reveal(ListWnd* w, int row) {
    wchar_t name[FT_PATH_MAX], args[FT_PATH_MAX + 16];
    if (row < 0) return;
    cell(w, row, 0, name);
    bool absolute = name[0] == L'\\' || name[1] == L':';
    wfmt(args, FT_PATH_MAX + 16, L"/select,\"%s%s\"", absolute ? L"" : w->base, name);
    if (other_file_manager()) {
        wfmt(args, FT_PATH_MAX, L"%s%s", absolute ? L"" : w->base, name);
        args[path_base(args) - args] = L'\0';
        ShellExecuteW(w->hwnd, NULL, args, NULL, NULL, SW_SHOWNORMAL);
        return;
    }
    ShellExecuteW(w->hwnd, NULL, L"explorer.exe", args, NULL, SW_SHOWNORMAL);
}

static void layout(ListWnd* w) {
    RECT c, u = { 0, 0, 8, 14 };
    GetClientRect(w->hwnd, &c);
    MapDialogRect(w->hwnd, &u);          /* 8x14 unidades de diálogo */
    int m = u.right, bh = u.bottom, y = c.bottom - m - bh, x = c.right - m;
    static const int IDS[] = { IDCANCEL, IDC_SAVE, IDC_COPY };
    for (int i = 0; i < 3; i++) {
        HWND b = GetDlgItem(w->hwnd, IDS[i]);
        RECT r;
        GetWindowRect(b, &r);
        x -= r.right - r.left;
        MoveWindow(b, x, y, r.right - r.left, bh, TRUE);
        if (GetWindowLongW(b, GWL_STYLE) & WS_VISIBLE) x -= m / 2; else x += r.right - r.left;
    }
    MoveWindow(GetDlgItem(w->hwnd, IDC_STATUS), m, y + bh / 5, x - m, bh, TRUE);
    MoveWindow(GetDlgItem(w->hwnd, IDC_PROGRESS), m, y - m, c.right - 2 * m, m / 2, TRUE);
    MoveWindow(w->list, m, m, c.right - 2 * m, y - 2 * m - m / 2, TRUE);
    int lw = c.right - 2 * m - GetSystemMetrics(SM_CXVSCROLL) - 4;
    int c1 = w->mode == GUI_LIST_HASH ? lw * 4 / 7 : lw / 6, c2 = lw / 9;
    ListView_SetColumnWidth(w->list, 0, lw - c1 - c2);
    ListView_SetColumnWidth(w->list, 1, c1);
    ListView_SetColumnWidth(w->list, 2, c2);
}

static void init(ListWnd* w) {
    static const wchar_t* COLS[][3] = {
        { L"Archivo", L"SHA-256",   L"Tamaño"    },
        { L"Archivo", L"Resultado", L"Algoritmo" },
        { L"Archivo", L"Tamaño",    L"Grupo"     }
    };
    static const wchar_t* TITLES[] = { L"Hashes", L"Verificación", L"Archivos duplicados" };
    wchar_t title[FT_PATH_MAX];
    gui_translate_dialog(w->hwnd);
    wfmt(title, FT_PATH_MAX, L"%s - %s - SystemShredder", wtr(TITLES[w->mode]),
         w->mode == GUI_LIST_CHECK ? path_base(w->paths->v[0]) : w->base);
    SetWindowTextW(w->hwnd, title);
    SendMessageW(w->hwnd, WM_SETICON, ICON_BIG, (LPARAM)LoadIconW(NULL, (LPCWSTR)IDI_SHIELD));

    w->list = GetDlgItem(w->hwnd, IDC_LIST);
    ListView_SetExtendedListViewStyle(w->list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_INFOTIP);
    for (int i = 0; i < 3; i++) {
        LVCOLUMNW c; ZeroMemory(&c, sizeof c);
        c.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        c.iSubItem = i;
        c.cx = 100;
        c.pszText = (LPWSTR)wtr(COLS[w->mode][i]);
        SendMessageW(w->list, LVM_INSERTCOLUMNW, (WPARAM)i, (LPARAM)&c);
    }
    if (w->mode != GUI_LIST_HASH) ShowWindow(GetDlgItem(w->hwnd, IDC_SAVE), SW_HIDE);
    SendDlgItemMessageW(w->hwnd, IDC_PROGRESS, PBM_SETRANGE32, 0, 1000);
    SetDlgItemTextW(w->hwnd, IDC_STATUS, wtr(L"Leyendo la lista de archivos..."));
    layout(w);

    HANDLE th = CreateThread(NULL, 0, list_thread, w, 0, NULL);
    w->running = th != NULL;
    if (th) CloseHandle(th);
}

static LRESULT draw_row(NMLVCUSTOMDRAW* d) {
    if (d->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
    if (d->nmcd.dwDrawStage != CDDS_ITEMPREPAINT) return CDRF_DODEFAULT;
    if (d->nmcd.lItemlParam == ROW_GOOD)  d->clrText = RGB(16, 124, 16);
    if (d->nmcd.lItemlParam == ROW_BAD)   d->clrText = RGB(196, 43, 28);
    if (d->nmcd.lItemlParam == ROW_SHADE) d->clrTextBk = RGB(237, 243, 250);
    return CDRF_NEWFONT;
}

static INT_PTR CALLBACK list_dlg(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    ListWnd* w = (ListWnd*)GetWindowLongPtrW(hwnd, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG:
        w = (ListWnd*)lParam;
        w->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, DWLP_USER, (LONG_PTR)w);
        init(w);
        return TRUE;
    case WM_SIZE:
        if (w && w->list && wParam != SIZE_MINIMIZED) layout(w);
        return TRUE;
    case WM_GETMINMAXINFO: {
        RECT r = { 0, 0, 340, 150 };
        MapDialogRect(hwnd, &r);
        ((MINMAXINFO*)lParam)->ptMinTrackSize.x = r.right;
        ((MINMAXINFO*)lParam)->ptMinTrackSize.y = r.bottom;
        return TRUE;
    }
    case WM_APP_ROW: {
        const Row* r = (const Row*)lParam;
        LVITEMW it; ZeroMemory(&it, sizeof it);
        it.mask = LVIF_TEXT | LVIF_PARAM;
        it.iItem = ListView_GetItemCount(w->list);
        it.lParam = r->kind;
        it.pszText = (LPWSTR)r->col[0];
        int row = (int)SendMessageW(w->list, LVM_INSERTITEMW, 0, (LPARAM)&it);
        ListView_SetItemText(w->list, row, 1, (LPWSTR)r->col[1]);
        ListView_SetItemText(w->list, row, 2, (LPWSTR)r->col[2]);
        return TRUE;
    }
    case WM_APP_PROGRESS: {
        if (!w->running) return TRUE;
        wchar_t st[96];
        SendDlgItemMessageW(hwnd, IDC_PROGRESS, PBM_SETPOS, wParam, 0);
        wfmt(st, 96, L"Calculando... %d %%  (%d MB/s)", (int)(wParam / 10), (int)lParam);
        SetDlgItemTextW(hwnd, IDC_STATUS, st);
        return TRUE;
    }
    case WM_APP_DONE:
        w->running = false;
        w->rc = (int)wParam;
        if (w->closing) { EndDialog(hwnd, w->rc); return TRUE; }
        ShowWindow(GetDlgItem(hwnd, IDC_PROGRESS), SW_HIDE);
        SetDlgItemTextW(hwnd, IDC_STATUS, w->summary);
        if (ListView_GetItemCount(w->list) > 0) {
            EnableWindow(GetDlgItem(hwnd, IDC_SAVE), TRUE);
            EnableWindow(GetDlgItem(hwnd, IDC_COPY), TRUE);
        }
        return TRUE;
    case WM_NOTIFY: {
        NMHDR* h = (NMHDR*)lParam;
        if (h->idFrom != IDC_LIST) return FALSE;
        if (h->code == NM_CUSTOMDRAW) {
            SetWindowLongPtrW(hwnd, DWLP_MSGRESULT, draw_row((NMLVCUSTOMDRAW*)lParam));
            return TRUE;
        }
        if (h->code == NM_DBLCLK) reveal(w, ((NMITEMACTIVATE*)lParam)->iItem);
        return FALSE;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_SAVE) save_sums(w);
        else if (LOWORD(wParam) == IDC_COPY) copy_rows(w);
        else if (LOWORD(wParam) == IDCANCEL) {
            if (!w->running) { EndDialog(hwnd, w->rc); return TRUE; }
            w->closing = true;
            InterlockedExchange(&w->cancel, 1);
            ShowWindow(hwnd, SW_HIDE);
        }
        return TRUE;
    }
    return FALSE;
}

int gui_list_window(GuiListMode mode, const PathList* paths) {
    static ListWnd w;
    w.mode = mode;
    w.paths = paths;
    w.rc = FT_ERR_INTERNAL;
    const wchar_t* first = paths->v[0];
    DWORD attr = GetFileAttributesW(first);
    if (paths->n == 1 && attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY))
        path_join(w.base, FT_PATH_MAX, first, L"");
    else
        wfmt(w.base, FT_PATH_MAX, L"%.*s", (int)(path_base(first) - first), first);
    INT_PTR rc = DialogBoxParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDD_LIST), NULL, list_dlg, (LPARAM)&w);
    return rc < 0 ? FT_ERR_INTERNAL : (int)rc;
}
