/*
 * info.h - Ficha técnica de un archivo: fechas, origen, firma digital y ADS.
 */
#ifndef FT_INFO_H
#define FT_INFO_H

#include <stdbool.h>
#include <wchar.h>
#include "common.h"

/* Escribe la ficha de 'path' en 'out'. 'marked' indica si Windows lo tiene
 * marcado como descargado de Internet (Mark of the Web). Código FT_*. */
int info_describe(const wchar_t* path, wchar_t* out, size_t count, bool* marked);

/* Quita la marca de Internet (flujo Zone.Identifier). Código FT_*. */
int info_unblock(const wchar_t* path);

int info_command(const Options* opt);
int info_unblock_command(const Options* opt);

#endif /* FT_INFO_H */
