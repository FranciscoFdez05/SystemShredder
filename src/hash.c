/*
 * hash.c - Implementación del cálculo de hashes.
 *
 * El archivo se lee una única vez. Cada bloque se procesa en paralelo (una
 * tarea del thread pool por algoritmo) mientras se lee el siguiente.
 */
#include <windows.h>
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

#include "hash.h"
#include "filelist.h"
#include "log.h"
#include "safety.h"
#include "ui.h"
#include "util.h"

#ifndef NT_SUCCESS
#define NT_SUCCESS(s) (((NTSTATUS)(s)) >= 0)
#endif

#define HASH_BUFSIZE (4u * 1024u * 1024u)

/* Exportada por ntdll; CRC-32 estándar (el mismo de ZIP y SFV). */
NTSYSAPI DWORD NTAPI RtlComputeCrc32(DWORD initial, const void* data, INT size);

static const struct {
    const wchar_t* name;
    const char*    display;
    const wchar_t* cng;      /* NULL = no es de CNG (CRC32) */
    size_t         hexLen;
} ALGOS[HASH_COUNT] = {
    { L"crc32",  "CRC32",   NULL,                      8 },
    { L"md5",    "MD5",     BCRYPT_MD5_ALGORITHM,     32 },
    { L"sha1",   "SHA-1",   BCRYPT_SHA1_ALGORITHM,    40 },
    { L"sha256", "SHA-256", BCRYPT_SHA256_ALGORITHM,  64 },
    { L"sha384", "SHA-384", BCRYPT_SHA384_ALGORITHM,  96 },
    { L"sha512", "SHA-512", BCRYPT_SHA512_ALGORITHM, 128 },
};

const char* hash_algo_display(HashAlgo a) {
    return ((unsigned)a < HASH_COUNT) ? ALGOS[a].display : "?";
}

unsigned hash_parse_algos(const wchar_t* text) {
    unsigned mask = 0;
    const wchar_t* p = text;
    for (;;) {
        wchar_t tok[16];
        size_t n = 0;
        for (; *p && *p != L','; p++) {
            if (*p == L'-' || *p == L' ') continue;      /* "SHA-256" */
            if (n + 1 >= sizeof(tok) / sizeof(tok[0])) return 0;
            tok[n++] = *p;
        }
        tok[n] = L'\0';

        unsigned bit = (_wcsicmp(tok, L"all") == 0) ? HASH_ALL : 0;
        for (int a = 0; a < HASH_COUNT; a++)
            if (_wcsicmp(tok, ALGOS[a].name) == 0) bit = HASH_BIT(a);
        if (!bit) return 0;
        mask |= bit;

        if (!*p) return mask;
        p++;
    }
}

/* Copia dígitos hexadecimales a 'hex'. Si 'joined', ignora los espacios
 * intermedios (formato de certutil); si no, para en el primero. */
static bool take_hex(const wchar_t* p, bool joined, char hex[HASH_HEX_MAX], HashAlgo* algo) {
    size_t n = 0;
    for (; *p; p++) {
        if (iswspace(*p)) { if (joined) continue; break; }
        if (*p > 0x7F || !iswxdigit(*p) || n + 1 >= HASH_HEX_MAX) return false;
        hex[n++] = (char)towlower(*p);
    }
    hex[n] = '\0';
    for (int a = 0; a < HASH_COUNT; a++)
        if (ALGOS[a].hexLen == n) { *algo = (HashAlgo)a; return true; }
    return false;
}

bool hash_parse_digest(const wchar_t* text, char hex[HASH_HEX_MAX], HashAlgo* algo) {
    while (iswspace(*text)) text++;

    unsigned prefix = 0;
    const wchar_t* colon = wcschr(text, L':');
    if (colon && colon - text < 16) {
        wchar_t name[16];
        wfmt(name, 16, L"%.*s", (int)(colon - text), text);
        prefix = hash_parse_algos(name);
        if (prefix) {
            text = colon + 1;
            while (iswspace(*text)) text++;
        }
    }
    if (!take_hex(text, false, hex, algo) && !take_hex(text, true, hex, algo))
        return false;
    return !prefix || (prefix & HASH_BIT(*algo));
}

