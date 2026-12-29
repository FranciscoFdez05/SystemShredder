/*
 * dupes.h - Búsqueda de archivos duplicados. Solo informa; nunca borra.
 */
#ifndef FT_DUPES_H
#define FT_DUPES_H

#include "common.h"
#include "filelist.h"
#include "hash.h"

typedef struct {
    size_t             groups, extra;    /* 'extra': copias sobrantes         */
    unsigned long long wasted;           /* bytes que ocupan esas copias      */
    size_t             unreadable;
    size_t             cloud;            /* omitidos: leerlos los descargaría */
} DupesSummary;

/* Se llama por cada archivo duplicado; 'group' empieza en 1. */
typedef void (*DupesCb)(void* ctx, size_t group, const FileItem* item);

/* Compara por tamaño, después por el inicio y por último por SHA-256. Los
 * enlaces duros a un mismo archivo no cuentan. Código FT_*. */
int dupes_find(const FileList* l, HashProgressCb progress, DupesCb found, void* ctx, DupesSummary* sum);

/* Comando 'dupes <carpeta...>'. */
int dupes_command(const Options* opt);

#endif /* FT_DUPES_H */
