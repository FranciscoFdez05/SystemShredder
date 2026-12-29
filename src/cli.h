/*
 * cli.h - Análisis de argumentos y textos de ayuda.
 */
#ifndef FT_CLI_H
#define FT_CLI_H

#include <wchar.h>
#include "common.h"

void cli_print_banner(void);
void cli_print_usage(void);

/* Rellena 'opt' y 'mode' a partir de argv (Unicode). Los argumentos
 * posicionales quedan en opt->targets, que apunta dentro de argv (se reordena).
 * Devuelve un código FT_* (FT_OK si el análisis fue válido). */
int cli_parse(int argc, wchar_t* argv[], Options* opt, const wchar_t** mode);

#endif /* FT_CLI_H */
