#include "app.h"
#include "ocr.h"
#include <math.h>

#define SCAN_OVERLAY_CLASS L"RussiaOnlineBinderScanOverlay"
#define SCAN_MAX_ID 63

static CRITICAL_SECTION g_scanLock;
static int g_scanLockReady;
static volatile LONG g_scanActive;
static volatile LONG g_scanGeneration;
static int g_scanOnce;
static volatile int g_scanCompletion;
static volatile int g_scanCompletionOk;
static int g_scanLastConfidence;
static char g_scanLastId[SCAN_MAX_ID + 1];
static char g_scanCandidate[SCAN_MAX_ID + 1];
static int g_scanCandidateConfidence;
static wchar_t g_scanStatus[256] = L"Готов к сканированию";
static wchar_t g_scanOcrText[256];
static HWND g_overlay;
static HANDLE g_scanThread;
static int g_overlayClassReady;
static HFONT g_overlayFont;
static HFONT g_overlayBigFont;
static int g_overlayPreview;

static void ensure_lock(void) {
    if (!g_scanLockReady) {
        InitializeCriticalSection(&g_scanLock);
        g_scanLockReady = 1;
    }
}

static void set_status(const wchar_t *text) {
    ensure_lock();
    EnterCriticalSection(&g_scanLock);
    wcsncpy(g_scanStatus, text, 255);
    g_scanStatus[255] = 0;
    LeaveCriticalSection(&g_scanLock);
}

static void post_update(void) {
    /* Overlay принадлежит UI-потоку, но InvalidateRect лишь ставит WM_PAINT
       в очередь. Так рамка показывает текущий статус и найденный ID, пока
       идёт удержание клавиши. */
    if (g_overlay && IsWindow(g_overlay)) InvalidateRect(g_overlay, NULL, FALSE);
    if (g_hwnd) PostMessageW(g_hwnd, WM_APP_SCAN_UPDATE, 0, 0);
}

static int get_scan_region(RECT *out) {
    HWND game = input_game_window();
    RECT client;
    POINT origin = {0, 0};
    int cw, ch, w, h, cx, cy;
    double scale;
    if (!game || !IsWindow(game) || !GetClientRect(game, &client)) return 0;
    ClientToScreen(game, &origin);
    cw = client.right - client.left;
    ch = client.bottom - client.top;
    if (cw < 100 || ch < 100) return 0;
    scale = ch / 1080.0;
    if (scale < 0.65) scale = 0.65;
    if (scale > 2.5) scale = 2.5;
    w = (int)(g_config.scanner.width * scale);
    h = (int)(g_config.scanner.height * scale);
    if (w > cw) w = cw;
    if (h > ch) h = ch;
    cx = origin.x + cw / 2 + (int)(g_config.scanner.offset_x * scale);
    cy = origin.y + ch / 2 + (int)(g_config.scanner.offset_y * scale);
    out->left = cx - w / 2;
    out->top = cy - h / 2;
    out->right = out->left + w;
    out->bottom = out->top + h;
    if (out->left < origin.x) out->left = origin.x;
    if (out->top < origin.y) out->top = origin.y;
    if (out->right > origin.x + cw) out->right = origin.x + cw;
    if (out->bottom > origin.y + ch) out->bottom = origin.y + ch;
    return out->right - out->left >= 40 && out->bottom - out->top >= 24;
}

