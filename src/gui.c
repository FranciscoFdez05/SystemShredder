/*
 * gui.c - Interfaz gráfica con ventanas nativas (TaskDialog / comctl32 v6).
 *
 *   - Confirmaciones y resultados con TaskDialog (iconos, botones nativos).
 *   - El shred muestra una barra de progreso real, alimentada por un hilo que
 *     ejecuta exactamente el mismo núcleo que la CLI.
 *   - Elevación a administrador mediante UAC solo cuando hace falta.
 */
#define COBJMACROS
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wchar.h>

#include "gui.h"
#include "info.h"
#include "lang.h"
#include "locks.h"
#include "privileges.h"
#include "process.h"
#include "resource.h"
#include "safety.h"
#include "setup.h"
#include "shred.h"
#include "ui.h"
#include "util.h"
#include "verify.h"

#define WTITLE L"SystemShredder"
#define BTN_ACTION 100

/* ---------------------------------------------------------------- comunes */

void gui_copy_text(HWND hwnd, const wchar_t* text) {
    if (!OpenClipboard(hwnd)) return;
    EmptyClipboard();
    size_t bytes = (wcslen(text) + 1) * sizeof(wchar_t);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes);
    void* p = h ? GlobalLock(h) : NULL;
    if (p) {
        memcpy(p, text, bytes);
        GlobalUnlock(h);
        if (!SetClipboardData(CF_UNICODETEXT, h)) GlobalFree(h);
    } else if (h) {
        GlobalFree(h);
    }
    CloseClipboard();
}

static BOOL CALLBACK translate_child(HWND child, LPARAM lParam) {
    (void)lParam;
    wchar_t text[128];
    if (GetWindowTextW(child, text, 128) > 0) {
        const wchar_t* t = wtr(text);
        if (t != text) SetWindowTextW(child, t);
    }
    return TRUE;
}
void gui_translate_dialog(HWND hwnd) {
    EnumChildWindows(hwnd, translate_child, 0);
}

/* ---------------------------------------------------------------- diálogos */

/* Muestra un TaskDialog. Si 'action' no es NULL añade un botón con ese texto;
 * devuelve true si el usuario lo pulsa. */
static bool td_show(const wchar_t* main, const wchar_t* content, PCWSTR icon,
                    const wchar_t* action, TASKDIALOG_COMMON_BUTTON_FLAGS common) {
    TASKDIALOG_BUTTON button = { BTN_ACTION, wtr(action) };
    TASKDIALOGCONFIG c; ZeroMemory(&c, sizeof c);
    c.cbSize = sizeof c;
    c.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT;
    c.pszWindowTitle = WTITLE;
    c.pszMainInstruction = wtr(main);
    c.pszContent = wtr(content);
    c.pszMainIcon = icon;
    c.dwCommonButtons = common;
    c.nDefaultButton = (common & TDCBF_CANCEL_BUTTON) ? IDCANCEL : IDCLOSE;
    if (action) { c.pButtons = &button; c.cButtons = 1; }
    int pressed = 0;
    return SUCCEEDED(TaskDialogIndirect(&c, &pressed, NULL, NULL)) && pressed == BTN_ACTION;
}

static bool td_confirm(const wchar_t* main, const wchar_t* content, const wchar_t* action) {
    return td_show(main, content, TD_WARNING_ICON, action, TDCBF_CANCEL_BUTTON);
}
static void td_info(const wchar_t* main, const wchar_t* content) {
    td_show(main, content, TD_INFORMATION_ICON, NULL, TDCBF_CLOSE_BUTTON);
}
static void td_error(const wchar_t* main, const wchar_t* content) {
    td_show(main, content, TD_ERROR_ICON, NULL, TDCBF_CLOSE_BUTTON);
}

/* --------------------------------------------------------------- elevación */

