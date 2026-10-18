/*
 * safety.h - Comprobaciones de seguridad para operaciones destructivas.
 */
#ifndef FT_SAFETY_H
#define FT_SAFETY_H

#include <stdbool.h>
#include <wchar.h>
#include "common.h"

/* True si la ruta apunta a una ubicacion critica del sistema. */
bool safety_is_protected_path(const wchar_t* path);

/* Pide confirmacion al usuario (devuelve true si --yes esta activo). */
bool safety_confirm(const Options* opt, const char* action, const wchar_t* path);

#endif /* FT_SAFETY_H */
