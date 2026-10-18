/*
 * gui.c - Interfaz grafica con ventanas nativas (TaskDialog / comctl32 v6).
 *
 * Cada accion abre ventanas reales de Windows en lugar de usar la consola:
 *   - Confirmaciones y resultados con TaskDialog (iconos, botones nativos).
 *   - El shred muestra una ventana con barra de progreso real, alimentada por
 *     un hilo de trabajo que ejecuta exactamente el mismo nucleo que la CLI.
 *   - Elevacion a administrador mediante UAC (ventana real) cuando hace falta.
 */
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>

#include "gui.h"
#include "common.h"
#include "privileges.h"
#include "process.h"
#include "safety.h"
#include "shred.h"
#include "hash.h"
#include "locks.h"

#define WTITLE L"SystemShredder"

/* ------------------------------------------------------------------ utils */

static void copy_to_clipboard(const wchar_t* text) {
    if (!text || !OpenClipboard(NULL)) return;
    EmptyClipboard();
    size_t bytes = (wcslen(text) + 1) * sizeof(wchar_t);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (h) {
        void* p = GlobalLock(h);
        if (p) { memcpy(p, text, bytes); GlobalUnlock(h); SetClipboardData(CF_UNICODETEXT, h); }
    }
    CloseClipboard();
}

static const wchar_t* base_name(const wchar_t* path) {
    const wchar_t* base = path;
    for (const wchar_t* p = path; *p; p++)
        if (*p == L'\\' || *p == L'/') base = p + 1;
    return base;
}

/* Diálogo de confirmacion (Si/No). Devuelve 1 si el usuario acepta. */
static int td_confirm(const wchar_t* main, const wchar_t* content, PCWSTR icon) {
    TASKDIALOGCONFIG c; ZeroMemory(&c, sizeof c); c.cbSize = sizeof c;
    c.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
    c.pszWindowTitle = WTITLE;
    c.pszMainInstruction = main;
    c.pszContent = content;
    c.pszMainIcon = icon;
    c.dwCommonButtons = TDCBF_YES_BUTTON | TDCBF_NO_BUTTON;
    c.nDefaultButton = IDNO;
    int btn = IDNO;
    return (SUCCEEDED(TaskDialogIndirect(&c, &btn, NULL, NULL)) && btn == IDYES);
}

/* Diálogo informativo / de error (solo OK). */
static void td_info(const wchar_t* main, const wchar_t* content, int isError) {
    TASKDIALOGCONFIG c; ZeroMemory(&c, sizeof c); c.cbSize = sizeof c;
    c.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    c.pszWindowTitle = WTITLE;
    c.pszMainInstruction = main;
    c.pszContent = content;
    c.pszMainIcon = isError ? TD_ERROR_ICON : TD_INFORMATION_ICON;
    c.dwCommonButtons = TDCBF_OK_BUTTON;
    TaskDialogIndirect(&c, NULL, NULL, NULL);
}

/* --------------------------------------------------------------- elevacion */

/* 0 = ya elevado (continuar); 1 = relanzado elevado (salir); -1 = cancelado. */
static int maybe_elevate(const wchar_t* action, const wchar_t* path) {
    if (priv_is_elevated()) return 0;

    wchar_t exe[MAX_PATH];
    if (!GetModuleFileNameW(NULL, exe, MAX_PATH)) return -1;

    wchar_t params[MAX_PATH * 2 + 32];
    _snwprintf(params, sizeof(params) / sizeof(wchar_t), L"%s \"%s\"", action, path);
    params[sizeof(params) / sizeof(wchar_t) - 1] = L'\0';

    SHELLEXECUTEINFOW sei; ZeroMemory(&sei, sizeof sei);
    sei.cbSize = sizeof sei;
    sei.fMask = SEE_MASK_NOASYNC;
    sei.lpVerb = L"runas";
    sei.lpFile = exe;
    sei.lpParameters = params;
    sei.nShow = SW_SHOWNORMAL;

    if (ShellExecuteExW(&sei)) return 1;
    td_info(L"Operacion cancelada", L"Se requieren permisos de administrador.", 1);
    return -1;
}

