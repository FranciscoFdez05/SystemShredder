/*
 * shred.c - Sobrescritura segura y eliminacion de archivos (Unicode).
 *
 * El nucleo (shred_overwrite) reporta el avance mediante un callback, de modo
 * que tanto la consola (barra VT) como la GUI (ventana con barra) reutilizan
 * exactamente la misma logica de borrado.
 */
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <wchar.h>

#include "shred.h"
#include "locks.h"
#include "safety.h"
#include "log.h"
#include "ui.h"
#include "util.h"

#define FT_SHRED_BUFSIZE (4u * 1024u * 1024u)  /* 4 MiB por escritura */

static uint64_t xorshift64(uint64_t* state) {
    uint64_t x = *state;
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    *state = x;
    return x;
}

static void fill_random(void* buf, size_t size, uint64_t* state) {
    uint64_t* p = (uint64_t*)buf;
    size_t words = size / sizeof(uint64_t);
    for (size_t i = 0; i < words; i++) p[i] = xorshift64(state);
    size_t rest = size - words * sizeof(uint64_t);
    if (rest) {
        uint64_t last = xorshift64(state);
        memcpy((uint8_t*)buf + words * sizeof(uint64_t), &last, rest);
    }
}

bool shred_overwrite(const wchar_t* path, const Options* opt,
                     ShredProgressCb cb, void* ctx,
                     bool* outVerified, double* outSecs) {
    if (outVerified) *outVerified = false;
    if (outSecs) *outSecs = 0.0;

    HANDLE hFile = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, NULL,
                               OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH |
                               FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        return false;

    LARGE_INTEGER size;
    if (!GetFileSizeEx(hFile, &size) || size.QuadPart == 0) {
        CloseHandle(hFile);
        return true;  /* nada que sobrescribir */
    }

    uint8_t* buf = (uint8_t*)VirtualAlloc(NULL, FT_SHRED_BUFSIZE,
                                          MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!buf) { CloseHandle(hFile); return false; }

    uint64_t state = (uint64_t)GetTickCount64() ^ 0x9E3779B97F4A7C15ull;
    if (state == 0) state = 0x1234567890ABCDEFull;

    LONGLONG totalWork = size.QuadPart * opt->passes;
    if (opt->verify) totalWork += size.QuadPart;
    if (totalWork <= 0) totalWork = 1;
    LONGLONG done = 0;
    ULONGLONG t0 = GetTickCount64();
    ULONGLONG lastCb = 0;
    bool ok = true;
    LARGE_INTEGER zero; zero.QuadPart = 0;

    for (int p = 0; p < opt->passes && ok; p++) {
        bool zeroPass = (p == opt->passes - 1);
        if (zeroPass) memset(buf, 0, FT_SHRED_BUFSIZE);
        else          fill_random(buf, FT_SHRED_BUFSIZE, &state);

        if (!SetFilePointerEx(hFile, zero, NULL, FILE_BEGIN)) { ok = false; break; }
        LONGLONG remaining = size.QuadPart;
        while (remaining > 0) {
            DWORD chunk = (remaining < (LONGLONG)FT_SHRED_BUFSIZE)
                          ? (DWORD)remaining : FT_SHRED_BUFSIZE;
            DWORD written = 0;
            if (!WriteFile(hFile, buf, chunk, &written, NULL) || written != chunk) {
                ok = false; break;
            }
            remaining -= written; done += written;
            ULONGLONG now = GetTickCount64();
            if (cb && now - lastCb >= 40) {
                lastCb = now;
                double secs = (double)(now - t0) / 1000.0;
                double mbps = (secs > 0.0) ? ((double)done / 1e6) / secs : 0.0;
                cb(ctx, (double)done / (double)totalWork, mbps, "shred");
            }
        }
        FlushFileBuffers(hFile);
    }

    bool verified = false;
    if (ok && opt->verify) {
        if (SetFilePointerEx(hFile, zero, NULL, FILE_BEGIN)) {
            LONGLONG remaining = size.QuadPart;
            bool allZero = true;
            while (remaining > 0 && allZero) {
                DWORD chunk = (remaining < (LONGLONG)FT_SHRED_BUFSIZE)
                              ? (DWORD)remaining : FT_SHRED_BUFSIZE;
                DWORD got = 0;
                if (!ReadFile(hFile, buf, chunk, &got, NULL) || got != chunk) {
                    allZero = false; break;
                }
                for (DWORD i = 0; i < got; i++) if (buf[i]) { allZero = false; break; }
                remaining -= got; done += got;
                ULONGLONG now = GetTickCount64();
                if (cb && now - lastCb >= 40) {
                    lastCb = now;
                    double secs = (double)(now - t0) / 1000.0;
                    double mbps = (secs > 0.0) ? ((double)done / 1e6) / secs : 0.0;
                    cb(ctx, (double)done / (double)totalWork, mbps, "verify");
                }
            }
            verified = allZero;
        }
    }

    if (cb) cb(ctx, 1.0, 0.0, opt->verify ? "verify" : "shred");

    if (outVerified) *outVerified = verified;
    if (outSecs) *outSecs = (double)(GetTickCount64() - t0) / 1000.0;

    /* Truncar a cero bytes para destruir el tamano original. */
    if (SetFilePointerEx(hFile, zero, NULL, FILE_BEGIN))
        SetEndOfFile(hFile);

    VirtualFree(buf, 0, MEM_RELEASE);
    CloseHandle(hFile);
    return ok;
}

