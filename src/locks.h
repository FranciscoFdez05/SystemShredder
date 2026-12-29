/*
 * locks.h - Detección y cierre de procesos que mantienen bloqueados archivos.
 *           Basado en la Restart Manager API.
 */
#ifndef FT_LOCKS_H
#define FT_LOCKS_H

#include <wchar.h>
#include "common.h"
#include "filelist.h"

/* Comandos 'locks' y 'unlock'. De una carpeta se examina todo su contenido. */
int locks_command(const Options* opt);
int locks_unlock_command(const Options* opt);

/* Construye en 'out' una descripción multilínea de los procesos que bloquean
 * los archivos y devuelve cuántos son en 'outLockers'. Código FT_*. */
int locks_describe(const FileList* files, wchar_t* out, size_t outCount, int* outLockers);

/* Cierra los procesos que bloquean los archivos (pide confirmación salvo
 * --yes). FT_OK también si no había bloqueos. */
int locks_kill_holders(const FileList* files, const Options* opt);

#endif /* FT_LOCKS_H */
