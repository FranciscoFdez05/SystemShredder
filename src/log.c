/*
 * log.c - Implementacion del registro de mensajes con color.
 */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#include "log.h"
#include "lang.h"
#include "ui.h"
#include "util.h"

static bool s_quiet = false;

void log_set_quiet(bool quiet) {
    s_quiet = quiet;
}

/* Emite "<color><sign> " + texto formateado + reset + salto, al stream dado. */
static void emit(FILE* out, const char* color, const char* sign,
                 const char* fmt, va_list ap) {
    fprintf(out, "%s%s%s ", ui_seq(color), sign, ui_seq(A_RESET));
    vfprintf(out, tr(fmt), ap);
    fputc('\n', out);
}

void log_step(const char* fmt, ...) {
    if (s_quiet) return;
    va_list ap; va_start(ap, fmt);
    emit(stderr, A_CYAN, "\xC2\xBB", fmt, ap);  /* » */
    va_end(ap);
}

void log_ok(const char* fmt, ...) {
    if (s_quiet) return;
    va_list ap; va_start(ap, fmt);
    emit(stdout, A_GREEN, "\xE2\x9C\x93", fmt, ap);  /* ✓ */
    va_end(ap);
}

void log_info(const char* fmt, ...) {
    if (s_quiet) return;
    va_list ap; va_start(ap, fmt);
    fprintf(stderr, "%s   ", ui_seq(A_GRAY));
    vfprintf(stderr, tr(fmt), ap);
    fprintf(stderr, "%s\n", ui_seq(A_RESET));
    va_end(ap);
}

void log_warn(const char* fmt, ...) {
    va_list ap; va_start(ap, fmt);
    emit(stderr, A_YELLOW, "!", fmt, ap);
    va_end(ap);
}

void log_err(const char* fmt, ...) {
    va_list ap; va_start(ap, fmt);
    emit(stderr, A_RED, "\xE2\x9C\x97", fmt, ap);  /* ✗ */
    va_end(ap);
}

void log_lasterror(const char* context) {
    DWORD code = GetLastError();
    wchar_t* msg = NULL;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                   FORMAT_MESSAGE_IGNORE_INSERTS,
                   NULL, code, 0, (LPWSTR)&msg, 0, NULL);
    /* Recortar el salto de línea final que añade FormatMessage. */
    if (msg) {
        size_t n = wcslen(msg);
        while (n && (msg[n - 1] == L'\n' || msg[n - 1] == L'\r')) msg[--n] = L'\0';
    }
    log_err("%s (código %lu): %s", tr(context), (unsigned long)code,
            msg ? u8(msg) : tr("error desconocido"));
    if (msg) LocalFree(msg);
}