/* --------------------------------------------------------- shred (ventana) */

typedef struct {
    const wchar_t*   path;
    const Options*   opt;
    volatile LONG    pos;       /* 0..1000           */
    volatile LONG    mbps10;    /* MB/s * 10         */
    volatile LONG    phase;     /* 0 shred, 1 verify */
    volatile LONG    finished;  /* 0/1               */
    volatile LONG    closing;   /* evita doble clic  */
    int              resultCode;
    bool             verified;
    double           secs;
} ShredJob;

static void CALLBACK_cb(void* ctx, double frac, double mbps, const char* phase) {
    ShredJob* j = (ShredJob*)ctx;
    InterlockedExchange(&j->pos, (LONG)(frac * 1000.0));
    InterlockedExchange(&j->mbps10, (LONG)(mbps * 10.0));
    InterlockedExchange(&j->phase, (phase && phase[0] == 'v') ? 1 : 0);
}

static DWORD WINAPI shred_worker(LPVOID param) {
    ShredJob* j = (ShredJob*)param;

    /* Cerrar quien bloquee el archivo (sin preguntas: opt.assumeYes = true). */
    locks_kill_holders(j->path, j->opt);
    Sleep(150);
    shred_take_ownership(j->path);

    bool ok = true;
    if (j->opt->passes > 0)
        ok = shred_overwrite(j->path, j->opt, CALLBACK_cb, j, &j->verified, &j->secs);

    wchar_t current[MAX_PATH];
    shred_obscure_name(j->path, current, MAX_PATH);

    int rc;
    if (DeleteFileW(current)) rc = FT_OK;
    else if (MoveFileExW(current, NULL, MOVEFILE_DELAY_UNTIL_REBOOT)) rc = FT_OK;
    else rc = FT_ERR_DENIED;

    j->resultCode = ok ? rc : FT_ERR_PARTIAL;
    InterlockedExchange(&j->finished, 1);
    return 0;
}

static HRESULT CALLBACK shred_td_cb(HWND hwnd, UINT msg, WPARAM wParam,
                                    LPARAM lParam, LONG_PTR data) {
    (void)wParam; (void)lParam;
    ShredJob* j = (ShredJob*)data;
    switch (msg) {
        case TDN_DIALOG_CONSTRUCTED:
            SendMessageW(hwnd, TDM_SET_PROGRESS_BAR_RANGE, 0, MAKELPARAM(0, 1000));
            SendMessageW(hwnd, TDM_ENABLE_BUTTON, IDOK, FALSE);
            {
                HANDLE th = CreateThread(NULL, 0, shred_worker, j, 0, NULL);
                if (th) CloseHandle(th);
            }
            return S_OK;

        case TDN_TIMER: {
            SendMessageW(hwnd, TDM_SET_PROGRESS_BAR_POS, (WPARAM)j->pos, 0);
            wchar_t txt[160];
            _snwprintf(txt, 160, L"%s  -  %.1f MB/s",
                       j->phase ? L"Verificando el borrado" : L"Sobrescribiendo contenido",
                       (double)j->mbps10 / 10.0);
            txt[159] = L'\0';
            SendMessageW(hwnd, TDM_SET_ELEMENT_TEXT, TDE_CONTENT, (LPARAM)txt);
            if (j->finished && InterlockedExchange(&j->closing, 1) == 0) {
                SendMessageW(hwnd, TDM_ENABLE_BUTTON, IDOK, TRUE);
                SendMessageW(hwnd, TDM_CLICK_BUTTON, IDOK, 0);
            }
            return S_OK;
        }
    }
    return S_OK;
}

