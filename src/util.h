/*
 * util.h - Utilidades de conversion de cadenas (UTF-16 -> UTF-8).
 */
#ifndef FT_UTIL_H
#define FT_UTIL_H

#include <wchar.h>

/* Convierte una cadena ancha a UTF-8 para imprimirla en consola.
 * Usa un pequeno conjunto rotatorio de buffers estaticos, por lo que varias
 * llamadas en un mismo printf (hasta 4) son validas simultaneamente.
 * No es seguro entre hilos; esta herramienta es de un solo hilo. */
const char* u8(const wchar_t* w);

#endif /* FT_UTIL_H */
