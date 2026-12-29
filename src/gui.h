/*
 * gui.h - Interfaz gráfica (ventanas nativas).
 */
#ifndef FT_GUI_H
#define FT_GUI_H

#include <windows.h>
#include <stdbool.h>
#include <wchar.h>
#include "collect.h"
#include "common.h"

/* Ejecuta la acción GUI ("gui-hash", "gui-shred"...) sobre opt->targets.
 * Devuelve un código FT_*. */
int gui_dispatch(const wchar_t* action, Options* opt);

/* Ventana de hash y verificación de un archivo. Con 'verify', el foco empieza
 * en el hash esperado, rellenado desde el portapapeles o el .sha256. */
int gui_hash_window(const wchar_t* path, bool verify);

/* Ventana de lista: hashes de archivos y carpetas, comprobación de un archivo
 * de sumas (solo paths->v[0]) o búsqueda de duplicados. */
typedef enum { GUI_LIST_HASH, GUI_LIST_CHECK, GUI_LIST_DUPES } GuiListMode;
int gui_list_window(GuiListMode mode, const PathList* paths);

/* Utilidades comunes de las ventanas. */
void gui_copy_text(HWND hwnd, const wchar_t* text);
void gui_translate_dialog(HWND hwnd);

#endif /* FT_GUI_H */
