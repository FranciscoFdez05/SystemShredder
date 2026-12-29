/*
 * ui.h - Presentacion en consola: color (VT), barra de progreso y utilidades.
 */
#ifndef FT_UI_H
#define FT_UI_H

#include <stdbool.h>
#include <stddef.h>

/* Secuencias ANSI (se emiten solo si la salida admite color). */
#define A_RESET  "\x1b[0m"
#define A_BOLD   "\x1b[1m"
#define A_DIM    "\x1b[2m"
#define A_RED    "\x1b[31m"
#define A_GREEN  "\x1b[32m"
#define A_YELLOW "\x1b[33m"
#define A_BLUE   "\x1b[34m"
#define A_CYAN   "\x1b[36m"
#define A_GRAY   "\x1b[90m"

/* Activa el modo VT de la consola y detecta si procede usar color.
 * Respeta la variable de entorno NO_COLOR y las salidas redirigidas. */
void ui_init(void);

/* True si la salida es interactiva y admite color. */
int ui_color(void);

/* Devuelve 'ansi' si el color esta activo, o "" en caso contrario. */
const char* ui_seq(const char* ansi);

/* Banner enmarcado con el nombre y la version. */
void ui_banner(const char* version);

/* Barra de progreso en una sola línea, por stderr (solo en modo interactivo).
 * ui_progress_end la borra si llegó a mostrarse. */
void ui_progress(const char* label, double frac, double mbps);
void ui_progress_end(void);

/* Adaptador de la barra para hash_compute (HashProgressCb); nunca cancela. */
bool ui_hash_progress(void* ctx, double frac, double mbps);

/* Formatea un tamano en bytes de forma legible (p. ej. "3.4 MiB"). */
void ui_human_size(unsigned long long bytes, char* out, size_t n);

#endif /* FT_UI_H */
