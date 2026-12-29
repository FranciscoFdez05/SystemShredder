/*
 * shred.c - Sobrescritura segura y eliminación de archivos (Unicode).
 *
 * El núcleo (shred_execute) informa del avance mediante un callback, de modo
 * que la consola y la GUI reutilizan exactamente la misma lógica de borrado.
 */
#include <windows.h>
#include <aclapi.h>
#include <bcrypt.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "shred.h"
#include "filelist.h"
#include "lang.h"
#include "locks.h"
#include "log.h"
#include "privileges.h"
#include "safety.h"
#include "ui.h"
#include "util.h"

#define SHRED_BUFSIZE (4u * 1024u * 1024u)
#define MAX_STREAMS   64

static bool fill_random(void* buf, ULONG size) {
    return BCryptGenRandom(NULL, (PUCHAR)buf, size, BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0;
}

/* ------------------------------------------------------------ enlaces */

bool shred_is_link(const wchar_t* path) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(path, &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    FindClose(h);
    /* Los archivos de OneDrive también son "reparse points", pero no enlaces. */
    return (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
           IsReparseTagNameSurrogate(fd.dwReserved0);
}

DWORD shred_link_count(const wchar_t* path) {
    DWORD n = 1;
    BY_HANDLE_FILE_INFORMATION bi;
    HANDLE h = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        if (GetFileInformationByHandle(h, &bi)) n = bi.nNumberOfLinks;
        CloseHandle(h);
    }
    return n;
}

/* ------------------------------------------------------------ permisos */

/* Toma posesión y concede control total a Administradores (API nativa). */
static void take_ownership(const wchar_t* path) {
    priv_enable(SE_TAKE_OWNERSHIP_NAME);
    priv_enable(SE_RESTORE_NAME);

    BYTE sid[SECURITY_MAX_SID_SIZE];
    DWORD sidLen = sizeof sid;
    if (!CreateWellKnownSid(WinBuiltinAdministratorsSid, NULL, sid, &sidLen)) return;
    SetNamedSecurityInfoW((LPWSTR)path, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION,
                          sid, NULL, NULL, NULL);

    PACL oldAcl = NULL, newAcl = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    if (GetNamedSecurityInfoW((LPWSTR)path, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
                              NULL, NULL, &oldAcl, NULL, &sd) != ERROR_SUCCESS) return;
    EXPLICIT_ACCESSW ea; ZeroMemory(&ea, sizeof ea);
    ea.grfAccessPermissions = FILE_ALL_ACCESS;
    ea.grfAccessMode = SET_ACCESS;   /* sustituye también denegaciones previas */
    ea.grfInheritance = NO_INHERITANCE;
    ea.Trustee.TrusteeForm = TRUSTEE_IS_SID;
    ea.Trustee.ptstrName = (LPWSTR)sid;
    if (SetEntriesInAclW(1, &ea, oldAcl, &newAcl) == ERROR_SUCCESS) {
        SetNamedSecurityInfoW((LPWSTR)path, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
                              NULL, NULL, newAcl, NULL);
        LocalFree(newAcl);
    }
    LocalFree(sd);
}

/* Garantiza el acceso de escritura; solo altera los permisos si hace falta. */
static void ensure_access(const wchar_t* path) {
    SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    HANDLE h = CreateFileW(path, GENERIC_WRITE | DELETE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return; }
    if (GetLastError() == ERROR_ACCESS_DENIED) {
        take_ownership(path);
        SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    }
}

/* ------------------------------------------------------- sobrescritura */

typedef struct {
    ShredProgressCb cb;
    void*           ctx;
    LONGLONG        done, total;
    ULONGLONG       t0, last;
} Progress;

static void advance(Progress* p, DWORD bytes, bool verifying) {
    p->done += bytes;
    ULONGLONG now = GetTickCount64();
    if (!p->cb || now - p->last < 40) return;
    p->last = now;
    double secs = (double)(now - p->t0) / 1000.0;
    p->cb(p->ctx, (double)p->done / (double)p->total,
          secs > 0.0 ? ((double)p->done / 1e6) / secs : 0.0, verifying);
}

/* Relee el flujo sin la caché de Windows, para comprobar el disco real. */
static bool stream_is_zero(const wchar_t* path, LONGLONG size, uint8_t* buf, Progress* prog) {
    HANDLE h = CreateFileW(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    LONGLONG seen = 0;
    while (ok && seen < size) {
        DWORD got = 0;
        if (!ReadFile(h, buf, SHRED_BUFSIZE, &got, NULL) || got == 0) { ok = false; break; }
        ok = buf[0] == 0 && memcmp(buf, buf + 1, got - 1) == 0;
        seen += got;
        advance(prog, got, true);
    }
    CloseHandle(h);
    return ok;
}

/* Sobrescribe un flujo; lo verifica si procede y lo trunca a cero. */
static bool wipe_stream(const wchar_t* path, LONGLONG size, const Options* opt,
                        uint8_t* buf, Progress* prog, bool* verified, DWORD* error) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                           FILE_FLAG_WRITE_THROUGH | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (h == INVALID_HANDLE_VALUE) { *error = GetLastError(); return false; }

    LARGE_INTEGER zero; zero.QuadPart = 0;
    bool ok = true;
    for (int p = 0; p < opt->passes && ok; p++) {
        bool zeroPass = (p == opt->passes - 1);   /* la última siempre es de ceros */
        if (zeroPass) memset(buf, 0, SHRED_BUFSIZE);
        ok = SetFilePointerEx(h, zero, NULL, FILE_BEGIN) != 0;
        for (LONGLONG left = size; ok && left > 0; ) {
            DWORD chunk = left < (LONGLONG)SHRED_BUFSIZE ? (DWORD)left : SHRED_BUFSIZE;
            DWORD written = 0;
            ok = (zeroPass || fill_random(buf, chunk)) &&
                 WriteFile(h, buf, chunk, &written, NULL) && written == chunk;
            left -= written;
            advance(prog, written, false);
        }
        ok = ok && FlushFileBuffers(h);
    }
    if (!ok) *error = GetLastError();
    CloseHandle(h);
    if (!ok) return false;

    if (opt->verify && !stream_is_zero(path, size, buf, prog)) *verified = false;

    /* Truncar para no dejar constancia del tamaño original. */
    h = CreateFileW(path, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    return true;
}

/* Sobrescribe el contenido y todos los flujos alternativos (ADS). */
static bool overwrite_all(const wchar_t* path, const Options* opt,
                          ShredProgressCb cb, void* ctx, ShredResult* res) {
    typedef struct { wchar_t name[MAX_PATH + 36]; LONGLONG size; } Stream;
    Stream* st = (Stream*)calloc(MAX_STREAMS, sizeof(Stream));
    uint8_t* buf = (uint8_t*)VirtualAlloc(NULL, SHRED_BUFSIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    bool ok = false;
    if (!st || !buf) { res->error = ERROR_OUTOFMEMORY; goto done; }

    int n = 0;
    bool tooMany = false;
    LONGLONG bytes = 0;
    WIN32_FIND_STREAM_DATA sd;
    HANDLE h = FindFirstStreamW(path, FindStreamInfoStandard, &sd, 0);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (n == MAX_STREAMS) { tooMany = true; break; }
            wfmt(st[n].name, MAX_PATH + 36, L"%s", sd.cStreamName);
            st[n].size = sd.StreamSize.QuadPart;
            bytes += st[n++].size;
        } while (FindNextStreamW(h, &sd));
        FindClose(h);
    } else {
        /* FAT/exFAT/red: sin flujos alternativos, solo el contenido. */
        DWORD err = GetLastError();
        WIN32_FILE_ATTRIBUTE_DATA fa;
        if (!GetFileAttributesExW(path, GetFileExInfoStandard, &fa)) { res->error = GetLastError(); goto done; }
        if (err != ERROR_HANDLE_EOF) {
            st[0].size = ((LONGLONG)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
            bytes = st[0].size;
            n = 1;
        }
    }

    Progress prog = { cb, ctx, 0, bytes * (opt->passes + (opt->verify ? 1 : 0)), GetTickCount64(), 0 };
    if (prog.total <= 0) prog.total = 1;
    res->verified = opt->verify;
    ok = !tooMany;
    if (tooMany) res->error = ERROR_TOO_MANY_NAMES;
    for (int i = 0; i < n; i++) {
        if (st[i].size == 0) continue;
        wchar_t full[FT_PATH_MAX];
        wfmt(full, FT_PATH_MAX, L"%s%s", path, st[i].name);
        if (!wipe_stream(full, st[i].size, opt, buf, &prog, &res->verified, &res->error)) ok = false;
    }
    if (!ok) res->verified = false;
    res->secs = (double)(GetTickCount64() - prog.t0) / 1000.0;
    if (cb) cb(ctx, 1.0, 0.0, opt->verify);

done:
    free(st);
    if (buf) VirtualFree(buf, 0, MEM_RELEASE);
    return ok;
}

/* ---------------------------------------------------------- eliminación */

/* Renombra a un nombre aleatorio; deja la ruta vigente en 'current'. */
static void obscure_name(const wchar_t* path, wchar_t* current, size_t count) {
    wfmt(current, count, L"%s", path);
    uint64_t r;
    if (!fill_random(&r, sizeof r)) return;
    wchar_t rnd[FT_PATH_MAX];
    wfmt(rnd, FT_PATH_MAX, L"%.*s%016llx", (int)(path_base(path) - path), path, (unsigned long long)r);
    if (MoveFileW(path, rnd)) wfmt(current, count, L"%s", rnd);
}

int shred_execute(const wchar_t* path, const Options* opt,
                  ShredProgressCb cb, void* ctx, ShredResult* res) {
    ZeroMemory(res, sizeof *res);

    /* De un enlace se borra solo el enlace; su destino no se toca. */
    if (shred_is_link(path)) {
        if (DeleteFileW(path)) return FT_OK;
        res->error = GetLastError();
        return ft_from_win32(res->error);
    }

    ensure_access(path);
    if (opt->passes > 0) res->overwritten = overwrite_all(path, opt, cb, ctx, res);

    wchar_t current[FT_PATH_MAX];
    obscure_name(path, current, FT_PATH_MAX);
    if (!DeleteFileW(current)) {
        res->error = GetLastError();
        if (!MoveFileExW(current, NULL, MOVEFILE_DELAY_UNTIL_REBOOT)) return FT_ERR_DENIED;
        res->onReboot = true;
    }
    if (opt->passes > 0 && (!res->overwritten || (opt->verify && !res->verified)))
        return FT_ERR_PARTIAL;
    return FT_OK;
}

/* --------------------------------------------------------- comando 'shred' */

static void console_progress(void* ctx, double frac, double mbps, bool verifying) {
    (void)ctx;
    ui_progress(verifying ? "verify" : "shred", frac, mbps);
}

/* Destruye un archivo ya confirmado y sin bloqueos, informando del resultado. */
static int shred_one(const wchar_t* path, const Options* opt) {
    log_step("Destruyendo: %s", u8(path));
    ShredResult r;
    int rc = shred_execute(path, opt, console_progress, NULL, &r);
    ui_progress_end();

    if (opt->passes > 0 && r.overwritten)
        log_info("Sobrescrito en %d pasada(s)%s (%.2f s).", opt->passes,
                 r.verified ? tr(", verificado en disco") : "", r.secs);
    if (rc == FT_ERR_DENIED || rc == FT_ERR_NOTFOUND || rc == FT_ERR_INTERNAL) {
        SetLastError(r.error);
        log_lasterror("No se pudo eliminar el archivo");
    } else if (rc == FT_ERR_PARTIAL) {
        if (r.overwritten) log_warn("Eliminado, pero la verificación de la sobrescritura falló.");
        else log_warn("Eliminado SIN sobrescribir por completo (código %lu): podría ser recuperable.",
                      (unsigned long)r.error);
    } else {
        log_ok("Archivo destruido.");
    }
    if (r.onReboot) log_warn("Sigue en uso: desaparecerá al reiniciar el equipo.");
    return rc;
}

bool shred_remove_tree(const wchar_t* dir) {
    if (wcslen(dir) + MAX_PATH + 2 >= FT_PATH_MAX) return false;
    wchar_t* path = (wchar_t*)malloc(FT_PATH_MAX * sizeof(wchar_t));
    if (!path) return false;

    bool ok = true;
    WIN32_FIND_DATAW fd;
    path_join(path, FT_PATH_MAX, dir, L"*");
    HANDLE h = FindFirstFileW(path, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
                wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            path_join(path, FT_PATH_MAX, dir, fd.cFileName);
            bool link = (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
                        IsReparseTagNameSurrogate(fd.dwReserved0);
            /* De una unión se quita solo la unión, no su destino. */
            if (!(link ? RemoveDirectoryW(path) != 0 : shred_remove_tree(path))) ok = false;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    free(path);
    SetFileAttributesW(dir, FILE_ATTRIBUTE_NORMAL);
    return RemoveDirectoryW(dir) && ok;
}

int shred_check_target(const wchar_t* path, const Options* opt) {
    DWORD attr = GetFileAttributesW(path);
    if (attr == INVALID_FILE_ATTRIBUTES) return FT_ERR_NOTFOUND;
    if (safety_is_protected_path(path) && !opt->force) return FT_ERR_DENIED;
    if ((attr & FILE_ATTRIBUTE_DIRECTORY) && shred_is_link(path)) return FT_ERR_USAGE;
    return FT_OK;
}

static int shred_target(const wchar_t* path, const Options* opt) {
    int rc = shred_check_target(path, opt);
    if (rc == FT_ERR_NOTFOUND)
        log_err("El archivo no existe o es inaccesible: %s", u8(path));
    else if (rc == FT_ERR_DENIED)
        log_err("Ruta protegida del sistema: %s (use --force bajo su responsabilidad).", u8(path));
    else if (rc == FT_ERR_USAGE)
        log_err("Es un enlace a otra carpeta; no se destruirá su contenido: %s", u8(path));
    if (rc != FT_OK) return rc;

    bool dir = (GetFileAttributesW(path) & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (dir && !opt->recursive) {
        log_err("Es una carpeta; use --recursive para destruir todo su contenido: %s", u8(path));
        return FT_ERR_USAGE;
    }

    wchar_t full[FT_PATH_MAX];
    DWORD n = GetFullPathNameW(path, FT_PATH_MAX, full, NULL);
    if (n == 0 || n >= FT_PATH_MAX) return FT_ERR_USAGE;

    FileList l; ZeroMemory(&l, sizeof l);
    rc = filelist_add(&l, full);
    if (rc == FT_OK && l.failed) {
        log_err("No se pudo recorrer toda la carpeta; no se ha borrado nada.");
        rc = FT_ERR_DENIED;
    }
    if (rc != FT_OK) goto done;

    char msg[256];
    if (dir) {
        char sz[32];
        ui_human_size(l.bytes, sz, sizeof sz);
        snprintf(msg, sizeof msg, tr("Se destruirá la carpeta con sus %llu archivo(s) (%s)"),
                 (unsigned long long)l.count, sz);
    } else {
        bool link = l.items[0].link;
        DWORD links = link ? 1 : shred_link_count(full);
        if (links > 1)
            log_warn("El archivo tiene %lu nombres (enlaces duros): se destruirá el contenido de todos.",
                     (unsigned long)links);
        snprintf(msg, sizeof msg, "%s", tr(link ? "Se eliminará el enlace (su destino no se toca)"
                                                : "Se destruirá de forma permanente"));
    }
    if (!safety_confirm(opt, msg, full) ||
        ((dir || !l.items[0].link) && locks_kill_holders(&l, opt) == FT_ERR_ABORTED)) {
        log_info("Operación cancelada por el usuario.");
        rc = FT_ERR_ABORTED;
        goto done;
    }

    if (!dir) { rc = shred_one(full, opt); goto done; }
    size_t bad = 0;
    for (size_t i = 0; i < l.count; i++) bad += shred_one(l.items[i].path, opt) != FT_OK;
    bool removed = shred_remove_tree(full);
    if (bad)      log_warn("%llu archivo(s) con incidencias.", (unsigned long long)bad);
    if (!removed) log_warn("La carpeta no se pudo eliminar por completo.");
    if (bad || !removed) rc = FT_ERR_PARTIAL;
    else log_ok("Carpeta destruida: %llu archivo(s).", (unsigned long long)l.count);

done:
    filelist_free(&l);
    return rc;
}

int shred_schedule_delete(const wchar_t* path, const Options* opt) {
    int rc = shred_check_target(path, opt);
    if (rc != FT_OK) return rc;
    /* Windows solo borra así carpetas vacías: se limita a archivos. */
    if (GetFileAttributesW(path) & FILE_ATTRIBUTE_DIRECTORY) return FT_ERR_USAGE;
    if (MoveFileExW(path, NULL, MOVEFILE_DELAY_UNTIL_REBOOT)) return FT_OK;
    return ft_from_win32(GetLastError());
}

int shred_reboot_command(const Options* opt) {
    int ok = 0, last = FT_OK;
    for (int i = 0; i < opt->ntargets; i++) {
        const wchar_t* path = opt->targets[i];
        int rc = shred_check_target(path, opt);
        if (rc == FT_OK && !safety_confirm(opt, "Se borrará en el próximo reinicio (sin sobrescribir)", path)) {
            log_info("Operación cancelada por el usuario.");
            rc = FT_ERR_ABORTED;
        } else {
            rc = shred_schedule_delete(path, opt);
            if (rc == FT_OK)                log_ok("Se borrará al reiniciar: %s", u8(path));
            else if (rc == FT_ERR_NOTFOUND) log_err("El archivo no existe o es inaccesible: %s", u8(path));
            else if (rc == FT_ERR_USAGE)    log_err("Solo se pueden programar archivos, no carpetas: %s", u8(path));
            else log_err("No se pudo programar; es una ruta protegida o falta ser administrador: %s", u8(path));
        }
        if (rc == FT_OK) ok++;
        else             last = rc;
    }
    if (last == FT_OK) return FT_OK;
    return ok ? FT_ERR_PARTIAL : last;
}

int shred_command(const Options* opt) {
    int ok = 0, last = FT_OK;
    for (int i = 0; i < opt->ntargets; i++) {
        int rc = shred_target(opt->targets[i], opt);
        if (rc == FT_OK) ok++;
        else             last = rc;
    }
    if (last == FT_OK) return FT_OK;
    return ok ? FT_ERR_PARTIAL : last;
}