int ocr_capture_screen(const RECT *rc, OcrImage *image) {
    HDC screen = NULL, mem = NULL;
    HBITMAP dib = NULL, old = NULL;
    BITMAPINFO bi;
    void *bits = NULL;
    int w = rc->right - rc->left;
    int h = rc->bottom - rc->top;
    int i;
    memset(image, 0, sizeof(*image));
    if (w <= 0 || h <= 0) return 0;
    screen = GetDC(NULL);
    if (!screen) return 0;
    mem = CreateCompatibleDC(screen);
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    dib = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!dib || !bits) goto fail;
    old = (HBITMAP)SelectObject(mem, dib);
    if (!BitBlt(mem, 0, 0, w, h, screen, rc->left, rc->top, SRCCOPY | CAPTUREBLT)) goto fail;
    GdiFlush();
    image->bgra = (unsigned char *)xmalloc((size_t)w * h * 4);
    memcpy(image->bgra, bits, (size_t)w * h * 4);
    image->gray = (unsigned char *)xmalloc((size_t)w * h);
    for (i = 0; i < w * h; i++) {
        unsigned char *p = image->bgra + i * 4;
        image->gray[i] = (unsigned char)((p[0] * 29 + p[1] * 150 + p[2] * 77) >> 8);
    }
    image->width = w;
    image->height = h;
    SelectObject(mem, old);
    DeleteObject(dib);
    DeleteDC(mem);
    ReleaseDC(NULL, screen);
    return 1;

fail:
    if (mem && old) SelectObject(mem, old);
    if (dib) DeleteObject(dib);
    if (mem) DeleteDC(mem);
    if (screen) ReleaseDC(NULL, screen);
    ocr_image_free(image);
    return 0;
}

static int crop_image(const OcrImage *src, int x, int y, int w, int h, OcrImage *dst) {
    int row;
    memset(dst, 0, sizeof(*dst));
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > src->width) w = src->width - x;
    if (y + h > src->height) h = src->height - y;
    if (w < 24 || h < 16) return 0;
    dst->width = w;
    dst->height = h;
    dst->bgra = (unsigned char *)xmalloc((size_t)w * h * 4);
    dst->gray = (unsigned char *)xmalloc((size_t)w * h);
    for (row = 0; row < h; row++) {
        memcpy(dst->bgra + (size_t)row * w * 4, src->bgra + ((size_t)(y + row) * src->width + x) * 4, (size_t)w * 4);
        memcpy(dst->gray + (size_t)row * w, src->gray + (size_t)(y + row) * src->width + x, (size_t)w);
    }
    return 1;
}

static void apply_scanner_shape(OcrImage *image) {
    int x, y, w, h;
    double rx, ry;
    if (!image || !image->bgra || !image->gray) return;
    if (g_config.scanner.shape != SCAN_SHAPE_ELLIPSE) return;
    w = image->width;
    h = image->height;
    if (w < 2 || h < 2) return;
    rx = w / 2.0;
    ry = h / 2.0;
    for (y = 0; y < h; y++) {
        double ny = ((y + 0.5) / ry) - 1.0;
        int left = 0, right = 0;
        if (ny > -1.0 && ny < 1.0) {
            double dx = rx * sqrt(1.0 - ny * ny);
            left = (int)ceil(rx - dx - 0.5);
            right = (int)floor(rx + dx - 0.5) + 1;
            if (left < 0) left = 0;
            if (right > w) right = w;
            if (right < left) right = left;
        }
        for (x = 0; x < left; x++) {
            unsigned char *p = image->bgra + ((size_t)y * w + x) * 4;
            p[0] = p[1] = p[2] = 255;
            p[3] = 255;
            image->gray[y * w + x] = 255;
        }
        for (x = right; x < w; x++) {
            unsigned char *p = image->bgra + ((size_t)y * w + x) * 4;
            p[0] = p[1] = p[2] = 255;
            p[3] = 255;
            image->gray[y * w + x] = 255;
        }
    }
}

