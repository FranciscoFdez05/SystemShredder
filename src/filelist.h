/*
 * filelist.h - Lista de archivos, con recorrido recursivo de carpetas.
 */
#ifndef FT_FILELIST_H
#define FT_FILELIST_H

#include <windows.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    wchar_t*           path;
    unsigned long long size;
    DWORD              attr;
    bool               link;   /* enlace simbólico: 'size' es 0 */
} FileItem;

typedef struct {
    FileItem*          items;
    size_t             count, cap;
    unsigned long long bytes;
    bool               failed; /* algo no se pudo leer: la lista es incompleta */
} FileList;

/* Añade un archivo, o todo el contenido de una carpeta (ordenado por ruta).
 * Nunca entra en enlaces ni uniones. Código FT_*. */
int filelist_add(FileList* l, const wchar_t* path);

void filelist_free(FileList* l);

/* Une carpeta y nombre sin duplicar la barra. */
void path_join(wchar_t* out, size_t count, const wchar_t* dir, const wchar_t* name);

#endif /* FT_FILELIST_H */
