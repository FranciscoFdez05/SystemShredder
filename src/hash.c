/*
 * hash.c - Implementacion del calculo de hash con BCrypt (CNG).
 */
#include <windows.h>
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include "hash.h"
#include "common.h"
#include "log.h"
#include "util.h"
#include "ui.h"

#ifndef NT_SUCCESS
#define NT_SUCCESS(s) (((NTSTATUS)(s)) >= 0)
#endif

#define HASH_READ_BUFSIZE (1024 * 1024)  /* 1 MiB por lectura */

/* Traduce el nombre pedido al identificador de algoritmo de CNG. */
static const wchar_t* resolve_algo(const wchar_t* algo) {
    if (!algo || _wcsicmp(algo, L"sha256") == 0) return BCRYPT_SHA256_ALGORITHM;
    if (_wcsicmp(algo, L"sha1")   == 0)           return BCRYPT_SHA1_ALGORITHM;
    if (_wcsicmp(algo, L"sha384") == 0)           return BCRYPT_SHA384_ALGORITHM;
    if (_wcsicmp(algo, L"sha512") == 0)           return BCRYPT_SHA512_ALGORITHM;
    if (_wcsicmp(algo, L"md5")    == 0)           return BCRYPT_MD5_ALGORITHM;
    return NULL;
}

const char* hash_algo_display(const wchar_t* algo) {
    if (!algo || _wcsicmp(algo, L"sha256") == 0) return "SHA-256";
    if (_wcsicmp(algo, L"sha1")   == 0)           return "SHA-1";
    if (_wcsicmp(algo, L"sha384") == 0)           return "SHA-384";
    if (_wcsicmp(algo, L"sha512") == 0)           return "SHA-512";
    if (_wcsicmp(algo, L"md5")    == 0)           return "MD5";
    return "?";
}

int hash_compute(const wchar_t* path, const wchar_t* algo,
                 char* hexOut, size_t hexCount,
                 unsigned long long* outSize, double* outSecs) {
    if (hexCount) hexOut[0] = '\0';

    const wchar_t* algId = resolve_algo(algo);
    if (!algId) return FT_ERR_USAGE;

    HANDLE hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                               OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
                               NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        return FT_ERR_NOTFOUND;

    LARGE_INTEGER fsize; fsize.QuadPart = 0;
    GetFileSizeEx(hFile, &fsize);
    ULONGLONG t0 = GetTickCount64();

    BCRYPT_ALG_HANDLE hAlg = NULL;
    BCRYPT_HASH_HANDLE hHash = NULL;
    PBYTE hashObj = NULL, hashVal = NULL, readBuf = NULL;
    DWORD objLen = 0, hashLen = 0, cb = 0;
    int rc = FT_ERR_INTERNAL;

    if (!NT_SUCCESS(BCryptOpenAlgorithmProvider(&hAlg, algId, NULL, 0))) goto cleanup;
    if (!NT_SUCCESS(BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH,
                                      (PBYTE)&objLen, sizeof(objLen), &cb, 0)) ||
        !NT_SUCCESS(BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH,
                                      (PBYTE)&hashLen, sizeof(hashLen), &cb, 0))) goto cleanup;

    hashObj = (PBYTE)malloc(objLen);
    hashVal = (PBYTE)malloc(hashLen);
    readBuf = (PBYTE)malloc(HASH_READ_BUFSIZE);
    if (!hashObj || !hashVal || !readBuf) goto cleanup;

    if (!NT_SUCCESS(BCryptCreateHash(hAlg, &hHash, hashObj, objLen, NULL, 0, 0))) goto cleanup;

    DWORD read = 0;
    while (ReadFile(hFile, readBuf, HASH_READ_BUFSIZE, &read, NULL) && read > 0) {
        if (!NT_SUCCESS(BCryptHashData(hHash, readBuf, read, 0))) goto cleanup;
    }
    if (!NT_SUCCESS(BCryptFinishHash(hHash, hashVal, hashLen, 0))) goto cleanup;

    static const char* H = "0123456789abcdef";
    DWORD outN = (hashLen > 64) ? 64 : hashLen;
    if (hexCount < (size_t)(outN * 2 + 1)) { rc = FT_ERR_INTERNAL; goto cleanup; }
    for (DWORD i = 0; i < outN; i++) {
        hexOut[i * 2]     = H[hashVal[i] >> 4];
        hexOut[i * 2 + 1] = H[hashVal[i] & 0x0F];
    }
    hexOut[outN * 2] = '\0';

    if (outSize) *outSize = (unsigned long long)fsize.QuadPart;
    if (outSecs) *outSecs = (double)(GetTickCount64() - t0) / 1000.0;
    rc = FT_OK;

cleanup:
    if (hHash)  BCryptDestroyHash(hHash);
    if (hAlg)   BCryptCloseAlgorithmProvider(hAlg, 0);
    free(hashObj); free(hashVal); free(readBuf);
    CloseHandle(hFile);
    return rc;
}

int hash_file(const wchar_t* path, const wchar_t* algo) {
    char hex[129];
    unsigned long long size = 0;
    double secs = 0.0;

    log_step("Calculando %s de: %s", hash_algo_display(algo), u8(path));
    int rc = hash_compute(path, algo, hex, sizeof(hex), &size, &secs);
    if (rc == FT_ERR_USAGE) {
        log_err("Algoritmo no soportado: %s (use sha256, sha1, sha384, sha512 o md5).",
                u8(algo ? algo : L""));
        return rc;
    }
    if (rc == FT_ERR_NOTFOUND) {
        log_lasterror("No se pudo abrir el archivo");
        return rc;
    }
    if (rc != FT_OK) { log_err("No se pudo calcular el hash."); return rc; }

    printf("%s%s%s  %s%s%s\n",
           ui_seq(A_BOLD), hex, ui_seq(A_RESET),
           ui_seq(A_GRAY), u8(path), ui_seq(A_RESET));

    char sz[32]; ui_human_size(size, sz, sizeof(sz));
    if (secs > 0.0) log_info("%s en %.2f s (%.1f MB/s)", sz, secs, (size / 1e6) / secs);
    else            log_info("%s", sz);
    return FT_OK;
}
