/*
 * process.c - Implementación de la terminación de procesos (Unicode).
 */
#include <windows.h>
#include <tlhelp32.h>
#include <wchar.h>

#include "process.h"
#include "common.h"
#include "log.h"
#include "util.h"

int process_kill_by_pid(DWORD pid, const FILETIME* started, bool force) {
    if (pid == GetCurrentProcessId()) return FT_ERR_DENIED;
    HANDLE h = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE,
                           FALSE, pid);
    if (!h) {
        /* Windows responde "parámetro incorrecto" si el PID no existe. */
        if (GetLastError() == ERROR_INVALID_PARAMETER) {
            log_warn("No existe ningún proceso con PID %lu.", (unsigned long)pid);
            return FT_ERR_NOTFOUND;
        }
        log_warn("No se pudo abrir el proceso %lu (acceso denegado).", (unsigned long)pid);
        return FT_ERR_DENIED;
    }

    int rc = FT_ERR_DENIED;
    BOOL critical = FALSE;
    FILETIME created, x1, x2, x3;
    if (started && (!GetProcessTimes(h, &created, &x1, &x2, &x3) ||
                    CompareFileTime(&created, started) != 0)) {
        log_info("El proceso PID %lu ya había terminado.", (unsigned long)pid);
        rc = FT_OK;
    } else if (!force && (!IsProcessCritical(h, &critical) || critical)) {
        log_warn("Se omite el proceso crítico del sistema PID %lu (use --force para forzar).",
                 (unsigned long)pid);
    } else if (TerminateProcess(h, 1)) {
        WaitForSingleObject(h, 3000);
        log_info("Proceso PID %lu finalizado.", (unsigned long)pid);
        rc = FT_OK;
    } else {
        log_lasterror("TerminateProcess");
    }
    CloseHandle(h);
    return rc;
}

/* Deriva "nombre.exe" a partir de una ruta o nombre de proceso. */
static void derive_exe_name(const wchar_t* input, wchar_t* out, size_t count) {
    wfmt(out, count, L"%s", path_base(input));
    if (!wcschr(out, L'.')) wappend(out, count, L".exe");
}

int process_kill_by_name(const wchar_t* target, bool force) {
    wchar_t wanted[MAX_PATH];
    derive_exe_name(target, wanted, MAX_PATH);
    log_step("Buscando procesos: %s", u8(wanted));

    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) {
        log_lasterror("CreateToolhelp32Snapshot");
        return FT_ERR_INTERNAL;
    }

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    int found = 0, killed = 0;
    if (Process32FirstW(hSnap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, wanted) != 0) continue;
            if (pe.th32ProcessID == GetCurrentProcessId()) continue;
            found++;
            killed += process_kill_by_pid(pe.th32ProcessID, NULL, force) == FT_OK;
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);

    if (found == 0) {
        log_warn("No se encontraron procesos coincidentes.");
        return FT_ERR_NOTFOUND;
    }
    if (killed == found) {
        log_ok("%d proceso(s) finalizados.", killed);
        return FT_OK;
    }
    log_warn("%d de %d procesos finalizados.", killed, found);
    return killed ? FT_ERR_PARTIAL : FT_ERR_DENIED;
}
