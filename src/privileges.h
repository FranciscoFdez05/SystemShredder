/*
 * privileges.h - Gestion de privilegios del token del proceso.
 */
#ifndef FT_PRIVILEGES_H
#define FT_PRIVILEGES_H

#include <stdbool.h>

/* Activa un privilegio (p. ej. SE_DEBUG_NAME) en el token actual. */
bool priv_enable(const wchar_t* privName);

/* True si el proceso se ejecuta con privilegios de administrador. */
bool priv_is_elevated(void);

#endif /* FT_PRIVILEGES_H */
