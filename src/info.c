/*
 * info.c - Ficha técnica de un archivo.
 */
#include <windows.h>
#include <wincrypt.h>
#include <wintrust.h>
#include <softpub.h>
#include <stdio.h>
#include <wchar.h>

#include "info.h"
#include "lang.h"
#include "log.h"
#include "ui.h"
#include "util.h"

static void add_time(wchar_t* out, size_t count, const wchar_t* label, const FILETIME* ft) {
    SYSTEMTIME utc, loc;
    if (!FileTimeToSystemTime(ft, &utc) || !SystemTimeToTzSpecificLocalTime(NULL, &utc, &loc)) return;
    wappend(out, count, L"%s: %04d-%02d-%02d %02d:%02d:%02d\n", wtr(label),
            loc.wYear, loc.wMonth, loc.wDay, loc.wHour, loc.wMinute, loc.wSecond);
}

static void add_attributes(wchar_t* out, size_t count, DWORD attr) {
    static const struct { DWORD bit; const wchar_t* name; } A[] = {
        { FILE_ATTRIBUTE_READONLY, L"solo lectura" }, { FILE_ATTRIBUTE_HIDDEN, L"oculto" },
        { FILE_ATTRIBUTE_SYSTEM, L"sistema" },        { FILE_ATTRIBUTE_COMPRESSED, L"comprimido" },
        { FILE_ATTRIBUTE_ENCRYPTED, L"cifrado (EFS)" }, { FILE_ATTRIBUTE_SPARSE_FILE, L"disperso" },
        { FILE_ATTRIBUTE_REPARSE_POINT, L"enlace o archivo en la nube" }
    };
    bool any = false;
    for (size_t i = 0; i < sizeof(A) / sizeof(A[0]); i++) {
        if (!(attr & A[i].bit)) continue;
        wappend(out, count, any ? L", %s" : L"Atributos: %s", wtr(A[i].name));
        any = true;
    }
    if (any) wappend(out, count, L"\n");
}

/* Comprueba la firma Authenticode incrustada, sin consultas de red. */
static void add_signature(wchar_t* out, size_t count, const wchar_t* path) {
    WINTRUST_FILE_INFO file; ZeroMemory(&file, sizeof file);
    file.cbStruct = sizeof file;
    file.pcwszFilePath = path;

    WINTRUST_DATA wd; ZeroMemory(&wd, sizeof wd);
    wd.cbStruct = sizeof wd;
    wd.dwUIChoice = WTD_UI_NONE;
    wd.fdwRevocationChecks = WTD_REVOKE_NONE;
    wd.dwUnionChoice = WTD_CHOICE_FILE;
    wd.pFile = &file;
    wd.dwStateAction = WTD_STATEACTION_VERIFY;
    wd.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;

    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    LONG st = WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &action, &wd);

    wchar_t signer[256] = L"";
    CRYPT_PROVIDER_DATA* prov = WTHelperProvDataFromStateData(wd.hWVTStateData);
    CRYPT_PROVIDER_SGNR* sgnr = prov ? WTHelperGetProvSignerFromChain(prov, 0, FALSE, 0) : NULL;
    CRYPT_PROVIDER_CERT* cert = sgnr ? WTHelperGetProvCertFromChain(sgnr, 0) : NULL;
    if (cert && cert->pCert)
        CertGetNameStringW(cert->pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, NULL, signer, 256);

    if (st == ERROR_SUCCESS)
        wappend(out, count, L"Firma digital: válida (%s)\n", signer);
    else if (st == TRUST_E_BAD_DIGEST)
        wappend(out, count, L"Firma digital: NO VÁLIDA, el archivo fue modificado tras firmarse (%s)\n", signer);
    else if (signer[0])
        wappend(out, count, L"Firma digital: no es de confianza, código 0x%08lX (%s)\n",
                (unsigned long)st, signer);
    else
        wappend(out, count, L"Firma digital: sin firma incrustada\n");

    wd.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &action, &wd);
}

/* Lista los flujos alternativos (ADS), que el Explorador no muestra. */
static void add_streams(wchar_t* out, size_t count, const wchar_t* path) {
    WIN32_FIND_STREAM_DATA sd;
    HANDLE h = FindFirstStreamW(path, FindStreamInfoStandard, &sd, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (wcscmp(sd.cStreamName, L"::$DATA") == 0) continue;
        wappend(out, count, L"Flujo oculto: %s (%lld bytes)\n", sd.cStreamName, sd.StreamSize.QuadPart);
    } while (FindNextStreamW(h, &sd));
    FindClose(h);
}

int info_describe(const wchar_t* target, wchar_t* out, size_t count, bool* marked) {
    /* Ruta completa: GetPrivateProfile* busca las relativas en C:\Windows. */
    wchar_t path[FT_PATH_MAX];
    DWORD pn = GetFullPathNameW(target, FT_PATH_MAX, path, NULL);
    if (pn == 0 || pn >= FT_PATH_MAX) return FT_ERR_NOTFOUND;

    out[0] = L'\0';
    *marked = false;

    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &fa))
        return ft_from_win32(GetLastError());
    bool dir = (fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

    wappend(out, count, L"Ruta: %s\n", path);
    if (!dir) {
        ULARGE_INTEGER sz;
        sz.HighPart = fa.nFileSizeHigh;
        sz.LowPart = fa.nFileSizeLow;
        char human[32];
        ui_human_size(sz.QuadPart, human, sizeof human);
        wappend(out, count, L"Tamaño: %hs (%llu bytes)\n", human, sz.QuadPart);
    }
    add_time(out, count, L"Creado", &fa.ftCreationTime);
    add_time(out, count, L"Modificado", &fa.ftLastWriteTime);
    add_attributes(out, count, fa.dwFileAttributes);
    if (dir) return FT_OK;

    add_signature(out, count, path);

    wchar_t zone[FT_PATH_MAX];
    wfmt(zone, FT_PATH_MAX, L"%s:Zone.Identifier", path);
    *marked = GetPrivateProfileIntW(L"ZoneTransfer", L"ZoneId", 0, zone) >= 3;
    if (*marked) {
        wchar_t host[1024];
        GetPrivateProfileStringW(L"ZoneTransfer", L"HostUrl", L"", host, 1024, zone);
        wappend(out, count, L"Origen: descargado de Internet%s%s\n", host[0] ? L" - " : L"", host);
    }
    add_streams(out, count, path);
    return FT_OK;
}

int info_unblock(const wchar_t* path) {
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
        return ft_from_win32(GetLastError());
    wchar_t zone[FT_PATH_MAX];
    wfmt(zone, FT_PATH_MAX, L"%s:Zone.Identifier", path);
    if (DeleteFileW(zone) || GetLastError() == ERROR_FILE_NOT_FOUND) return FT_OK;
    return ft_from_win32(GetLastError());
}

int info_command(const Options* opt) {
    static wchar_t text[16384];
    bool marked;
    int rc = info_describe(opt->targets[0], text, 16384, &marked);
    if (rc != FT_OK) { log_lasterror("No se pudo consultar el archivo"); return rc; }

    /* La conversión no pasa por u8(): la ficha puede superar una ruta. */
    static char utf8[16384 * 3];
    WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof utf8, NULL, NULL);
    fputs(utf8, stdout);
    return FT_OK;
}

int info_unblock_command(const Options* opt) {
    int rc = info_unblock(opt->targets[0]);
    if (rc == FT_OK) log_ok("Archivo sin marca de Internet: %s", u8(opt->targets[0]));
    else             log_lasterror("No se pudo desbloquear el archivo");
    return rc;
}