static bool build_random_sibling(const wchar_t* path, wchar_t* out, size_t outCount) {
    wchar_t full[MAX_PATH];
    wchar_t* filePart = NULL;
    DWORD n = GetFullPathNameW(path, MAX_PATH, full, &filePart);
    if (n == 0 || n >= MAX_PATH || !filePart) return false;

    size_t dirLen = (size_t)(filePart - full);
    if (dirLen + 17 >= outCount) return false;

    uint64_t r = (uint64_t)GetTickCount64() ^ ((uint64_t)GetCurrentProcessId() << 32);
    static const wchar_t* HEX = L"0123456789abcdef";
    wmemcpy(out, full, dirLen);
    for (int i = 0; i < 16; i++) {
        out[dirLen + i] = HEX[r & 0xF];
        r = r * 6364136223846793005ull + 1442695040888963407ull;
        r ^= r >> 33;
    }
    out[dirLen + 16] = L'\0';
    return true;
}

void shred_obscure_name(const wchar_t* path, wchar_t* current, size_t count) {
    wchar_t rnd[MAX_PATH];
    wcsncpy(current, path, count);
    current[count - 1] = L'\0';
    if (build_random_sibling(path, rnd, MAX_PATH) && MoveFileW(path, rnd)) {
        wcsncpy(current, rnd, count);
        current[count - 1] = L'\0';
    }
}

void shred_take_ownership(const wchar_t* path) {
    wchar_t cmd[MAX_PATH + 64];
    _snwprintf(cmd, MAX_PATH + 64, L"takeown /f \"%s\" /a >nul 2>&1", path);
    cmd[MAX_PATH + 63] = L'\0';
    _wsystem(cmd);

    /* *S-1-5-32-544 = SID integrado de Administradores (independiente del idioma). */
    _snwprintf(cmd, MAX_PATH + 64, L"icacls \"%s\" /grant *S-1-5-32-544:F >nul 2>&1", path);
    cmd[MAX_PATH + 63] = L'\0';
    _wsystem(cmd);

    SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
}

/* --- Callback de progreso para la consola --------------------------------- */
static void console_progress(void* ctx, double frac, double mbps, const char* phase) {
    (void)ctx;
    ui_progress(phase, frac, mbps);
}

int shred_file(const wchar_t* path, const Options* opt) {
    DWORD attr = GetFileAttributesW(path);
    if (attr == INVALID_FILE_ATTRIBUTES) {
        log_err("El archivo no existe o es inaccesible: %s", u8(path));
        return FT_ERR_NOTFOUND;
    }
    if (attr & FILE_ATTRIBUTE_DIRECTORY) {
        log_err("La ruta es un directorio; esta herramienta solo opera sobre archivos.");
        return FT_ERR_USAGE;
    }
    if (safety_is_protected_path(path) && !opt->force) {
        log_err("Ruta protegida del sistema. Use --force para forzar (bajo su responsabilidad).");
        return FT_ERR_DENIED;
    }
    if (!safety_confirm(opt, "Se destruira de forma permanente", path)) {
        log_info("Operacion cancelada por el usuario.");
        return FT_ERR_ABORTED;
    }

    log_step("Destruyendo: %s", u8(path));
    locks_kill_holders(path, opt);
    Sleep(200);
    shred_take_ownership(path);

    if (opt->passes > 0) {
        bool verified = false; double secs = 0.0;
        bool ok = shred_overwrite(path, opt, console_progress, NULL, &verified, &secs);
        if (ui_color()) ui_progress_end();
        if (ok) {
            const char* vtxt = opt->verify ? (verified ? ", verificado"
                                                        : ", verificacion fallida") : "";
            log_ok("Contenido sobrescrito en %d pasada(s)%s (%.2f s).", opt->passes, vtxt, secs);
        } else {
            log_warn("No se pudo sobrescribir el contenido; se intentara borrar igualmente.");
        }
    }

    wchar_t current[MAX_PATH];
    shred_obscure_name(path, current, MAX_PATH);
    log_info("Nombre ofuscado antes de eliminar.");

    if (DeleteFileW(current)) {
        log_ok("Archivo destruido con exito.");
        return FT_OK;
    }
    log_warn("Borrado inmediato denegado (codigo %lu).", (unsigned long)GetLastError());

    log_step("Programando borrado para el proximo reinicio...");
    if (MoveFileExW(current, NULL, MOVEFILE_DELAY_UNTIL_REBOOT)) {
        log_ok("Programado. El archivo desaparecera al reiniciar el equipo.");
        return FT_OK;
    }
    log_lasterror("MoveFileEx");
    log_err("El archivo esta bloqueado por un driver y no pudo programarse su borrado.");
    return FT_ERR_DENIED;
}
