/*
 * main.c - Punto de entrada. Reparte entre la CLI (consola) y la GUI (ventanas).
 *
 * El mismo código genera dos ejecutables:
 *   ForceTool.exe  subsistema GUI: menú contextual, sin parpadeo de consola.
 *   ftool.exe      subsistema consola: la terminal espera a que termine y
 *                  recibe su código de salida (imprescindible en scripts).
 */
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>

#include "common.h"
#include "cli.h"
#include "dupes.h"
#include "gui.h"
#include "hash.h"
#include "info.h"
#include "lang.h"
#include "locks.h"
#include "log.h"
#include "privileges.h"
#include "process.h"
#include "setup.h"
#include "shred.h"
#include "ui.h"
#include "util.h"
#include "verify.h"

/* Conecta a la consola padre los flujos que no estén ya redirigidos. */
static bool attach_parent_console(void) {
    static const struct { DWORD id; const char* dev; const char* mode; } S[] = {
        { STD_INPUT_HANDLE, "CONIN$", "r" },
        { STD_OUTPUT_HANDLE, "CONOUT$", "w" },
        { STD_ERROR_HANDLE, "CONOUT$", "w" }
    };
    FILE* files[3] = { stdin, stdout, stderr };
    bool have[3];
    for (int i = 0; i < 3; i++) {
        HANDLE h = GetStdHandle(S[i].id);
        have[i] = h && h != INVALID_HANDLE_VALUE && GetFileType(h) != FILE_TYPE_UNKNOWN;
    }
    if (GetConsoleCP() == 0 && !AttachConsole(ATTACH_PARENT_PROCESS))
        return have[1];
    for (int i = 0; i < 3; i++)
        if (!have[i] && !freopen(S[i].dev, S[i].mode, files[i])) return false;
    return true;
}

static int cmd_kill(const Options* opt) {
    const wchar_t* target = opt->targets[0];
    wchar_t* end;
    unsigned long pid = wcstoul(target, &end, 10);
    priv_enable(SE_DEBUG_NAME);
    if (*end == L'\0' && pid > 0) return process_kill_by_pid(pid, NULL, opt->force);
    return process_kill_by_name(target, opt->force);
}
static int cmd_unlock(const Options* opt) {
    priv_enable(SE_DEBUG_NAME);
    return locks_unlock_command(opt);
}
static int cmd_shred(const Options* opt) {
    priv_enable(SE_DEBUG_NAME);
    return shred_command(opt);
}

static const struct {
    const wchar_t* name;
    int            min, max;                  /* número de argumentos */
    int          (*run)(const Options* opt);
    bool           wantsAdmin;
} COMMANDS[] = {
    { L"hash",    1, 0x7FFFFFFF, hash_command,           false },
    { L"verify",  1, 2,          verify_command,         false },
    { L"check",   1, 1,          verify_check_command,   false },
    { L"compare", 2, 2,          verify_compare_command, false },
    { L"info",    1, 1,          info_command,           false },
    { L"unblock", 1, 1,          info_unblock_command,   false },
    { L"dupes",   1, 0x7FFFFFFF, dupes_command,          false },
    { L"locks",   1, 0x7FFFFFFF, locks_command,          false },
    { L"unlock",  1, 0x7FFFFFFF, cmd_unlock,             true  },
    { L"kill",    1, 1,          cmd_kill,               true  },
    { L"shred",   1, 0x7FFFFFFF, cmd_shred,              true  },
    { L"reboot-delete", 1, 0x7FFFFFFF, shred_reboot_command, true },
};

static int run_command(const wchar_t* mode, const Options* opt) {
    if (wcscmp(mode, L"help") == 0)    { cli_print_usage();  return FT_OK; }
    if (wcscmp(mode, L"version") == 0) { cli_print_banner(); return FT_OK; }

    for (size_t i = 0; i < sizeof(COMMANDS) / sizeof(COMMANDS[0]); i++) {
        if (wcscmp(mode, COMMANDS[i].name) != 0) continue;
        if (opt->ntargets < COMMANDS[i].min || opt->ntargets > COMMANDS[i].max) {
            log_err("Número de argumentos incorrecto para '%s'. Vea 'ftool help'.", u8(mode));
            return FT_ERR_USAGE;
        }
        if (COMMANDS[i].wantsAdmin && !opt->quiet && !priv_is_elevated())
            log_info("Sin permisos de administrador: algunas operaciones pueden fallar.");
        return COMMANDS[i].run(opt);
    }
    log_err("Comando desconocido: %s. Vea 'ftool help'.", u8(mode));
    return FT_ERR_USAGE;
}

int main(void) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return FT_ERR_INTERNAL;

    Options opt;
    const wchar_t* mode;
    int rc;

    /* --- Ruta GUI (ventanas reales, sin consola) --------------------------- */
    if (argc > 1 && wcsncmp(argv[1], L"gui-", 4) == 0) {
        rc = cli_parse(argc, argv, &opt, &mode);
        if (rc == FT_OK) rc = gui_dispatch(mode, &opt);
        LocalFree(argv);
        return rc;
    }

    /* "Enviar a", arrastrar sobre el icono o un comando propio de otro gestor de
     * archivos: solo llegan rutas, así que se pregunta qué hacer con ellas. */
    if (argc > 1 && GetConsoleCP() == 0 && (wcschr(argv[1], L'\\') || wcschr(argv[1], L':')) &&
        GetFileAttributesW(argv[1]) != INVALID_FILE_ATTRIBUTES) {
        cli_parse(1, argv, &opt, &mode);
        opt.targets = (const wchar_t**)(argv + 1);
        opt.ntargets = argc - 1;
        rc = gui_dispatch(L"gui-pick", &opt);
        LocalFree(argv);
        return rc;
    }

    /* --- Ruta CLI (consola) ------------------------------------------------ */
    bool hasConsole = attach_parent_console();
    UINT oldCp = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
    ui_init();

    rc = cli_parse(argc, argv, &opt, &mode);
    if (rc == FT_OK) {
        log_set_quiet(opt.quiet);
        if (mode) {
            rc = run_command(mode, &opt);
        } else {
            if (hasConsole && !setup_is_installer()) { cli_print_usage(); rc = FT_ERR_USAGE; }
            else rc = gui_dispatch(L"gui-home", &opt);    /* doble clic sin argumentos */
        }
    }
    if (opt.pause) {
        fputs(tr("\nTarea terminada. Presione ENTER para salir..."), stderr);
        getchar();
    }
    fflush(stdout);
    if (oldCp) SetConsoleOutputCP(oldCp);
    LocalFree(argv);
    return rc;
}
