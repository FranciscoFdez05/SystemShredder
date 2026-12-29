/*
 * collect.h - Agrupa la selección múltiple en un solo proceso.
 *
 * El Explorador inicia un proceso por archivo seleccionado. El primero espera
 * un instante a los demás, que le envían su ruta y terminan.
 */
#ifndef FT_COLLECT_H
#define FT_COLLECT_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

typedef struct {
    wchar_t** v;
    size_t    n, cap;
} PathList;

bool paths_add(PathList* l, const wchar_t* path);   /* ignora repetidas */

/* True: este proceso atiende todas las rutas de 'l' (que ya contiene la suya).
 * False: ya las atiende otro; hay que terminar. */
bool collect_paths(const wchar_t* action, PathList* l);

#endif /* FT_COLLECT_H */
