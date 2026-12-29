/*
 * shred.h - Sobrescritura segura y eliminación de archivos.
 */
#ifndef FT_SHRED_H
#define FT_SHRED_H

#include <windows.h>
#include <stdbool.h>
#include <wchar.h>
#include "common.h"

/* Progreso: fracción [0..1], velocidad en MB/s y si está verificando. */
typedef void (*ShredProgressCb)(void* ctx, double frac, double mbps, bool verifying);

typedef struct {
    bool   overwritten;  /* se completaron todas las pasadas              */
    bool   verified;     /* la relectura desde disco confirmó los ceros   */
    bool   onReboot;     /* el borrado quedó programado para el reinicio  */
    double secs;
    DWORD  error;        /* último error de Windows si algo falló         */
} ShredResult;

/* True si es un enlace simbólico o una unión (no el archivo real). */
bool shred_is_link(const wchar_t* path);

/* Número de nombres (enlaces duros) que comparten el contenido del archivo. */
DWORD shred_link_count(const wchar_t* path);

/* Núcleo común de la CLI y la GUI, sin confirmaciones ni mensajes propios:
 * sobrescribe, verifica, renombra y elimina. FT_OK solo si todo se completó. */
int shred_execute(const wchar_t* path, const Options* opt,
                  ShredProgressCb cb, void* ctx, ShredResult* res);

/* Decide si 'path' se puede destruir: FT_ERR_NOTFOUND, FT_ERR_DENIED (ruta
 * protegida), FT_ERR_USAGE (enlace a carpeta) o FT_OK. */
int shred_check_target(const wchar_t* path, const Options* opt);

/* Borra las subcarpetas vacías de 'dir' y la propia 'dir'. */
bool shred_remove_tree(const wchar_t* dir);

/* Programa el borrado simple de un archivo en el próximo reinicio. */
int shred_schedule_delete(const wchar_t* path, const Options* opt);

/* Comando 'reboot-delete'. */
int shred_reboot_command(const Options* opt);

/* Comando 'shred': uno o varios archivos, o carpetas con --recursive. */
int shred_command(const Options* opt);

#endif /* FT_SHRED_H */
