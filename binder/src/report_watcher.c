#include "app.h"
#include "ocr.h"

/* Автоматическое определение игрового окна обращений.
   Кнопки Binder показываются только пока на экране есть текст самого
   раздела обращений. Клики, Enter и ручной режим больше не угадывают,
   закрылось окно или нет: состояние подтверждает OCR. */

#define REPORT_POLL_MS 450
#define REPORT_CLOSE_MISSES 2

static HANDLE g_watcherThread;
static volatile LONG g_watcherStop;
static volatile LONG g_watcherAvailable;
static volatile LONG g_reportsOpen;
static volatile LONG g_watcherState;

enum {
    WATCH_STATE_OFF = 0,
    WATCH_STATE_NO_GAME,
    WATCH_STATE_SCANNER,
    WATCH_STATE_NO_OCR,
    WATCH_STATE_CLOSED,
    WATCH_STATE_OPEN,
    WATCH_STATE_OCR_ERROR
};

static wchar_t fold_char(wchar_t c) {
    if (c >= L'A' && c <= L'Z') c = (wchar_t)(c + 32);
    if (c >= 0x0410 && c <= 0x042F) c = (wchar_t)(c + 32);
    if (c == 0x0401) c = 0x0451;
    if (c == 0x0451) c = 0x0435; /* ё -> е */
    return c;
}

static int is_text_char(wchar_t c) {
    if (c >= L'0' && c <= L'9') return 1;
    if (c >= L'a' && c <= L'z') return 1;
    if (c >= 0x0430 && c <= 0x044F) return 1;
    return 0;
}

static void normalize_text(const wchar_t *src, wchar_t *dst, int cap) {
    int out = 0;
    int pending_space = 0;
    if (cap <= 0) return;
    while (src && *src && out < cap - 1) {
        wchar_t c = fold_char(*src++);
        if (is_text_char(c)) {
            if (pending_space && out > 0 && dst[out - 1] != L' ') dst[out++] = L' ';
            pending_space = 0;
            if (out < cap - 1) dst[out++] = c;
        } else {
            pending_space = 1;
        }
    }
    dst[out] = 0;
}

static int contains_text(const wchar_t *text, const wchar_t *needle) {
    size_t n = wcslen(needle);
    size_t len = wcslen(text);
    size_t i, j;
    if (!n) return 1;
    if (n > len) return 0;
    for (i = 0; i + n <= len; i++) {
        for (j = 0; j < n; j++) {
            if (text[i + j] != needle[j]) break;
        }
        if (j == n) return 1;
    }
    return 0;
}

static int has_digit(const wchar_t *text) {
    while (text && *text) {
        if (*text >= L'0' && *text <= L'9') return 1;
        text++;
    }
    return 0;
}

static int has_report_word(const wchar_t *text) {
    if (contains_text(text, L"обращени") || contains_text(text, L"обрашени")
        || contains_text(text, L"обращен")) return 1;
    /* На английской Windows без русского OCR Windows.Media.Ocr часто
       читает кириллицу латиницей. Эти устойчивые начертания встречаются
       в «ОБРАЩЕНИЕ», «ОБРАЩЕНИЯ», «ОБРАЩЕНИЙ». */
    if (contains_text(text, L"o6pa") || contains_text(text, L"06pa")
        || contains_text(text, L"o5pa") || contains_text(text, L"05pa")
        || contains_text(text, L"o6paweh") || contains_text(text, L"o6pawe")
        || contains_text(text, L"o6pae") || contains_text(text, L"o6pau")
        || contains_text(text, L"06paweh") || contains_text(text, L"06pawe")
        || contains_text(text, L"06pae") || contains_text(text, L"o5palie")
        || contains_text(text, L"05palie")) return 1;
    return 0;
}

static int report_marker_line(const wchar_t *raw_line) {
    wchar_t text[1024];
    normalize_text(raw_line, text, 1024);
    /* Не реагируем на любое слово «обращение»: у Binder могут быть свои
       кнопки с похожей подписью. Нужен именно текст окна: строка
       «ОБРАЩЕНИЕ <номер>», приглашение выбора или служебная строка.
       Цифра должна быть в той же строке, чтобы число из HUD рядом с
       панелью не давало ложного срабатывания. */
    if (has_report_word(text) && has_digit(text)) return 1;
    if ((contains_text(text, L"выбер") || contains_text(text, L"bbi")
        || contains_text(text, L"bbig") || contains_text(text, L"bbigep"))
        && has_report_word(text)) return 1;
    if ((contains_text(text, L"закры") || contains_text(text, L"3akpb")
        || contains_text(text, L"zakry")) && has_report_word(text)) return 1;
    if ((contains_text(text, L"список") || contains_text(text, L"spisok")
        || contains_text(text, L"cnin") || contains_text(text, L"cnuc")
        || contains_text(text, L"chin")) && (has_report_word(text)
        || contains_text(text, L"репорт") || contains_text(text, L"penop"))) return 1;
    if (contains_text(text, L"нет") && has_report_word(text)) return 1;
    /* Короткий заголовок «ОБРАЩЕНИЯ»/«ОБРАЩЕНИЙ» тоже является
       признаком открытого раздела. Ограничение по длине не даёт
       сработать на обычном предложении внутри переписки. */
    if (wcslen(text) <= 28 && has_report_word(text)) return 1;
    return 0;
}

