/*
 * cli.c - Implementación del análisis de argumentos y la ayuda (Unicode).
 */
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "cli.h"
#include "lang.h"
#include "log.h"
#include "ui.h"
#include "util.h"

#define FT_DEFAULT_PASSES 3
#define FT_MAX_PASSES     99

void cli_print_banner(void) {
    ui_banner(FT_VERSION);
}

static const char USAGE_ES[] =
        "\nUso: ftool <comando> [opciones]\n"
        "\nIntegridad:\n"
        "  hash    <archivo...>        Calcula hashes (admite comodines: *.iso).\n"
        "  verify  <archivo> [hash]    Comprueba un archivo contra su hash. Sin hash, usa\n"
        "                              el archivo .sha256/.sha512/.sha1/.md5 que lo acompañe.\n"
        "  check   <sumas>             Comprueba una lista (SHA256SUMS, .md5, .sfv...).\n"
        "  compare <a> <b>             Compara dos archivos byte a byte.\n"
        "  dupes   <carpeta...>        Busca archivos duplicados (solo informa).\n"
        "\nArchivos:\n"
        "  info    <archivo>           Fechas, origen, firma digital y flujos ocultos.\n"
        "  unblock <archivo>           Quita la marca \"descargado de Internet\".\n"
        "  shred   <ruta...>           Sobrescribe, verifica y elimina archivos.\n"
        "  reboot-delete <archivo...>  Borra en el próximo reinicio, sin sobrescribir.\n"
        "\nBloqueos y procesos:\n"
        "  locks   <ruta...>           Muestra qué procesos bloquean archivos o carpetas.\n"
        "  unlock  <ruta...>           Cierra los procesos que los bloquean.\n"
        "  kill    <proceso|pid>       Termina procesos por nombre o PID.\n"
        "\n  help | version\n"
        "\nOpciones:\n"
        "  --algo <alg>     crc32, md5, sha1, sha256 (def.), sha384, sha512, all; o varios\n"
        "                   separados por comas.\n"
        "  --out <archivo>  hash: guarda las sumas en un archivo compatible con 'check'.\n"
        "  --passes <n>     shred: pasadas de 0 a 99 (def. 3; 0 = borrar sin sobrescribir).\n"
        "  --no-verify      shred: no releer el disco para verificar el borrado.\n"
        "  -r, --recursive  hash y shred: incluir carpetas completas.\n"
        "  -y, --yes        No pedir confirmación.\n"
        "  -f, --force      Permitir rutas protegidas y procesos críticos del sistema.\n"
        "  -q, --quiet      Mostrar solo resultados, avisos y errores.\n"
        "  --pause          Esperar ENTER al finalizar.\n"
        "  --               Lo que sigue son rutas, aunque empiecen por '-'.\n"
        "\nEjemplos:\n"
        "  ftool hash *.iso --out SHA256SUMS\n"
        "  ftool check SHA256SUMS\n"
        "  ftool verify imagen.iso 9f86d081884c7d65...\n"
        "  ftool shred \"C:\\Users\\yo\\secreto.txt\" --passes 7 -y\n"
        "\nCódigos de salida: 0 éxito, 1 uso, 2 no encontrado, 3 acceso denegado, 4 parcial,\n"
        "5 error interno, 6 cancelado, 7 no coincide.\n";

