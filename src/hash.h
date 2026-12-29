/*
 * hash.h - Cálculo de hashes de archivos (BCrypt / CNG y CRC32).
 */
#ifndef FT_HASH_H
#define FT_HASH_H

#include <stdbool.h>
#include <wchar.h>
#include "common.h"

typedef enum {
    HASH_CRC32, HASH_MD5, HASH_SHA1, HASH_SHA256, HASH_SHA384, HASH_SHA512,
    HASH_COUNT
} HashAlgo;

#define HASH_BIT(a)  (1u << (a))
#define HASH_ALL     (HASH_BIT(HASH_COUNT) - 1u)
#define HASH_HEX_MAX 129   /* 512 bits en hexadecimal + nulo */

typedef struct {
    char               hex[HASH_COUNT][HASH_HEX_MAX]; /* minúsculas; "" si no se pidió */
    unsigned long long size;
    double             secs;
} HashResult;

/* Progreso del cálculo. Devolver false cancela la operación. */
typedef bool (*HashProgressCb)(void* ctx, double frac, double mbps);

/* Calcula en una sola lectura todos los algoritmos de 'mask' (HASH_BIT).
 * Devuelve un código FT_*; FT_ERR_ABORTED si 'cb' lo canceló. */
int hash_compute(const wchar_t* path, unsigned mask, HashResult* res,
                 HashProgressCb cb, void* ctx);

/* "sha256", "SHA-1", "md5,sha1" o "all" -> máscara (0 si no es válido). */
unsigned hash_parse_algos(const wchar_t* text);

/* Nombre legible del algoritmo ("SHA-256", "MD5"...). */
const char* hash_algo_display(HashAlgo a);

/* Interpreta un hash escrito o pegado por el usuario: admite mayúsculas,
 * espacios, el prefijo "sha256:" y texto detrás ("<hash>  archivo").
 * El algoritmo se deduce de la longitud. */
bool hash_parse_digest(const wchar_t* text, char hex[HASH_HEX_MAX], HashAlgo* algo);

/* Comando 'hash': uno o varios archivos (admite comodines). */
int hash_command(const Options* opt);

#endif /* FT_HASH_H */
