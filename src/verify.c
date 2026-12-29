/*
 * verify.c - Verificación de integridad y comparación de archivos.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

#include "verify.h"
#include "lang.h"
#include "log.h"
#include "ui.h"
#include "util.h"

#define SUMS_MAX_BYTES (64u * 1024u * 1024u)
#define CMP_BUFSIZE    (1024u * 1024u)

/* ------------------------------------------------- archivos de sumas */

/* Lee un texto UTF-8 (con o sin BOM) o UTF-16LE. Liberar con free(). */
static wchar_t* read_text(const wchar_t* path, int* rc) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { *rc = ft_from_win32(GetLastError()); return NULL; }

    *rc = FT_ERR_INTERNAL;
    wchar_t* text = NULL;
    BYTE* raw = NULL;
    LARGE_INTEGER size;
    DWORD got = 0;
    if (!GetFileSizeEx(h, &size)) goto done;
    if (size.QuadPart > SUMS_MAX_BYTES) { *rc = FT_ERR_USAGE; goto done; }
    raw = (BYTE*)malloc((size_t)size.QuadPart + 1);
    if (!raw || !ReadFile(h, raw, (DWORD)size.QuadPart, &got, NULL)) goto done;

    text = (wchar_t*)calloc((size_t)got + 1, sizeof(wchar_t));
    if (!text) goto done;
    if (got >= 2 && raw[0] == 0xFF && raw[1] == 0xFE) {
        memcpy(text, raw + 2, (got - 2) & ~1u);
    } else {
        int skip = (got >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) ? 3 : 0;
        if ((int)got > skip)
            MultiByteToWideChar(CP_UTF8, 0, (char*)raw + skip, (int)got - skip, text, (int)got);
    }
    *rc = FT_OK;

done:
    free(raw);
    CloseHandle(h);
    return text;
}

static wchar_t* trim(wchar_t* s) {
    while (iswspace(*s)) s++;
    size_t n = wcslen(s);
    while (n && iswspace(s[n - 1])) s[--n] = L'\0';
    return s;
}

/* Siguiente línea no vacía ni comentario; avanza '*cursor'. */
static wchar_t* next_line(wchar_t** cursor) {
    while (**cursor) {
        wchar_t* line = *cursor;
        size_t n = wcscspn(line, L"\r\n");
        *cursor = line + n + (line[n] ? 1 : 0);
        line[n] = L'\0';
        line = trim(line);
        if (*line && *line != L'#' && *line != L';') return line;
    }
    return NULL;
}

/* Interpreta una línea en cualquiera de los formatos habituales:
 *   GNU  "<hash> *archivo"      BSD  "SHA256 (archivo) = <hash>"
 *   SFV  "archivo <crc32>"      hash suelto (name = NULL)
 * Modifica 'line'. */
static bool parse_line(wchar_t* line, char hex[HASH_HEX_MAX], HashAlgo* algo, wchar_t** name) {
    *name = NULL;

    wchar_t* open = wcschr(line, L'(');
    wchar_t* close = wcsstr(line, L") = ");
    for (wchar_t* c = close; c; c = wcsstr(c + 1, L") = ")) close = c;
    if (open && close && open < close) {
        wchar_t algoName[16];
        wfmt(algoName, 16, L"%.*s", (int)(open - line), line);
        unsigned mask = hash_parse_algos(algoName);
        if (mask && hash_parse_digest(close + 4, hex, algo) && (mask & HASH_BIT(*algo))) {
            *close = L'\0';
            *name = open + 1;
            return true;
        }
    }

    size_t n = wcscspn(line, L" \t");
    wchar_t sep = line[n];
    line[n] = L'\0';
    bool ok = hash_parse_digest(line, hex, algo);
    line[n] = sep;
    if (ok) {
        /* Un separador y, después, el indicador de modo (' ' o '*'). */
        wchar_t* rest = line + n;
        if (*rest) rest++;
        if (*rest == L'*' || *rest == L' ') rest++;
        rest = trim(rest);
        if (*rest) *name = rest;
        return true;
    }

    wchar_t* last = wcsrchr(line, L' ');
    if (last && hash_parse_digest(last + 1, hex, algo) && *algo == HASH_CRC32) {
        *last = L'\0';
        *name = trim(line);
        return true;
    }
    return false;
}

bool verify_find_sidecar(const wchar_t* path, char hex[HASH_HEX_MAX],
                         HashAlgo* algo, wchar_t* sidecar, size_t count) {
    static const struct { const wchar_t* ext; HashAlgo algo; } EXTS[] = {
        { L"sha512", HASH_SHA512 }, { L"sha384", HASH_SHA384 }, { L"sha256", HASH_SHA256 },
        { L"sha1", HASH_SHA1 }, { L"md5", HASH_MD5 }
    };
    for (size_t i = 0; i < sizeof(EXTS) / sizeof(EXTS[0]); i++) {
        wfmt(sidecar, count, L"%s.%s", path, EXTS[i].ext);
        if (GetFileAttributesW(sidecar) == INVALID_FILE_ATTRIBUTES) continue;

        int rc;
        wchar_t* text = read_text(sidecar, &rc);
        if (!text) continue;
        bool found = false;
        wchar_t* cursor = text;
        for (wchar_t* line; !found && (line = next_line(&cursor)) != NULL; ) {
            wchar_t* name;
            found = parse_line(line, hex, algo, &name) && *algo == EXTS[i].algo &&
                    (!name || _wcsicmp(path_base(name), path_base(path)) == 0);
        }
        free(text);
        if (found) return true;
    }
    return false;
}