static int prepare_ocr_image(const OcrImage *src, OcrImage *dst) {
    int scale = 1;
    int border = 14;
    int w, h, x, y;
    memset(dst, 0, sizeof(*dst));
    if (src->height <= 120) scale = 3;
    else if (src->height <= 300) scale = 2;
    while (src->width * scale > 2200 || src->height * scale > 1000) {
        if (scale == 1) break;
        scale--;
    }
    w = src->width * scale + border * 2;
    h = src->height * scale + border * 2;
    dst->width = w;
    dst->height = h;
    dst->bgra = (unsigned char *)xmalloc((size_t)w * h * 4);
    dst->gray = (unsigned char *)xmalloc((size_t)w * h);
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            int sx = (x - border) / scale;
            int sy = (y - border) / scale;
            unsigned char *p = dst->bgra + (y * w + x) * 4;
            if (x < border || y < border || x >= border + src->width * scale || y >= border + src->height * scale) {
                p[0] = p[1] = p[2] = 255;
                p[3] = 255;
                dst->gray[y * w + x] = 255;
            } else {
                int x0 = sx, y0 = sy;
                int x1 = sx + 1 < src->width ? sx + 1 : sx;
                int y1 = sy + 1 < src->height ? sy + 1 : sy;
                double fx = ((x - border) / (double)scale) - sx;
                double fy = ((y - border) / (double)scale) - sy;
                int c;
                for (c = 0; c < 3; c++) {
                    double a = src->bgra[(y0 * src->width + x0) * 4 + c] * (1 - fx)
                        + src->bgra[(y0 * src->width + x1) * 4 + c] * fx;
                    double b = src->bgra[(y1 * src->width + x0) * 4 + c] * (1 - fx)
                        + src->bgra[(y1 * src->width + x1) * 4 + c] * fx;
                    p[c] = (unsigned char)(a * (1 - fy) + b * fy);
                }
                p[3] = 255;
                dst->gray[y * w + x] = (unsigned char)((p[0] * 29 + p[1] * 150 + p[2] * 77) >> 8);
            }
        }
    }
    return 1;
}

static void threshold_variant(const OcrImage *src, OcrImage *dst) {
    int i;
    int sum = 0;
    int threshold;
    int bright_text;
    memset(dst, 0, sizeof(*dst));
    dst->width = src->width;
    dst->height = src->height;
    dst->bgra = (unsigned char *)xmalloc((size_t)src->width * src->height * 4);
    dst->gray = (unsigned char *)xmalloc((size_t)src->width * src->height);
    for (i = 0; i < src->width * src->height; i++) sum += src->gray[i];
    threshold = sum / (src->width * src->height);
    bright_text = threshold < 132;
    if (bright_text) {
        if (threshold < 55) threshold = 55;
        if (threshold > 150) threshold = 150;
    } else {
        if (threshold < 100) threshold = 100;
        if (threshold > 205) threshold = 205;
    }
    for (i = 0; i < src->width * src->height; i++) {
        int ink = bright_text ? (src->gray[i] > threshold + 22) : (src->gray[i] < threshold - 22);
        unsigned char *p = dst->bgra + i * 4;
        unsigned char v = ink ? 0 : 255;
        p[0] = p[1] = p[2] = v;
        p[3] = 255;
        dst->gray[i] = v;
    }
}

static int recognize_prepared(const OcrImage *prepared, const OcrImage *fallback_image, char *id, int *confidence, wchar_t *ocr_text, int ocr_cap) {
    wchar_t text[768];
    int ok = 0;
    int conf = 0;
    if (winrt_ocr_is_available()) {
        if (winrt_ocr_recognize_bgra(prepared->bgra, prepared->width, prepared->height, text, 768)) {
            wcsncpy(ocr_text, text, (size_t)ocr_cap - 1);
            ocr_text[ocr_cap - 1] = 0;
            ok = ocr_extract_static_id(text, "static", id, 64, &conf, NULL, 0);
        }
        if (!ok) {
            OcrImage variant;
            threshold_variant(prepared, &variant);
            if (winrt_ocr_recognize_bgra(variant.bgra, variant.width, variant.height, text, 768)) {
                if (!ocr_text[0]) {
                    wcsncpy(ocr_text, text, (size_t)ocr_cap - 1);
                    ocr_text[ocr_cap - 1] = 0;
                }
                ok = ocr_extract_static_id(text, "static", id, 64, &conf, NULL, 0);
            }
            ocr_image_free(&variant);
        }
    }
    /* Не подставляем «похожие цифры» без разбора: запасной распознаватель
       не знает, где стоит #, и мог выдать HP или уровень вместо статика.
       Админ-команды получают только число, явно идущее после маркера. */
    (void)fallback_image;
    *confidence = conf;
    return ok;
}

