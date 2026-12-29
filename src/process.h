/*
 * process.h - Terminación de procesos por nombre o por PID.
 */
#ifndef FT_PROCESS_H
#define FT_PROCESS_H

#include <windows.h>
#include <stdbool.h>

/* Termina un proceso y espera a que desaparezca. Los procesos críticos de
 * Windows (su cierre provoca un pantallazo azul) se rechazan salvo 'force'.
 * Si 'started' no es NULL, exige esa hora de inicio (evita PID reutilizados).
 * Devuelve un código FT_*. */
int process_kill_by_pid(DWORD pid, const FILETIME* started, bool force);

/* Termina todos los procesos cuyo ejecutable coincide con 'target'
 * (acepta "notepad", "notepad.exe" o una ruta completa). Código FT_*. */
int process_kill_by_name(const wchar_t* target, bool force);

#endif /* FT_PROCESS_H */