/* 0 = ya elevado (continuar); 1 = relanzado elevado (salir); -1 = cancelado. */
static int maybe_elevate(const wchar_t* action, const PathList* paths) {
    if (priv_is_elevated()) return 0;

    static wchar_t exe[FT_PATH_MAX], params[32000];
    DWORD n = GetModuleFileNameW(NULL, exe, FT_PATH_MAX);
    if (n == 0 || n >= FT_PATH_MAX) return -1;

    /* --solo: la selección ya está completa, no hay que esperar a nadie. */
    wfmt(params, 32000, L"%s --solo --", action);
    size_t used = wcslen(params);
    for (size_t i = 0; paths && i < paths->n; i++) {
        const wchar_t* p = paths->v[i];
        size_t len = wcslen(p);
        if (used + len + 5 >= 32000) {
            td_error(L"Demasiados archivos", L"Seleccione menos archivos, o use la carpeta que los contiene.");
            return -1;
        }
        /* Una barra final escaparía la comilla de cierre: se duplica. */
        wappend(params, 32000, L" \"%s%s\"", p, p[len - 1] == L'\\' ? L"\\" : L"");
        used = wcslen(params);
    }

    SHELLEXECUTEINFOW sei; ZeroMemory(&sei, sizeof sei);
    sei.cbSize = sizeof sei;
    sei.fMask = SEE_MASK_NOASYNC;
    sei.lpVerb = L"runas";
    sei.lpFile = exe;
    sei.lpParameters = params;
    sei.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&sei)) return 1;
    td_error(L"Operación cancelada", L"Se requieren permisos de administrador.");
    return -1;
}

/* ----------------------------------------------------------------- listas */

/* Añade los nombres de la selección, abreviando si son muchos. */
static void append_names(wchar_t* msg, size_t count, const PathList* paths) {
    if (paths->n == 1) { wappend(msg, count, L"\n\n%s", paths->v[0]); return; }
    wappend(msg, count, L"\n");
    for (size_t i = 0; i < paths->n && i < 10; i++)
        wappend(msg, count, L"\n• %s", path_base(paths->v[i]));
    if (paths->n > 10)
        wappend(msg, count, L"\n... y %llu más", (unsigned long long)(paths->n - 10));
}

static bool list_paths(const PathList* paths, FileList* files) {
    ZeroMemory(files, sizeof *files);
    for (size_t i = 0; i < paths->n; i++) {
        if (filelist_add(files, paths->v[i]) == FT_OK) continue;
        td_error(L"Archivo no encontrado", paths->v[i]);
        filelist_free(files);
        return false;
    }
    return true;
}