/* ----------------------------------------------------------------- núcleo */

typedef struct {
    BCRYPT_ALG_HANDLE  hAlg;
    BCRYPT_HASH_HANDLE hHash;   /* NULL = CRC32 */
    DWORD              crc;
    HashAlgo           algo;
    PTP_WORK           work;
    const BYTE*        data;
    DWORD              len;
    volatile LONG      failed;
} Lane;

static void CALLBACK lane_run(PTP_CALLBACK_INSTANCE inst, PVOID ctx, PTP_WORK work) {
    (void)inst; (void)work;
    Lane* l = (Lane*)ctx;
    if (!l->hHash)
        l->crc = RtlComputeCrc32(l->crc, l->data, (INT)l->len);
    else if (!NT_SUCCESS(BCryptHashData(l->hHash, (PUCHAR)l->data, l->len, 0)))
        InterlockedExchange(&l->failed, 1);
}

static bool lane_open(Lane* l, HashAlgo a) {
    l->algo = a;
    if (ALGOS[a].cng) {
        if (!NT_SUCCESS(BCryptOpenAlgorithmProvider(&l->hAlg, ALGOS[a].cng, NULL, 0)) ||
            !NT_SUCCESS(BCryptCreateHash(l->hAlg, &l->hHash, NULL, 0, NULL, 0, 0)))
            return false;
    }
    l->work = CreateThreadpoolWork(lane_run, l, NULL);
    return l->work != NULL;
}

static bool lane_finish(Lane* l, char* hex) {
    if (!l->hHash) {
        snprintf(hex, HASH_HEX_MAX, "%08lx", (unsigned long)l->crc);
        return true;
    }
    static const char H[] = "0123456789abcdef";
    BYTE val[64];
    ULONG n = (ULONG)(ALGOS[l->algo].hexLen / 2);
    if (!NT_SUCCESS(BCryptFinishHash(l->hHash, val, n, 0))) return false;
    for (ULONG i = 0; i < n; i++) {
        hex[i * 2]     = H[val[i] >> 4];
        hex[i * 2 + 1] = H[val[i] & 0x0F];
    }
    hex[n * 2] = '\0';
    return true;
}

static void lane_close(Lane* l) {
    if (l->work)  CloseThreadpoolWork(l->work);
    if (l->hHash) BCryptDestroyHash(l->hHash);
    if (l->hAlg)  BCryptCloseAlgorithmProvider(l->hAlg, 0);
}

