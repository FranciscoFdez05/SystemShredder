/*
 * setup.c - Instalación y desinstalación.
 */
#define COBJMACROS
#include <windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <stdlib.h>
#include <wchar.h>

#include "setup.h"
#include "common.h"
#include "lang.h"
#include "resource.h"
#include "util.h"

#define KEY_CLASSES   L"Software\\Classes\\"
#define KEY_FILE_MENU KEY_CLASSES L"*\\shell\\ForceToolMenu"
#define KEY_DIR_MENU  KEY_CLASSES L"Directory\\shell\\ForceToolMenu"
#define KEY_BACK_MENU KEY_CLASSES L"Directory\\Background\\shell\\ForceToolMenu"
#define PROGID        L"SystemShredder.Checksum"
#define KEY_UNINSTALL L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SystemShredder"
#define KEY_ENV       L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment"

typedef struct {
    const wchar_t* key;     /* el prefijo numérico fija el orden */
    int            text;    /* recurso con el texto, en el idioma de Windows */
    int            icon;    /* índice en shell32.dll */
    const wchar_t* action;
    bool           multi;   /* visible también con varios elementos seleccionados */
} MenuItem;

static const MenuItem FILE_MENU[] = {
    { L"01Hash",   IDS_HASH,   166, L"gui-hash",   true  },
    { L"02Verify", IDS_VERIFY, 165, L"gui-verify", false },
    { L"03Info",   IDS_INFO,   221, L"gui-info",   false },
    { L"04Locks",  IDS_LOCKS,   22, L"gui-locks",  true  },
    { L"05Kill",   IDS_KILL,   240, L"gui-kill",   false },
    { L"06Reboot", IDS_REBOOT, 112, L"gui-reboot", true  },
    { L"07Shred",  IDS_SHRED,  271, L"gui-shred",  true  },
};
static const MenuItem DIR_MENU[] = {
    { L"01Hash",   IDS_HASH,     166, L"gui-hash",  true  },
    { L"02Check",  IDS_CHECK,    165, L"gui-check", false },
    { L"03Dupes",  IDS_DUPES,    134, L"gui-dupes", true  },
    { L"04Locks",  IDS_LOCKS,     22, L"gui-locks", true  },
    { L"05Shred",  IDS_SHREDDIR, 271, L"gui-shred", true  },
};
/* Fondo de una carpeta abierta: solo acciones que no destruyen nada. */
static const MenuItem BACK_MENU[] = {
    { L"01Hash",   IDS_HASH,     166, L"gui-hash",  false },
    { L"02Check",  IDS_CHECK,    165, L"gui-check", false },
    { L"03Dupes",  IDS_DUPES,    134, L"gui-dupes", false },
    { L"04Locks",  IDS_LOCKS,     22, L"gui-locks", false },
};
static const wchar_t* SUMS_EXTS[] = { L".sha256", L".sha384", L".sha512", L".sha1", L".md5", L".sfv" };
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

bool setup_default_dir(wchar_t* dir, size_t count) {
    PWSTR base = NULL;
    bool ok = SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_ProgramFiles, 0, NULL, &base));
    if (ok) wfmt(dir, count, L"%s\\SystemShredder", base);
    CoTaskMemFree(base);
    return ok;
}

bool setup_is_installed(void) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, KEY_UNINSTALL, 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    RegCloseKey(k);
    return true;
}

static const void* payload(int id, DWORD* size) {
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(id), RT_RCDATA);
    HGLOBAL g = r ? LoadResource(NULL, r) : NULL;
    *size = r ? SizeofResource(NULL, r) : 0;
    return g ? LockResource(g) : NULL;
}

/* Extrae un archivo del instalador. */
static bool write_payload(int id, const wchar_t* path) {
    DWORD size, done = 0;
    const void* data = payload(id, &size);
    if (!data) return false;
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = WriteFile(h, data, size, &done, NULL) && done == size;
    DWORD err = GetLastError();
    CloseHandle(h);
    SetLastError(err);
    return ok;
}

bool setup_is_installer(void) {
    DWORD size;
    return payload(IDR_FORCETOOL, &size) != NULL;
}

bool setup_can_install(void) {
    if (setup_is_installer()) return true;
    wchar_t self[FT_PATH_MAX], cli[FT_PATH_MAX];
    DWORD n = GetModuleFileNameW(NULL, self, FT_PATH_MAX);
    if (n == 0 || n >= FT_PATH_MAX) return false;
    wfmt(cli, FT_PATH_MAX, L"%.*sftool.exe", (int)(path_base(self) - self), self);
    return GetFileAttributesW(cli) != INVALID_FILE_ATTRIBUTES;
}

