/*
 * ui.c - Implementacion de la presentacion en consola.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <io.h>

#include "ui.h"
#include "lang.h"

static int s_color = 0;
static int s_progress = 0;   /* hay una barra dibujada */

void ui_init(void) {
    /* Habilitar el procesamiento de secuencias VT en la consola. */
    HANDLE hOut = (HANDLE)_get_osfhandle(_fileno(stdout));
    DWORD mode = 0;
    int vt = 0;
    if (hOut != INVALID_HANDLE_VALUE && GetConsoleMode(hOut, &mode)) {
        if (SetConsoleMode(hOut, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING))
            vt = 1;
    }

    /* Usar color solo si: VT activo, ambas salidas a terminal y sin NO_COLOR. */
    int tty = _isatty(_fileno(stdout)) && _isatty(_fileno(stderr));
    const char* noColor = getenv("NO_COLOR");
    s_color = (vt && tty && (noColor == NULL || noColor[0] == '\0'));
}

int ui_color(void) { return s_color; }

const char* ui_seq(const char* ansi) { return s_color ? ansi : ""; }

void ui_banner(const char* version) {
    const char* c = ui_seq(A_CYAN);
    const char* b = ui_seq(A_BOLD);
    const char* r = ui_seq(A_RESET);
    printf("%s%s", c, b);
    printf("  +--------------------------------------------+\n");
    printf("  |   ForceTool / SystemShredder  %-6s       |\n", version);
    printf("  |   %-41s|\n", tr("Utilidad nativa en C para Windows"));
    printf("  +--------------------------------------------+\n");
    printf("%s", r);
}

void ui_human_size(unsigned long long bytes, char* out, size_t n) {
    static const char* u[] = { "B", "KiB", "MiB", "GiB", "TiB" };
    double v = (double)bytes;
    int i = 0;
    while (v >= 1024.0 && i < 4) { v /= 1024.0; i++; }
    if (i == 0) snprintf(out, n, "%llu %s", bytes, u[0]);
    else        snprintf(out, n, "%.1f %s", v, u[i]);
}

void ui_progress(const char* label, double frac, double mbps) {
    if (!s_color) return;  /* solo en modo interactivo */
    s_progress = 1;
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;

    const int width = 24;
    int filled = (int)(frac * width + 0.5);

    fprintf(stderr, "\r  %s%-6s%s [%s", ui_seq(A_CYAN), label, ui_seq(A_RESET),
            ui_seq(A_GREEN));
    for (int i = 0; i < width; i++)
        fputs(i < filled ? "\xE2\x96\x88" : " ", stderr);  /* U+2588 */
    fprintf(stderr, "%s] %3.0f%%  %6.1f MB/s", ui_seq(A_RESET),
            frac * 100.0, mbps);
    fflush(stderr);
}

void ui_progress_end(void) {
    if (!s_progress) return;
    fputs("\r\x1b[2K", stderr);
    fflush(stderr);
    s_progress = 0;
}

bool ui_hash_progress(void* ctx, double frac, double mbps) {
    (void)ctx;
    ui_progress("hash", frac, mbps);
    return true;
}
