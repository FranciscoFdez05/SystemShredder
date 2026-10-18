/*
 * process.h - Terminacion de procesos por nombre o por PID.
 */
#ifndef FT_PROCESS_H
#define FT_PROCESS_H

#include <windows.h>

/* Termina un proceso concreto. Devuelve 1 si lo logro, 0 si no. */
int process_kill_by_pid(DWORD pid);

/* Termina todos los procesos cuyo ejecutable coincide con 'target'
 * (acepta "notepad", "notepad.exe" o una ruta completa).
 * Devuelve un codigo FT_*. */
int process_kill_by_name(const wchar_t* target);

#endif /* FT_PROCESS_H */
