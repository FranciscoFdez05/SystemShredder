/*
 * cli.c - Implementacion del analisis de argumentos y la ayuda (Unicode).
 */
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include "cli.h"
#include "log.h"
#include "ui.h"

#define FT_DEFAULT_PASSES 3

void cli_print_banner(void) {
    ui_banner(FT_VERSION);
}

void cli_print_usage(void) {
    cli_print_banner();
    printf(
        "\nUso:\n"
        "  ForceTool.exe kill  <proceso|ruta|pid>   Termina procesos por nombre o PID.\n"
        "  ForceTool.exe shred <ruta>               Sobrescribe, ofusca y elimina un archivo.\n"
        "  ForceTool.exe hash  <ruta>               Calcula el hash de un archivo.\n"
        "  ForceTool.exe locks <ruta>               Muestra que procesos bloquean el archivo.\n"
        "  ForceTool.exe help                       Muestra esta ayuda.\n"
        "  ForceTool.exe version                    Muestra la version.\n"
        "\nOpciones:\n"
        "  --passes <n>   Pasadas de sobrescritura (por defecto %d; 0 = solo borrar).\n"
        "  --no-verify    No releer el archivo para verificar el borrado.\n"
        "  --algo <alg>   Algoritmo de hash: sha256 (def.), sha1, sha384, sha512, md5.\n"
        "  -y, --yes      No pedir confirmacion.\n"
        "  -f, --force    Permitir operar sobre rutas protegidas del sistema.\n"
        "  -q, --quiet    Silenciar mensajes informativos.\n"
        "  --pause        Esperar ENTER al finalizar (uso desde el menu contextual).\n"
        "\nEjemplos:\n"
        "  ForceTool.exe kill notepad.exe\n"
        "  ForceTool.exe kill 4812\n"
        "  ForceTool.exe hash \"C:\\ruta\\archivo.iso\" --algo sha1\n"
        "  ForceTool.exe locks \"C:\\ruta\\archivo.log\"\n"
        "  ForceTool.exe shred \"C:\\Users\\yo\\secreto.txt\" --passes 7 -y\n",
        FT_DEFAULT_PASSES);
}

int cli_parse(int argc, wchar_t* argv[], Options* opt,
              const wchar_t** mode, const wchar_t** target) {
    opt->passes    = FT_DEFAULT_PASSES;
    opt->assumeYes = false;
    opt->force     = false;
    opt->quiet     = false;
    opt->pause     = false;
    opt->verify    = true;
    opt->algo      = L"sha256";
    *mode   = NULL;
    *target = NULL;

    for (int i = 1; i < argc; i++) {
        const wchar_t* a = argv[i];
        if (wcscmp(a, L"--passes") == 0) {
            if (i + 1 >= argc) { log_err("--passes requiere un valor."); return FT_ERR_USAGE; }
            opt->passes = _wtoi(argv[++i]);
            if (opt->passes < 0) opt->passes = 0;
        } else if (wcscmp(a, L"--algo") == 0) {
            if (i + 1 >= argc) { log_err("--algo requiere un valor."); return FT_ERR_USAGE; }
            opt->algo = argv[++i];
        } else if (wcscmp(a, L"--no-verify") == 0) {
            opt->verify = false;
        } else if (wcscmp(a, L"-y") == 0 || wcscmp(a, L"--yes") == 0) {
            opt->assumeYes = true;
        } else if (wcscmp(a, L"-f") == 0 || wcscmp(a, L"--force") == 0) {
            opt->force = true;
        } else if (wcscmp(a, L"-q") == 0 || wcscmp(a, L"--quiet") == 0) {
            opt->quiet = true;
        } else if (wcscmp(a, L"--pause") == 0) {
            opt->pause = true;
        } else if (!*mode) {
            *mode = a;
        } else if (!*target) {
            *target = a;
        } else {
            log_warn("Argumento ignorado: %s", "(ver ayuda)");
        }
    }
    return FT_OK;
}