int hash_compute(const wchar_t* path, unsigned mask, HashResult* res,
                 HashProgressCb cb, void* ctx) {
    ZeroMemory(res, sizeof *res);
    mask &= HASH_ALL;
    if (!mask) return FT_ERR_USAGE;

    HANDLE hFile = CreateFileW(path, GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        return ft_from_win32(GetLastError());

    LARGE_INTEGER fsize; fsize.QuadPart = 0;
    GetFileSizeEx(hFile, &fsize);

    Lane lanes[HASH_COUNT];
    ZeroMemory(lanes, sizeof lanes);
    int nl = 0, rc = FT_ERR_INTERNAL;
    ULONGLONG t0 = GetTickCount64(), lastCb = t0;
    unsigned long long done = 0;

    BYTE* mem = (BYTE*)VirtualAlloc(NULL, 2 * (SIZE_T)HASH_BUFSIZE,
                                    MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!mem) goto cleanup;
    for (int a = 0; a < HASH_COUNT; a++)
        if ((mask & HASH_BIT(a)) && !lane_open(&lanes[nl++], (HashAlgo)a)) goto cleanup;

    BYTE* cur = mem;
    BYTE* next = mem + HASH_BUFSIZE;
    DWORD got = 0;
    BOOL readOk = ReadFile(hFile, cur, HASH_BUFSIZE, &got, NULL);
    DWORD readErr = readOk ? 0 : GetLastError();

    while (readOk && got > 0) {
        for (int i = 0; i < nl; i++) {
            lanes[i].data = cur;
            lanes[i].len = got;
            SubmitThreadpoolWork(lanes[i].work);
        }
        DWORD ahead = 0;
        readOk = ReadFile(hFile, next, HASH_BUFSIZE, &ahead, NULL);
        if (!readOk) readErr = GetLastError();

        for (int i = 0; i < nl; i++) {
            WaitForThreadpoolWorkCallbacks(lanes[i].work, FALSE);
            if (lanes[i].failed) goto cleanup;
        }
        done += got;

        ULONGLONG now = GetTickCount64();
        if (cb && now - lastCb >= 40) {
            lastCb = now;
            double frac = fsize.QuadPart > 0 ? (double)done / (double)fsize.QuadPart : 1.0;
            if (!cb(ctx, frac, ((double)done / 1e6) / ((double)(now - t0) / 1000.0))) {
                rc = FT_ERR_ABORTED;
                goto cleanup;
            }
        }
        BYTE* t = cur; cur = next; next = t;
        got = ahead;
    }
    /* Un error de lectura nunca debe confundirse con el fin del archivo. */
    if (!readOk) {
        rc = ft_from_win32(readErr);
        SetLastError(readErr);
        goto cleanup;
    }

    for (int i = 0; i < nl; i++)
        if (!lane_finish(&lanes[i], res->hex[lanes[i].algo])) goto cleanup;
    res->size = done;
    res->secs = (double)(GetTickCount64() - t0) / 1000.0;
    rc = FT_OK;

cleanup:;
    DWORD keep = GetLastError();
    for (int i = 0; i < nl; i++) lane_close(&lanes[i]);
    if (mem) VirtualFree(mem, 0, MEM_RELEASE);
    CloseHandle(hFile);
    SetLastError(keep);
    return rc;
}

/* ---------------------------------------------------------- comando 'hash' */

typedef struct {
    unsigned mask;
    FILE*    out;
    wchar_t  outDir[FT_PATH_MAX];   /* carpeta del archivo de sumas, con '\' */
    wchar_t  outTmp[FT_PATH_MAX];
    wchar_t  outFull[FT_PATH_MAX];
    int      ok, failed, lastErr;
} HashRun;

static void hash_one(HashRun* run, const wchar_t* path) {
    wchar_t full[FT_PATH_MAX];
    DWORD fn = GetFullPathNameW(path, FT_PATH_MAX, full, NULL);
    if (fn == 0 || fn >= FT_PATH_MAX) wfmt(full, FT_PATH_MAX, L"%s", path);
    /* El propio archivo de sumas no debe incluirse a sí mismo. */
    if (run->out && (_wcsicmp(full, run->outFull) == 0 || _wcsicmp(full, run->outTmp) == 0))
        return;

    HashResult r;
    log_step("Calculando hash de: %s", u8(path));
    int rc = hash_compute(path, run->mask, &r, ui_hash_progress, NULL);
    DWORD err = GetLastError();
    ui_progress_end();
    if (rc != FT_OK) {
        SetLastError(err);
        log_lasterror("No se pudo leer el archivo");
        run->failed++;
        run->lastErr = rc;
        return;
    }
    run->ok++;

    bool single = (run->mask & (run->mask - 1)) == 0;
    if (!single) printf("%s\n", u8(path));
    for (int a = 0; a < HASH_COUNT; a++) {
        if (!r.hex[a][0]) continue;
        if (single) printf("%s%s%s  %s\n", ui_seq(A_BOLD), r.hex[a], ui_seq(A_RESET), u8(path));
        else        printf("  %-8s %s%s%s\n", ALGOS[a].display,
                           ui_seq(A_BOLD), r.hex[a], ui_seq(A_RESET));
        if (run->out) {
            size_t dl = wcslen(run->outDir);
            const wchar_t* rel = (_wcsnicmp(full, run->outDir, dl) == 0) ? full + dl : full;
            fprintf(run->out, "%s *%s\n", r.hex[a], u8(rel));
        }
    }
    fflush(stdout);

    char sz[32]; ui_human_size(r.size, sz, sizeof(sz));
    if (r.secs > 0.0) log_info("%s en %.2f s (%.1f MB/s)", sz, r.secs, ((double)r.size / 1e6) / r.secs);
    else              log_info("%s", sz);
}

static void hash_glob(HashRun* run, const wchar_t* pattern, bool recursive) {
    DWORD attr = GetFileAttributesW(pattern);
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        if (!recursive) {
            log_err("Es una carpeta; use --recursive para incluir su contenido: %s", u8(pattern));
            run->failed++;
            run->lastErr = FT_ERR_USAGE;
            return;
        }
        FileList l; ZeroMemory(&l, sizeof l);
        filelist_add(&l, pattern);
        for (size_t i = 0; i < l.count; i++)
            if (!l.items[i].link) hash_one(run, l.items[i].path);
        if (l.failed) {
            log_warn("Algunos archivos o carpetas no se pudieron leer.");
            run->failed++;
            run->lastErr = FT_ERR_DENIED;
        }
        filelist_free(&l);
        return;
    }
    if (!wcspbrk(path_base(pattern), L"*?")) { hash_one(run, pattern); return; }

    size_t dirLen = (size_t)(path_base(pattern) - pattern);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    int seen = 0;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            wchar_t path[FT_PATH_MAX];
            wfmt(path, FT_PATH_MAX, L"%.*s%s", (int)dirLen, pattern, fd.cFileName);
            hash_one(run, path);
            seen++;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (!seen) {
        log_err("Ningún archivo coincide con: %s", u8(pattern));
        run->failed++;
        run->lastErr = FT_ERR_NOTFOUND;
    }
}