static int gui_shred(const wchar_t* path, Options* opt) {
    DWORD attr = GetFileAttributesW(path);
    if (attr == INVALID_FILE_ATTRIBUTES) {
        td_info(L"Archivo no encontrado", path, 1);
        return FT_ERR_NOTFOUND;
    }
    if (attr & FILE_ATTRIBUTE_DIRECTORY) {
        td_info(L"No valido", L"Solo se pueden destruir archivos, no carpetas.", 1);
        return FT_ERR_USAGE;
    }
    if (safety_is_protected_path(path) && !opt->force) {
        td_info(L"Ruta protegida",
                L"Esta ubicacion del sistema esta protegida y no se destruira.", 1);
        return FT_ERR_DENIED;
    }

    int e = maybe_elevate(L"gui-shred", path);
    if (e != 0) return FT_OK;  /* relanzado elevado o cancelado */

    wchar_t msg[MAX_PATH + 128];
    _snwprintf(msg, MAX_PATH + 128,
               L"Se destruira de forma permanente e irreversible:\n\n%s\n\nPasadas: %d%s",
               path, opt->passes, opt->verify ? L" (con verificacion)" : L"");
    msg[MAX_PATH + 127] = L'\0';
    if (!td_confirm(L"Destruir este archivo?", msg, TD_WARNING_ICON))
        return FT_ERR_ABORTED;

    opt->assumeYes = true;   /* la confirmacion ya se hizo en la GUI */
    opt->quiet     = true;

    ShredJob job; ZeroMemory(&job, sizeof job);
    job.path = path; job.opt = opt; job.resultCode = FT_ERR_INTERNAL;

    TASKDIALOGCONFIG c; ZeroMemory(&c, sizeof c); c.cbSize = sizeof c;
    c.dwFlags = TDF_SHOW_PROGRESS_BAR | TDF_CALLBACK_TIMER;
    c.pszWindowTitle = WTITLE;
    c.pszMainInstruction = L"Destruyendo archivo de forma segura";
    c.pszContent = L"Preparando...";
    c.pszMainIcon = TD_WARNING_ICON;
    c.dwCommonButtons = TDCBF_OK_BUTTON;
    c.pfCallback = shred_td_cb;
    c.lpCallbackData = (LONG_PTR)&job;
    TaskDialogIndirect(&c, NULL, NULL, NULL);

    if (job.resultCode == FT_OK) {
        wchar_t done[MAX_PATH + 160];
        _snwprintf(done, MAX_PATH + 160,
                   L"%s\n\nSobrescrito en %d pasada(s)%s en %.2f s.",
                   base_name(path), opt->passes,
                   opt->verify ? (job.verified ? L", verificado" : L", sin verificar") : L"",
                   job.secs);
        done[MAX_PATH + 159] = L'\0';
        td_info(L"Archivo destruido", done, 0);
    } else {
        td_info(L"No se pudo completar",
                L"El archivo no pudo eliminarse (puede estar bloqueado por un driver).", 1);
    }
    return job.resultCode;
}

/* ---------------------------------------------------------------- hash GUI */

static HRESULT CALLBACK hash_td_cb(HWND hwnd, UINT msg, WPARAM wParam,
                                   LPARAM lParam, LONG_PTR data) {
    (void)hwnd; (void)lParam;
    if (msg == TDN_BUTTON_CLICKED && wParam == 100) {
        copy_to_clipboard((const wchar_t*)data);
        return S_FALSE;  /* mantener el dialogo abierto */
    }
    return S_OK;
}

static int gui_hash(const wchar_t* path, Options* opt) {
    char hex[129];
    unsigned long long size = 0; double secs = 0.0;
    int rc = hash_compute(path, opt->algo, hex, sizeof(hex), &size, &secs);
    if (rc != FT_OK) {
        td_info(L"No se pudo calcular el hash",
                (rc == FT_ERR_NOTFOUND) ? L"No se pudo abrir el archivo."
                                        : L"Algoritmo no soportado.", 1);
        return rc;
    }

    wchar_t whex[160];
    MultiByteToWideChar(CP_UTF8, 0, hex, -1, whex, 160);

    wchar_t main[64];
    _snwprintf(main, 64, L"%hs", hash_algo_display(opt->algo));
    main[63] = L'\0';

    wchar_t content[MAX_PATH + 200];
    _snwprintf(content, MAX_PATH + 200, L"%s\n\n%s", whex, path);
    content[MAX_PATH + 199] = L'\0';

    TASKDIALOG_BUTTON buttons[1] = { { 100, L"Copiar al portapapeles" } };
    TASKDIALOGCONFIG c; ZeroMemory(&c, sizeof c); c.cbSize = sizeof c;
    c.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_USE_COMMAND_LINKS;
    c.pszWindowTitle = WTITLE;
    c.pszMainInstruction = main;
    c.pszContent = content;
    c.pszMainIcon = TD_INFORMATION_ICON;
    c.pButtons = buttons;
    c.cButtons = 1;
    c.dwCommonButtons = TDCBF_OK_BUTTON;
    c.pfCallback = hash_td_cb;
    c.lpCallbackData = (LONG_PTR)whex;
    TaskDialogIndirect(&c, NULL, NULL, NULL);
    return FT_OK;
}

