/* Linux-only shim used by verify_release.py to exercise stats.c. */
#ifndef STATS_TEST_SHIM_H
#define STATS_TEST_SHIM_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define MAX_PATH 260
#define CSIDL_APPDATA 26
#define SUCCEEDED(x) ((x) >= 0)
#define MOVEFILE_REPLACE_EXISTING 1
#define MOVEFILE_WRITE_THROUGH 8

typedef struct {
    int wYear, wMonth, wDayOfWeek, wDay;
    int wHour, wMinute, wSecond, wMilliseconds;
} SYSTEMTIME;

static char g_test_root[256] = "/tmp/binder-stats-rules";

static void path_to_char(const wchar_t *w, char *out, size_t cap) {
    size_t i = 0, n = 0;
    if (!w) { if (cap) out[0] = 0; return; }
    while (w[i] && n + 1 < cap) {
        wchar_t c = w[i++];
        if (c == L'\\') c = L'/';
        out[n++] = c < 128 ? (char)c : '?';
    }
    if (cap) out[n] = 0;
}

static void GetLocalTime(SYSTEMTIME *st) {
    memset(st, 0, sizeof(*st));
    st->wYear = 2026;
    st->wMonth = 12;
    st->wDay = 27;
    st->wHour = 12;
}

static int SHGetFolderPathW(void *a, int b, void *c, int d, wchar_t *out) {
    int i;
    (void)a; (void)b; (void)c; (void)d;
    for (i = 0; g_test_root[i]; i++) out[i] = (unsigned char)g_test_root[i];
    out[i] = 0;
    return 0;
}

static int CreateDirectoryW(const wchar_t *path, void *security) {
    char p[512], cmd[600];
    (void)security;
    path_to_char(path, p, sizeof(p));
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", p);
    return system(cmd) == 0;
}

static FILE *_wfopen(const wchar_t *path, const wchar_t *mode) {
    char p[512], m[16];
    path_to_char(path, p, sizeof(p));
    path_to_char(mode, m, sizeof(m));
    return fopen(p, m);
}

static int MoveFileExW(const wchar_t *from, const wchar_t *to, int flags) {
    char a[512], b[512];
    (void)flags;
    path_to_char(from, a, sizeof(a));
    path_to_char(to, b, sizeof(b));
    return rename(a, b) == 0;
}

static int DeleteFileW(const wchar_t *path) {
    char p[512];
    path_to_char(path, p, sizeof(p));
    return remove(p) == 0;
}

static void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) abort();
    return p;
}

#define _snwprintf swprintf
#define _snprintf snprintf
#endif