int hash_command(const Options* opt) {
    static HashRun run;
    run.mask = hash_parse_algos(opt->algo ? opt->algo : L"sha256");
    if (!run.mask) {
        log_err("Algoritmo no soportado: %s (use crc32, md5, sha1, sha256, sha384, sha512 o all).",
                u8(opt->algo));
        return FT_ERR_USAGE;
    }

    if (opt->out) {
        wchar_t* file = NULL;
        DWORD n = GetFullPathNameW(opt->out, FT_PATH_MAX, run.outFull, &file);
        if (n == 0 || n >= FT_PATH_MAX - 8 || !file) {
            log_err("Ruta de salida no válida: %s", u8(opt->out));
            return FT_ERR_USAGE;
        }
        wfmt(run.outDir, FT_PATH_MAX, L"%.*s", (int)(file - run.outFull), run.outFull);
        if (GetFileAttributesW(run.outFull) != INVALID_FILE_ATTRIBUTES &&
            !safety_confirm(opt, "Se reemplazará el archivo", run.outFull))
            return FT_ERR_ABORTED;
        /* Se escribe aparte y se renombra al final: nunca queda a medias. */
        wfmt(run.outTmp, FT_PATH_MAX, L"%s.tmp", run.outFull);
        if (GetFileAttributesW(run.outTmp) != INVALID_FILE_ATTRIBUTES) {
            log_err("Ya existe el archivo temporal: %s", u8(run.outTmp));
            return FT_ERR_DENIED;
        }
        run.out = _wfopen(run.outTmp, L"wb");
        if (!run.out) {
            log_err("No se pudo crear: %s", u8(run.outTmp));
            return FT_ERR_DENIED;
        }
    }

    for (int i = 0; i < opt->ntargets; i++) hash_glob(&run, opt->targets[i], opt->recursive);

    if (run.out) {
        bool bad = ferror(run.out) != 0;
        bad |= fclose(run.out) != 0;
        if (bad || run.ok == 0) {
            DeleteFileW(run.outTmp);
            if (bad) { log_err("Error al escribir el archivo de sumas."); return FT_ERR_INTERNAL; }
        } else if (!MoveFileExW(run.outTmp, run.outFull, MOVEFILE_REPLACE_EXISTING)) {
            log_lasterror("No se pudo guardar el archivo de sumas");
            DeleteFileW(run.outTmp);
            return FT_ERR_DENIED;
        } else {
            log_ok("Sumas guardadas en: %s", u8(run.outFull));
        }
    }
    if (!run.failed) return FT_OK;
    return run.ok ? FT_ERR_PARTIAL : run.lastErr;
}