/* ---------------------------------------------------------------- comandos */

int verify_command(const Options* opt) {
    const wchar_t* path = opt->targets[0];
    char want[HASH_HEX_MAX];
    HashAlgo algo;

    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
        log_err("El archivo no existe o es inaccesible: %s", u8(path));
        return FT_ERR_NOTFOUND;
    }
    if (opt->ntargets > 1) {
        if (!hash_parse_digest(opt->targets[1], want, &algo)) {
            log_err("El hash indicado no es válido (longitud o caracteres incorrectos).");
            return FT_ERR_USAGE;
        }
    } else {
        wchar_t sidecar[FT_PATH_MAX];
        if (!verify_find_sidecar(path, want, &algo, sidecar, FT_PATH_MAX)) {
            log_err("Indique el hash esperado: no hay un archivo .sha256/.sha512/.sha1/.md5 junto a él.");
            return FT_ERR_USAGE;
        }
        log_info("Hash esperado tomado de: %s", u8(sidecar));
    }
    if (opt->algo && hash_parse_algos(opt->algo) != HASH_BIT(algo)) {
        log_err("El hash esperado tiene la longitud de %s, que no corresponde a --algo %s.",
                hash_algo_display(algo), u8(opt->algo));
        return FT_ERR_USAGE;
    }

    log_step("Verificando %s de: %s", hash_algo_display(algo), u8(path));
    HashResult r;
    int rc = hash_compute(path, HASH_BIT(algo), &r, ui_hash_progress, NULL);
    DWORD err = GetLastError();
    ui_progress_end();
    if (rc != FT_OK) {
        SetLastError(err);
        log_lasterror("No se pudo leer el archivo");
        return rc;
    }

    if (strcmp(r.hex[algo], want) == 0) {
        log_ok("El hash %s coincide: archivo íntegro.", hash_algo_display(algo));
        if (algo <= HASH_SHA1)
            log_info("%s detecta errores, pero no protege frente a manipulación.",
                     hash_algo_display(algo));
        return FT_OK;
    }
    log_err("El hash %s NO coincide.", hash_algo_display(algo));
    fprintf(stderr, tr("    esperado   %s\n    calculado  %s\n"), want, r.hex[algo]);
    return FT_ERR_MISMATCH;
}

bool verify_is_sums_file(const wchar_t* path) {
    static const wchar_t* EXTS[] = { L".sha256", L".sha512", L".sha384", L".sha1", L".md5", L".sfv" };
    const wchar_t* base = path_base(path);
    const wchar_t* dot = wcsrchr(base, L'.');
    for (size_t i = 0; dot && i < sizeof(EXTS) / sizeof(EXTS[0]); i++)
        if (_wcsicmp(dot, EXTS[i]) == 0) return true;
    static const wchar_t* NAMES[] = { L"SHA256SUMS", L"SHA512SUMS", L"SHA384SUMS", L"SHA1SUMS", L"MD5SUMS" };
    for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++) {
        size_t n = wcslen(NAMES[i]);
        if (_wcsnicmp(base, NAMES[i], n) == 0 && (!base[n] || _wcsicmp(base + n, L".txt") == 0)) return true;
    }
    return false;
}