/* Acceso directo para todos los usuarios, en el menú Inicio o el escritorio. */
static bool common_link(const KNOWNFOLDERID* folder, wchar_t* link, size_t count) {
    PWSTR base = NULL;
    bool ok = SUCCEEDED(SHGetKnownFolderPath(folder, 0, NULL, &base));
    if (ok) wfmt(link, count, L"%s\\SystemShredder.lnk", base);
    CoTaskMemFree(base);
    return ok;
}

bool setup_has_desktop_icon(void) {
    wchar_t link[FT_PATH_MAX];
    return common_link(&FOLDERID_PublicDesktop, link, FT_PATH_MAX) &&
           GetFileAttributesW(link) != INVALID_FILE_ATTRIBUTES;
}

static LSTATUS set_str(const wchar_t* key, const wchar_t* name, const wchar_t* value) {
    return RegSetKeyValueW(HKEY_LOCAL_MACHINE, key, name, REG_SZ, value,
                           (DWORD)((wcslen(value) + 1) * sizeof(wchar_t)));
}

static LSTATUS delete_tree(const wchar_t* key) {
    LSTATUS st = RegDeleteTreeW(HKEY_LOCAL_MACHINE, key);
    return st == ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : st;
}

static LSTATUS write_menu(const wchar_t* root, const MenuItem* items, size_t count,
                          const wchar_t* exe, const wchar_t* arg) {
    LSTATUS st = delete_tree(root);   /* sin restos de versiones anteriores */
    if (!st) st = set_str(root, L"MUIVerb", L"SystemShredder");
    if (!st) st = set_str(root, L"SubCommands", L"");
    if (!st) st = set_str(root, L"Icon", L"imageres.dll,79");
    if (!st) st = set_str(root, L"Position", L"Top");
    if (!st) st = set_str(root, L"MultiSelectModel", L"Player");
    for (size_t i = 0; !st && i < count; i++) {
        wchar_t key[256], value[FT_PATH_MAX];
        wfmt(key, 256, L"%s\\shell\\%s", root, items[i].key);
        wfmt(value, FT_PATH_MAX, L"@%s,-%d", exe, items[i].text);
        st = set_str(key, L"MUIVerb", value);
        wfmt(value, FT_PATH_MAX, L"shell32.dll,%d", items[i].icon);
        if (!st) st = set_str(key, L"Icon", value);
        if (!st) st = set_str(key, L"MultiSelectModel", items[i].multi ? L"Player" : L"Single");
        wfmt(key, 256, L"%s\\shell\\%s\\command", root, items[i].key);
        wfmt(value, FT_PATH_MAX, L"\"%s\" %s \"%s\"", exe, items[i].action, arg);
        if (!st) st = set_str(key, NULL, value);
    }
    return st;
}

/* Doble clic en .sha256, .md5, .sfv... Nunca sustituye a otro programa. */
static LSTATUS write_associations(const wchar_t* exe) {
    wchar_t key[256], value[FT_PATH_MAX];
    wfmt(value, FT_PATH_MAX, L"%s", wtr(L"Lista de sumas de verificación"));
    LSTATUS st = set_str(KEY_CLASSES PROGID, NULL, value);
    wfmt(value, FT_PATH_MAX, L"@%s,-%d", exe, IDS_SUMSTYPE);
    if (!st) st = set_str(KEY_CLASSES PROGID, L"FriendlyTypeName", value);
    if (!st) st = set_str(KEY_CLASSES PROGID L"\\DefaultIcon", NULL, L"shell32.dll,165");
    wfmt(value, FT_PATH_MAX, L"\"%s\" gui-check \"%%1\"", exe);
    if (!st) st = set_str(KEY_CLASSES PROGID L"\\shell\\open\\command", NULL, value);
    for (size_t i = 0; !st && i < COUNT(SUMS_EXTS); i++) {
        wchar_t now[128] = L"";
        DWORD bytes = sizeof now;
        wfmt(key, 256, KEY_CLASSES L"%s", SUMS_EXTS[i]);
        LSTATUS q = RegGetValueW(HKEY_LOCAL_MACHINE, key, NULL, RRF_RT_REG_SZ, NULL, now, &bytes);
        if (q == ERROR_FILE_NOT_FOUND || (q == ERROR_SUCCESS && !now[0])) st = set_str(key, NULL, PROGID);
        wfmt(key, 256, KEY_CLASSES L"%s\\OpenWithProgids", SUMS_EXTS[i]);
        if (!st) st = set_str(key, PROGID, L"");
    }
    return st;
}