static int report_marker_found(const wchar_t *ocr_text) {
    const wchar_t *line = ocr_text;
    while (line && *line) {
        const wchar_t *end = wcspbrk(line, L"\r\n");
        size_t len = end ? (size_t)(end - line) : wcslen(line);
        wchar_t raw[1024];
        if (len >= 1024) len = 1023;
        if (len) {
            memcpy(raw, line, len * sizeof(wchar_t));
            raw[len] = 0;
            if (report_marker_line(raw)) return 1;
        }
        if (!end) break;
        line = end + 1;
        while (*line == L'\r' || *line == L'\n') line++;
    }
    return 0;
}

static int capture_report_region(OcrImage *image) {
    HWND game = input_game_window();
    RECT client;
    POINT origin = {0, 0};
    RECT rc;
    int cw, ch;
    if (!game || !IsWindow(game) || IsIconic(game)) return 0;
    if (!GetClientRect(game, &client)) return 0;
    if (!ClientToScreen(game, &origin)) return 0;
    cw = client.right - client.left;
    ch = client.bottom - client.top;
    if (cw < 640 || ch < 360) return 0;
    /* Правая панель раздела обращений: строка «ОБРАЩЕНИЕ <id>»,
       «ЗАКРЫТЬ» либо приглашение «ВЫБЕРИТЕ ОБРАЩЕНИЕ». Область та же,
       что используется для чтения списка обращений в AHK-версии. */
    rc.left = origin.x + cw * 58 / 100;
    rc.top = origin.y + ch * 7 / 100;
    rc.right = origin.x + cw;
    rc.bottom = origin.y + ch * 27 / 100;
    return ocr_capture_screen(&rc, image);
}

static int prepare_report_ocr(const OcrImage *src, OcrImage *dst) {
    int scale = 2;
    int border = 8;
    int w, h, x, y, i;
    int threshold;
    int bright_text;
    unsigned long long sum = 0;
    memset(dst, 0, sizeof(*dst));
    if (!src || !src->bgra || !src->gray || src->width < 20 || src->height < 20) return 0;
    if (src->width * scale > 2400 || src->height * scale > 1200) scale = 1;
    w = src->width * scale + border * 2;
    h = src->height * scale + border * 2;
    dst->width = w;
    dst->height = h;
    dst->bgra = (unsigned char *)xmalloc((size_t)w * h * 4);
    dst->gray = (unsigned char *)xmalloc((size_t)w * h);
    for (i = 0; i < src->width * src->height; i++) sum += src->gray[i];
    threshold = (int)(sum / (unsigned long long)(src->width * src->height));
    bright_text = threshold < 132;
    if (bright_text) {
        if (threshold < 55) threshold = 55;
        if (threshold > 150) threshold = 150;
    } else {
        if (threshold < 100) threshold = 100;
        if (threshold > 205) threshold = 205;
    }
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            int sx = (x - border) / scale;
            int sy = (y - border) / scale;
            int gray;
            int ink;
            unsigned char *p = dst->bgra + ((size_t)y * w + x) * 4;
            if (x < border || y < border || sx < 0 || sy < 0
                || sx >= src->width || sy >= src->height) {
                gray = 255;
                ink = 0;
            } else {
                gray = src->gray[sy * src->width + sx];
                ink = bright_text ? (gray > threshold + 22) : (gray < threshold - 22);
            }
            p[0] = p[1] = p[2] = (unsigned char)(ink ? 0 : 255);
            p[3] = 255;
            dst->gray[y * w + x] = (unsigned char)(ink ? 0 : 255);
        }
    }
    return 1;
}

static int detect_reports_once(void) {
    OcrImage capture;
    OcrImage prepared;
    wchar_t text[2048];
    int result = -1;
    memset(&capture, 0, sizeof(capture));
    memset(&prepared, 0, sizeof(prepared));
    if (!capture_report_region(&capture)) return -1;
    if (prepare_report_ocr(&capture, &prepared)) {
        if (winrt_ocr_recognize_bgra(prepared.bgra, prepared.width, prepared.height, text, 2048)) {
            result = report_marker_found(text) ? 1 : 0;
        }
        ocr_image_free(&prepared);
    }
    ocr_image_free(&capture);
    return result;
}

