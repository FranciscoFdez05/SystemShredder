/*
 * common.h - Tipos, constantes y codigos de salida compartidos.
 */
#ifndef FT_COMMON_H
#define FT_COMMON_H

#include <stdbool.h>
#include <wchar.h>

#define FT_VERSION "4.0"

/* Codigos de salida (utiles para scripting). */
enum {
    FT_OK           = 0,
    FT_ERR_USAGE    = 1,
    FT_ERR_NOTFOUND = 2,
    FT_ERR_DENIED   = 3,
    FT_ERR_PARTIAL  = 4,
    FT_ERR_INTERNAL = 5,
    FT_ERR_ABORTED  = 6
};

/* Opciones de ejecucion, resueltas desde la linea de comandos. */
typedef struct {
    int            passes;     /* pasadas de sobrescritura (0 = solo borrar)  */
    bool           assumeYes;  /* no pedir confirmacion                       */
    bool           force;      /* permitir rutas protegidas del sistema       */
    bool           quiet;      /* silenciar mensajes informativos             */
    bool           pause;      /* esperar ENTER al terminar (menu contextual) */
    bool           verify;     /* verificar la sobrescritura releyendo        */
    const wchar_t* algo;       /* algoritmo de hash (sha256/sha1/md5)         */
} Options;

#endif /* FT_COMMON_H */
