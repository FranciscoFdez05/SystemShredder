/*
 * setup.h - Instalación y desinstalación (archivos, menú contextual y PATH).
 */
#ifndef FT_SETUP_H
#define FT_SETUP_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

/* Carpeta de instalación: "<Archivos de programa>\SystemShredder". */
bool setup_default_dir(wchar_t* dir, size_t count);

bool setup_is_installed(void);

/* El programa de instalación lleva dentro, como recursos, lo que instala. */
bool setup_is_installer(void);
/* Puede instalar: es el instalador o tiene ftool.exe al lado. */
bool setup_can_install(void);

typedef enum { DESKTOP_KEEP, DESKTOP_ADD, DESKTOP_REMOVE } DesktopIcon;
bool setup_has_desktop_icon(void);

/* Requieren administrador. Al fallar describen el motivo en 'err'.
 * Devuelven un código FT_*. Instalar sobre una versión anterior la actualiza. */
int setup_install(const wchar_t* dir, DesktopIcon desktop, wchar_t* err, size_t errCount);
int setup_uninstall(const wchar_t* dir, wchar_t* err, size_t errCount);

/* Crea o borra el acceso directo de "Enviar a" del usuario actual. Es la vía
 * que funciona en gestores de archivos sin menú contextual de Windows. */
bool setup_send_to(const wchar_t* dir, bool create);
bool setup_write_link(const wchar_t* link, const wchar_t* exe);

#endif /* FT_SETUP_H */