static bool is_dir(const wchar_t* path) {
    DWORD attr = GetFileAttributesW(path);
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

/* ------------------------------------------------------------------- shred */

typedef struct {
    const PathList* paths;
    FileList        files;
    const Options*  opt;
    unsigned long long done;       /* bytes de archivos ya terminados */
    volatile LONG   index;         /* archivo en curso     */
    volatile LONG   pos;           /* 0..1000              */
    volatile LONG   mbps;
    volatile LONG   verifying;
    volatile LONG   finished;
    bool            closing;       /* evita cerrar dos veces */
    size_t          ok, partial, failed, onReboot, dirsLeft;
    DWORD           error;
} ShredJob;

static void on_shred_progress(void* ctx, double frac, double mbps, bool verifying) {
    ShredJob* j = (ShredJob*)ctx;
    double size = (double)j->files.items[j->index].size;
    double all = j->files.bytes ? ((double)j->done + frac * size) / (double)j->files.bytes : 1.0;
    InterlockedExchange(&j->pos, (LONG)(all * 1000.0));
    InterlockedExchange(&j->mbps, (LONG)mbps);
    InterlockedExchange(&j->verifying, verifying);
}

static DWORD WINAPI shred_worker(LPVOID param) {
    ShredJob* j = (ShredJob*)param;
    locks_kill_holders(&j->files, j->opt);
    for (size_t i = 0; i < j->files.count; i++) {
        ShredResult r;
        InterlockedExchange(&j->index, (LONG)i);
        int rc = shred_execute(j->files.items[i].path, j->opt, on_shred_progress, j, &r);
        j->done += j->files.items[i].size;
        if (rc == FT_OK)               j->ok++;
        else if (rc == FT_ERR_PARTIAL) j->partial++;
        else                         { j->failed++; j->error = r.error; }
        if (r.onReboot) j->onReboot++;
    }
    for (size_t i = 0; i < j->paths->n; i++)
        if (is_dir(j->paths->v[i]) && !shred_remove_tree(j->paths->v[i])) j->dirsLeft++;
    InterlockedExchange(&j->finished, 1);
    return 0;
}

static HRESULT CALLBACK shred_td_cb(HWND hwnd, UINT msg, WPARAM wParam,
                                    LPARAM lParam, LONG_PTR data) {
    (void)wParam; (void)lParam;
    ShredJob* j = (ShredJob*)data;
    if (msg == TDN_DIALOG_CONSTRUCTED) {
        SendMessageW(hwnd, TDM_SET_PROGRESS_BAR_RANGE, 0, MAKELPARAM(0, 1000));
        SendMessageW(hwnd, TDM_ENABLE_BUTTON, IDOK, FALSE);
        HANDLE th = CreateThread(NULL, 0, shred_worker, j, 0, NULL);
        if (th) CloseHandle(th);
        else  { j->failed = j->files.count; j->finished = 1; }
    } else if (msg == TDN_TIMER) {
        wchar_t txt[160];
        SendMessageW(hwnd, TDM_SET_PROGRESS_BAR_POS, (WPARAM)j->pos, 0);
        wfmt(txt, 160, L"%s  -  %d MB/s",
             wtr(j->verifying ? L"Verificando el borrado en disco" : L"Sobrescribiendo contenido"), (int)j->mbps);
        if (j->files.count > 1)
            wappend(txt, 160, L"\nArchivo %d de %d", (int)j->index + 1, (int)j->files.count);
        SendMessageW(hwnd, TDM_SET_ELEMENT_TEXT, TDE_CONTENT, (LPARAM)txt);
        if (j->finished && !j->closing) {
            j->closing = true;
            SendMessageW(hwnd, TDM_ENABLE_BUTTON, IDOK, TRUE);
            SendMessageW(hwnd, TDM_CLICK_BUTTON, IDOK, 0);
        }
    }
    return S_OK;
}

/* Rechaza la selección entera si algo no se puede destruir. */
static int check_targets(const PathList* paths, const Options* opt) {
    for (size_t i = 0; i < paths->n; i++) {
        int rc = shred_check_target(paths->v[i], opt);
        if (rc == FT_OK) continue;
        td_error(rc == FT_ERR_NOTFOUND ? L"Archivo no encontrado" :
                 rc == FT_ERR_DENIED   ? L"Ruta protegida del sistema"
                                       : L"Es un enlace a otra carpeta", paths->v[i]);
        return rc;
    }
    return FT_OK;
}

#define MSG_MAX (FT_PATH_MAX + 8192)

static int gui_shred(const PathList* paths, Options* opt) {
    int rc = check_targets(paths, opt);
    if (rc != FT_OK) return rc;
    int e = maybe_elevate(L"gui-shred", paths);
    if (e != 0) return e > 0 ? FT_OK : FT_ERR_ABORTED;
    priv_enable(SE_DEBUG_NAME);

    static ShredJob job;
    static wchar_t msg[MSG_MAX], lockers[4096];
    job.paths = paths;
    job.opt = opt;
    if (!list_paths(paths, &job.files)) return FT_ERR_NOTFOUND;
    if (job.files.failed) {
        td_error(L"No se pudo leer toda la carpeta", L"No se ha borrado nada.");
        return FT_ERR_DENIED;
    }

    bool folders = false, hard = false;
    for (size_t i = 0; i < paths->n; i++) folders |= is_dir(paths->v[i]);
    for (size_t i = 0; i < job.files.count && !hard; i++)
        hard = !job.files.items[i].link && shred_link_count(job.files.items[i].path) > 1;

    char sz[32];
    ui_human_size(job.files.bytes, sz, sizeof sz);
    wfmt(msg, MSG_MAX, L"Se destruirá de forma permanente e irreversible:");
    append_names(msg, MSG_MAX, paths);
    wappend(msg, MSG_MAX, folders ? L"\n\nEn total, %llu archivo(s) incluyendo subcarpetas (%hs)."
                                  : L"\n\nEn total, %llu archivo(s) (%hs).",
            (unsigned long long)job.files.count, sz);
    wappend(msg, MSG_MAX, L"\nPasadas: %d%s", opt->passes, opt->verify ? wtr(L" (con verificación)") : L"");
    if (hard)
        wappend(msg, MSG_MAX, L"\n\nAlgún archivo tiene varios nombres (enlaces duros): se destruirá el contenido de todos.");
    int nl = 0;
    if (locks_describe(&job.files, lockers, 4096, &nl) == FT_OK && nl > 0)
        wappend(msg, MSG_MAX, L"\n\nSe cerrarán los programas que lo usan:\n%s", lockers);
    if (!td_confirm(folders ? L"¿Destruir la carpeta y todo su contenido?" :
                    paths->n > 1 ? L"¿Destruir estos archivos?" : L"¿Destruir este archivo?", msg, L"Destruir"))
        return FT_ERR_ABORTED;

    opt->assumeYes = true;   /* la confirmación ya se hizo en la ventana */
    opt->quiet     = true;

    TASKDIALOGCONFIG c; ZeroMemory(&c, sizeof c);
    c.cbSize = sizeof c;
    c.dwFlags = TDF_SHOW_PROGRESS_BAR | TDF_CALLBACK_TIMER;
    c.pszWindowTitle = WTITLE;
    c.pszMainInstruction = wtr(L"Destruyendo de forma segura");
    c.pszContent = wtr(L"Preparando...");
    c.pszMainIcon = TD_WARNING_ICON;
    c.dwCommonButtons = TDCBF_OK_BUTTON;
    c.pfCallback = shred_td_cb;
    c.lpCallbackData = (LONG_PTR)&job;
    TaskDialogIndirect(&c, NULL, NULL, NULL);

    wfmt(msg, MSG_MAX, L"%llu archivo(s) destruidos.", (unsigned long long)job.ok);
    if (job.partial)
        wappend(msg, MSG_MAX, L"\n\n%llu eliminados sin confirmar la sobrescritura: su contenido podría ser recuperable.",
                (unsigned long long)job.partial);
    if (job.failed)
        wappend(msg, MSG_MAX, L"\n\n%llu no se pudieron eliminar (código %lu).",
                (unsigned long long)job.failed, (unsigned long)job.error);
    if (job.onReboot)
        wappend(msg, MSG_MAX, L"\n\n%llu siguen en uso y desaparecerán al reiniciar el equipo.",
                (unsigned long long)job.onReboot);
    if (job.dirsLeft)
        wappend(msg, MSG_MAX, L"\n\nAlguna carpeta no se pudo eliminar por completo.");
    if (!job.partial && !job.failed && !job.dirsLeft) {
        td_info(L"Destrucción completada", msg);
        return FT_OK;
    }
    td_show(L"Destrucción incompleta", msg, TD_WARNING_ICON, NULL, TDCBF_CLOSE_BUTTON);
    return FT_ERR_PARTIAL;
}

/* ----------------------------------------------------- borrar al reiniciar */

static int gui_reboot(const PathList* paths, const Options* opt) {
    int rc = check_targets(paths, opt);
    if (rc != FT_OK) return rc;
    int e = maybe_elevate(L"gui-reboot", paths);
    if (e != 0) return e > 0 ? FT_OK : FT_ERR_ABORTED;

    static wchar_t msg[MSG_MAX];
    wfmt(msg, MSG_MAX, L"Se borrará en el próximo reinicio, sin sobrescribir su contenido:");
    append_names(msg, MSG_MAX, paths);
    if (!td_confirm(L"¿Borrar al reiniciar?", msg, L"Borrar al reiniciar")) return FT_ERR_ABORTED;

    for (size_t i = 0; i < paths->n; i++) {
        int one = shred_schedule_delete(paths->v[i], opt);
        if (one == FT_OK) continue;
        rc = one;
        td_error(L"No se pudo programar el borrado", paths->v[i]);
    }
    if (rc == FT_OK) td_info(L"Borrado programado", L"Desaparecerá la próxima vez que reinicie el equipo.");
    return rc;
}

/* ---------------------------------------------------------------- bloqueos */

static int gui_unlock(const PathList* paths, Options* opt) {
    int e = maybe_elevate(L"gui-unlock", paths);
    if (e != 0) return e > 0 ? FT_OK : FT_ERR_ABORTED;
    priv_enable(SE_DEBUG_NAME);

    static wchar_t text[4096], msg[4300];
    FileList files;
    int n = 0;
    if (!list_paths(paths, &files)) return FT_ERR_NOTFOUND;
    int rc = locks_describe(&files, text, 4096, &n);
    if (rc != FT_OK) {
        td_error(L"No se pudieron consultar los bloqueos", paths->v[0]);
        return rc;
    }
    if (n == 0) {
        td_info(L"Sin bloqueos", text);
        return FT_OK;
    }
    wfmt(msg, 4300, L"Se perderán los cambios sin guardar en:\n\n%s", text);
    if (!td_confirm(L"¿Cerrar estos programas?", msg, L"Cerrar programas")) return FT_ERR_ABORTED;

    opt->assumeYes = true;
    opt->quiet = true;
    rc = locks_kill_holders(&files, opt);
    if (rc == FT_OK) td_info(L"Desbloqueado", paths->v[0]);
    else             td_error(L"Resultado parcial", L"Algunos programas no pudieron cerrarse o son críticos para Windows.");
    return rc;
}

static int gui_locks(const PathList* paths, Options* opt) {
    static wchar_t text[4096];
    FileList files;
    int n = 0;
    if (!list_paths(paths, &files)) return FT_ERR_NOTFOUND;
    int rc = locks_describe(&files, text, 4096, &n);
    filelist_free(&files);
    if (rc != FT_OK) {
        td_error(L"No se pudieron consultar los bloqueos", paths->v[0]);
        return rc;
    }
    if (n == 0) {
        td_info(L"Sin bloqueos", text);
        return FT_OK;
    }
    wchar_t main[96];
    wfmt(main, 96, n == 1 ? L"Un programa lo está usando" : L"%d programas lo están usando", n);
    if (td_show(main, text, TD_INFORMATION_ICON, L"Cerrar programas...", TDCBF_CLOSE_BUTTON))
        return gui_unlock(paths, opt);
    return FT_OK;
}

/* -------------------------------------------------------------------- kill */

static int gui_kill(const PathList* paths, Options* opt) {
    /* Un documento no es un proceso: lo útil es cerrar quien lo tiene abierto. */
    const wchar_t* path = paths->v[0];
    size_t len = wcslen(path);
    if (len < 4 || _wcsicmp(path + len - 4, L".exe") != 0) return gui_locks(paths, opt);

    int e = maybe_elevate(L"gui-kill", paths);
    if (e != 0) return e > 0 ? FT_OK : FT_ERR_ABORTED;
    priv_enable(SE_DEBUG_NAME);

    wchar_t msg[MAX_PATH + 160];
    wfmt(msg, MAX_PATH + 160,
         L"Se cerrarán a la fuerza todos los procesos llamados %s.\nSe perderán los cambios sin guardar.",
         path_base(path));
    if (!td_confirm(L"¿Forzar el cierre?", msg, L"Forzar cierre")) return FT_ERR_ABORTED;

    int rc = process_kill_by_name(path, opt->force);
    if (rc == FT_OK)
        td_info(L"Procesos finalizados", L"Los procesos coincidentes se cerraron.");
    else if (rc == FT_ERR_NOTFOUND)
        td_info(L"Sin coincidencias", L"No había procesos con ese nombre en ejecución.");
    else
        td_error(L"No se pudo completar", L"Algunos procesos no pudieron cerrarse o son críticos para Windows.");
    return rc;
}

/* ------------------------------------------------------------------- sumas */

/* Un archivo de sumas, o la carpeta que lo contiene. */
static int gui_check(const wchar_t* path) {
    static const wchar_t* NAMES[] = { L"SHA256SUMS", L"SHA256SUMS.txt", L"SHA512SUMS", L"SHA1SUMS", L"MD5SUMS",
                                      L"*.sha256", L"*.sha512", L"*.sha1", L"*.md5", L"*.sfv" };
    wchar_t file[FT_PATH_MAX];
    wfmt(file, FT_PATH_MAX, L"%s", path);
    if (is_dir(path)) {
        bool found = false;
        for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]) && !found; i++) {
            WIN32_FIND_DATAW fd;
            path_join(file, FT_PATH_MAX, path, NAMES[i]);
            HANDLE h = FindFirstFileW(file, &fd);
            if (h == INVALID_HANDLE_VALUE) continue;
            FindClose(h);
            path_join(file, FT_PATH_MAX, path, fd.cFileName);
            found = true;
        }
        if (!found) {
            td_info(L"No hay sumas que verificar",
                    L"La carpeta no contiene un archivo SHA256SUMS, .sha256, .md5 o similar.\n\n"
                    L"Puede crearlo con \"Calcular hashes\" y el botón Guardar.");
            return FT_ERR_NOTFOUND;
        }
    }
    PathList one = { 0 };
    if (!paths_add(&one, file)) return FT_ERR_INTERNAL;
    return gui_list_window(GUI_LIST_CHECK, &one);
}

