/*
 * shred.h - Sobrescritura segura y eliminacion de archivos.
 */
#ifndef FT_SHRED_H
#define FT_SHRED_H

#include <windows.h>
#include <wchar.h>
#include <stdbool.h>
#include "common.h"

/* Callback de progreso: fraccion [0..1], velocidad en MB/s y fase ("shred"/"verify"). */
typedef void (*ShredProgressCb)(void* ctx, double frac, double mbps, const char* phase);

/* Toma posesion del archivo (takeown + icacls). */
void shred_take_ownership(const wchar_t* path);

/* Sobrescribe el contenido 'opt->passes' veces (y verifica si opt->verify),
 * reportando el avance por 'cb'. Trunca el archivo a cero. Best-effort. */
bool shred_overwrite(const wchar_t* path, const Options* opt,
                     ShredProgressCb cb, void* ctx,
                     bool* outVerified, double* outSecs);

/* Renombra el archivo a un nombre aleatorio; deja la ruta vigente en 'current'. */
void shred_obscure_name(const wchar_t* path, wchar_t* current, size_t count);

/* Version de linea de comandos: orquesta todo el proceso con salida en consola. */
int shred_file(const wchar_t* path, const Options* opt);

#endif /* FT_SHRED_H */
