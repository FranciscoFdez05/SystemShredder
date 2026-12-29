/*
 * util.h - Utilidades de cadenas, rutas y errores.
 */
#ifndef FT_UTIL_H
#define FT_UTIL_H

#include <stddef.h>
#include <wchar.h>

/* Convierte una cadena ancha a UTF-8 para imprimirla en consola.
 * Usa un conjunto rotatorio de buffers estáticos: hasta 4 llamadas en un mismo
 * printf son válidas. No es seguro entre hilos. */
const char* u8(const wchar_t* w);

/* Formatea en 'out' garantizando siempre la terminación nula. */
void wfmt(wchar_t* out, size_t count, const wchar_t* fmt, ...);

/* Igual que wfmt, pero añade al final del contenido existente. */
void wappend(wchar_t* out, size_t count, const wchar_t* fmt, ...);

/* Nombre de archivo sin la carpeta. */
const wchar_t* path_base(const wchar_t* path);

/* Traduce un error de Windows (GetLastError) a un código FT_*. */
int ft_from_win32(unsigned long err);

#endif /* FT_UTIL_H */
