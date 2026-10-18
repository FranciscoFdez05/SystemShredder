/*
 * locks.h - Deteccion de procesos que mantienen bloqueado un archivo.
 *           Basado en la Restart Manager API.
 */
#ifndef FT_LOCKS_H
#define FT_LOCKS_H

#include <wchar.h>
#include "common.h"

/* Muestra los procesos que bloquean 'path'. Devuelve un codigo FT_*. */
int locks_show(const wchar_t* path);

/* Construye en 'out' (ancho) una descripcion multilinea de los procesos que
 * bloquean 'path' y devuelve el numero en 'outLockers'. Codigo FT_*. */
int locks_describe(const wchar_t* path, wchar_t* out, size_t outCount, int* outLockers);

/* Encuentra y termina los procesos que bloquean 'path' (pide confirmacion
 * salvo --yes). Devuelve un codigo FT_*; FT_OK tambien si no habia bloqueos. */
int locks_kill_holders(const wchar_t* path, const Options* opt);

#endif /* FT_LOCKS_H */
