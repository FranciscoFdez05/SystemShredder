/*
 * dupes.c - Búsqueda de archivos duplicados.
 */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dupes.h"
#include "log.h"
#include "ui.h"
#include "util.h"

#define HEAD_BYTES (64u * 1024u)

#ifndef FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS
#define FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS 0x00400000
#endif
#define CLOUD_ATTRS (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS)

typedef struct {
    const FileItem* item;
    uint64_t        id;      /* identidad en el volumen (enlaces duros) */
    DWORD           volume;
    uint64_t        head;    /* resumen de los primeros HEAD_BYTES      */
    bool            bad;
    char            hex[HASH_HEX_MAX];
} Cand;

typedef struct {
    HashProgressCb     cb;
    void*              ctx;
    unsigned long long done, total, size;
    ULONGLONG          t0;
    bool               cancelled;
} Prog;

static bool on_progress(void* ctx, double frac, double mbps) {
    (void)mbps;
    Prog* p = (Prog*)ctx;
    double bytes = (double)p->done + frac * (double)p->size;
    double secs = (double)(GetTickCount64() - p->t0) / 1000.0;
    if (p->cb && !p->cb(p->ctx, bytes / (double)p->total, secs > 0 ? bytes / 1e6 / secs : 0.0))
        p->cancelled = true;
    return !p->cancelled;
}

static int by_size(const void* a, const void* b) {
    const Cand *x = (const Cand*)a, *y = (const Cand*)b;
    if (x->item->size != y->item->size) return x->item->size < y->item->size ? 1 : -1;
    return _wcsicmp(x->item->path, y->item->path);
}
static int by_id(const void* a, const void* b) {
    const Cand *x = (const Cand*)a, *y = (const Cand*)b;
    if (x->bad != y->bad) return x->bad - y->bad;
    if (x->volume != y->volume) return x->volume < y->volume ? -1 : 1;
    if (x->id != y->id) return x->id < y->id ? -1 : 1;
    return _wcsicmp(x->item->path, y->item->path);
}
static int by_head(const void* a, const void* b) {
    const Cand *x = (const Cand*)a, *y = (const Cand*)b;
    if (x->head != y->head) return x->head < y->head ? -1 : 1;
    return _wcsicmp(x->item->path, y->item->path);
}
static int by_hex(const void* a, const void* b) {
    const Cand *x = (const Cand*)a, *y = (const Cand*)b;
    if (x->bad != y->bad) return x->bad - y->bad;
    int c = strcmp(x->hex, y->hex);
    return c ? c : _wcsicmp(x->item->path, y->item->path);
}

static void read_head(Cand* c, BYTE* buf) {
    BY_HANDLE_FILE_INFORMATION bi = { 0 };
    DWORD got = 0;
    HANDLE h = CreateFileW(c->item->path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, 0, NULL);
    c->bad = h == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(h, &bi) ||
             !ReadFile(h, buf, HEAD_BYTES, &got, NULL);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    if (c->bad) return;
    c->volume = bi.dwVolumeSerialNumber;
    c->id = ((uint64_t)bi.nFileIndexHigh << 32) | bi.nFileIndexLow;
    c->head = 14695981039346656037ull;               /* FNV-1a */
    for (DWORD i = 0; i < got; i++) c->head = (c->head ^ buf[i]) * 1099511628211ull;
}

/* Procesa 'n' archivos del mismo tamaño. */
static void check_run(Cand* c, size_t n, BYTE* buf, Prog* prog, DupesCb found, DupesSummary* sum) {
    unsigned long long size = c[0].item->size;
    unsigned long long end = prog->done + size * n;

    for (size_t i = 0; i < n; i++) read_head(&c[i], buf);
    qsort(c, n, sizeof *c, by_id);
    size_t good = 0;
    for (size_t i = 0; i < n; i++) {
        if (c[i].bad) { sum->unreadable++; continue; }
        if (good && c[good - 1].id == c[i].id && c[good - 1].volume == c[i].volume) continue;
        c[good++] = c[i];
    }
    qsort(c, good, sizeof *c, by_head);

    for (size_t i = 0, j; i < good && !prog->cancelled; i = j) {
        for (j = i + 1; j < good && c[j].head == c[i].head; j++) {}
        if (j - i < 2) continue;
        for (size_t k = i; k < j && !prog->cancelled; k++) {
            HashResult r;
            prog->size = size;
            c[k].bad = hash_compute(c[k].item->path, HASH_BIT(HASH_SHA256), &r, on_progress, prog) != FT_OK;
            memcpy(c[k].hex, r.hex[HASH_SHA256], HASH_HEX_MAX);
            if (c[k].bad && !prog->cancelled) sum->unreadable++;
            prog->done += size;
            prog->size = 0;
            on_progress(prog, 0, 0);
        }
        if (prog->cancelled) return;
        qsort(c + i, j - i, sizeof *c, by_hex);
        for (size_t a = i, b; a < j && !c[a].bad; a = b) {
            for (b = a + 1; b < j && !c[b].bad && strcmp(c[a].hex, c[b].hex) == 0; b++) {}
            if (b - a < 2) continue;
            sum->groups++;
            sum->extra += b - a - 1;
            sum->wasted += size * (b - a - 1);
            for (size_t k = a; k < b; k++) found(prog->ctx, sum->groups, c[k].item);
        }
    }
    prog->done = end;
}

