/*
 * hash.h - Calculo de hash criptografico de archivos (BCrypt / CNG).
 */
#ifndef FT_HASH_H
#define FT_HASH_H

#include <wchar.h>

/* Calcula el hash y escribe su representacion hex (minuscula) en 'hexOut'.
 * Opcionalmente devuelve el tamano del archivo y el tiempo empleado.
 * Devuelve un codigo FT_*. */
int hash_compute(const wchar_t* path, const wchar_t* algo,
                 char* hexOut, size_t hexCount,
                 unsigned long long* outSize, double* outSecs);

/* Nombre legible del algoritmo ("SHA-256", "MD5"...). */
const char* hash_algo_display(const wchar_t* algo);

/* Version de linea de comandos: calcula e imprime el hash. */
int hash_file(const wchar_t* path, const wchar_t* algo);

#endif /* FT_HASH_H */
