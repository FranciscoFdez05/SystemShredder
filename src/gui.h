/*
 * gui.h - Interfaz grafica (ventanas nativas via TaskDialog).
 */
#ifndef FT_GUI_H
#define FT_GUI_H

#include <wchar.h>
#include "common.h"

/* Ejecuta la accion GUI ("gui-shred", "gui-hash", "gui-locks", "gui-kill")
 * sobre 'path', mostrando ventanas reales. Devuelve un codigo FT_*. */
int gui_dispatch(const wchar_t* action, const wchar_t* path, Options* opt);

/* Ventana de ayuda/uso (cuando se abre sin argumentos haciendo doble clic). */
void gui_usage(void);

#endif /* FT_GUI_H */