int dupes_find(const FileList* l, HashProgressCb progress, DupesCb found, void* ctx, DupesSummary* sum) {
    ZeroMemory(sum, sizeof *sum);
    Cand* c = (Cand*)calloc(l->count + 1, sizeof *c);
    BYTE* buf = (BYTE*)malloc(HEAD_BYTES);
    if (!c || !buf) { free(c); free(buf); return FT_ERR_INTERNAL; }

    size_t n = 0;
    for (size_t i = 0; i < l->count; i++) {
        const FileItem* it = &l->items[i];
        if (it->link || it->size == 0) continue;
        if (it->attr & CLOUD_ATTRS) { sum->cloud++; continue; }
        c[n++].item = it;
    }
    qsort(c, n, sizeof *c, by_size);

    Prog prog = { progress, ctx, 0, 0, 0, GetTickCount64(), false };
    for (int pass = 0; pass < 2; pass++) {           /* 0: medir el trabajo; 1: hacerlo */
        if (pass == 1 && prog.total == 0) break;
        for (size_t i = 0, j; i < n && !prog.cancelled; i = j) {
            for (j = i + 1; j < n && c[j].item->size == c[i].item->size; j++) {}
            if (j - i < 2) continue;
            if (pass == 0) prog.total += c[i].item->size * (j - i);
            else           check_run(c + i, j - i, buf, &prog, found, sum);
        }
    }
    free(c);
    free(buf);
    return prog.cancelled ? FT_ERR_ABORTED : FT_OK;
}

typedef struct { size_t last; } PrintCtx;

static void print_dupe(void* ctx, size_t group, const FileItem* it) {
    PrintCtx* p = (PrintCtx*)ctx;
    ui_progress_end();
    if (group != p->last) {
        char sz[32];
        ui_human_size(it->size, sz, sizeof sz);
        printf("%s%s[%s]%s\n", p->last ? "\n" : "", ui_seq(A_BOLD), sz, ui_seq(A_RESET));
        p->last = group;
    }
    printf("  %s\n", u8(it->path));
}

int dupes_command(const Options* opt) {
    FileList l; ZeroMemory(&l, sizeof l);
    for (int i = 0; i < opt->ntargets; i++) {
        int rc = filelist_add(&l, opt->targets[i]);
        if (rc != FT_OK) {
            log_err("El archivo no existe o es inaccesible: %s", u8(opt->targets[i]));
            filelist_free(&l);
            return rc;
        }
    }
    log_step("Buscando duplicados entre %llu archivos...", (unsigned long long)l.count);

    PrintCtx ctx = { 0 };
    DupesSummary s;
    int rc = dupes_find(&l, ui_hash_progress, print_dupe, &ctx, &s);
    ui_progress_end();
    fflush(stdout);
    bool incomplete = l.failed || s.unreadable;
    filelist_free(&l);
    if (rc != FT_OK) return rc;

    char sz[32];
    ui_human_size(s.wasted, sz, sizeof sz);
    if (s.groups) log_step("%llu grupo(s), %llu copia(s) sobrantes que ocupan %s.",
                           (unsigned long long)s.groups, (unsigned long long)s.extra, sz);
    else          log_step("No hay archivos duplicados.");
    if (s.cloud)    log_warn("%llu archivo(s) omitidos: solo están en la nube.", (unsigned long long)s.cloud);
    if (incomplete) log_warn("Algunos archivos o carpetas no se pudieron leer.");
    return incomplete ? FT_ERR_PARTIAL : FT_OK;
}