/* --------------------------------------------------------------- locks GUI */

static int gui_locks(const wchar_t* path, Options* opt) {
    (void)opt;
    wchar_t text[4096];
    int n = 0;
    int rc = locks_describe(path, text, 4096, &n);
    if (rc == FT_ERR_NOTFOUND) {
        td_info(L"Archivo no encontrado", path, 1);
        return rc;
    }
    if (rc != FT_OK) {
        td_info(L"Error", L"No se pudo consultar los bloqueos del archivo.", 1);
        return rc;
    }
    wchar_t main[128];
    _snwprintf(main, 128, (n == 0) ? L"Sin bloqueos" : L"%d proceso(s) bloquean el archivo", n);
    main[127] = L'\0';
    td_info(main, text, 0);
    return FT_OK;
}

/* ---------------------------------------------------------------- kill GUI */

static int gui_kill(const wchar_t* path, Options* opt) {
    (void)opt;
    int e = maybe_elevate(L"gui-kill", path);
    if (e != 0) return FT_OK;

    wchar_t msg[MAX_PATH + 96];
    _snwprintf(msg, MAX_PATH + 96,
               L"Se cerraran a la fuerza todos los procesos llamados:\n\n%s",
               base_name(path));
    msg[MAX_PATH + 95] = L'\0';
    if (!td_confirm(L"Forzar cierre de procesos?", msg, TD_WARNING_ICON))
        return FT_ERR_ABORTED;

    int rc = process_kill_by_name(path);
    if (rc == FT_OK)
        td_info(L"Procesos finalizados", L"Los procesos coincidentes se cerraron.", 0);
    else if (rc == FT_ERR_NOTFOUND)
        td_info(L"Sin coincidencias", L"No habia procesos con ese nombre en ejecucion.", 0);
    else
        td_info(L"Resultado parcial", L"Algunos procesos no pudieron cerrarse.", 1);
    return rc;
}

/* ------------------------------------------------------------------ public */

void gui_usage(void) {
    td_info(L"ForceTool / SystemShredder",
            L"Haz clic derecho sobre un archivo y elige SystemShredder:\n\n"
            L"\x2022 Force Kill \x2014 cierra procesos\n"
            L"\x2022 Shred File \x2014 destruye el archivo de forma segura\n"
            L"\x2022 Show Hash \x2014 calcula su hash\n"
            L"\x2022 Who Locks This? \x2014 muestra que lo bloquea\n\n"
            L"Tambien funciona por linea de comandos: ForceTool.exe help", 0);
}

int gui_dispatch(const wchar_t* action, const wchar_t* path, Options* opt) {
    INITCOMMONCONTROLSEX icc; icc.dwSize = sizeof icc; icc.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    if (!path || !*path) { gui_usage(); return FT_ERR_USAGE; }

    if (wcscmp(action, L"gui-shred") == 0) return gui_shred(path, opt);
    if (wcscmp(action, L"gui-hash")  == 0) return gui_hash(path, opt);
    if (wcscmp(action, L"gui-locks") == 0) return gui_locks(path, opt);
    if (wcscmp(action, L"gui-kill")  == 0) return gui_kill(path, opt);

    gui_usage();
    return FT_ERR_USAGE;
}
