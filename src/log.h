/*
 * log.h - Registro de mensajes con niveles, color y errores WinAPI.
 */
#ifndef FT_LOG_H
#define FT_LOG_H

#include <stdbool.h>

/* Los pasos, detalles, avisos y errores van a stderr; los resultados, a stdout.
 * Así la salida se puede redirigir o encadenar sin ruido. */
void log_set_quiet(bool quiet);

void log_step(const char* fmt, ...);  /* paso en curso   (cian  »)  */
void log_ok(const char* fmt, ...);    /* exito           (verde v)  */
void log_info(const char* fmt, ...);  /* detalle         (tenue)    */
void log_warn(const char* fmt, ...);  /* advertencia     (amar. !)  */
void log_err(const char* fmt, ...);   /* error           (rojo  x)  */

/* Traduce GetLastError() a texto legible, prefijado por 'context'. */
void log_lasterror(const char* context);

#endif /* FT_LOG_H */