static const char USAGE_EN[] =
        "\nUsage: ftool <command> [options]\n"
        "\nIntegrity:\n"
        "  hash    <file...>           Compute hashes (wildcards allowed: *.iso).\n"
        "  verify  <file> [hash]       Check a file against its hash. Without one, uses the\n"
        "                              .sha256/.sha512/.sha1/.md5 file next to it.\n"
        "  check   <sums>              Check a list (SHA256SUMS, .md5, .sfv...).\n"
        "  compare <a> <b>             Compare two files byte by byte.\n"
        "  dupes   <folder...>         Find duplicate files (report only).\n"
        "\nFiles:\n"
        "  info    <file>              Dates, origin, digital signature, hidden streams.\n"
        "  unblock <file>              Remove the \"downloaded from the Internet\" mark.\n"
        "  shred   <path...>           Overwrite, verify and delete files.\n"
        "  reboot-delete <file...>     Delete on next restart, without overwriting.\n"
        "\nLocks and processes:\n"
        "  locks   <path...>           Show which processes lock files or folders.\n"
        "  unlock  <path...>           Close the processes that lock them.\n"
        "  kill    <process|pid>       Terminate processes by name or PID.\n"
        "\n  help | version\n"
        "\nOptions:\n"
        "  --algo <alg>     crc32, md5, sha1, sha256 (default), sha384, sha512, all; or\n"
        "                   several separated by commas.\n"
        "  --out <file>     hash: save the sums to a file that 'check' can read.\n"
        "  --passes <n>     shred: passes, 0 to 99 (default 3; 0 = delete only).\n"
        "  --no-verify      shred: do not re-read the disk to verify the wipe.\n"
        "  -r, --recursive  hash and shred: include whole folders.\n"
        "  -y, --yes        Do not ask for confirmation.\n"
        "  -f, --force      Allow protected paths and critical system processes.\n"
        "  -q, --quiet      Show only results, warnings and errors.\n"
        "  --pause          Wait for ENTER when finished.\n"
        "  --               What follows are paths, even if they start with '-'.\n"
        "\nExamples:\n"
        "  ftool hash *.iso --out SHA256SUMS\n"
        "  ftool check SHA256SUMS\n"
        "  ftool verify image.iso 9f86d081884c7d65...\n"
        "  ftool shred \"C:\\Users\\me\\secret.txt\" --passes 7 -y\n"
        "\nExit codes: 0 success, 1 usage, 2 not found, 3 access denied, 4 partial,\n"
        "5 internal error, 6 aborted, 7 mismatch.\n";

void cli_print_usage(void) {
    cli_print_banner();
    fputs(lang_spanish() ? USAGE_ES : USAGE_EN, stdout);
}

static bool is(const wchar_t* a, const wchar_t* shortName, const wchar_t* longName) {
    return (shortName && wcscmp(a, shortName) == 0) || wcscmp(a, longName) == 0;
}

int cli_parse(int argc, wchar_t* argv[], Options* opt, const wchar_t** mode) {
    memset(opt, 0, sizeof *opt);
    opt->passes  = FT_DEFAULT_PASSES;
    opt->verify  = true;
    opt->targets = (const wchar_t**)argv;
    *mode = NULL;

    bool literal = false;
    for (int i = 1; i < argc; i++) {
        const wchar_t* a = argv[i];
        if (literal || a[0] != L'-' || a[1] == L'\0') {
            if (!*mode) *mode = a;
            else        opt->targets[opt->ntargets++] = a;   /* siempre por detrás de i */
            continue;
        }

        if (wcscmp(a, L"--") == 0)                        literal = true;
        else if (is(a, L"-y", L"--yes"))                  opt->assumeYes = true;
        else if (is(a, L"-f", L"--force"))                opt->force = true;
        else if (is(a, L"-q", L"--quiet"))                opt->quiet = true;
        else if (is(a, L"-r", L"--recursive"))            opt->recursive = true;
        else if (is(a, NULL, L"--no-verify"))             opt->verify = false;
        else if (is(a, NULL, L"--solo"))                  opt->solo = true;
        else if (is(a, NULL, L"--pause"))                 opt->pause = true;
        else if (!*mode && is(a, L"-h", L"--help"))       *mode = L"help";
        else if (!*mode && is(a, NULL, L"--version"))     *mode = L"version";
        else if (is(a, NULL, L"--passes") || is(a, NULL, L"--algo") || is(a, NULL, L"--out")) {
            if (i + 1 >= argc) {
                log_err("%s requiere un valor.", u8(a));
                return FT_ERR_USAGE;
            }
            const wchar_t* v = argv[++i];
            if (a[2] == L'a') {
                opt->algo = v;
            } else if (a[2] == L'o') {
                opt->out = v;
            } else {
                wchar_t* end;
                long n = wcstol(v, &end, 10);
                if (end == v || *end || n < 0 || n > FT_MAX_PASSES) {
                    log_err("--passes requiere un número entre 0 y %d.", FT_MAX_PASSES);
                    return FT_ERR_USAGE;
                }
                opt->passes = (int)n;
            }
        } else {
            log_err("Opción desconocida: %s (vea 'ftool help').", u8(a));
            return FT_ERR_USAGE;
        }
    }
    return FT_OK;
}