/* -------------------------------------------------------------------- info */

static int gui_info(const wchar_t* path) {
    static wchar_t text[16384];
    bool marked;
    int rc = info_describe(path, text, 16384, &marked);
    if (rc != FT_OK) {
        td_error(L"No se pudo consultar el archivo", path);
        return rc;
    }
    if (td_show(path_base(path), text, TD_INFORMATION_ICON,
                marked ? L"Quitar marca de Internet" : NULL, TDCBF_CLOSE_BUTTON)) {
        rc = info_unblock(path);
        if (rc == FT_OK) td_info(L"Archivo desbloqueado", L"Windows ya no lo trata como descargado de Internet.");
        else             td_error(L"No se pudo quitar la marca", path);
    }
    return rc;
}

/* ------------------------------------------------------------- instalación */

/* Con --yes no muestra ventanas: el resultado es solo el código de salida. */
static int gui_setup(bool install, DesktopIcon desktop, const Options* opt) {
    bool silent = opt->assumeYes;
    wchar_t action[64];
    wfmt(action, 64, L"%s%s%s", install ? L"gui-install" : L"gui-uninstall", silent ? L" -y" : L"",
         desktop == DESKTOP_ADD ? L" desktop" : desktop == DESKTOP_REMOVE ? L" nodesktop" : L"");
    int e = maybe_elevate(action, NULL);
    if (e != 0) return e > 0 ? FT_OK : FT_ERR_ABORTED;

    wchar_t dir[FT_PATH_MAX], err[512];
    if (!setup_default_dir(dir, FT_PATH_MAX)) {
        if (!silent) td_error(L"No se pudo completar", L"No se encontró la carpeta Archivos de programa.");
        return FT_ERR_INTERNAL;
    }
    if (!install && !silent && !td_confirm(L"¿Desinstalar SystemShredder?",
                                L"Se quitará del menú contextual y se borrarán sus programas.", L"Desinstalar"))
        return FT_ERR_ABORTED;

    int rc = install ? setup_install(dir, desktop, err, 512) : setup_uninstall(dir, err, 512);
    if (rc == FT_OK) setup_send_to(dir, install);   /* accesorio: su fallo no impide instalar */
    if (silent) return rc;
    if (rc != FT_OK) td_error(install ? L"No se pudo instalar" : L"No se pudo desinstalar", err);
    else if (install)
        td_info(L"SystemShredder está instalado",
                L"Haga clic derecho sobre cualquier archivo o carpeta y elija SystemShredder.\n\n"
                L"En una consola nueva también dispone del comando ftool.");
    else td_info(L"SystemShredder se ha desinstalado", L"Ya no aparecerá en el menú contextual.");
    return rc;
}

