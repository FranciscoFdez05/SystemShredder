/*
 * verify.h - Verificación de integridad y comparación de archivos.
 */
#ifndef FT_VERIFY_H
#define FT_VERIFY_H

#include <stdbool.h>
#include "common.h"
#include "hash.h"

/* Busca el hash publicado junto a 'path' ("archivo.sha256", "archivo.md5"...). */
bool verify_find_sidecar(const wchar_t* path, char hex[HASH_HEX_MAX],
                         HashAlgo* algo, wchar_t* sidecar, size_t count);

typedef enum { CHECK_GOOD, CHECK_BAD, CHECK_MISSING, CHECK_UNREADABLE } CheckState;
typedef struct { int good, bad, unchecked, invalid; } CheckSummary;
typedef void (*CheckCb)(void* ctx, const wchar_t* name, CheckState st, HashAlgo algo);

/* True si por su nombre es una lista de sumas (.sha256, .sfv, SHA256SUMS...). */
bool verify_is_sums_file(const wchar_t* path);

/* Comprueba cada archivo de la lista. FT_ERR_USAGE si no contiene sumas. */
int verify_check_run(const wchar_t* sums, HashProgressCb progress, CheckCb found,
                     void* ctx, CheckSummary* sum);

/* 'verify <archivo> [hash]': compara con el hash dado o con el del sidecar. */
int verify_command(const Options* opt);

/* 'check <sumas>': comprueba todos los archivos de un SHA256SUMS, .md5, .sfv... */
int verify_check_command(const Options* opt);

/* 'compare <a> <b>': comparación byte a byte. */
int verify_compare_command(const Options* opt);

#endif /* FT_VERIFY_H */