static DWORD WINAPI watcher_proc(LPVOID param) {
    int misses = 0;
    int ocr_failures = 0;
    (void)param;
    while (!InterlockedCompareExchange(&g_watcherStop, 0, 0)) {
        int engine_available;
        int detected;
        if (g_config.report.mode != REPORT_MODE_AUTO) {
            misses = 0;
            ocr_failures = 0;
            InterlockedExchange(&g_watcherAvailable, 0);
            InterlockedExchange(&g_reportsOpen, 0);
            InterlockedExchange(&g_watcherState, WATCH_STATE_OFF);
            Sleep(500);
            continue;
        }
        /* В AUTO никакой ручной подмены нет: даже при недоступном OCR
           режим остаётся автоматическим и просто сообщает об этом. */
        InterlockedExchange(&g_watcherAvailable, 1);
        {
            HWND game = input_game_window();
            if (!input_is_game_active() || !game || IsIconic(game)) {
                misses = 0;
                ocr_failures = 0;
                InterlockedExchange(&g_reportsOpen, 0);
                InterlockedExchange(&g_watcherState, WATCH_STATE_NO_GAME);
                Sleep(600);
                continue;
            }
        }
        /* Сканер и детектор используют Windows OCR; не запускаем два
           распознавания одновременно. */
        if (scanner_is_active()) {
            InterlockedExchange(&g_watcherState, WATCH_STATE_SCANNER);
            Sleep(350);
            continue;
        }
        engine_available = winrt_ocr_is_available() && winrt_ocr_engine_available();
        if (!engine_available) {
            ocr_failures = 0;
            misses = 0;
            InterlockedExchange(&g_reportsOpen, 0);
            InterlockedExchange(&g_watcherState, WATCH_STATE_NO_OCR);
            Sleep(1000);
            continue;
        }
        detected = detect_reports_once();
        if (detected >= 0) {
            ocr_failures = 0;
            if (detected > 0) {
                misses = 0;
                InterlockedExchange(&g_reportsOpen, 1);
                InterlockedExchange(&g_watcherState, WATCH_STATE_OPEN);
            } else {
                misses++;
                InterlockedExchange(&g_watcherState, WATCH_STATE_CLOSED);
                if (misses >= REPORT_CLOSE_MISSES) InterlockedExchange(&g_reportsOpen, 0);
            }
        } else {
            /* Временный сбой захвата/OCR не должен мигать панелью. */
            misses = 0;
            if (ocr_failures < 3) ocr_failures++;
            if (ocr_failures >= 3) {
                InterlockedExchange(&g_reportsOpen, 0);
                InterlockedExchange(&g_watcherState, WATCH_STATE_OCR_ERROR);
            }
        }
        Sleep(REPORT_POLL_MS);
    }
    return 0;
}

int report_watcher_available(void) {
    return InterlockedCompareExchange(&g_watcherAvailable, 0, 0) != 0;
}

int report_watcher_is_open(void) {
    return InterlockedCompareExchange(&g_reportsOpen, 0, 0) != 0;
}

const wchar_t *report_watcher_status(void) {
    if (g_config.report.mode != REPORT_MODE_AUTO) {
        return L"MECH: 4 — открыть/закрыть, Esc / клик по игре — закрыть.";
    }
    switch (InterlockedCompareExchange(&g_watcherState, 0, 0)) {
        case WATCH_STATE_NO_GAME:
            return L"AUTO: ожидание активного окна GTA.";
        case WATCH_STATE_SCANNER:
            return L"AUTO: жду завершения сканирования Static ID.";
        case WATCH_STATE_NO_OCR:
            return L"AUTO: Windows OCR недоступен. Выберите MECH.";
        case WATCH_STATE_OPEN:
            return L"AUTO: окно обращений найдено.";
        case WATCH_STATE_OCR_ERROR:
            return L"AUTO: OCR не читает область. Можно выбрать MECH.";
        case WATCH_STATE_CLOSED:
            return L"AUTO: окно обращений не найдено.";
        default:
            return L"AUTO: определение состояния панели.";
    }
}

void report_watcher_init(void) {
    if (g_watcherThread) return;
    InterlockedExchange(&g_watcherStop, 0);
    InterlockedExchange(&g_reportsOpen, 0);
    InterlockedExchange(&g_watcherState, WATCH_STATE_OFF);
    InterlockedExchange(&g_watcherAvailable, winrt_ocr_is_available() ? 1 : 0);
    g_watcherThread = CreateThread(NULL, 0, watcher_proc, NULL, 0, NULL);
    if (!g_watcherThread) InterlockedExchange(&g_watcherAvailable, 0);
}

void report_watcher_shutdown(void) {
    if (!g_watcherThread) return;
    InterlockedExchange(&g_watcherStop, 1);
    WaitForSingleObject(g_watcherThread, 5000);
    CloseHandle(g_watcherThread);
    g_watcherThread = NULL;
    InterlockedExchange(&g_watcherAvailable, 0);
    InterlockedExchange(&g_reportsOpen, 0);
}