/* ----------------------------------------------------------------- público */

static int gui_pick(const PathList* paths, Options* opt);

/* Pide los archivos con la ventana de Windows. */
static bool choose_files(PathList* paths) {
    bool uninit = SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED));
    IFileOpenDialog* dlg = NULL;
    IShellItemArray* items = NULL;
    DWORD count = 0;
    HRESULT hr = CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void**)&dlg);
    if (SUCCEEDED(hr)) hr = IFileOpenDialog_SetOptions(dlg, FOS_ALLOWMULTISELECT | FOS_FILEMUSTEXIST |
                                                            FOS_FORCEFILESYSTEM | FOS_NODEREFERENCELINKS);
    if (SUCCEEDED(hr)) hr = IFileOpenDialog_Show(dlg, NULL);
    if (SUCCEEDED(hr)) hr = IFileOpenDialog_GetResults(dlg, &items);
    if (SUCCEEDED(hr)) hr = IShellItemArray_GetCount(items, &count);
    for (DWORD i = 0; SUCCEEDED(hr) && i < count; i++) {
        IShellItem* item = NULL;
        PWSTR path = NULL;
        if (SUCCEEDED(IShellItemArray_GetItemAt(items, i, &item)) &&
            SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &path)))
            paths_add(paths, path);
        CoTaskMemFree(path);
        if (item) IShellItem_Release(item);
    }
    if (items) IShellItemArray_Release(items);
    if (dlg) IFileOpenDialog_Release(dlg);
    if (uninit) CoUninitialize();
    return paths->n > 0;
}

