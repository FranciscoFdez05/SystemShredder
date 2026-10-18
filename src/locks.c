/*
 * locks.c - Implementacion de la deteccion de bloqueos (Restart Manager).
 */
#include <windows.h>
#include <restartmanager.h>
#include <stdio.h>
#include <wchar.h>

#include "locks.h"
#include "process.h"
#include "safety.h"
#include "log.h"
#include "util.h"

#define FT_MAX_LOCKERS 64

/* Rellena 'infos' con los procesos que bloquean 'path'.
 * A la entrada '*pCount' es la capacidad del array; a la salida, el numero
 * real de procesos encontrados. */
static int enum_lockers(const wchar_t* path, RM_PROCESS_INFO* infos, UINT* pCount) {
    DWORD session = 0;
    WCHAR key[CCH_RM_SESSION_KEY + 1] = {0};

    if (RmStartSession(&session, 0, key) != ERROR_SUCCESS)
        return FT_ERR_INTERNAL;

    int rc = FT_ERR_INTERNAL;
    LPCWSTR files[1] = { path };

    if (RmRegisterResources(session, 1, files, 0, NULL, 0, NULL) != ERROR_SUCCESS)
        goto done;

    UINT needed = 0, have = 0;
    DWORD reason = 0;

    /* Primera llamada para conocer cuantos procesos hay. */
    DWORD r = RmGetList(session, &needed, &have, NULL, &reason);
    if (r != ERROR_SUCCESS && r != ERROR_MORE_DATA) goto done;

    if (needed == 0) { *pCount = 0; rc = FT_OK; goto done; }

    UINT cap = (needed < *pCount) ? needed : *pCount;
    have = cap;
    r = RmGetList(session, &needed, &have, infos, &reason);
    if (r == ERROR_SUCCESS || r == ERROR_MORE_DATA) {
        *pCount = (have < cap) ? have : cap;
        rc = FT_OK;
    }

done:
    RmEndSession(session);
    return rc;
}

static const char* app_type_name(RM_APP_TYPE t) {
    switch (t) {
        case RmUnknownApp:  return "desconocido";
        case RmMainWindow:  return "app con ventana";
        case RmOtherWindow: return "app (otra ventana)";
        case RmService:     return "servicio";
        case RmExplorer:    return "Explorador";
        case RmConsole:     return "consola";
        case RmCritical:    return "proceso critico";
        default:            return "?";
    }
}

static const wchar_t* app_type_namew(RM_APP_TYPE t) {
    switch (t) {
        case RmUnknownApp:  return L"desconocido";
        case RmMainWindow:  return L"app con ventana";
        case RmOtherWindow: return L"app (otra ventana)";
        case RmService:     return L"servicio";
        case RmExplorer:    return L"Explorador";
        case RmConsole:     return L"consola";
        case RmCritical:    return L"proceso critico";
        default:            return L"?";
    }
}

int locks_describe(const wchar_t* path, wchar_t* out, size_t outCount, int* outLockers) {
    if (outCount) out[0] = L'\0';
    if (outLockers) *outLockers = 0;

    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
        return FT_ERR_NOTFOUND;

    RM_PROCESS_INFO infos[FT_MAX_LOCKERS];
    UINT n = FT_MAX_LOCKERS;
    if (enum_lockers(path, infos, &n) != FT_OK)
        return FT_ERR_INTERNAL;

    if (outLockers) *outLockers = (int)n;
    if (n == 0) {
        _snwprintf(out, outCount, L"Ningun proceso mantiene bloqueado el archivo.");
        out[outCount - 1] = L'\0';
        return FT_OK;
    }

    size_t used = 0;
    for (UINT i = 0; i < n && used < outCount; i++) {
        int w = _snwprintf(out + used, outCount - used,
                           L"\x2022 PID %lu  (%ls)  %ls\n",
                           (unsigned long)infos[i].Process.dwProcessId,
                           app_type_namew(infos[i].ApplicationType),
                           infos[i].strAppName);
        if (w < 0) break;
        used += (size_t)w;
    }
    out[outCount - 1] = L'\0';
    return FT_OK;
}

int locks_show(const wchar_t* path) {
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
        log_err("El archivo no existe o es inaccesible: %s", u8(path));
        return FT_ERR_NOTFOUND;
    }

    RM_PROCESS_INFO infos[FT_MAX_LOCKERS];
    UINT n = FT_MAX_LOCKERS;
    if (enum_lockers(path, infos, &n) != FT_OK) {
        log_err("No se pudo consultar los bloqueos del archivo.");
        return FT_ERR_INTERNAL;
    }
    if (n == 0) {
        log_ok("Ningun proceso mantiene bloqueado: %s", u8(path));
        return FT_OK;
    }

    log_step("%u proceso(s) bloquean: %s", n, u8(path));
    for (UINT i = 0; i < n; i++) {
        log_info("PID %-6lu  %-18s  %s",
                 (unsigned long)infos[i].Process.dwProcessId,
                 app_type_name(infos[i].ApplicationType),
                 u8(infos[i].strAppName));
    }
    return FT_OK;
}

int locks_kill_holders(const wchar_t* path, const Options* opt) {
    RM_PROCESS_INFO infos[FT_MAX_LOCKERS];
    UINT n = FT_MAX_LOCKERS;
    if (enum_lockers(path, infos, &n) != FT_OK) {
        log_warn("No se pudo consultar los bloqueos; se continuara igualmente.");
        return FT_OK;  /* no es fatal para el shred */
    }
    if (n == 0) {
        log_info("Ningun proceso bloquea el archivo.");
        return FT_OK;
    }

    log_step("%u proceso(s) bloquean el archivo:", n);
    for (UINT i = 0; i < n; i++) {
        log_info("PID %-6lu  %-18s  %s",
                 (unsigned long)infos[i].Process.dwProcessId,
                 app_type_name(infos[i].ApplicationType),
                 u8(infos[i].strAppName));
    }

    if (!safety_confirm(opt, "Cerrar los procesos que bloquean el archivo", path)) {
        log_info("No se cerraran los procesos bloqueantes.");
        return FT_OK;
    }

    DWORD selfPid = GetCurrentProcessId();
    for (UINT i = 0; i < n; i++) {
        DWORD pid = infos[i].Process.dwProcessId;
        if (pid == selfPid) continue;
        if (infos[i].ApplicationType == RmCritical) {
            log_warn("Se omite el proceso critico PID %lu (%s).",
                     (unsigned long)pid, u8(infos[i].strAppName));
            continue;
        }
        process_kill_by_pid(pid);
    }
    return FT_OK;
}
