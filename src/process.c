/*
 * process.c - Implementacion de la terminacion de procesos (Unicode).
 */
#include <windows.h>
#include <tlhelp32.h>
#include <wchar.h>

#include "process.h"
#include "common.h"
#include "log.h"
#include "util.h"

int process_kill_by_pid(DWORD pid) {
    HANDLE hProc = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    if (!hProc) {
        log_warn("No se pudo abrir el proceso %lu (acceso denegado).",
                 (unsigned long)pid);
        return 0;
    }
    int killed = 0;
    if (TerminateProcess(hProc, 1)) {
        log_info("Proceso PID %lu finalizado.", (unsigned long)pid);
        killed = 1;
    } else {
        log_lasterror("TerminateProcess");
    }
    CloseHandle(hProc);
    return killed;
}

/* Deriva "nombre.exe" a partir de una ruta o nombre de proceso. */
static void derive_exe_name(const wchar_t* input, wchar_t* out, size_t outCount) {
    const wchar_t* base = input;
    for (const wchar_t* p = input; *p; p++) {
        if (*p == L'\\' || *p == L'/') base = p + 1;
    }
    _snwprintf(out, outCount, L"%s", base);
    out[outCount - 1] = L'\0';

    if (wcschr(out, L'.') == NULL) {
        size_t len = wcslen(out);
        _snwprintf(out + len, outCount - len, L".exe");
        out[outCount - 1] = L'\0';
    }
}

int process_kill_by_name(const wchar_t* target) {
    wchar_t wanted[MAX_PATH];
    DWORD selfPid = GetCurrentProcessId();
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
            if (pe.th32ProcessID == selfPid) continue;  /* no suicidarse */
            found++;
            killed += process_kill_by_pid(pe.th32ProcessID);
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);

    if (found == 0) {
        log_info("No se encontraron procesos coincidentes.");
        return FT_ERR_NOTFOUND;
    }
    log_ok("%d de %d procesos finalizados.", killed, found);
    return (killed == found) ? FT_OK : FT_ERR_PARTIAL;
}
