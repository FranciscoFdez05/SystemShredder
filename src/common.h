/*
 * common.h - Tipos, constantes y códigos de salida compartidos.
 */
#ifndef FT_COMMON_H
#define FT_COMMON_H

#include <stdbool.h>
#include <wchar.h>

#include "version.h"

/* Capacidad (en wchar_t) de los buffers de ruta. */
#define FT_PATH_MAX 4096

/* Códigos de salida (útiles para scripting). */
enum {
    FT_OK           = 0,
    FT_ERR_USAGE    = 1,
    FT_ERR_NOTFOUND = 2,
    FT_ERR_DENIED   = 3,
    FT_ERR_PARTIAL  = 4,
    FT_ERR_INTERNAL = 5,
    FT_ERR_ABORTED  = 6,
    FT_ERR_MISMATCH = 7   /* el hash o el contenido no coincide */
};

/* Opciones de ejecución, resueltas desde la línea de comandos. */
typedef struct {
    int             passes;     /* pasadas de sobrescritura (0 = solo borrar)  */
    bool            assumeYes;  /* no pedir confirmación                       */
    bool            force;      /* permitir rutas/procesos protegidos          */
    bool            quiet;      /* silenciar mensajes informativos             */
    bool            pause;      /* esperar ENTER al terminar                   */
    bool            verify;     /* verificar la sobrescritura releyendo        */
    bool            recursive;  /* shred: aceptar carpetas                     */
    bool            solo;       /* interno: la GUI no espera más archivos      */
    const wchar_t*  algo;       /* algoritmo(s) de hash; NULL = automático     */
    const wchar_t*  out;        /* hash: archivo de sumas a generar            */
    const wchar_t** targets;    /* argumentos posicionales tras el comando     */
    int             ntargets;
} Options;

#endif /* FT_COMMON_H */
