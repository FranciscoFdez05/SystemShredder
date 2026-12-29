/*
 * lang.h - Traducción. Los textos del código están en español; en un Windows
 *          en otro idioma se sustituyen por su versión inglesa (strings.inc).
 *
 * log_*, wfmt, wappend y los diálogos ya traducen su formato: tr/wtr solo hacen
 * falta con textos que se pasan como argumento o se imprimen directamente.
 * FTOOL_LANG=es|en fuerza el idioma.
 */
#ifndef FT_LANG_H
#define FT_LANG_H

#include <stdbool.h>
#include <wchar.h>

bool lang_spanish(void);
const char* tr(const char* es);
const wchar_t* wtr(const wchar_t* es);

#endif /* FT_LANG_H */