/* Ventana inicial. La versión portable solo ofrece elegir archivos. */
static int gui_home(Options* opt) {
    enum { BTN_INSTALL = 101, BTN_UNINSTALL, BTN_FILES };
    bool setup = setup_is_installer(), installed = setup_is_installed();
    TASKDIALOG_BUTTON buttons[3];
    UINT n = 0;
    if (!setup) {
        buttons[n].nButtonID = BTN_FILES;
        buttons[n++].pszButtonText = wtr(L"Elegir archivos\nPregunta qué hacer con ellos.");
    }
    if (setup_can_install()) {
        buttons[n].nButtonID = BTN_INSTALL;
        buttons[n++].pszButtonText = wtr(installed ? L"Actualizar o reparar\nVuelve a copiar los programas y a registrar el menú."
                                                   : L"Instalar\nAñade SystemShredder al menú del clic derecho.");
        if (installed) {
            buttons[n].nButtonID = BTN_UNINSTALL;
            buttons[n++].pszButtonText = wtr(L"Desinstalar\nLo quita del menú y borra sus programas.");
        }
    }
    TASKDIALOGCONFIG c; ZeroMemory(&c, sizeof c);
    c.cbSize = sizeof c;
    c.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_USE_COMMAND_LINKS;
    c.pszWindowTitle = WTITLE;
    c.pszMainInstruction = L"SystemShredder " FT_VERSION;
    c.pszContent = wtr(L"Hashes, verificación, borrado seguro y desbloqueo de archivos desde el clic derecho.");
    c.pszMainIcon = TD_SHIELD_ICON;
    c.pButtons = buttons;
    c.cButtons = n;
    c.nDefaultButton = buttons[0].nButtonID;
    c.dwCommonButtons = TDCBF_CLOSE_BUTTON;
    if (setup) {
        c.pszVerificationText = wtr(L"Crear un icono en el escritorio");
        if (setup_has_desktop_icon()) c.dwFlags |= TDF_VERIFICATION_FLAG_CHECKED;
        c.pszFooter = wtr(L"Licencia MIT, sin garantía.");
    }
    int pressed = 0;
    BOOL icon = FALSE;
    if (FAILED(TaskDialogIndirect(&c, &pressed, NULL, &icon))) return FT_ERR_INTERNAL;
    if (pressed == BTN_INSTALL)
        return gui_setup(true, !setup ? DESKTOP_KEEP : icon ? DESKTOP_ADD : DESKTOP_REMOVE, opt);
    if (pressed == BTN_UNINSTALL) return gui_setup(false, DESKTOP_KEEP, opt);
    if (pressed == BTN_FILES) {
        PathList paths = { 0 };
        if (choose_files(&paths)) return gui_pick(&paths, opt);
    }
    return FT_ERR_ABORTED;
}