static void overlay_position(void) {
    RECT rc;
    int pad = 12;
    int top = 44;
    if (!g_overlay) return;
    if (!get_scan_region(&rc)) return;
    SetWindowPos(g_overlay, HWND_TOPMOST,
        rc.left - pad, rc.top - top,
        (rc.right - rc.left) + pad * 2, (rc.bottom - rc.top) + top + pad,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

static void paint_overlay(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT client;
    HBRUSH transparent;
    HPEN border;
    HGDIOBJ old_pen, old_brush;
    RECT scan;
    wchar_t id[80];
    wchar_t line[320];
    int ellipse = g_config.scanner.shape == SCAN_SHAPE_ELLIPSE;
    GetClientRect(hwnd, &client);
    transparent = CreateSolidBrush(RGB(255, 0, 255));
    FillRect(dc, &client, transparent);
    DeleteObject(transparent);
    scan = client;
    scan.left += 12;
    scan.right -= 12;
    scan.top += 44;
    scan.bottom -= 12;
    /* Внутри рамки не заливаем игру: пользователь должен видеть Static ID.
       Прозрачность даёт magenta color key, здесь остаются только рамка,
       уголки и подписи. */
    border = CreatePen(PS_SOLID, 2, RGB(227, 38, 61));
    old_pen = SelectObject(dc, border);
    old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    if (ellipse) {
        Ellipse(dc, scan.left, scan.top, scan.right, scan.bottom);
    } else {
        Rectangle(dc, scan.left, scan.top, scan.right, scan.bottom);
        {
            int len = 22;
            int x1 = scan.left, y1 = scan.top, x2 = scan.right - 1, y2 = scan.bottom - 1;
            HPEN bright = CreatePen(PS_SOLID, 4, RGB(255, 92, 112));
            SelectObject(dc, bright);
            MoveToEx(dc, x1, y1 + len, NULL); LineTo(dc, x1, y1); LineTo(dc, x1 + len, y1);
            MoveToEx(dc, x2 - len, y1, NULL); LineTo(dc, x2, y1); LineTo(dc, x2, y2 - len);
            MoveToEx(dc, x2, y2 - len, NULL); LineTo(dc, x2, y2); LineTo(dc, x2 - len, y2);
            MoveToEx(dc, x1 + len, y2, NULL); LineTo(dc, x1, y2); LineTo(dc, x1, y2 - len);
            SelectObject(dc, border);
            DeleteObject(bright);
        }
    }
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(border);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 224, 229));
    SelectObject(dc, g_overlayFont);
    {
        const wchar_t *title = g_overlayPreview ? L"ОБЛАСТЬ СКАНИРОВАНИЯ" : L"СКАНИРОВАНИЕ · ОТПУСТИТЕ КЛАВИШУ, ЧТОБЫ СОХРАНИТЬ";
        TextOutW(dc, scan.left + 2, 9, title, (int)wcslen(title));
    }
    EnterCriticalSection(&g_scanLock);
    if (g_scanCandidate[0]) {
        wchar_t *w = utf8_to_wide(g_scanCandidate);
        _snwprintf(id, 80, L"%ls", w);
        free(w);
    } else {
        wcscpy(id, L"—");
    }
    _snwprintf(line, 320, L"%ls", g_scanStatus);
    LeaveCriticalSection(&g_scanLock);
    SelectObject(dc, g_overlayBigFont);
    SetTextColor(dc, RGB(255, 255, 255));
    {
        RECT idrc = scan;
        idrc.top += 12;
        idrc.bottom = idrc.top + 42;
        DrawTextW(dc, id, -1, &idrc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    SelectObject(dc, g_overlayFont);
    SetTextColor(dc, RGB(230, 190, 199));
    {
        RECT src = scan;
        src.top = scan.bottom - 30;
        DrawTextW(dc, line, -1, &src, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK overlay_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_PAINT:
            paint_overlay(hwnd);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_NCHITTEST:
            return HTTRANSPARENT;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void ensure_overlay(void) {
    WNDCLASSEXW wc;
    if (!g_overlayClassReady) {
        memset(&wc, 0, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = overlay_proc;
        wc.hInstance = g_hInst;
        wc.lpszClassName = SCAN_OVERLAY_CLASS;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        RegisterClassExW(&wc);
        g_overlayClassReady = 1;
    }
    if (!g_overlayFont) {
        g_overlayFont = CreateFontW(-16, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_overlayBigFont = CreateFontW(-34, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Consolas");
    }
    if (!g_overlay) {
        g_overlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            SCAN_OVERLAY_CLASS, L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, g_hInst, NULL);
        if (g_overlay) {
            SetLayeredWindowAttributes(g_overlay, RGB(255, 0, 255), 218, LWA_COLORKEY | LWA_ALPHA);
            /* Exclude our guide from the capture on Windows 10 2004+. */
            SetWindowDisplayAffinity(g_overlay, 0x00000011 /* WDA_EXCLUDEFROMCAPTURE */);
        }
    }
}

static void show_overlay(int preview) {
    ensure_overlay();
    if (!g_overlay) return;
    g_overlayPreview = preview;
    overlay_position();
    ShowWindow(g_overlay, SW_SHOWNOACTIVATE);
    InvalidateRect(g_overlay, NULL, TRUE);
}

void scanner_hide_overlay(void) {
    if (g_overlay) ShowWindow(g_overlay, SW_HIDE);
}

static void add_history(const char *id) {
    int i;
    char **items = g_config.scanner.history;
    int count = g_config.scanner.history_count;
    for (i = 0; i < count; i++) {
        if (strcmp(items[i], id) == 0) {
            free(items[i]);
            memmove(&items[i], &items[i + 1], sizeof(char *) * (size_t)(count - i - 1));
            count--;
            break;
        }
    }
    items = (char **)xrealloc(items, sizeof(char *) * (size_t)(count + 1));
    memmove(items + 1, items, sizeof(char *) * (size_t)count);
    items[0] = xstrdup(id);
    count++;
    while (count > 10) {
        free(items[count - 1]);
        count--;
    }
    g_config.scanner.history = items;
    g_config.scanner.history_count = count;
}

static void commit_result(const char *id, int confidence, int notify) {
    if (!id || !*id) return;
    ensure_lock();
    EnterCriticalSection(&g_scanLock);
    strncpy(g_scanLastId, id, SCAN_MAX_ID);
    g_scanLastId[SCAN_MAX_ID] = 0;
    g_scanLastConfidence = confidence;
    g_scanCandidateConfidence = confidence;
    LeaveCriticalSection(&g_scanLock);
    free(g_config.scanner.last_static);
    g_config.scanner.last_static = xstrdup(id);
    g_config.scanner.last_confidence = confidence;
    add_history(id);
    if (notify) {
        g_scanCompletion = 1;
        g_scanCompletionOk = 1;
    }
}

int scanner_get_last_id(char *out, size_t cap, int *confidence) {
    int ok;
    ensure_lock();
    EnterCriticalSection(&g_scanLock);
    ok = g_scanLastId[0] != 0;
    if (out && cap) {
        strncpy(out, g_scanLastId, cap - 1);
        out[cap - 1] = 0;
    }
    if (confidence) *confidence = g_scanLastConfidence;
    LeaveCriticalSection(&g_scanLock);
    return ok;
}

void scanner_set_last_id(const char *id, int confidence) {
    if (!id || !*id) return;
    commit_result(id, confidence > 0 ? confidence : 100, 0);
    post_update();
}


void scanner_clear_last_id(void) {
    ensure_lock();
    EnterCriticalSection(&g_scanLock);
    g_scanLastId[0] = 0;
    g_scanLastConfidence = 0;
    g_scanCandidate[0] = 0;
    g_scanCandidateConfidence = 0;
    LeaveCriticalSection(&g_scanLock);
    free(g_config.scanner.last_static);
    g_config.scanner.last_static = xstrdup("");
    g_config.scanner.last_confidence = 0;
    set_status(L"Static ID очищен — можно захватить новый");
    post_update();
}

int scanner_copy_last_id(void) {
    char id[SCAN_MAX_ID + 1];
    wchar_t *w;
    size_t bytes;
    HGLOBAL h;
    wchar_t *dst;
    int i;
    int ok = 0;
    if (!scanner_get_last_id(id, sizeof(id), NULL) || !*id) return 0;
    w = utf8_to_wide(id);
    bytes = (wcslen(w) + 1) * sizeof(wchar_t);
    for (i = 0; i < 5; i++) {
        if (OpenClipboard(g_hwnd)) break;
        Sleep(20);
    }
    if (i == 5) {
        free(w);
        return 0;
    }
    EmptyClipboard();
    h = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!h) {
        CloseClipboard();
        free(w);
        return 0;
    }
    dst = (wchar_t *)GlobalLock(h);
    if (!dst) {
        GlobalFree(h);
        CloseClipboard();
        free(w);
        return 0;
    }
    memcpy(dst, w, bytes);
    GlobalUnlock(h);
    if (SetClipboardData(CF_UNICODETEXT, h)) {
        h = NULL; /* Система владеет памятью после успешной передачи. */
        ok = 1;
    }
    if (h) GlobalFree(h);
    CloseClipboard();
    free(w);
    return ok;
}

void scanner_clear_history(void) {
    int i;
    for (i = 0; i < g_config.scanner.history_count; i++) free(g_config.scanner.history[i]);
    free(g_config.scanner.history);
    g_config.scanner.history = NULL;
    g_config.scanner.history_count = 0;
    g_scanCompletion = 0;
    post_update();
}

const wchar_t *scanner_status_text(void) {
    return g_scanStatus;
}

int scanner_is_active(void) {
    return InterlockedCompareExchange(&g_scanActive, 0, 0) != 0;
}

int scanner_consume_completion(void) {
    int value = g_scanCompletion;
    g_scanCompletion = 0;
    return value;
}

int scanner_last_result_ok(void) {
    return g_scanCompletionOk;
}

static DWORD WINAPI scan_worker(LPVOID param) {
    int generation = (int)(INT_PTR)param;
    int once = g_scanOnce;
    char best_id[SCAN_MAX_ID + 1] = "";
    int best_conf = 0;
    int same_count = 0;
    char previous[SCAN_MAX_ID + 1] = "";
    int loops = 0;

    while (InterlockedCompareExchange(&g_scanGeneration, 0, 0) == generation) {
        RECT rc;
        OcrImage capture;
        OcrImage prepared;
        char id[SCAN_MAX_ID + 1] = "";
        wchar_t text[256] = L"";
        int conf = 0;
        int ok = 0;
        if (!once) {
            if (!input_is_game_active()) {
                set_status(L"GTA потеряла фокус — сканирование остановлено");
                break;
            }
            if (!input_hotkey_is_down(g_config.scanner.hotkey)) break;
        }
        if (!get_scan_region(&rc)) {
            set_status(L"Окно GTA не найдено");
            break;
        }
        if (!ocr_capture_screen(&rc, &capture)) {
            set_status(L"Не удалось получить изображение экрана");
            break;
        }
        /* Овал должен ограничивать не только рамку на экране, но и
           пиксели, которые получает OCR: углы описанного прямоугольника
           заменяются белым. */
        apply_scanner_shape(&capture);
        /* Сначала читаем центр рамки: там находится цель под прицелом.
           Это не даёт выбрать чужой #ID выше или сбоку. Если в центре
           Static ID нет, повторяем распознавание по всей рамке. */
        {
            OcrImage focus;
            OcrImage focus_prepared;
            int fw = capture.width * 2 / 3;
            int fh = capture.height * 5 / 6;
            int fx = (capture.width - fw) / 2;
            int fy = (capture.height - fh) / 2;
            if (crop_image(&capture, fx, fy, fw, fh, &focus)) {
                if (prepare_ocr_image(&focus, &focus_prepared)) {
                    ok = recognize_prepared(&focus_prepared, &focus, id, &conf, text, 256);
                    ocr_image_free(&focus_prepared);
                }
                ocr_image_free(&focus);
            }
        }
        if (!ok) {
            memset(&prepared, 0, sizeof(prepared));
            if (prepare_ocr_image(&capture, &prepared)) {
                ok = recognize_prepared(&prepared, &capture, id, &conf, text, 256);
                ocr_image_free(&prepared);
            }
        }
        ocr_image_free(&capture);
        if (ok && *id) {
            if (strcmp(previous, id) == 0) same_count++;
            else {
                strncpy(previous, id, SCAN_MAX_ID);
                previous[SCAN_MAX_ID] = 0;
                same_count = 1;
            }
            if (same_count >= 2 && conf < 96) conf += 4;
            if (conf > best_conf || !best_id[0]) {
                strncpy(best_id, id, SCAN_MAX_ID);
                best_id[SCAN_MAX_ID] = 0;
                best_conf = conf;
            }
            EnterCriticalSection(&g_scanLock);
            strncpy(g_scanCandidate, id, SCAN_MAX_ID);
            g_scanCandidate[SCAN_MAX_ID] = 0;
            g_scanCandidateConfidence = conf;
            wcsncpy(g_scanOcrText, text, 255);
            g_scanOcrText[255] = 0;
            LeaveCriticalSection(&g_scanLock);
            {
                wchar_t status[160];
                wchar_t *w = utf8_to_wide(id);
                _snwprintf(status, 160, L"Найден Static ID: %ls · %d%%", w, conf > 99 ? 99 : conf);
                free(w);
                set_status(status);
            }
        } else {
            set_status(L"Static ID не найден — наведите рамку точнее");
        }
        post_update();
        if (once) break;
        loops++;
        if (loops > 200) break;
        Sleep(220);
    }

    EnterCriticalSection(&g_scanLock);
    if (best_id[0]) {
        strncpy(g_scanCandidate, best_id, SCAN_MAX_ID);
        g_scanCandidate[SCAN_MAX_ID] = 0;
        g_scanCandidateConfidence = best_conf;
    }
    LeaveCriticalSection(&g_scanLock);
    if (best_id[0]) {
        commit_result(best_id, best_conf, 1);
        set_status(L"Static ID захвачен и готов к подстановке");
    } else {
        g_scanCompletion = 1;
        g_scanCompletionOk = 0;
        set_status(L"Static ID не найден — измените область или введите ID вручную");
    }
    InterlockedExchange(&g_scanActive, 0);
    g_scanOnce = 0;
    post_update();
    return 0;
}

int scanner_hotkey_pressed(void) {
    HANDLE thread;
    int generation;
    if (scanner_is_active()) return 1;
    if (g_hwnd) KillTimer(g_hwnd, 2);
    if (!input_is_game_active()) {
        set_status(L"Сканер работает только в активном окне GTA");
        return 0;
    }
    if (!input_hotkey_is_down(g_config.scanner.hotkey)) {
        /* WM_HOTKEY can arrive just before the async key state settles. */
        Sleep(15);
    }
    ensure_lock();
    g_scanCompletion = 0;
    g_scanCompletionOk = 0;
    g_scanCandidate[0] = 0;
    g_scanCandidateConfidence = 0;
    g_scanOcrText[0] = 0;
    g_scanOnce = 0;
    set_status(L"Сканирование… удерживайте клавишу");
    post_update();
    show_overlay(0);
    generation = InterlockedIncrement(&g_scanGeneration);
    InterlockedExchange(&g_scanActive, 1);
    if (g_scanThread) {
        CloseHandle(g_scanThread);
        g_scanThread = NULL;
    }
    thread = CreateThread(NULL, 0, scan_worker, (LPVOID)(INT_PTR)generation, 0, NULL);
    if (!thread) {
        InterlockedExchange(&g_scanActive, 0);
        set_status(L"Не удалось запустить поток сканирования");
        scanner_hide_overlay();
        post_update();
        return 0;
    }
    g_scanThread = thread;
    return 1;
}

void scanner_scan_once(void) {
    HANDLE thread;
    int generation;
    if (scanner_is_active()) return;
    if (g_hwnd) KillTimer(g_hwnd, 2);
    if (!input_game_window()) {
        set_status(L"Окно GTA не найдено");
        post_update();
        return;
    }
    if (g_hwnd && IsWindowVisible(g_hwnd)) {
        ui_hide();
        Sleep(250);
    }
    g_scanCompletion = 0;
    g_scanCompletionOk = 0;
    g_scanCandidate[0] = 0;
    g_scanCandidateConfidence = 0;
    g_scanOcrText[0] = 0;
    g_scanOnce = 1;
    set_status(L"Пробное сканирование…");
    post_update();
    show_overlay(0);
    generation = InterlockedIncrement(&g_scanGeneration);
    InterlockedExchange(&g_scanActive, 1);
    if (g_scanThread) {
        CloseHandle(g_scanThread);
        g_scanThread = NULL;
    }
    thread = CreateThread(NULL, 0, scan_worker, (LPVOID)(INT_PTR)generation, 0, NULL);
    if (!thread) {
        InterlockedExchange(&g_scanActive, 0);
        g_scanOnce = 0;
        set_status(L"Не удалось запустить сканирование");
        scanner_hide_overlay();
        post_update();
        return;
    }
    g_scanThread = thread;
}

void scanner_show_preview(void) {
    if (!input_game_window()) {
        set_status(L"Окно GTA не найдено");
        post_update();
        return;
    }
    if (g_hwnd) KillTimer(g_hwnd, 2);
    if (g_hwnd && IsWindowVisible(g_hwnd)) ui_hide();
    set_status(L"Так будет выглядеть область захвата");
    show_overlay(1);
    SetTimer(g_hwnd, 2, 2400, NULL);
}

void scanner_init(void) {
    ensure_lock();
    g_scanCompletion = 0;
    g_scanCompletionOk = 0;
    g_scanCandidate[0] = 0;
    g_scanCandidateConfidence = 0;
    g_scanLastId[0] = 0;
    if (g_config.scanner.last_static) {
        strncpy(g_scanLastId, g_config.scanner.last_static, SCAN_MAX_ID);
        g_scanLastId[SCAN_MAX_ID] = 0;
    }
    g_scanLastConfidence = g_config.scanner.last_confidence;
    set_status(L"Готов к сканированию · зажмите клавишу сканера в GTA");
}

void scanner_shutdown(void) {
    InterlockedIncrement(&g_scanGeneration);
    InterlockedExchange(&g_scanActive, 0);
    if (g_scanThread) {
        WaitForSingleObject(g_scanThread, 2500);
        CloseHandle(g_scanThread);
        g_scanThread = NULL;
    }
    if (g_overlay) {
        DestroyWindow(g_overlay);
        g_overlay = NULL;
    }
    if (g_overlayFont) {
        DeleteObject(g_overlayFont);
        g_overlayFont = NULL;
    }
    if (g_overlayBigFont) {
        DeleteObject(g_overlayBigFont);
        g_overlayBigFont = NULL;
    }
}
