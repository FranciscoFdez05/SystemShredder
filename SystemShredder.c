#include <windows.h>
#include <stdio.h>
#include <tlhelp32.h>
#include <string.h>

// Habilita privilegios especiales para que el programa pueda cerrar procesos del sistema
void HabilitarPrivilegios() {
    HANDLE hToken;
    LUID luid;
    TOKEN_PRIVILEGES tp;

    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
        LookupPrivilegeValue(NULL, SE_DEBUG_NAME, &luid);
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Luid = luid;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        AdjustTokenPrivileges(hToken, FALSE, &tp, sizeof(TOKEN_PRIVILEGES), NULL, NULL);
        CloseHandle(hToken);
    }
}

void ForzarCierre(const char* ruta) {
    char nombreBusqueda[MAX_PATH];
    _splitpath(ruta, NULL, NULL, nombreBusqueda, NULL);
    strcat(nombreBusqueda, ".exe");

    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return;

    PROCESSENTRY32 pe;
    pe.dwSize = sizeof(PROCESSENTRY32);

    if (Process32First(hSnap, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, nombreBusqueda) == 0) {
                HANDLE hProc = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (hProc) {
                    TerminateProcess(hProc, 1);
                    CloseHandle(hProc);
                    printf("Proceso %d finalizado\n", pe.th32ProcessID);
                }
            }
        } while (Process32Next(hSnap, &pe));
    }
    CloseHandle(hSnap);
}

void DestruirArchivo(const char* ruta) {
    char comandoTakeown[MAX_PATH + 20];
    char comandoIcacls[MAX_PATH + 50];

    ForzarCierre(ruta);
    Sleep(500);

    // Intento de toma de posesión
    sprintf(comandoTakeown, "takeown /f \"%s\" /a >nul 2>&1", ruta);
    system(comandoTakeown);
    sprintf(comandoIcacls, "icacls \"%s\" /grant administradores:F >nul 2>&1", ruta);
    system(comandoIcacls);

    SetFileAttributes(ruta, FILE_ATTRIBUTE_NORMAL);

    // Intento 1: Borrado inmediato
    if (DeleteFile(ruta)) {
        printf("Archivo destruido con exito.\n");
    } else {
        // Intento 2: Programar borrado para el reinicio (Nivel Kernel)
        printf("Acceso denegado por el Kernel en este momento.\n");
        printf("Programando borrado para el proximo reinicio...\n");

        if (MoveFileEx(ruta, NULL, MOVEFILE_DELAY_UNTIL_REBOOT)) {
            printf("Programado correctamente. El archivo desaparecera al reiniciar el PC.\n");
        } else {
            printf("Error critico: El archivo esta bloqueado por un driver de seguridad.\n");
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        printf("ForceTool v2.0 (C-Core)\nEsperando parametros del registro...\n");
        return 0;
    }

    HabilitarPrivilegios();

    if (strcmp(argv[1], "kill") == 0) {
        ForzarCierre(argv[2]);
    } else if (strcmp(argv[1], "shred") == 0) {
        DestruirArchivo(argv[2]);
    }

    printf("\nTarea terminada. Presiona ENTER para salir...");
    getchar();
    return 0;
}