static LSTATUS remove_associations(void) {
    for (size_t i = 0; i < COUNT(SUMS_EXTS); i++) {
        wchar_t key[256], now[128] = L"";
        DWORD bytes = sizeof now;
        wfmt(key, 256, KEY_CLASSES L"%s\\OpenWithProgids", SUMS_EXTS[i]);
        RegDeleteKeyValueW(HKEY_LOCAL_MACHINE, key, PROGID);
        wfmt(key, 256, KEY_CLASSES L"%s", SUMS_EXTS[i]);
        if (RegGetValueW(HKEY_LOCAL_MACHINE, key, NULL, RRF_RT_REG_SZ, NULL, now, &bytes) == ERROR_SUCCESS &&
            wcscmp(now, PROGID) == 0)
            RegDeleteKeyValueW(HKEY_LOCAL_MACHINE, key, NULL);
    }
    return delete_tree(KEY_CLASSES PROGID);
}

/* Añade o quita 'dir' del PATH del sistema, conservando el resto tal cual. */
static LSTATUS update_path(const wchar_t* dir, bool add) {
    HKEY k;
    LSTATUS st = RegOpenKeyExW(HKEY_LOCAL_MACHINE, KEY_ENV, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &k);
    if (st) return st;

    DWORD type = 0, bytes = 0;
    wchar_t *old = NULL, *now = NULL;
    st = RegQueryValueExW(k, L"Path", NULL, &type, NULL, &bytes);
    if (st) goto done;
    if (type != REG_SZ && type != REG_EXPAND_SZ) { st = ERROR_INVALID_DATA; goto done; }

    size_t cap = bytes / sizeof(wchar_t) + wcslen(dir) + 3;
    old = (wchar_t*)calloc(cap, sizeof(wchar_t));
    now = (wchar_t*)calloc(cap, sizeof(wchar_t));
    if (!old || !now) { st = ERROR_OUTOFMEMORY; goto done; }
    st = RegQueryValueExW(k, L"Path", NULL, &type, (BYTE*)old, &bytes);
    if (st) goto done;

    /* Copia todos los elementos salvo 'dir'. */
    size_t dl = wcslen(dir);
    bool present = false, first = true;
    for (const wchar_t* p = old; ; ) {
        size_t n = wcscspn(p, L";");
        if (n == dl && _wcsnicmp(p, dir, n) == 0) {
            present = true;
        } else {
            if (!first) wcscat(now, L";");
            wcsncat(now, p, n);
            first = false;
        }
        if (!p[n]) break;
        p += n + 1;
    }
    if (present == add) goto done;   /* ya está como debe */
    if (add) {
        size_t len = wcslen(now);
        if (len && now[len - 1] != L';') wcscat(now, L";");
        wcscat(now, dir);
    }
    st = RegSetValueExW(k, L"Path", 0, type, (const BYTE*)now,
                        (DWORD)((wcslen(now) + 1) * sizeof(wchar_t)));
    if (!st)
        SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"Environment",
                            SMTO_ABORTIFHUNG, 1000, NULL);
done:
    free(old); free(now);
    RegCloseKey(k);
    return st;
}

static int fail(wchar_t* err, size_t count, const wchar_t* what, DWORD code) {
    wfmt(err, count, L"%s (código %lu).", wtr(what), (unsigned long)code);
    return code == ERROR_ACCESS_DENIED ? FT_ERR_DENIED : FT_ERR_INTERNAL;
}

/* Un .exe en ejecución no se puede borrar, pero sí mover: se aparta a la
 * carpeta temporal y Windows lo elimina en el próximo reinicio. */