static int run_action(const wchar_t* action, const PathList* paths, Options* opt) {
    const wchar_t* path = paths->v[0];
    if (wcscmp(action, L"gui-kill")  == 0) return gui_kill(paths, opt);
    if (wcscmp(action, L"gui-info")  == 0) return gui_info(path);
    if (wcscmp(action, L"gui-check") == 0) return gui_check(path);
    if (wcscmp(action, L"gui-verify") == 0)
        return verify_is_sums_file(path) ? gui_check(path) : gui_hash_window(path, true);
    if (wcscmp(action, L"gui-hash")   == 0)
        return paths->n == 1 && !is_dir(path) ? gui_hash_window(path, false)
                                              : gui_list_window(GUI_LIST_HASH, paths);
    if (wcscmp(action, L"gui-dupes")  == 0) return gui_list_window(GUI_LIST_DUPES, paths);
    if (wcscmp(action, L"gui-shred")  == 0) return gui_shred(paths, opt);
    if (wcscmp(action, L"gui-reboot") == 0) return gui_reboot(paths, opt);
    if (wcscmp(action, L"gui-locks")  == 0) return gui_locks(paths, opt);
    if (wcscmp(action, L"gui-unlock") == 0) return gui_unlock(paths, opt);
    gui_home(opt);
    return FT_ERR_USAGE;
}

