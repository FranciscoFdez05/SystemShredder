/*
 * main.c - Punto de entrada. Reparte entre la CLI (consola) y la GUI (ventanas).
 *
 * El binario es de subsistema GUI (no abre consola al usarse desde el menu
 * contextual). Para la linea de comandos se reengancha a la consola padre, de
 * modo que 'ForceTool.exe hash x' siga imprimiendo en la terminal.
 */
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include "common.h"
#include "cli.h"
#include "log.h"
#include "ui.h"
#include "util.h"
#include "privileges.h"
#include "process.h"
#include "shred.h"
#include "hash.h"
#include "locks.h"
#include "gui.h"

/* Reengancha stdin/out/err a la consola padre (si la hay). */
static int attach_parent_console(void) {
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) return 0;
    freopen("CONOUT$", "w", stdout);
    freopen("CONOUT$", "w", stderr);
    freopen("CONIN$",  "r", stdin);
    return 1;
}

static int run_kill(const wchar_t* target) {
    if (!target) { log_err("Falta el objetivo. Vea 'ForceTool.exe help'."); return FT_ERR_USAGE; }
    wchar_t* end;
    long pid = wcstol(target, &end, 10);
    if (*end == L'\0' && pid > 0)
        return process_kill_by_pid((DWORD)pid) ? FT_OK : FT_ERR_NOTFOUND;
    return process_kill_by_name(target);
}

int main(void) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return FT_ERR_INTERNAL;

    Options opt;
    const wchar_t* mode;
    const wchar_t* target;
    int rc = cli_parse(argc, argv, &opt, &mode, &target);
    if (rc != FT_OK) { LocalFree(argv); return rc; }

    /* --- Ruta GUI (ventanas reales, sin consola) --------------------------- */
    if (mode && wcsncmp(mode, L"gui-", 4) == 0) {
        rc = gui_dispatch(mode, target, &opt);
        LocalFree(argv);
        return rc;
    }

    /* --- Ruta CLI (consola) ------------------------------------------------ */
    int hasConsole = attach_parent_console();
    SetConsoleOutputCP(CP_UTF8);
    ui_init();
    log_set_quiet(opt.quiet);

    if (!mode) {
        if (hasConsole) cli_print_usage();
        else            gui_usage();   /* doble clic sin argumentos */
        LocalFree(argv);
        return FT_ERR_USAGE;
    }
    if (wcscmp(mode, L"help") == 0 || wcscmp(mode, L"--help") == 0) {
        cli_print_usage(); LocalFree(argv); return FT_OK;
    }
    if (wcscmp(mode, L"version") == 0 || wcscmp(mode, L"--version") == 0) {
        cli_print_banner(); LocalFree(argv); return FT_OK;
    }

    if (wcscmp(mode, L"hash") == 0) {
        rc = target ? hash_file(target, opt.algo)
                    : (log_err("Falta la ruta. Vea 'ForceTool.exe help'."), FT_ERR_USAGE);
        goto finish;
    }
    if (wcscmp(mode, L"locks") == 0) {
        rc = target ? locks_show(target)
                    : (log_err("Falta la ruta. Vea 'ForceTool.exe help'."), FT_ERR_USAGE);
        goto finish;
    }

    if (!priv_is_elevated())
        log_warn("No se ejecuta como administrador; algunas operaciones pueden fallar.");
    priv_enable(SE_DEBUG_NAME);
    priv_enable(SE_TAKE_OWNERSHIP_NAME);

    if (wcscmp(mode, L"kill") == 0) {
        rc = run_kill(target);
    } else if (wcscmp(mode, L"shred") == 0) {
        rc = target ? shred_file(target, &opt)
                    : (log_err("Falta la ruta. Vea 'ForceTool.exe help'."), FT_ERR_USAGE);
    } else {
        log_err("Comando desconocido: %s", u8(mode));
        cli_print_usage();
        rc = FT_ERR_USAGE;
    }

finish:
    if (opt.pause) {
        printf("\nTarea terminada. Presiona ENTER para salir...");
        fflush(stdout);
        getchar();
    }
    LocalFree(argv);
    return rc;
}