static bool remove_file(const wchar_t* path) {
    if (DeleteFileW(path) || GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND)
        return true;
    wchar_t tmp[MAX_PATH], aside[FT_PATH_MAX];
    DWORD n = GetTempPathW(MAX_PATH, tmp);
    if (n && n < MAX_PATH) {
        wfmt(aside, FT_PATH_MAX, L"%sSystemShredder-%lu.old", tmp, (unsigned long)GetTickCount());
        if (MoveFileExW(path, aside, 0)) {
            MoveFileExW(aside, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
            return true;
        }
    }
    return MoveFileExW(path, NULL, MOVEFILE_DELAY_UNTIL_REBOOT) != 0;
}

int setup_install(const wchar_t* dir, DesktopIcon desktop, wchar_t* err, size_t errCount) {
#if defined(_M_IX86) || defined(__i386__)
    /* En un Windows de 64 bits quedaría al lado de la versión de 64, no en su lugar. */
    BOOL wow = FALSE;
    if (IsWow64Process(GetCurrentProcess(), &wow) && wow) {
        wfmt(err, errCount, L"Esta versión es para Windows de 32 bits. Descargue el instalador x64 o arm64.");
        return FT_ERR_USAGE;
    }
#endif
    wchar_t self[FT_PATH_MAX], srcDir[FT_PATH_MAX], exe[FT_PATH_MAX], cli[FT_PATH_MAX], from[FT_PATH_MAX];
    DWORD n = GetModuleFileNameW(NULL, self, FT_PATH_MAX);
    if (n == 0 || n >= FT_PATH_MAX) return fail(err, errCount, L"No se pudo localizar el programa", GetLastError());
    wfmt(srcDir, FT_PATH_MAX, L"%.*s", (int)(path_base(self) - self), self);
    wfmt(exe, FT_PATH_MAX, L"%s\\ForceTool.exe", dir);
    wfmt(cli, FT_PATH_MAX, L"%s\\ftool.exe", dir);

    if (!CreateDirectoryW(dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
        return fail(err, errCount, L"No se pudo crear la carpeta de instalación", GetLastError());

    if (setup_is_installer()) {
        if (!write_payload(IDR_FORCETOOL, exe))
            return fail(err, errCount, L"No se pudo copiar ForceTool.exe; cierre sus ventanas abiertas", GetLastError());
        if (!write_payload(IDR_FTOOL, cli))
            return fail(err, errCount, L"No se pudo copiar ftool.exe; ciérrelo si está en uso", GetLastError());
        wfmt(from, FT_PATH_MAX, L"%s\\LICENSE.txt", dir);
        write_payload(IDR_LICENSE, from);
    } else if (_wcsicmp(self, exe) != 0) {   /* al reparar se ejecuta ya desde el destino */
        if (!CopyFileW(self, exe, FALSE))
            return fail(err, errCount, L"No se pudo copiar ForceTool.exe; cierre sus ventanas abiertas", GetLastError());
        wfmt(from, FT_PATH_MAX, L"%sftool.exe", srcDir);
        if (GetFileAttributesW(from) != INVALID_FILE_ATTRIBUTES && !CopyFileW(from, cli, FALSE))
            return fail(err, errCount, L"No se pudo copiar ftool.exe; ciérrelo si está en uso", GetLastError());
    }

    LSTATUS st = write_menu(KEY_FILE_MENU, FILE_MENU, COUNT(FILE_MENU), exe, L"%1");
    if (!st) st = write_menu(KEY_DIR_MENU, DIR_MENU, COUNT(DIR_MENU), exe, L"%1");
    if (!st) st = write_menu(KEY_BACK_MENU, BACK_MENU, COUNT(BACK_MENU), exe, L"%V");
    if (!st) st = write_associations(exe);
    if (st) return fail(err, errCount, L"No se pudo registrar el menú contextual", (DWORD)st);
    if (GetFileAttributesW(cli) != INVALID_FILE_ATTRIBUTES && (st = update_path(dir, true)) != 0)
        return fail(err, errCount, L"No se pudo añadir ftool al PATH", (DWORD)st);

    /* Accesorios: su fallo no impide instalar. */
    wchar_t link[FT_PATH_MAX];
    if (common_link(&FOLDERID_CommonPrograms, link, FT_PATH_MAX)) setup_write_link(link, exe);
    if (desktop != DESKTOP_KEEP && common_link(&FOLDERID_PublicDesktop, link, FT_PATH_MAX)) {
        if (desktop == DESKTOP_ADD) setup_write_link(link, exe);
        else                        DeleteFileW(link);
    }
    /* Las versiones 2.0 y 4.0 se copiaban en la carpeta de Windows. */
    wchar_t old[FT_PATH_MAX];
    UINT w = GetSystemWindowsDirectoryW(old, MAX_PATH);
    if (w && w < MAX_PATH) {
        wappend(old, FT_PATH_MAX, L"\\ForceTool.exe");
        remove_file(old);
    }

    wchar_t cmd[FT_PATH_MAX];
    DWORD one = 1;
    wfmt(cmd, FT_PATH_MAX, L"\"%s\" gui-uninstall", exe);
    st = set_str(KEY_UNINSTALL, L"DisplayName", L"SystemShredder");
    if (!st) st = set_str(KEY_UNINSTALL, L"DisplayVersion", L"" FT_VERSION);
    if (!st) st = set_str(KEY_UNINSTALL, L"Publisher", L"" FT_PUBLISHER);
    if (!st) st = set_str(KEY_UNINSTALL, L"URLInfoAbout", L"" FT_URL_AUTHOR);
    if (!st) st = set_str(KEY_UNINSTALL, L"HelpLink", L"" FT_URL_SUPPORT);
    if (!st) st = set_str(KEY_UNINSTALL, L"DisplayIcon", exe);
    if (!st) st = set_str(KEY_UNINSTALL, L"InstallLocation", dir);
    if (!st) st = set_str(KEY_UNINSTALL, L"UninstallString", cmd);
    wappend(cmd, FT_PATH_MAX, L" -y");
    if (!st) st = set_str(KEY_UNINSTALL, L"QuietUninstallString", cmd);
    if (!st) st = RegSetKeyValueW(HKEY_LOCAL_MACHINE, KEY_UNINSTALL, L"NoModify", REG_DWORD, &one, sizeof one);
    if (!st) st = RegSetKeyValueW(HKEY_LOCAL_MACHINE, KEY_UNINSTALL, L"NoRepair", REG_DWORD, &one, sizeof one);
    if (st) return fail(err, errCount, L"No se pudo registrar el desinstalador", (DWORD)st);

    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return FT_OK;
}

int setup_uninstall(const wchar_t* dir, wchar_t* err, size_t errCount) {
    LSTATUS st = delete_tree(KEY_FILE_MENU);
    if (!st) st = delete_tree(KEY_DIR_MENU);
    if (!st) st = delete_tree(KEY_BACK_MENU);
    if (!st) st = remove_associations();
    if (st) return fail(err, errCount, L"No se pudo quitar el menú contextual", (DWORD)st);
    st = update_path(dir, false);
    if (st) return fail(err, errCount, L"No se pudo actualizar el PATH", (DWORD)st);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);

    wchar_t path[FT_PATH_MAX];
    wfmt(path, FT_PATH_MAX, L"%s\\ftool.exe", dir);
    bool ok = remove_file(path);
    wfmt(path, FT_PATH_MAX, L"%s\\LICENSE.txt", dir);
    remove_file(path);
    if (common_link(&FOLDERID_CommonPrograms, path, FT_PATH_MAX)) DeleteFileW(path);
    if (common_link(&FOLDERID_PublicDesktop, path, FT_PATH_MAX)) DeleteFileW(path);
    wfmt(path, FT_PATH_MAX, L"%s\\ForceTool.exe", dir);
    ok = remove_file(path) && ok;
    if (!ok) return fail(err, errCount, L"No se pudieron borrar los programas", GetLastError());
    RemoveDirectoryW(dir);   /* solo si queda vacía: nunca borra archivos ajenos */

    st = delete_tree(KEY_UNINSTALL);
    if (st) return fail(err, errCount, L"No se pudo quitar el registro de desinstalación", (DWORD)st);
    return FT_OK;
}

bool setup_write_link(const wchar_t* link, const wchar_t* exe) {
    bool uninit = SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED));
    IShellLinkW* sl = NULL;
    IPersistFile* pf = NULL;
    HRESULT hr = CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void**)&sl);
    if (SUCCEEDED(hr)) hr = IShellLinkW_SetPath(sl, exe);
    if (SUCCEEDED(hr)) hr = IShellLinkW_SetIconLocation(sl, exe, 0);
    if (SUCCEEDED(hr)) hr = IShellLinkW_QueryInterface(sl, &IID_IPersistFile, (void**)&pf);
    if (SUCCEEDED(hr)) hr = IPersistFile_Save(pf, link, TRUE);
    if (pf) IPersistFile_Release(pf);
    if (sl) IShellLinkW_Release(sl);
    if (uninit) CoUninitialize();
    return SUCCEEDED(hr);
}

bool setup_send_to(const wchar_t* dir, bool create) {
    PWSTR base = NULL;
    wchar_t link[FT_PATH_MAX], exe[FT_PATH_MAX];
    bool ok = SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_SendTo, 0, NULL, &base));
    if (ok) {
        wfmt(link, FT_PATH_MAX, L"%s\\SystemShredder.lnk", base);
        wfmt(exe, FT_PATH_MAX, L"%s\\ForceTool.exe", dir);
        ok = create ? setup_write_link(link, exe) : DeleteFileW(link) != 0;
    }
    CoTaskMemFree(base);
    return ok;
}
