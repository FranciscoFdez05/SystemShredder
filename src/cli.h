/*
 * cli.h - Analisis de argumentos y textos de ayuda.
 */
#ifndef FT_CLI_H
#define FT_CLI_H

#include <wchar.h>
#include "common.h"

void cli_print_banner(void);
void cli_print_usage(void);

/* Rellena 'opt', 'mode' y 'target' a partir de argv (Unicode).
 * Devuelve un codigo FT_* (FT_OK si el analisis fue valido). */
int cli_parse(int argc, wchar_t* argv[], Options* opt,
              const wchar_t** mode, const wchar_t** target);

#endif /* FT_CLI_H */
