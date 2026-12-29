/*
 * locks.c - Implementación de la detección de bloqueos (Restart Manager).
 */
#include <windows.h>
#include <restartmanager.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include "locks.h"
#include "process.h"
#include "safety.h"
#include "lang.h"
#include "log.h"
#include "util.h"

#define RM_CHUNK 500   /* archivos por sesión de Restart Manager */

typedef struct { RM_PROCESS_INFO* v; UINT n, cap; } Lockers;

static bool add_lockers(Lockers* l, const RM_PROCESS_INFO* infos, UINT n) {
    for (UINT i = 0; i < n; i++) {
        bool seen = false;
        for (UINT k = 0; k < l->n && !seen; k++)
            seen = l->v[k].Process.dwProcessId == infos[i].Process.dwProcessId;
        if (seen) continue;
        if (l->n == l->cap) {
            UINT cap = l->cap ? l->cap * 2 : 16;
            RM_PROCESS_INFO* p = (RM_PROCESS_INFO*)realloc(l->v, cap * sizeof *p);
            if (!p) return false;
            l->v = p;
            l->cap = cap;
        }
        l->v[l->n++] = infos[i];
    }
    return true;
}

static int query_chunk(LPCWSTR* files, UINT count, Lockers* out) {
    DWORD session = 0;
    WCHAR key[CCH_RM_SESSION_KEY + 1] = {0};
    if (RmStartSession(&session, 0, key) != ERROR_SUCCESS) return FT_ERR_INTERNAL;

    int rc = FT_ERR_INTERNAL;
    RM_PROCESS_INFO* infos = NULL;
    if (RmRegisterResources(session, count, files, 0, NULL, 0, NULL) == ERROR_SUCCESS) {
        /* La lista puede crecer entre llamadas: reintentar con más capacidad. */
        UINT cap = 0;
        for (int attempt = 0; attempt < 8; attempt++) {
            UINT needed = 0, have = cap;
            DWORD reason = 0;
            DWORD r = RmGetList(session, &needed, &have, infos, &reason);
            if (r == ERROR_SUCCESS) { if (add_lockers(out, infos, have)) rc = FT_OK; break; }
            if (r != ERROR_MORE_DATA) break;
            cap = needed + 8;
            free(infos);
            infos = (RM_PROCESS_INFO*)calloc(cap, sizeof *infos);
            if (!infos) break;
        }
    }
    free(infos);
    RmEndSession(session);
    return rc;
}

/* Obtiene los procesos, sin repetir, que bloquean los archivos.
 * 'out->v' se libera con free(). */
static int enum_lockers(const FileList* files, Lockers* out) {
    ZeroMemory(out, sizeof *out);
    static LPCWSTR chunk[RM_CHUNK];
    int rc = FT_OK;
    for (size_t i = 0; i < files->count && rc == FT_OK; ) {
        UINT n = 0;
        for (; i < files->count && n < RM_CHUNK; i++) chunk[n++] = files->items[i].path;
        rc = query_chunk(chunk, n, out);
    }
    if (rc != FT_OK) { free(out->v); ZeroMemory(out, sizeof *out); }
    return rc;
}

static const wchar_t* app_type_name(RM_APP_TYPE t) {
    switch (t) {
        case RmMainWindow:  return wtr(L"app con ventana");
        case RmOtherWindow: return wtr(L"app (otra ventana)");
        case RmService:     return wtr(L"servicio");
        case RmExplorer:    return wtr(L"Explorador");
        case RmConsole:     return wtr(L"consola");
        case RmCritical:    return wtr(L"proceso crítico");
        default:            return wtr(L"desconocido");
    }
}

static void print_lockers(const RM_PROCESS_INFO* infos, UINT n) {
    for (UINT i = 0; i < n; i++)
        printf("    PID %-6lu  %-18s  %s\n",
               (unsigned long)infos[i].Process.dwProcessId,
               u8(app_type_name(infos[i].ApplicationType)), u8(infos[i].strAppName));
    fflush(stdout);
}

int locks_describe(const FileList* files, wchar_t* out, size_t outCount, int* outLockers) {
    if (outCount) out[0] = L'\0';
    *outLockers = 0;

    Lockers l;
    int rc = enum_lockers(files, &l);
    if (rc != FT_OK) return rc;

    *outLockers = (int)l.n;
    if (l.n == 0) wfmt(out, outCount, L"Ningún programa lo está usando.");
    for (UINT i = 0; i < l.n; i++)
        wappend(out, outCount, L"• %s  (PID %lu, %s)\n", l.v[i].strAppName,
                (unsigned long)l.v[i].Process.dwProcessId, app_type_name(l.v[i].ApplicationType));
    free(l.v);
    return FT_OK;
}

int locks_kill_holders(const FileList* files, const Options* opt) {
    Lockers l;
    int rc = enum_lockers(files, &l);
    if (rc != FT_OK) return rc;
    if (l.n == 0) return FT_OK;

    if (!opt->quiet) {
        log_step("%u proceso(s) lo bloquean:", l.n);
        print_lockers(l.v, l.n);
    }
    if (!safety_confirm(opt, "Se cerrarán los procesos que bloquean", files->items[0].path)) {
        free(l.v);
        return FT_ERR_ABORTED;
    }

    UINT killed = 0;
    for (UINT i = 0; i < l.n; i++) {
        const RM_PROCESS_INFO* p = &l.v[i];
        if (p->ApplicationType == RmCritical && !opt->force) {
            log_warn("Se omite el proceso crítico PID %lu (%s).",
                     (unsigned long)p->Process.dwProcessId, u8(p->strAppName));
            continue;
        }
        killed += process_kill_by_pid(p->Process.dwProcessId, &p->Process.ProcessStartTime, opt->force) == FT_OK;
    }
    free(l.v);
    if (killed == l.n) return FT_OK;
    return killed ? FT_ERR_PARTIAL : FT_ERR_DENIED;
}

static int list_targets(const Options* opt, FileList* files) {
    ZeroMemory(files, sizeof *files);
    for (int i = 0; i < opt->ntargets; i++) {
        int rc = filelist_add(files, opt->targets[i]);
        if (rc == FT_OK) continue;
        log_err("El archivo no existe o es inaccesible: %s", u8(opt->targets[i]));
        filelist_free(files);
        return rc;
    }
    if (files->failed) log_warn("Algunos archivos o carpetas no se pudieron leer.");
    return FT_OK;
}

int locks_command(const Options* opt) {
    FileList files;
    int rc = list_targets(opt, &files);
    if (rc != FT_OK) return rc;

    Lockers l;
    rc = enum_lockers(&files, &l);
    if (rc != FT_OK)   log_err("No se pudieron consultar los bloqueos.");
    else if (l.n == 0) log_ok("Ningún programa lo está usando.");
    else {
        log_step("%u proceso(s) lo bloquean:", l.n);
        print_lockers(l.v, l.n);
    }
    free(l.v);
    filelist_free(&files);
    return rc;
}

int locks_unlock_command(const Options* opt) {
    FileList files;
    int rc = list_targets(opt, &files);
    if (rc != FT_OK) return rc;
    rc = locks_kill_holders(&files, opt);
    if (rc == FT_OK)                log_ok("Sin bloqueos.");
    else if (rc == FT_ERR_ABORTED)  log_info("Operación cancelada por el usuario.");
    else if (rc == FT_ERR_INTERNAL) log_err("No se pudieron consultar los bloqueos.");
    else                            log_err("Algunos procesos no pudieron cerrarse.");
    filelist_free(&files);
    return rc;
}