/* Pregunta qué hacer con la selección; ofrece lo mismo que el menú contextual. */
static int gui_pick(const PathList* paths, Options* opt) {
    enum { ONE_FILE = 1, ONE_DIR = 2, FILES = 4, MIXED = 8, ANY = 15 };
    static const struct { int text; const wchar_t* action; int when; } A[] = {
        { IDS_HASH,     L"gui-hash",   ANY },
        { IDS_VERIFY,   L"gui-verify", ONE_FILE },
        { IDS_CHECK,    L"gui-check",  ONE_DIR },
        { IDS_DUPES,    L"gui-dupes",  ONE_DIR | MIXED },
        { IDS_INFO,     L"gui-info",   ONE_FILE },
        { IDS_LOCKS,    L"gui-locks",  ANY },
        { IDS_KILL,     L"gui-kill",   ONE_FILE },
        { IDS_REBOOT,   L"gui-reboot", ONE_FILE | FILES },
        { IDS_SHRED,    L"gui-shred",  ONE_FILE | FILES },
        { IDS_SHREDDIR, L"gui-shred",  ONE_DIR },
    };
    bool dirs = false;
    for (size_t i = 0; i < paths->n; i++) dirs |= is_dir(paths->v[i]);
    int kind = paths->n == 1 ? (dirs ? ONE_DIR : ONE_FILE) : dirs ? MIXED : FILES;

    enum { MAXB = sizeof(A) / sizeof(A[0]) };
    static wchar_t names[MAXB][64], msg[FT_PATH_MAX];
    TASKDIALOG_BUTTON b[MAXB];
    UINT n = 0;
    for (int i = 0; i < MAXB; i++) {
        if (!(A[i].when & kind)) continue;
        LoadStringW(GetModuleHandleW(NULL), (UINT)A[i].text, names[i], 64);
        b[n].nButtonID = BTN_ACTION + i;
        b[n++].pszButtonText = names[i];
    }
    if (paths->n == 1) wfmt(msg, FT_PATH_MAX, L"%s", paths->v[0]);
    else               wfmt(msg, FT_PATH_MAX, L"%llu elementos seleccionados", (unsigned long long)paths->n);

    TASKDIALOGCONFIG c; ZeroMemory(&c, sizeof c);
    c.cbSize = sizeof c;
    c.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_USE_COMMAND_LINKS_NO_ICON;
    c.pszWindowTitle = WTITLE;
    c.pszMainInstruction = wtr(L"¿Qué desea hacer?");
    c.pszContent = msg;
    c.pButtons = b;
    c.cButtons = n;
    c.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    c.nDefaultButton = IDCANCEL;
    int pressed = 0;
    if (FAILED(TaskDialogIndirect(&c, &pressed, NULL, NULL))) return FT_ERR_INTERNAL;
    if (pressed < BTN_ACTION || pressed >= BTN_ACTION + MAXB) return FT_ERR_ABORTED;
    return run_action(A[pressed - BTN_ACTION].action, paths, opt);
}

int gui_dispatch(const wchar_t* action, Options* opt) {
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS | ICC_LISTVIEW_CLASSES };
    InitCommonControlsEx(&icc);

    if (wcscmp(action, L"gui-install")   == 0) {
        const wchar_t* d = opt->ntargets ? opt->targets[0] : L"";
        return gui_setup(true, wcscmp(d, L"desktop") == 0 ? DESKTOP_ADD :
                               wcscmp(d, L"nodesktop") == 0 ? DESKTOP_REMOVE : DESKTOP_KEEP, opt);
    }
    if (wcscmp(action, L"gui-uninstall") == 0) return gui_setup(false, DESKTOP_KEEP, opt);

    PathList paths = { 0 };
    for (int i = 0; i < opt->ntargets; i++) {
        wchar_t full[FT_PATH_MAX], given[FT_PATH_MAX];
        /* "C:\\" entre comillas llega como C:" porque la barra escapa la comilla. */
        wfmt(given, FT_PATH_MAX, L"%s", opt->targets[i]);
        size_t len = wcslen(given);
        if (len && given[len - 1] == L'"') given[len - 1] = L'\\';
        DWORD n = GetFullPathNameW(given, FT_PATH_MAX, full, NULL);
        if (n && n < FT_PATH_MAX && opt->targets[i][0]) paths_add(&paths, full);
    }
    if (paths.n == 0) return gui_home(opt);

    /* Acciones que admiten varios: reunir antes toda la selección. */
    static const wchar_t* MULTI[] = { L"gui-pick", L"gui-hash", L"gui-dupes", L"gui-shred", L"gui-reboot", L"gui-locks" };
    for (size_t i = 0; i < sizeof(MULTI) / sizeof(MULTI[0]); i++)
        if (!opt->solo && paths.n == 1 && wcscmp(action, MULTI[i]) == 0 && !collect_paths(action, &paths))
            return FT_OK;
    return wcscmp(action, L"gui-pick") == 0 ? gui_pick(&paths, opt) : run_action(action, &paths, opt);
}