int verify_check_run(const wchar_t* sums, HashProgressCb progress, CheckCb found, void* ctx, CheckSummary* sum) {
    ZeroMemory(sum, sizeof *sum);
    int rc;
    wchar_t* text = read_text(sums, &rc);
    if (!text) return rc;

    /* "imagen.iso.sha256" puede contener solo el hash: el nombre es implícito. */
    wchar_t implied[FT_PATH_MAX];
    wfmt(implied, FT_PATH_MAX, L"%s", path_base(sums));
    wchar_t* dot = wcsrchr(implied, L'.');
    if (dot && verify_is_sums_file(sums)) *dot = L'\0';
    else implied[0] = L'\0';

    int dirLen = (int)(path_base(sums) - sums);
    wchar_t* cursor = text;
    rc = FT_OK;
    for (wchar_t* line; (line = next_line(&cursor)) != NULL; ) {
        char want[HASH_HEX_MAX];
        HashAlgo algo;
        wchar_t* name;
        if (!parse_line(line, want, &algo, &name)) { sum->invalid++; continue; }
        if (!name) name = implied;
        if (!*name) { sum->invalid++; continue; }

        /* Las rutas relativas lo son respecto al archivo de sumas. */
        wchar_t path[FT_PATH_MAX];
        bool absolute = name[0] == L'\\' || name[0] == L'/' || name[1] == L':';
        wfmt(path, FT_PATH_MAX, L"%.*s%s", absolute ? 0 : dirLen, sums, name);

        HashResult r;
        CheckState st;
        int hr = hash_compute(path, HASH_BIT(algo), &r, progress, ctx);
        if (hr == FT_ERR_ABORTED) { rc = hr; break; }
        if (hr == FT_ERR_NOTFOUND)                  { st = CHECK_MISSING;    sum->unchecked++; }
        else if (hr != FT_OK)                       { st = CHECK_UNREADABLE; sum->unchecked++; }
        else if (strcmp(r.hex[algo], want) != 0)    { st = CHECK_BAD;        sum->bad++; }
        else                                        { st = CHECK_GOOD;       sum->good++; }
        found(ctx, name, st, algo);
    }
    free(text);
    if (rc != FT_OK) return rc;
    if (sum->good + sum->bad + sum->unchecked == 0) return FT_ERR_USAGE;
    if (sum->bad) return FT_ERR_MISMATCH;
    return sum->unchecked || sum->invalid ? FT_ERR_PARTIAL : FT_OK;
}

static void print_check(void* ctx, const wchar_t* name, CheckState st, HashAlgo algo) {
    (void)ctx;
    ui_progress_end();
    switch (st) {
        case CHECK_GOOD:    log_ok("%s: correcto", u8(name)); break;
        case CHECK_BAD:     log_err("%s: NO coincide (%s)", u8(name), hash_algo_display(algo)); break;
        case CHECK_MISSING: log_err("%s: no encontrado", u8(name)); break;
        default:            log_err("%s: no se pudo leer", u8(name)); break;
    }
}

int verify_check_command(const Options* opt) {
    CheckSummary s;
    int rc = verify_check_run(opt->targets[0], ui_hash_progress, print_check, NULL, &s);
    ui_progress_end();
    int total = s.good + s.bad + s.unchecked;
    if (s.invalid) log_warn("%d línea(s) con formato no reconocido.", s.invalid);
    if (total == 0 && rc == FT_ERR_USAGE)
        log_err("El archivo no contiene ninguna suma válida.");
    else if (total == 0)
        log_err("No se pudo leer el archivo de sumas: %s", u8(opt->targets[0]));
    else if (s.bad || s.unchecked)
        log_err("%d correctos, %d alterados, %d sin comprobar.", s.good, s.bad, s.unchecked);
    else
        log_ok("%d archivo(s) verificados.", s.good);
    return rc;
}

static HANDLE open_read(const wchar_t* path, int* rc) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        *rc = ft_from_win32(GetLastError());
        log_lasterror(u8(path));
    }
    return h;
}

int verify_compare_command(const Options* opt) {
    int rc = FT_ERR_INTERNAL;
    BYTE *a = NULL, *b = NULL;
    HANDLE hb = INVALID_HANDLE_VALUE;
    HANDLE ha = open_read(opt->targets[0], &rc);
    if (ha == INVALID_HANDLE_VALUE) return rc;
    hb = open_read(opt->targets[1], &rc);
    if (hb == INVALID_HANDLE_VALUE) goto done;

    LARGE_INTEGER sa, sb;
    if (!GetFileSizeEx(ha, &sa) || !GetFileSizeEx(hb, &sb)) goto done;
    if (sa.QuadPart != sb.QuadPart) {
        log_err("Son distintos: %lld y %lld bytes.", sa.QuadPart, sb.QuadPart);
        rc = FT_ERR_MISMATCH;
        goto done;
    }

    a = (BYTE*)malloc(CMP_BUFSIZE);
    b = (BYTE*)malloc(CMP_BUFSIZE);
    if (!a || !b) goto done;
    for (LONGLONG pos = 0; ; ) {
        DWORD na = 0, nb = 0;
        if (!ReadFile(ha, a, CMP_BUFSIZE, &na, NULL) || !ReadFile(hb, b, CMP_BUFSIZE, &nb, NULL)) {
            log_lasterror("Error de lectura");
            rc = FT_ERR_INTERNAL;
            goto done;
        }
        DWORD n = na < nb ? na : nb;
        if (memcmp(a, b, n) != 0 || na != nb) {
            DWORD i = 0;
            while (i < n && a[i] == b[i]) i++;
            log_err("Son distintos: primera diferencia en el byte %lld.", pos + i);
            rc = FT_ERR_MISMATCH;
            goto done;
        }
        if (na == 0) break;
        pos += na;
    }
    log_ok("Los archivos son idénticos (%lld bytes).", sa.QuadPart);
    rc = FT_OK;

done:
    free(a); free(b);
    CloseHandle(ha);
    if (hb != INVALID_HANDLE_VALUE) CloseHandle(hb);
    return rc;
}
